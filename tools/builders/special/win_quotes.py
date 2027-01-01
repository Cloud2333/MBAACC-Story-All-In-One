"""Build the four independent WIN banks, with provenance and offline media checks."""
from __future__ import annotations

from collections import Counter, defaultdict
from concurrent.futures import ThreadPoolExecutor
from io import BytesIO
from pathlib import Path
import re
import struct

import numpy as np
from PIL import Image
import soundfile as sf

from asset_io import DATA, MOD, STOCK_EXE, read_unique_json, require, sha256_bytes, sha256_file
from base_zh_updates import build_zh_story_overrides
from encoding_session import encoding_session, session_packs
from mb2002_catalog import Pack
import prepare_boss_rush as rush
import story
import trilang_legacy_arcades as arcade

from .ps2_media import DiscMember, iso9660
from .scenarios import CAST, IDS, LANGS, localized


# --- Constants & Localization Tables ---

MODES = {"react": "react", "mbac": "mbac", "boss_rush": "boss_rush", "mbaacc": "base"}
LABELS = {
    "react": localized("メルティブラッド Re-ACT", "MELTY BLOOD Re-ACT", "月姬格斗 Re-ACT",
                       "멜티 블러드 Re-ACT", "Мелти Блад Re-ACT", "MELTY BLOOD Re-ACT", "MELTY BLOOD Re-ACT"),
    "mbac": localized("アクトカデンツァ", "Act Cadenza", "月姬格斗 Act Cadenza",
                      "액트 카덴자", "Мелти Блад Act Cadenza", "Act Cadenza", "Act Cadenza"),
    "boss_rush": localized("AA ボスラッシュ", "AA Boss Rush", "AA 街机特殊模式 · 头目连战",
                           "AA 보스 러시", "AA Босс-раш", "Boss Rush AA", "Boss Rush AA"),
    "mbaacc": localized("アクトレスアゲイン カレントコード", "Actress Again Current Code",
                        "月姬格斗 Actress Again Current Code", "액트리스 어게인 커런트 코드",
                        "Мелти Блад Actress Again Current Code", "Actress Again Current Code", "Actress Again Current Code"),
}
GENERAL = localized("汎用", "General", "通用", "공용", "Общая", "Général", "General")
CATEGORIES = {
    "generic": localized("汎用", "Generic", "通用", "일반", "Общая", "Générique", "Genérica"),
    "vs_opponent": localized("対戦相手", "Opponent", "对手", "상대", "Соперник", "Adversaire", "Rival"),
    "arcade_story": localized("アーケード", "Arcade Story", "街机剧情", "아케이드 스토리", "Аркадный сюжет",
                              "Histoire arcade", "Historia arcade"),
    "arcade_special": localized("アーケード特殊", "Arcade Special", "街机特殊", "아케이드 특수", "Особая аркада",
                                "Spécial arcade", "Especial arcade"),
    "boss_rush": localized("ボスラッシュ", "Boss Rush", "头目连战", "보스 러시", "Босс-раш", "Boss Rush", "Boss Rush"),
    "rare": localized("レア", "Rare", "稀有", "희귀", "Редкая", "Rare", "Rara"),
}
CONDITIONS = {
    0: localized("通常", "Normal", "通常", "일반", "Обычная", "Normal", "Normal"),
    1: localized("アーケード · プレイヤー勝利優先", "Arcade story · player win priority",
                 "街机剧情 · 玩家胜利优先", "아케이드 스토리 · 플레이어 승리 우선", "Аркада · приоритет при победе игрока",
                 "Arcade · prio. si vous gagnez", "Arcade · prioridad si ganas"),
    2: localized("特殊 · CPU勝利優先", "Arcade special · CPU win priority",
                 "街机特殊 · CPU 胜利优先", "아케이드 특수 · CPU 승리 우선", "Особая аркада · приоритет при победе CPU",
                 "Spécial · prio. si l'IA gagne", "Especial · prioridad si gana la IA"),
    3: localized("レア表記 · 汎用抽選 (3)", "Rare tag · general pool (3)", "稀有标记 · 通用抽选 (3)",
                 "희귀 표기 · 공용 추첨 (3)", "Редкая · общий выбор (3)",
                 "Rare · tirage commun (3)", "Rara · selección común (3)"),
    10: localized("通常 · 汎用抽選 (10)", "Normal · general pool (10)", "通常 · 通用抽选 (10)",
                  "일반 · 공용 추첨 (10)", "Обычная · общий выбор (10)",
                  "Normal · tirage commun (10)", "Normal · selección común (10)"),
    512: localized("相手グループ (512)", "Opponent group (512)", "指定对手组 (512)",
                   "상대 그룹 (512)", "Группа соперников (512)",
                   "Groupe adverse (512)", "Grupo de rivales (512)"),
}
GENERAL_STORY = localized("ストーリー表記 · 汎用抽選 (1)", "Story tag · general pool (1)",
                          "剧情标记 · 通用抽选 (1)", "스토리 표기 · 공용 추첨 (1)", "Сюжетная · общий выбор (1)",
                          "Histoire · tirage commun (1)", "Historia · selección común (1)")
BOSS = localized("ボス", "Boss", "头目", "보스", "Босс", "Boss", "Jefe")
COMMON = localized("共通", "Common", "共通", "공통", "Общие", "Communes", "Comunes")
SPEAKERS = dict(zip("①②③④⑤", (5, 6, 14, 20, 30), strict=True))
LEGACY = ("react", "mbac")
OLD = {"gakiha_win.txt", "g_chaos_win.txt"}
WIN_DIR = "grp/win_aa/win_chara/"
VOICE_DIR = "se/windemo_se/"
GALLERY = MOD / ".build/work/special_mode_v2"
RULES = read_unique_json(DATA / "boss_rush_fixes.json")["wins"]
ALIASES = RULES["aliases"]
_LANG_SET = frozenset(LANGS)
_FULLWIDTH_TO_ASCII = {value: key for key, value in story.FULLWIDTH.items()}
_SPEAKER_RE = re.compile(r"[①-⑤]")
_CJK_RE = re.compile(r"[\u3040-\u30ff\u3400-\u9fff]")
_INVALID_TEXT_RE = re.compile(r"[\ufffd■<>\\\u0000-\u0009\u000b-\u001f\ue000-\uf8ff\uff61-\uff9f]")
_CUE_RE = re.compile(r"[a-z0-9_]+\.adx")
_NORM_JP_RE = re.compile(r"[①-⑤■\s\\]+")
_OLD_HEADER_RE = re.compile(r"\d+\s+\d+\s+\d+")
_WAV_WIN_RE = re.compile(r".+_WIN.*\.WAV")
_HISKOH_SPEAKER_RE = re.compile(r"(?:翡翠|琥珀)「|」")


# --- Actor & Source Table Compilers ---

def actor(key):
    # Only six B_* actors own separate slots in charaselect.txt. Hermes uses
    # slot 32, and B_ARC is the older Princess script, separate from P_ARC.
    base = ALIASES.get(key, key)
    cid = IDS[{"common": "arc", "b_arc": "p_arc", "xnechaos": "nechaos"}.get(base, base)]
    names = CAST[cid]["names"].copy()
    if key == "common":
        names = {l: f"{COMMON[l]} · {names[l]}" for l in LANGS}
    if key.startswith("b_"):
        cid = rush.BOSS_ART.get(cid, cid)
        names = {l: f"{names[l]} ({BOSS[l]})" for l in LANGS}
    if key in ("riesex", "necoex", "nechaosex", "xnechaos", "f_ciel"):
        suffix = {"xnechaos": "X", "f_ciel": "F"}.get(key, "EX")
        names = {l: f"{names[l]} ({suffix})" for l in LANGS}
    return cid, names


def conditions(edition, key, opponent, flag):
    require(flag in CONDITIONS, (edition, key, flag))
    general = opponent == 255
    names = GENERAL if general else {l: "VS " + CAST[opponent]["names"][l] for l in LANGS}
    category = {1: "arcade_story", 2: "arcade_special", 3: "rare"}.get(
        flag, "generic" if general else "vs_opponent")
    labels = GENERAL_STORY if general and flag == 1 else CONDITIONS[flag]
    if edition == "boss_rush":
        if key in ALIASES and flag == 0:
            category = "boss_rush"
        labels = {l: CATEGORIES["boss_rush"][l] + " · " + labels[l] for l in LANGS}
    return names, category, labels


class Sources:
    """Resolve exact staged paths and require their declared language and mode."""

    def __init__(self, game, release, aa):
        self.game, self.release, self.aa = game, release, aa
        manifest = read_unique_json(release / "manifest.json")
        require(manifest["rev"] == release.name, "Revision mismatch")
        self.files = {f["rel_path"]: f for f in manifest["files"]}
        require(len(self.files) == len(manifest["files"]), "Repeated staged path")
        self.stock_hashes = {}
        self.stock = {}
        for name in ("MBAA.exe", "0003.p", "0004.p", "0005.p", "0007.p"):
            digest = sha256_file(game / name)
            require(digest == manifest["stock_hashes"][name], name)
            self.stock_hashes[name] = digest
            if name.endswith(".p"):
                self.stock[name] = session_packs().open(game / name)
        require(self.stock_hashes["MBAA.exe"] == STOCK_EXE, "Unreviewed WIN selector")
        self.scripts = {}
        self.inputs = {}

    def read(self, rel):
        lang, mode, _ = rel.split("/", 2)
        entry = self.files[rel]
        require(entry["lang"] == lang and entry["mode"] == mode and mode in entry["allowed_modes"], rel)
        data = (self.release / rel).read_bytes()
        require(len(data) == entry["bytes"] and sha256_bytes(data) == entry["sha256"], rel)
        return data

    def tables(self, expected, eboss):
        """Only the staged bytes enter the decoder. A fresh compile checks each file."""
        expected_by_scope = defaultdict(set)
        for m, l, name in expected:
            expected_by_scope[m, l].add(name)
        for mode in MODES.values():
            for lang in LANGS:
                folder = f"{lang}/{mode}/" + ("story/battle" if mode == "base" else "scripts")
                actual = {p.name for p in (self.release / folder).glob("*_win.txt")}
                if mode == "base" and lang in ("jpn", "eng"):
                    needed = set() if lang == "jpn" else {"f_ciel_win.txt", "riesex_win.txt"}
                else:
                    needed = expected_by_scope[mode, lang]
                require(actual == needed, (folder, sorted(actual ^ needed)))
        with self.stock["0007.p"].batch_reader() as get:
            for (mode, lang, name), reference in sorted(expected.items()):
                folder = "story/battle" if mode == "base" else "scripts"
                rel = f"{lang}/{mode}/{folder}/{name}"
                if mode == "base" and lang in ("jpn", "eng") and rel not in self.files:
                    entry = f"story/battle/{lang}/{name}"
                    data = get(entry)
                    rel = "stock:0007.p:" + entry
                else:
                    data = self.read(rel)
                require(data == reference, f"WIN source mismatch {rel}")
                self.scripts[rel] = sha256_bytes(data)
                if mode == "base" and name in OLD:
                    continue
                if mode == "boss_rush" and name in OLD | {"g_akiha_win.txt"}:
                    continue
                yield mode, lang, name, data
        for lang in LANGS:
            folder = f"{lang}/base/eboss/story/battle"
            names = {p.name for p in (self.release / folder).glob("*_win.txt")}
            require(names == {"g_akiha_win.txt", "gakiha_win.txt"}, folder)
            data = self.read(folder + "/g_akiha_win.txt")
            require(data == eboss[lang], f"G-Akiha text source mismatch {lang}")
            require(self.read(folder + "/gakiha_win.txt") == data, folder)
            digest = sha256_bytes(data)
            for name in names:
                self.scripts[f"{folder}/{name}"] = digest
            yield "base", lang, "g_akiha_win.txt", data


def eboss_tables(ctx, renderer, zh):
    """Cross-check prepare_eboss_assets.victories against the same locale's source."""
    cues = ("Boss_S2AA091", "Boss_S2AA102", "Boss_S2AA104")
    script = "shiki_boss_rash08.txt"
    tables = {}
    for lang in LANGS:
        if lang in renderer.bitmaps:
            path = arcade.CONTENT / lang / "base/eboss.json"
            text = arcade.read_hashed_json(path, ctx.inputs)["g_akiha_win_quotes"]
            bodies = [renderer.bitmaps[lang].page(c, text[c], "WIN") for c in cues]
        else:
            raw = (zh["story/battle/jpn/" + script] if lang == "zh" else
                   ctx.stock["0007.p"].read(f"story/battle/{lang}/{script}"))
            dialogue = {p.voice: raw[p.begin:p.end].splitlines() for p in story.scan(script, raw) if p.voice in cues}
            # Only the last sentence of the first speech is directed at a generic opponent.
            last = dialogue[cues[0]][-1]
            dialogue[cues[0]] = [last.rsplit(b"\x81\x40", 1)[-1] if lang == "jpn" else last]
            bodies = [arcade.BREAK.join(line.removesuffix(b"\x81\x40") if lang == "eng" else line
                                        for line in dialogue[c]) for c in cues]
        tables[lang] = b"".join(b"255  0  0\tsilent.adx " + body + b"\r\n" for body in bodies) + b"\r\nEND\r\n"
    return tables


def compile_tables(ctx, renderer):
    """Independent checks against the original four compilers, never the merged VS bank."""
    stock = ctx.stock["0007.p"]
    sources, result = {}, {}
    values = arcade.translations(ctx.inputs, sources)
    templates = arcade.read_hashed_json(arcade.legacy.TEMPLATES_PATH, ctx.inputs)
    _, scripts = arcade.adapt(stock, templates, sources)
    for (mode, name), script in scripts.items():
        if not name.endswith("_win.txt"):
            continue
        apply = (arcade.legacy.apply_react_arcade_win_expressions if mode == "react"
                 else arcade.legacy.apply_mbac_arcade_win_expressions)
        for lang in LANGS:
            raw = apply(name[:-8], renderer.compile(name, script, lang, values))
            result[mode, lang, name] = raw
            if name == "arc_win.txt":
                result[mode, lang, "common_win.txt"] = raw
            if name == "xnechaos_win.txt":
                result[mode, lang, "nechaosex_win.txt"] = raw

    packs = {"jpn": (stock, "jpn"), "eng": (stock, "eng"), "zh": (session_packs().open(arcade.PACK / "0007.p"), "jpn")}
    boss = {}
    rush.build_wins(boss, {}, packs, ctx.aa, RULES, renderer.win_font, ctx.game, renderer.bitmaps, ctx.inputs)
    for rel, raw in boss.items():
        lang, mode, folder, name = rel.split("/")
        require(mode == "boss_rush" and folder == "scripts", rel)
        result[mode, lang, name] = raw

    jp, en = {}, {}
    with stock.batch_reader() as get:
        for k in stock.entries:
            if not k.endswith("_win.txt"):
                continue
            if k.startswith("story/battle/jpn/"):
                jp[Path(k).name] = get(k)
            elif k.startswith("story/battle/eng/"):
                en[Path(k).name] = get(k)
    require(len(jp) == 38 and jp.keys() == en.keys(), "Steam WIN inventory")
    arcade.repair(jp, en, RULES)
    for name in jp:
        result["base", "jpn", name] = jp[name]
        result["base", "eng", name] = en[name]
    zh = build_zh_story_overrides(ctx.game)
    jp_active = jp.keys() - OLD
    for name in jp_active:
        result["base", "zh", name] = zh["story/battle/jpn/" + name]
    for lang, codec in renderer.bitmaps.items():
        path = arcade.CONTENT / lang / "base" / f"story_{arcade.SUFFIX[lang]}.json"
        lookup = arcade.read_hashed_json(path, ctx.inputs)
        for name in jp_active:
            result["base", lang, name] = codec.script(name, jp[name], lookup)
    return result, eboss_tables(ctx, renderer, zh)


# --- Glyph Decoder & Display Formatter ---

class Decoder:
    """Recover the glyph stream before applying any display transformations."""

    def __init__(self, ctx, renderer):
        self.renderer = renderer
        self.checked = Counter()
        self.ruby, self.hearts, self.speakers = Counter(), Counter(), Counter()
        for name, data in renderer.codec.font_files.items():
            require(ctx.read("zh/base/" + name) == data, name)
        for lang in renderer.bitmaps:
            for name in (arcade.FONTS if lang == "kor" else ("fontl_eng.fnt",)):
                rel = f"{lang}/base/{name}"
                require(ctx.read(rel) == (arcade.ART / "base_fonts_ui" / rel).read_bytes(), rel)
        # Use the frozen rasterizer, including the checks on all three font
        # sizes. The Unicode inventory only supplies candidates, never guesses.
        candidates = set("■①②③④⑤　")
        for name in ("story_reviewed.jsonl", "story_generated.jsonl", "story_corrections.json",
                     "story_lore_review.json", "boss_rush_subtitles.json", "react_wins.json", "mbac_zh.json"):
            data = (DATA / name).read_bytes()
            ctx.inputs["source/data/" + name] = sha256_bytes(data)
            candidates.update(story.to_fullwidth_dialogue(data.decode("utf8")))
        self.zh = {}
        for char in sorted(candidates):
            if char.isascii():
                continue
            try:
                code = renderer.codec.encode(char)
            except ValueError:
                continue  # Not present in the frozen fonts. Unmapped actual bytes fail below.
            require(self.zh.setdefault(code, char) == char, ("Ambiguous Chinese tile", code))
        self.runs = {}
        for text, data in renderer.latin.runs.items():
            require(data[:2] not in self.zh and data[:2] not in self.runs, text)
            self.runs[data[:2]] = (text, data)

    def chinese(self, raw):
        parts, encoded = [], bytearray()
        pos = 0
        while pos < len(raw):
            code = raw[pos:pos+2]
            if code in self.runs:
                text, run = self.runs[code]
                require(raw.startswith(run, pos), ("Truncated Latin run", text))
                encoded.extend(run)
                pos += len(run)
            else:
                text = self.zh[code]
                encoded.extend(self.renderer.codec.encode(text))
                pos += 2
            parts.append(text)
        return "".join(parts), encoded

    def decode(self, lang, raw):
        if lang == "zh":
            text, encoded = self.chinese(raw)
        elif lang in self.renderer.bitmaps:
            codec = self.renderer.bitmaps[lang]
            text = codec.decode(raw)
            encoded = codec.encode(text)
        else:
            text = raw.decode("cp932")
            encoded = text.encode("cp932")
            if lang == "eng":
                # The Steam font uses the IBM extension spellings of ＇ and ＂.
                encoded = encoded.replace(b"\xee\xfb", b"\xfa\x56").replace(b"\xee\xfc", b"\xfa\x57")
        require(encoded == raw, (lang, "WIN round trip", raw.hex()))
        self.checked[lang] += 1
        return text

    def display(self, lang, text):
        self.ruby[lang] += len(story.RUBY.findall(text))
        self.hearts[lang] += text.count("∂")
        self.speakers[lang] += len(_SPEAKER_RE.findall(text))
        text = story.clean_japanese(text).removesuffix("\\").replace("∂", "♥")
        if lang == "eng":
            text = text.translate(_FULLWIDTH_TO_ASCII)
        text = _SPEAKER_RE.sub(lambda m: "[" + CAST[SPEAKERS[m[0]]]["names"][lang] + "] ", text)
        text = "\n".join(s.strip() for s in text.split("\n")).strip()
        if lang in ("eng", "kor", "rus", "fra", "spa"):
            require(not _CJK_RE.search(text), (lang, text))
        validate_text(text)
        return text


def validate_text(text):
    require(text.strip() and len(text.encode("utf8")) <= 2048 and
            not _INVALID_TEXT_RE.search(text),
            f"Invalid UTF-8 display string {text!r}")


def parse_table(raw, lang, name, decoder):
    rows = []
    for line in raw.splitlines():
        if not line.strip() or line.lstrip().startswith(b"//") or line.strip() == b"END":
            continue
        match = story.WIN.match(line)
        require(match is not None, (lang, name, line[:30]))
        opp, flag, pose, *sound = match[0].decode("ascii").split()
        cue = sound[0].lower() if sound else ""
        require(not cue or _CUE_RE.fullmatch(cue), (name, cue))
        source = decoder.decode(lang, line[match.end():])
        rows.append(((int(opp), int(flag), int(pose), cue), source))
    require(rows, (lang, name))
    return rows


# --- Media Resolution & Verification ---

class Media:
    """Each edition has one voice namespace, with no second-choice lookup."""

    def __init__(self, ctx):
        self.ctx = ctx
        self.voices = {}
        for mode in LEGACY:
            folder = f"common/{mode}/{VOICE_DIR}"
            paths = sorted(p for p in ctx.files if p.startswith(folder) and p.endswith(".ogg"))
            self.voices[mode] = {Path(p).stem.lower(): "release:" + p for p in paths}
            require(len(self.voices[mode]) == len(paths), mode)
        for mode in ("base", "boss_rush"):
            self.voices[mode] = {Path(p).stem.lower(): "stock:0005.p:" + p for p in ctx.stock["0005.p"].entries
                                 if p.startswith(VOICE_DIR) and p.endswith(".ogg")}
        self.muted = defaultdict(Counter)
        self.used = set()
        # The gallery has palette variants and cross-edition deduplicated URIs.
        # Use only same-edition records if an actual native WIN pose is absent.
        art = read_unique_json(GALLERY / "common/special/gallery_catalog.json")
        self.history = {}
        for character in art["characters"]:
            for item in character["items"]:
                mode, cid = item["edition"], character["cid"]
                if mode in LEGACY and item["category"] == "win":
                    self.history[mode, cid, item["id"]] = item["source"]
        self.alternates = Counter()

    def voice(self, mode, cue):
        if not cue or cue in arcade.SILENT:
            self.muted[mode][cue or "no_cue"] += 1
            return ""
        uri = self.voices[mode][Path(cue).stem]
        self.used.add(uri)
        return uri

    def portrait(self, mode, cid, index):
        name = f"{WIN_DIR}win_chara_{cid:02}{index:02}.png"
        scoped = f"common/{mode}/{name}"
        if scoped in self.ctx.files:
            uri = "release:" + scoped
        elif name in self.ctx.stock["0003.p"].entries:
            uri = "stock:0003.p:" + name
        else:
            require(mode in LEGACY, (mode, name))
            key = "f_ciel" if cid == 19 else CAST[cid]["key"]
            suffix = f"{index:02}_0" if mode == "react" else (f"{index:02}" if index else "")
            uri = self.history[mode, cid, f"{mode}_win_{key}{suffix}"]
            require(uri.startswith(f"release:common/special/art/{mode}/"), (mode, uri))
            self.alternates[mode] += 1
        self.used.add(uri)
        return uri

    def check(self, uri):
        if uri.startswith("stock:"):
            _, pack, path = uri.split(":")
            raw = self.ctx.stock[pack].read(path)
        elif uri.startswith("release:common/special/art/"):
            rel = Path(uri[8:])
            require(not rel.anchor and ".." not in rel.parts, uri)
            raw = (GALLERY / rel).read_bytes()
        else:
            require(uri.startswith("release:common/"), uri)
            raw = self.ctx.read(uri[8:])
        if uri.endswith(".ogg"):
            with sf.SoundFile(BytesIO(raw)) as sound:
                require(raw.startswith(b"OggS") and sound.format == "OGG" and sound.subtype == "VORBIS", uri)
                require(len(raw) <= 16 * 1024**2 and 1 <= sound.channels <= 2 and
                        8000 <= sound.samplerate <= 192000 and len(sound) <= sound.samplerate * 120 and
                        len(sound) * sound.channels <= 8 * 1024**2, f"Win Quote Player audio limits {uri}")
                frames = 0
                for chunk in sound.blocks(65536, dtype="float32"):
                    require(np.isfinite(chunk).all(), uri)
                    frames += len(chunk)
                require(frames == len(sound) > 0, uri)
        else:
            with Image.open(BytesIO(raw)) as image:
                require(image.format in {"PNG", "DDS"}, uri)
                image.verify()
            with Image.open(BytesIO(raw)) as image:
                image.load()
                require(min(image.size) >= 24 and image.convert("RGBA").getbbox(), uri)
        return sha256_bytes(raw)

    def verify(self):
        sources = sorted(self.used)
        with ThreadPoolExecutor(max_workers=4) as pool:
            checked = dict(zip(sources, pool.map(self.check, sources)))
        # The original WIN audit includes G666's red flash alongside the
        # normal MBAC pose. The gallery now excludes effect layers. Verify
        # the pair independently and keep the flash out of portrait lookup.
        normal = self.history["mbac", 27, "mbac_extra_win_chara_2700"]
        red = "release:common/base/eboss/grp/win_aa/win_chara_red/win_charar_2700.png"
        require(normal == f"release:common/mbac/{WIN_DIR}win_chara_2700.png" and normal in checked,
                "Missing G666 victory portrait")
        require(red not in self.used and red not in self.history.values(), "G666 flash exposed as a portrait")
        red_digest = self.check(red)
        audited = Counter(mode for mode, _, _ in self.history)
        audited["mbac"] += 1  # separately verified flash
        return checked, dict(verified_unique_uris=Counter(Path(p).suffix for p in sources),
                             gallery_win_records_checked=audited,
                             historical_pose_uses=self.alternates,
                             unused_red_2700_sha256=red_digest,
                             media_bytes=0, unresolved_uris=0)


# --- Historical Donor Audits ---

def normalized_jp(value):
    """Compare donor wording without line layout, speaker controls or postfix readings."""
    return _NORM_JP_RE.sub("", story.RUBY.sub("", value))


def old_quotes(lines):
    # Strip the first END before parsing. Aoko has a list of numbers after it,
    # and the Nanaya / Kishima pair has a line-length test after it.
    parts = "\n".join(lines).split("\\")
    require(not parts.pop().strip(), "Unterminated PS2 WIN")
    for part in parts:
        header, _, text = part.strip().partition("\n")
        require(_OLD_HEADER_RE.fullmatch(header), header)
        yield text


def ps2_audit(aa, index):
    report, hashes = {}, {}
    for folder in ("SCR", "DAB", "DAT"):
        files = sorted((aa / folder).glob("*_WIN.TXT"))
        require(len(files) == (35 if folder == "SCR" else 13), folder)
        counts = Counter()
        variants, by_script = [], {}
        for path in files:
            raw = path.read_bytes()
            hashes[folder + "/" + path.name] = sha256_bytes(raw)
            lines = [s for line in raw.decode("cp932").splitlines()
                     if (s := line.strip()) and not s.startswith("//")]
            active = lines[:lines.index("END")]
            if folder == "SCR" and path.name.lower() not in OLD:
                texts = [p.source for p in story.scan(path.name.lower(), raw)]
                require(len(active) == len(texts), path.name)
            else:
                texts = list(old_quotes(active))
            by_script[path.name] = len(texts)
            for i, text in enumerate(texts):
                clean = normalized_jp(text)
                if not clean:
                    counts["empty"] += 1
                elif clean in index:
                    counts["same_wording"] += 1
                else:
                    counts["unmatched"] += 1
                    variants.append(dict(script=path.name, line_index=i, jpn=text))
        report[folder] = dict(scripts=len(files), rows=sum(by_script.values()), by_script=by_script,
                              comparison=counts, variants=variants)
    require(report["DAB"] == report["DAT"] and all(
        hashes["DAB/" + name] == hashes["DAT/" + name] for name in report["DAB"]["by_script"]), "DAB/DAT drift")
    for pair in (("KISHIMA", "NANAYA"), ("KOHAKU_M", "KOHAKU")):
        require(len({hashes["DAT/" + n + "_WIN.TXT"] for n in pair}) == 1, pair)
    require([v["script"] for v in report["DAB"]["variants"]] == ["SION_WIN.TXT"], "DAB wording changed")
    report.update(
        comparison_rule="Active rows before END. Compare Japanese globally after dropping whitespace, line breaks, "
                        "speaker switches and readings. A match does not imply the same actor or route.",
        dab_dat_identical=True,
        findings="DAB and DAT match byte for byte. KISHIMA duplicates NANAYA, KOHAKU_M duplicates KOHAKU. "
                 "SION row 15 adds まったく、 to the Current Code wording. The SCR exceptions include two "
                 "Mech & Kohaku exchanges, two Mech & Neco lines and a Ries spelling variant. "
                 "These Japanese-only donor variants have no independent seven-language bank in the four editions.",
        files_sha256=hashes)
    return report


def mb2002_audit(index):
    donors = MOD / ".build/donors"
    files = iso9660(donors / "mb2002_win.iso")
    archives, wmt = {}, {}
    wave_names = []
    for i in range(4):
        name = f"DATA0{i}.P"
        member = DiscMember(name, files["MELTYB~1/" + name])
        digest = sha256_bytes(member.data)
        if i == 1:
            path = donors / "mb2002_data01.p"
            require(sha256_file(path) == digest, name)
            pack = Pack(path)
        else:
            pack = Pack(member)
        archives[name] = dict(sha256=digest, entries=len(pack.entries),
                              by_extension=Counter(e.extension for e in pack.entries.values()))
        for key, entry in pack.entries.items():
            require(not key.endswith("_WIN.TXT"), key)
            if _WAV_WIN_RE.fullmatch(key):
                header = pack.read(entry, 12)
                require(header[:4] == b"RIFF" and header[8:] == b"WAVE", key)
                wave_names.append(key)
            if key.endswith(".WMT"):
                require(i == 3, key)
                wmt[key] = pack.read(entry)
        del pack, member
    require(len(wave_names) == 149 and len(wmt) == 18, "2002 donor inventory")
    rows, variants = {}, []
    for name, data in sorted(wmt.items()):
        count, = struct.unpack_from("<I", data)
        # HISKOH is the older 2-word header. Its 774 bytes fit 5 x 154
        # exactly. Treating it as the later 156-byte layout loses the text.
        pair = name == "HISKOH.WMT"
        stride = 154 if pair else 156
        require(len(data) == 4 + count * stride, name)
        rows[name] = count
        for i in range(count):
            start = 4 + i * stride
            payload = data[start+stride-150:start+stride]
            if not pair:
                require(payload.rstrip(b"\0") == (b"0" if name == "V_SION.WMT" else b""), (name, i))
                continue
            value = payload.rstrip(b"\0").decode("cp932")
            plain = _HISKOH_SPEAKER_RE.sub("", value)
            clean = normalized_jp(plain)
            variants.append(dict(line_index=i, opponent_cid=struct.unpack_from("<H", data, start)[0],
                                 jpn=value.replace("\\", "\n"), matching_edition_rows=index.get(clean, [])))
    require(len(variants) == 5, "HISKOH donor")
    return dict(archives=archives, wav_count=len(wave_names), standalone_data01_matches_iso=True,
                wmt_records=rows, hiskoh=variants,
                findings="DATA01 has WIN WAVs and art, no text tables. DATA03 has 17 WMT tables with "
                         "zero-filled text areas (three ASCII 0 placeholders in V_SION) plus five HISKOH "
                         "dialogues. Compare Re-ACT Hisui & Kohaku rows 1, 2, 3, 7, 8. Speaker labels, "
                         "punctuation and some wording differ. No assumption of identical audio or of seven "
                         "localized versions. No MB2002 material is substituted for Re-ACT.")


def compare_rush(banks):
    result, counts = {}, Counter()
    for (mode, key), table in banks.items():
        if mode != "boss_rush":
            continue
        source = ALIASES.get(key, key)
        other = banks["base", source]
        total = len(table["jpn"])
        for lang in LANGS:
            require(len(other[lang]) == total, key)
            for i, ((ctrl, value), (base_ctrl, original)) in enumerate(zip(table[lang], other[lang])):
                require(ctrl == base_ctrl and value.rstrip() == original.rstrip(), (key, lang, i))
        status = "boss_alias" if key != source else "same_script"
        result[key] = dict(base_script=source + "_win.txt", relation=status, rows=total)
        counts[status] += total
    return dict(by_script=result, shared_rows=counts, unique_wording_rows=0,
                comparison="Compare independent controls, cues and all seven decoded strings, ignoring "
                           "trailing whitespace. Seven additional boss keys are separate actors in this bank. "
                           "All shared rows are retained, including all Arcade Story and Special rows.")


# --- Catalog Assembly, Inventory & Contract ---

def build_character(edition, key, table, decoder, media, index):
    mode = MODES[edition]
    cid, names = actor(key)
    require(table.keys() == _LANG_SET, (mode, key, table.keys()))
    quotes = []
    for i, rows in enumerate(zip(*(table[l] for l in LANGS), strict=True)):
        controls = {r[0] for r in rows}
        require(len(controls) == 1, (mode, key, i, controls))
        opp, flag, pose, cue = controls.pop()
        uid = f"{edition}_{key}_{i:03}"
        index[normalized_jp(table["jpn"][i][1])].append(uid)
        opponents, category, labels = conditions(edition, key, opp, flag)
        texts = {l: decoder.display(l, row[1]) for l, row in zip(LANGS, rows)}
        quotes.append(dict(id=uid, line_index=i, opponent_cid=opp, opponent_names=opponents,
                           flag=flag, category=category, condition_labels=labels,
                           portrait_index=pose, portrait_source=media.portrait(mode, cid, pose),
                           voice_source=media.voice(mode, cue), texts=texts))
    return dict(cid=cid, key=key, script=key + "_win.txt", names=names, quotes=quotes)


def inventory(catalog, media):
    stats, seen, fields = {}, set(), Counter()

    def check(field, values):
        require(values.keys() == _LANG_SET, field)
        for s in values.values():
            validate_text(s)
        fields[field] += 1

    for labels in CATEGORIES.values():
        check("category_labels", labels)
    for edition in catalog["editions"]:
        eid, mode = edition["id"], edition["mode"]
        check("edition_labels", edition["labels"])
        by_script, groups = {}, defaultdict(list)
        by_flag, categories = Counter(), Counter({k: 0 for k in CATEGORIES})
        voice_prefix = f"release:common/{mode}/{VOICE_DIR}" if mode in LEGACY else "stock:0005.p:" + VOICE_DIR
        pose_prefixes = ("stock:0003.p:" + WIN_DIR, f"release:common/{mode}/{WIN_DIR}",
                         f"release:common/special/art/{mode}/")
        quote_count = voiced = general = 0
        unique_voices, unique_portraits = set(), set()
        for actor_row in edition["characters"]:
            check("character_names", actor_row["names"])
            actor_quotes = actor_row["quotes"]
            by_script[actor_row["script"]] = len(actor_quotes)
            actor_key = actor_row["key"]
            for q in actor_quotes:
                quote_count += 1
                qid = q["id"]
                voice, pose = q["voice_source"], q["portrait_source"]
                require(qid not in seen and pose, qid)
                seen.add(qid)
                if q["flag"] == 512:
                    identity = (actor_key, pose, voice, tuple(q["texts"].values()))
                    groups[identity].append(q["opponent_cid"])
                for field in ("texts", "condition_labels", "opponent_names"):
                    check(field, q[field])
                require(not voice or voice.startswith(voice_prefix), voice)
                require(pose.startswith(pose_prefixes), pose)
                by_flag[str(q["flag"])] += 1
                categories[q["category"]] += 1
                if voice:
                    voiced += 1
                    unique_voices.add(voice)
                unique_portraits.add(pose)
                if q["opponent_cid"] == 255:
                    general += 1
        stats[eid] = dict(characters=len(by_script), by_script=by_script, quotes=quote_count,
                          by_flag=by_flag, by_category=categories, voiced=voiced, silent=quote_count-voiced,
                          flag_512_groups=[dict(character=k[0], voice=k[2], opponents=v) for k, v in groups.items()],
                          silent_cues=media.muted[mode], general=general, versus=quote_count-general,
                          unique_voices=len(unique_voices), unique_portraits=len(unique_portraits),
                          language_rows={l: quote_count for l in LANGS})
    require([stats[e]["quotes"] for e in MODES] == [322, 394, 1019, 867], "WIN row inventory changed")
    coverage = {k: dict(required=v, verified={l: v for l in LANGS}, percent=100) for k, v in fields.items()}
    totals = {k: sum(row[k] for row in stats.values()) for k in ("general", "versus", "voiced", "silent", "characters")}
    return dict(editions=stats, quotes=len(seen), text_values=len(seen)*len(LANGS), coverage=coverage, **totals)


SELECTOR = {
    "evidence": "Static review of the SHA-pinned Steam MBAA.exe, virtual addresses. No live-game claim.",
    "columns": "0x4DD2FA, 0x4DD30C, 0x4DD31F store opponent byte, condition word and expression word. "
               "0x4CDE1B stores loser CID, 0x4CDE20..2B sets 0x5C441D when winner differs from player side.",
    "0": "Normal. Opponent 255 selects the general pool. Other values name the defeated fighter.",
    "1": "Arcade 0x10, player-side victory priority for a matching opponent. The Re-ACT Miyako 255/1 "
         "entry instead belongs to the general pool.",
    "2": "Arcade Special. Opposing-side (CPU) victory priority for a matching opponent. No EX-only gate.",
    "3": "Rare is an editorial tag on the two Hisui 255/3 lines. No low-probability check for that code.",
    "10": "All uses are general (255). No extra state test, streak, perfect-win or boss phase inferred.",
    "512": "0x4DD5D5 skips 512 in the priority pass. Matching 512 rows enter the regular opponent pool. "
           "0x4DD655..68E also appends generics when all matched rows are 512. Each opponent keeps an "
           "independent zero-based line_index, original flag and full localized VS name. No merging.",
    "selection": "0x4DD5B3..60F tests bits 1 and 2 for Arcade priority. If none qualify, 0x4DD611..64D "
                 "matches opponent CID, ignoring the low bits in Arcade and excluding them outside Arcade. "
                 "0x4DD679..697 admits all 255 rows independent of flags. 0x4DD699..768 applies optional "
                 "usage counts and random selection. Priority does not guarantee exclusivity.",
}

EXCEPTIONS = {
    "boss_rush": {
        "gakiha_win.txt": "21 old-style empty slots, identical to PS2 SCR. No text or cues.",
        "g_akiha_win.txt": "Byte-identical alias of gakiha_win.txt. Together 42 empty slots, zero quotes.",
        "g_chaos_win.txt": "Only END in all seven staged scripts.",
    },
    "mbaacc": {
        "gakiha_win.txt": "21 empty Steam slots. Both localized eboss spellings match. Publish the three "
                          "silent G-Akiha lines once as g_akiha_win.txt in base alone.",
        "g_chaos_win.txt": "Both Steam languages and PS2 SCR duplicate all 18 Japanese f_ciel texts. "
                           "Quarantined. The actual G-Chaos bank is exclusive to MBAC.",
        "eng": "The two staged repairs are checked against Steam with arcade.repair. f_ciel restores 18 "
               "malformed controls. riesex row 36 replaces residual Japanese with the matched English line.",
    },
}


@encoding_session()
def build(game, release, aa):
    ctx = Sources(game, release, aa)
    ctx.inputs["source/data/boss_rush_fixes.json"] = sha256_file(DATA / "boss_rush_fixes.json")
    renderer = arcade.Renderer(game, inputs=ctx.inputs)
    decoder, media = Decoder(ctx, renderer), Media(ctx)
    banks = defaultdict(dict)
    for mode, lang, name, raw in ctx.tables(*compile_tables(ctx, renderer)):
        banks[mode, name[:-8]][lang] = parse_table(raw, lang, name, decoder)
    overlap = compare_rush(banks)
    keys_by_mode = defaultdict(list)
    for m, k in banks:
        keys_by_mode[m].append(k)
    index = defaultdict(list)
    catalog = dict(schema=1, editions=[])
    for edition, mode in MODES.items():
        keys = sorted(keys_by_mode[mode], key=lambda k: (k == "common", actor(k)[0], k))
        characters = [build_character(edition, key, banks[mode, key], decoder, media, index) for key in keys]
        catalog["editions"].append(dict(id=edition, mode=mode, labels=LABELS[edition], characters=characters))
    stats = inventory(catalog, media)
    require(all(decoder.checked[l] == stats["quotes"] for l in LANGS), "Incomplete language round trips")
    checked, verification = media.verify()
    donors = dict(ps2_aa=ps2_audit(aa, index), mb2002=mb2002_audit(index))
    contract = dict(
        inventory=stats, category_labels=CATEGORIES, selector=SELECTOR, donors=donors,
        shared_with_mbaacc=overlap, script_exceptions=EXCEPTIONS, media=verification,
        staged_revision=release.name, stock_sha256=ctx.stock_hashes,
        isolation=dict(
            cross_language_fallbacks=0, cross_edition_fallbacks=0, merged_vs_rows=0,
            audited_scripts=dict(react=22, mbac=28, boss_rush=46, mbaacc_stock=38, mbaacc_eboss=2),
            scripts="Recompile and compare every staged legacy and Boss Rush script. Resolve base directly "
                    "from 0007.p (JP/EN), the two official EN repairs and localized base payloads (ZH/KO/RU/FR/ES). "
                    "Read the two base eboss tables separately. No empty character nodes.",
            aliases="Re-ACT and MBAC common are their own Arc aliases. MBAC xnechaos and nechaosex remain "
                    "separate. Use character.key, not cid, as identity. Boss Rush has six dedicated slots "
                    "53/58/59/72/73/85. B_Hermes uses 32, B_Arc 51 and F_Ciel 19 as display identities.",
            categories="The edition id separates AA Boss Rush from Current Code. Only flag 0 on additional "
                       "boss aliases is tagged boss_rush. Other rows preserve their condition categories. "
                       "Every Boss Rush condition label includes its own edition marker.",
            voice="Single case-insensitive cue stem lookup in the edition windemo_se. Re-ACT and MBAC each "
                  "use their own common folder. Boss Rush and base independently reference native 0005.p. "
                  "Absent cue, silent, dammy and null are silent. Any missing real cue fails the build.",
            portrait="Use the compiled expression, including legacy_stories.apply_*_arcade_win_expressions. "
                     "Resolve mode-specific win_chara first, then the shared native 0003.p pose. MBAC owns "
                     "26/27, base owns 16 and Boss Rush owns its additional slots. The red 27 overlay is "
                     "checked but not a normal portrait. No foreign gallery path or alternate pose is used."),
        text_audit=dict(
            round_trips=decoder.checked, ruby_count=decoder.ruby, speaker_count=decoder.speakers,
            heart_count=decoder.hearts, missing=0, replacement_characters=0, raw_carriers=0,
            encoding="JP and EN use strict CP932 with stock FA56/FA57 quotes. ZH reverses the frozen exact "
                     "three-font mapping plus complete packed Latin runs. KO/RU/FR/ES use their own validated "
                     "bitmap codebooks. Re-encode each original text span byte for byte before formatting.",
            display="Keep the base glyph and drop each postfix <reading>. Replace ■ with LF and ∂ with ♥. "
                    "Expand ①..⑤ as localized names for Hisui, Kohaku, Mech-Hisui, Neco-Arc and Riesbyfe. "
                    "Trim line padding and a trailing script terminator. Narrow English full-width ASCII."))
    audit = dict(schema=1, script_sha256=ctx.scripts, compiled_inputs_sha256=ctx.inputs, media_sha256=checked)
    return catalog, contract, audit
