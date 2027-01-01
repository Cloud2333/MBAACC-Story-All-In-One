"""Build the seven base menu overlays and an i18n-compatible C++ catalog, offline."""
from __future__ import annotations

import argparse
import ast
import configparser
from io import BytesIO
import json
from pathlib import Path
import re

import capstone
import pefile
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from asset_io import (
    DATA, MOD, STOCK_EXE, default_game_dir, digest, read_unique_json as read, sha256_bytes,
)
from catalog import LOCALES, MODES, require
from filepac import FilePac
from latin_text import narrow_latin
from textures import CHINESE_FACE, MENU_FACE, MENU_FACE_NAME
from ui_labels import LABELS, GBK_STRINGS, SETTINGS_VALUES, BINDING_ACTIONS, TRAINING_VALUES

STEAM = default_game_dir()
WORK = MOD / ".build/work"
OUT = WORK / "base_ui"
SPEC = MOD / "source/content/common/base/trilang_menu_spec.json"
HEADERS = MOD / "source/runtime/i18n"
CODECS = dict(jpn="cp932", eng="cp932", zh="gbk", kor="cp949", rus="cp1251", fra="cp1252", spa="cp1252")
PACKS = {
    "MBAA.exe": STOCK_EXE,
    "0003.p": "848fc09e2a5839f2a37256e025ade49161c564b59b0f5e013d6e841623fcb31e",
    "0004.p": "39b3df9df78689b638642f10e9981a12624079869fc89a463a6549ae41b972ce",
}
LANGUAGE_ROW = 0x08838C
FIXED = {0x0883F6: "JAPANESE", 0x088433: "ENGLISH"}
GROUPS = {"Settings": SETTINGS_VALUES, "Binding": BINDING_ACTIONS, "Training": TRAINING_VALUES}
CONTROL = re.compile(r"%(?:[0-9.\-+]*[diufgs]|%)|@[A-Z]+@<[^>]*>")
JP_FACE = MENU_FACE.with_name("YuGothB.ttc")
INI = "information/gamemenuinfo.ini"
OPTION_INI = "information/optioninfo.ini"
STOCK_HINTS = {"gamemenuinfo.ini": ("VERSUS", "TRAINING_MODE"), "optioninfo.ini": ("SELECT_LANGUAGE",)}
MENU_COUNT = 382
CONTENT = MOD / "source/content"
def _resolve_zh_face():
    """Prefer Source Han Sans / Noto Sans SC (思源黑体) matching ui_textures.py; fall back to YaHei."""
    for candidate in (
        CHINESE_FACE,
        Path.home() / "AppData/Local/Microsoft/Windows/Fonts/SourceHanSansSC-Bold.otf",
        Path.home() / "AppData/Local/Microsoft/Windows/Fonts/SourceHanSansCN-Bold.otf",
        MENU_FACE.with_name("msyhbd.ttc"),
    ):
        if candidate.is_file():
            return candidate
    return MENU_FACE.with_name("msyhbd.ttc")


SPRITE_FACES = {
    "zh": _resolve_zh_face(),
    "kor": MENU_FACE.with_name("malgunbd.ttf"),
    "rus": MENU_FACE.with_name("arialbd.ttf"),
    "fra": MENU_FACE.with_name("arialbd.ttf"),
    "spa": MENU_FACE.with_name("arialbd.ttf"),
}
AUTONYMS = {
    138: ("SIMPLIFIED_CHINESE", "zh", "简体中文"),
    352: ("KOREAN", "kor", "한국어"),
    353: ("RUSSIAN", "rus", "Русский"),
    380: ("FRENCH", "fra", "Français"),
    381: ("SPANISH", "spa", "Español"),
}
ALIAS_FIELDS = {"Settings": "settings_values", "Binding": "binding_actions", "Training": "training_values"}
SA_TAG = re.compile(r"゜\[SA:[A-Z0-9]+\]")
HINT_GROUPS = ("tag_hints", "team_hints")

_LOCALES_SET = frozenset(LOCALES)
_MODES_SET = frozenset(MODES)
_KEY_RE = re.compile(r"[A-Z0-9_]+")
_CPP_LABEL_RE = re.compile(
    r'\{\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,\s*("(?:\\.|[^"\\])*")\s*\}\s*,?(?:\s*//.*)?'
)
_CPP_TEXT_SITE_RE = re.compile(
    r'\{\s*0x([0-9A-Fa-f]+)\s*,\s*0x([0-9A-Fa-f]+)\s*,\s*TextUse::(\w+)\s*,\s*(\d+)\s*,\s*'
    r'("(?:\\.|[^"\\])*")\s*,\s*("(?:\\.|[^"\\])*")\s*,\s*'
    r'("(?:\\.|[^"\\])*")\s*,\s*("(?:\\.|[^"\\])*")\s*,\s*'
    r'("(?:\\.|[^"\\])*")\s*,\s*("(?:\\.|[^"\\])*")\s*\}\s*,?(?:\s*//.*)?'
)
_CPP_ALIAS_RE = re.compile(r'\{\s*("(?:\\.|[^"\\])*")\s*,\s*(\d+)\s*\}\s*,?(?:\s*//.*)?')
_JP_RUN_RE = re.compile(r"[!-~]+|(?:[^\x00-\x7f]|[0-9])+| +")
_DBGFNT_3X_LUT = [min(255, max(0, int((v - 18) * 1.15))) for v in range(256)]


# --- Specification & INI Localization ---


def write(path, obj):
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=2) + "\n", "utf8")


def parse_ini(text):
    ini = configparser.ConfigParser(interpolation=None, strict=True, delimiters=("=",), comment_prefixes=(";", "#", "//"))
    ini.optionxform = str
    ini.read_string(text)
    return ini


def specification(*, staged=False):
    spec = read(SPEC)
    require(spec["stock_hint_overrides"].keys() == {k for keys in STOCK_HINTS.values() for k in keys},
            "Unexpected stock overrides")
    require(int(spec["stock_references"]["SELECT_LANGUAGE"], 16) == LANGUAGE_ROW
            and spec["language_row"] == dict(jpn="SELECT LANGUAGE", eng="SELECT LANGUAGE", zh="选择语言",
                                             kor="언어 선택", rus="Выбор языка", fra="LANGUE", spa="IDIOMA"),
            "language row")
    items = spec["items"]
    require([row["id"] for row in items.values()] == [138, 161, *range(293, MENU_COUNT)],
            "hook.cpp indexes the ordered menu array by ID")
    require(items["BORDERLESS"]["id"] == 161 and
            all(items[key]["id"] == n and items[key]["action"] == key and "hints" not in items[key]
                for n, (key, _, _) in AUTONYMS.items()), "option IDs")
    actions = {v["action"] for v in items.values()}
    require(len(actions) == len(items), "duplicate actions")
    for key, row in items.items():
        require(row["mode"] in _MODES_SET and _KEY_RE.fullmatch(key)
                and _KEY_RE.fullmatch(row["action"]), key)
        for field in (["labels", "hints"] if row["id"] >= 293 and row["id"] not in AUTONYMS
                      and not key.startswith("VOICE_") else ["labels"]):
            require(row[field].keys() == _LOCALES_SET, key)
            for lang, value in row[field].items():
                require(value and value.isprintable() and "=" not in value, (key, value))
                if row["id"] not in AUTONYMS:
                    require(value.encode(CODECS[lang]).decode(CODECS[lang]) == value, key)
                    require(lang != "eng" or value.isascii(), key)
                else:
                    require(value == AUTONYMS[row["id"]][2], key)
    # The catalog owns the final wording. Reject stale imports instead of appending overlays.
    boss = read(DATA / "boss_rush_fixes.json")["menu"]
    require(boss["action"] == "ARCADE_BOSS_RUSH", "Boss Rush action")
    if staged:
        require(read(WORK / "boss_rush/boss_rush_menu.json") == boss, "Boss Rush menu staging drift")
    b = items[boss["action"]]
    rows = {k: v for k, v in items.items() if v["mode"] == "drama"}
    for lang in LOCALES:
        require(boss[lang] == {"label": b["labels"][lang], "hint": b["hints"][lang]}, "boss drift")
        drama_path = WORK / f"drama_v2/{lang}/drama/drama_menu.json"
        if lang in ("kor", "rus", "fra", "spa"):
            # Playback uses full chapter titles and synopses. Its IDs must agree
            # with the compact menu even when its own assets are built later.
            validate_playback(lang, rows, drama_path)
            continue
        drama = read(drama_path)
        require(drama["hints"] == {v["action"]: v["hints"][lang] for v in rows.values()}, "drama hints")
        # The short parent label is a deliberate UI override of the disc library title.
        require({k: v for k, v in drama["labels"].items() if k != "STORY_DRAMA"} ==
                {k: v["labels"][lang] for k, v in rows.items() if k != "STORY_DRAMA"}, "drama labels")
    for group in (*HINT_GROUPS, "stock_hint_overrides"):
        require(actions.isdisjoint(spec[group]), f"duplicate actions in {group}")
        actions.update(spec[group])
        for key, row in spec[group].items():
            require(_KEY_RE.fullmatch(key) and row.keys() == _LOCALES_SET, key)
            for lang, value in row.items():
                require(value and value.isprintable() and "=" not in value, (key, value))
                require(value.encode(CODECS[lang]).decode(CODECS[lang]) == value, key)
                require(lang != "eng" or value.isascii(), key)
    for key, values in spec["stock_hint_overrides"].items():
        for lang, value in values.items():
            lines = value.split(r"\n")
            require(len(lines) == (1 if key == "SELECT_LANGUAGE" else 2) and
                    all(line.strip() and "\\" not in line and not CONTROL.search(line) for line in lines),
                    (lang, key, "stock override controls"))
    return spec


def checked_bytes(text, lang, where):
    value = text.encode(CODECS[lang])
    require(value and b"\0" not in value and value.decode(CODECS[lang]) == text, (lang, where))
    return value


def validate_playback(lang, rows, path):
    library = read(CONTENT / lang / "drama/library.json")
    require(library["locale"] == lang, lang + " playback locale")
    ui = library["ui"]
    titles = {"STORY_DRAMA": ui["menu"], "DRAMA_RADIO": ui["radio"]}
    for album in library["albums"]:
        key = "DRAMA_" + album["id"].upper()
        titles[key] = album["title"]
        for chapter in album["chapters"]:
            titles[key + "_" + chapter["id"]] = ui["chapter"].format(int(chapter["id"])) + " " + chapter["title"]
    for video in library["videos"]:
        titles["DRAMA_" + video["id"].replace("/", "_").upper()] = video["title"]
    require(titles.keys() == rows.keys(), lang + " drama label IDs")
    if path.is_file():
        menu = read(path)
        require(menu["labels"] == titles and menu["hints"].keys() == {r["action"] for r in rows.values()},
                lang + " drama menu drift")
        for key, value in menu["hints"].items():
            checked_bytes(value, lang, key)
    for key, value in titles.items():
        checked_bytes(value, lang, key)


def information_bytes(text, stock, lang, key):
    # U+309C is not representable in CP949/1251/1252. The four stock SA markers
    # are CP932 control bytes, not UI text, and must remain byte-identical.
    if key != "netvsselectword.ini":
        return checked_bytes(text, lang, key)
    tags = SA_TAG.findall(stock)
    require(len(tags) == 4 and SA_TAG.findall(text) == tags and text.count("[SA:") == 4, (lang, key))
    pieces = SA_TAG.split(text)
    result = bytearray()
    for i, part in enumerate(pieces):
        if part:
            result.extend(checked_bytes(part, lang, key))
        if i < len(tags):
            result.extend(tags[i].encode("cp932"))
    return bytes(result)


def override_stock(text, spec, lang, name):
    for key in STOCK_HINTS.get(name, ()):
        value = spec["stock_hint_overrides"][key][lang]
        text, count = re.subn(rf"(?m)^({key} *= *)[^\r\n]*", lambda m: m[1] + value, text)
        require(count == 1, (name, key, "expected one stock key"))
    return text


def localized_information(pack, lang, src, spec):
    menu = read(CONTENT / lang / "base/menu.json")
    info = menu["information_inis"]
    require(len(info) == 10 and "netvsselectword.ini" in info, f"{lang} INI inventory")
    def controls(value):
        return [(CONTROL.findall(line), line.count(r"\n")) for line in value.splitlines()]

    with pack.batch_reader() as get:
        for key, text in info.items():
            stock = get(f"information/{src}/{key}").decode("cp932")
            reference = override_stock(stock, spec, lang, key)
            require(controls(reference) == controls(text), (lang, key, "INI controls"))
            information_bytes(text, stock, lang, key)
    for field, obj in menu.items():
        if field != "information_inis":
            checked_bytes(json.dumps(obj, ensure_ascii=False), lang, field)
    raw = info["gamemenuinfo.ini"]
    parsed = parse_ini(raw)
    require(parsed["Font"]["Name"] == {
                "kor": "Malgun Gothic", "rus": "Segoe UI", "fra": "Segoe UI", "spa": "Segoe UI"
            }[lang]
            and dict(parsed["Information"]) == menu["gamemenuinfo_ini"], lang + " menu drift")
    return info


def base_information(pack, spec, lang, name):
    src = "eng" if lang in ("eng", "rus", "fra", "spa") else "jpn"
    stock = pack.read(f"information/{src}/{name}").decode("cp932")
    raw = override_stock(stock, spec, lang, name)
    base = parse_ini(raw)["Information"]
    if lang == "zh":
        zh = read(DATA / "menu_zh.json")[name]
        require(base.keys() <= zh.keys(), "Chinese INI coverage: " + name)

        def translate(match):
            prefix, key, original = match.groups()
            if key == "Name":
                return prefix + MENU_FACE_NAME
            if key == "Height":
                return match[0]
            value = narrow_latin(zh[key])
            require(CONTROL.findall(original) == CONTROL.findall(value)
                    and original.count(r"\n") == value.count(r"\n"), key)
            return prefix + value
        raw = re.sub(r"(?m)^(([\w()]+) *= *)([^\r\n]*)", translate, raw)
    elif lang in ("kor", "rus", "fra", "spa"):
        raw = localized_information(pack, lang, src, spec)[name]
    # The shared language picker supersedes the locale INIs' older language lists.
    if lang not in ("eng", "jpn") and name == "optioninfo.ini":
        raw = override_stock(raw, spec, lang, name)
    translated = parse_ini(raw)["Information"]
    require(list(base) == list(translated), (lang, name, "INI keys"))
    for key in STOCK_HINTS[name]:
        require(translated[key] == spec["stock_hint_overrides"][key][lang], (lang, name, key, "source drift"))
    return raw


def option_ini(pack, spec, lang):
    raw = base_information(pack, spec, lang, "optioninfo.ini").rstrip("\r\n")
    return checked_bytes(raw + "\r\nSYSTEM_VOICE = " + spec["items"]["SYSTEM_VOICE"]["hints"][lang] + "\r\n",
                         lang, OPTION_INI)


def menu_ini(pack, spec, lang):
    raw = base_information(pack, spec, lang, "gamemenuinfo.ini")
    base = parse_ini(raw)["Information"]
    hints = {v["action"]: v["hints"][lang] for v in spec["items"].values() if "hints" in v
             and v["action"] != "SYSTEM_VOICE"}
    for group in HINT_GROUPS:
        hints.update({k: v[lang] for k, v in spec[group].items()})
    require(base.keys() & hints.keys() == {"ARCADE_MODE"}, "stock/action collision")
    if lang == "zh":
        require(read(DATA / "menu_zh.json")["gamemenuinfo.ini"].keys() <= (base.keys() | hints.keys()),
                "Chinese menu coverage")
    elif lang in ("kor", "rus", "fra", "spa"):
        # The shared menu spec owns the route description for the new slots.
        raw = re.sub(r"(?m)^(ARCADE_MODE *= *)[^\r\n]*", lambda m: m[1] + hints["ARCADE_MODE"], raw)
    require(parse_ini(raw)["Information"]["ARCADE_MODE"] == hints.pop("ARCADE_MODE"), "AACC stock hint")
    return (raw.rstrip("\r\n") + "\r\n\r\n" +
            "".join(f"{k} = {v}\r\n" for k, v in hints.items())).encode(CODECS[lang])


# --- PE Operand & C++ Header Verification ---


def game_text(pack):
    src = parse_ini(pack.read("gametext.ini").decode("cp932"))
    jp, en = src["Japanese"], src["English"]
    names = [k.removeprefix("GAMETEXT_") for k in jp]
    name_set = set(names)
    require(len(names) == 134 and list(jp) == list(en), "GameText stock order")
    header = (HEADERS / "gametext.h").read_text("utf8")
    result = {}
    for lang in SPRITE_FACES:
        source = read(DATA / "gametext_zh.json" if lang == "zh" else CONTENT / lang / "base/gametext.json")
        require(source.keys() == name_set, lang + " GameText keys")
        values = []
        for key, name in zip(jp, names, strict=True):
            value = source[name]
            if lang == "zh":
                value = narrow_latin(value)
                if name == "STARTUP_ERROR4":
                    value = value.replace("。继续运行", r"。\n继续运行")
            require(CONTROL.findall(jp[key]) == CONTROL.findall(en[key]) == CONTROL.findall(value), (lang, key))
            if lang in ("kor", "rus", "fra", "spa"):
                require(jp[key].count(r"\n") == value.count(r"\n"), (lang, key, "GameText breaks"))
            values.append((name, checked_bytes(value, lang, name)))
        body = _cpp_array_body(header, lang + "GameText")
        native = [(name, ast.literal_eval(s).encode("latin1")) for s, name in
                  re.findall(r'^\s*("(?:\\.|[^"\\])*")\s*,?\s*//\s*(\w+)\s*$', body, re.M)]
        require(native == values, lang + " GameText header drift")
        result[lang] = values
    return result


def counted_sites(img, texts):
    """Keep append and assign distinct even when the argument layout is identical."""
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    calls = []
    for index, (a, _, use, *_) in enumerate(texts):
        if use != "Counted":
            continue
        pc = a + 4
        for _ in range(16):
            ins = next(decoder.disasm(img[pc:pc+15], pc, count=1), None)
            require(ins is not None, f"undecodable instruction at {pc:06X}")
            if ins.mnemonic == "call":
                target = int(ins.op_str, 0)
                require(ins.bytes[0] == 0xe8 and target == (0x52140 if a in (0x96962, 0x96970)
                                                           else 0x3f50), hex(a))
                calls.append(dict(index=index, operand=a, call=pc, target=target))
                break
            require(ins.mnemonic in ("jmp", "lea", "mov"), hex(pc))
            pc = int(ins.op_str, 0) if ins.mnemonic == "jmp" else pc + ins.size
        else:
            raise ValueError(f"unresolved counted text at {a:06X}")
    require(len(calls) == 26 and len({row["call"] for row in calls}) == 25, "counted calls")
    return calls


def _cpp_array_body(text, name):
    marker = f"{name}[] = {{"
    require(marker in text, f"missing {name} table")
    body = text.split(marker, 1)[1]
    require("};" in body, f"unterminated {name} table")
    return body.split("};", 1)[0]


def read_operands(steam):
    """Cross-check the Appendix B sites against the relocated PE and the source dictionaries."""
    with pefile.PE(str(steam / "MBAA.exe"), fast_load=True) as pe:
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]])
        relocs = {e.rva for b in getattr(pe, "DIRECTORY_ENTRY_BASERELOC", ())
                  for e in b.entries if e.type == 3}
        img = pe.get_memory_mapped_image()
        base = pe.OPTIONAL_HEADER.ImageBase
    menu = (HEADERS / "menu.h").read_text("utf8")
    labels = []
    for line in _cpp_array_body(menu, "kLabels").splitlines():
        s = line.strip()
        if not s or s.startswith("//"):
            continue
        m = _CPP_LABEL_RE.fullmatch(s)
        require(m, f"unparsed kLabels entry: {s}")
        labels.append((int(m.group(1), 16), int(m.group(2), 16), ast.literal_eval(m.group(3))))
    sites = []
    windows_text = (HEADERS / "windows_text.h").read_text("utf8")
    for line in _cpp_array_body(windows_text, "textSites").splitlines():
        s = line.strip()
        if not s or s.startswith("//"):
            continue
        m = _CPP_TEXT_SITE_RE.fullmatch(s)
        require(m, f"unparsed textSites entry: {s}")
        sites.append((int(m.group(1), 16), int(m.group(2), 16), m.group(3), int(m.group(4)),
                      *(ast.literal_eval(s) for s in m.groups()[4:])))
    require(len(labels) == 138 and len(sites) == 60
            and all(sites[i][0] < sites[i + 1][0] for i in range(len(sites) - 1)),
            "runtime counts/order")
    require({a + base for a, _, _ in labels} == LABELS.keys(), "L coverage")
    fonts = {0x065572, 0x119715}
    require({a + base for a, *_ in sites} == GBK_STRINGS.keys() - {a + base for a in fonts}, "S coverage")

    def literal(a, b, table):
        require(0 <= a <= len(img) - 4 and 0 <= b < len(img), f"operand bounds {a:06X}")
        require(a in relocs and int.from_bytes(img[a:a+4], "little") == b + base
                == table[a + base][0], f"operand {a:06X}")
        end = img.find(b"\0", b)
        require(end != -1, f"unterminated literal {b:06X}")
        return img[b:end]
    for a, b, s in labels:
        require(a >= 1 and img[a-1] == 0x68
                and literal(a, b, LABELS) == s.encode("ascii") == FIXED.get(a, s).encode(), s)
    for a in fonts:
        require(a >= 2 and img[a-2:a] == b"\x8a\x81"
                and literal(a, 0x185B08, GBK_STRINGS).decode("cp932") == "ＭＳ ゴシック", "font loop")
    texts = []
    translations = {lang: read(CONTENT / lang / "base/ui_labels.json")["text_sites"]
                    for lang in ("kor", "rus", "fra", "spa")}
    require(all(len(rows) == len(sites) for rows in translations.values()), "Windows translation count")
    for i, (a, b, use, n, eng, zh, kor, rus, fra, spa) in enumerate(sites):
        jp = literal(a, b, GBK_STRINGS)
        cn = GBK_STRINGS[a + base][1].encode("gbk")
        require(zh.encode("latin1") == cn and eng.isascii() and eng and 0 <= n <= 255, hex(a))
        require(CONTROL.findall(jp.decode("cp932")) == CONTROL.findall(eng) ==
                CONTROL.findall(cn.decode("gbk")), hex(a))
        for lang, encoded in (("kor", kor), ("rus", rus), ("fra", fra), ("spa", spa)):
            row = translations[lang][i]
            require(int(row["operand"], 16) == a and checked_bytes(row[lang], lang, hex(a)) ==
                    encoded.encode("latin1") and CONTROL.findall(row[lang]) == CONTROL.findall(eng),
                    (lang, hex(a), "Windows text drift"))
        if use in ("Counted", "Title"):
            require(a >= 3 and len(jp) == n <= 127 and img[a-3:a] == bytes([0x6a, n, 0x68]), hex(a))
        texts.append((a, b, use, n, jp, eng.encode(), cn, kor.encode("latin1"), rus.encode("latin1"),
                      fra.encode("latin1"), spa.encode("latin1")))
    aliases = {}
    next_id = 139
    for name, table in GROUPS.items():
        parsed = []
        for line in _cpp_array_body(menu, f"k{name}Aliases").splitlines():
            s = line.strip()
            if not s or s.startswith("//"):
                continue
            m = _CPP_ALIAS_RE.fullmatch(s)
            require(m, f"unparsed k{name}Aliases entry: {s}")
            parsed.append((ast.literal_eval(m.group(1)), int(m.group(2))))
        aliases[name] = parsed
        require(aliases[name] == [(k, next_id+i) for i, k in enumerate(sorted(table))], name)
        next_id += len(table)
    require(next_id == 293 and ("BORDERLESS", 161) in aliases["Settings"], "alias IDs")
    return labels, aliases, texts, counted_sites(img, texts)


# --- Menu Routes & Sprite Atlas Rendering ---


def routes(lang, spec, labels, aliases):
    rows = []
    def add(i, key, label, sprite):
        require(i == len(rows) and i < 1000, (i, key))
        rows.append(dict(id=i, token=f"\x1f{i:03}", key=key, label=label, sprite=sprite))
    local = read(CONTENT / lang / "base/ui_labels.json") if lang in ("kor", "rus", "fra", "spa") else None
    if local is not None:
        require(set(local["labels"]) == {f"0x{a:06X}" for a, _, _ in labels}, lang + " label coverage")
        for group, field in ALIAS_FIELDS.items():
            require(local[field].keys() == GROUPS[group].keys(), (lang, field))
        for field in ("labels", *ALIAS_FIELDS.values()):
            for key, value in local[field].items():
                require(value.isprintable() and value.strip(), (lang, key))
                checked_bytes(value, lang, key)
    for i, (a, _, stock) in enumerate(labels):
        sprite = lang in SPRITE_FACES and a not in FIXED
        value = narrow_latin(LABELS[a+0x400000][1]) if lang == "zh" and sprite else stock
        if local is not None:
            value = local["labels"][f"0x{a:06X}"]
            require(sprite or value == stock, (lang, a))
        if a == LANGUAGE_ROW:
            require(stock == "SELECT LANGUAGE", "unexpected language operand")
            value = spec["language_row"][lang]
        add(i, f"L_{a:06X}", value, sprite)
    items = spec["items"]
    add(138, "SIMPLIFIED_CHINESE", items["SIMPLIFIED_CHINESE"]["labels"][lang], True)
    for group, entries in aliases.items():
        for original, i in entries:
            value = GROUPS[group][original] if lang == "zh" else original
            if local is not None:
                value = local[ALIAS_FIELDS[group]][original]
            if i == 161:
                value = items["BORDERLESS"]["labels"][lang]
            add(i, group + ":" + original, value, lang in SPRITE_FACES or i == 161)
    for k, v in sorted(items.items(), key=lambda pair: pair[1]["id"]):
        if v["id"] >= 293:
            add(v["id"], k, v["labels"][lang], True)
    return rows


def font_face(path):
    with TTFont(path, fontNumber=0) as face:
        chars = set(face.getBestCmap())
        weight = 700 if "fvar" in face else None
    return ImageFont.truetype(str(path), 18 * 8), chars, weight


def _scale_dbgfnt_3x(mask):
    """Upscale a 16px-tall DBGFNT02 strip to 48px with crisp arcade edges."""
    up = mask.resize((mask.width * 3, 48), Image.Resampling.BICUBIC)
    return up.point(_DBGFNT_3X_LUT)


def _oblique_run(text, face, *, px=124, ref="H", shear=0.17, stroke=1, out_h=48):
    """Render a vector text run at 160px tall with authentic MBAACC oblique slant, then scale to out_h."""
    font, chars, weight = face
    require(all(ord(c) in chars for c in text), f"missing glyph: {text}")
    f = font.font_variant(size=px)
    if weight is not None:
        f.set_variation_by_axes([weight])
    _, ref_top, _, ref_bot = f.getbbox(ref, stroke_width=stroke)
    left, top, right, bottom = f.getbbox(text, stroke_width=stroke)
    # Keep a common baseline across runs while accommodating tall diacritics/descenders.
    y0 = (160 - ref_top - ref_bot) // 2
    if y0 + top < 6:
        y0 = 6 - top
    if y0 + bottom > 154:
        y0 = 154 - bottom
    pad_l = 18
    pad_r = 28  # right overhang from 0.17 forward slant
    raw_w = max(1, right - left) + pad_l + pad_r
    canvas_w = ((raw_w + 9) // 10) * 10
    mask = Image.new("L", (canvas_w, 160))
    ImageDraw.Draw(mask).text((pad_l - left, y0), text, font=f, fill=255, stroke_width=stroke)
    # Shear around vertical center (y=80) so upper strokes lean right like DBGFNT02.
    mask = mask.transform(mask.size, Image.Transform.AFFINE,
                          (1, shear, -shear * 80.0, 0, 1, 0), Image.Resampling.BICUBIC)
    box = mask.getbbox()
    require(box is not None, f"empty glyph: {text}")
    x0, y1, x2, y2 = box
    require(y1 >= 1 and y2 <= 159, f"vertical glyph clipping ({y1},{y2}): {text}")
    # Crop horizontally to actual ink with 4px breathing room on each side (at 160px scale).
    crop_l = max(0, x0 - 4)
    crop_r = min(mask.width, x2 + 4)
    cropped = mask.crop((crop_l, 0, crop_r, 160))
    out_w = max(3, round(cropped.width * out_h / 160))
    return cropped.resize((out_w, out_h), Image.Resampling.LANCZOS)


def localized_label(text, face, lang, out_h=48):
    """Render a supersampled (out_h px, 1:1 aspect ratio) bold-oblique menu sprite.
    Uses one uniform vector typeface per locale (no chunky bitmap mashup inside localized rows)."""
    if lang == "zh":
        # Source Han Sans SC (NotoSansSC-VF wght=700) bold oblique, matching ui_textures.py.
        body = _oblique_run(text, face, px=124, ref="本編", shear=0.17, stroke=0, out_h=out_h)
    elif lang == "kor":
        body = _oblique_run(text, face, px=124, ref="한글", shear=0.17, stroke=1, out_h=out_h)
    else:
        # rus / fra / spa: single-run Arial Bold oblique matching DBGFNT02's proportions and 10 deg slant.
        body = _oblique_run(text, face, px=124, ref="H", shear=0.17, stroke=0, out_h=out_h)
    alpha = Image.new("L", (body.width + 4, out_h))
    alpha.paste(body, (2, 0))
    # Reserve outer 1px border against bilinear bleed on adjacent atlas cells.
    ImageDraw.Draw(alpha).rectangle((0, 0, alpha.width - 1, alpha.height - 1), outline=0)
    advance = min(320, max(1, round(alpha.width * 16 / out_h)))
    return alpha, advance


def _glyph_edges(tile):
    data = tile.tobytes()
    first1, last1, first128, last128 = [], [], [], []
    for y in range(16):
        row = data[y * 16:(y + 1) * 16]
        f1, l1, f128, l128 = 16, -1, 16, -1
        for x, v in enumerate(row):
            if v >= 1:
                if f1 == 16:
                    f1 = x
                l1 = x
                if v >= 128:
                    if f128 == 16:
                        f128 = x
                    l128 = x
        first1.append(f1)
        last1.append(l1)
        first128.append(f128)
        last128.append(l128)
    left, _, right, _ = tile.getbbox()
    return left, right, tuple(first1), tuple(last1), tuple(first128), tuple(last128)


class StockFont(dict):
    """DBGFNT02 glyph map (char -> 16x16 L tile) with precomputed scanline edges."""

    def __init__(self, tiles):
        super().__init__(tiles)
        self.metrics = {ch: _glyph_edges(tile) for ch, tile in self.items()}


def _glyph_metrics(letters, ch):
    if isinstance(letters, StockFont):
        return letters.metrics[ch]
    return _glyph_edges(letters[ch])


def stock_font(steam, pack, stock=None):
    # RVA 07427D..074334 indexes (byte - 32), then advances by
    # trunc(width[byte] * size / FontWidth). The menu wrapper uses DATA02
    # without fixed-pitch centering. fontex00.dds contains name plates.
    section = pack.read("_sysfont.ini").decode("cp932").split("[DATA02]", 1)[1]
    values = parse_ini("[menu]\n" + section)["menu"]
    require(tuple(int(values[k]) for k in ("FontWidth", "FontHeight", "FontWidthNum",
            "FontStartU", "FontStartV", "Default", "< >")) == (16, 16, 16, 0, 0, 14, 8),
            "DBGFNT02 metrics")
    stock = stock or FilePac(steam / "0003.p")
    raw = stock.read("grp/system/dbgfnt02.png")
    with Image.open(BytesIO(raw)) as source:
        require(source.mode == "RGBA" and source.size == (256, 256), "DBGFNT02 texture")
        alpha = source.getchannel("A")
    letters = {}
    for n in range(1, 95):
        x, y = (n % 16) * 16, (n // 16) * 16
        tile = alpha.crop((x, y, x+16, y+16))
        require(tile.getbbox(), f"DBGFNT02 missing {chr(n+32)}")
        letters[chr(n+32)] = tile
    return StockFont(letters)


def pair_step(left, right, letters):
    # Measure facing edges on the same scanline, including the slant. Keep
    # native advances on already tight pairs and the stock MODE in NETWORK MODE.
    pair = left + right
    if pair in ("MO", "OD", "DE"):
        return 14
    target = 3 if pair.isupper() and pair.isalpha() else 2
    _, a_right, _, a_last1, _, a_last128 = _glyph_metrics(letters, left)
    b_left, _, b_first1, _, b_first128, _ = _glyph_metrics(letters, right)
    step = 0
    for a_lasts, b_firsts, gap in ((a_last1, b_first1, 1), (a_last128, b_first128, target)):
        for last, first in zip(a_lasts, b_firsts):
            if last >= 0 and first < 16:
                step = max(step, last+1 + gap - first)
    # Punctuation can have no common scanlines with its neighbor.
    return min(14, max(step, a_right - b_left - 1))


def stock_positions(text, letters):
    positions = []
    cursor = 0
    for word in text.split():
        if positions:
            # Keep the native 8px word break, trimming excess side bearings
            # only for narrow letters at the boundary.
            prev, x = positions[-1]
            prev_right = _glyph_metrics(letters, prev)[1]
            first_left = _glyph_metrics(letters, word[0])[0]
            cursor = x + 8 + min(14, prev_right + 2 - first_left)
        for index, c in enumerate(word):
            if index:
                cursor += pair_step(word[index-1], c, letters)
            positions.append((c, cursor))
    return positions


def stock_label(text, letters, positions=None):
    """Compose the full mask for mixed-script runs and width-limited titles."""
    if positions is None:
        positions = stock_positions(text, letters)
    require(positions, f"empty stock label: {text!r}")
    alpha = Image.new("L", (positions[-1][1]+16, 16))
    for c, x in positions:
        box = (x, 0, x+16, 16)
        current = alpha.crop(box)
        require(not ImageChops.darker(current, letters[c]).getbbox(), "overlapping ink: " + text)
        alpha.paste(ImageChops.lighter(current, letters[c]), box)
    return alpha


def japanese_label(text, face, letters):
    # Keep Japanese strokes at high resolution. Use the same 3x sampling
    # grid for embedded DBGFNT02 runs and keep a common baseline for kana,
    # kanji and punctuation, including the prolonged sound mark.
    font, chars, _ = face
    font = font.font_variant(size=130)
    _, top, _, bottom = font.getbbox("本編")
    parts = []
    # Keep Japanese chapter counters (第10話, 第1回) together.
    for run in _JP_RUN_RE.findall(text):
        if run.isspace():
            parts.append(Image.new("L", (18, 48)))
        elif run.isascii():
            mask = stock_label(run, letters)
            parts.append(_scale_dbgfnt_3x(mask))
        else:
            require(all(ord(c) in chars for c in run), f"missing Japanese glyph: {run}")
            w = (round(font.getlength(run))+9)//10 + 4
            mask = Image.new("L", (w*10, 160))
            draw = ImageDraw.Draw(mask)
            draw.text((20, (160-top-bottom)//2), run, font=font, fill=255, stroke_width=2)
            mask = mask.transform(mask.size, Image.Transform.AFFINE, (1, .18, -14, 0, 1, 0),
                                  Image.Resampling.BILINEAR)
            mask = mask.resize((w*3, 48), Image.Resampling.LANCZOS)
            parts.append(mask.filter(ImageFilter.GaussianBlur(.65)))
    alpha = Image.new("L", (sum(p.width for p in parts), 48))
    x = 0
    for p in parts:
        alpha.paste(p, (x, 0))
        x += p.width
    return alpha


def menu_sprite(lang, row, faces, letters):
    label = row["label"]
    origins = None
    face_lang = AUTONYMS[row["id"]][1] if row["id"] in AUTONYMS else lang
    # Pure-ASCII rows in jpn and eng render directly in stock DBGFNT02.
    # Localized locales (zh/kor/rus/fra/spa) and autonyms use one unified bold-oblique typeface.
    if row["id"] not in AUTONYMS and label.isascii() and face_lang in ("jpn", "eng"):
        positions = stock_positions(label, letters)
        advance = positions[-1][1] + 16
        if advance <= 320:
            # 06D300 adds half a texel at the start of EACH quad. Preserve
            # 16x16 cells so the runtime can sample exactly like stockMenuDraw.
            alpha = Image.new("L", (len(positions)*16, 16))
            origins = [x for _, x in positions]
            for i, (c, _) in enumerate(positions):
                alpha.paste(letters[c], (i*16, 0))
        else:
            # Keep every source pixel and fit the full title as a single quad.
            alpha = stock_label(label, letters, positions)
            advance = 320
    elif face_lang in SPRITE_FACES:
        out_h = 40 if lang in ("rus", "fra", "spa") else 48
        alpha, advance = localized_label(label, faces[SPRITE_FACES[face_lang]], face_lang, out_h=out_h)
    else:
        alpha = japanese_label(label, faces[JP_FACE], letters)
        advance = min(320, alpha.width//3)
    # DBGFNT02 nontransparent texels are FE FE FE.
    tile = Image.new("RGBA", alpha.size, (254, 254, 254))
    tile.putalpha(alpha)
    return tile, advance, origins


def atlas(lang, rows, faces, letters):
    width = 2048
    # First-fit decreasing keeps long titles at full resolution on one page.
    tiles = {}
    for row in rows:
        if row["sprite"] and row["label"] not in tiles:
            tiles[row["label"]] = menu_sprite(lang, row, faces, letters)
    cells, shelves = {}, []
    gutter = 1 if lang in ("rus", "fra", "spa") else 2
    max_h = max(tile.height for tile, _, _ in tiles.values())
    stride = max_h + gutter
    for label, (tile, advance, origins) in sorted(tiles.items(), key=lambda p: -p[1][0].width):
        require(tile.width + 4 <= width and tile.height <= stride-gutter, f"label exceeds atlas: {label}")
        shelf = next((i for i, x in enumerate(shelves) if x + tile.width + 2 <= width), len(shelves))
        if shelf == len(shelves):
            shelves.append(2)
        x, y = shelves[shelf], 2 + stride*shelf
        cells[label] = (tile, [0, x, y, *tile.size, 0, advance], origins)
        shelves[shelf] += tile.width + 2
    for row in rows:
        if row["sprite"]:
            _, row["placement"], origins = cells[row["label"]]
            if origins:
                row["origins"] = origins
    height = 1 << (len(shelves)*stride + 1).bit_length()
    require(height <= 2048, "atlas exceeds page limit")
    page = Image.new("RGBA", (width, height), (255, 255, 255, 0))
    for tile, placement, _ in cells.values():
        page.paste(tile, tuple(placement[1:3]))
    return page


def blank_routes(steam, stock=None):
    stock = stock or FilePac(steam / "0003.p")
    stock_stems = {Path(k).stem for k in stock.entries if "/vs_command/" in k}
    mappings = parse_ini((MOD / "extra/charaselect.txt").read_bytes().decode("cp932"))
    names = {f"vs_com{n}_{m}.dds" for n in (26, 27) for m in range(4)}
    pairs = []
    pixel_hashes = set()
    for root in ("extra", "extra/arcade_revised"):
        folder = f"{root}/grp/vsdemo_aa/vs_command"
        for lang in ("jpn", "eng"):
            require({f.name for f in (MOD/folder/lang).glob("*.dds")} == names, folder)
        for name in sorted(names):
            paths = [f"{folder}/{lang}/{name}" for lang in ("jpn", "eng")]
            a, b = ((MOD / path).read_bytes() for path in paths)
            require(a == b, name)
            with Image.open(BytesIO(a)) as im:
                require(im.size == (512, 80) and im.getchannel("A").getextrema() == (0, 0), name)
                pixel_hashes.add(sha256_bytes(im.convert("RGBA").tobytes()))
            require(Path(name).stem not in stock_stems,
                    "unexpected stock card " + name)
            actor = mappings["CharaNo_0" + name[6:8]]["Name"]
            pairs.append(dict(sources=paths, actor=actor, sha256=sha256_bytes(a),
                              target="common/base/grp/vsdemo_aa/vs_command/blank.dds"))
    require(len(pixel_hashes) == 1, "variants have different decoded pixels")
    return dict(pairs=pairs, decoded_rgba_sha256=pixel_hashes.pop(), size=[512, 80], alpha=[0, 0], stock_matches=0, locales=LOCALES,
                canonical_source=pairs[0]["sources"][0],
                policy="Alias both variants and all locales to one transparent placeholder. "
                       "Restored MBAC enemies have no corresponding stock card. Preserve the blank explicitly.")


# --- C++ Table Emission & CLI ---


def chapters(spec):
    items = spec["items"]
    libraries = {}
    for album in spec["albums"]:
        keys = sorted(k for k in items if k.startswith(album + "_"))
        require(keys == [f"{album}_{n+1:02}" for n in range(len(keys))], album)
        folder = album.removeprefix("DRAMA_").lower()
        for lang in LOCALES:
            path = WORK / f"drama_v2/{lang}/drama/chapters/{folder}"
            if not path.exists() and lang in ("kor", "rus", "fra", "spa"):
                library = libraries.get(lang)
                if library is None:
                    library = libraries[lang] = read(CONTENT / lang / "drama/library.json")
                ids = ([v["id"].split("/")[-1] for v in library["videos"] if v["id"].startswith("radio/")]
                       if folder == "radio" else [v["id"] for a in library["albums"] if a["id"] == folder
                                                 for v in a["chapters"]])
            else:
                ids = [p.stem for p in path.glob("*.json")]
            require(sorted(ids) == [k[-2:] for k in keys], path)
        yield album, [(key, f"{folder}/{key[-2:]}") for key in keys]


def literal(data):
    return '"' + "".join(f"\\x{b:02X}" for b in data) + '"'


def header(spec, labels, aliases, texts, counted, gt, tables):
    lines = ['#pragma once', '#include "i18n/menu.h"', '#include "i18n/gametext.h"',
             '#include "i18n/windows_text.h"', 'namespace i18n::base_ui {',
             'static_assert(int(AppLang::Jpn)==0 && int(AppLang::Eng)==1 && int(AppLang::Zh)==2 && int(AppLang::Kor)==3 && int(AppLang::Rus)==4 && int(AppLang::Fra)==5 && int(AppLang::Spa)==6);',
             'inline constexpr auto& labels = kLabels;',
             'inline constexpr auto& gameText = zhGameText;',
             'inline constexpr auto& windowsText = textSites;']
    emit = lines.append
    for i, (a, b, s) in enumerate(labels):
        emit(f'static_assert(labels[{i}].operand == 0x{a:06X} && labels[{i}].literal == 0x{b:06X} '
             f'&& std::string_view(labels[{i}].stock) == {json.dumps(s)});')
    for lang, entries in gt.items():
        for i, (name, value) in enumerate(entries):
            emit(f'static_assert({lang}GameText[{i}] == {literal(value)}); // {name}')
    emit('struct TextRow { std::string_view value[7]; };')
    emit('inline constexpr TextRow strings[] = {')
    for a, _, _, _, *values in texts:
        require(len(values) == len(LOCALES), hex(a))
        emit('    {{' + ', '.join(map(literal, values)) + '}},')
    emit('};')
    for i, (a, b, use, n, *_) in enumerate(texts):
        emit(f'static_assert(windowsText[{i}].operand == 0x{a:06X} && windowsText[{i}].literal == 0x{b:06X} '
             f'&& windowsText[{i}].use == TextUse::{use} && windowsText[{i}].stockLength == {n} '
             f'&& strings[{i}].value[1] == windowsText[{i}].eng && strings[{i}].value[2] == windowsText[{i}].zh '
             f'&& strings[{i}].value[3] == windowsText[{i}].kor && strings[{i}].value[4] == windowsText[{i}].rus '
             f'&& strings[{i}].value[5] == windowsText[{i}].fra && strings[{i}].value[6] == windowsText[{i}].spa);')
    emit('// Metadata for the installer. 052140 appends to the existing string, 003F50 assigns.')
    emit('struct CountedSite { unsigned index; DWORD operand, callRva, targetRva; };')
    emit('inline constexpr CountedSite countedSites[] = {')
    for row in counted:
        emit('    {{{index}, 0x{operand:06X}, 0x{call:06X}, 0x{target:06X}}},'.format(**row))
    emit('};')
    emit('static_assert(std::size(countedSites)==26);')
    emit('struct MenuItem { unsigned id; const char *symbol, *action, *mode; };')
    emit('inline constexpr MenuItem items[] = {')
    for key, v in spec["items"].items():
        emit(f'    {{{v["id"]}, "{key}", "{v["action"]}", "{v["mode"]}"}},')
    emit('};')
    first_index = {}
    for i, row in enumerate(labels):
        first_index.setdefault(row[0], i)
    for key, a in spec["stock_references"].items():
        idx = first_index[int(a, 16)]
        emit(f'inline constexpr unsigned {key}Id = {idx};')
    emit('struct Album { unsigned id, first, count; bool video; };')
    emit('struct Chapter { unsigned id, album; const wchar_t* path; };')
    emit('inline constexpr Album albums[] = {')
    records = []
    for disc, (key, entries) in enumerate(chapters(spec)):
        video = "true" if key == "DRAMA_RADIO" else "false"
        emit(f'    {{{spec["items"][key]["id"]}, {len(records)}, {len(entries)}, {video}}},')
        for symbol, path in entries:
            records.append(f'    {{{spec["items"][symbol]["id"]}, {disc}, L"{path}"}},')
    emit('};')
    emit('inline constexpr Chapter chapters[] = {')
    lines.extend(records)
    emit('};')
    emit('static_assert(std::size(albums)==3 && std::size(chapters)==21);')
    for group, entries in aliases.items():
        for i, (key, ident) in enumerate(entries):
            field = f'k{group}Aliases[{i}]'
            emit(f'static_assert({field}.id == {ident} && std::string_view({field}.original) == {json.dumps(key)});')
    emit('inline constexpr MenuAliases aliases[7][3] = {')
    for lang in LOCALES:
        emit('    {' + ', '.join(f'aliasesFor(AppLang::{lang.title()}, MenuContext::{group})'
                                 for group in aliases) + '},')
    emit('};')
    emit(f'inline constexpr unsigned count = {MENU_COUNT};')
    emit('inline constexpr SpritePlacement sprites[7][count] = {')
    for lang in LOCALES:
        rows = tables[lang]
        emit('    { // ' + lang)
        for r in rows:
            emit('        {' + ', '.join(map(str, r.get("placement", []))) + '}, // ' + str(r["id"]))
        emit('    },')
    emit('};')
    runs = {(i, row["id"]): row["origins"] for i, lang in enumerate(LOCALES)
            for row in tables[lang] if "origins" in row}
    for (i, ident), origins in runs.items():
        emit(f'inline constexpr uint16_t x_{i}_{ident}[] = {{{", ".join(map(str, origins))}}};')
    emit('inline constexpr auto glyphRuns = [] {')
    emit('    std::array<std::array<GlyphRun, count>, 7> runs{};')
    for i, ident in runs:
        emit(f'    runs[{i}][{ident}] = {{x_{i}_{ident}, std::size(x_{i}_{ident})}};')
    emit('    return runs;')
    emit('}();')
    emit('inline void bind(MenuCatalog& catalog, AppLang lang, void* page) {')
    emit('    auto& locale = catalog.languages[int(lang)];')
    emit('    locale.pages.assign(1, page);')
    emit('    const auto& entries = sprites[int(lang)];')
    emit('    locale.sprites.assign(std::begin(entries), std::end(entries));')
    emit('    locale.runs = glyphRuns[int(lang)].data();')
    emit('}')
    emit('// Pass custom page displays through this function when constructing/rebuilding each locale.')
    emit('inline const char* display(AppLang, unsigned id) {')
    emit('    if (id >= count) return nullptr;')
    emit('    return menuTokens[id].data();')
    emit('}')
    for key, row in spec["items"].items():
        emit(f'inline constexpr unsigned {key}Id = {row["id"]};')
    emit('} // namespace i18n::base_ui')
    return "\n".join(lines) + "\n"


def inputs(steam):
    for file, expected in PACKS.items():
        require(digest(steam / file) == expected, f"stock mismatch: {file}")
    spec = specification(staged=True)
    return spec, FilePac(steam / "0004.p"), read_operands(steam)


def build(steam):
    spec, pack, (labels, aliases, texts, counted) = inputs(steam)
    gt = game_text(pack)
    stock = FilePac(steam / "0003.p")
    letters = stock_font(steam, pack, stock)
    faces = {path: font_face(path) for path in dict.fromkeys((JP_FACE, *SPRITE_FACES.values()))}
    manifest = dict(stock=PACKS, counted_sites=counted, game_text=len(gt["zh"]), labels=len(labels), strings=len(texts),
                    excluded_font_loops=["065572", "119715"], vs_command=blank_routes(steam, stock),
                    integration=dict(bind="i18n::base_ui::bind(catalog, lang, page)",
                                     display="Rebuild extensions via i18n::base_ui::display(lang, id) on locale changes.",
                                     stock_language_operands=[f"{a:06X}" for a in FIXED]),
                    aliases={g: len(v) for g, v in aliases.items()}, locales={})
    tables = {}
    for lang in LOCALES:
        root = OUT / lang / "base"
        (root / "information").mkdir(parents=True, exist_ok=True)
        ini = menu_ini(pack, spec, lang)
        (root / INI).write_bytes(ini)
        (root / OPTION_INI).write_bytes(option_ini(pack, spec, lang))
        rows = tables[lang] = routes(lang, spec, labels, aliases)
        page = atlas(lang, rows, faces, letters)
        stem = f"menu_atlas_{lang}"
        page.save(root / (stem + ".png"))
        page.save(root / (stem + ".dds"), format="DDS")
        write(root / (stem + ".json"), dict(locale=lang, size=page.size, aliases=aliases, rows=rows))
        sprite_count = 0
        unique_cells = set()
        max_advance = 0
        native_custom_ids = []
        for idx, r in enumerate(rows):
            if r["sprite"]:
                sprite_count += 1
                placement = r["placement"]
                unique_cells.add(tuple(placement))
                if placement[-1] > max_advance:
                    max_advance = placement[-1]
            elif idx >= 293:
                native_custom_ids.append(r["id"])
        info = dict(codec=CODECS[lang], keys=len(parse_ini(ini.decode(CODECS[lang]))["Information"]),
                    sprites=sprite_count, cells=len(unique_cells), size=page.size,
                    native_custom_ids=native_custom_ids,
                    max_advance=max_advance,
                    files={k: digest(root/k) for k in (INI, OPTION_INI, stem + ".dds", stem + ".png", stem + ".json")})
        manifest["locales"][lang] = info
        print(lang, info["keys"], "keys,", info["sprites"], "sprites,", info["cells"], "cells", page.size)
    inc = OUT / "trilang_tables.inc"
    inc.write_bytes(header(spec, labels, aliases, texts, counted, gt, tables).encode("ascii"))
    manifest["header_sha256"] = digest(inc)
    write(OUT / "base_ui_manifest.json", manifest)
    print(OUT)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--steam", type=Path, default=STEAM)
    build(parser.parse_args().steam)
