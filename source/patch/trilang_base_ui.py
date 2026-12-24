"""Build the three base menu overlays and an i18n-compatible C++ catalog, offline."""
from __future__ import annotations

import argparse
import ast
import configparser
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re

import capstone
import pefile
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

from asset_io import DATA, MOD, STOCK_EXE, digest, read_unique_json as read
from catalog import LOCALES, MODES, require
from filepac import FilePac
from latin_text import narrow_latin
from textures import MENU_FACE, MENU_FACE_NAME, MENU_LINE_HEIGHT, MENU_TEXTURE_SCALE
from ui_labels import LABELS, GBK_STRINGS, SETTINGS_VALUES, BINDING_ACTIONS, TRAINING_VALUES

STEAM = Path(r"G:\SteamLibrary\steamapps\common\MELTY BLOOD Actress Again Current Code")
WORK = MOD / ".build/work"
OUT = WORK / "base_ui"
SPEC = MOD / "source/content/common/base/trilang_menu_spec.json"
HEADERS = MOD / "source/runtime/i18n"
CODECS = dict(jpn="cp932", eng="cp932", zh="gbk")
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


def write(path, obj):
    path.write_text(json.dumps(obj, ensure_ascii=False, indent=2) + "\n", "utf8")


def parse_ini(text):
    ini = configparser.ConfigParser(interpolation=None, strict=True, delimiters=("=",), comment_prefixes=(";", "#", "//"))
    ini.optionxform = str
    ini.read_string(text)
    return ini


def specification():
    spec = read(SPEC)
    require(int(spec["stock_references"]["SELECT_LANGUAGE"], 16) == LANGUAGE_ROW
            and spec["language_row"] == dict(jpn="SELECT LANGUAGE", eng="SELECT LANGUAGE", zh="选择语言"),
            "language row")
    items = spec["items"]
    require(sorted(v["id"] for v in items.values()) == [138, 161, *range(293, 325)], "menu IDs")
    require(items["SIMPLIFIED_CHINESE"]["id"] == 138 and items["BORDERLESS"]["id"] == 161, "option IDs")
    require(len({v["action"] for v in items.values()}) == len(items), "duplicate actions")
    for key, row in items.items():
        require(row["mode"] in MODES and re.fullmatch("[A-Z0-9_]+", key)
                and re.fullmatch("[A-Z0-9_]+", row["action"]), key)
        for field in (["labels", "hints"] if row["id"] >= 293 else ["labels"]):
            require(set(row[field]) == set(LOCALES), key)
            for lang, value in row[field].items():
                require(value and value.isprintable() and "=" not in value, (key, value))
                if row["id"] != 138:
                    require(value.encode(CODECS[lang]).decode(CODECS[lang]) == value, key)
                    require(lang != "eng" or value.isascii(), key)
                else:
                    require(value == "简体中文", key)
    # The catalog owns the final wording. Reject stale imports instead of appending overlays.
    boss = read(WORK / "boss_rush/boss_rush_menu.json")
    require(boss["action"] == "ARCADE_BOSS_RUSH", "boss action")
    b = items[boss["action"]]
    rows = {k: v for k, v in items.items() if v["mode"] == "drama"}
    for lang in LOCALES:
        require(boss[lang] == {"label": b["labels"][lang], "hint": b["hints"][lang]}, "boss drift")
        drama = read(WORK / f"drama_v2/{lang}/drama/drama_menu.json")
        require(drama["hints"] == {v["action"]: v["hints"][lang] for v in rows.values()}, "drama hints")
        # The short parent label is a deliberate UI override of the disc library title.
        require({k: v for k, v in drama["labels"].items() if k != "STORY_DRAMA"} ==
                {k: v["labels"][lang] for k, v in rows.items() if k != "STORY_DRAMA"}, "drama labels")
    return spec


def menu_ini(pack, items, lang):
    src = "jpn" if lang == "zh" else lang
    raw = pack.read(f"information/{src}/gamemenuinfo.ini").decode("cp932")
    base = parse_ini(raw)["Information"]
    hints = {v["action"]: v["hints"][lang] for v in items.values() if "hints" in v}
    require(base.keys() & hints.keys() == {"ARCADE_MODE"}, "stock/action collision")
    if lang == "zh":
        zh = read(DATA / "menu_zh.json")["gamemenuinfo.ini"]
        require(base.keys() <= zh.keys() <= (base.keys() | hints.keys()), "Chinese menu coverage")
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
        raw = re.sub(r"(?m)^((\w+) *= *)([^\r\n]*)", translate, raw)
    require(parse_ini(raw)["Information"]["ARCADE_MODE"] == hints.pop("ARCADE_MODE"), "AACC stock hint")
    return (raw.rstrip("\r\n") + "\r\n\r\n" +
            "".join(f"{k} = {v}\r\n" for k, v in hints.items())).encode(CODECS[lang])


def game_text(pack):
    src = parse_ini(pack.read("gametext.ini").decode("cp932"))
    jp, en = src["Japanese"], src["English"]
    zh = read(DATA / "gametext_zh.json")
    require(len(jp) == len(zh) == 134 and list(jp) == list(en), "GameText stock order")
    rows = []
    for key in jp:
        name = key.removeprefix("GAMETEXT_")
        value = narrow_latin(zh[name])
        if name == "STARTUP_ERROR4":
            value = value.replace("。继续运行", r"。\n继续运行")
        require(CONTROL.findall(jp[key]) == CONTROL.findall(en[key]) == CONTROL.findall(value), key)
        rows.append((name, value.encode("gbk")))
    return rows


def counted_sites(img, texts):
    """Keep append and assign distinct even when the argument layout is identical."""
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    calls = []
    for index, (a, _, use, *_) in enumerate(texts):
        if use != "Counted":
            continue
        pc = a + 4
        for _ in range(16):
            ins = next(decoder.disasm(img[pc:pc+15], pc, count=1))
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


def read_operands(steam):
    """Cross-check the Appendix B sites against the relocated PE and the source dictionaries."""
    with pefile.PE(str(steam / "MBAA.exe"), fast_load=True) as pe:
        pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY["IMAGE_DIRECTORY_ENTRY_BASERELOC"]])
        relocs = {e.rva for b in pe.DIRECTORY_ENTRY_BASERELOC for e in b.entries if e.type == 3}
        img = pe.get_memory_mapped_image()
        base = pe.OPTIONAL_HEADER.ImageBase
    menu = (HEADERS / "menu.h").read_text("utf8")
    labels = [(int(a, 16), int(b, 16), s) for a, b, s in
              re.findall(r'\{0x(\w+), 0x(\w+), "([^"]+)"\}', menu)]
    sites = []
    for line in (HEADERS / "windows_text.h").read_text("utf8").splitlines():
        if line.strip().startswith("{0x") and "TextUse::" in line:
            fields = re.sub(r"TextUse::(\w+)", r"'\1'", line.strip()[1:-2])
            sites.append(ast.literal_eval("(" + fields + ")"))
    require(len(labels) == 138 and len(sites) == 60 and sites == sorted(sites), "runtime counts/order")
    require({a + base for a, _, _ in labels} == LABELS.keys(), "L coverage")
    fonts = {0x065572, 0x119715}
    require({a + base for a, *_ in sites} == GBK_STRINGS.keys() - {a + base for a in fonts}, "S coverage")

    def literal(a, b, table):
        require(a in relocs and int.from_bytes(img[a:a+4], "little") == b + base
                == table[a + base][0], f"operand {a:06X}")
        return img[b:img.index(b"\0", b)]
    for a, b, s in labels:
        require(img[a-1] == 0x68 and literal(a, b, LABELS) == s.encode("ascii") == FIXED.get(a, s).encode(), s)
    for a in fonts:
        require(img[a-2:a] == b"\x8a\x81" and literal(a, 0x185B08, GBK_STRINGS).decode("cp932")
                == "ＭＳ ゴシック", "font loop")
    texts = []
    for a, b, use, n, eng, zh in sites:
        jp = literal(a, b, GBK_STRINGS)
        cn = GBK_STRINGS[a + base][1].encode("gbk")
        require(zh.encode("latin1") == cn and eng.isascii() and eng and n <= 255, hex(a))
        require(CONTROL.findall(jp.decode("cp932")) == CONTROL.findall(eng) ==
                CONTROL.findall(cn.decode("gbk")), hex(a))
        if use in ("Counted", "Title"):
            require(len(jp) == n and img[a-3:a] == bytes([0x6a, n, 0x68]), hex(a))
        texts.append((a, b, use, n, jp, eng.encode(), cn))
    aliases = {}
    next_id = 139
    for name, table in GROUPS.items():
        group = menu.split(f"k{name}Aliases[] = {{", 1)[1].split("};", 1)[0]
        aliases[name] = [(k, int(i)) for k, i in re.findall(r'\{"([^"]+)", (\d+)\}', group)]
        require(aliases[name] == [(k, next_id+i) for i, k in enumerate(sorted(table))], name)
        next_id += len(table)
    require(next_id == 293 and ("BORDERLESS", 161) in aliases["Settings"], "alias IDs")
    return labels, aliases, texts, counted_sites(img, texts)


def routes(lang, spec, labels, aliases):
    rows = []
    def add(i, key, label, sprite):
        require(i == len(rows) and i < 1000, (i, key))
        rows.append(dict(id=i, token=f"\x1f{i:03}", key=key, label=label, sprite=sprite))
    for i, (a, _, stock) in enumerate(labels):
        sprite = lang == "zh" and a not in FIXED
        value = narrow_latin(LABELS[a+0x400000][1]) if sprite else stock
        if a == LANGUAGE_ROW:
            require(stock == "SELECT LANGUAGE", "unexpected language operand")
            value = spec["language_row"][lang]
        add(i, f"L_{a:06X}", value, sprite)
    items = spec["items"]
    add(138, "SIMPLIFIED_CHINESE", items["SIMPLIFIED_CHINESE"]["labels"][lang], True)
    for group, entries in aliases.items():
        for original, i in entries:
            value = GROUPS[group][original] if lang == "zh" else original
            if i == 161:
                value = items["BORDERLESS"]["labels"][lang]
            add(i, group + ":" + original, value, lang == "zh" or i == 161)
    for k, v in sorted(items.items(), key=lambda pair: pair[1]["id"]):
        if v["id"] >= 293:
            add(v["id"], k, v["labels"][lang], True)
    return rows


def font_face(path):
    with TTFont(path, fontNumber=0) as face:
        chars = set(face.getBestCmap())
    return ImageFont.truetype(str(path), 18 * 8), chars


def glyph(text, face):
    font, chars = face
    require(all(ord(c) in chars for c in text), f"missing glyph: {text}")
    left, top, right, bottom = font.getbbox(text)
    w = (right - left + 7) // 8 + 4
    mask = Image.new("L", (w * 8, MENU_LINE_HEIGHT * 8))
    ImageDraw.Draw(mask).text((16-left, (mask.height-bottom-top)//2), text, font=font, fill=255)
    x, y, r, b = mask.getbbox()
    require(min(x, y, mask.width-r, mask.height-b) >= 8, f"glyph clipping: {text}")
    # v1 DLL 0443FE-04443A: width is the padded label width at size 16.
    # Height independently follows the host row (14 in Options, 16 on Main).
    # Keep all source texels even on long titles. Only constrain the drawn width.
    advance = min(320, w)
    size = (w*MENU_TEXTURE_SCALE, MENU_LINE_HEIGHT*MENU_TEXTURE_SCALE)
    alpha = mask.resize(size, Image.Resampling.LANCZOS)
    # Reserve the outside texels against bilinear bleed (only Lanczos ringing is permitted).
    require(max(alpha.crop(box).getextrema()[1] for box in
                [(0, 0, size[0], 1), (0, size[1]-1, *size), (0, 0, 1, size[1]), (size[0]-1, 0, *size)])
            <= 5, text)
    ImageDraw.Draw(alpha).rectangle((0, 0, size[0]-1, size[1]-1), outline=0)
    return alpha, advance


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
    return letters


def pair_step(left, right, letters):
    # Measure facing edges on the same scanline, including the slant. Keep
    # native advances on already tight pairs and the stock MODE in NETWORK MODE.
    pair = left + right
    if pair in ("MO", "OD", "DE"):
        return 14
    target = 3 if pair.isupper() and pair.isalpha() else 2
    a, b = letters[left], letters[right]
    step = 0
    for threshold, gap in ((1, 1), (128, target)):
        for y in range(16):
            last = max((x for x in range(16) if a.getpixel((x, y)) >= threshold), default=-1)
            first = next((x for x in range(16) if b.getpixel((x, y)) >= threshold), 16)
            if last >= 0 and first < 16:
                step = max(step, last+1 + gap - first)
    # Punctuation can have no common scanlines with its neighbor.
    return min(14, max(step, a.getbbox()[2] - b.getbbox()[0] - 1))


def stock_positions(text, letters):
    positions = []
    cursor = 0
    for word in text.split():
        if positions:
            # Keep the native 8px word break, trimming excess side bearings
            # only for narrow letters at the boundary.
            prev, x = positions[-1]
            cursor = x + 8 + min(14, letters[prev].getbbox()[2] + 2 - letters[word[0]].getbbox()[0])
        for index, c in enumerate(word):
            if index:
                cursor += pair_step(word[index-1], c, letters)
            positions.append((c, cursor))
    return positions


def stock_label(text, letters):
    """Compose the full mask for mixed-script runs and width-limited titles."""
    positions = stock_positions(text, letters)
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
    font, chars = face
    font = font.font_variant(size=130)
    _, top, _, bottom = font.getbbox("本編")
    parts = []
    # Keep Japanese chapter counters (第10話, 第1回) together.
    for run in re.findall(r"[!-~]+|(?:[^\x00-\x7f]|[0-9])+| +", text):
        if run.isspace():
            parts.append(Image.new("L", (18, 48)))
        elif run.isascii():
            mask = stock_label(run, letters)
            parts.append(mask.resize((mask.width*3, 48), Image.Resampling.BILINEAR))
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
    if lang == "zh" or row["id"] == 138:
        alpha, advance = glyph(label, faces[MENU_FACE])
        color = 255
    elif label.isascii():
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
            alpha = stock_label(label, letters)
            advance = 320
        color = 254  # DBGFNT02 nontransparent texels are FE FE FE.
    else:
        alpha = japanese_label(label, faces[JP_FACE], letters)
        advance = min(320, alpha.width//3)
        color = 254
    tile = Image.new("RGBA", alpha.size, (color,)*3)
    tile.putalpha(alpha)
    return tile, advance, origins


def atlas(lang, rows, faces, letters):
    width = 2048
    x = y = 2
    cells = {}
    for row in rows:
        if not row["sprite"]:
            continue
        label = row["label"]
        if label not in cells:
            tile, advance, origins = menu_sprite(lang, row, faces, letters)
            require(tile.width + 4 <= width, f"label exceeds atlas: {label}")
            if x + tile.width + 2 > width:
                x, y = 2, y + MENU_LINE_HEIGHT*MENU_TEXTURE_SCALE + 2
            cells[label] = (tile, [0, x, y, *tile.size, 0, advance], origins)
            x += tile.width + 2
        row["placement"] = cells[label][1]
        if cells[label][2]:
            row["origins"] = cells[label][2]
    height = 1 << (y + MENU_LINE_HEIGHT*MENU_TEXTURE_SCALE + 1).bit_length()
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
                pixel_hashes.add(sha256(im.convert("RGBA").tobytes()).hexdigest())
            require(Path(name).stem not in stock_stems,
                    "unexpected stock card " + name)
            actor = mappings["CharaNo_0" + name[6:8]]["Name"]
            pairs.append(dict(sources=paths, actor=actor, sha256=sha256(a).hexdigest(),
                              target="common/base/grp/vsdemo_aa/vs_command/blank.dds"))
    require(len(pixel_hashes) == 1, "variants have different decoded pixels")
    return dict(pairs=pairs, decoded_rgba_sha256=pixel_hashes.pop(), size=[512, 80], alpha=[0, 0], stock_matches=0, locales=LOCALES,
                canonical_source=pairs[0]["sources"][0],
                policy="Alias both variants and all locales to one transparent placeholder. "
                       "Restored MBAC enemies have no corresponding stock card. Preserve the blank explicitly.")


def chapters(spec):
    items = spec["items"]
    for album in spec["albums"]:
        keys = sorted(k for k in items if k.startswith(album + "_"))
        require(keys == [f"{album}_{n+1:02}" for n in range(len(keys))], album)
        folder = album.removeprefix("DRAMA_").lower()
        for lang in LOCALES:
            path = WORK / f"drama_v2/{lang}/drama/chapters/{folder}"
            require(sorted(p.stem for p in path.glob("*.json")) == [k[-2:] for k in keys], path)
        yield album, [(key, f"{folder}/{key[-2:]}") for key in keys]


def literal(data):
    return '"' + "".join(f"\\x{b:02X}" for b in data) + '"'


def header(spec, labels, aliases, texts, counted, gt, tables):
    lines = ['#pragma once', '#include "i18n/menu.h"', '#include "i18n/gametext.h"',
             '#include "i18n/windows_text.h"', 'namespace i18n::base_ui {',
             'static_assert(int(AppLang::Jpn)==0 && int(AppLang::Eng)==1 && int(AppLang::Zh)==2);',
             'inline constexpr auto& labels = kLabels;',
             'inline constexpr auto& gameText = zhGameText;',
             'inline constexpr auto& windowsText = textSites;']
    emit = lines.append
    for i, (a, b, s) in enumerate(labels):
        emit(f'static_assert(labels[{i}].operand == 0x{a:06X} && labels[{i}].literal == 0x{b:06X} '
             f'&& std::string_view(labels[{i}].stock) == {json.dumps(s)});')
    for i, (name, value) in enumerate(gt):
        emit(f'static_assert(gameText[{i}] == {literal(value)}); // {name}')
    emit('struct TextRow { std::string_view value[3]; };')
    emit('inline constexpr TextRow strings[] = {')
    for a, b, use, n, jp, en, zh in texts:
        emit(f'    {{{{{literal(jp)}, {literal(en)}, {literal(zh)}}}}},')
    emit('};')
    for i, (a, b, use, n, *_) in enumerate(texts):
        emit(f'static_assert(windowsText[{i}].operand == 0x{a:06X} && windowsText[{i}].literal == 0x{b:06X} '
             f'&& windowsText[{i}].use == TextUse::{use} && windowsText[{i}].stockLength == {n} '
             f'&& strings[{i}].value[1] == windowsText[{i}].eng && strings[{i}].value[2] == windowsText[{i}].zh);')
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
    emit('inline constexpr MenuAliases aliases[3][3] = {')
    for lang in LOCALES:
        emit('    {' + ', '.join(f'aliasesFor(AppLang::{lang.title()}, MenuContext::{group})'
                                 for group in aliases) + '},')
    emit('};')
    emit('inline constexpr unsigned count = 325;')
    emit('inline constexpr SpritePlacement sprites[3][count] = {')
    for lang, rows in tables.items():
        emit('    { // ' + lang)
        for r in rows:
            emit('        {' + ', '.join(map(str, r.get("placement", []))) + '}, // ' + str(r["id"]))
        emit('    },')
    emit('};')
    runs = {(i, row["id"]): row["origins"] for i, rows in enumerate(tables.values())
            for row in rows if "origins" in row}
    for (i, ident), origins in runs.items():
        emit(f'inline constexpr uint16_t x_{i}_{ident}[] = {{{", ".join(map(str, origins))}}};')
    emit('inline constexpr auto glyphRuns = [] {')
    emit('    std::array<std::array<GlyphRun, count>, 3> runs{};')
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
    return specification(), FilePac(steam / "0004.p"), read_operands(steam)


def build(steam):
    spec, pack, (labels, aliases, texts, counted) = inputs(steam)
    gt = game_text(pack)
    stock = FilePac(steam / "0003.p")
    letters = stock_font(steam, pack, stock)
    faces = {path: font_face(path) for path in (JP_FACE, MENU_FACE)}
    manifest = dict(stock=PACKS, counted_sites=counted, game_text=len(gt), labels=len(labels), strings=len(texts),
                    excluded_font_loops=["065572", "119715"], vs_command=blank_routes(steam, stock),
                    integration=dict(bind="i18n::base_ui::bind(catalog, lang, page)",
                                     display="Rebuild extensions via i18n::base_ui::display(lang, id) on locale changes.",
                                     stock_language_operands=[f"{a:06X}" for a in FIXED]),
                    aliases={g: len(v) for g, v in aliases.items()}, locales={})
    tables = {}
    for lang in LOCALES:
        root = OUT / lang / "base"
        (root / "information").mkdir(parents=True, exist_ok=True)
        ini = menu_ini(pack, spec["items"], lang)
        (root / INI).write_bytes(ini)
        rows = tables[lang] = routes(lang, spec, labels, aliases)
        page = atlas(lang, rows, faces, letters)
        stem = f"menu_atlas_{lang}"
        page.save(root / (stem + ".png"))
        write(root / (stem + ".json"), dict(locale=lang, size=page.size, aliases=aliases, rows=rows))
        info = dict(codec=CODECS[lang], keys=len(parse_ini(ini.decode(CODECS[lang]))["Information"]),
                    sprites=sum(r["sprite"] for r in rows), cells=len({tuple(r["placement"]) for r in rows
                                                                       if r["sprite"]}), size=page.size,
                    native_custom_ids=[r["id"] for r in rows[293:] if not r["sprite"]],
                    max_advance=max(r["placement"][-1] for r in rows if r["sprite"]),
                    files={k: digest(root/k) for k in (INI, stem + ".png", stem + ".json")})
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

