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
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True

import legacy_stories as legacy
import react_endings
import story
from asset_io import DATA, MOD, read_json, require as _require, sha256_bytes as digest, sha256_file
from build_react_ending_subtitles import encoding_session, installed_encoding
from filepac import FilePac
from font_cn import english_layout, index
from latin_text import DialogueLatin
from textures import CHINESE_FACE, opening

sys.path.insert(0, str(MOD / "tools/builders"))
import build_eng_extra_art
import build_jpn_extra_art
import ex_cutscene_texture

GAME = Path(r"G:\SteamLibrary\steamapps\common\MELTY BLOOD Actress Again Current Code")
OUTPUT = MOD / ".build/work/legacy_arcades_v2"
PACK = MOD / "packs/8eed505cef594c3d1c01"
EXTRA = MOD / "extra"
LANGS = ("jpn", "eng", "zh")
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


def require(ok, context):
    _require(ok, context)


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
        for lang, suffix in zip(LANGS, ("jp", "en", "zh")):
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
             if (m := re.search(r"story/st_face/st_face(\d+)_(\d+)\.dds$", name))}
    require(faces, "stock portraits")
    routes, scripts = {}, {}
    for mode, templates_in_mode in templates.items():
        mbac = mode == "mbac"
        for src, raw in sorted(templates_in_mode.items()):
            slots = Slots()
            if mbac:
                name = re.sub(r"(\d\d)\.txt$", lambda m: f"{int(m[1])+1:02}.txt", src.lower())
            else:
                if src == "WINDOW01.EX3":
                    continue  # window resource, not a route
                actor, suffix = re.fullmatch(r"([A-Z_&]+?)(\d\d|_START|_TABLE)\.EX3", src).groups()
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


def english(text):
    # CP932 EEFB/EEFC (stock straight quotes) have no fontl_eng glyph.
    text = story.to_fullwidth_dialogue(text).replace("＇", "’")
    return re.sub("＂", lambda m: "“" if not m.start() or text[m.start()-1] in "　（■\n①②③④⑤" else "”", text)


# MD has 600 usable pixels. Reserve 40 for the page marker and rounding.
MD_WIDTH = 560


def md_advances(font):
    advance = font.advance if isinstance(font, WinFont) else english_layout(font)[2]
    # MBAA maps Latin text to F040..F09E at 85% scale. Curly quotes
    # can use the JIS fallback, so budget a whole cell for each.
    bank = advance[0x6f40:0x6f40+95]
    require(len(bank) == 95 and all(bank), "English MD advances")
    return {chr(i): 24 if chr(i) in ("'", '"') else w * .85
            for i, w in enumerate(bank, 32)}


WIN_WIDTH = 600
SPEAKERS = "①②③④⑤"
SPEAKER_BYTES = {c.encode("cp932") for c in SPEAKERS}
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


class WinFont:
    def __init__(self, game, font=None):
        if font is None:
            font = FilePac(game / "0004.p").read("fontl_eng.fnt")
        self.count, self.table, self.advance = english_layout(font)

    def width(self, line):
        total = 0
        for c in line[1:] if line[:1] and line[0] in SPEAKERS else line:
            raw = c.encode("cp932")
            require(len(raw) == 2, (line, c))
            slot = index(raw)
            require(self.table[slot] < self.count and self.advance[slot], (line, raw.hex()))
            total += self.advance[slot]
        return total

    def check(self, key, text):
        lines = text.split("■")
        require(len(lines) <= 4, key)
        for line in lines:
            require(line.strip(SPEAKERS + "　") and len(line.encode("cp932")) <= 100
                    and self.width(line) <= WIN_WIDTH, (key, line))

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
            tex_px = 0
            for tok in tokens:
                require(tok not in SPEAKER_BYTES, (key, "mid-line speaker marker"))
                require(len(tok) == 2, (key, f"non-2B stock WIN token {tok.hex()}"))
                word = (tok[0] << 8) | tok[1]
                if word == 0xFA57:
                    # Stock straight double quote: 0x50D560 returns cleanly as a 0px no-op.
                    continue
                mapped = STOCK_ENG_REMAP.get(word, word)
                slot = index(mapped.to_bytes(2, "big"))
                require(self.table[slot] < self.count and self.advance[slot],
                        (key, tok.hex(), hex(mapped)))
                tex_px += self.advance[slot]
            draw_px = tex_px * 0.8
            require(tex_px <= 992 and draw_px <= WIN_WIDTH, (key, tex_px, draw_px))
            max_draw = max(max_draw, draw_px)
        return max_draw


def _chosen_lines(words, best, separator):
    start = 0
    while start < len(words):
        end = best[start][2]
        yield separator.join(words[start:end])
        start = end


def wrap_md(text, advances):
    words = text.replace("\n", " ").split(" ")
    widths = [sum(advances[c] for c in word) for word in words]
    # Minimize line count first, then protect phrases and avoid isolated words.
    best = {len(words): (0, 0, None)}
    for i in reversed(range(len(words))):
        width = 0
        for j in range(i, len(words)):
            width += widths[j] + (advances[" "] if j > i else 0)
            if width > MD_WIDTH:
                break
            rows, cost, _ = best[j + 1]
            tail = rows > 0
            if tail:
                cost += (MD_WIDTH - width) ** 2
                if words[j].endswith((".", "?", "!")):
                    cost -= 6400
            if i and j == i:
                cost += 1_000_000
            if tail and words[j].lower() in {"a", "an", "the", "my", "your", "our", "their"}:
                cost += 30000
            if tail and (words[j].lower(), words[j+1].lower().rstrip(".?!,")) in {
                    ("playing", "human"), ("qualifying", "round")}:
                cost += 500_000
            if not tail and i and width < 125:
                cost += (125 - width) ** 2 * 2
            candidate = rows + 1, cost, j + 1
            if i not in best or candidate[:2] < best[i][:2]:
                best[i] = candidate
        require(i in best, words[i])
    require(best[0][0] <= 3, text)
    return "\n".join(_chosen_lines(words, best, " "))


def japanese(text, win, ending):
    # Re-ACT's <base,reading> becomes the AACC postfix ruby syntax.
    text = re.sub(r"<([^,<>]+),([^<>]+)>", r"\1<\2>", text)
    lines = [s for s in text.replace("■", "\n").splitlines() if s.strip()]
    limit = 25 if win else 23
    # Native MD accepts four lines. Preserve the donor's indentation and
    # authored breaks there. XM captions have a three-line window.
    if len(lines) > (3 if ending else 4) or any(len(story.RUBY.sub("", s)) > limit for s in lines):
        cells = re.findall(r"[^<>](?:<[^<>]+>)?", "".join(lines))
        require("".join(cells) == "".join(lines), text)
        lines = ["".join(line) for line in story.wrap_glyphs(cells, limit, lambda _: 1)]
    return lines


class Renderer:
    def __init__(self, game, win_font=None, sources=None):
        self.win_font = win_font or WinFont(game)
        self.advances = md_advances(self.win_font)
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
            if lang == "eng" and ":MD:" in key and not name.endswith("_ending.txt") and name != "test.txt":
                text = wrap_md(text, self.advances)
            if lang == "zh":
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
        return format_wins(name, raw, lang) if win and lang != "eng" else raw


def format_wins(name, raw, lang):
    require(lang != "eng", "Official Steam EN WIN must never be re-wrapped")
    edits = []
    for page in story.scan(name, raw):
        # Preserve donor byte codes, including compact Chinese Latin tiles.
        body = raw[page.begin:page.end]
        if lang == "zh":
            body = body.replace(b" ", b"")
        else:
            body = BREAK.join(line.rstrip(b" ") for line in body.split(BREAK))
        edits.append((page.begin, page.end, body))
    return story.replace_spans(raw, edits)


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


def aacc(stock, inputs, game=GAME, font=None, rules=None):
    from base_zh_updates import build_zh_story_overrides
    for name in ("story_corrections.json", "story_lore_review.json"):
        inputs[f"source/data/{name}"] = sha256_file(DATA / name)
    zh_overrides = build_zh_story_overrides(game)
    banks = {}
    for lang in LANGS:
        source = FilePac(PACK / "0007.p") if lang == "zh" else stock
        prefix = "story/battle/" + ("eng" if lang == "eng" else "jpn") + "/"
        banks[lang] = {n[len(prefix):]: zh_overrides[n] if lang == "zh" and n in zh_overrides else source.read(n)
                       for n in source.entries
                       if n.startswith(prefix) and n.endswith("_win.txt")}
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
            if lang != "eng":
                raw = format_wins(name, raw, lang)
            rows = legacy._parse_win_entries(raw)
            require(len(rows) == len(list(story.scan(name, raw))), name)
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
    require(controls("eng") == jp == controls("zh"), "unaligned source win rows")
    tables, dropped = roster(jp)
    for actor, events in tables.items():
        for lang in LANGS:
            lines = []
            for e in events:
                text = banks[e.source][lang][e.actor][e.ordinal - 1][4]
                prefix = f"{e.opponent:3} {e.condition:2} {e.flag:2}\t{e.cue} ".encode("ascii")
                lines.append(prefix + text)
            files[f"{lang}/vs/{actor}_win.txt"] = b"\r\n".join([*lines, b"END", b""])
    old = PACK / "loose/story/battle/vs"
    previous = {k: len(legacy._parse_win_entries((old / (k + "_win.txt")).read_bytes())) for k in tables}
    return {"previous_zh_rows": previous, "tables": {k: [vars(e) for e in v] for k, v in tables.items()},
            "trimmed_generic": dropped, "rows": sum(map(len, tables.values()))}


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
            inputs[source] = digest(script.read_bytes())
            with redirect_stdout(sys.stderr):
                builder.build(game, root)
            review = f"review_{lang}_extra_art.png"
            files[review] = (root / review).read_bytes()
            folder = root / lang / "mbac/art"
            actual = {p.relative_to(folder).as_posix() for p in folder.rglob("*") if p.is_file()}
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
    for lang in LANGS:
        files[f"{lang}/mbac/data/g_chaos.pat"] = built[lang]


def art(files, stock, graphics, game, output, inputs):
    # Visually reviewed in pairs. The JP-named bank is entirely localized,
    # including bilingual Chinese/Latin next-stage names. Do not ship it as JP.
    audit = {"donors": [], "labels": [], "ui": [], "previews": [], "needs_jpn_relettering": []}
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
                dest = f"{lang}/mbac/art/{logical}"
                files[dest] = data
                audit["donors"].append(dict(source=source.relative_to(EXTRA).as_posix(),
                                            locale=lang, output=dest, sha256=digest(data),
                                            region=opening(data).getbbox()))
    for path in sorted((EXTRA / "grp/bgselect/stsel_view").glob("*")):
        audit["previews"].append(dict(source=path.relative_to(EXTRA).as_posix(),
                                      sha256=digest(path.read_bytes()), category="stage preview"))
    for mode in ("mbac", "react"):
        for path in sorted((EXTRA / f"ui_{mode}").glob("*")):
            data = path.read_bytes()
            region = None
            if path.name == "staffroll.txt":
                category = "staff roll layout"
            elif re.fullmatch(r"ed_staff\d+.png", path.name):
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
    for key in sorted(sources):
        data = files[key]
        region = opening(data).getbbox()
        require(region, key)
        audit["labels"].append(dict(locale=key.split("/")[0], output=key, sha256=digest(data),
                                    region=region, source=sources[key]))
    return audit


@encoding_session()
def build(game, output):
    stock = FilePac(game / "0007.p")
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
    renderer = Renderer(game, sources=sources)
    banks = {"aacc": aacc(stock, inputs, game, renderer.win_font, rules),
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
    files["art_audit.json"] = dump(art(files, stock, FilePac(game / "0003.p"), game, output, inputs))
    g_chaos_pats(files, inputs)
    counts = Counter(key.rsplit("/", 1)[0] for key in files if key.endswith(".txt"))
    revised = sorted(p.name for p in (EXTRA / "arcade_revised/story/battle/react").glob("*.txt"))
    manifest = dict(schema=2, counts=counts, inputs=inputs, scripts=origins, vs=vs,
                    react_revised=revised, mbac_stage_overrides=sorted(p.name for p in
                        (EXTRA / "arcade_stages/mbac/story/battle/mbac").glob("*_table.txt")),
                    stock_repairs={"eng/f_ciel_win.txt": 18, "eng/riesex_win.txt:WIN:36": 1},
                    stock_exclusions={"gakiha": "intentional-empty", "g_chaos": "wrong actor"},
                    after_ed_test_only=tests, test_text_sha256=test_hashes, react_timebase_hz=60, excluded_templates=["WINDOW01.EX3"],
                    files={key: dict(sha256=digest(data), size=len(data)) for key, data in sorted(files.items())})
    files[MANIFEST] = dump(manifest)
    unexpected = [p for p in output.rglob("*") if p.is_file() and p.relative_to(output).as_posix() not in files
                  and not (p.parent == output and p.name in REVIEWS and not p.is_symlink()
                           and digest(p.read_bytes()) == REVIEWS[p.name])]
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
