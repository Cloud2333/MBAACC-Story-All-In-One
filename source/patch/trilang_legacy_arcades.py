"""Compile the two legacy arcades and a language-independent VS draw list.

The old converters own scene adaptation. Feed them one-cell placeholders so
that none of their Chinese line-breaking decisions enter the control graph.
No builder, stock archive or installed loose file is updated here.
"""
import argparse
from collections import Counter
from contextlib import redirect_stdout
from dataclasses import dataclass
import json
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True

import legacy_stories as legacy
import prepare_stage_titles
import react_endings
import story
from asset_io import (
    DATA, MOD, default_game_dir, read_json, relative_files, require, sha256_bytes as digest,
    sha256_file,
)
from encoding_session import encoding_session, installed_encoding, session_packs
from catalog import LOCALES
from font_cn import english_layout, index
from latin_text import DialogueLatin
from textures import CHINESE_FACE, opening

_BUILDERS = str(MOD / "tools/builders")
if _BUILDERS not in sys.path:
    sys.path.insert(0, _BUILDERS)
import build_eng_extra_art
import build_jpn_extra_art
import ex_cutscene_texture

GAME = default_game_dir()
OUTPUT = MOD / ".build/work/legacy_arcades_v2"
PACK = MOD / "packs/8eed505cef594c3d1c01"
EXTRA = MOD / "extra"
LANGS = LOCALES
SUFFIX = dict(jpn="jp", eng="en", zh="zh", kor="ko", rus="ru", fra="fr", spa="es")
NEW_LANGS = ("kor", "rus", "fra", "spa")
CONTENT = MOD / "source/content"
ART = MOD / ".build/work/i18n_5lang_art"
FONTS = ("font.fnt", "fontl.fnt", "fonts.fnt")
MANIFEST = "legacy_arcades_v2_manifest.json"
# This hand-made inspection sheet predates the generated reviews. Never
# publish it or allow arbitrary untracked files into a release layer.
LOCAL_REVIEW = "inspect_8_names.png"
LOCAL_REVIEW_SHA256 = "4b8288c7866ef93cb07d944da44aa5b402402fbf677887bed6a384d60a61f0d9"
REVIEWS = {
    LOCAL_REVIEW: LOCAL_REVIEW_SHA256,
    "review_r3way_wrapping_arcades_boss.png": "b2a44ae25e4cad39ce1d97869db2d31bc63042afaf9b5a4b799db3d24a485c98",
}
BREAK = "■".encode("cp932")
SILENT = {"silent.adx", "dammy.adx", "null.adx"}
ALIASES = {3: 29, 6: 35, 20: 34}
WIN_ALIASES = {("mbac", "nechaosex"): "xnechaos", ("react", "f_ciel"): "p_ciel"}

_ST_FACE_RE = re.compile(r"story/st_face/st_face(\d+)_(\d+)\.dds$")
_MBAC_NUM_RE = re.compile(r"(\d\d)\.txt$")
_REACT_SRC_RE = re.compile(r"([A-Z_&]+?)(\d\d|_START|_TABLE)\.EX3")
_FULLWIDTH_QUOTE_RE = re.compile("＂")
_FORBIDDEN_PAGE_RE = re.compile(r"[\\<>\0■\r\t]")
_SPEAKER_FIND_RE = re.compile(r"[①-⑤]")
_REACT_RUBY_RE = re.compile(r"<([^,<>]+),([^<>]+)>")
_JP_CELL_RE = re.compile(r"[^<>](?:<[^<>]+>)?")
_ED_STAFF_RE = re.compile(r"ed_staff\d+.png")
_ASCII_PRINTABLE = frozenset(map(chr, range(32, 126)))
_ASCII_MASK_TABLE = bytes(range(128)) + b"?" * 128
_MD_HANGING_PUNCT = frozenset(("...", "--", "!", "?"))
_MD_ARTICLES = frozenset(("a", "an", "the", "my", "your", "our", "their", "to", "in", "of", "for", "with", "at"))
_MD_KEEP_PAIRS = frozenset((("playing", "human"), ("qualifying", "round")))


# --- Translation Loading & Script Graph Adaptation ---


def read_hashed_json(path, inputs):
    raw = path.read_bytes()
    inputs[path.relative_to(MOD).as_posix()] = digest(raw)
    return json.loads(raw.decode("utf-8"))


def dump(obj):
    return (json.dumps(obj, ensure_ascii=False, indent=2) + "\n").encode()


def translations(inputs, sources=None):
    result = {}
    for group, total in (("mbac", 1020), ("react", 624), ("react_wins", 302), ("react_ending", 164)):
        texts = {}
        for lang in LANGS:
            suffix = SUFFIX[lang]
            if lang == "zh":
                path = DATA / (group + (".json" if group == "react_wins" else "_zh.json"))
            else:
                path = MOD / "source/content" / lang / group.split("_")[0] / f"{group}_{suffix}.json"
            rows = read_hashed_json(path, inputs)
            if sources is not None and lang == "zh":
                sources[path] = rows
            if group in ("react_wins", "react_ending"):
                require(len(rows) == (21 if group == "react_wins" else 18), group)
                controls = {key: [r[:-1] for r in seq] for key, seq in rows.items()}
                if lang == "jpn":
                    original = controls
                else:
                    require(controls == original, path)
                rows = {f"{key}:{i}": row[-1] for key, seq in rows.items()
                        for i, row in enumerate(seq, 1)}
            require(len(rows) == total and all(v.strip() for v in rows.values()), path)
            texts[lang] = rows
            if lang != "jpn":
                require(rows.keys() == texts["jpn"].keys(), path)
        result[group] = texts
    return result


class Slots:
    def __init__(self):
        self.keys = []

    def __getitem__(self, key):
        self.keys.append(key)
        return "＠"

    def encode(self, text):
        require(text == "＠", text)
        return b"@"


@dataclass
class Script:
    group: str
    graph: bytes
    keys: list
    origin: str


def adapt(stock, templates, sources=None):
    sources = sources or {}
    faces = {tuple(map(int, m.groups())) for name in
             [*stock.entries, *(p.as_posix() for p in (EXTRA / "story/st_face").glob("*.dds"))]
             if (m := _ST_FACE_RE.search(name))}
    require(faces, "stock portraits")
    routes, scripts = {}, {}
    for mode, templates_in_mode in templates.items():
        mbac = mode == "mbac"
        for src, raw in sorted(templates_in_mode.items()):
            slots = Slots()
            if mbac:
                name = _MBAC_NUM_RE.sub(lambda m: f"{int(m[1])+1:02}.txt", src.lower())
            else:
                actor, suffix = _REACT_SRC_RE.fullmatch(src).groups()
                stem = legacy.REACT_CHARS[actor][0]
                name = stem + (f"{int(suffix)+1:02}" if suffix.isdigit() else suffix.lower()) + ".txt"
            if name.endswith("_table.txt"):
                mapping = legacy.MBAC_TABLE_CID_MAP if mbac else legacy.REACT_TABLE_CID_MAP
                stages = {4, 9} if mbac else {3, 7, 8, 9}
                routes[mode, name] = legacy._convert_table(
                    raw, mapping, mode, set() if name == "common_table.txt" else stages)
                if not mbac and name == "arc_table.txt":
                    routes[mode, "common_table.txt"] = legacy._convert_table(raw, mapping, mode, set())
                if name == "xnechaos_table.txt":
                    routes[mode, "nechaosex_table.txt"] = routes[mode, name]
                continue
            if name.endswith("_win.txt"):
                graph = legacy._convert_mbac_win(src, raw, slots, slots, EXTRA / "se/windemo_se")
            elif name.endswith("_ending.txt"):
                graph = legacy._convert_mbac_ending(src, raw, slots, slots, faces)
            else:
                graph = legacy._convert_battle_or_start(src, raw, slots, slots, mode, faces, templates_in_mode)
            require(graph.count(b"@") == len(slots.keys), src)
            scripts[mode, name] = Script(mode, graph, slots.keys, src)
    wins_path = DATA / "react_wins.json"
    wins = sources[wins_path] if wins_path in sources else read_json(wins_path)
    for actor, rows in wins.items():
        slots = Slots()
        graph = legacy._encode_react_win([row[:-1] + [slots[f"{actor}:{i}"]]
                                          for i, row in enumerate(rows, 1)], slots)
        scripts["react", actor + "_win.txt"] = Script("react_wins", graph, slots.keys, actor)
    ending_path = DATA / "react_ending_zh.json"
    endings = sources[ending_path] if ending_path in sources else read_json(ending_path)
    for name, actor in legacy.REACT_CHARS.values():
        slots = Slots()
        key = str(100 + actor)
        cues = [r[:-1] + [slots[f"{key}:{i}"]] for i, r in enumerate(endings[key], 1)]
        graph = react_endings.timed_ending(actor, cues, slots, react_endings.base_ending(actor))
        scripts["react", name + "_ending.txt"] = Script("react_ending", graph, slots.keys, key)
    scripts["react", "common_ending.txt"] = Script("react", react_endings.base_ending(), [], "fallback")
    for mode, name in routes:
        override = EXTRA / "arcade_stages" / mode / "story/battle" / mode / name
        if override.exists():
            routes[mode, name] = override.read_bytes()
    return routes, scripts


# --- Stock English / CP932 Metrics & WinFont Verification ---


def english(text):
    # CP932 EEFB/EEFC (stock straight quotes) have no fontl_eng glyph.
    text = story.to_fullwidth_dialogue(text).replace("＇", "’")
    return _FULLWIDTH_QUOTE_RE.sub(lambda m: "“" if not m.start() or text[m.start()-1] in "　（■\n①②③④⑤" else "”", text)


# MBAA.exe 514098..5140F2 sets x=64 for all five windows. English
# subtracts 48 (514EB3), leaving 608 px with symmetric margins. Reserve
# four px for rounding/ink, plus the 24 px cursor (515394..515410) at
# the end of the last line. XM 4 uses the fifth window.
MD_WIDTH = 640 - 2 * (64 - 48) - 4
MD_LAST = MD_WIDTH - 24
XM_WIDTH = MD_WIDTH


def md_advances(font, *, win=False):
    font = font if isinstance(font, WinFont) else WinFont(None, font)
    # 50DC00 remaps actual CP932 words, not ASCII indices. In particular
    # U+FF0D and curved quotes use the fallback bank. MD scales the running
    # pen at 514FB4, WIN truncates each advance at 4DCEA0 before 4DD0A8.
    result = {}
    for i in range(32, 127):
        c = chr(i)
        w = font.width(english(c))
        result[c] = w * 4 // 5 if win else w * .85
    return result


# 49320D passes x=60 to 4DCD50 in English, with a one-pixel shadow.
WIN_WIDTH = 640 - 2 * 60 - 4
SPEAKERS = "①②③④⑤"
SPEAKER_BYTES = {c.encode("cp932") for c in SPEAKERS}
_SPEAKER_SPLIT_RE = re.compile(f"(?=[{SPEAKERS}])")
# MBAA.exe 0x572EA0 (97 words -> 0xF040..0xF0A0), used by 0x50D520 for stock EN WIN/MD.
STOCK_ENG_REMAP = {
    word: 0xF040 + i for i, word in enumerate((
        0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0xFA56,
        0x8169, 0x816A, 0x8196, 0x817B, 0x8143, 0x815D, 0x8144, 0x815E,
        0x824F, 0x8250, 0x8251, 0x8252, 0x8253, 0x8254, 0x8255, 0x8256,
        0x8257, 0x8258, 0x8146, 0x8147, 0x8183, 0x8181, 0x8184, 0x8148,
        0x8197, 0x8260, 0x8261, 0x8262, 0x8263, 0x8264, 0x8265, 0x8266,
        0x8267, 0x8268, 0x8269, 0x826A, 0x826B, 0x826C, 0x826D, 0x826E,
        0x826F, 0x8270, 0x8271, 0x8272, 0x8273, 0x8274, 0x8275, 0x8276,
        0x8277, 0x8278, 0x8279, 0x816D, 0x818F, 0x816E, 0x814F, 0x8151,
        0x8165, 0x8281, 0x8282, 0x8283, 0x8284, 0x8285, 0x8286, 0x8287,
        0x8288, 0x8289, 0x828A, 0x828B, 0x828C, 0x828D, 0x828E, 0x828F,
        0x8290, 0x8291, 0x8292, 0x8293, 0x8294, 0x8295, 0x8296, 0x8297,
        0x8298, 0x8299, 0x829A, 0x816F, 0x8162, 0x8170, 0x8197, 0x8197,
        0x8140,
    )) if i < 94
}


def cp932_tokens(raw: bytes) -> list[bytes]:
    """Split raw bytes into CP932 1- or 2-byte characters without re-encoding."""
    tokens = []
    i = 0
    n = len(raw)
    while i < n:
        b = raw[i]
        if (0x81 <= b <= 0x9F or 0xE0 <= b <= 0xFC) and i + 1 < n:
            tokens.append(raw[i:i + 2])
            i += 2
        else:
            tokens.append(raw[i:i + 1])
            i += 1
    return tokens


def strip_raw_win_tail(raw: bytes) -> bytes:
    """Trim trailing ASCII space, standalone backslash, or ■ on raw CP932 bytes."""
    tokens = cp932_tokens(raw)
    while tokens and tokens[-1] in (b" ", b"\\", BREAK):
        tokens.pop()
    return b"".join(tokens)


def _word_index(word: int) -> int:
    return (word + 0x7F00) & 0xFFFF


class WinFont:
    def __init__(self, game, font=None):
        if font is None:
            font = session_packs().open(game / "0004.p").read("fontl_eng.fnt")
        self.count, self.table, self.advance = english_layout(font)

    def width(self, line):
        total = 0
        for c in line[1:] if line[:1] and line[0] in SPEAKERS else line:
            raw = c.encode("cp932")
            require(len(raw) == 2, (line, c))
            word = int.from_bytes(raw, "big")
            slot = _word_index(STOCK_ENG_REMAP.get(word, word))
            require(self.table[slot] < self.count and self.advance[slot], (line, raw.hex()))
            total += self.advance[slot]
        return total

    def check(self, key, text):
        self.check_stock_bytes(key, text.encode("cp932"), allow_trailing_space=False)

    def check_stock_bytes(self, key, raw: bytes, *, allow_trailing_space: bool = True) -> float:
        """Verify verbatim stock Steam EN WIN bytes against real MBAA.exe 0x572EA0/0x7DC494 limits."""
        require(b"\xee\xfb" not in raw and b"\xee\xfc" not in raw,
                (key, "CP932 FA56/FA57 corrupted to EEFB/EEFC"))
        require(0 < len(raw) < 512, (key, f"row bytes {len(raw)} >= 512"))
        segs = raw.split(BREAK)
        require(1 <= len(segs) <= 4, (key, f"{len(segs)} WIN lines"))
        max_draw = 0.0
        for seg in segs:
            tokens = cp932_tokens(seg)
            if allow_trailing_space:
                while tokens and tokens[-1] == b" ":
                    tokens.pop()
            if tokens and tokens[0] in SPEAKER_BYTES:
                tokens = tokens[1:]
            require(tokens and any(t != b"\x81\x40" for t in tokens), (key, "empty WIN line"))
            tex_px = draw_px = 0
            for tok in tokens:
                require(tok not in SPEAKER_BYTES, (key, "mid-line speaker marker"))
                require(len(tok) == 2, (key, f"non-2B stock WIN token {tok.hex()}"))
                word = (tok[0] << 8) | tok[1]
                if word == 0xFA57:
                    # Stock straight double quote: 0x50D560 returns cleanly as a 0px no-op.
                    continue
                mapped = STOCK_ENG_REMAP.get(word, word)
                slot = _word_index(mapped)
                require(self.table[slot] < self.count and self.advance[slot],
                        (key, tok.hex(), hex(mapped)))
                tex_px += self.advance[slot]
                draw_px += self.advance[slot] * 4 // 5
            require(tex_px <= 992 and draw_px <= WIN_WIDTH, (key, tex_px, draw_px))
            max_draw = max(max_draw, draw_px)
        return max_draw


# --- Localized Art & BitmapText Codec ---


def localized_art(inputs, groups):
    """Read only verified, fully localized rows of the shared art inventory."""
    root = ART / "apm_vs_eboss_legacy"
    manifest = read_hashed_json(root / "manifest.json", inputs)
    require(manifest["schema"] == 2 and not manifest["samples"] and
            manifest["asset_count"] == len(manifest["files"]) == 363 * len(NEW_LANGS), "incomplete APM art")
    for lang in NEW_LANGS:
        checked = manifest["verification"][lang]
        require(checked["command_status"] == "complete" and not checked["missing_moves"], lang)
        for rel, source in (("mbac/art_names.json", "mbac/art_names.json"), ("eboss.json", "base/eboss.json")):
            path = CONTENT / lang / source
            file_sha = sha256_file(path)
            inputs[path.relative_to(MOD).as_posix()] = file_sha
            require(checked["inputs"][rel] == file_sha, f"stale art for {lang}/{source}")
    counts = Counter()
    for row in manifest["files"]:
        if row["group"] not in groups:
            continue
        rel = row["rel_path"]
        lang = rel.split("/")[0]
        path = root / rel
        require(lang in NEW_LANGS and path.resolve().is_relative_to(root.resolve()) and not row["sample"], rel)
        data = path.read_bytes()
        require(len(data) == row["bytes"] and digest(data) == row["sha256"], rel)
        counts[lang, row["group"]] += 1
        yield row, data
    require(counts == {(lang, group): count for lang in NEW_LANGS for group, count in groups.items()},
            ("art inventory", counts))


# Honorifics/ordinals and 2-word Japanese character names should stay unbroken in FR/ES.
_WRAP_HONORIFICS = frozenset({
    "m.", "mme", "mlle", "dr", "dra.", "sr.", "sra.", "srta.",
    "n°", "n.°", "st", "ste",
})
_WRAP_NAME_PAIRS = frozenset({
    ("tohno", "shiki"), ("tohno", "akiha"), ("tohno", "makihisa"),
    ("arima", "miyako"), ("nanaya", "shiki"), ("nanaya", "kiri"),
    ("yumizuka", "satsuki"), ("aozaki", "aoko"), ("aozaki", "touko"),
    ("kishima", "kouma"), ("ryougi", "shiki"), ("sajyou", "ayaka"),
    ("hinooka", "homura"), ("ishizue", "kanata"), ("megabayashi", "sakurako"),
    ("dr", "ambre"), ("dra.", "ámbar"),
})
_WRAP_SHORT_FN = frozenset({
    "le", "la", "les", "un", "une", "des", "du", "de", "au", "aux",
    "à", "en", "et", "ou", "ce", "sa", "ma", "ta", "se", "ne", "je",
    "tu", "il", "on", "el", "los", "las", "una", "del", "al", "a",
    "y", "o", "e", "u", "con", "sin", "por", "mi", "su", "no", "me",
    "te", "lo",
})


class BitmapText:
    """The font builder owns allocation. Use its frozen carriers and the actual native advances."""

    def __init__(self, lang, inputs):
        from i18n_art import art_base_fonts_ui as fonts
        require(lang in NEW_LANGS, lang)
        self.lang = lang
        root = ART / "base_fonts_ui"
        manifest = read_hashed_json(root / "manifest.json", inputs)

        def load(key):
            raw = (root / key).read_bytes()
            require(digest(raw) == manifest["files"][key]["sha256"], key)
            return raw

        spec = json.loads(load(f"bitmap-{lang}.json"))
        self.codes = {c: bytes.fromhex(v) for c, v in spec["codes"].items()}
        require(spec["schema"] == "bitmap-" + lang and
                spec["reverse"] == {v.hex(): c for c, v in self.codes.items()} and
                len(spec["reverse"]) == len(self.codes) and not spec.get("latin_runs"), lang)
        require(all(fonts.safe(code) for code in self.codes.values()), lang + " unsafe carrier")
        if lang == "kor":
            self.normalize = fonts.normalize_korean
            for name in FONTS:
                f = fonts.check_font(load(f"kor/base/{name}"), 8 if name == "fonts.fnt" else 24)
                require(all(f.table[index(code)] < f.count for code in self.codes.values()), name)
            self.advances = {c: 24 for c in self.codes}
        else:
            raw = load(f"{lang}/base/fontl_eng.fnt")
            fonts.check_font(raw, 24, True)
            self.font = WinFont(None, raw)
            require(len(self.font.advance) == 32511, f"{lang} extended font")
            if lang == "rus":
                encoder = fonts.encode_rus_bitmap
                private_codes = fonts.RUS_CODES
                self.normalize = lambda text: text.replace("　", " ").replace("\xa0", " ")
            else:
                encoder = fonts.encode_latin_bitmap
                private_codes = fonts.LATIN_CODES
                self.normalize = str
            require(self.codes.keys() == private_codes.keys() | _ASCII_PRINTABLE,
                    f"{lang} incomplete bitmap alphabet")
            self.advances = {}
            for c, code in self.codes.items():
                word = int.from_bytes(code, "big")
                slot = _word_index(STOCK_ENG_REMAP.get(word, word))
                require(code == encoder(c) and code not in (b"\xee\xfb", b"\xee\xfc")
                        and (c not in private_codes or slot == index(code))
                        and slot == fonts.rus_slot(code) and self.font.table[slot] < self.font.count
                        and self.font.advance[slot] == spec["advances"][c] > 0, (lang, c, code.hex()))
                self.advances[c] = self.font.advance[slot]
        for c in SPEAKERS + "■":
            require(self.codes.setdefault(c, c.encode("cp932")) == c.encode("cp932"), (lang, c))
        self.reverse = {v: c for c, v in self.codes.items()}
        require(len(self.reverse) == len(self.codes), lang + " control collision")
        self._reverse_words = {int.from_bytes(v, "big"): c for c, v in self.codes.items()}
        self._win_advances = {c: adv * 4 // 5 for c, adv in self.advances.items()}
        self.max_width = Counter()
        self.rows = Counter()

    def encode(self, text):
        return b"".join(map(self.codes.__getitem__, self.normalize(text)))

    def decode(self, raw):
        require(len(raw) % 2 == 0, "unaligned script text")
        if not raw:
            return ""
        return "".join(map(self._reverse_words.__getitem__, struct.unpack(f">{len(raw) >> 1}H", raw)))

    def width(self, text, kind):
        visible = text[1:] if text and text[0] in SPEAKERS else text
        if self.lang == "kor":
            return 24 * len(visible)
        if kind == "WIN":
            return sum(map(self._win_advances.__getitem__, visible))
        if not visible:
            return 0
        # rus_steps rounds the last quad's origin and its own width separately.
        advances = self.advances
        last = advances[visible[-1]]
        prefix = sum(map(advances.__getitem__, visible)) - last
        return (prefix * 85 + 99) // 100 + (last * 85 + 99) // 100

    def limit(self, kind, last):
        if self.lang == "kor":
            return 24 * (18 if kind == "WIN" else 23)
        if kind == "WIN":
            return WIN_WIDTH
        return MD_LAST if last else MD_WIDTH

    def _wrap(self, text, kind, max_rows):
        """Prefer whole words. Allow Korean syllable breaks only if needed to fit the page."""
        n = len(text)
        if not n:
            return []
        is_kor = self.lang == "kor"
        cuts = [0]
        for i in range(1, n):
            if text[i] != " " and (text[i - 1] == " " or is_kor or text[i - 1] == "—"):
                cuts.append(i)
        cuts.append(n)
        latin_polish = self.lang in ("fra", "spa")
        limit_mid = self.limit(kind, False)
        limit_last = self.limit(kind, True)
        best = {n: {0: (0, [])}}
        for start_idx in range(len(cuts) - 2, -1, -1):
            start = cuts[start_idx]
            for end in cuts[start_idx + 1:]:
                line = text[start:end].rstrip()
                width = self.width(line, kind)
                limit = limit_last if end == n else limit_mid
                if width > limit:
                    break
                # A spaced punctuation mark must stay with its word, even next to a dash.
                if end < n and latin_polish and (
                        text[end] in "!?:;»" or line[-1] in "«¡¿"):
                    continue
                penalty = 100 + ((limit - width) / limit) ** 2
                if end < n and text[end - 1] != " ":
                    # Preserve punctuation pairs and avoid mid-word Latin breaks.
                    penalty += 1000
                    if text[end] in ".,!?…:;)]»”’、。" or line[-1] in "([«“‘¡¿":
                        penalty += 10000
                    if line[-1].isascii() and line[-1].isalnum() and text[end].isascii() and text[end].isalnum():
                        penalty += 10000
                elif end < n and (text[end] in "!?:;»" or line[-1] == "«"):
                    penalty += 10000
                elif latin_polish:
                    if end < n:
                        last_low = line.rsplit(" ", 1)[-1].lstrip("«¡¿(\"'").lower()
                        next_low = text[end:].split(" ", 1)[0].rstrip(".,!?:;»\"')…").lower()
                        if last_low in _WRAP_HONORIFICS:
                            penalty += 40.0
                        if (last_low, next_low) in _WRAP_NAME_PAIRS:
                            penalty += 25.0
                        if last_low in _WRAP_SHORT_FN:
                            penalty += 0.25
                        if line[-1] in ".!?,;:»":
                            penalty -= 0.12
                    elif start > 0:
                        # Avoid stranding a tiny single-word stub on the final line
                        # without ever adding an extra line (row cost = 100).
                        if " " not in line and width < limit * 0.20:
                            penalty += 12.0
                        elif width < limit * 0.15:
                            penalty += 4.0
                for rows, (cost, rest) in best.get(end, {}).items():
                    if rows < max_rows:
                        candidates = best.setdefault(start, {})
                        if rows + 1 not in candidates or cost + penalty < candidates[rows + 1][0]:
                            candidates[rows + 1] = cost + penalty, [line, *rest]
        return min(best.get(0, {}).values(), default=(0, []))[1]

    def page(self, key, text, kind, *, max_rows=None):
        text = self.normalize(text)
        require(kind in ("WIN", "XM", "MD") and text.strip() and
                not _FORBIDDEN_PAGE_RE.search(text), (key, text))
        if self.lang in ("fra", "spa"):
            require(text.replace("\n", "").isprintable(), (key, "non-printing character"))
        win = kind == "WIN"
        count = max_rows or (3 if kind == "XM" else 4)
        if self.lang == "kor":
            test_page = kind == "MD" and key.lower().startswith("scrtest99.txt:md:") and max_rows == 4
            count = min(count, 4 if win or test_page else 3)
        require(win or not any(c in SPEAKERS for c in text), key)
        lines = []
        for turn in _SPEAKER_SPLIT_RE.split(text):
            if not turn.strip():
                continue
            turn = turn.strip()
            marker = turn[0] if turn[0] in SPEAKERS else ""
            body = turn[len(marker):].strip()
            require(body, key)
            parts = self._wrap(" ".join(body.split()), kind, count)
            require(parts, (self.lang, key, "cannot fit", body))
            parts[0] = marker + parts[0]
            lines.extend(parts)
        require(1 <= len(lines) <= count, (self.lang, key, len(lines), text))
        for i, line in enumerate(lines):
            px = self.width(line, kind)
            require(0 < px <= self.limit(kind, i == len(lines)-1), (key, px))
            self.max_width[kind] = max(px, self.max_width[kind])
        sep = BREAK if win else b"\r\n"
        payload = sep.join(map(self.encode, lines))
        require(0 < len(payload) < 512 and all(self.decode(b) == s for b, s in
                zip(payload.split(sep), lines, strict=True)), (key, "bitmap roundtrip"))
        require("".join("".join(lines).split()) == "".join(text.split()), (key, "text drift"))
        if win and self.lang != "kor":
            self.font.check_stock_bytes(key, payload, allow_trailing_space=False)
        self.rows[kind] += 1
        return payload

    def scan(self, name, raw):
        # Some custom words (including 8492) cannot be decoded by CP932. Mask
        # high bytes in-place for the stock parser, then read the untouched spans.
        masked = raw.translate(_ASCII_MASK_TABLE)
        decode = self.decode
        Text = story.Text
        for p in story.scan(name, masked):
            sep = BREAK if p.kind == "WIN" else b"\r\n"
            text = "\n".join(map(decode, raw[p.begin:p.end].split(sep)))
            yield Text(p.entry, p.kind, p.ordinal, p.begin, p.end, text, p.line_limit, p.voice)

    def script(self, name, source, translations, *, max_rows=None):
        spans = []
        for p in story.scan(name, source):
            value = translations[p.key]
            require(_SPEAKER_FIND_RE.findall(value) == _SPEAKER_FIND_RE.findall(p.source), (p.key, "speaker drift"))
            rows = max_rows
            if self.lang == "kor" and rows is None and p.kind == "MD" and p.line_limit == 4:
                # Only the four-line scrtest99 donor pages may exceed the normal MD grid.
                rows = p.line_limit
            spans.append((p.begin, p.end, self.page(p.key, value, p.kind, max_rows=rows)))
        output = story.replace_spans(source, spans)
        pages = list(self.scan(name, output))
        require(len(pages) == len(spans) and all(output[p.begin:p.end] == data
                for p, (_, _, data) in zip(pages, spans, strict=True)), (self.lang, name, "span drift"))
        return output


def localized_aacc(stock, codec, inputs):
    lang = codec.lang
    values = read_hashed_json(CONTENT / lang / "base" / f"story_{SUFFIX[lang]}.json", inputs)
    seen, files = set(), {}
    scripts = story.read_scripts(stock)
    with stock.batch_reader() as get:
        for key, jp in scripts.items():
            name = key.rsplit("/", 1)[-1]
            pages = list(story.scan(name, jp))
            if not pages:
                continue
            # JP owns WIN controls, including the malformed Steam EN f_ciel prefix.
            # Non-WIN extended-bitmap scenes keep the native English script instructions.
            source = jp
            if lang in ("rus", "fra", "spa") and not name.endswith("_win.txt"):
                source = get("story/battle/eng/" + name)
                require([(p.key, p.voice) for p in story.scan(name, source)] ==
                        [(p.key, p.voice) for p in pages], name)
            files[name] = codec.script(name, source, values)
            seen.update(p.key for p in pages)
    require(len(files) == 224 and len(seen) == 3095 and seen == values.keys(), lang + " AACC coverage")
    return files


# --- Language-Specific Line Wrapping ---


def _chosen_lines(words, best, separator):
    start = 0
    while start < len(words):
        end = best[start][2]
        yield separator.join(words[start:end])
        start = end


def wrap_md(text, advances, limit=MD_WIDTH, *, max_rows=3, last=MD_LAST):
    words = text.replace("\n", " ").split(" ")
    lower_words = [w.lower() for w in words]
    widths = [sum(advances[c] for c in word) for word in words]
    space_w = advances[" "]
    # Minimize line count first, then protect phrases and avoid isolated words.
    best = {len(words): (0, 0, None)}
    for i in reversed(range(len(words))):
        width = 0
        for j in range(i, len(words)):
            width += widths[j] + (space_w if j > i else 0)
            if width > limit + 1e-6:
                break
            rows, cost, _ = best[j + 1]
            tail = rows > 0
            if not tail and width > last + 1e-6:
                continue
            cost += (limit - width) ** 2
            if tail and words[j].endswith((".", "?", "!", ",")):
                cost -= 6400
            if tail and words[j + 1] in _MD_HANGING_PUNCT:
                cost += 100000
            if i and j == i:
                cost += 1_000_000
            if tail and lower_words[j] in _MD_ARTICLES:
                cost += 30000
            if tail and (lower_words[j], lower_words[j + 1].rstrip(".?!,")) in _MD_KEEP_PAIRS:
                cost += 500_000
            if not tail and i and width < 125:
                cost += (125 - width) ** 2 * 2
            candidate = rows + 1, cost, j + 1
            if i not in best or candidate[:2] < best[i][:2]:
                best[i] = candidate
        require(i in best, words[i])
    require(best[0][0] <= max_rows, text)
    return "\n".join(_chosen_lines(words, best, " "))


def wrap_win(text, advances):
    # A speaker change is a hard boundary. Continuations do not repeat
    # the marker, which would change the native portrait control stream.
    groups = _SPEAKER_SPLIT_RE.split(text.replace("■", "\n"))
    lines = []
    for group in groups:
        if not group.strip():
            continue
        marker = group[0] if group[0] in SPEAKERS else ""
        body = group[len(marker):].strip()
        require(body, text)
        lines.extend((marker + wrap_md(body, advances, WIN_WIDTH, max_rows=4, last=WIN_WIDTH)).splitlines())
    require(1 <= len(lines) <= 4, text)
    return "\n".join(lines)


def japanese(text, win, ending):
    # Re-ACT's <base,reading> becomes the AACC postfix ruby syntax.
    text = _REACT_RUBY_RE.sub(r"\1<\2>", text)
    lines = [s for s in text.replace("■", "\n").splitlines() if s.strip()]
    limit = 25 if win else 23
    # Native MD accepts four lines. Preserve the donor's indentation and
    # authored breaks there. XM captions have a three-line window.
    if len(lines) > (3 if ending else 4) or any(len(story.RUBY.sub("", s)) > limit for s in lines):
        cells = _JP_CELL_RE.findall("".join(lines))
        require("".join(cells) == "".join(lines), text)
        lines = ["".join(line) for line in story.wrap_glyphs(cells, limit, lambda _: 1)]
    return lines


# --- Script Compiler, Stock Repairs & Win Banks ---


class Renderer:
    def __init__(self, game, win_font=None, sources=None, *, inputs=None):
        inputs = {} if inputs is None else inputs
        self.bitmaps = {lang: BitmapText(lang, inputs) for lang in NEW_LANGS}
        self.win_font = win_font or WinFont(game)
        self.advances = md_advances(self.win_font)
        self.win_advances = md_advances(self.win_font, win=True)
        self.codec = installed_encoding(game, sources=sources)
        coverage = self.codec.coverage
        require(MOD / coverage["pack_directory"] == PACK, "active pack changed")
        self.latin = DialogueLatin(self.codec.font_files, coverage["compact_latin_codes"],
                                   coverage["latin_runs"], CHINESE_FACE)
        self.latin.load_word_spaces(DATA)

    def compile(self, name, script, lang, texts, *, compact_latin=True):
        win = name.endswith("_win.txt")
        sep = BREAK if win else b"\r\n"
        parts = script.graph.split(b"@")
        out = bytearray(parts[0])
        for key, tail in zip(script.keys, parts[1:], strict=True):
            text = texts[script.group][lang][key]
            if lang == "eng" and name != "test.txt":
                if win:
                    text = wrap_win(text, self.win_advances)
                    self.win_font.check(key, english(text).replace("\n", "■"))
                elif name.endswith("_ending.txt"):
                    text = wrap_md(text, self.advances, XM_WIDTH)
                else:
                    text = wrap_md(text, self.advances)
            if lang in self.bitmaps:
                kind = "WIN" if win else "XM" if name.endswith("_ending.txt") else "MD"
                out.extend(self.bitmaps[lang].page(key, text, kind))
            elif lang == "zh":
                lines = (story.wrap_win_quote(story.to_fullwidth_dialogue(text)) if win else
                         story.wrapped_lines(text, name.endswith("_ending.txt")))
                # Legacy WIN reflow can insert an ASCII word space.
                out.extend(sep.join(b" ".join(self.codec.encode(part) for part in line.split(" "))
                                    for line in lines))
            else:
                lines = english(text).splitlines() if lang == "eng" else japanese(text, win, name.endswith("_ending.txt"))
                out.extend(sep.join(line.encode("cp932") for line in lines))
            out.extend(tail)
        raw = bytes(out)
        if lang == "zh" and compact_latin:
            raw = self.latin.script(name, raw)
            require(not self.latin.new_runs, self.latin.new_runs)
        return format_wins(name, raw, lang) if win and lang in ("jpn", "zh") else raw


def _format_wins_with_count(name, raw, lang):
    require(lang != "eng", "Official Steam EN WIN must never be re-wrapped")
    edits = []
    nonempty = 0
    for page in story.scan(name, raw):
        # Preserve donor byte codes, including compact Chinese Latin tiles.
        body = raw[page.begin:page.end]
        if lang == "zh":
            body = body.replace(b" ", b"")
        else:
            body = BREAK.join(line.rstrip(b" ") for line in body.split(BREAK))
        if body:
            nonempty += 1
        edits.append((page.begin, page.end, body))
    return story.replace_spans(raw, edits), nonempty


def format_wins(name, raw, lang):
    return _format_wins_with_count(name, raw, lang)[0]


def repair(jp, en, rules):
    """Apply ONLY the two genuine stock Steam EN technical repairs at the raw byte level."""
    if "f_ciel_win.txt" in en:
        name = "f_ciel_win.txt"
        template = list(story.scan(name, jp[name]))
        records = list(re.finditer(rb"(?m)^ *\d+[ \t]+\d+[ \t]+[^\r\n]+", en[name]))
        require(len(records) == len(template) == 18, name)
        spans = []
        for i, (row, page, spec) in enumerate(zip(records, template, rules["eng/" + name]["diff"], strict=True)):
            fields = list(map(int, page.voice.split()))
            prefix, body = re.fullmatch(rb"( *\d+ +\d+ +)(.+)", row[0]).groups()
            require(spec["before"] == row[0].decode("cp932") and spec["fields"] == fields and
                    list(map(int, prefix.split())) == fields[:2], page.key)
            if i == 17:
                require(fields == [17, 0, 1] and body.startswith("Ｉ".encode("cp932")), page.key)
            else:
                require(fields[2] in (0, 1) and body[:2] == "０１"[fields[2]].encode("cp932"), page.key)
                body = body[2:]
            after = prefix + str(fields[2]).encode("ascii") + b"\t" + body
            require(after.decode("cp932") == spec["after"], page.key)
            spans.append((row.start(), row.end(), after))
        en[name] = story.replace_spans(en[name], spans)
        require(b"\xee\xfb" not in en[name] and b"\xee\xfc" not in en[name], name)
    if "riesex_win.txt" in en:
        name, ref = "riesex_win.txt", "ries_win.txt"
        spec = rules["eng/riesex_win.txt:WIN:36"]
        pages = [list(story.scan(n, bank[n]))[35] for bank in (jp, en) for n in (name, ref)]
        for p in pages:
            require(p.ordinal == 36 and p.voice.split() == ["10", "0", "0", "Ries_W0AA21.adx"], p.key)
        require(all(digest(p.source.rstrip().encode()) == spec["jp_rstrip_utf8_sha256"]
                    for p in pages[:3]), name)
        before, after = pages[2:]
        require((before.source, after.source) == (spec["before"], spec["after"]), name)
        en[name] = story.replace_spans(en[name], [(before.begin, before.end, en[ref][after.begin:after.end])])
        require(b"\xee\xfb" not in en[name] and b"\xee\xfc" not in en[name], name)


def win_bank(pack, prefix, overrides=None):
    """Read WIN scripts in archive order. Localized entries never read the donor twice."""
    overrides = {} if overrides is None else overrides
    with pack.batch_reader() as get:
        return {
            name[len(prefix):]: overrides[name] if name in overrides else get(name)
            for name in pack.entries
            if name.startswith(prefix) and name.endswith("_win.txt")
        }


def aacc(stock, inputs, game=GAME, font=None, rules=None, *, localized=None):
    from base_zh_updates import build_zh_story_overrides
    for name in ("story_corrections.json", "story_lore_review.json"):
        inputs[f"source/data/{name}"] = sha256_file(DATA / name)
    zh_overrides = build_zh_story_overrides(game)
    banks = {}
    for lang in LANGS:
        if lang in NEW_LANGS:
            compiled = localized[lang] if localized is not None else localized_aacc(stock, BitmapText(lang, inputs), inputs)
            banks[lang] = {name: compiled.get(name, raw) for name, raw in banks["jpn"].items()}
            continue
        source = session_packs().open(PACK / "0007.p") if lang == "zh" else stock
        prefix = "story/battle/" + ("eng" if lang == "eng" else "jpn") + "/"
        banks[lang] = win_bank(source, prefix, zh_overrides if lang == "zh" else None)
        for name, raw in banks[lang].items():
            inputs[f"{lang}/0007.p/{prefix}{name}"] = digest(raw)
    require(len(banks["jpn"]) == 38 and all(b.keys() == banks["jpn"].keys() for b in banks.values()),
            "AACC win inventory")
    if rules is None:
        rules = read_json(DATA / "boss_rush_fixes.json")["wins"]
    repair(banks["jpn"], banks["eng"], rules)
    win_font = font or WinFont(game)
    result = {}
    for lang, bank in banks.items():
        wins = result[lang] = {}
        for name, raw in bank.items():
            actor = name.removesuffix("_win.txt")
            # Malformed old-style G Chaos contains Ciel dialogue. Only MBAC can supply it.
            if actor in ("gakiha", "g_chaos"):
                require(not legacy._parse_win_entries(raw), name)
                wins[actor] = []
                continue
            if lang in NEW_LANGS:
                # Custom carrier words such as 8492 are not CP932 text.
                scan_count = len(result["jpn"][actor])
            elif lang != "eng":
                raw, scan_count = _format_wins_with_count(name, raw, lang)
            else:
                scan_count = sum(1 for _ in story.scan(name, raw))
            rows = legacy._parse_win_entries(raw)
            require(len(rows) == scan_count, name)
            wins[actor] = []
            for idx, (*control, text) in enumerate(rows, 1):
                if lang == "eng":
                    text = strip_raw_win_tail(text)
                    win_font.check_stock_bytes(f"{name}:WIN:{idx}", text, allow_trailing_space=False)
                elif lang == "jpn":
                    value = text.decode("cp932").rstrip(" ").removesuffix("\\").removesuffix("■")
                    text = value.encode("cp932")
                wins[actor].append((*control, text))
        require(sum(map(len, wins.values())) == 864, lang)
    return result


# --- Versus Roster Builder ---


@dataclass(frozen=True)
class Event:
    source: str
    actor: str
    ordinal: int
    opponent: int
    condition: int
    flag: int
    cue: str
    occurrence: int


def roster(controls):
    """Select and cap rows without access to text (including translated bytes)."""
    names = set().union(*(bank.keys() for bank in controls.values()))
    names.update(alias for _, alias in WIN_ALIASES)
    tables, dropped = {}, {}
    for name in sorted(names):
        specific, generic = [], []
        for mode, bank in controls.items():
            actor = WIN_ALIASES.get((mode, name), name)
            seen = Counter()
            for i, (opp, cond, flag, cue) in enumerate(bank.get(actor, []), 1):
                if opp != 255 and cond & 3:
                    continue
                targets = [opp]
                if mode != "aacc" and opp in ALIASES:
                    targets.append(ALIASES[opp])
                for target in targets:
                    key = target, cond, flag, cue.decode("ascii")
                    seen[key] += 1
                    bucket = generic if target == 255 else specific
                    bucket.append(Event(mode, actor, i, *key, seen[key]))
        require(len(specific) <= 99, name)
        generic.sort(key=lambda e: e.cue.lower() in SILENT)
        room = 99 - len(specific)
        tables[name] = specific + generic[:room]
        if len(generic) > room:
            dropped[name] = [vars(e) for e in generic[room:]]
    tables["common"] = tables["arc"]
    require(len(tables) == 42 and not tables["gakiha"], "VS coverage")
    return tables, dropped


def build_vs(banks, files):
    def controls(lang):
        return {mode: {actor: [row[:4] for row in rows] for actor, rows in bank[lang].items()}
                for mode, bank in banks.items()}

    jp = controls("jpn")
    require(all(controls(lang) == jp for lang in LANGS if lang != "jpn"), "unaligned source win rows")
    tables, dropped = roster(jp)
    for actor, events in tables.items():
        prefixes = [f"{e.opponent:3} {e.condition:2} {e.flag:2}\t{e.cue} ".encode("ascii") for e in events]
        expected_controls = [(e.opponent, e.condition, e.flag, e.cue.encode("ascii")) for e in events]
        for lang in LANGS:
            lines = [
                prefix + banks[e.source][lang][e.actor][e.ordinal - 1][4]
                for e, prefix in zip(events, prefixes)
            ]
            content = b"\r\n".join([*lines, b"END", b""])
            files[f"{lang}/vs/{actor}_win.txt"] = content
            parsed = legacy._parse_win_entries(content)
            require([r[:4] for r in parsed] == expected_controls, (actor, lang, "VS control mismatch"))
    old = PACK / "loose/story/battle/vs"
    previous = {k: len(legacy._parse_win_entries((old / (k + "_win.txt")).read_bytes())) for k in tables}
    return {"previous_zh_rows": previous, "tables": {k: [vars(e) for e in v] for k, v in tables.items()},
            "trimmed_generic": dropped, "rows": sum(map(len, tables.values()))}


# --- Extra Art, G-Chaos PAT & Stage Titles ---


def extra_art(files, game, output, inputs):
    # Both standalone renderers also create a review sheet. Isolate them
    # from prior builds so a missing plate can never survive from disk.
    output.mkdir(parents=True, exist_ok=True)
    labels = {k.removeprefix("eng/mbac/art/") for k in files if k.startswith("eng/mbac/art/")}
    stages = {k for k in labels if k.startswith("grp/bgselect/")}
    cards = {f"grp/nextstage_aa/bg_name/map_bg00{Path(k).stem[-2:]}.dds" for k in stages}
    require(len(labels) == 32 and len(stages) == len(cards) == 24, "MBAC stage set")
    generated = {}
    with TemporaryDirectory(dir=output) as temp:
        root = Path(temp)
        for name in stages:
            key = "eng/mbac/art/" + name
            dest = root / key
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(files[key])
        for lang, builder, expected in (("jpn", build_jpn_extra_art, labels | cards),
                                         ("eng", build_eng_extra_art, labels)):
            script = Path(builder.__file__).resolve()
            source = script.relative_to(MOD).as_posix()
            inputs[source] = sha256_file(script)
            with redirect_stdout(sys.stderr):
                builder.build(game, root, packs=session_packs())
            review = f"review_{lang}_extra_art.png"
            files[review] = (root / review).read_bytes()
            folder = root / lang / "mbac/art"
            actual = relative_files(folder)
            require(actual == expected, (lang, "art inventory", actual ^ expected))
            for name in sorted(actual):
                key = f"{lang}/mbac/art/{name}"
                data = (folder / name).read_bytes()
                if lang == "eng" and name in stages:
                    require(data == files[key], key)
                else:
                    files[key] = data
                    generated[key] = source
        # Stock Steam English renders Japanese map_bg00XX.dds as the top NextStage banner
        # alongside English map_bg01/map_bg02. Supply the 24 extended map_bg00XX plates to eng
        # so NextStage never falls back to NULL (22 stages) or stale stock JP (stages 55/58).
        jpn_source = Path(build_jpn_extra_art.__file__).resolve().relative_to(MOD).as_posix()
        for name in sorted(cards):
            src_key = f"jpn/mbac/art/{name}"
            dst_key = f"eng/mbac/art/{name}"
            files[dst_key] = files[src_key]
            generated[dst_key] = jpn_source
    return generated


def g_chaos_pats(files, inputs):
    script = Path(ex_cutscene_texture.__file__).resolve()
    jp_page = MOD / "source/content/jpn/mbac/chaos_m00_jp.png"
    en_mask = MOD / "source/content/eng/mbac/chaos_m00_en_mask.png"
    zh_pat = EXTRA / "data/g_chaos.pat"
    for path in (script, jp_page, en_mask, zh_pat):
        inputs[path.relative_to(MOD).as_posix()] = sha256_file(path)
    built = ex_cutscene_texture.build_trilang_g_chaos(zh_pat.read_bytes(), jp_page, en_mask)
    for lang in ("jpn", "eng", "zh"):
        files[f"{lang}/mbac/data/g_chaos.pat"] = built[lang]
    for lang in NEW_LANGS:
        raw = files[f"{lang}/mbac/data/g_chaos.pat"]
        require(ex_cutscene_texture.apply_page(raw, ex_cutscene_texture.extract_page(built["jpn"]))
                == built["jpn"], lang + " non-lettering PAT bytes changed")


def stage_titles(files, graphics, inputs):
    """Keep the frozen donor audit, then sign fresh English artwork for v2."""
    script = Path(prepare_stage_titles.__file__).resolve()
    source = script.relative_to(MOD).as_posix()
    inputs[source] = sha256_file(script)
    inputs["source/patch/ui_textures.py"] = sha256_file(MOD / "source/patch/ui_textures.py")
    with graphics.batch() as batch:
        return _stage_titles(files, batch, source)


def _stage_titles(files, graphics, source):
    labels = {}
    shared = dict(prepare_stage_titles.roundcall_titles(graphics))
    for stage in sorted(prepare_stage_titles.TITLES):
        titles = prepare_stage_titles.english_titles(graphics, stage)
        label = f"eng/mbac/art/grp/bgselect/chr_stsel{stage:02}.dds"
        require(label in files, label)
        files[label] = titles[f"grp/bgselect/stsel_en/chr_stsel_en{stage:02}.dds"]
        labels[label] = source
        short = f"grp/nextstage_aa/bg_name/map_bg02{stage:02}.png"
        shared[short] = titles[short]
        # Keep the seven non-variant 01 plates from the reviewed donor set.
        if stage in prepare_stage_titles.VARIANT_STAGES:
            card = f"grp/nextstage_aa/bg_name/map_bg01{stage:02}.dds"
            shared[card] = titles[card]
    require(len(labels) == 24 and len(shared) == 24 + 17 + 23, "English stage title inventory")
    for key, data in shared.items():
        target = "common/base/" + key
        require(target not in files, target)
        files[target] = data
    return labels


def art(files, stock, graphics, game, output, inputs):
    # Visually reviewed in pairs. The JP-named bank is entirely localized,
    # including bilingual Chinese/Latin next-stage names. Do not ship it as JP.
    audit = {"donors": [], "labels": [], "ui": [], "previews": [], "needs_jpn_relettering": []}
    dds_meta = {}
    for folder, ja, en, count in (("story/st_name", "jpn", "eng", 6),
                                  ("grp/nextstage_aa/c_name", "jpn", "eng", 2),
                                  ("grp/bgselect", "stsel_jp", "stsel_en", 24)):
        base = EXTRA / folder
        sources = sorted((base / ja).glob("*.dds"))
        require(len(sources) == len(list((base / en).glob("*.dds"))) == count, folder)
        for path in sources:
            other = base / en / path.name.replace("stsel_jp", "stsel_en")
            entry = path.relative_to(EXTRA).as_posix()
            original = stock if folder.startswith("story") else graphics
            require(entry not in original.entries, f"stock JP available for review: {entry}")
            logical = folder + "/" + path.name.replace("stsel_jp", "stsel")
            for lang, source in (("zh", path), ("eng", other)):
                data = source.read_bytes()
                sha = digest(data)
                region = opening(data).getbbox()
                dds_meta[id(data)] = (data, sha, region)
                dest = f"{lang}/mbac/art/{logical}"
                files[dest] = data
                audit["donors"].append(dict(source=source.relative_to(EXTRA).as_posix(),
                                            locale=lang, output=dest, sha256=sha,
                                            region=region))
    for path in sorted((EXTRA / "grp/bgselect/stsel_view").glob("*")):
        audit["previews"].append(dict(source=path.relative_to(EXTRA).as_posix(),
                                      sha256=sha256_file(path), category="stage preview"))
    for mode in ("mbac", "react"):
        for path in sorted((EXTRA / f"ui_{mode}").glob("*")):
            data = path.read_bytes()
            region = None
            if path.name == "staffroll.txt":
                category = "staff roll layout"
            elif _ED_STAFF_RE.fullmatch(path.name):
                category = "Japanese staff credits, retain original attribution"
                region = opening(data).getbbox()
            elif path.name == "ed_stafflogo.bmp":
                category = "credit logo atlas"
                region = opening(data).getbbox()
            elif path.name == "c_sel00.png":
                category = "English character select labels and digits"
                region = opening(data).getbbox()
            else:
                category = "portrait" if path.name.startswith("win_chara") else "background"
            audit["ui"].append(dict(source=path.relative_to(EXTRA).as_posix(), category=category,
                                    sha256=digest(data), text_or_atlas_bounds=region))
    inspected = sorted((row["source"], row["sha256"]) for group in ("donors", "ui", "previews")
                       for row in audit[group])
    require(digest(dump(inspected)) == "e3dbf963e6145b3cff1145c7e840bab64850d20c908f6c3063c0653fa61e9d11",
            "art inventory changed, repeat visual review")
    sources = {r["output"]: r["source"] for r in audit["donors"]}
    sources.update(extra_art(files, game, output, inputs))
    sources.update(stage_titles(files, graphics, inputs))
    names = {l: read_json(CONTENT / l / "mbac/art_names.json") for l in NEW_LANGS}
    for row, data in localized_art(inputs, dict(mbac_stages=48, mbac_story=6, mbac_map=2, mbac_pat=1)):
        key = row["rel_path"]
        lang = key.split("/")[0]
        require(key.startswith(f"{lang}/mbac/") and key not in files, key)
        files[key] = data
        if row["group"] == "mbac_pat":
            require(row["labels"] == names[lang]["g_chaos_pat"], key)
        else:
            sources[key] = "i18n_5lang_art/apm_vs_eboss_legacy/" + key
    for key in sorted(sources):
        data = files[key]
        cached = dds_meta.get(id(data))
        if cached is not None and cached[0] is data:
            _, sha, region = cached
        else:
            sha, region = digest(data), opening(data).getbbox()
            dds_meta[id(data)] = (data, sha, region)
        require(region, key)
        audit["labels"].append(dict(locale=key.split("/")[0], output=key, sha256=sha,
                                    region=region, source=sources[key]))
    return audit


# --- Main Build Entry Point ---


@encoding_session()
def build(game, output):
    packs = session_packs()
    stock = packs.open(game / "0007.p")
    inputs, sources = {}, {}
    templates = sources[legacy.TEMPLATES_PATH] = read_hashed_json(legacy.TEMPLATES_PATH, inputs)
    rules = read_hashed_json(DATA / "boss_rush_fixes.json", inputs)["wins"]
    texts = translations(inputs, sources)
    routes, scripts = adapt(stock, templates, sources)
    # The donor explicitly puts four test pages after ED. Account for them
    # in all locales without adding unreachable dialogue to the live scene.
    tests = [f"XNECHAOS04.TXT:MD:{i}" for i in range(26, 30)]
    require("ここからテスト" in templates["mbac"]["XNECHAOS04.TXT"].split("\nED", 1)[1], tests)
    coverage = {group: Counter() for group in texts}
    for script in scripts.values():
        coverage[script.group].update(script.keys)
    coverage["mbac"].update(tests)
    for group, table in texts.items():
        require(coverage[group] == Counter(table["jpn"].keys()), group)
    files, origins = {}, {}
    for (mode, name), data in routes.items():
        files[f"common/{mode}/routes/{name}"] = data
    renderer = Renderer(game, sources=sources, inputs=inputs)
    localized = {lang: localized_aacc(stock, renderer.bitmaps[lang], inputs) for lang in NEW_LANGS}
    for lang, scenes in localized.items():
        for name, raw in scenes.items():
            files[f"{lang}/base/story/battle/{name}"] = raw
    banks = {"aacc": aacc(stock, inputs, game, renderer.win_font, rules, localized=localized),
             **{m: {l: {} for l in LANGS} for m in templates}}
    for (mode, name), script in scripts.items():
        names = [name]
        if name.startswith("xnechaos"):
            names.append(name.replace("xnechaos", "nechaosex"))
        if name == "arc_win.txt":
            names.append("common_win.txt")
        for dest in names:
            origins[f"{mode}/{dest}"] = dict(source=script.origin, group=script.group, keys=script.keys,
                                              alias_of=name if name != dest else None)
        for lang in LANGS:
            raw = renderer.compile(name, script, lang, texts)
            if lang in NEW_LANGS:
                parsed = list(renderer.bitmaps[lang].scan(name, raw))
                require(len(parsed) == len(script.keys), (lang, name, "legacy page count"))
            if name.endswith("_win.txt"):
                actor = name.removesuffix("_win.txt")
                banks[mode][lang][actor] = legacy._parse_win_entries(raw)
                apply = (legacy.apply_mbac_arcade_win_expressions if mode == "mbac"
                         else legacy.apply_react_arcade_win_expressions)
                raw = apply(actor, raw)
            for dest in names:
                files[f"{lang}/{mode}/scripts/{dest}"] = raw
    test_hashes = {}
    # Compile the donor's post-ED test text for coverage only.
    test_graph = Script("mbac", b"MD 0 1\r\n@\\\r\n" * len(tests), tests, "test")
    for lang in LANGS:
        # Test-only No.1 has no packed Latin tile in the installed font.
        encoded = renderer.compile("test.txt", test_graph, lang, texts, compact_latin=False)
        require(len(list(story.scan("test.txt", encoded))) == len(tests), "test text coverage")
        test_hashes[lang] = digest(encoded)
    vs = build_vs(banks, files)
    files["art_audit.json"] = dump(art(files, stock, packs.open(game / "0003.p"), game, output, inputs))
    g_chaos_pats(files, inputs)
    counts = Counter(key.rsplit("/", 1)[0] for key in files if key.endswith(".txt"))
    revised = sorted(p.name for p in (EXTRA / "arcade_revised/story/battle/react").glob("*.txt"))
    metrics = {lang: dict(encoding="bitmap-" + lang, max_width=codec.max_width, pages=codec.rows)
               for lang, codec in renderer.bitmaps.items()}
    manifest = dict(schema=2, counts=counts, inputs=inputs, scripts=origins, vs=vs, bitmap_text=metrics,
                    react_revised=revised, mbac_stage_overrides=sorted(p.name for p in
                        (EXTRA / "arcade_stages/mbac/story/battle/mbac").glob("*_table.txt")),
                    stock_repairs={"eng/f_ciel_win.txt": 18, "eng/riesex_win.txt:WIN:36": 1},
                    stock_exclusions={"gakiha": "intentional-empty", "g_chaos": "wrong actor"},
                    after_ed_test_only=tests, test_text_sha256=test_hashes, react_timebase_hz=60, excluded_templates=[],
                    files={key: dict(sha256=digest(data), size=len(data)) for key, data in sorted(files.items())})
    files[MANIFEST] = dump(manifest)
    unexpected = [p for p in output.rglob("*") if p.is_file() and p.relative_to(output).as_posix() not in files
                  and not (p.parent == output and p.name in REVIEWS and not p.is_symlink()
                           and sha256_file(p) == REVIEWS[p.name])]
    require(not unexpected, f"unmanaged output files: {unexpected[:3]}")
    for key, raw in files.items():
        dest = output / key
        require(dest.resolve().is_relative_to(output.resolve()), dest)
        dest.parent.mkdir(parents=True, exist_ok=True)
        dest.write_bytes(raw)
    print(json.dumps(dict(counts=counts, vs_rows=vs["rows"], files=len(files),
                          manifest_sha256=digest(files[MANIFEST])), indent=2))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args()
    build(args.game, args.output)
