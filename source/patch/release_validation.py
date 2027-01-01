"""Validate the full release catalog and its payloads, including archived builds."""
from __future__ import annotations

from collections import Counter, defaultdict
from itertools import chain
import json
import re
import struct

from asset_io import sha256_bytes
from catalog import (
    LAYERS, LOCALES, LOCAL_ENCODINGS, MODES, RouteEntry, canonical, require, resolve,
)
from filepac import PackPool, open_pac
from release_inputs import (
    CSS_MODES, EBOSS_MANIFEST, EN_BASE_WIN_SET_SHA256, FIGHTS, FONTS, FONT_BANKS, FONT_DDS,
    FONT_SETS, GAKIHA_MODES, GAKIHA_SHARED_KEYS, GAME, NEW_LANGS, PREBATTLE_MANIFEST,
    PREBATTLE_VN_OGG, ROOT, SAKURA, SPECIAL_OPENINGS, STAGES, STOCK_PIN, SURVIVAL00_SHA256,
    TAG_LEAVES, UI_CODECS, VOICE_INVENTORY_SHA256, WORK, art_key, checked, css_bgm_table,
    info_keys, read, script_encoding, signed_stage_titles, slot, stock_win_scripts, system_keys,
    ui_encoding, validate_menu_tables,
)
from prepare_css_bgm import BGM_ENTRIES

_LOCALES_SET = frozenset(LOCALES)
_NEW_LANGS_SET = frozenset(NEW_LANGS)
_LATIN_EXT_LANGS = frozenset(("rus", "fra", "spa"))
_STOCK_ROUTE = RouteEntry("stock")
_FONT_DDS_EXPECTED = {
    "zh": (1024, 4096, 4096),
    "kor": (128, 128, 0),
    "rus": (128, 128, 16384),
    "fra": (128, 128, 16384),
    "spa": (128, 128, 16384),
}
_DONOR_ROW_RE = re.compile(r"(?m)^[ \t]*(\d+),\s*(\d+),")
_ARCADE_STAGE_ROW_RE = re.compile(rb"\d+, *\d+, *0, *0, *(?:-1|0), *0")
_MAP_BG00_RE = re.compile(r"grp/nextstage_aa/bg_name/map_bg00\d\d\.dds")
_MAP_BG01_RE = re.compile(r"grp/nextstage_aa/bg_name/map_bg01\d\d\.dds")
_COMMON_PLAYER_INVENTORY = (
    ("vn/", 289), ("drama/", 130), ("heroine12/", 479),
    ("base/prebattle/", 35), ("base/tag/", 11), ("base/eboss/", 70),
)
_DRAMA_ALBUMS = (("pyramid", 10), ("ladies", 9), ("radio", 2))
_FORBIDDEN_PARTS = frozenset((
    "extra", "packs", "loose", "saves", "logs", "review", "backup", "tmp", "source",
    "shards", "__pycache__",
))
_RETIRED_UI_PREFIXES = (
    "common/mbac/ui_mbac/win_chara_", "common/react/ui_react/win_chara_",
    "common/mbac/ui_mbac/ed_staff", "common/react/ui_react/ed_staff",
    "common/mbac/ui_mbac/staffroll", "common/react/ui_react/staffroll",
)
_EXPECTED_SCRIPT_PAGES = {
    "base": dict(MD=1863, XM=368, WIN=864), "vs": dict(WIN=1474),
    "mbac": dict(MD=587, XM=154, WIN=394), "react": dict(MD=624, XM=164, WIN=322),
    "boss_rush": dict(MD=137, WIN=1019), "eboss": dict(WIN=6),
}
_G_AKIHA_NAMEPLATES = {
    "jpn": "c886abad0f43739bd7071e4efadf984678f52620e53a60eaef45971dd5764d62",
    "eng": "5b8919b8d38c793fcd8f0155bd63445515a5a86ccce73be8e455406f8cba7ecc",
    "zh": "019466d7f3eaee69f4095378a60be64800fcaf7670b05b53943aeff66d814d84",
    "kor": "d4456ca4cdbefd16ece7e150ba810a855e8829cbea1952f94798dec99b090f50",
    "rus": "fcbcf2bb7cc9785ddd8d0a456eb3d97ca6baecefe32fcb04560a6b2884c94310",
    "fra": "09ccf2444080f532bf037965f387d36f40ec9a43a45c8d8590a861ed3dd153e1",
    "spa": "09ccf2444080f532bf037965f387d36f40ec9a43a45c8d8590a861ed3dd153e1",
}
_G_CHAOS_PATS = {
    "jpn": "60e04d05da1ad65083975b7632563f33cc22881327e538701ac5e71e4517f795",
    "eng": "5f6b288f25876d02a0a5ce85653983c60869a8986d117d48f44484b11aaa5023",
    "zh": "073d52a392281af19ac1fcc49613a76bd7c373712d7a95f8633fed53cb2fe77b",
    "kor": "f07a0960d16f042ba3d2a63ea03bdd2aab74a52afe30cdc1dfe2527886d8c299",
    "rus": "869b70386193845cb8442ad114dac229c272b36583a76ac7c5b58c8eac11f7be",
    "fra": "ce549221a41892e417ba7ffab40154ed97a5b47dee20f9cfc9037f26d7c9307d",
    "spa": "7f018c335d84b37791a15e423f0370aa64a04f29f45b61e02efb44cfa50f1f14",
}


# --- Stock & Font Validation ---


def check_stock(catalog):
    require(sha256_bytes(canonical(catalog.stock_hashes)) == STOCK_PIN, "Unsupported Steam build")


def valid_bitmap_fnt(raw: bytes) -> bool:
    """Mirror native i18n::validBitmap (source/runtime/i18n/resources.h:11)."""
    table_words = 0x7EFF
    bitmap_offset = 8 + 2 * table_words
    if len(raw) < bitmap_offset:
        return False
    count, width, height, group, shades = struct.unpack_from("<3H2B", raw)
    if not (count and width and height) or (group, shades) not in {(2, 4), (8, 0)}:
        return False
    if width % group:
        return False
    bitmap_bytes = (width // group) * height * count
    if bitmap_bytes > 0x7FFFFFFF - bitmap_offset or bitmap_offset + bitmap_bytes != len(raw):
        return False
    table = struct.unpack_from(f"<{table_words}H", raw, 8)
    return all(gid == 0xFFFF or gid < count for gid in table)


def valid_extended_bitmap_fnt(raw: bytes) -> bool:
    """The EX header follows the last glyph, then one advance per table entry."""
    offset = len(raw) - 24 - 0x7EFF
    return (offset > 0 and valid_bitmap_fnt(raw[:offset])
            and raw[offset:offset+16] == b"FNT MAKE EX\0" + bytes(4)
            and struct.unpack_from("<II", raw, offset+16) == (1, 24)
            and any(raw[offset+24:]))


def valid_font_dds(raw, lang="zh"):
    """Validate the approved format, dimensions and digest of each FontEx page."""
    if lang not in FONT_DDS or len(raw) < 128 or raw[:4] != b"DDS ":
        return False
    size, _flags, height, width, pitch, depth, mips = struct.unpack_from("<7I", raw, 4)
    pf_size, pf_flags, fourcc, bits, rm, gm, bm, am = struct.unpack_from("<II4s5I", raw, 76)
    if (size != 124 or pf_size != 32 or depth > 1 or mips
            or (width, height, pitch) != _FONT_DDS_EXPECTED[lang]):
        return False
    if lang in _LATIN_EXT_LANGS:
        valid = pf_flags == 4 and fourcc == b"DXT5" and bits == 0 and len(raw) == 128 + pitch
    else:
        valid = (len(raw) == 128 + width * height * 4 and pf_flags == 0x41 and fourcc == bytes(4)
                 and bits == 32 and (rm, gm, bm, am) == (0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000))
    return valid and sha256_bytes(raw) == FONT_DDS[lang][1]


def validate_fonts(catalog, payload):
    expected = {f"{lang}/base/{name}" for lang, names in FONT_BANKS.items()
                for name in (*names, FONT_DDS[lang][0])}
    actual = {p for p in catalog.by_id if p.endswith((".fnt", "/fontex00.dds", "/fontex00_eng.dds"))}
    require(actual == expected, f"Unexpected font inventory: {sorted(actual ^ expected)}")
    for lang in LOCALES:
        hashes = {}
        for name in (*FONTS, "fontl_eng.fnt", "grp/fontex00.dds", "grp/fontex00_eng.dds"):
            rel = f"{lang}/base/{name}"
            target = RouteEntry.override(catalog.by_id[rel]) if rel in expected else RouteEntry("stock")
            for mode in MODES:
                require(resolve(catalog, mode, lang, name) == target, f"Font route: {lang}/{mode}/{name}")
            if rel not in expected:
                continue
            raw = payload(rel)
            if name.endswith(".dds"):
                require(valid_font_dds(raw, lang), f"Invalid FontEx DDS: {rel}")
            else:
                validator = valid_extended_bitmap_fnt if lang in _LATIN_EXT_LANGS else valid_bitmap_fnt
                require(catalog.by_id[rel].encoding == script_encoding(lang) and validator(raw),
                        f"Invalid bitmap font: {rel}")
                hashes[name] = sha256_bytes(raw)
        if lang in FONT_BANKS:
            require(sha256_bytes(canonical(hashes))[:20] == FONT_SETS[script_encoding(lang)],
                    f"Font set mismatch: {lang}")


# --- Script, Arcade & Player Mode Validation ---


def validate_eng_scripts(catalog, payload, game, *, packs=None):
    """Official Steam AACC English stays stock except the two technical WIN repairs."""
    from trilang_legacy_arcades import WinFont, repair
    import story

    pack = open_pac(game / "0007.p", packs)
    fixes = json.loads(checked(ROOT / "source/data/boss_rush_fixes.json",
                               "f1c046770ba61feb69618afd3cc06b04501838061e21b882e64f8f7af6ac772b"))["wins"]
    repaired = ("f_ciel_win.txt", "riesex_win.txt")
    needed = (*repaired, "ries_win.txt")
    jp, en = stock_win_scripts(pack, needed)
    repair(jp, en, fixes)
    win_font = WinFont(game, open_pac(game / "0004.p", packs).read("fontl_eng.fnt"))
    expected = {"story/battle/eng/" + n for n in repaired}
    routes = {k for k in catalog.routes["base"]["eng"] if k.startswith("story/battle/")}
    require(routes == expected, f"EN base script inventory mismatch: {sorted(routes ^ expected)}")
    paths = {"eng/base/story/battle/" + n for n in repaired}
    actual = {p for p in catalog.by_id if p.startswith("eng/base/story/battle/")}
    require(paths == actual, f"EN base payload inventory mismatch: {sorted(paths ^ actual)}")
    for entry in pack.entries:
        if entry.startswith("story/battle/eng/") and entry.endswith(".txt") and entry not in expected:
            require(resolve(catalog, "base", "eng", entry).action == "stock",
                    f"Unexpected EN base stock override: {entry}")
    win_digests = {}
    for leaf in repaired:
        key = "story/battle/eng/" + leaf
        rel = "eng/base/story/battle/" + leaf
        route = resolve(catalog, "base", "eng", key)
        require(route.action == "override" and route.rel_path == rel and route.file_id == rel,
                f"Incorrect EN base route: {key}")
        record = catalog.by_id[route.file_id]
        require(record.lang == "eng" and record.mode == "base" and record.rel_path == rel
                and record.allowed_modes == ("base",) and record.encoding == "bitmap-stock"
                and record.container == "0007.p" and record.original_entry == key,
                f"Incorrect EN base record: {key}")
        raw = payload(rel)
        require(raw == en[leaf], f"EN base repair mismatch: {rel}")
        require(b"\xee\xfb" not in raw and b"\xee\xfc" not in raw, f"Unmapped CP932 quote in {rel}")
        rows = list(story.scan(leaf, raw))
        non_comment = [ln for ln in raw.splitlines()
                       if ln.strip() and ln.strip() != b"END" and not ln.lstrip().startswith(b"//")]
        require(len(non_comment) == len(rows) and rows,
                f"Malformed EN WIN table {rel}: {len(non_comment)} lines vs {len(rows)} rows")
        jp_rows = list(story.scan(leaf, jp[leaf]))
        require(len(rows) == len(jp_rows), f"EN WIN row count mismatch in {rel}")
        if leaf == "f_ciel_win.txt":
            require(len(rows) == 18 and all(len(r.voice.split()) == 3 for r in rows)
                    and raw.count(b"\xfa\x56") == 16, f"Malformed f_ciel_win.txt: {len(rows)}")
        for row in rows:
            win_font.check_stock_bytes(row.key, raw[row.begin:row.end])
        win_digests[rel] = sha256_bytes(raw)
    require(sha256_bytes(canonical(win_digests)) == EN_BASE_WIN_SET_SHA256,
            "EN base WIN 2-table canonical digest mismatch")


def validate_arcade_table(mode, name, raw, templates, has_script):
    """Check all groups against donor opponents and stage slots, including aliases."""
    from arcade_stages import battle_stage
    stem = name.removesuffix("_table.txt")
    count = 6 if (mode, stem) == ("mbac", "common") else 4
    scripted = {5, 10} if mode == "mbac" else {4, 8, 9, 10}
    if stem == "common":
        scripted = set()
    if mode == "mbac":
        donor = stem.replace("nechaosex", "xnechaos").upper() + "_TABLE.TXT"
    else:
        donor = ("arc" if stem == "common" else stem).replace("_and_", "&").upper() + "_TABLE.EX3"
    require(donor in templates[mode], f"Missing donor for {mode}/{name}")
    rows = _DONOR_ROW_RE.findall(templates[mode][donor])
    require(len(rows) == count * 10, f"Donor route count: {mode}/{name}")
    lines = [s.strip() for s in raw.splitlines() if s.strip()]
    require(len(lines) == count * 11 + 2 and lines[0] == str(count).encode() and lines[-1] == b"ED",
            f"Expected {count} route groups and ED: {mode}/{name}")
    for group in range(count):
        start = 1 + group * 11
        label = f"{mode}/{name} group {group + 1}"
        require(lines[start] == b"10", f"{label}: expected 10 stages")
        for stage in range(1, 11):
            line = lines[start + stage]
            require(_ARCADE_STAGE_ROW_RE.fullmatch(line),
                    f"{label} stage {stage}: invalid columns {line!r}")
            actor, bg = map(int, rows[group * 10 + stage - 1])
            expected = (19 if mode == "react" and actor == 24 else actor,
                        battle_stage(mode, actor, bg), 0, 0, 0 if stage in scripted else -1, 0)
            require(tuple(map(int, line.split(b","))) == expected,
                    f"{label} stage {stage}: expected {expected}, got {line!r}")
            if stage in scripted:
                script = f"{stem}{stage:02}.txt"
                require(has_script(script), f"{label}: missing {script}")


def validate_arcades(catalog, payload):
    templates = read(ROOT / "source/data/legacy_templates.json")
    mode_tables = {"mbac": [], "react": []}
    for p in catalog.by_id:
        if p.startswith("common/mbac/routes/"):
            mode_tables["mbac"].append(p)
        elif p.startswith("common/react/routes/"):
            mode_tables["react"].append(p)
    for mode, count in (("mbac", 26), ("react", 19)):
        tables = mode_tables[mode]
        require(len(tables) == count, f"{mode} route inventory")
        for path in tables:
            name = path.rsplit("/", 1)[1]
            require(name.endswith("_table.txt"), path)
            for alias in (mode, "jpn", "eng"):
                key = f"story/battle/{alias}/{name}"
                route = catalog.routes[mode]["common"].get(key)
                require(route and route.rel_path == path, key)
            validate_arcade_table(mode, name, payload(path), templates,
                                  lambda script: all(f"{lang}/{mode}/scripts/{script}" in catalog.by_id
                                                     for lang in LOCALES))


def validate_chapter(raw, lang, number):
    chapter = json.loads(raw)
    label = f"{lang}/heroine12/chapters/{number:02}.json"
    fields = {"script": list, "speech_breaks": list, "text_cues": list,
              "mkf": dict, "imagelist": dict, "soundlist": dict}
    require(isinstance(chapter, dict) and type(chapter.get("chapter_id")) is int
            and chapter["chapter_id"] == number
            and all(isinstance(chapter.get(k), t) and chapter[k] for k, t in fields.items()), label)
    require(all(isinstance(op, dict) and isinstance(op.get("name"), str) and op["name"].strip()
                and isinstance(op.get("vars"), dict) for op in chapter["script"]), label)
    return [op["name"] for op in chapter["script"]]


def validate_players(catalog, payload):
    """Validate localized programs against their shared images, clocks and program order."""
    logo = "common/vn/ui/title_logo.png"
    records = catalog.by_id
    require(logo in records, "Expected one VN title logo")
    logo_sha = records[logo].sha256
    logo_matches = 0
    common_counts = Counter()
    common_digests = defaultdict(set)
    non_common_digests = set()
    locale_records = []
    for r in catalog.files:
        if r.sha256 == logo_sha:
            logo_matches += 1
        if r.lang == "common":
            tail = r.rel_path[7:]  # Strip canonical "common/" prefix.
            for prefix, _ in _COMMON_PLAYER_INVENTORY:
                if tail.startswith(prefix):
                    common_counts[prefix] += 1
                    common_digests[prefix].add(r.sha256)
                    break
        else:
            non_common_digests.add(r.sha256)
            if r.mode in ("vn", "drama", "heroine12"):
                locale_records.append(r)
    require(logo_matches == 1, "Expected one VN title logo")
    for prefix, count in _COMMON_PLAYER_INVENTORY:
        require(common_counts[prefix] == count, f"Common inventory: {prefix}")
        require(common_digests[prefix].isdisjoint(non_common_digests),
                f"Locale copy of common content: {prefix}")
    for r in locale_records:
        key = r.rel_path.split("/", 1)[1]
        # Captions and the common timeline have the same local name but distinct routes.
        require(("common/" + key not in records or key.startswith("drama/chapters/"))
                and resolve(catalog, r.mode, r.lang, key) == RouteEntry.override(r), r.rel_path)
        if key.endswith(".json"):
            require(r.encoding == "utf8", r.rel_path)
    # Parse each shared drama timeline once and reuse across all seven locales.
    timelines = {}
    for album, count in _DRAMA_ALBUMS:
        for i in range(1, count + 1):
            track = f"{album}/{i:02}"
            stem = f"drama/chapters/{track}"
            common = f"common/{stem}.json"
            timeline = json.loads(payload(common))
            timelines[track] = (common, stem, timeline["id"], len(timeline["cues"]))
    reference = None
    for lang in LOCALES:
        require(resolve(catalog, "vn", lang, "vn/ui/title_logo.png").rel_path == logo, lang)
        story = json.loads(payload(f"{lang}/vn/story.json"))
        ops = [row[0] for row in story["instructions"]]
        require(story["language"] == lang and len(ops) == 19466 and ops.count("page") == 4663
                and f"{lang}/vn/credits/staff.png" in records, f"VN program: {lang}")
        for key in ("heroine12/manifest.json", "drama/library.json"):
            require(json.loads(payload(f"{lang}/{key}"))["locale"] == lang, f"{lang}/{key}")
        chapters = [validate_chapter(payload(f"{lang}/heroine12/chapters/{i:02}.json"), lang, i)
                    for i in range(1, 14)]
        require(sum(map(len, chapters)) == 28479, f"Heroine12 program: {lang}")
        program = (ops, chapters)
        if reference is None:
            reference = program
        else:
            require(program == reference, f"Player instruction order: {lang}")
        cues = 0
        for album, count in _DRAMA_ALBUMS:
            for i in range(1, count + 1):
                track = f"{album}/{i:02}"
                common, stem, timeline_id, timeline_cues = timelines[track]
                text = json.loads(payload(f"{lang}/{stem}.json"))
                require(text["locale"] == lang and timeline_id == text["id"] == track
                        and timeline_cues == len(text["cues"]) > 0
                        and all(c["text"].strip() for c in text["cues"])
                        and resolve(catalog, "drama", lang, common).rel_path == common
                        and f"common/{stem}.ogg" in records
                        and (album != "radio" or f"common/{stem}.mp4" in records), f"{lang}/{stem}")
                cues += len(text["cues"])
        require(cues == 1973, f"Drama captions: {lang}")


_VS_ROW = re.compile(rb"(?m)^[ \t]*\d+[ \t]+\d+[ \t]+\d+[ \t]+")


def validate_script_text(lang, mode, files, payload, codec):
    """Scan the actual bitmap words, including Russian 8492, without a CP932 conversion."""
    require(codec is not None or mode == "vs", f"Missing script codec: {lang}/{mode}")
    totals = Counter()
    rows = 0
    for rel in files:
        raw = payload(rel)
        if mode == "vs":
            rows += len(_VS_ROW.findall(raw))
        if codec is None:
            continue
        for page in codec.scan(rel.rsplit("/", 1)[-1], raw):
            totals[page.kind] += 1
            lines = page.source.split("\n")
            require(0 < page.end - page.begin < 512 and len(lines) <= 4, (rel, page.key))
            for i, line in enumerate(lines):
                require(0 < codec.width(line, page.kind) <= codec.limit(page.kind, i == len(lines)-1),
                        (rel, page.key, "bitmap width"))
    if codec is not None:
        require(totals == _EXPECTED_SCRIPT_PAGES[mode], f"{lang}/{mode} page inventory: {totals}")
    if mode == "vs":
        require(rows == 1474, f"VS rows: {rows} ({lang})")


# --- Stage & Private Feature Validation ---


def shared_stage_override(mode, lang, key, selected):
    """Only localized stage art may mask these native companion banks."""
    if mode not in STAGES or selected.action != "override":
        return False
    if _MAP_BG00_RE.fullmatch(key):
        if lang == "zh" or (lang in _LATIN_EXT_LANGS and key.endswith(("55.dds", "58.dds"))):
            return selected.rel_path == f"{lang}/base/{key}"
        return lang == "kor" and selected.rel_path == "kor/mbac/art/" + key
    return (lang in _LATIN_EXT_LANGS and _MAP_BG01_RE.fullmatch(key)
            and selected.rel_path == f"{lang}/mbac/art/" + key)


def _check_stage_select_title(catalog, mode, lang, key, rel):
    expected = RouteEntry("override", rel, rel) if rel else _STOCK_ROUTE
    actual = resolve(catalog, mode, lang, key)
    require(actual == expected, f"Wrong {mode}/{lang}/{key}: {actual.rel_path or actual.action}, "
                                f"expected {rel or 'stock'}")


def _check_stage_select(catalog, mode, lang, stage, en_key, en_in_stock, jp_key, jp_in_stock,
                        view, view_in_stock):
    _check_stage_select_title(catalog, mode, lang, en_key, "" if en_in_stock else "common/base/" + en_key)
    if slot(lang) == "jpn" or lang in _LATIN_EXT_LANGS:
        if jp_in_stock:
            _check_stage_select_title(catalog, mode, lang, jp_key, "" if lang == "jpn" else f"{lang}/base/{jp_key}")
        else:
            _check_stage_select_title(catalog, mode, lang, jp_key, f"{lang}/mbac/art/grp/bgselect/chr_stsel{stage:02}.dds")

    route = resolve(catalog, mode, lang, view)
    require(route.action == "override" or (route.action == "stock" and view_in_stock),
            f"Missing {view} in {mode}/{lang}")


def validate_stage_select(catalog, mode, lang, stage, stock_gfx):
    """Check the scrolling list, localized title and preview independently of the font slot."""
    entries = stock_gfx.entries
    en_key = f"grp/bgselect/stsel_en/chr_stsel_en{stage:02}.dds"
    jp_key = f"grp/bgselect/stsel_jp/chr_stsel_jp{stage:02}.dds"
    view = f"grp/bgselect/stsel_view/chr_stsel_view{stage:02}.dds"
    _check_stage_select(
        catalog, mode, lang, stage,
        en_key, en_key in entries,
        jp_key, jp_key in entries,
        view, view in entries,
    )


def check_base_route(catalog, record, key):
    """Check both the base route and the effective fallback in every consumer."""
    for lang in LOCALES if record.lang == "common" else (record.lang,):
        for mode in MODES:
            expected = RouteEntry.override(record) if mode in record.allowed_modes else RouteEntry("stock")
            require(resolve(catalog, mode, lang, key) == expected, f"Wrong route: {mode}/{lang}/{key}")


def validate_eboss(catalog, payload, *, archived=False):
    from tag_ha6 import fixed_g_chaos

    tag_paths = {f"common/base/tag/data/{leaf}" for leaf in TAG_LEAVES}
    private = {r.rel_path: r for r in catalog.files if r.rel_path.split("/", 2)[2].startswith(("eboss/", "tag/"))}
    require(len(private) == 255 and tag_paths <= private.keys(), "Expected 11 TAG HA6 and 244 eboss files")
    aliases = defaultdict(list)
    for mode in MODES:
        for layer in LAYERS:
            for key, route in catalog.routes[mode][layer].items():
                if route.rel_path in private or key.startswith(("eboss/", "tag/")):
                    require(mode == "base" and route.rel_path in private and private[route.rel_path].lang == layer,
                            f"Unexpected private route: {mode}/{layer}/{key}")
                    aliases[route.rel_path].append(key)
    actual = []
    for rel, record in sorted(private.items()):
        keys = sorted(aliases[rel])
        require(record.mode == "base" and keys, f"Missing private base route: {rel}")
        if rel in tag_paths:
            require(keys == [rel.removeprefix("common/base/")] and record.allowed_modes == ("base",), rel)
            # The ordinary MBAC G666 is a separate, pre-existing record.
            host = keys[0].removeprefix("tag/")
            for mode in MODES:
                for lang in LOCALES:
                    route = resolve(catalog, mode, lang, host)
                    if mode == "mbac" and host == "data/g_chaos.ha6":
                        require(route.rel_path == "common/mbac/data/g_chaos.ha6", "MBAC G666 was replaced")
                    else:
                        require(route.action == "stock", f"TAG HA6 leaked into {mode}/{lang}/{host}")
        else:
            require(rel.startswith(f"{record.lang}/base/eboss/") and record.allowed_modes == CSS_MODES
                    and all(k.startswith("eboss/") for k in keys), f"Non-private eboss alias: {rel}")
        for key in keys:
            check_base_route(catalog, record, key)
        raw = payload(rel)
        require(len(raw) == record.bytes and sha256_bytes(raw) == record.sha256, f"Bad payload: {rel}")
        if rel == "common/base/tag/data/g_chaos.ha6":
            require(fixed_g_chaos(raw) == raw, "TAG G666 missing repaired PAT 109 spread")
        actual.append(dict(rel_path=rel, route_keys=keys, allowed_modes=list(record.allowed_modes),
                           bytes=record.bytes, sha256=record.sha256, encoding=record.encoding))
    # Standalone verification binds these same records and aliases via the full catalog proof.
    if not archived:
        manifest = json.loads(checked(WORK / "eboss_v2/eboss_v2_manifest.json", EBOSS_MANIFEST))
        require(actual == manifest["files"], "Private asset records or aliases differ from eboss_v2")
        eboss_style_rel = "zh/base/eboss/grp/c_sel_aa/csel_style00.png"
        base_style_rel = "zh/base/grp/c_sel_aa/csel_style00.png"
        require(base_style_rel in catalog.by_id and eboss_style_rel in catalog.by_id
                and catalog.by_id[base_style_rel].sha256 == catalog.by_id[eboss_style_rel].sha256,
                "Stale ZH base csel_style00.png differs from eboss style atlas")
        for rel, digest in manifest["staged_inputs"].items():
            require(rel in catalog.by_id, f"Missing eboss input: {rel}")
            actual_digest = catalog.by_id[rel].sha256
            if rel == base_style_rel:
                require(actual_digest in (digest, catalog.by_id[eboss_style_rel].sha256),
                        f"Changed eboss input: {rel}")
            else:
                require(actual_digest == digest, f"Changed eboss input: {rel}")


def validate_vorbis(raw, key, channels, hz):
    """Require the Vorbis identification, comment and setup packets in the Ogg stream."""
    require(len(raw) > 58 and raw.startswith(b"OggS\x00\x02") and raw[26:35] == b"\x01\x1e\x01vorbis"
            and struct.unpack_from("<IBI", raw, 35) == (0, channels, hz)
            and raw[57] == 1 and b"\x03vorbis" in raw and b"\x05vorbis" in raw,
            f"Invalid Vorbis headers: {key}")


def validate_prebattle(catalog, payload, *, archived=False):
    """Only the private base keys and their VS inheritance may select intro assets."""
    private = {r.rel_path: r for r in catalog.files if r.rel_path.split("/", 2)[2].startswith("prebattle/")}
    require(len(private) == 35, "Expected 35 prebattle assets")
    for mode in MODES:
        for layer in LAYERS:
            for key, route in catalog.routes[mode][layer].items():
                if key.startswith("prebattle/") or route.rel_path in private:
                    record = private.get("common/base/" + key)
                    require(layer == "common" and record is not None and
                            ((mode == "base" and route == RouteEntry.override(record)) or
                             (mode not in CSS_MODES and route == RouteEntry("absent"))),
                            f"Unexpected prebattle route: {mode}/{layer}/{key}")

    actual = []
    alias_key = "se/battle_se/pb_gakiha95.ogg"
    hosts = {"se/battle_se/pb_gakiha95.wav", alias_key}
    for rel, record in sorted(private.items()):
        require(rel.startswith("common/base/prebattle/") and record.allowed_modes == CSS_MODES, rel)
        key = rel.removeprefix("common/base/")
        hosts.add(key.removeprefix("prebattle/"))
        for mode in MODES:
            expected = RouteEntry.override(record) if mode in CSS_MODES else RouteEntry("absent")
            for lang in LOCALES:
                require(resolve(catalog, mode, lang, key) == expected, f"Wrong prebattle route: {mode}/{lang}/{key}")
        raw = payload(rel)
        require(len(raw) == record.bytes and sha256_bytes(raw) == record.sha256, f"Bad payload: {rel}")
        actual.append(dict(rel_path=rel, route_keys=[key], allowed_modes=list(record.allowed_modes),
                           bytes=record.bytes, sha256=record.sha256, encoding=record.encoding))

    # The VN battle already owns one unprefixed list. Arcade uses the ordinary base keys.
    for host in hosts:
        for mode in MODES:
            expected = RouteEntry("stock")
            if mode == "vn" and host == "data/g_akiha_selist.txt":
                expected = RouteEntry.override(catalog.by_id["common/vn/battle/" + host])
            for lang in LOCALES:
                require(resolve(catalog, mode, lang, host) == expected, f"Changed host route: {mode}/{lang}/{host}")

    # Only the authorized prebattle hook opens this VN record outside VN mode.
    voice = catalog.by_id[PREBATTLE_VN_OGG]
    raw = payload(PREBATTLE_VN_OGG)
    validate_vorbis(raw, PREBATTLE_VN_OGG, 1, 22050)
    require(voice.allowed_modes == ("vn",) and sum(r.sha256 == voice.sha256 for r in catalog.files) == 1
            and len(raw) == voice.bytes and sha256_bytes(raw) == voice.sha256,
            "Missing or duplicated VN G-Akiha OGG")
    if not archived:
        manifest = json.loads(checked(WORK / "prebattle_v2/prebattle_v2_manifest.json", PREBATTLE_MANIFEST))
        require(actual == manifest["files"], "Private asset records or aliases differ from prebattle_v2")
        alias = manifest["runtime_aliases"]["prebattle/" + alias_key]
        require(len(manifest["runtime_aliases"]) == 1 and alias["host_key"] == alias_key
                and alias["target"] == PREBATTLE_VN_OGG and alias["allowed_modes"] == list(CSS_MODES)
                and alias["sha256"] == manifest["staged_inputs"][PREBATTLE_VN_OGG] == voice.sha256,
                "Invalid private G-Akiha OGG alias")
        for rel, digest in manifest["staged_inputs"].items():
            require(rel in catalog.by_id and catalog.by_id[rel].sha256 == digest, f"Changed prebattle input: {rel}")
        return manifest


def validate_css_bgm(catalog, payload):
    table = catalog.by_id["common/base/bgm/bgm.txt"]
    raw = payload(table.rel_path)
    require(raw == css_bgm_table(raw) and table.bytes == len(raw) and table.sha256 == sha256_bytes(raw),
            "Missing CSS sections or changed BGM table")
    require(set(table.allowed_modes) == set(STAGES), "Changed bgm.txt consumers")
    check_base_route(catalog, table, "bgm/bgm.txt")
    paths = {t.rel_path for t in BGM_ENTRIES} | {table.rel_path}
    aliases = {(mode, layer, key, route.rel_path)
               for mode, layers in catalog.routes.items() for layer, entries in layers.items()
               for key, route in entries.items() if route.rel_path in paths}
    require(aliases == {("base", "common", p.removeprefix("common/base/"), p) for p in paths},
            "Unexpected CSS audio aliases")
    expected = ((122, "mb02_css", "25.644949"), (123, "mbaa_css", "19.221457"), (124, "uni_css", "36.717965"))
    require(tuple((t.slot, t.stem, t.loop_pos) for t in BGM_ENTRIES) == expected, "CSS track or loop mismatch")
    leaf_to_slot = {f"{t.stem}.ogg": t.slot for t in BGM_ENTRIES}
    sha_to_slots = defaultdict(list)
    for t in BGM_ENTRIES:
        sha_to_slots[t.expected_sha256].append(t.slot)
    copies_by_slot = defaultdict(list)
    for r in catalog.files:
        matched = set()
        leaf = r.rel_path.rsplit("/", 1)[-1]
        if leaf in leaf_to_slot:
            matched.add(leaf_to_slot[leaf])
        if r.sha256 in sha_to_slots:
            matched.update(sha_to_slots[r.sha256])
        for slot_id in matched:
            copies_by_slot[slot_id].append(r)
    for t in BGM_ENTRIES:
        header = f"[BGM_{t.slot:03d}]".encode("ascii")
        section = header + f"\r\nFile = {t.stem}\r\nIsLoop = 1\r\nLoopPos = {t.loop_pos}\r\n".encode("ascii")
        require(raw.count(header) == 1 and section in raw, f"Invalid CSS BGM section {t.slot}")
        copies = copies_by_slot[t.slot]
        require(len(copies) == 1 and copies[0].rel_path == t.rel_path, f"Expected one copy of {t.route_key}")
        record = copies[0]
        ogg = payload(t.rel_path)
        require(record.allowed_modes == CSS_MODES and len(ogg) == record.bytes == t.expected_size
                and sha256_bytes(ogg) == record.sha256 == t.expected_sha256, f"Bad CSS track: {t.rel_path}")
        check_base_route(catalog, record, t.route_key)
    # Slot 99 still selects the original three tracks via edition-specific resolution.
    for lang in LOCALES:
        for mode in ("base", "vs", "mbac", "react"):
            route = resolve(catalog, mode, lang, "bgm/bgmme99.ogg")
            require(route.action == "stock" if mode in CSS_MODES else
                    route.rel_path == f"common/{mode}/bgm/bgmme99.ogg", f"Changed {mode}/{lang} CSS BGM 99")


def validate_expansion(catalog):
    voices, openings, seasonal, special = [], [], [], []
    has_special_movie = False
    for r in catalog.files:
        rel = r.rel_path
        if r.mode == "special":
            special.append(r)
            if rel.startswith("common/special/movie/"):
                has_special_movie = True
        elif rel.startswith("common/base/"):
            sub = rel[12:]
            if sub.startswith("voices/"):
                voices.append(r)
            elif sub.startswith("movie/"):
                openings.append(r)
            elif sub.startswith("seasonal/"):
                seasonal.append(r)
    inventory = sorted((r.rel_path, r.bytes, r.sha256) for r in voices)
    require(len(voices) == 207 and sha256_bytes(json.dumps(inventory, separators=(",", ":")).encode())
            == VOICE_INVENTORY_SHA256, "Unapproved announcer inventory")
    require({r.rel_path for r in openings} == {*SPECIAL_OPENINGS, "common/base/movie/muji_op.mpg",
                                               "common/base/movie/mbac_op.mpg"} and not has_special_movie,
            "Expected all four openings in common/base/movie")
    require({r.rel_path for r in seasonal} == {f"common/base/seasonal/{name}.png" for name in
            ("birthday00", "christmas", "fan", "newyear00", "newyear01", "snowflake")},
            "Incomplete seasonal menu")
    private = {}
    for r in chain(voices, openings, seasonal):
        require(r.mode == "base" and r.allowed_modes == ("base",) and r.encoding == "binary", r.id)
        private[r.id] = ("base", "common", r.rel_path.removeprefix("common/base/"))
    require(len(special) == 1097 and "common/special/win_quotes_catalog.json" in catalog.by_id,
            "Incomplete Special catalogs")
    for r in special:
        require(r.allowed_modes == ("special",) and r.lang == "common" and
                r.encoding == ("utf8" if r.rel_path.endswith(".json") else "binary"), r.id)
        private[r.id] = ("special", "common", r.rel_path.removeprefix("common/"))
    for mode, layers in catalog.routes.items():
        for lang, routes in layers.items():
            for key, route in routes.items():
                if route.file_id in private:
                    require(private.pop(route.file_id) == (mode, lang, key), "Wrong private route: " + key)
                elif route.file_id.startswith(("common/base/voices/", "common/base/movie/",
                                                "common/base/seasonal/", "common/special/")):
                    raise ValueError("Duplicate private route: " + key)
    require(not private, "Missing private route")
    return {r.rel_path for r in voices if r.rel_path.endswith(".wav")}


# --- Master Catalog Validation ---


def _validate_route_reachability(catalog):
    reached = set()
    for mode in MODES:
        for layer in LAYERS:
            for key, route in catalog.routes[mode][layer].items():
                if route.action == "absent":
                    # validate_prebattle checks the complete set of terminal misses and their effective lookups.
                    require(key.startswith("prebattle/") and layer == "common" and mode not in CSS_MODES,
                            f"Unexpected absent route: {mode}/{layer}/{key}")
                    continue
                require(route.action == "override" and not key.startswith(("extra/", "packs/", "loose/")), key)
                for lang in LOCALES if layer == "common" else (layer,):
                    selected = resolve(catalog, mode, lang, key)
                    if selected == route:
                        reached.add(route.file_id)
                    else:
                        require(layer == "common" and shared_stage_override(mode, lang, key, selected),
                                f"Shadowed: {mode}/{lang}/{key}")
    require(reached == catalog.by_id.keys(), "Unreachable manifest record")


def _validate_file_inventory(catalog, allowed_wavs):
    bucket_counts = Counter()
    script_files = defaultdict(list)
    mbac_plates = defaultdict(list)
    boss_plates = defaultdict(list)
    eng_moves = []
    for r in catalog.files:
        rel = r.rel_path
        require(not rel.lower().endswith(".wav") or rel in allowed_wavs, f"WAV in v2 release: {rel}")
        require(r.id == rel and _FORBIDDEN_PARTS.isdisjoint(rel.split("/")), r.id)
        require(not rel.endswith((".p", ".obj", ".exe", ".dll", ".log", ".bak", ".tmp", ".py")), r.id)
        require(not rel.startswith(_RETIRED_UI_PREFIXES), f"Retired legacy UI file leaked: {rel}")
        require(r.font_set_id == FONT_SETS.get(r.encoding, ""), f"Wrong font set: {r.id}")
        if r.encoding in FONT_SETS or r.encoding.endswith("-ui"):
            require(r.encoding in LOCAL_ENCODINGS.get(r.lang, ()), f"Encoding leak: {r.id}")
        bucket_counts[(r.lang, r.mode)] += 1
        local = rel.split("/", 2)[2]
        if r.lang == "eng" and r.mode == "base" and local.startswith("grp/command/com_txt/"):
            eng_moves.append(rel)
        if r.lang in _LOCALES_SET:
            if r.mode == "boss_rush" and local.endswith(".dds"):
                boss_plates[r.lang].append(rel)
            if r.mode == "base":
                if local.startswith("story/battle/"):
                    script_files[(r.lang, "base")].append(rel)
                elif local.startswith("eboss/story/battle/"):
                    script_files[(r.lang, "eboss")].append(rel)
            elif r.mode == "vs":
                script_files[(r.lang, "vs")].append(rel)
            elif r.mode in ("mbac", "react", "boss_rush") and local.startswith("scripts/"):
                script_files[(r.lang, r.mode)].append(rel)
            elif r.mode == "mbac" and local.startswith("art/"):
                mbac_plates[r.lang].append(rel)
    return bucket_counts, script_files, mbac_plates, boss_plates, eng_moves


def _validate_locale_bundles(catalog, payload, menus, game, packs, *, archived,
                             bucket_counts, script_files, mbac_plates):
    records = catalog.by_id
    if menus:
        from trilang_base_ui import SPEC, menu_ini, option_ini
        menu_spec = read(SPEC)
        stock_info = open_pac(game / "0004.p", packs)
    keys = []
    for lang in LOCALES:
        info = resolve(catalog, "base", lang, f"information/{slot(lang)}/gamemenuinfo.ini")
        require(info.rel_path == f"{lang}/base/information/gamemenuinfo.ini"
                and records[info.file_id].encoding == ui_encoding(lang),
                f"Wrong gamemenuinfo.ini locale: {lang}")
        keys.append(info_keys(payload(info.rel_path), lang))
        native, alias = system_keys(lang)
        opts = resolve(catalog, "base", lang, native)
        require(opts.rel_path == f"{lang}/base/information/system_info.ini"
                and records[opts.file_id].encoding == ui_encoding(lang)
                and all(resolve(catalog, mode, lang, key) == opts for mode in MODES for key in (native, alias))
                and payload(opts.rel_path).decode(UI_CODECS[lang]).count("SELECT_LANGUAGE = ") == 1,
                f"Wrong language option or alias: {lang}")
        if menus:
            files = menus[lang]["files"]
            require(records[info.file_id].sha256 == files["information/gamemenuinfo.ini"]
                    and records[opts.file_id].sha256 == files["information/optioninfo.ini"]
                    and records[f"{lang}/base/menu_atlas_0.dds"].sha256 == files[f"menu_atlas_{lang}.dds"]
                    and payload(info.rel_path) == menu_ini(stock_info, menu_spec, lang)
                    and payload(opts.rel_path) == option_ini(stock_info, menu_spec, lang),
                    f"Stale menu or options: {lang}")
        for name in LOCALES:
            route = resolve(catalog, "base", lang, f"grp/menu_atlas_{name}.dds")
            require(route.rel_path == (f"{lang}/base/menu_atlas_0.dds" if name == lang else ""), "Atlas leak")
        counts = {"vs": 42, "mbac": 128, "react": 131, "boss_rush": 56, "eboss": 2}
        codec = None
        if lang in _NEW_LANGS_SET:
            counts["base"] = 224
            if not archived:
                from trilang_legacy_arcades import BitmapText
                codec = BitmapText(lang, {})
        lang_slot = slot(lang)
        expected_encoding = script_encoding(lang)
        for mode, expected in counts.items():
            files = script_files[(lang, mode)]
            require(len(files) == expected, f"Incomplete {lang}/{mode}")
            scope = "base" if mode == "eboss" else mode
            key_prefix = f"eboss/story/battle/{lang_slot}/" if mode == "eboss" else f"story/battle/{lang_slot}/"
            for p in files:
                key = key_prefix + p.rsplit("/", 1)[-1]
                require(records[p].encoding == expected_encoding
                        and resolve(catalog, scope, lang, key).rel_path == p, p)
            if codec is not None or mode == "vs":
                validate_script_text(lang, mode, files, payload, codec)
        for mode, count in (("vn", 55), ("drama", 37), ("heroine12", 153)):
            require(bucket_counts[(lang, mode)] == count, f"{lang}/{mode}")
        plates = mbac_plates[lang]
        require(len(plates) == {"jpn": 32, "eng": 8, "zh": 32, "kor": 56, "rus": 56, "fra": 56, "spa": 56}[lang],
                f"Plate set: {lang}")
        for p in plates:
            key = art_key(lang, p.split("/art/")[1])
            modes = STAGES if key.startswith(("grp/bgselect/", "grp/nextstage_aa/bg_name/")) else ("mbac",)
            for mode in modes:
                require(resolve(catalog, mode, lang, key).rel_path == p, key)
    require(all(k == keys[0] for k in keys), "Inconsistent menu keys")


def _validate_shared_assets(catalog, boss_plates):
    records = catalog.by_id
    for name, digest in SAKURA.items():
        require(records[f"eng/heroine12/image/{name}.jpg"].sha256 == digest, name)
    for mode in ("mbac", "react"):
        for key in catalog.routes[mode]["common"]:
            if key in ("grp/win_aa/win_chara/win_chara_2600.png", "grp/win_aa/win_chara/win_chara_2700.png"):
                continue  # MBAC-exclusive non-stock bosses (no stock MBAACC win portrait exists)
            require(not key.startswith(("grp/win_aa/win_chara/", "grp/ending/ed_staff", "grp/ending/staffroll")),
                    f"Legacy win portrait or ED leaked into {mode}: {key}")
    for lang in LOCALES:
        plates = boss_plates[lang]
        require(len(plates) == 8 and records[f"{lang}/boss_rush/grp/nextstage_aa/c_name/map_cn16.dds"].sha256
                == _G_AKIHA_NAMEPLATES[lang], f"Boss Rush nameplates: {lang}")
        for p in plates:
            key = art_key(lang, p.split("/", 2)[2])
            require(resolve(catalog, "boss_rush", lang, key).rel_path == p, p)
        sr = resolve(catalog, "base", lang, "grp/win_aa/survival00.dds")
        require(sr.action == "override" and sr.rel_path == "common/base/grp/win_aa/survival00.dds"
                and records[sr.rel_path].sha256 == SURVIVAL00_SHA256, ("survival00.dds", lang))


def _validate_stage_matrix(catalog, game, packs):
    records = catalog.by_id
    # Verify Black G666 PAni separation across all seven layers.
    require("common/mbac/data/g_chaos.pat" not in records, "Shared g_chaos.pat leak")
    for lang, digest_expected in _G_CHAOS_PATS.items():
        route = resolve(catalog, "mbac", lang, "data/g_chaos.pat")
        rel = f"{lang}/mbac/data/g_chaos.pat"
        require(route.action == "override" and route.rel_path == rel
                and records[rel].sha256 == digest_expected, ("g_chaos.pat route/hash", lang))
    # Verify opening ending black backdrop resolves in BOTH Re-ACT and MBAC (XH 9800 1).
    for mode in ("mbac", "react"):
        for lang in LOCALES:
            for leaf in ("ed_chabg98_00.dds", "ed_chabg98a_00.dds"):
                require(resolve(catalog, mode, lang, f"grp/ending/ed_bg/{leaf}").action == "override",
                        f"Missing {leaf} in {mode}/{lang}")
    # Verify all 7 Boss Rush / G-Akiha ko_name BMPs resolve in base (startup preload 0x00500010)
    # and all fight modes, and G-Akiha shared VS/Win textures resolve in base/vn/boss_rush/vs.
    ko_keys = tuple(f"grp/roundcall_aa/ko/ko_name/ko_name{cid:02}.bmp" for cid in (16, 53, 58, 59, 72, 73, 85))
    for lang in LOCALES:
        for ko_key in ko_keys:
            for mode in FIGHTS:
                require(resolve(catalog, mode, lang, ko_key).action == "override",
                        f"Missing {ko_key} in {mode}/{lang}")
        for gakiha_key in GAKIHA_SHARED_KEYS:
            for mode in GAKIHA_MODES:
                require(resolve(catalog, mode, lang, gakiha_key).action == "override",
                        f"Missing {gakiha_key} in {mode}/{lang}")
    # Verify all 77 stage slots across all five stage modes and locales.
    stock_gfx = open_pac(game / "0003.p", packs)
    for key in signed_stage_titles():
        rel = "common/base/" + key
        require(rel in records and all(resolve(catalog, mode, "eng", key).rel_path == rel for mode in STAGES),
                f"Missing shared stage title: {key}")
    stage_slots = (*range(60), *range(68, 85))
    gfx_entries = stock_gfx.entries
    stage_select_keys = {
        s: (
            en_key := f"grp/bgselect/stsel_en/chr_stsel_en{s:02}.dds", en_key in gfx_entries,
            jp_key := f"grp/bgselect/stsel_jp/chr_stsel_jp{s:02}.dds", jp_key in gfx_entries,
            view := f"grp/bgselect/stsel_view/chr_stsel_view{s:02}.dds", view in gfx_entries,
        )
        for s in stage_slots
    }
    nextstage_keys = {
        s: tuple(
            (key, key in gfx_entries)
            for key in (
                f"grp/nextstage_aa/bg_name/map_bg00{s:02}.dds",
                f"grp/nextstage_aa/bg_name/map_bg01{s:02}.dds",
                f"grp/nextstage_aa/bg_name/map_bg02{s:02}.png",
                f"grp/nextstage_aa/info_bg/map_infobg{s:02}.dds",
            )
        )
        for s in stage_slots if s != 0
    }
    for mode in STAGES:
        for lang in LOCALES:
            for s in stage_slots:
                _check_stage_select(catalog, mode, lang, s, *stage_select_keys[s])
                if s != 0:
                    for key, in_stock in nextstage_keys[s]:
                        r = resolve(catalog, mode, lang, key)
                        require(r.action == "override" or in_stock,
                                f"Missing {key} in {mode}/{lang}")


def validate(catalog, payload, game=GAME, *, archived=False, packs=None):
    """Master invariants shared by the staged, installed and ZIP readback paths."""
    packs = PackPool.coerce(packs)
    check_stock(catalog)
    require(catalog.locales == LOCALES and set(catalog.routes) == set(MODES)
            and all(set(layers) == set(LAYERS) for layers in catalog.routes.values()), "Incomplete locale matrix")
    menus = None if archived else validate_menu_tables()
    _validate_route_reachability(catalog)
    allowed_wavs = validate_expansion(catalog)
    bucket_counts, script_files, mbac_plates, boss_plates, eng_moves = _validate_file_inventory(
        catalog, allowed_wavs)
    validate_fonts(catalog, payload)
    validate_players(catalog, payload)
    _validate_locale_bundles(
        catalog, payload, menus, game, packs, archived=archived,
        bucket_counts=bucket_counts, script_files=script_files, mbac_plates=mbac_plates)
    records = catalog.by_id
    for ini_name in ("pauseinfo.ini", "training.ini", "steamnetworkinfo.ini",
                     "netvsselectword.ini", "netvskillinfoword.ini"):
        require(f"eng/base/information/{ini_name}" not in records
                and resolve(catalog, "base", "eng", f"information/eng/{ini_name}").action == "stock",
                f"Unexpected EN base INI override: {ini_name}")
    require(not eng_moves, f"Unexpected EN base move overrides: {len(eng_moves)} files")
    validate_arcades(catalog, payload)
    validate_eng_scripts(catalog, payload, game, packs=packs)
    _validate_shared_assets(catalog, boss_plates)
    validate_eboss(catalog, payload, archived=archived)
    validate_prebattle(catalog, payload, archived=archived)
    validate_css_bgm(catalog, payload)
    # Verify published common/mbac/data/g_chaos.ha6 has the repaired PAT 109 explosion spread.
    from tag_ha6 import fixed_g_chaos
    g_chaos_ha6 = payload("common/mbac/data/g_chaos.ha6")
    require(fixed_g_chaos(g_chaos_ha6) == g_chaos_ha6, "g_chaos.ha6 missing repaired PAT 109 explosion spread")
    _validate_stage_matrix(catalog, game, packs)
