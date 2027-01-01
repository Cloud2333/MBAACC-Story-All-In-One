"""Pinned release inputs, resource keys and transformations shared by the build and its checks."""
from __future__ import annotations

import json
import re
import sys

from arcade_stages import VARIANT_STAGES
from asset_io import MOD as ROOT, default_game_dir, sha256_bytes
from catalog import LOCALES, LOCAL_ENCODINGS, require

_BUILDERS = str(ROOT / "tools/builders")
if _BUILDERS not in sys.path:
    sys.path.insert(0, _BUILDERS)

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
FONT_SET_FRA = "f005d249d4390d40365d"
FONT_SET_SPA = FONT_SET_FRA
FONT_SET = FONT_SET_ZH  # Imported by the frozen Chinese script compiler.
FONT_SETS = {
    "bitmap-zh": FONT_SET_ZH,
    "bitmap-kor": FONT_SET_KOR,
    "bitmap-rus": FONT_SET_RUS,
    "bitmap-fra": FONT_SET_FRA,
    "bitmap-spa": FONT_SET_SPA,
}
UI_CODECS = {
    "jpn": "cp932",
    "eng": "cp932",
    "zh": "cp936",
    "kor": "cp949",
    "rus": "cp1251",
    "fra": "cp1252",
    "spa": "cp1252",
}
MENU_COUNT = 382
NEW_LANGS = ("kor", "rus", "fra", "spa")
FONTEX00_SHA256 = "0e05410e2d945db4fd93506289fe0acc25cd638b0bcc37892fa7efe2f5b1c819"
FONT_DDS = {
    "zh": ("grp/fontex00.dds", FONTEX00_SHA256),
    "kor": ("grp/fontex00.dds", "031b4f28c91892b93ad6b9298600ea0492a9ab080e213f39ceeae4b2a5cee0a3"),
    "rus": ("grp/fontex00_eng.dds", "652e8d33d8083f88c84a35924f58c7ef8d156f19edd651e8e4dec577e3c58b46"),
    "fra": ("grp/fontex00_eng.dds", "d26a4e5442447bc43fd128aec83f34a454fce6b1e21a5960e57fbfa7c074f55b"),
    "spa": ("grp/fontex00_eng.dds", "d26a4e5442447bc43fd128aec83f34a454fce6b1e21a5960e57fbfa7c074f55b"),
}
SURVIVAL00_SHA256 = "d82cfa4fbac4e37c4de453b0ee77154763074e138079a8ae69384b73cb34ea58"
EN_BASE_WIN_SET_SHA256 = "1b00aff8fb966d109700b268dae1be194e59c2a39cf7867a3e98df7d22dc579c"
# Standalone proof for the approved master when the matching build inputs
# are absent. Bind every record and route to the exact set of stage pins.
STANDALONE_SHA256 = "a2f0de67f813b8e1eda2f9705cc6b09270aaa96e72d9970541a93ad620726dff"
FONTS = ("font.fnt", "fontl.fnt", "fonts.fnt")
FONT_BANKS = {
    "zh": FONTS,
    "kor": FONTS,
    "rus": ("fontl_eng.fnt",),
    "fra": ("fontl_eng.fnt",),
    "spa": ("fontl_eng.fnt",),
}
FIGHTS = ("base", "mbac", "react", "boss_rush", "vs", "vn")
STAGES = ("base", "mbac", "react", "boss_rush", "vs")
ARCADES = ("base", "mbac", "react", "boss_rush")
GAKIHA_MODES = ("base", "vn", "boss_rush", "vs")
GAKIHA_SHARED_KEYS = (
    "grp/win_aa/win_name/win_name16.dds",
    "grp/vsdemo_aa/vs_flash/vs_fl16.png",
    "grp/vsdemo_aa/vs_color/vs_chcolor16.png",
    "grp/vsdemo_aa/vs_cut/vs_cut16.png",
)
# Approved Megabayashi Sakurako + 石杖火铊 ZH art + Round 3 cross-audit & visual fixes.
HEROINE12_MANIFEST = "70e8857aca63f56900c08edcd865c6df54041ce01efbaf75bb5e1f076426c630"
SAKURA = {
    "064136ce7044f39324904da11dda1176": "6096d9b0263390b8f8e7953fe8fe5f37edaedfb87761370d4656d7e46cd1395d",
    "fc23a9fc71dc85bdf9ccfad0bf755f48": "df40c14c41203259945f817cebc9a8f410ca9cbac7ed0114d4e6c00bba04894a",
}
BASE_UI_MANIFEST = "ea42200cdc60b46e4ef07803160568b58416c94758553efb0b36e1ce3f49a503"
EBOSS_MANIFEST = "c2c716ffaafcff8e9e35a4fa56ae8dd993eb6b4bc8befcc7fd46225efd8ed311"
PREBATTLE_MANIFEST = "92b43b35213e82aecd4702c9ea2fae2528e93269a433c9bafcd79626bdcf36fa"
PREBATTLE_VN_OGG = "common/vn/battle/se/battle_se/vn_gakiha95.ogg"
TAG_LEAVES = ("hisui_0.ha6", "hisui_1.ha6", "p_arc.ha6", "p_ciel.ha6", "ries.ha6", "roa.ha6",
              "ryougi.ha6", "s_akiha.ha6", "g_akiha.ha6", "g_chaos.ha6", "hermes.ha6")
CSS_MODES = ("base", "vs")
# The approved v1 table already includes the dialogue, ending and variant-stage cues.
BGM_PREFIX_SHA256 = "49d38f774ca7d8387cd76dccb64117dbda4438f99defc8e38b83f9ab0b4e60df"
VN_MANIFEST = "6bd90337ad3b3b2eb17ca8c2ced24ce823bc574f97a0f6c4de7e39da865f1e87"
LEGACY_ARCADES_MANIFEST = "cf7eb37bc49bd2aae6fa0071f16882bec0ac03719ece49d36e3ea7292f4631b0"
DRAMA_MANIFEST = "e3fb093c8f21155d37ae171f4f7f8507b4346d783294f636e73f8316ac851ab4"
BOSS_RUSH_MANIFEST = "321e0704177582d584a31f7054e5ac9e7688a5340a125cf1274c279c6d09b1cd"
VOICE_INVENTORY_SHA256 = "09381c9edcf19e2dd9129a4bf5ca2bd11f47aeaca51eb40147bb6975143e1d29"
STAGE_PINS = {
    "seasonal_menu_v2": "2a9d775e88338a0408ca59d5bfb30384467bbde0258b43200e520a17d12f76b9",
    "system_voices_v2": "bf897c4ddc143fad185971637faabf4958116709d16d02fce6cb3d7fe8a26c33",
    "special_mode_v2": "4a931375baaf3202a4560be489b3f25927d6af0995efb09bb175af6955e5e137",
    "win_quotes_v2": "74c9ee3172da63db115f04595fb6c29ff82f28fb6e1d41e96b6622670363d54b",
    "base_ui": BASE_UI_MANIFEST,
    "base_fonts_ui": "87c7b113ff0b930dad92be30cf51ded2ecf2f2a6c52ae6b98251581bff32cec1",
    "apm_vs_eboss_legacy": "96d2e1489743b1c5a01e3aa38d0e9b6bb541d922ef470af0c98231b244eba20e",
    "eboss_v2": EBOSS_MANIFEST,
    "prebattle_v2": PREBATTLE_MANIFEST,
    "vn_v2": VN_MANIFEST,
    "legacy_arcades_v2": LEGACY_ARCADES_MANIFEST,
    "boss_rush": BOSS_RUSH_MANIFEST,
    "drama_v2": DRAMA_MANIFEST,
    "heroine12_v2": HEROINE12_MANIFEST,
}
INPUTS = {
    "seasonal_menu_v2": (6, {"base"}),
    "system_voices_v2": (207, {"base"}),
    "special_mode_v2": (1098, {"base", "special"}),
    "win_quotes_v2": (1, {"special"}),
    "base_ui": (35, {"base"}),
    "eboss_v2": (255, {"base"}),
    "prebattle_v2": (35, {"base"}),
    "vn_v2": (675, {"vn"}),
    "legacy_arcades_v2": (3490, {"base", "mbac", "react", "vs"}),
    "boss_rush": (754, {"boss_rush"}),
    "drama_v2": (389, {"drama"}),
    "heroine12_v2": (1550, {"heroine12"}),
}
SPECIAL_OPENINGS = ("common/base/movie/mbac_ps2_op.mpg", "common/base/movie/mbaa_op.mpg")
NON_RUNTIME = {"review_credits_ui.png", "review_eng_extra_art.png", "review_jpn_extra_art.png",
               "art_audit.json", "boss_rush_menu.json", "review_nameplates.png",
               "common/boss_rush/audio-audit.json"}

_INFO_KEY_RE = re.compile(r"(?m)^[ \t]*([A-Za-z0-9_]+)[ \t]*=")
_TRAINING_KEY_RE = re.compile(rb"(?m)^[ \t]*(\w+)[ \t]*=")


# --- Resource Key & I/O Helpers ---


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
    require(sha256_bytes(raw) == expected, f"Input SHA-256 mismatch: {path}")
    return raw


def slot(lang):
    return "eng" if lang in ("eng", "rus", "fra", "spa") else "jpn"


def stage_manifest(name):
    if name in ("base_fonts_ui", "apm_vs_eboss_legacy"):
        return WORK / "i18n_5lang_art" / name / "manifest.json"
    return WORK / name / (name + "_manifest.json")


def ui_encoding(lang):
    return LOCAL_ENCODINGS[lang][1] if lang in LOCAL_ENCODINGS else "cp932"


def script_encoding(lang):
    return LOCAL_ENCODINGS[lang][0] if lang in LOCAL_ENCODINGS else "bitmap-stock"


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
    require("[Information]" in raw, f"Missing [Information] section: {lang}")
    keys = _INFO_KEY_RE.findall(raw.split("[Information]", 1)[1])
    key_set = set(keys)
    require(len(keys) == len(key_set) == 95 and {"TEAM_MARKERS_ALWAYS", "MENU_CUSTOM_ONLINE"} <= key_set,
            f"Menu keys: {lang}")
    return key_set


# --- Menu Table & Localized Input Validation ---


def check_menu_rows(rows, lang):
    require([row["id"] for row in rows] == list(range(MENU_COUNT))
            and rows[138]["key"] == "SIMPLIFIED_CHINESE" and rows[351]["key"] == "TEAM_MARKERS_ALWAYS"
            and rows[352]["key"] == "KOREAN" and rows[353]["key"] == "RUSSIAN"
            and rows[354]["key"] == "SYSTEM_VOICE" and all(r["key"].startswith("VOICE_") for r in rows[355:368])
            and [r["key"] for r in rows[368:]] == [
                "MENU_EXTRA", "MENU_SPECIAL", "MENU_GIANT_ATTACK", "GIANT_ATTACK_START", "GIANT_ATTACK_RANKING",
                "SPECIAL_SCENARIO", "SPECIAL_CG", "SPECIAL_MOVIES", "SPECIAL_ART", "SPECIAL_MUSIC", "SPECIAL_WIN_QUOTES",
                "MENU_CUSTOM_ONLINE", "FRENCH", "SPANISH"],
            f"Menu ID assignment: {lang}")
    for i, label in ((138, "简体中文"), (352, "한국어"), (353, "Русский"), (380, "Français"), (381, "Español")):
        require(rows[i]["label"] == label and rows[i]["sprite"] and len(rows[i]["placement"]) == 7,
                f"Language option {i}: {lang}")


def validate_menu_tables():
    folder = WORK / "base_ui"
    manifest = json.loads(checked(folder / "base_ui_manifest.json", BASE_UI_MANIFEST))
    header = checked(folder / "trilang_tables.inc", manifest["header_sha256"])
    require(set(manifest["locales"]) == set(LOCALES) and f"unsigned count = {MENU_COUNT};".encode() in header
            and b"SIMPLIFIED_CHINESEId = 138;" in header and b"TEAM_MARKERS_ALWAYSId = 351;" in header
            and b"KOREANId = 352;" in header and b"RUSSIANId = 353;" in header
            and b"MENU_CUSTOM_ONLINEId = 379;" in header
            and b"FRENCHId = 380;" in header and b"SPANISHId = 381;" in header,
            "Stale seven-language menu IDs")
    for lang in LOCALES:
        spec = manifest["locales"][lang]
        require(spec["keys"] == 95, f"Wrong menu key count: {lang}")
        name = f"menu_atlas_{lang}.json"
        data = checked(folder / lang / "base" / name, spec["files"][name])
        page = json.loads(data)
        require(page["locale"] == lang and page["size"] == spec["size"], f"Wrong menu page: {lang}")
        check_menu_rows(page["rows"], lang)
        width, height = page["size"]
        require(0 < width <= 2048 and 0 < height <= 2048, "Menu atlas dimensions")
        cells = {}
        for row in page["rows"]:
            if not row["sprite"]:
                continue
            bank, x, y, w, h, _, _ = row["placement"]
            x2, y2 = x + w, y + h
            require(bank == 0 and 0 <= x < x2 <= width and 0 <= y < y2 <= height, "Menu atlas bounds")
            rect = (x, y, x2, y2)
            if cells.get(rect) == row["label"]:
                continue
            require(all(x2 <= a or x >= c or y2 <= b or y >= d for a, b, c, d in cells), "Menu atlas overlap")
            cells[rect] = row["label"]
    return manifest["locales"]


def localized_ini_files(info, graphics, lang, menu):
    """Keep the stock controls, including four CP932 SA markers embedded in localized UI."""
    from trilang_base_ui import SPEC, STOCK_HINTS, checked_bytes, information_bytes, localized_information

    native = slot(lang)
    localized_information(info, lang, native, read(SPEC))
    with info.batch_reader() as get:
        for name, text in menu["information_inis"].items():
            if name in STOCK_HINTS:  # base_ui publishes the two signed tables for every language.
                continue
            host = f"information/{native}/{name}"
            stock = get(host).decode("cp932")
            yield [host], information_bytes(text, stock, lang, name), "0004.p"

    host = "grp/training/training.ini"
    keys = _TRAINING_KEY_RE.findall(graphics.read(host))
    panel = menu["training_panel"]
    decoded_keys = [k.decode() for k in keys]
    require(len(keys) == len(panel) == 108 and set(decoded_keys) == panel.keys(),
            f"Training keys: {lang}")
    lines = [k + b" = " + checked_bytes(panel[dk], lang, k) for k, dk in zip(keys, decoded_keys)]
    yield [host], b"\r\n".join([b"[string]", b"", *lines, b""]), "0003.p"


def localized_move_lists(graphics, codec, names):
    """Use JP as the translation key and preserve each native list's commands and flags."""
    import extra_text
    import story

    files, moves = extra_text.source_files(graphics)
    require(moves and len(files) == 94 and len(names) == 547, "Command list inventory")
    seen = set()
    with graphics.batch_reader() as get:
        for jp, source in files.items():
            host = jp.replace("/jpn/", f"/{slot(codec.lang)}/")
            if host == jp:
                raw = source
                pairs = ((v, start, end) for _, start, end, v, _ in extra_text.pieces({jp: source}, True))
            else:
                raw = get(host)
                original = (v for _, _, _, v, _ in extra_text.pieces({jp: source}, True))
                fields = extra_text.pieces({host: raw}, True)
                pairs = ((name, start, end) for name, (_, start, end, _, _) in zip(original, fields, strict=True))
            spans = []
            for name, start, end in pairs:
                text = codec.normalize(names[name])
                value = codec.encode(text)
                require(0 < len(value) <= 254 and codec.decode(value) == text, (host, name))
                spans.append((start, end, value))
                seen.add(name)
            yield host, story.replace_spans(raw, spans)
    require(seen == names.keys(), f"Incomplete move translations: {codec.lang}")


def css_bgm_table(raw):
    """Append once, preserving every byte of the merged Steam and extra cue table."""
    from prepare_css_bgm import BGM_SECTIONS

    prefix = raw.removesuffix(BGM_SECTIONS)
    require(sha256_bytes(prefix) == BGM_PREFIX_SHA256, "Changed pre-CSS bgm.txt")
    return prefix + BGM_SECTIONS


def stock_win_scripts(pack, names):
    """Read the two native banks in the original language and file order."""
    with pack.batch_reader() as get:
        return [
            {name: get(f"story/battle/{lang}/{name}") for name in names}
            for lang in ("jpn", "eng")
        ]
