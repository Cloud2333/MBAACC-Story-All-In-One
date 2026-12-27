"""Assemble the signed five-language stages. Never install into the Steam directory."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import struct
import sys

sys.dont_write_bytecode = True
from arcade_stages import VARIANT_BGM_ALIASES, VARIANT_STAGES
from asset_io import default_game_dir
from catalog import (ActivePointer, Catalog, FileRecord, LAYERS, LOCAL_ENCODINGS, LOCALES, MODES, RouteEntry, STOCK_FILES,
                     _parse, _plain, atomic_write, canonical, file_hash, normalize_path,
                     publish_validated_catalog, require, resolve, verify_release, verify_release_tree,
                     verify_revision)

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/builders"))
from prepare_css_bgm import BGM_ENTRIES, BGM_SECTIONS, make_css_bgms

GAME = default_game_dir()
WORK = ROOT / ".build/work"
STAGE = ROOT / ".build/stage/v2_release"
BASELINE = STAGE.parent / "v2_zh_baseline"
GENERATED = ROOT / ".build/generated"
# SHA-256 of canonical Appendix C stock_hashes, independent of the selected manifest.
STOCK_PIN = "c0dda5ceabbf165b697b5d50be3c2e6601672c7e3f92008da4e72a7aa22cb542"
BASELINE_REV = "cc4e98fb7bc9ce4c502b"
FONT_SET_ZH = "28a1dd8be4d32e99a0be"
FONT_SET_KOR = "44309677e7854adbc718"
FONT_SET_RUS = "1fd1095f6b27fd982c59"
FONT_SET = FONT_SET_ZH  # Imported by the frozen Chinese script compiler.
FONT_SETS = {"bitmap-zh": FONT_SET_ZH, "bitmap-kor": FONT_SET_KOR, "bitmap-rus": FONT_SET_RUS}
UI_CODECS = {"jpn": "cp932", "eng": "cp932", "zh": "cp936", "kor": "cp949", "rus": "cp1251"}
MENU_COUNT = 354
NEW_LANGS = ("kor", "rus")
FONTEX00_SHA256 = "0e05410e2d945db4fd93506289fe0acc25cd638b0bcc37892fa7efe2f5b1c819"
FONT_DDS = {
    "zh": ("grp/fontex00.dds", FONTEX00_SHA256),
    "kor": ("grp/fontex00.dds", "031b4f28c91892b93ad6b9298600ea0492a9ab080e213f39ceeae4b2a5cee0a3"),
    "rus": ("grp/fontex00_eng.dds", "652e8d33d8083f88c84a35924f58c7ef8d156f19edd651e8e4dec577e3c58b46"),
}
SURVIVAL00_SHA256 = "d82cfa4fbac4e37c4de453b0ee77154763074e138079a8ae69384b73cb34ea58"
EN_BASE_WIN_SET_SHA256 = "1b00aff8fb966d109700b268dae1be194e59c2a39cf7867a3e98df7d22dc579c"
# Standalone proof for the approved master when the matching build inputs
# are absent. Bind every record and route to the exact set of stage pins.
STANDALONE_SHA256 = "b4690f10438597ade2c4aee815cb8d27228660f64397293118942988fa40d901"
FONTS = ("font.fnt", "fontl.fnt", "fonts.fnt")
FONT_BANKS = {"zh": FONTS, "kor": FONTS, "rus": ("fontl_eng.fnt",)}
FIGHTS = ("base", "mbac", "react", "boss_rush", "vs", "vn")
STAGES = ("base", "mbac", "react", "boss_rush", "vs")
ARCADES = ("base", "mbac", "react", "boss_rush")
# Approved Megabayashi Sakurako + 石杖火铊 ZH art + Round 3 cross-audit & visual fixes.
HEROINE12_MANIFEST = "663fadc2b13b0e7fcc5b8ea1cfde88d9e6345dd388c64a255adaa590912906cf"
SAKURA = {
    "064136ce7044f39324904da11dda1176": "6096d9b0263390b8f8e7953fe8fe5f37edaedfb87761370d4656d7e46cd1395d",
    "fc23a9fc71dc85bdf9ccfad0bf755f48": "df40c14c41203259945f817cebc9a8f410ca9cbac7ed0114d4e6c00bba04894a",
}
BASE_UI_MANIFEST = "ee6bb705e7089420a6b4c30cceb730723512f5277891575da2b9a39c0af2b936"
EBOSS_MANIFEST = "04b4fe79a9f9df013d98db836b5d7bca9b4d3368294d4ab04abc0f87dfc64186"
PREBATTLE_MANIFEST = "9d14e03c08d1f93e7c1f60ebde7df189f5d34a2d4f36ce09b8b9ab7c56c3a250"
PREBATTLE_VN_OGG = "common/vn/battle/se/battle_se/vn_gakiha95.ogg"
TAG_LEAVES = ("hisui_0.ha6", "hisui_1.ha6", "p_arc.ha6", "p_ciel.ha6", "ries.ha6", "roa.ha6",
              "ryougi.ha6", "s_akiha.ha6", "g_akiha.ha6", "g_chaos.ha6", "hermes.ha6")
CSS_MODES = ("base", "vs")
# The approved v1 table already includes the dialogue, ending and variant-stage cues.
BGM_PREFIX_SHA256 = "49d38f774ca7d8387cd76dccb64117dbda4438f99defc8e38b83f9ab0b4e60df"
VN_MANIFEST = "88ea66ccb3ecfa40d69fa3d4c4a32f368a91de1e0c58a835d2ceaabbcb053597"
LEGACY_ARCADES_MANIFEST = "47976b259d77f366aec24a12f3849521c40a7c763df04d5474d78b8441675c06"
DRAMA_MANIFEST = "41dd5536918498dab9c7875eabc353af0dec24cf83013648f3d6486e07c6cebf"
BOSS_RUSH_MANIFEST = "2837db5d867205132786a3ff54e40188792724e6f3125688635a97d077c0524b"
STAGE_PINS = {
    "base_ui": BASE_UI_MANIFEST,
    "base_fonts_ui": "d57a612ab826478852417ac24e682aafcd1a65ac4041f9c51f63c6b60751993c",
    "apm_vs_eboss_legacy": "12fdf12861881a595ffe5b114890ca7ac60e6f47862256324a3cbcb2b70dfcda",
    "eboss_v2": EBOSS_MANIFEST,
    "prebattle_v2": PREBATTLE_MANIFEST,
    "vn_v2": VN_MANIFEST,
    "legacy_arcades_v2": LEGACY_ARCADES_MANIFEST,
    "boss_rush": BOSS_RUSH_MANIFEST,
    "drama_v2": DRAMA_MANIFEST,
    "heroine12_v2": HEROINE12_MANIFEST,
}
INPUTS = {
    "base_ui": (25, {"base"}),
    "eboss_v2": (203, {"base"}),
    "prebattle_v2": (30, {"base"}),
    "vn_v2": (565, {"vn"}),
    "legacy_arcades_v2": (2326, {"base", "mbac", "react", "vs"}),
    "boss_rush": (626, {"boss_rush"}),
    "drama_v2": (315, {"drama"}),
    "heroine12_v2": (1244, {"heroine12"}),
}
NON_RUNTIME = {"review_credits_ui.png", "review_eng_extra_art.png", "review_jpn_extra_art.png",
               "art_audit.json", "boss_rush_menu.json", "review_nameplates.png",
               "common/boss_rush/audio-audit.json"}


def signed_stage_titles():
    """Shared companions that supersede v1 files under the same native key."""
    from prepare_stage_titles import ROUNDCALL_TITLES, TITLES
    return ({f"grp/nextstage_aa/bg_name/map_bg01{i:02}.dds" for i in VARIANT_STAGES}
            | {f"grp/nextstage_aa/bg_name/map_bg02{i:02}.png" for i in TITLES}
            | {f"grp/roundcall_aa/round/rd_stage/rd_st{i:02}.bmp" for i in ROUNDCALL_TITLES})


def read(path):
    return json.loads(path.read_bytes())


def require_files(*paths):
    missing = [str(p) for p in paths if not p.is_file() or p.stat().st_size == 0]
    require(not missing, "Missing or empty input files: " + ", ".join(missing))


def checked(path, expected):
    raw = path.read_bytes()
    require(sha256(raw).hexdigest() == expected, f"Input SHA-256 mismatch: {path}")
    return raw


def slot(lang):
    return "eng" if lang in ("eng", "rus") else "jpn"


def stage_manifest(name):
    if name in ("base_fonts_ui", "apm_vs_eboss_legacy"):
        return WORK / "i18n_5lang_art" / name / "manifest.json"
    root = WORK / "wave_1c2" if name in ("vn_v2", "drama_v2", "heroine12_v2") else WORK
    return root / name / (name + "_manifest.json")


def ui_encoding(lang):
    return LOCAL_ENCODINGS[lang][1] if lang in LOCAL_ENCODINGS else "cp932"


def script_encoding(lang):
    return LOCAL_ENCODINGS[lang][0] if lang in LOCAL_ENCODINGS else "bitmap-stock"


def active_win_names(pack):
    prefix = "story/battle/eng/"
    names = {p[len(prefix):] for p in pack.entries if p.startswith(prefix) and p.endswith("_win.txt")}
    names -= {"gakiha_win.txt", "g_chaos_win.txt"}  # empty / unused Steam tables
    require(len(names) == 36, f"Active EN WIN count: {len(names)}")
    return sorted(names)


def system_keys(lang):
    return [f"information/{slot(lang)}/{name}.ini" for name in ("optioninfo", "system_info")]


def art_key(lang, key):
    folder, name = key.rsplit("/", 1)
    if folder == "grp/bgselect":
        tag = "en" if lang == "eng" else "jp"
        return f"{folder}/stsel_{tag}/" + name.replace("stsel", "stsel_" + tag)
    if folder in ("story/st_name", "grp/nextstage_aa/c_name"):
        return f"{folder}/{slot(lang)}/{name}"
    return key


def info_keys(data, lang):
    raw = data.decode(UI_CODECS[lang])
    keys = re.findall(r"(?m)^[ \t]*([A-Za-z0-9_]+)[ \t]*=", raw.split("[Information]", 1)[1])
    require(len(keys) == len(set(keys)) == 83 and "TEAM_MARKERS_ALWAYS" in keys, f"Menu keys: {lang}")
    return set(keys)


def check_menu_rows(rows, lang):
    require([row["id"] for row in rows] == list(range(MENU_COUNT))
            and rows[138]["key"] == "SIMPLIFIED_CHINESE" and rows[351]["key"] == "TEAM_MARKERS_ALWAYS"
            and rows[352]["key"] == "KOREAN" and rows[353]["key"] == "RUSSIAN",
            f"Menu ID assignment: {lang}")
    for i, label in ((138, "简体中文"), (352, "한국어"), (353, "Русский")):
        require(rows[i]["label"] == label and rows[i]["sprite"] and len(rows[i]["placement"]) == 7,
                f"Language option {i}: {lang}")


def validate_menu_tables():
    folder = WORK / "base_ui"
    manifest = json.loads(checked(folder / "base_ui_manifest.json", BASE_UI_MANIFEST))
    header = checked(folder / "trilang_tables.inc", manifest["header_sha256"])
    require(set(manifest["locales"]) == set(LOCALES) and b"unsigned count = 354;" in header
            and b"SIMPLIFIED_CHINESEId = 138;" in header and b"TEAM_MARKERS_ALWAYSId = 351;" in header
            and b"KOREANId = 352;" in header and b"RUSSIANId = 353;" in header,
            "Stale five-language menu IDs")
    for lang in LOCALES:
        spec = manifest["locales"][lang]
        require(spec["keys"] == 83, f"Wrong menu key count: {lang}")
        name = f"menu_atlas_{lang}.json"
        data = checked(folder / lang / "base" / name, spec["files"][name])
        page = json.loads(data)
        require(page["locale"] == lang and page["size"] == spec["size"], f"Wrong menu page: {lang}")
        check_menu_rows(page["rows"], lang)
    return manifest["locales"]


def localized_ini_files(info, graphics, lang, menu):
    """Keep the stock controls, including four CP932 SA markers embedded in localized UI."""
    from trilang_base_ui import SPEC, STOCK_HINTS, checked_bytes, information_bytes, localized_information

    native = slot(lang)
    localized_information(info, lang, native, read(SPEC))
    for name, text in menu["information_inis"].items():
        if name in STOCK_HINTS:  # base_ui publishes the two signed tables for every language.
            continue
        host = f"information/{native}/{name}"
        stock = info.read(host).decode("cp932")
        yield [host], information_bytes(text, stock, lang, name), "0004.p"

    host = "grp/training/training.ini"
    keys = re.findall(rb"(?m)^[ \t]*(\w+)[ \t]*=", graphics.read(host))
    panel = menu["training_panel"]
    require(len(keys) == len(panel) == 108 and {k.decode() for k in keys} == panel.keys(),
            f"Training keys: {lang}")
    lines = [k + b" = " + checked_bytes(panel[k.decode()], lang, k) for k in keys]
    yield [host], b"\r\n".join([b"[string]", b"", *lines, b""]), "0003.p"


def localized_move_lists(graphics, codec, names):
    """Use JP as the translation key and preserve each native list's commands and flags."""
    import extra_text
    import story

    files, moves = extra_text.source_files(graphics)
    require(moves and len(files) == 94 and len(names) == 547, "Command list inventory")
    seen = set()
    for jp, source in files.items():
        host = jp.replace("/jpn/", f"/{slot(codec.lang)}/")
        raw = source if host == jp else graphics.read(host)
        original = [v for *_, v, _ in extra_text.pieces({jp: source}, True)]
        fields = extra_text.pieces({host: raw}, True)
        spans = []
        for name, (_, start, end, _, _) in zip(original, fields, strict=True):
            text = codec.normalize(names[name])
            value = codec.encode(text)
            require(0 < len(value) <= 254 and codec.decode(value) == text, (host, name))
            spans.append((start, end, value))
            seen.add(name)
        yield host, story.replace_spans(raw, spans)
    require(seen == names.keys(), f"Incomplete move translations: {codec.lang}")


def css_bgm_table(raw):
    """Append once, preserving every byte of the merged Steam and extra cue table."""
    prefix = raw.removesuffix(BGM_SECTIONS)
    require(sha256(prefix).hexdigest() == BGM_PREFIX_SHA256, "Changed pre-CSS bgm.txt")
    return prefix + BGM_SECTIONS


def open_pac(path: Path, packs=None):
    from filepac import FilePac
    key = Path(path).resolve()
    if packs is not None:
        if key not in packs:
            packs[key] = FilePac(key)
        return packs[key]
    return FilePac(key)


def prune_old_revs(stage_root: Path, active_rev: str, game: Path = GAME) -> list[str]:
    """Remove superseded 20-hex revision directories in stage_root/releases, preserving active_rev."""
    root = Path(stage_root).resolve()
    require(not root.is_relative_to(Path(game).resolve()), "Refusing to prune inside Steam")
    _plain(root)
    pointer = root / "active.json"
    _plain(pointer)
    active_bytes = pointer.read_bytes()
    active = ActivePointer.from_dict(_parse(active_bytes))
    require(active.rev == active_rev, "Active revision mismatch before pruning")
    releases = root / "releases"
    _plain(releases)
    removed = []
    for child in sorted(releases.iterdir()):
        if child.name == active_rev or not re.fullmatch(r"[0-9a-f]{20}", child.name):
            continue
        try:
            verify_revision(child)
        except (OSError, ValueError, RecursionError) as exc:
            print(f"Skipping unverified release {child}: {exc}", file=sys.stderr)
            continue
        require(pointer.read_bytes() == active_bytes, "Active revision changed during pruning")
        shutil.rmtree(child)
        removed.append(child.name)
    return removed


class Assembler:
    def __init__(self, game, *, retain_payloads=True, packs=None, verified_stock=None):
        self.retain_payloads = retain_payloads
        self.game = game
        self._packs = {} if packs is None else packs
        self._verified_stock = verified_stock
        self.payloads = {}
        self.routes = {m: {l: {} for l in LAYERS} for m in MODES}
        self.sources = {}
        self.p0 = {}
        self.ledger = []
        self.receipts = {}
        self.voice_users = defaultdict(set)
        self.variants = {source: f"bg/{stem}.dat" for stem, kind, source, *_ in VARIANT_STAGES.values()
                         if kind == "arcade_stages"}
        self.variants["mbac/bg/bg28info.txt"] = "bg/ac28info.txt"
        self.variants.update({v.removeprefix("arcade_stages/"): k for k, v in VARIANT_BGM_ALIASES.items()})

    def _pac(self, path: Path):
        return open_pac(path, self._packs)

    def add(self, rel, data, keys, *, consumers=None, encoding="binary", container="", entry=""):
        rel = normalize_path(rel)
        lang, mode, _ = rel.split("/", 2)
        require(rel not in self.payloads, f"Physical collision: {rel}")
        # An explicit (mode, key) pair grants just that alias to a second mode.
        pairs = {(mode, k) if isinstance(k, str) else k for k in keys}
        require(pairs, f"No route: {rel}")
        scopes = set(consumers or (mode,)) | {m for m, _ in pairs}
        record = FileRecord.from_bytes(
            data, id=rel, rel_path=rel, mode=mode, lang=lang, encoding=encoding,
            font_set_id=FONT_SETS.get(encoding, ""),
            container=container, original_entry=entry, allowed_modes=tuple(m for m in MODES if m in scopes))
        record.validate()
        self.payloads[rel] = record, data if self.retain_payloads else None
        for scope, key in sorted(pairs):
            table = self.routes[scope][lang]
            key = normalize_path(key)
            require(key not in table, f"Route collision: {scope}/{lang}/{key} -> {rel}")
            table[key] = RouteEntry.override(record)
        return rel

    def baseline(self):
        from base_zh_updates import build_zh_base_overrides
        base = (verify_release_tree(BASELINE, self._verified_stock)
                if self._verified_stock is not None else verify_release(BASELINE, self.game))
        require(base.rev == BASELINE_REV and len(base.files) == 835, "Unapproved P0")
        check_stock(base)
        self.stock = base.stock_hashes
        self.origins = {}
        zh_updates = build_zh_base_overrides(self.game, packs=self._packs)
        missing = {key for key in zh_updates if key.startswith("story/battle/")} - base.routes["base"]["zh"].keys()
        require(not missing, f"Unrouted ZH translations: {sorted(missing)}")
        for key, route in base.routes["base"]["zh"].items():
            f = base.by_id[route.file_id]
            rel = "zh/base/" + key.replace("/jpn/", "/")
            if key == system_keys("zh")[0]:
                rel = "zh/base/information/system_info.ini"
            self.p0[key] = dict(sha256=f.sha256, rel_path=rel, decision="preserved")
            self.origins[key] = dict(container=f.container, entry=f.original_entry)
            # Recompiled, consolidated help and updated extra stage titles take precedence.
            if key in {"information/jpn/gamemenuinfo.ini", system_keys("zh")[0],
                       "grp/nextstage_aa/bg_name/map_bg0055.dds", "grp/nextstage_aa/bg_name/map_bg0058.dds"}:
                self.p0[key]["decision"] = "superseded"
                continue
            scopes = ("base",) if key.startswith("story/battle/") else (
                ARCADES if key.startswith("story/st_name/") else
                STAGES if key.startswith(("grp/bgselect/", "grp/nextstage_aa/")) else
                FIGHTS if key.startswith(("grp/command/", "apm_com/", "grp/vsdemo_aa/")) else MODES)
            data = checked(BASELINE / "releases" / base.rev / f.rel_path, f.sha256)
            if key in zh_updates and zh_updates[key] != data:
                data = zh_updates[key]
                self.p0[key]["decision"] = "updated"
            self.add(rel, data, [key], consumers=scopes, encoding=f.encoding, **self.origins[key])
        survival00 = checked(ROOT / "source/content/common/base/survival00.dds", SURVIVAL00_SHA256)
        self.add("common/base/grp/win_aa/survival00.dds", survival00,
                 ["grp/win_aa/survival00.dds"], consumers=("base",))
        # Authentic PS2 Actress Again blue CSS background assets, strictly isolated to AA Boss Rush.
        boss_css_dir = ROOT / "source/content/common/boss_rush/grp/c_sel_aa"
        boss_css_pins = {
            "csel_bg00.png": "0c58907c6948a1fd77dca406eae14a1013226abe7fdaf7537c7d89c3d82d3cc2",
            "csel_bg01.png": "2ffee164e9bffc3d6d32026f39383e1a1acecd4c8375d7008d1c655779027104",
            "csel_chain00.png": "e6bfb1b9e159a470fab9b508fb251965fec555da153ccc1fdc1f5aae161af69f",
            "csel_chain01.png": "739674acca1e40332258ed6b31fad8101df5d62642abe962b0fd6b2d1cec418c",
            "csel_disk00.png": "786d6c5cebc25d7844e670b7aac4f33985cd6bccdaf91478e82ac0e5a600a42d",
            "csel_disk01.png": "7f58a3f37235430045692057b6635b49939b50fb35109cec141839b24329cbd1",
            "csel_ef00.png": "28d1a9ee006339e12a985513221bf2023a633f9f706caf80415f8beb6c2cb57c",
            "csel_eg00.png": "7eed87b20d137563e8fa715d5e8e8559097db8c3d02fe280c54ed81e4ce246b7",
        }
        for leaf, expected in sorted(boss_css_pins.items()):
            raw = checked(boss_css_dir / leaf, expected)
            self.add(f"common/boss_rush/grp/c_sel_aa/{leaf}", raw,
                     [f"grp/c_sel_aa/{leaf}"], consumers=("boss_rush",), encoding="binary")

    def localized_base(self):
        from trilang_legacy_arcades import BitmapText, localized_art

        path = stage_manifest("base_fonts_ui")
        manifest = json.loads(checked(path, STAGE_PINS["base_fonts_ui"]))
        files = manifest["files"]
        require(len(files) == 524, "Core font and UI inventory")
        excluded = []
        for key, meta in files.items():
            data = checked(path.parent / key, meta["sha256"])
            require(len(data) == meta["bytes"], key)
            # base_ui owns the final atlas. Keep the stock Roman companion
            # under the primary CSS name, as specified by the art manifest.
            if meta["category"] in ("atlas", "placements", "encoding", "review", "select_names_alt"):
                excluded.append(key)
                continue
            lang, mode, host = key.split("/", 2)
            require(lang in NEW_LANGS and mode == "base", key)
            if lang == "kor" and host in ("grp/nextstage_aa/bg_name/map_bg0055.dds",
                                            "grp/nextstage_aa/bg_name/map_bg0058.dds"):
                # The signed MBAC stage plates already own these two routes.
                require(host in self.routes["base"][lang], key)
                excluded.append(key)
                continue
            scopes = (ARCADES if host.startswith("story/st_name/") else
                      STAGES if host.startswith(("grp/bgselect/", "grp/nextstage_aa/")) else
                      FIGHTS if host.startswith("grp/command/") else MODES)
            rel = key.replace(f"/{slot(lang)}/", "/")
            encoding = script_encoding(lang) if host.endswith(".fnt") else "binary"
            self.add(rel, data, [host], consumers=scopes, encoding=encoding)
        self.receipts["base_fonts_ui"] = dict(manifest_sha256=STAGE_PINS["base_fonts_ui"],
                                              verified=len(files), excluded=sorted(excluded),
                                              runtime=len(files)-len(excluded))

        info, graphics = self._pac(self.game / "0004.p"), self._pac(self.game / "0003.p")
        for lang in NEW_LANGS:
            def source(name):
                key = f"source/content/{lang}/base/{name}.json"
                return json.loads(checked(ROOT / key, manifest["inputs"][key]))

            for keys, raw, pack in localized_ini_files(info, graphics, lang, source("menu")):
                local = keys[-1].replace(f"/{slot(lang)}/", "/")
                self.add(f"{lang}/base/{local}", raw, keys, consumers=MODES, encoding=ui_encoding(lang),
                         container=pack, entry=keys[0])
            codec = BitmapText(lang, {})
            for host, raw in localized_move_lists(graphics, codec, source("moves")["com_moves"]):
                local = host.replace(f"/{slot(lang)}/", "/")
                self.add(f"{lang}/base/{local}", raw, [host], consumers=FIGHTS,
                         encoding=script_encoding(lang), container="0003.p", entry=host)

        # The remaining 164 art records belong to the private or arcade manifests.
        name = "apm_vs_eboss_legacy"
        cards = json.loads(checked(stage_manifest(name), STAGE_PINS[name]))
        groups = {"apm_com": 186, "vs_command": 95}
        for row, data in localized_art({}, groups):
            lang, _, host = row["rel_path"].split("/", 2)
            require(row["route_keys"] == [host] and f"/{slot(lang)}/" in host, host)
            self.add(row["rel_path"].replace(f"/{slot(lang)}/", "/"), data, [host], consumers=FIGHTS)
        shared = [row for row in cards["files"] if row["group"] not in groups]
        for row in shared:
            key = row["rel_path"]
            require(self.payloads[key][0].sha256 == row["sha256"], f"Unmatched private/arcade art: {key}")
        self.receipts[name] = dict(manifest_sha256=STAGE_PINS[name], verified=len(cards["files"]),
                                   excluded=sorted(r["rel_path"] for r in shared),
                                   runtime=len(cards["files"])-len(shared))

    def stages(self):
        titles = signed_stage_titles()
        for name, (count, modes) in INPUTS.items():
            path = stage_manifest(name)
            pin = STAGE_PINS[name]
            manifest = json.loads(checked(path, pin))
            if name == "base_ui":
                self.ui = manifest
                files = {f"{lang}/base/{k}": v for lang, spec in manifest["locales"].items()
                         for k, v in spec["files"].items()}
            elif name in ("eboss_v2", "prebattle_v2"):
                require(manifest["schema"] == 2 and manifest["asset_count"] == len(manifest["files"]) == count,
                        f"Invalid {name} inventory")
                files = {row["rel_path"]: row for row in manifest["files"]}
                require(len(files) == count, f"Duplicate rel_path in {name}")
            else:
                files = manifest["files"]
            require(len(files) == count, f"{name} input count")
            if name == "legacy_arcades_v2":
                shared = {key.removeprefix("common/base/") for key in files if key.startswith("common/base/")}
                require(shared == titles, f"Signed stage title inventory: {sorted(shared ^ titles)}")
            layer_files = {p.relative_to(path.parent).as_posix() for lang in LAYERS
                           for p in (path.parent / lang).rglob("*") if p.is_file()}
            require(layer_files == {k for k in files if k.split("/")[0] in LAYERS},
                    f"Untracked/missing stage files: {name}")
            excluded = []
            for key, meta in files.items():
                expected = meta if isinstance(meta, str) else meta["sha256"]
                data = checked(path.parent / key, expected)
                if key in NON_RUNTIME or (name == "base_ui" and key.endswith((".json", ".png"))):
                    excluded.append(key)
                    continue
                rel = normalize_path(key)
                lang, mode, local = rel.split("/", 2)
                require(mode in modes, rel)
                if name in ("eboss_v2", "prebattle_v2"):
                    require(len(data) == meta["bytes"], f"Wrong asset size: {rel}")
                    if name == "prebattle_v2":
                        require(key == rel and rel.startswith("common/base/prebattle/")
                                and meta["route_keys"] == [local] and meta["allowed_modes"] == list(CSS_MODES),
                                f"Invalid private prebattle route or scope: {rel}")
                        # Disallowed inheritance alone would fall through to stock. Make these misses terminal.
                        for scope in MODES:
                            if scope not in meta["allowed_modes"]:
                                table = self.routes[scope][lang]
                                require(local not in table, f"Route collision: {scope}/{lang}/{local}")
                                table[local] = RouteEntry("absent")
                    # G666 is a repaired MBAC conversion, absent from Steam's battle pack.
                    origin = {}
                    if local.startswith("tag/data/") and local != "tag/data/g_chaos.ha6":
                        origin = dict(container="0002.p", entry=local.removeprefix("tag/"))
                    self.add(rel, data, meta["route_keys"], consumers=meta["allowed_modes"],
                             encoding=meta["encoding"], **origin)
                elif name == "base_ui":
                    if local.endswith(".dds"):
                        require(local == f"menu_atlas_{lang}.dds", rel)
                        self.add(f"{lang}/base/menu_atlas_0.dds", data, [f"grp/{local}"])
                    else:
                        if local == "information/optioninfo.ini":
                            # OptionInfo is the native key. Both names resolve to one signed payload.
                            keys = system_keys(lang)
                            rel = f"{lang}/base/information/system_info.ini"
                        else:
                            require(local == "information/gamemenuinfo.ini", rel)
                            keys = [f"information/{slot(lang)}/gamemenuinfo.ini"]
                        self.add(rel, data, keys, consumers=MODES, encoding=ui_encoding(lang),
                                 container="0004.p", entry=keys[0])
                elif mode == "base" and lang == "common":
                    require(name == "legacy_arcades_v2" and local in titles, rel)
                    self.add(rel, data, [local], consumers=STAGES)
                elif mode == "base":
                    require(lang in NEW_LANGS and re.fullmatch(r"story/battle/[^/]+\.txt", local), rel)
                    host = f"story/battle/{slot(lang)}/{Path(local).name}"
                    self.add(rel, data, [host], encoding=script_encoding(lang), container="0007.p", entry=host)
                elif mode in ("vn", "drama", "heroine12"):
                    # Players open two physical roots. Drama timings and captions have
                    # identical filenames, so keep the common timing key unambiguous.
                    keys = [f"{mode}/{local}"]
                    if mode == "vn" and local.startswith("battle/"):
                        keys.append(local[7:])
                    if mode == "drama" and lang == "common" and local.endswith(".json"):
                        keys = [rel]
                    self.add(rel, data, keys, encoding="utf8" if local.endswith(".json") else
                             "cp932" if local.endswith(".txt") else "binary")
                elif mode == "vs" or local.startswith(("scripts/", "routes/")):
                    self.script(lang, mode, rel, data)
                elif mode == "mbac":
                    if local == "data/g_chaos.pat":
                        self.add(rel, data, ["data/g_chaos.pat"])
                        continue
                    require(local.startswith("art/"), rel)
                    logical = local[4:]
                    host = art_key(lang, logical)
                    if lang in ("jpn", "eng") and logical.startswith("grp/nextstage_aa/bg_name/map_bg00"):
                        # Identical upper plates in both native slots. Russian supplies the
                        # lower 01 bank and needs the same 512x32 companion on extended stages.
                        if lang == "eng":
                            require(meta == files["jpn/" + rel[4:]], f"Different shared plate: {key}")
                            excluded.append(key)
                        else:
                            self.add("common/base/" + host, data, [host], consumers=STAGES)
                        continue
                    if lang == "eng" and logical.startswith("grp/bgselect/"):
                        # MBAA.exe 0x0E2DD5 & 0x0E3054 require stsel_en != NULL in ALL languages
                        # (both Training and VS), so publish the 24 extended stsel_en plates in common/base/.
                        self.add("common/base/" + host, data, [(m, host) for m in STAGES], consumers=STAGES)
                        continue
                    keys = [host]
                    if logical.startswith(("grp/bgselect/", "grp/nextstage_aa/bg_name/")):
                        keys += [(m, host) for m in STAGES]
                    self.add(rel, data, keys)
                else:
                    require(mode == "boss_rush", rel)
                    host = art_key(lang, local)
                    shared_boss_ko = lang == "common" and local.startswith("grp/roundcall_aa/ko/ko_name/ko_name")
                    shared_gakiha = lang == "common" and local in (
                        "grp/win_aa/win_name/win_name16.dds",
                        "grp/vsdemo_aa/vs_flash/vs_fl16.png",
                        "grp/vsdemo_aa/vs_color/vs_chcolor16.png",
                        "grp/vsdemo_aa/vs_cut/vs_cut16.png",
                    )
                    if shared_boss_ko:
                        # MBAA.exe 0x00500010 preloads ko_name00..99 ONCE at startup (mode == "base").
                        # Publish all 7 Boss Rush/G-Akiha ko_name BMPs across all fight modes so startup
                        # preload populates 0x007B4EA0[id] cleanly (avoiding solid white Winner bars).
                        self.add(rel, data, [(m, host) for m in FIGHTS], consumers=FIGHTS, encoding="binary")
                    elif shared_gakiha:
                        # G-Akiha (cid=16) appears in both VN Story and Boss Rush; match win_chara_1600 scoping.
                        gakiha_modes = ("base", "vn", "boss_rush", "vs")
                        self.add(rel, data, [(m, host) for m in gakiha_modes], consumers=gakiha_modes,
                                 encoding="binary")
                    else:
                        self.add(rel, data, [host], encoding="cp932" if local.endswith(".txt") else "binary")
            self.receipts[name] = dict(manifest_sha256=pin, verified=count, excluded=sorted(excluded),
                                       runtime=count-len(excluded))
            if name == "legacy_arcades_v2":
                self.stock_repairs(manifest)
        self.localized_base()

    def script(self, lang, mode, rel, data):
        leaf = rel.rsplit("/", 1)[1]
        native = ("jpn", "eng") if lang == "common" else (slot(lang),)
        keys = [f"story/battle/{s}/{leaf}" for s in (mode, *native)]
        if lang == "common":
            encoding = "ascii-control" if data.isascii() else "cp932"
        else:
            encoding = script_encoding(lang)
            for cue in re.findall(rb"(?im)^SE[ \t]+(mbac_\S+)", data):
                self.voice_users["se/story_se/" + cue.decode().lower() + ".ogg"].add(mode)
            if leaf.endswith("_win.txt"):
                for cue in re.findall(rb"(?im)^ *\d+ +\d+ +\d+\s+(mbac_\S+)", data):
                    self.voice_users["se/windemo_se/" + cue.decode().lower().removesuffix(".adx") + ".ogg"].add(mode)
        self.add(rel, data, keys, encoding=encoding)

    def stock_repairs(self, manifest):
        # Apply ONLY the two genuine stock Steam EN technical repairs (f_ciel syntax + riesex:WIN:36).
        from trilang_legacy_arcades import repair
        require(manifest["vs"]["rows"] == 1474, "Canonical VS row count")
        rules = "source/data/boss_rush_fixes.json"
        fixes = json.loads(checked(ROOT / rules, manifest["inputs"][rules]))["wins"]
        pack = self._pac(self.game / "0007.p")
        needed = ("f_ciel_win.txt", "riesex_win.txt", "ries_win.txt")
        jp, en = [{n: pack.read(f"story/battle/{lang}/{n}") for n in needed} for lang in ("jpn", "eng")]
        repair(jp, en, fixes)
        for n in ("f_ciel_win.txt", "riesex_win.txt"):
            key = f"story/battle/eng/{n}"
            self.add("eng/base/story/battle/" + n, en[n], [key], encoding="bitmap-stock",
                     container="0007.p", entry=key)

    def extras(self):
        migration = GENERATED / "migration_ledger.json"
        require(file_hash(migration) == "e5d2da883bf62cef80957abc878fc86e20ff3cc492b2211c9baa6709d6d1088e",
                "Unreviewed migration ledger")
        rows = {r["oldPath"]: r for r in read(migration)["files"] if r["oldPath"].startswith("extra/")}
        disk = {p.relative_to(ROOT).as_posix() for p in (ROOT / "extra").rglob("*") if p.is_file()}
        require(len(rows) == 5654 and disk == rows.keys(), "Unexpected v1 inventory")
        blank = self.ui["vs_command"]
        keys = {src.removeprefix("extra/") for pair in blank["pairs"] for src in pair["sources"]
                if not src.startswith("extra/arcade_revised/")}
        self.blank = self.add(blank["pairs"][0]["target"],
                              checked(ROOT / blank["canonical_source"], blank["pairs"][0]["sha256"]),
                              keys, consumers=FIGHTS)
        # The dual-root players receive the complete signed layers. Index by
        # their relative names to account for renamed, split and superseded inputs.
        mapped = defaultdict(list)
        for path in self.payloads:
            _, mode, local = path.split("/", 2)
            mapped[mode, local].append(path)
        title_donors = {r["source"]: r["output"] for r in
                        read(WORK / "legacy_arcades_v2/art_audit.json")["donors"]}
        titles = signed_stage_titles()
        from PIL import Image
        for old, row in sorted(rows.items()):
            data = checked(ROOT / old, row["sha256"])
            key = normalize_path(old[6:])
            decision = "retain"
            if "/vs_command/" in key:
                with Image.open(BytesIO(data)) as image:
                    require(sha256(image.convert("RGBA").tobytes()).hexdigest() == blank["decoded_rgba_sha256"], old)
                targets, decision = [self.blank], "transparent-mask"
            elif key in titles:
                # The v1 source above still has to match the frozen ledger.
                # The signed legacy stage already owns the single runtime route.
                titles.remove(key)
                targets, decision = ["common/base/" + key], "signed-stage"
            elif key in title_donors:
                donor = title_donors[key]
                if key.startswith("grp/bgselect/stsel_en/"):
                    targets, decision = ["common/base/" + key], "localized-art"
                else:
                    targets, decision = mapped["mbac", donor.split("/", 2)[2]], "localized-art"
            elif key == "data/g_chaos.pat":
                targets, decision = mapped["mbac", "data/g_chaos.pat"], "localized-art"
            elif key == "boss_rush/audio-audit.json":
                targets, decision = [], "authoring-only"
            elif key.startswith(("ui_mbac/", "ui_react/")) and key.split("/")[1].startswith(
                    ("win_chara_", "ed_staff", "staffroll")):
                # Retain native MBAACC win portraits and native MBAACC ED staff roll in MBAC & Re-ACT.
                targets, decision = [], "stock-mbaacc-retained"
            elif key == "drama/manifest.json":
                targets, decision = ["manifest.json"], "regenerated-index"
            elif key == "boss_rush/grp/fontex00.dds":
                targets, decision = ["zh/base/grp/fontex00.dds"], "unified-font"
            elif "/information/" in key:
                targets, decision = mapped["base", "information/gamemenuinfo.ini"], "merged-menu"
            elif key.startswith(("drama/", "heroine12/", "boss_rush/")):
                mode, local = key.split("/", 1)
                local = local.replace("/jpn/", "/").replace("/eng/", "/")
                if local.endswith("_table.txt"):
                    local = local.replace("scripts/", "routes/")
                targets, decision = mapped[mode, local], "signed-stage"
            elif "story/battle/" in key:
                mode, name = key.split("story/battle/")[1].split("/")
                folder = "routes/" if name.endswith("_table.txt") else "" if mode == "vs" else "scripts/"
                targets, decision = mapped[mode, folder + name], "signed-script"
            elif row["decision"] == "superseded":
                source = row["effectivePath"]
                require(source.startswith("extra/audio_aacc/") and source in self.sources, old)
                targets, decision = self.sources[source], "calibrated-audio"
            elif key.startswith(("grp/roundcall_aa/ko/ko_name/ko_name16.", "grp/win_aa/win_name/win_name16.")):
                target = "common/boss_rush/" + key
                require(self.payloads[target][0].sha256 == row["sha256"], old)
                targets, decision = [target], "signed-boss-duplicate"
            else:
                targets = [self.extra(key, row, data)]
                if key.startswith("audio_aacc/"):
                    decision = "calibrated-source"
                elif key.startswith(("arcade_revised/", "arcade_stages/")):
                    decision = "edition-override"
            require(targets or decision in ("authoring-only", "stock-mbaacc-retained"), f"No migration target: {old}")
            require(all(t == "manifest.json" or t in self.payloads for t in targets), old)
            self.sources[old] = targets
            self.ledger.append(dict(oldPath=old, sha256=row["sha256"], consumer=row["consumer"],
                                    decision=decision, newPaths=sorted(targets)))
        require(not titles, f"Unaccounted stage title donors: {sorted(titles)}")
        for path, users in self.voice_users.items():
            for mode in users:
                require(path in self.routes[mode]["common"], f"Unresolved cue: {mode}/{path}")

    def extra(self, key, row, data):
        key = key.removeprefix("audio_aacc/")
        lang, mode, local = "common", "base", key
        aliases = []
        consumers = ()
        origin = {}
        if key.startswith("arcade_stages/"):
            path = key.split("/", 1)[1]
            mode, local = path.split("/", 1)
            if path in self.variants:
                aliases.extend((m, self.variants[path]) for m in ("base", "vs"))
        elif key.startswith("arcade_revised/grp/"):
            mode, local = "mbac", key.split("/", 1)[1]
        elif key.startswith(("ui_mbac/", "ui_react/")):
            folder, name = key.split("/")
            mode = folder[3:]
            require(not name.startswith(("win_chara_", "ed_staff", "staffroll")), f"Retired legacy UI: {key}")
        elif key.startswith("se/"):
            mode = row["mode"]
            aliases.extend((m, key) for m in self.voice_users[key])
        elif key.startswith(("bgm/mbac_", "bgm/react_", "bgm/bgm_mbac.", "bgm/bgm_react.")):
            mode = row["mode"]
            if "_special/" in key:
                local = "bgm/" + key.rsplit("/", 1)[1]
        elif key == "bgm/bgm.txt":
            # Keep the existing shared table visible to all of its stage consumers.
            data = css_bgm_table(data)
            consumers = STAGES
        elif key.startswith(("data/", "story/st_face/")):
            mode = "mbac"
            if key == "data/g_chaos.ha6":
                # Repair the Hantei4->Hantei6 converter bug on PAT 109 F1 (EFTP=11 EFNO=110) where
                # (128, 224) was erroneously subtracted from the random spread (90, 120) -> (-38, -104),
                # collapsing all 10 Black G666 KO fire bursts onto one pixel.
                bad = b"EFTP\x0b\x00\x00\x00EFNOn\x00\x00\x00EFPR\x04\x00\x00\x00" + struct.pack("<4i", -78, -144, -38, -104)
                good = b"EFTP\x0b\x00\x00\x00EFNOn\x00\x00\x00EFPR\x04\x00\x00\x00" + struct.pack("<4i", -78, -144, 90, 120)
                require(data.count(bad) == 1, "Expected exact PAT 109 EFTP=11 spread signature in g_chaos.ha6")
                data = data.replace(bad, good, 1)
        elif key.startswith("grp/ending/ed_bg/"):
            page = int(key.split("ed_chabg")[1][:2])
            mode = "react" if page < 60 or page == 98 else "mbac"
            if page == 98:
                consumers = ("mbac", "react")
                aliases.append(("mbac", local))
        elif key.startswith("grp/nextstage_aa/p_name/map_pn00"):
            lang, consumers = "zh", ARCADES
        elif key.startswith("grp/nextstage_aa/bg_name/map_bg00"):
            lang, consumers = "zh", STAGES
            origin = self.origins.get(key, {})
        elif key.startswith(("grp/nextstage_aa/bg_name/map_bg01", "grp/nextstage_aa/bg_name/map_bg02")):
            # These are the Roman secondary and abbreviated titles, separate
            # surfaces from the JP/ZH primary (00) title on the same map.
            consumers = STAGES
        elif key.startswith(("grp/bgselect/stsel_view/", "grp/nextstage_aa/info_bg/",
                             "grp/roundcall_aa/round/rd_stage/", "bg/", "bgm/")):
            consumers = STAGES
        elif key.startswith(("grp/win_aa/win_chara/win_chara_16", "grp/win_aa/win_chara_red/win_charar_16")):
            consumers = ("base", "vn", "boss_rush", "vs")
        elif key.startswith("grp/"):
            mode = "mbac"
        elif key == "charaselect.txt":
            consumers = FIGHTS
        else:
            require(key.startswith("movie/") and key.endswith(".mpg"), f"Unclassified v1 file: {key}")
        return self.add(f"{lang}/{mode}/{local}", data, [local, *aliases], consumers=consumers,
                        encoding=row["encoding"], **origin)

    def assemble(self, *, fallback_release_dir=None):
        """Replay all pinned inputs without publishing or writing a receipt."""
        self.baseline()
        self.stages()
        self.extras()
        stock_bgm = self._pac(self.game / "0001.p")
        for rel, key, data in make_css_bgms(stock_bgm, fallback_release_dir=fallback_release_dir):
            self.add(rel, data, [key], consumers=CSS_MODES)
        for key, evidence in self.p0.items():
            r = self.routes["base"]["zh"][key]
            require(r.rel_path == evidence["rel_path"], key)
            evidence["published_sha256"] = self.payloads[r.rel_path][0].sha256
        return Catalog.build((r for r, _ in self.payloads.values()), self.routes, self.stock)

    def build(self, output):
        require(not output.is_relative_to(self.game), "Refusing to build in Steam")
        active = output / "active.json"
        previous = output / "releases" / ActivePointer.from_dict(read(active)).rev if active.is_file() else None
        candidate = self.assemble(fallback_release_dir=previous)
        validate(candidate, lambda path: self.payloads[path][1], self.game, packs=self._packs)
        print(f"Publishing {len(candidate.files)} files, rev={candidate.rev}", flush=True)
        result = publish_validated_catalog(output, candidate, self.payloads.values())
        self.payloads.clear()
        require(result.rev == candidate.rev, "Published revision mismatch")
        return result


def check_stock(catalog):
    require(sha256(canonical(catalog.stock_hashes)).hexdigest() == STOCK_PIN, "Unsupported Steam build")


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
    expected = {"zh": (1024, 4096, 4096), "kor": (128, 128, 0), "rus": (128, 128, 16384)}
    if (size != 124 or pf_size != 32 or depth > 1 or mips or (width, height, pitch) != expected[lang]):
        return False
    if lang == "rus":
        valid = pf_flags == 4 and fourcc == b"DXT5" and bits == 0 and len(raw) == 128 + pitch
    else:
        valid = (len(raw) == 128 + width * height * 4 and pf_flags == 0x41 and fourcc == bytes(4)
                 and bits == 32 and (rm, gm, bm, am) == (0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000))
    return valid and sha256(raw).hexdigest() == FONT_DDS[lang][1]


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
                validator = valid_extended_bitmap_fnt if lang == "rus" else valid_bitmap_fnt
                require(catalog.by_id[rel].encoding == script_encoding(lang) and validator(raw),
                        f"Invalid bitmap font: {rel}")
                hashes[name] = sha256(raw).hexdigest()
        if lang in FONT_BANKS:
            require(sha256(canonical(hashes)).hexdigest()[:20] == FONT_SETS[script_encoding(lang)],
                    f"Font set mismatch: {lang}")


def validate_eng_scripts(catalog, payload, game, *, packs=None):
    """Official Steam AACC English stays stock except the two technical WIN repairs."""
    from trilang_legacy_arcades import WinFont, repair
    import story

    pack = open_pac(game / "0007.p", packs)
    fixes = json.loads(checked(ROOT / "source/data/boss_rush_fixes.json",
                               "d4af5cb81554cc060323ebed8add5e1a64958ac2f5cae60eaca0b780e8c9b5ca"))["wins"]
    repaired = ("f_ciel_win.txt", "riesex_win.txt")
    needed = (*repaired, "ries_win.txt")
    jp, en = [{n: pack.read(f"story/battle/{lang}/{n}") for n in needed} for lang in ("jpn", "eng")]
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
        win_digests[rel] = sha256(raw).hexdigest()
    require(sha256(canonical(win_digests)).hexdigest() == EN_BASE_WIN_SET_SHA256,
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
    rows = re.findall(r"(?m)^[ \t]*(\d+),\s*(\d+),", templates[mode][donor])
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
            require(re.fullmatch(rb"\d+, *\d+, *0, *0, *(?:-1|0), *0", line),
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
    for mode, count in (("mbac", 26), ("react", 19)):
        tables = [p for p in catalog.by_id if p.startswith(f"common/{mode}/routes/")]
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
    require(logo in records and sum(r.sha256 == records[logo].sha256 for r in catalog.files) == 1,
            "Expected one VN title logo")
    for prefix, count in (("vn/", 289), ("drama/", 130), ("heroine12/", 479),
                          ("base/prebattle/", 30), ("base/tag/", 11), ("base/eboss/", 70)):
        shared = [r for r in catalog.files if r.rel_path.startswith("common/" + prefix)]
        require(len(shared) == count, f"Common inventory: {prefix}")
        digests = {r.sha256 for r in shared}
        require(not any(r.lang != "common" and r.sha256 in digests for r in catalog.files),
                f"Locale copy of common content: {prefix}")
    for r in catalog.files:
        if r.lang == "common" or r.mode not in ("vn", "drama", "heroine12"):
            continue
        key = r.rel_path.split("/", 1)[1]
        # Captions and the common timeline have the same local name but distinct routes.
        require(("common/" + key not in records or key.startswith("drama/chapters/"))
                and resolve(catalog, r.mode, r.lang, key) == RouteEntry.override(r), r.rel_path)
        if key.endswith(".json"):
            require(r.encoding == "utf8", r.rel_path)
    programs = {}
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
        programs[lang] = (ops, chapters)
        require(programs[lang] == programs["jpn"], f"Player instruction order: {lang}")
        cues = 0
        for album, count in (("pyramid", 10), ("ladies", 9), ("radio", 2)):
            for i in range(1, count + 1):
                track = f"{album}/{i:02}"
                stem = f"drama/chapters/{track}"
                common = f"common/{stem}.json"
                timeline = json.loads(payload(common))
                text = json.loads(payload(f"{lang}/{stem}.json"))
                require(text["locale"] == lang and timeline["id"] == text["id"] == track
                        and len(timeline["cues"]) == len(text["cues"]) > 0
                        and all(c["text"].strip() for c in text["cues"])
                        and resolve(catalog, "drama", lang, common).rel_path == common
                        and f"common/{stem}.ogg" in records
                        and (album != "radio" or f"common/{stem}.mp4" in records), f"{lang}/{stem}")
                cues += len(text["cues"])
        require(cues == 1973, f"Drama captions: {lang}")


def validate_script_text(lang, mode, files, payload, codec):
    """Scan the actual bitmap words, including Russian 8492, without a CP932 conversion."""
    totals = Counter()
    for rel in files:
        raw = payload(rel)
        for page in codec.scan(Path(rel).name, raw):
            totals[page.kind] += 1
            lines = page.source.split("\n")
            require(0 < page.end - page.begin < 512 and len(lines) <= 4, (rel, page.key))
            for i, line in enumerate(lines):
                require(0 < codec.width(line, page.kind) <= codec.limit(page.kind, i == len(lines)-1),
                        (rel, page.key, "bitmap width"))
    expected = {
        "base": dict(MD=1863, XM=368, WIN=864), "vs": dict(WIN=1474),
        "mbac": dict(MD=587, XM=154, WIN=394), "react": dict(MD=624, XM=164, WIN=322),
        "boss_rush": dict(MD=137, WIN=1019), "eboss": dict(WIN=6),
    }
    require(totals == expected[mode], f"{lang}/{mode} page inventory: {totals}")


def shared_stage_override(mode, lang, key, selected):
    """Only localized stage art may mask these native companion banks."""
    if mode not in STAGES or selected.action != "override":
        return False
    if re.fullmatch(r"grp/nextstage_aa/bg_name/map_bg00\d\d\.dds", key):
        if lang == "zh" or (lang == "rus" and key.endswith(("55.dds", "58.dds"))):
            return selected.rel_path == f"{lang}/base/{key}"
        return lang == "kor" and selected.rel_path == "kor/mbac/art/" + key
    return (lang == "rus" and re.fullmatch(r"grp/nextstage_aa/bg_name/map_bg01\d\d\.dds", key)
            and selected.rel_path == "rus/mbac/art/" + key)


def validate_stage_select(catalog, mode, lang, stage, stock_gfx):
    """Check the scrolling list, localized title and preview independently of the font slot."""
    def title(key, rel):
        expected = RouteEntry("override", rel, rel) if rel else RouteEntry("stock")
        actual = resolve(catalog, mode, lang, key)
        require(actual == expected, f"Wrong {mode}/{lang}/{key}: {actual.rel_path or actual.action}, "
                                    f"expected {rel or 'stock'}")

    en_key = f"grp/bgselect/stsel_en/chr_stsel_en{stage:02}.dds"
    title(en_key, "" if en_key in stock_gfx.entries else "common/base/" + en_key)
    if slot(lang) == "jpn" or lang == "rus":
        jp_key = f"grp/bgselect/stsel_jp/chr_stsel_jp{stage:02}.dds"
        if jp_key in stock_gfx.entries:
            title(jp_key, "" if lang == "jpn" else f"{lang}/base/{jp_key}")
        else:
            title(jp_key, f"{lang}/mbac/art/grp/bgselect/chr_stsel{stage:02}.dds")

    view = f"grp/bgselect/stsel_view/chr_stsel_view{stage:02}.dds"
    route = resolve(catalog, mode, lang, view)
    require(route.action == "override" or (route.action == "stock" and view in stock_gfx.entries),
            f"Missing {view} in {mode}/{lang}")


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
    require(len(private) == 203 and tag_paths <= private.keys(), "Expected 11 TAG HA6 and 192 eboss files")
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
        require(len(raw) == record.bytes and sha256(raw).hexdigest() == record.sha256, f"Bad payload: {rel}")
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
    require(len(private) == 30, "Expected 30 prebattle assets")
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
        require(len(raw) == record.bytes and sha256(raw).hexdigest() == record.sha256, f"Bad payload: {rel}")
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
            and len(raw) == voice.bytes and sha256(raw).hexdigest() == voice.sha256,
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
    require(raw == css_bgm_table(raw) and table.bytes == len(raw) and table.sha256 == sha256(raw).hexdigest(),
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
    for t in BGM_ENTRIES:
        header = f"[BGM_{t.slot:03d}]".encode("ascii")
        section = header + f"\r\nFile = {t.stem}\r\nIsLoop = 1\r\nLoopPos = {t.loop_pos}\r\n".encode("ascii")
        require(raw.count(header) == 1 and section in raw, f"Invalid CSS BGM section {t.slot}")
        copies = [r for r in catalog.files if r.rel_path.endswith(f"/{t.stem}.ogg") or r.sha256 == t.expected_sha256]
        require(len(copies) == 1 and copies[0].rel_path == t.rel_path, f"Expected one copy of {t.route_key}")
        record = copies[0]
        ogg = payload(t.rel_path)
        require(record.allowed_modes == CSS_MODES and len(ogg) == record.bytes == t.expected_size
                and sha256(ogg).hexdigest() == record.sha256 == t.expected_sha256, f"Bad CSS track: {t.rel_path}")
        check_base_route(catalog, record, t.route_key)
    # Slot 99 still selects the original three tracks via edition-specific resolution.
    for lang in LOCALES:
        for mode in ("base", "vs", "mbac", "react"):
            route = resolve(catalog, mode, lang, "bgm/bgmme99.ogg")
            require(route.action == "stock" if mode in CSS_MODES else
                    route.rel_path == f"common/{mode}/bgm/bgmme99.ogg", f"Changed {mode}/{lang} CSS BGM 99")


def validate(catalog, payload, game=GAME, *, archived=False, packs=None):
    """Master invariants shared by the staged, installed and ZIP readback paths."""
    packs = {} if packs is None else packs
    check_stock(catalog)
    require(catalog.locales == ("jpn", "eng", "zh", "kor", "rus") and set(catalog.routes) == set(MODES)
            and all(set(layers) == set(LAYERS) for layers in catalog.routes.values()), "Incomplete locale matrix")
    menus = None if archived else validate_menu_tables()
    records = catalog.by_id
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
    require(reached == records.keys(), "Unreachable manifest record")
    forbidden_parts = {"extra", "packs", "loose", "saves", "logs", "review", "backup", "tmp", "source",
                       "shards", "__pycache__"}
    retired_ui = ("common/mbac/ui_mbac/win_chara_", "common/react/ui_react/win_chara_",
                  "common/mbac/ui_mbac/ed_staff", "common/react/ui_react/ed_staff",
                  "common/mbac/ui_mbac/staffroll", "common/react/ui_react/staffroll")
    bucket_counts = Counter()
    script_files = defaultdict(list)
    mbac_plates = defaultdict(list)
    for r in catalog.files:
        rel = r.rel_path
        require(not rel.lower().endswith(".wav"), f"WAV in v2 release: {rel}")
        require(r.id == rel and not set(rel.split("/")) & forbidden_parts, r.id)
        require(not rel.endswith((".p", ".obj", ".exe", ".dll", ".log", ".bak", ".tmp", ".py")), r.id)
        require(not rel.startswith(retired_ui), f"Retired legacy UI file leaked: {rel}")
        require(r.font_set_id == FONT_SETS.get(r.encoding, ""), f"Wrong font set: {r.id}")
        if r.encoding in FONT_SETS or r.encoding.endswith("-ui"):
            require(r.encoding in LOCAL_ENCODINGS.get(r.lang, ()), f"Encoding leak: {r.id}")
        bucket_counts[(r.lang, r.mode)] += 1
        if r.lang in LOCALES:
            if rel.startswith(f"{r.lang}/base/story/battle/"):
                script_files[(r.lang, "base")].append(rel)
            elif rel.startswith(f"{r.lang}/base/eboss/story/battle/"):
                script_files[(r.lang, "eboss")].append(rel)
            elif r.mode == "vs":
                script_files[(r.lang, "vs")].append(rel)
            elif r.mode in ("mbac", "react", "boss_rush") and rel.startswith(f"{r.lang}/{r.mode}/scripts/"):
                script_files[(r.lang, r.mode)].append(rel)
            elif r.mode == "mbac" and rel.startswith(f"{r.lang}/mbac/art/"):
                mbac_plates[r.lang].append(rel)
    validate_fonts(catalog, payload)
    validate_players(catalog, payload)
    if menus:
        from trilang_base_ui import SPEC, menu_ini, option_ini
        require(SPEC.read_bytes() == SPEC.with_name("trilang_menu_spec_5lang.json").read_bytes(),
                "Five-language menu specification drift")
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
        if lang in NEW_LANGS:
            counts["base"] = 224
            if not archived:
                from trilang_legacy_arcades import BitmapText
                codec = BitmapText(lang, {})
        for mode, expected in counts.items():
            files = script_files[(lang, mode)]
            require(len(files) == expected, f"Incomplete {lang}/{mode}")
            for p in files:
                key = f"story/battle/{slot(lang)}/{Path(p).name}"
                scope = "base" if mode == "eboss" else mode
                if mode == "eboss":
                    key = "eboss/" + key
                require(records[p].encoding == script_encoding(lang)
                        and resolve(catalog, scope, lang, key).rel_path == p, p)
            if codec:
                validate_script_text(lang, mode, files, payload, codec)
            if mode == "vs":
                rows = sum(len(re.findall(rb"(?m)^[ \t]*\d+[ \t]+\d+[ \t]+\d+[ \t]+", payload(p))) for p in files)
                require(rows == 1474, f"VS rows: {rows} ({lang})")
        for mode, count in (("vn", 55), ("drama", 37), ("heroine12", 153)):
            require(bucket_counts[(lang, mode)] == count, f"{lang}/{mode}")
        plates = mbac_plates[lang]
        require(len(plates) == {"jpn": 32, "eng": 8, "zh": 32, "kor": 56, "rus": 56}[lang],
                f"Plate set: {lang}")
        for p in plates:
            key = art_key(lang, p.split("/art/")[1])
            modes = STAGES if key.startswith(("grp/bgselect/", "grp/nextstage_aa/bg_name/")) else ("mbac",)
            for mode in modes:
                require(resolve(catalog, mode, lang, key).rel_path == p, key)
    require(all(k == keys[0] for k in keys), "Inconsistent menu keys")
    for ini_name in ("pauseinfo.ini", "training.ini", "steamnetworkinfo.ini",
                     "netvsselectword.ini", "netvskillinfoword.ini"):
        require(f"eng/base/information/{ini_name}" not in records
                and resolve(catalog, "base", "eng", f"information/eng/{ini_name}").action == "stock",
                f"Unexpected EN base INI override: {ini_name}")
    eng_moves = [rel for rel in records if rel.startswith("eng/base/grp/command/com_txt/")]
    require(not eng_moves, f"Unexpected EN base move overrides: {len(eng_moves)} files")
    validate_arcades(catalog, payload)
    validate_eng_scripts(catalog, payload, game, packs=packs)
    for name, digest in SAKURA.items():
        require(records[f"eng/heroine12/image/{name}.jpg"].sha256 == digest, name)
    for mode in ("mbac", "react"):
        for key in catalog.routes[mode]["common"]:
            if key in ("grp/win_aa/win_chara/win_chara_2600.png", "grp/win_aa/win_chara/win_chara_2700.png"):
                continue  # MBAC-exclusive non-stock bosses (no stock MBAACC win portrait exists)
            require(not key.startswith(("grp/win_aa/win_chara/", "grp/ending/ed_staff", "grp/ending/staffroll")),
                    f"Legacy win portrait or ED leaked into {mode}: {key}")
    g_akiha = {
        "jpn": "c886abad0f43739bd7071e4efadf984678f52620e53a60eaef45971dd5764d62",
        "eng": "5b8919b8d38c793fcd8f0155bd63445515a5a86ccce73be8e455406f8cba7ecc",
        "zh": "019466d7f3eaee69f4095378a60be64800fcaf7670b05b53943aeff66d814d84",
        "kor": "d4456ca4cdbefd16ece7e150ba810a855e8829cbea1952f94798dec99b090f50",
        "rus": "fcbcf2bb7cc9785ddd8d0a456eb3d97ca6baecefe32fcb04560a6b2884c94310",
    }
    for lang in LOCALES:
        plates = [p for p in records if p.startswith(f"{lang}/boss_rush/") and p.endswith(".dds")]
        require(len(plates) == 8 and records[f"{lang}/boss_rush/grp/nextstage_aa/c_name/map_cn16.dds"].sha256
                == g_akiha[lang], f"Boss Rush nameplates: {lang}")
        for p in plates:
            key = art_key(lang, p.split("/", 2)[2])
            require(resolve(catalog, "boss_rush", lang, key).rel_path == p, p)
        sr = resolve(catalog, "base", lang, "grp/win_aa/survival00.dds")
        require(sr.action == "override" and sr.rel_path == "common/base/grp/win_aa/survival00.dds"
                and records[sr.rel_path].sha256 == SURVIVAL00_SHA256, ("survival00.dds", lang))
    validate_eboss(catalog, payload, archived=archived)
    validate_prebattle(catalog, payload, archived=archived)
    validate_css_bgm(catalog, payload)
    # Verify Black G666 PAni separation across all five layers.
    require("common/mbac/data/g_chaos.pat" not in records, "Shared g_chaos.pat leak")
    expected_g_chaos = {
        "jpn": "60e04d05da1ad65083975b7632563f33cc22881327e538701ac5e71e4517f795",
        "eng": "5f6b288f25876d02a0a5ce85653983c60869a8986d117d48f44484b11aaa5023",
        "zh": "073d52a392281af19ac1fcc49613a76bd7c373712d7a95f8633fed53cb2fe77b",
        "kor": "f07a0960d16f042ba3d2a63ea03bdd2aab74a52afe30cdc1dfe2527886d8c299",
        "rus": "869b70386193845cb8442ad114dac229c272b36583a76ac7c5b58c8eac11f7be",
    }
    for lang, digest_expected in expected_g_chaos.items():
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
    for lang in LOCALES:
        for cid in (16, 53, 58, 59, 72, 73, 85):
            ko_key = f"grp/roundcall_aa/ko/ko_name/ko_name{cid:02}.bmp"
            for mode in FIGHTS:
                require(resolve(catalog, mode, lang, ko_key).action == "override",
                        f"Missing {ko_key} in {mode}/{lang}")
        for gakiha_key in (
            "grp/win_aa/win_name/win_name16.dds",
            "grp/vsdemo_aa/vs_flash/vs_fl16.png",
            "grp/vsdemo_aa/vs_color/vs_chcolor16.png",
            "grp/vsdemo_aa/vs_cut/vs_cut16.png",
        ):
            for mode in ("base", "vn", "boss_rush", "vs"):
                require(resolve(catalog, mode, lang, gakiha_key).action == "override",
                        f"Missing {gakiha_key} in {mode}/{lang}")
    # Verify published common/mbac/data/g_chaos.ha6 has the repaired PAT 109 explosion spread.
    g_chaos_ha6 = payload("common/mbac/data/g_chaos.ha6")
    good_pat109 = b"EFTP\x0b\x00\x00\x00EFNOn\x00\x00\x00EFPR\x04\x00\x00\x00" + struct.pack("<4i", -78, -144, 90, 120)
    require(g_chaos_ha6.count(good_pat109) == 1, "g_chaos.ha6 missing repaired PAT 109 explosion spread")
    # Verify all 77 stage slots across all five stage modes and locales.
    stock_gfx = open_pac(game / "0003.p", packs)
    for key in signed_stage_titles():
        rel = "common/base/" + key
        require(rel in records and all(resolve(catalog, mode, "eng", key).rel_path == rel for mode in STAGES),
                f"Missing shared stage title: {key}")
    stage_slots = (*range(60), *range(68, 85))
    for mode in STAGES:
        for lang in LOCALES:
            for s in stage_slots:
                validate_stage_select(catalog, mode, lang, s, stock_gfx)
                if s != 0:
                    for key in (f"grp/nextstage_aa/bg_name/map_bg00{s:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg01{s:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg02{s:02}.png",
                                f"grp/nextstage_aa/info_bg/map_infobg{s:02}.dds"):
                        r = resolve(catalog, mode, lang, key)
                        require(r.action == "override" or key in stock_gfx.entries,
                                f"Missing {key} in {mode}/{lang}")


def verify_master(root, game):
    from build_react_ending_subtitles import encoding_session
    result = verify_release(root, game)
    folder = root / "releases" / result.rev
    manifests = {stage_manifest(name): pin for name, pin in STAGE_PINS.items()}
    available = all(p.is_file() and file_hash(p) == pin for p, pin in manifests.items())
    packs = {}
    with encoding_session():
        validate(result, lambda rel: (folder / rel).read_bytes(), game, archived=not available, packs=packs)
        if available:
            expected = Assembler(game, retain_payloads=False, packs=packs,
                                 verified_stock=result.stock_hashes).assemble(fallback_release_dir=folder)
            result.require_same_content(expected)
        else:
            # A developer may have started editing the next release in .build/work.
            # Only the exact previously approved catalog is eligible for this path.
            proof = dict(stages=STAGE_PINS, manifest=sha256(canonical(result.to_dict())).hexdigest())
            require(sha256(canonical(proof)).hexdigest() == STANDALONE_SHA256,
                    "Unapproved standalone master or unavailable pinned stage manifests")
    return result


def summary(catalog, root):
    counts = defaultdict(lambda: [0, 0])
    total_bytes = 0
    for r in catalog.files:
        bucket = counts[(r.mode, r.lang)]
        bucket[0] += 1
        bucket[1] += r.bytes
        total_bytes += r.bytes
    groups = {}
    for mode in MODES:
        groups[mode] = {}
        for layer in ("common", *LOCALES):
            file_count, byte_count = counts[(mode, layer)]
            groups[mode][layer] = dict(files=file_count, bytes=byte_count,
                                       routes=len(catalog.routes[mode][layer]))
    return dict(rev=catalog.rev, manifest_sha256=file_hash(root / "releases" / catalog.rev / "manifest.json"),
                files=len(catalog.files), bytes=total_bytes, layers=groups,
                routes=sum(x["routes"] for g in groups.values() for x in g.values()),
                stock_hashes=dict(catalog.stock_hashes))


def record_link(root, dll):
    active = ActivePointer.from_dict(read(root / "active.json"))
    require(file_hash(root / active.manifest) == active.manifest_sha256, "Manifest changed during link")
    receipt = dict(rev=active.rev, manifest_sha256=active.manifest_sha256, dll_sha256=file_hash(dll))
    atomic_write(root / "build_receipt.json", canonical(receipt))


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--game", "--game-dir", type=Path, default=GAME)
    parser.add_argument("--output", type=Path, default=STAGE)
    parser.add_argument("--verify-only", action="store_true", help="Read-only catalog and stock verification")
    parser.add_argument("--prune-old-revs", action="store_true",
                        help="Remove superseded revision directories in <output>/releases after publishing")
    parser.add_argument("--audit", type=Path, help="Write the input and migration ledger outside the release")
    return parser.parse_args(argv)


def prepare_compile(argv=None):
    """Return 42 to skip DLL compilation (--help / --verify-only), 0 to compile, or non-zero on error."""
    import contextlib
    import io
    try:
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            args = parse_args(argv)
    except SystemExit as exc:
        return 42 if exc.code in (0, None) else (exc.code if isinstance(exc.code, int) else 1)
    if args.verify_only:
        return 42
    (args.output / "build_receipt.json").unlink(missing_ok=True)
    return 0


def main(argv=None):
    from build_react_ending_subtitles import encoding_session
    args = parse_args(argv)
    root, game = args.output.resolve(), args.game.resolve()
    require_files(*(game / name for name in STOCK_FILES))
    require(not (args.verify_only and args.prune_old_revs), "--prune-old-revs cannot be combined with --verify-only")
    if args.audit:
        audit = args.audit.resolve()
        require(not args.verify_only and not audit.is_relative_to(root) and not audit.is_relative_to(game)
                and audit.suffix == ".json", "Invalid audit destination")
    if args.verify_only:
        result = verify_master(root, game)
    else:
        with encoding_session():
            assembler = Assembler(game)
            built = assembler.build(root)
        # Re-read active.json, manifest.json, and every staged file on disk without
        # re-running a second full Assembler.assemble() or re-hashing stock archives.
        result = verify_release_tree(root, built.stock_hashes)
        result.require_same_content(built)
        if args.prune_old_revs:
            pruned = prune_old_revs(root, result.rev, game)
            if pruned:
                print(f"Pruned {len(pruned)} superseded release(s) from {root / 'releases'}", flush=True)
    stats = summary(result, root)
    if args.audit:
        stats.update(inputs=assembler.receipts, baseline=assembler.p0, extra=assembler.ledger,
                     decisions=Counter(r["decision"] for r in assembler.ledger))
        atomic_write(audit, (json.dumps(stats, indent=2, ensure_ascii=False) + "\n").encode())
    print(f"PASS rev={result.rev} manifest_sha256={stats['manifest_sha256']} "
          f"files={stats['files']} bytes={stats['bytes']} routes={stats['routes']} stock=11/11")


if __name__ == "__main__":
    main()
