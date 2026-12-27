"""Build Korean and Russian bitmap fonts, menus and stock UI overrides offline.

Run with python -B. Only main() writes files, under the fixed work directory.
build_kor_fonts returns a filename -> bytes mapping with .codes, .latin_runs
and .encode(text). build_rus_font returns bytes. render_menu_atlas returns an
RGBA page and fills the input rows' placement fields as in trilang_base_ui.

Optional base_ui.json, moves.json and eboss.json can live in each locale's
source/content/<lang>/base, or be passed as --base-ui/--moves/--eboss with a
{lang} placeholder or a top-level kor/rus object. The stock JP extraction's
keys are accepted, with _zh replaced by _kor, _rus or omitted. Only text is
imported. Sprite geometry always comes from the corresponding native slot.
"""
from __future__ import annotations

import argparse
from collections import Counter
from functools import lru_cache
from hashlib import sha256
from io import BytesIO
import json
from math import ceil
import os
from pathlib import Path
import re
import struct
import sys
import unicodedata

import cv2
import numpy as np
import pefile
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT / ".build/work/i18n_5lang_art/base_fonts_ui"
PATCH = ROOT / "source/patch"
if str(PATCH) not in sys.path:
    sys.path.insert(0, str(PATCH))

from asset_io import DATA, STOCK_EXE, default_game_dir, digest, read_unique_json, require
from command_textures import open_bmp, save_bmp
from filepac import FilePac
from font_cn import (BITMAPS, MISSING, TABLE_WORDS, UNIFIED_PUNCT, BitmapFont,
                     available_carriers, english_layout, index, pack_pixels)
from latin_text import small_run
from textures import MENU_FACE, MENU_LINE_HEIGHT, MENU_TEXTURE_SCALE, encoded, opening
import trilang_base_ui as menu
from ui_textures import NEXT_NAME_SPLIT, SELECT_IDS, STAGE_SELECT_ROWS, next_name_overhang, save_stock_dds

FONTS = Path(os.getenv("WINDIR", "C:/Windows")) / "Fonts"
K_REG, K_BOLD = FONTS / "malgun.ttf", FONTS / "malgunbd.ttf"
R_REG, R_BOLD = FONTS / "segoeui.ttf", FONTS / "segoeuib.ttf"
BOLD = {"kor": K_BOLD, "rus": R_BOLD}
REGULAR = {"kor": K_REG, "rus": R_REG}
SLOTS = {"kor": 0, "rus": 1}
NATIVE = {"kor": "jpn", "rus": "eng"}
STOCK = {
    "MBAA.exe": STOCK_EXE,
    "0003.p": "848fc09e2a5839f2a37256e025ade49161c564b59b0f5e013d6e841623fcb31e",
    "0004.p": "39b3df9df78689b638642f10e9981a12624079869fc89a463a6549ae41b972ce",
    "0007.p": "f37f47a23deaf29146397b4c27002c2fded5b1a57786d475f41aa3f13cd09d5c",
}
LANCZOS = Image.Resampling.LANCZOS
NAMES = ("font.fnt", "fontl.fnt", "fonts.fnt")
EX = struct.pack("<16sII", b"FNT MAKE EX", 1, 24)
MARKERS = "①②③④⑤■"
CYR = "АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ"
CYR += CYR.lower()
RUS_PUNCT = "«»—…№“”’–„‘−×~"
RUS_CODES = {c: b"\x84\x92" if c == "Ы" else c.encode("cp932") for c in CYR}
RUS_CODES.update({c: bytes((0xF1, 0x40+i)) for i, c in enumerate(RUS_PUNCT)})
# 0050DC00 expands ASCII through 0058B018 before 0050D520 does its first-match
# search at 00572EA0. Use FA56 for apostrophe to hit the 5px English glyph.
ASCII_WORDS = (0x8140, 0x8149, 0x8168, 0x8194, 0x8190, 0x8193, 0x8195, 0x8166,
               0x8169, 0x816A, 0x8196, 0x817B, 0x8143, 0x815D, 0x8144, 0x815E,
               *range(0x824F, 0x8259), 0x8146, 0x8147, 0x8183, 0x8181, 0x8184,
               0x8148, 0x8197, *range(0x8260, 0x827A), 0x816D, 0x818F, 0x816E,
               0x814F, 0x8151, 0x8165, *range(0x8281, 0x829B), 0x816F, 0x8162,
               0x8170, 0x8197)
REMAP_WORDS = (*ASCII_WORDS[:7], 0xFA56, *ASCII_WORDS[8:], 0x8197, 0x8140)
REMAP = {v: 0xF040 + REMAP_WORDS.index(v) for v in REMAP_WORDS}


def check_native(game):
    for name, expected in STOCK.items():
        require(digest(game / name) == expected, f"Unsupported stock version of {name}")
    with pefile.PE(str(game / "MBAA.exe"), fast_load=True) as pe:
        require(pe.OPTIONAL_HEADER.ImageBase == 0x400000, "PE base")
        def read(va, fmt):
            return struct.unpack(fmt, pe.get_data(va - 0x400000, struct.calcsize(fmt)))
        require(read(0x58B058, "<95H") == ASCII_WORDS and read(0x572EA0, "<97H") == REMAP_WORDS,
                "Stock word conversion changed")
        require(read(0x58CF4C, "<f")[0] == np.float32(.85) and
                read(0x58CF38, "<f")[0] == np.float32(.8), "Native text scale")
        # Check the exact lookup, remap, MD/XM multiply and WIN truncate instructions.
        for va, data in ((0x50DC67, "e8b4f8ffff"), (0x50DC6F, "8d8e007f00000fb7c1"),
                         (0x50DC7A, "8a0418"), (0x50D554, "0540f00000"),
                         (0x514FB4, "f30f59054ccf5800"), (0x4DCEA0, "f30f590538cf5800f30f2cf8")):
            b = bytes.fromhex(data)
            require(pe.get_data(va-0x400000, len(b)) == b, f"Native font code {va:X}")
        return {lang: [read(addr+8*i, "<4h") for i in (*range(7), *range(9, 16), *range(19, 30))]
                for lang, addr in (("kor", 0x588248), ("rus", 0x588148))}


@lru_cache(maxsize=16)
def cmap(path):
    with TTFont(path, fontNumber=0) as tt:
        return frozenset(tt.getBestCmap())


@lru_cache(maxsize=64)
def face(path, px):
    return ImageFont.truetype(str(path), px)


def raw_mask(text, path, px, stroke=0):
    """Return the complete high-resolution ink and its offset from the baseline."""
    require(text.strip() and all(ord(c) in cmap(path) for c in text),
            f"Missing glyph in {path.name} for {text!r}")
    f = face(path, px)
    left, top, right, bottom = f.getbbox(text, anchor="ls", stroke_width=stroke)
    im = Image.new("L", (right-left+8, bottom-top+8))
    ImageDraw.Draw(im).text((4-left, 4-top), text, anchor="ls", font=f, fill=255, stroke_width=stroke)
    box = im.getbbox()
    require(box and min(*box[:2], im.width-box[2], im.height-box[3]) > 0, f"Ink cut at source {text!r}")
    return im.crop(box), top+box[1]-4


def safe(code):
    return (len(code) == 2 and (0x81 <= code[0] <= 0x9F or 0xE0 <= code[0] <= 0xFC)
            and 0x40 <= code[1] <= 0xFC and code[1] not in (0x5C, 0x7F, 0x3C, 0x3E))


def check_font(raw, size, extended=False):
    """Parse both layout variants and check every table word before returning a view."""
    n, w, h, group, shades = struct.unpack_from("<3H2B", raw)
    fmt = (24, 24, 2, 4) if size == 24 else (8, 8, 8, 0)
    require((w, h, group, shades) == fmt and w % group == 0 and 0 < n < MISSING, "FNT header")
    end = BITMAPS + n * (w // group) * h
    require(BITMAPS == 65030 and len(raw) == end + (24 + TABLE_WORDS if extended else 0), "FNT size")
    f = BitmapFont(raw[:end])
    used = [g for g in f.table if g != MISSING]
    require(len(f.table) == 32511 and set(used) == set(range(n)) and
            f.stride == (288 if size == 24 else 8), "FNT index or stride")
    if extended:
        count, table, adv = english_layout(raw)
        require(count == n and list(table) == f.table and raw[end:end+24] == EX and
                len(adv) == TABLE_WORDS and max(adv) <= w, "FNT MAKE EX layout")
        f.advance = adv
    return f


def read_glyph(f, slot):
    gid = f.table[slot]
    require(gid != MISSING and gid < f.count, f"Missing FNT slot {slot:04x}")
    p = BITMAPS + gid*f.stride
    b = f.raw[p:p+f.stride]
    if f.group == 8:
        return Image.frombytes("1", (8, 8), b).convert("L")
    q = np.frombuffer(b, np.uint8)
    return Image.fromarray(np.stack((q >> 4, q & 15), axis=1).reshape(f.height, f.width)*17)


def serialize(f, tiles, replacements=None, advance=None):
    table = f.table.copy()
    pixels = bytearray(f.raw[BITMAPS:])
    for slot, tile in (replacements or {}).items():
        i = table[slot] * f.stride
        require(i < len(pixels) and len(tile) == f.stride, "Invalid replacement")
        pixels[i:i+f.stride] = tile
    for gid, (code, tile) in enumerate(tiles.items(), f.count):
        slot = index(code)
        require(safe(code) and table[slot] == MISSING and len(tile) == f.stride, f"Bad carrier {code.hex()}")
        table[slot] = gid
        pixels.extend(tile)
    raw = (struct.pack("<H", f.count+len(tiles)) + f.raw[2:8] +
           struct.pack(f"<{TABLE_WORDS}H", *table) + pixels)
    if advance is not None:
        raw += EX + bytes(advance)
    ready = check_font(raw, f.height, advance is not None)
    for code, tile in tiles.items():
        start = BITMAPS + ready.table[index(code)]*f.stride
        require(raw[start:start+ready.stride] == tile, code.hex())
    return raw


def encode_rus_bitmap(text):
    """Encode visible text as two-byte words. Preserve native break and speaker controls."""
    result = bytearray()
    for c in unicodedata.normalize("NFC", text):
        if c in "\r\n":
            result.extend(c.encode("ascii"))
            continue
        if c in MARKERS + "∂♥":
            code = b"\x81\xdd" if c == "♥" else c.encode("cp932")
        else:
            c = {"　": " ", "\u00a0": " ", "‑": "-", "‐": "-"}.get(c, c)
            if "！" <= c <= "～":
                c = chr(ord(c)-0xFEE0)
            if c in RUS_CODES:
                code = RUS_CODES[c]
            elif " " <= c <= "~":
                code = REMAP_WORDS[ord(c)-32].to_bytes(2, "big")
            else:
                raise ValueError(f"Unsupported bitmap-rus U+{ord(c):04X} {c!r}")
        require(safe(code), f"Unsafe bitmap-rus word {code.hex()}")
        result.extend(code)
    return bytes(result)


def rus_slot(code):
    v = int.from_bytes(code, "big")
    if len(code) == 1:
        v = ASCII_WORDS[v-32]
    return (REMAP.get(v, v) + 0x7F00) & 0xFFFF


def rus_tile(c):
    # The stock H occupies rows 4..20, x-height starts at 9. Apply a single
    # face scale to both cases, compressing only the part below the baseline.
    path, size = R_REG, 180
    glyph, top = raw_mask(c, path, size, 1)
    sy = 16 / (-face(path, size).getbbox("H", anchor="ls")[1])
    sx = .945 * sy
    w = min(22, max(1, round(glyph.width*sx)))
    y = max(1, round(21 + sy*top))
    bottom = min(23, round(21 + sy*(top+glyph.height)))
    body = min(glyph.height, -top)
    scaled = Image.new("L", (24, 24))
    natural = round(face(path, size).getlength(c)*sx)
    advance = min(24, max(w+2, natural))
    x = (advance-w)//2
    if body < glyph.height and bottom > 21:
        scaled.paste(glyph.crop((0, 0, glyph.width, body)).resize((w, 21-y), LANCZOS), (x, y))
        scaled.paste(glyph.crop((0, body, glyph.width, glyph.height)).resize((w, bottom-21), LANCZOS), (x, 21))
    else:
        scaled.paste(glyph.resize((w, max(1, bottom-y)), LANCZOS), (x, y))
    return pack_pixels(scaled.tobytes(), 2), advance


def build_rus_font(stock_0004_pac):
    stock = stock_0004_pac.read("fontl_eng.fnt")
    f = check_font(stock, 24, True)
    require(f.count == 768 and len(CYR) == 66 and len(set(RUS_CODES.values())) == len(RUS_CODES), "EN stock")
    advance = bytearray(f.advance)
    tiles = {}
    for c, code in RUS_CODES.items():
        slot = rus_slot(code)
        require(safe(code) and slot == index(code) and not advance[slot] and f.table[slot] == MISSING,
                f"Carrier conflict {c}")
        tiles[code], advance[slot] = rus_tile(c)
    raw = serialize(f, tiles, advance=advance)
    r = check_font(raw, 24, True)
    require(r.table[index(b"\x84\x5c")] == MISSING and encode_rus_bitmap("Ы") == b"\x84\x92",
            "Unsafe uppercase Yery")
    for code in RUS_CODES.values():
        slot = rus_slot(code)
        box = read_glyph(r, slot).getbbox()
        require(box and min(*box[:2], r.advance[slot]-box[2], 24-box[3]) >= 1, code.hex())
    for i, gid in enumerate(f.table):
        if gid != MISSING:
            require(r.table[i] == gid and r.advance[i] == f.advance[i], "Changed stock advance")
    require(raw[BITMAPS:len(f.raw)] == f.raw[BITMAPS:], "Stock bitmaps changed")
    for c in map(chr, range(32, 127)):
        slot = rus_slot(encode_rus_bitmap(c))
        require(r.table[slot] != MISSING and r.advance[slot], f"Missing ASCII {c!r}")
    return raw


def rus_steps(f, text, mode):
    """Yield (slot, left, right) for each scaled native quad, relative to the line origin."""
    require(mode in ("MD", "XM", "WIN") and text, mode)
    raw = encode_rus_bitmap(text)
    require(not any(c in text for c in "■\r\n") and not any(c in text[1:] for c in MARKERS), text)
    total = 0
    for p in range(2 if text[:1] in MARKERS else 0, len(raw), 2):
        slot = rus_slot(raw[p:p+2])
        step = f.advance[slot]
        require(step and f.table[slot] < f.count, "No advance")
        if mode == "WIN":
            x = total
            total += step*4//5
            yield slot, x, total
        else:
            x = ceil(float(np.float32(total)*np.float32(.85)))
            total += step
            yield slot, x, x + ceil(float(np.float32(step)*np.float32(.85)))


def normalize_korean(text):
    # One spelling per encoded word. The script's U+2202 is the heart event.
    return unicodedata.normalize("NFC", text).translate(
        {ord("　"): " ", 160: " ", ord("♥"): "∂", **{i: chr(i-0xFEE0) for i in range(0xFF01, 0xFF5F)}})


class KoreanFonts(dict):
    def __init__(self, files, codes, runs, free, unified):
        super().__init__(files)
        self.codes, self.latin_runs = codes, runs
        self.remaining, self.unified = free, unified

    def encode(self, text):
        text = normalize_korean(text)
        out = bytearray()
        runs = sorted(self.latin_runs, key=lambda s: (-len(s), s))
        p = 0
        while p < len(text):
            c = text[p]
            run = next((s for s in runs if text.startswith(s, p)), None) if c.isascii() else None
            if run:
                out.extend(self.latin_runs[run])
                p += len(run)
                continue
            if c in "\r\n":
                out.extend(c.encode("ascii"))
            else:
                require(c in self.codes and safe(self.codes[c]), f"Unassigned bitmap-kor {c!r}")
                out.extend(self.codes[c])
            p += 1
        return bytes(out)


def stock_code(c):
    if c in "'\"`~":
        return chr(ord(c) + 0xFEE0).encode("cp932")
    if c == "♥":
        return b"\x81\xdd"
    if " " <= c <= "~":
        return ASCII_WORDS[ord(c)-32].to_bytes(2, "big")
    return c.encode("cp932", errors="ignore")


def korean_advance(c):
    """Screen pen in 24px units. Keep in sync with hook.cpp's korProportionalAdvance."""
    if c in "∂①②③④⑤":
        return 24
    if c in " ,.:;‘’'":
        return 9
    if c in '!()[]“”"·・':
        return 12
    if c in "?-/~":
        return 14
    if c in "1Iiljtfr":
        return 11
    if c in "WMwm%":
        return 18
    return 15 if c.isascii() and c.isalnum() else 22


def korean_design(c, *, small=False):
    # Match Malgun's baseline in all three files. Symbols absent from the
    # Korean face retain the stock outlines unless explicitly requested.
    alias = {"・": "·", "‐": "-", "−": "−", "≦": "≤", "≧": "≥", "ー": "―"}
    c = alias.get(c, c)
    if "！" <= c <= "～":
        c = chr(ord(c)-0xFEE0)
    dest = Image.new("L", (192, 192))
    if c == " ":
        return dest
    path = K_REG if ord(c) in cmap(K_REG) else K_BOLD
    if ord(c) not in cmap(path):
        path = MENU_FACE
    im, top = raw_mask(c, path, 192, 1)
    # Canvas in eighths of a pixel. Fit the full contour (including Hangul
    # finals and Latin descenders) before filtering, never crop an accent.
    scale = min(174/im.width, 174/im.height, .945)
    w, h = max(1, round(im.width*scale)), max(1, round(im.height*scale))
    y = (192-h)//2 if c in "·—…―～~−" else max(9, min(183-h, round(160+top*scale)))
    if c == "―":
        # Malgun shares a contour for the em dash and horizontal bar.
        # Lower the dialogue bar slightly so they differ at both FNT sizes.
        y += 8
    # Preserve the baseline and stem height when fitting wide Latin capitals.
    # The next glyph starts at least two pixels after the current ink.
    advance = korean_advance(c)
    if not small:
        w = min(w, (advance-2)*8)
    x = 16 if not small and advance < 22 and (c.isascii() or c in "‘’“”·") else (192-w)//2
    dest.paste(im.resize((w, h), Image.Resampling.BICUBIC), (x, y))
    return dest


def small_hangul(c, used):
    """Resolve threshold collisions by re-hinting the original contour only."""
    for size in (29, 30, 28, 31, 27):
        font = face(K_REG, size)
        left, top, right, bottom = font.getbbox(c)
        for adjust in (0, 1, -1):
            x, y = (32-left-right)//2 + adjust, (32-top-bottom)//2
            im = Image.new("L", (36, 36))
            ImageDraw.Draw(im).text((x+2, y+2), c, font=font, fill=255)
            bounds = im.getbbox()
            if not bounds or min(*bounds[:2], 36-bounds[2], 36-bounds[3]) < 2:
                continue
            arr = np.asarray(im.crop((2, 2, 34, 34)).resize((8, 8), Image.Resampling.BOX))
            for value in (72, 78, 66, 84, 60, 88, 56):
                bits = np.packbits(arr >= value).tobytes()
                if bits not in used and sum(b.bit_count() for b in bits) >= 9:
                    used.add(bits)
                    return bits
    raise ValueError(f"No distinct small Malgun outline for {c!r}")


# Six ink rows in an 8x8 cell, MSB first. The stock 0004.p small font
# leaves '_' empty, aliases both quotes and gives '^' and the grave accent
# identical rows. Hint the printable set together at the stock cap height.
ASCII_8X8 = {
    "!": "101010100010", '"': "282800000000", "#": "287e28287e28",
    "$": "103c50381478", "%": "626408102646", "&": "304830544a34",
    "'": "101020000000", "(": "081020201008", ")": "201008081020",
    "*": "001054385410", "+": "1010107e1010", ",": "000000001020",
    "-": "000000380000", ".": "000000000010", "/": "020408102040",
    "0": "38444c546438", "1": "103010101038", "2": "38440810207c",
    "3": "780418044438", "4": "081828487c08", "5": "7c4078044438",
    "6": "182078444438", "7": "7c0408102020", "8": "384438444438",
    "9": "3844443c0830", ":": "001000000010", ";": "001000001020",
    "<": "040830300804", "=": "00007c007c00", ">": "402018182040",
    "?": "384408100010", "@": "3c425a5e403c",
    "A": "3844447c4444", "B": "784478444478", "C": "384440404438",
    "D": "704844444870", "E": "7c407840407c", "F": "7c4078404040",
    "G": "3844404c443c", "H": "44447c444444", "I": "381010101038",
    "J": "1c0808084830", "K": "444870504844", "L": "40404040407c",
    "M": "42665a424242", "N": "446454544c44", "O": "384444444438",
    "P": "784444784040", "Q": "384444544834", "R": "784444784844",
    "S": "3c4038040478", "T": "7e1010101010", "U": "444444444438",
    "V": "444444442810", "W": "4242425a6642", "X": "442810102844",
    "Y": "442810101010", "Z": "7c040810207c",
    "[": "382020202038", "\\": "402010080402", "]": "380808080838",
    "^": "102844000000", "_": "00000000007e", "`": "201000000000",
    "a": "0038043c443c", "b": "404078444478", "c": "00003c40403c",
    "d": "04043c44443c", "e": "0038447c403c", "f": "182078202020",
    "g": "003c44443c78", "h": "404078444444", "i": "100030101038",
    "j": "080018080830", "k": "404048704844", "l": "301010101018",
    "m": "006854545454", "n": "000078444444", "o": "000038444438",
    "p": "007844447840", "q": "003c44443c04", "r": "000058644040",
    "s": "003c40380478", "t": "002078202018", "u": "00004444443c",
    "v": "000044442810", "w": "000044545428", "x": "004428102844",
    "y": "0044443c0438", "z": "007c0810207c",
    "{": "182040202018", "|": "101010101010", "}": "300804080830",
    "~": "0000324c0000",
}


def korean_tiles(c, used):
    if c == " ":
        return bytes(24*24//2), bytes(8)
    large = korean_design(c).resize((24, 24), Image.Resampling.BOX)
    large = large.point(lambda p: p if p >= 9 else 0)
    if "가" <= c <= "힣":
        return pack_pixels(large.tobytes(), 2), small_hangul(c, used)
    if c.isascii():
        return pack_pixels(large.tobytes(), 2), bytes.fromhex("00" + ASCII_8X8[c] + "00")
    # Use local contrast for the remaining symbols.
    tiny = np.asarray(korean_design(c, small=True).resize((8, 8), Image.Resampling.BOX), dtype=np.float32)
    local = cv2.blur(tiny, (3, 3))
    bits = np.packbits(tiny >= np.clip(local*.5 + 49, 72, 116)).tobytes()
    if not any(bits):
        bits = np.packbits(tiny >= tiny.max()*.75).tobytes()
    # Hand-hint punctuation at 1bpp. Thresholding can merge the ellipsis,
    # erase a comma's tail or collapse both directional quotes into one.
    mark = {
        "…": "0000005400000000", "‥": "0000002400000000", "·": "0000001000000000",
        "—": "0000007e00000000", "―": "000000007e000000",
        "‘": "0810100000000000", "’": "1010200000000000",
        "“": "1224240000000000", "”": "2424480000000000",
    }.get(c)
    if mark:
        bits = bytes.fromhex(mark)
    require(large.getbbox() and any(bits), f"Empty Korean glyph {c}")
    return pack_pixels(large.tobytes(), 2), bits


def latin_strip(run, count, small):
    if small and re.fullmatch(r"[A-Za-z0-9.+/ %_&@#:'-]+", run):
        strip = small_run(run, count*8)
    else:
        mask, top = raw_mask(run, K_BOLD, 168)
        scale = min(1, (count*192-16)/mask.width, 170/mask.height)
        w, h = round(mask.width*scale), round(mask.height*scale)
        strip = Image.new("L", (count*192, 192))
        x = (strip.width-w)//2
        strip.paste(mask.resize((w, h), Image.Resampling.BICUBIC), (x, max(9, min(183-h, round(160+scale*top)))))
        side = 8 if small else 24
        strip = strip.resize((side*count, side), Image.Resampling.BOX)
    return [pack_pixels(strip.crop((i*strip.height, 0, (i+1)*strip.height, strip.height)).tobytes(),
                        8 if small else 2) for i in range(count)]


def build_kor_fonts(stock_0004_pac, chars_needed, latin_runs=None):
    """Refresh native artwork in place and allocate new codes only in shared empty slots.

    latin_runs may be an iterable of ASCII strings or a mapping to fixed hex
    carrier strings (for rebuilding already-encoded scripts).
    """
    src = {name: check_font(stock_0004_pac.read(name), 8 if name == "fonts.fnt" else 24)
           for name in NAMES}
    free = list(available_carriers(src.values()))
    require(len(free) == len(set(free)) == 3538 and all(safe(code) for code in free),
            "Unexpected stock carrier intersection")
    if isinstance(chars_needed, str):
        chars_needed = [chars_needed]
    needed = {c for text in chars_needed for c in normalize_korean(text) if c not in "\r\n\t"}
    # F040 has a 12px step in the renderer, even in a subset proof.
    needed.update(MARKERS + "∂·")
    needed.update(map(chr, range(32, 127)))
    codes, extra = {}, []
    for c in sorted(needed, key=lambda c: (c != "·", c)):
        code = stock_code(c)
        if safe(code) and all(f.table[index(code)] != MISSING for f in src.values()):
            codes[c] = code
        else:
            extra.append(c)
    chosen = {}
    reserved = set()
    runs = latin_runs or {}
    if isinstance(runs, str):
        runs = [runs]
    for run in sorted(set(runs)):
        require(run.isascii() and run.isprintable() and run.strip(), f"Invalid Latin run {run!r}")
        if isinstance(runs, dict) and runs[run]:
            raw = runs[run]
            if isinstance(raw, str):
                raw = bytes.fromhex(raw)
            require(isinstance(raw, bytes) and raw and not len(raw)%2, f"Invalid run codes {run!r}")
            for p in range(0, len(raw), 2):
                code = raw[p:p+2]
                require(code in free and code not in reserved, f"Reserved Latin carrier {code.hex()}")
                reserved.add(code)
            chosen[run] = raw
    remaining = [code for code in free if code not in reserved]
    new = {run: max(1, ceil((face(K_BOLD, 168).getlength(run)+16)/192))
           for run in sorted(set(runs)-chosen.keys())}
    count = len(extra) + sum(new.values())
    require(count <= len(remaining), f"bitmap-kor needs {count+len(reserved)} carriers, only {len(free)} free")
    it = iter(remaining)
    for c in extra:
        codes[c] = next(it)
    require(codes["·"] == b"\xf0\x40", "Korean middle dot carrier drift")
    for run, size in new.items():
        chosen[run] = b"".join(next(it) for _ in range(size))

    replace = {}
    for c in sorted(UNIFIED_PUNCT | {chr(i) for i in range(0xFF01, 0xFF5F)}):
        code = stock_code(c)
        if len(code) == 2 and all(f.table[index(code)] != MISSING for f in src.values()):
            if ord(c) in cmap(K_BOLD) or c in "・ー‐≦≧":
                replace[index(code)] = c
    for c in "、。…“”‘’・─" + "".join(map(chr, range(32, 127))):
        code = stock_code(c)
        if all(f.table[index(code)] != MISSING for f in src.values()):
            replace[index(code)] = c
    used = set()
    pairs = {c: korean_tiles(c, used) for c in sorted(set(extra) | set(replace.values()))}
    syllables = [c for c in extra if "가" <= c <= "힣"]
    ascii_tiles = {pairs[chr(i)][1] for i in range(33, 127)}
    require(len(ascii_tiles) == 94 and all(any(tile) and not any(row & 0x81 for row in tile)
                                          for tile in ascii_tiles), "Invalid small ASCII glyphs")
    for size in (0, 1):
        require(len({pairs[c][size] for c in syllables}) == len(syllables), "Korean glyph collision")
    result = {}
    for name, f in src.items():
        tiny = int(f.group == 8)
        replacements = {slot: pairs[c][tiny] for slot, c in replace.items()}
        added = {codes[c]: pairs[c][tiny] for c in extra}
        for run, raw in sorted(chosen.items()):
            for i, bmp in enumerate(latin_strip(run, len(raw)//2, tiny)):
                added[raw[2*i:2*i+2]] = bmp
        result[name] = serialize(f, added, replacements)
        built = check_font(result[name], f.height)
        require(all(built.table[index(code)] < built.count for code in codes.values()), "Korean coverage")
        require(all(g == MISSING or g == built.table[i] for i, g in enumerate(f.table)), "Stock table changed")
    return KoreanFonts(result, codes, chosen, len(remaining)-count, len(replace))


def pick(value, lang, default=None):
    if isinstance(value, dict):
        value = next((value[k] for k in (lang, "label", "text", "translation", "name") if k in value), None)
        if isinstance(value, dict):
            value = value.get(lang)
    if value is None:
        return default
    require(isinstance(value, str) and value.strip(), f"Invalid {lang} copy {value!r}")
    return unicodedata.normalize("NFC", value)


def menu_rows(lang, glossary, ui):
    """Use the release routes, including the two natively drawn language labels."""
    jp = read_unique_json(ROOT / "source/content/jpn/base/base_ui_jp.json")
    spec = read_unique_json(menu.SPEC)
    labels = [(int(row["operand"], 16), None, row["stock"]) for row in jp["klabels"]]
    aliases = {}
    next_id = 139
    for group, field in menu.ALIAS_FIELDS.items():
        aliases[group] = [(key, next_id+i) for i, key in enumerate(sorted(jp[field]))]
        next_id += len(aliases[group])
    require(next_id == 293 and ("BORDERLESS", 161) in aliases["Settings"], "Alias order")
    return menu.routes(lang, spec, labels, aliases), aliases


def render_menu_atlas(lang, rows):
    require(lang in SLOTS, lang)
    # All routed sprites here use localized faces. IDs 66/67 stay in the stock font.
    faces = {path: menu.font_face(path) for path in menu.SPRITE_FACES.values()}
    return menu.atlas(lang, rows, faces, {})


# Map titles follow the Japanese plates. Long names have independent short
# forms for the old 512px select atlas, whose smallest cell is just 45px.
STAGE_IDS = (0, *range(1, 11), 12, 13, *range(16, 33), *range(34, 57), 57, 58, 59, 99)
STAGE_TEXT = {
    "kor": (
        "무작위 선택|고층 건물 · 슈라인|토오노 저택 홀 · 밤|토오노 저택 홀 · 이변|그림자극의 악몽|토오노 저택 정문|슈라인 최상층 · 창월|슈라인 최상층 · 주월|그림자 없는 공원|토오노가 지하 왕국|사각의 교차로|"
        "식후의 한때|천년성 브륜스터드|한여름의 눈|별밤의 교차로|마법사의 밤|여름에 내리는 눈|시작의 언덕|주여, 이끌어 구원하소서|토오노가 비밀 생산 공장|기묘하고 으스스한 고양이 왕국|토오노 저택 정원|"
        "토오노 저택 나선 서고|광왕의 숲|폐기 공간|불야의 활기|미신의 흔적|오니와 사당|사라진 왕국의 시|조지 영화촌의 참극|종말 극장|맹신의 앙금|주님은 하늘에 계시니|하늘을 밝히는 항구|"
        "자정의 해후|자정의 해후|역나선 암흑 항동|흐드러진 벚꽃|텅 빈 거리|거인의 동굴|거인의 동굴|동틀 녘의 고요|새로운 여명|달빛|한낮의 교차로|토오노가 지하 왕국|개방|불타오르는 고양이 숲|"
        "하늘을 밝히는 항구|잠시 머무는 우리 집|어떤 결말|살인고찰 / 외전|봉납전 64층|G의 식탁 (1)|G의 식탁 (2)|별의 내해|???"),
    "rus": (
        "Случайный выбор|Небоскрёб «Шрайн»|Холл особняка Тоно — ночь|Холл особняка Тоно — аномалия|Кошмар театра теней|Ворота особняка Тоно|Вершина «Шрайна» — лазурная луна|Вершина «Шрайна» — алая луна|Парк без теней|Подземное царство Тоно|Слепой перекрёсток|"
        "Отдых после обеда|Тысячелетний замок Брюнстад|Снег в разгар лета|Перекрёсток под звёздами|Ночь ведьм|Летний снег|Холм начал|Господи, направь и спаси|Тайная фабрика семьи Тоно|Жуткое и странное царство кошек|Сад особняка Тоно|"
        "Винтовая библиотека Тоно|Лес безумного короля|Заброшенное место|Бессонная суета|Следы суеверий|Они и святилище|Песнь о погибшем царстве|Трагедия в киногородке Джорджа|Театр конца света|Осадок слепой веры|Господь на небесах|Порт, озаряющий небо|"
        "Полуночная встреча|Полуночная встреча|Тёмный ход обратной спирали|Вишни в полном цвету|Пустынные улицы|Пещера гиганта|Пещера гиганта|Тишина на рассвете|Новая заря|Лунный свет|Перекрёсток в полдень|Подземное царство Тоно|Освобождение|Пылающий кошачий лес|"
        "Порт, озаряющий небо|Дом на миг|Одна из развязок|Исследование убийства / Вне цикла|64-й этаж храма подношений|Стол G (1)|Стол G (2)|Внутреннее море звезды|???"),
}
SHORT_STAGE = {
    "kor": {0: "무작위", 1: "고층 슈라인", 2: "저택 홀 · 밤", 3: "저택 홀 · 이변", 4: "그림자 악몽",
            5: "저택 정문", 6: "슈라인 · 창월", 7: "슈라인 · 주월", 8: "무영 공원", 9: "지하 왕국",
            10: "사각지대", 17: "별밤의 길", 19: "여름눈", 21: "주여, 구하소서", 22: "비밀 생산 공장",
            23: "기묘한 고양이 왕국", 24: "저택 정원", 25: "나선 서고", 27: "폐공간", 30: "작은 사당",
            32: "영화촌의 참극", 35: "맹신의 앙금", 36: "하늘의 주님", 37: "빛의 항구", 40: "암흑 항동",
            41: "만개한 벚꽃", 45: "새벽의 고요", 46: "새 여명", 48: "한낮의 길", 49: "지하 왕국",
            51: "불타는 고양이 숲", 52: "빛의 항구", 53: "잠깐의 내 집", 54: "한 결말", 58: "G의 식탁"},
    "rus": {1: "Святилище", 2: "Зал Тоно (ночь)", 3: "Зал Тоно (аномалия)", 4: "Кошмар теней",
            5: "Ворота Тоно", 6: "Синяя Луна", 7: "Алая луна", 8: "Без теней", 9: "Подземелье Тоно",
            10: "Переулок", 12: "После обеда", 13: "Брюнстад", 16: "Летний снег", 17: "Под звёздами",
            20: "Холм", 21: "Господи, спаси", 22: "Тайный завод Тоно", 23: "Царство кошек", 24: "Сад Тоно",
            25: "Архив", 26: "Лес безумца", 27: "Пустошь", 28: "Без сна", 29: "Суеверия",
            30: "Демон и святилище", 31: "Забытый край", 32: "Кинодеревня", 34: "Театр Конца", 35: "Слепая вера",
            36: "Господь на небесах", 37: "Порт", 38: "Полночь", 39: "Полночь", 40: "Спираль",
            41: "Вихрь сакуры", 42: "Безлюдье", 43: "Подземелье Великана", 44: "Подземелье Великана", 45: "Рассвет",
            48: "Перекрёсток", 49: "Подземелье Тоно", 50: "Высвобождение", 51: "Горящий лес", 52: "Порт",
            53: "Мимолётный дом", 54: "Некий финал", 55: "Об убийстве", 56: "64-й ярус", 58: "Трапеза G"},
}
EN_STAGE_ROWS = (
    ((1, 2, 3), (118, 332)), ((4, 5, 6), (168, 367)), ((7, 8, 9, 10), (66, 180, 355)),
    ((12, 13, 16, 17), (96, 196, 326)), ((18, 19, 20), (188, 394)), ((21, 22, 23), (199, 364)),
    ((24, 25, 26, 27), (202, 288, 424)), ((28, 29, 30), (181, 318)), ((31, 32, 34), (132, 287)),
    ((35, 36, 37), (180, 386)), ((38, 39, 40, 41, 42), (91, 185, 308, 424)),
    ((43, 44, 45), (202, 412)), ((46, 47, 48), (112, 258)), ((49, 50, 51), (172, 294)),
    ((52, 53, 54), (73, 288)), ((55, 56, 58), (170, 326)),
)


def locale_copy(lang, glossary, ui, moves, eboss):
    names = {int(i): row[lang] for i, row in glossary["characters"].items() if i.isdecimal()}
    stages = dict(zip(STAGE_IDS, STAGE_TEXT[lang].split("|"), strict=True))
    short = SHORT_STAGE[lang].copy()
    for source in (glossary, {"character_names": eboss.get("names", {})}, eboss, moves, ui):
        for key, target in (("characters", names), ("character_names", names),
                            ("stages", stages), ("stage_names", stages), ("short_stages", short)):
            entries = source.get(key, {})
            if isinstance(entries, dict):
                for i, row in entries.items():
                    if str(i).isdecimal():
                        value = pick(row, lang)
                        if value:
                            target[int(i)] = value
    lore = {k: v[lang] for k, v in glossary["lore_terms"].items() if lang in v}
    for key, src_key in (("crescent_moon", "crescent_moon_style"),
                         ("full_moon", "full_moon_style"),
                         ("half_moon", "half_moon_style"),
                         ("eclipse_moon", "eclipse_style")):
        short_row = glossary["lore_terms"].get(src_key, {}).get("short", {})
        if isinstance(short_row, dict) and isinstance(short_row.get(lang), str):
            lore[key] = short_row[lang]
    stages[13] = lore.get("millennium_castle", stages[13]) if not any(
        "13" in d.get(key, {}) for d in (ui, glossary, eboss) for key in ("stages", "stage_names")) else stages[13]
    for key in ("eclipse_description", "boss_description"):
        if key in eboss:
            ui["boss_description"] = eboss[key]
            break
    if "style_descriptions" in eboss and "style_descriptions" not in ui:
        ui["style_descriptions"] = eboss["style_descriptions"]
    return names, stages, short, lore


def lines_from(source, key, lang, defaults, *, grouped=False):
    """Allow either the extracted row arrays or flat localized strings."""
    obj = next((source[k] for k in (key, key+"_"+lang, key+"_zh") if k in source), None)
    if obj is None:
        return defaults
    out = []
    if isinstance(obj, dict):
        obj = [obj.get(str(i), obj.get(v, v)) for i, v in enumerate(defaults)]
    for row in obj:
        if grouped and isinstance(row, list):
            if len(row) == 3 and isinstance(row[0], int) and isinstance(row[2], list):
                row = row[2]
            elif len(row) == 2 and isinstance(row[0], list):
                row = [row[1]]
            out.extend(pick(v, lang) for v in row)
        else:
            out.append(pick(row, lang))
    require(len(defaults) == len(out) and all(out), f"Invalid {lang} {key} text count")
    return out


def label_sprite(lang, text, dims, height, edge, slant, ink, border, bold):
    """Fit the uncut mask, then expand its outline inside a guarded canvas."""
    if lang == "rus" and text == "Блок" and dims == (20, 16):
        # The stock English guard UV has just 20 exclusive pixels. Hint
        # the four letters by hand at 1:1 to preserve each counter.
        pattern = ("####............",
                   "#...............",
                   "#...............",
                   "#.....##..#..#.#",
                   "###...##.#.#.#.#",
                   "#..#.#.#.#.#.##.",
                   "#..#.#.#.#.#.#.#",
                   "#..#.#.#.#.#.#.#",
                   "###..#.#..#..#.#")
        fill = np.zeros((16, 20), dtype=np.uint8)
        fill[3:12, 2:18] = np.array([list(row) for row in pattern]) == "#"
        outline = cv2.dilate(fill, cv2.getStructuringElement(cv2.MORPH_CROSS, (3, 3)))
        rgb = np.where(fill[:, :, None] != 0, ink, border).astype(np.uint8)
        return Image.fromarray(np.dstack((rgb, np.where(fill, 255, outline*156).astype(np.uint8))))
    sw, sh = dims
    radius = round(edge*6)
    pad = max(2, ceil(radius/6)+1)
    maxw, maxh = sw-2*pad, sh-2*pad
    require(min(maxw, maxh) > 1, f"Cell too small {text}")
    mask, _ = raw_mask(text, (BOLD if bold else REGULAR)[lang], 124, 0 if bold else 1)
    if slant:
        margin = ceil(mask.height * slant) + 2
        mask = mask.transform((mask.width+margin+2, mask.height), Image.Transform.AFFINE,
                              (1, slant, -margin, 0, 1, 0), Image.Resampling.BICUBIC)
        mask = mask.crop(mask.getbbox())
    height = min(height, maxh)
    natural = height * mask.width / mask.height
    if natural > maxw*1.20:
        height = max(8, round(height * max(.76, (maxw*1.20/natural)**.54)))
        height = min(height, maxh)
    w = min(maxw, max(1, round(mask.width * height / mask.height)))
    size = (w+2*pad, height+2*pad)
    canvas = Image.new("L", (size[0]*6, size[1]*6))
    canvas.paste(mask.resize((w*6, height*6), Image.Resampling.BICUBIC), (pad*6, pad*6))
    dilated = canvas
    if radius:
        kernel = cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (radius*2+1,)*2)
        dilated = Image.fromarray(cv2.dilate(np.asarray(canvas), kernel))
    # Area coverage has no sidelobes for BC2/BC3 to amplify into detached ink.
    alpha = np.array(dilated.resize(size, Image.Resampling.BOX))
    peak = max(alpha[0].max(), alpha[-1].max(), alpha[:, 0].max(), alpha[:, -1].max())
    require(peak == 0, f"Stroke clipped {text!r} ({peak})")
    fill = np.asarray(canvas.resize(size, Image.Resampling.BOX)).astype(np.float32)
    mix = np.minimum(1., fill/np.maximum(alpha, 1))[:, :, None]
    rgb = np.rint(np.array(border) + mix*(np.array(ink)-border)).astype(np.uint8)
    rgb[alpha == 0] = border
    require(alpha.max() >= 96, f"Faint label {text}")
    return Image.fromarray(np.dstack((rgb, alpha)))


def preserve_tag_frames(stock, data, original, desired, allowed):
    """Protect the 1px DXT5 nameplate frames even inside partially edited blocks.

    The original colour endpoints can express every existing border texel.
    Read their palette with the same decoder, keep protected selectors and
    quantize interior texels against that palette. Each boundary block has
    one stock alpha on its frame (254 or 255), used as its high endpoint.
    """
    original_blocks = np.frombuffer(stock[128:], "u1").reshape(-1, 16)
    blocks = np.frombuffer(data[128:], "u1").reshape(-1, 16).copy()
    probe = original_blocks.copy()
    probe[:, 12:] = 0xE4  # colours 0, 1, 2 and 3 in each scanline
    colours = np.asarray(opening(stock[:128]+probe.tobytes()))[:, :, :3].astype("i4")
    for y in range(0, allowed.shape[0], 4):
        for x in range(0, allowed.shape[1], 4):
            mask = allowed[y:y+4, x:x+4]
            if mask.all() or not mask.any():
                continue
            bi = (y//4)*(allowed.shape[1]//4) + x//4
            frame = original[y:y+4, x:x+4, 3][~mask]
            high = int(frame[0])
            require(high in (254, 255) and np.all(frame == high), "Unexpected name frame")
            levels = np.array([high, 0]+[high*(7-k)//7 for k in range(1, 7)])
            palette = colours[y, x:x+4]
            tile = desired[y:y+4, x:x+4].astype("i4").reshape(16, 4)
            alpha = np.abs(tile[:, 3, None]-levels).argmin(axis=1)
            rgb = np.square(tile[:, None, :3]-palette).sum(axis=2).argmin(axis=1)
            old_selectors = int.from_bytes(original_blocks[bi, 12:].tobytes(), "little")
            for i in range(16):
                if not mask.flat[i]:
                    rgb[i] = (old_selectors >> (2*i)) & 3
            blocks[bi, :2] = (high, 0)
            blocks[bi, 2:8] = np.frombuffer(sum(int(a) << (3*i) for i, a in enumerate(alpha)).to_bytes(6, "little"), "u1")
            blocks[bi, 8:12] = original_blocks[bi, 8:12]
            blocks[bi, 12:] = np.frombuffer(sum(int(v) << (2*i) for i, v in enumerate(rgb)).to_bytes(4, "little"), "u1")
    return stock[:128]+blocks.tobytes()


class Sprite:
    """Record changed regions for each source and verify decoded texture bytes."""
    def __init__(self, pack, key, lang):
        self.lang, self.key = lang, key
        self.raw = pack.read(key)
        self.bmp = self.raw.startswith(b"BM")
        self.dds = self.raw.startswith(b"DDS ")
        if self.bmp:
            self.original, self.offset = open_bmp(self.raw, *struct.unpack_from("<ii", self.raw, 18), "RGBA")
        else:
            self.original = opening(self.raw)
        self.image = self.original.copy()
        self.regions = []
        self.allowed = np.zeros((self.image.height, self.image.width), bool)

    def region(self, box):
        l, t, r, b = box
        require(0 <= l < r <= self.image.width and 0 <= t < b <= self.image.height, f"{self.key} {box}")
        self.allowed[t:b, l:r] = True

    def clear(self, box, color=(0, 0, 0)):
        self.region(box)
        self.image.paste((*color, 0), box)

    def label(self, box, text, height=18, edge=1.25, slant=.15, align="center",
              border=(0, 0, 0), ink=(255, 255, 255), bold=True):
        self.clear(box, border)
        l, t, r, b = box
        tile = label_sprite(self.lang, text, (r-l, b-t), height, edge, slant, ink, border, bold)
        x = {"left": l, "right": r-tile.width, "center": (l+r-tile.width)//2}[align]
        y = (t+b-tile.height)//2
        require(x >= l and x+tile.width <= r and y >= t and y+tile.height <= b, f"Clipped {text!r}")
        self.image.paste(tile, (x, y))
        self.regions.append((box, text))

    def finish(self):
        before, after = np.asarray(self.original), np.asarray(self.image)
        require(np.array_equal(before[~self.allowed], after[~self.allowed]), self.key)
        if self.bmp:
            data = save_bmp(self.raw, self.offset, self.image)
            result, _ = open_bmp(data, *self.image.size, "RGBA")
            require(data[:self.offset] == self.raw[:self.offset] and len(data) == len(self.raw), self.key)
            fmt = "BGRA32"
        elif self.dds:
            fourcc = self.raw[84:88]
            if fourcc == b"\0"*4:
                require(struct.unpack_from("<5I", self.raw, 88) ==
                        (32, 0xff0000, 0xff00, 0xff, 0xff000000), "DDS channel order")
                data = self.raw[:128] + self.image.tobytes("raw", "BGRA")
                fmt = "DDS_BGRA32"
            else:
                require(fourcc in (b"DXT2", b"DXT3", b"DXT4", b"DXT5"), self.key)
                fmt = fourcc.decode("ascii")
                data = save_stock_dds(self.raw, self.original, self.image)
                if self.key == "grp/fontex00_eng.dds":
                    data = preserve_tag_frames(self.raw, data, before, after, self.allowed)
                # No untouched compressed block may be recompressed.
                blocks = self.allowed.reshape(self.image.height//4, 4, self.image.width//4, 4).any((1, 3)).ravel()
                if fourcc in (b"DXT2", b"DXT3"):
                    # BC2 stores little-endian 4-bit alpha pairs. The Pillow
                    # writer here leaks high bits from one pixel into its
                    # neighbour. Supply exact rounded nibbles on changed blocks.
                    a = after[:, :, 3].astype(np.uint16)
                    nib = ((a+8)//17).reshape(a.shape[0]//4, 4, a.shape[1]//4, 4)
                    nib = nib.transpose(0, 2, 1, 3).reshape(-1, 16)
                    payload = np.frombuffer(data[128:], "u1").reshape(-1, 16).copy()
                    payload[blocks, :8] = (nib[blocks, ::2] | (nib[blocks, 1::2] << 4))
                    data = self.raw[:128] + payload.tobytes()
                for arr in (self.raw, data):
                    require(len(arr) == 128+len(blocks)*16, self.key)
                require(np.array_equal(np.frombuffer(self.raw[128:], "u1").reshape(-1, 16)[~blocks],
                                       np.frombuffer(data[128:], "u1").reshape(-1, 16)[~blocks]), self.key)
            require(data[:128] == self.raw[:128] and len(data) == len(self.raw), self.key)
            result = opening(data)
        else:
            fmt = "PNG"
            mode = "RGB" if self.raw[25] == 2 else "RGBA"
            data = encoded(self.image.convert(mode), "PNG")
            fmt += "_" + mode
            require(data[:26] == self.raw[:26], f"PNG depth or channels {self.key}")
            result = opening(data)
        require(result.size == self.original.size and result.getbbox() and data != self.raw, f"Invalid {self.key}")
        if fmt in ("DXT2", "DXT3"):
            decoded = np.asarray(result)[:, :, 3]
            expected = (after[:, :, 3].astype(np.uint16)+8)//17*17
            require(np.array_equal(decoded[self.allowed], expected[self.allowed]), "BC2 alpha")
        if not fmt.startswith("DXT"):
            require(np.array_equal(after, np.asarray(result)), f"Roundtrip failed {self.key}")
        if self.key.startswith("grp/fontex"):
            require(np.array_equal(before[~self.allowed], np.asarray(result)[~self.allowed]), "FontEx frame drift")
        for box, text in self.regions:
            a = result.getchannel("A").crop(box)
            bounds = a.getbbox()
            require(bounds and min(bounds[0], bounds[1], a.width-bounds[2], a.height-bounds[3]) >= 1,
                    f"Decoded edge {self.key} {box} {text!r}")
            require(a.getextrema()[1] >= 90, f"Alpha lost {self.key} {text}")
        return data, result, dict(format=fmt, size=list(result.size), labels=self.regions,
                                  stock_sha256=sha256(self.raw).hexdigest())


def style_atlas(sprite, lore, ui):
    ko = sprite.lang == "kor"
    # Translated donors can leave ink beyond the original Eclipse UV.
    guards = ((286, 368, 288, 496), (432, 368, 512, 496))
    for guard in guards:
        if sprite.image.crop(guard).getbbox():
            sprite.clear(guard)
    headers = [lore[key+"_moon"] for key in ("full", "crescent", "half", "eclipse")]
    headers = lines_from(ui, "select_style", sprite.lang, headers, grouped=True)
    for i, label in enumerate(headers):
        y = 64+32*(i//2)
        y_end = y+(23 if ko else 32)
        if i%2:
            # The engine samples 112px (384..496), matching stock ink inside [388..492].
            # Clear the full right strip first, then center inside (386..492) to keep
            # >= 4px clearance before x=496 and stay left of the eclipsed-moon icon.
            sprite.clear((384, y, 512, y_end), (0, 0, 243))
            if sprite.image.crop((494, y, 512, y+32)).getbbox():
                sprite.clear((494, y, 512, y+32), (0, 0, 243))
            box = (386, y, 492, y_end)
        else:
            box = (272, y, 384, y_end)
        # Preserve the original small Roman legend on the Japanese plate.
        sprite.label(box, label, 15 if ko else 16, 1.4, border=(0, 0, 243))
    default = (["콤보 중심의", "스피드 타입", "실드 지속 시간 증가", "회피와 리버스 비트 가능",
                "한 방을 중시하는", "파워 타입", "A+B+C 길게 눌러 충전", "실드 카운터 가능",
                "조작이 간편한", "밸런스 타입", "자동 개방과 리버스 비트", "자동 스파크 가능"] if ko else
               ["Упор на комбо", "Высокая скорость", "Щит держится дольше", "Уворот, обратный ритм",
                "Упор на силу", "Мощные удары", "Заряд цепи на A+B+C", "Контратака щитом",
                "Легко освоить", "Баланс сил", "Автоактивация и ритм", "Автовспышка"])
    descriptions = lines_from(ui, "style_descriptions", sprite.lang, default, grouped=True)
    boss = lines_from(ui, "boss_description", sprite.lang,
                      ["보스 전용 스타일", "회피와 실드 유지 가능", "리버스 비트 가능", "매직 서킷 자동 회복"] if ko else
                      ["Стиль босса", "Уворот и долгий щит", "Обратный ритм", "Цепь сама восполняется"])
    for i in range(4):
        for side in range(2):
            x, y = (288, 368+side*64) if i == 3 else (side*144, 192+i*64)
            lines = boss if i == 3 else descriptions[4*i:4*i+4]
            for line, text in enumerate(lines):
                t = y + 16*line
                # The adjacent Eclipse UV needs two clear columns, including the tile gutter.
                right = x + (143 if (x, t) == (144, 368) else 144)
                sprite.label((x, t, right, t+16), text, 12, .66, 0,
                             "right" if side else "left", bold=False)
    static = (["핸디캡", "약", "중", "강", "게이지 없음", "무제한", "스테이지 선택"] if ko else
              ["Фора", "Слабо", "Норма", "Сильно", "Без шкалы", "Без лимита", "Выбор арены"])
    sprite.label((288, 160, 361, 176), static[0], 12, .9, border=(0, 118, 251))
    for y in (176, 192):
        for i, (l, r) in enumerate(((288, 336), (336, 400), (400, 456))):
            sprite.label((l, y, r, y+16), static[i+1], 12, .85,
                         border=(0, 0, 0) if y == 176 else (0, 123, 255),
                         ink=(108, 109, 120) if y == 176 else (255, 255, 255))
    sprite.label((288, 272, 368, 288), static[4], 12, .9, border=(40, 60, 238))
    sprite.label((288, 352, 368, 368), static[5], 12, .9, border=(255, 48, 76))
    sprite.label((368, 272, 480, 296), lore.get("magic_circuit_gauge") or lore["magic_circuit"], 14)
    require(not any(sprite.image.crop(guard).getbbox() for guard in guards), "Eclipse UV bleed")
    require(not np.count_nonzero(np.asarray(sprite.image.crop((494, 64, 512, 128)))[:, :, 3]),
            "Style header UV bleed past x=494")
    sprite.label((0, 384, 160, 410), "— "+static[6]+" —", 16, 1.7, .05, border=(0, 129, 255))


def command_atlas(sprite, rules, page, moves, lore):
    ko = sprite.lang == "kor"
    if page == 0:
        small = lines_from(moves, "small_conditions", sprite.lang,
                           ["명중 시", "잡기 중", "설치 후", "착지 시", "BE 최대 시", "가드 중", "백스텝 중"] if ko else
                           ["Попадание", "При броске", "После установки", "При посадке",
                            "На макс. BE", "При блоке", "При отскоке назад"], grouped=True)
        for i, (x, y, w, h) in enumerate(rules[:7]):
            if not ko and i == 2:
                # 004A58A7 reads [220,352) and [248,372) at the same Y.
                # Only the outer strips are unique. Keep their intersection
                # completely transparent and the stock lower guard row intact.
                guard_x, guard_y, guard_w, _ = rules[5]
                require(guard_y == y and (x, guard_x, x+w, guard_x+guard_w) == (220, 248, 352, 372),
                        "English shared command UV")
                compact = lines_from(moves, "small_conditions_shared", "rus", ["Уст.", "Блок"])
                sprite.clear((x, y, guard_x+guard_w, y+h), (33, 34, 49))
                sprite.label((x, y, guard_x, y+h), compact[0], 10, .5, .06, border=(33, 34, 49))
                sprite.label((x+w, y, guard_x+guard_w, y+h), compact[1], 9, .5, 0, border=(33, 34, 49))
                continue
            if not ko and i == 5:
                y = 48
            sprite.label((x, y, x+w, y+h), small[i], 12, .75, .14, border=(33, 34, 49))
        for i, key in enumerate(("crescent_moon", "full_moon", "half_moon")):
            y = 168 + 24*i
            sprite.label((32, y, 240, y+24), lore[key], 15, 1.6, .16, "right")
        for x, right, label in ((244, 332, "1P"), (336, 428, "2P"), (440, 504, "도움말" if ko else "Справка")):
            sprite.label((x, 168, right, 192), label, 15, 1.45)
        return
    defaults = (["공중 가능", "홀드 가능", "추가 입력", "MC 100% 소모", "MC 150% 소모", "A로 이행", "B로 이행",
                 "공중", "가드 중", "백스텝 중", "근접 시", "공중 근접 시", "MAX 또는", "HEAT 시", "BLOOD HEAT 시",
                 "MAX, HEAT 또는 BLOOD HEAT 시", "BLOOD HEAT 중 지상 EX 실드 성공", "BLOOD HEAT 중 공중 EX 실드 성공",
                 "나이프 근처", "공중 낙법 가능 시"] if ko else
                ["В воздухе", "Удержать", "Доп. ввод", "100% цепи", "150% цепи", "Вариант A", "Вариант B",
                 "В воздухе", "При блоке", "При отскоке", "Вблизи", "Вблизи в воздухе", "MAX или", "HEAT",
                 "В BLOOD HEAT", "В MAX, HEAT или BLOOD HEAT", "Успешный EX-щит на земле в BLOOD HEAT",
                 "Успешный EX-щит в воздухе в BLOOD HEAT", "У ножа", "При выходе в воздухе"])
    badges = lines_from(moves, "badges", sprite.lang, defaults, grouped=True)
    for i, (x, y, w, h) in enumerate(rules[7:14]):
        l, r = x+3, x+w-3
        matte = sprite.original.getpixel((x+1, y+2))[:3]
        sprite.label((l, y+4, r, y+19), badges[i], 11, 0, .12, border=matte)
    # The HEAT suffix is sampled separately in Half Moon. Its shared edge
    # comes from the executable, not the widths of translated labels.
    cond = rules[14:]
    x, y, w, h = cond[1]
    sx, _, sw, _ = cond[4]
    require(x+w == sx+sw, "HEAT suffix UV")
    boxes = [cond[0], cond[5], cond[6], *([(256, 24, 64, 24), (320, 24, 112, 24)] if ko else
                                      [(236, 48, 90, 24), (326, 48, 154, 24)]),
             (x, y, sx-x, h), cond[4], cond[2], cond[3], *cond[7:]]
    if not ko:
        badges[13] = "HEAT"
    for label, (x, y, w, h) in zip(badges[7:], boxes, strict=True):
        sprite.label((x, y, x+w, y+h), label, 14, .78, .14, border=(31, 65, 210))
    # EX-Edge / Arc-Drive / Last-Arc are separate stock marker UVs.
    y = 96 if ko else 144
    require(not sprite.allowed[y:y+24].any(), "Changed command marker strip")


def bubble(sprite, lines):
    box = (147, 151, 348, 286)
    part = np.array(sprite.image.crop(box))
    white = (part[:, :, :3].min(axis=2) >= 242) & (part[:, :, 3] >= 250)
    contours, _ = cv2.findContours(white.astype("u1"), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    interior = cv2.drawContours(np.zeros_like(white, dtype="u1"),
                                [max(contours, key=cv2.contourArea)], 0, 1, cv2.FILLED)
    interior = cv2.erode(interior, np.ones((5, 5), dtype="u1")).astype(bool)
    part[interior] = 255
    canvas = Image.new("L", (172*6, 58*6))
    for i, text in enumerate(lines):
        mask, _ = raw_mask(text, BOLD[sprite.lang], 144)
        h = 20*6 if sprite.lang == "kor" else 21*6
        w = min(140*6, round(h*mask.width/mask.height))
        canvas.paste(mask.resize((w, h), Image.Resampling.BICUBIC),
                     ((canvas.width-w)//2+(-6 if not i else 6)*6, 6*(5+i*25)))
    turned = canvas.rotate(24, Image.Resampling.BICUBIC, expand=True)
    turned = turned.crop(turned.getbbox())
    for percent in range(100, 65, -1):
        dims = tuple(round(dim*percent/600) for dim in turned.size)
        text_mask = turned.resize(dims, Image.Resampling.BOX)
        field = Image.new("L", interior.shape[::-1])
        field.paste(text_mask, ((field.width-dims[0])//2, (field.height-dims[1])//2))
        coverage = np.asarray(field)
        if not np.any((coverage > 5) & ~interior):
            break
    else:
        raise ValueError("Options text outside speech balloon")
    part[interior, :3] = (255-coverage[interior])[:, None]
    sprite.allowed[151:286, 147:348] = interior
    sprite.image.paste(Image.fromarray(part), box[:2])


def grouped_art(pack, lang, rules, names, stages, short, lore, ui, moves):
    ko = lang == "kor"
    suffix = "" if ko else "_eng"
    tags = Sprite(pack, f"grp/fontex00{suffix}.dds", lang)
    labels = lines_from(ui, "speaker_tags", lang,
                        [names[14], "네코", "리즈"] if ko else ["М. Хисуи", "Неко", "Риз"])
    for i, tag in enumerate(lines_from(ui, "speaker_left", lang, [names[5], names[6]])):
        y = 8+i*32
        tags.label((10, y+1, 55, y+15), tag, 10, .6, 0, ink=(249, 249, 249))
    for i, tag in enumerate(labels):
        y = 8+i*32
        tags.label((74, y+1, 119, y+15), tag, 10, .6, 0, ink=(249, 249, 249))
    yield "speaker", tags
    # Name00 is drawn even in native slot 1. Also supply the specifically
    # requested Russian name01 alternative for installations swapping that layer.
    for bank, side in ([(0, 0), (0, 1)] if ko else [(0, 0), (0, 1), (1, 0), (1, 1)]):
        s = Sprite(pack, f"grp/c_sel_aa/csel_name0{bank}_{side}.png", lang)
        rows, step = (16, 32) if not bank else (21, 24)
        s.clear((0, 0, 340, 512))
        for pos, cid in enumerate(SELECT_IDS):
            x, y = pos//rows*168, pos%rows*step
            s.label((x, y, x+168, y+step), names[cid], 22 if not bank else 16, 1.85 if not bank else 1.4,
                    .20 if ko else .05, "right" if side else "left", border=(126, 0, 255))
        yield "select_names_alt" if bank else "select_names", s
    s = Sprite(pack, f"grp/c_sel_aa/csel_style00{suffix}.png", lang)
    style_atlas(s, lore, ui)
    yield "style", s
    s = Sprite(pack, f"grp/c_sel_aa/_mapsel_n00{suffix}.png", lang)
    for row, (ids, cuts) in enumerate(STAGE_SELECT_ROWS if ko else EN_STAGE_ROWS):
        edges = (0, *cuts, s.image.width)
        y = row*32
        for cid, l, r in zip(ids, edges[:-1], edges[1:], strict=True):
            # The native UV can be narrower than the gap between two words.
            # Constrain the new lettering to the original occupied span.
            cell = (l, y, r, y+32)
            a = s.original.crop(cell).getchannel("A").point(lambda p: 255 if p > 30 else 0).getbbox()
            require(a and a[2]-a[0] > 12, f"Stage UV {lang} {cid}")
            s.clear(cell)
            s.label((l+a[0], y, l+a[2], y+32), short.get(cid, stages[cid]), 18, 1.4,
                    .16, border=(0, 76, 250))
    yield "select_map", s
    for page in (0, 2):
        s = Sprite(pack, f"grp/command/sys_com0{page}{suffix}.bmp", lang)
        command_atlas(s, rules, page, moves, lore)
        yield "command", s
    s = Sprite(pack, f"grp/option/loading00{suffix}.png", lang)
    lines = lines_from(ui, "loading_bubble" if "loading_bubble" in ui else "options_loading", lang, ["느긋하게", "기다리라냥!"] if ko else ["Расслабься,", "мяу!"])
    bubble(s, lines)
    yield "option_loading", s
    s = Sprite(pack, "grp/system/loading_00.png", lang)
    text = pick(ui.get("loading", ui.get("system_loading")), lang, "불러오는 중…" if ko else "Загрузка…")
    s.label((6, 0, 266, 48), text, 35, 1.7, .21, border=(67, 25, 174))
    yield "loading", s


def single_art(pack, story, lang, names, stages):
    native = NATIVE[lang]
    ko = lang == "kor"
    groups = {
        "command_names": (pack, f"grp/command/com_cname/{native}/com_cname", r"(\d\d)\.bmp"),
        # The English bank is the scrolling list in every language.
        "stage": (pack, "grp/bgselect/stsel_jp/chr_stsel_jp", r"(\d\d)\.dds"),
        "bg_name": (pack, "grp/nextstage_aa/bg_name/map_bg00", r"(\d\d)\.dds"),
        "c_name": (pack, f"grp/nextstage_aa/c_name/{native}/map_cn", r"(\d\d)\.dds"),
        "p_name": (pack, "grp/nextstage_aa/p_name/map_pn00", r"(\d\d)\.dds"),
        "story": (story, f"story/st_name/{native}/st_name00_", r"(\d\d)\.(dds|png)"),
    }
    for category, (source, prefix, suffix) in groups.items():
        m = re.compile(re.escape(prefix)+suffix)
        for key in sorted(source.entries):
            match = m.fullmatch(key)
            if not match:
                continue
            idx = int(match[1])
            s = Sprite(source, key, lang)
            w, h = s.image.size
            original = s.original.getbbox()
            require(original, f"Empty stock {key}")
            if category == "c_name" and ko:
                # Keep the separate stock Roman subtitle and original gap.
                seam = NEXT_NAME_SPLIT[idx]
                if overhang := next_name_overhang(idx):
                    s.clear(overhang)
                s.label((0, 0, seam, h), names[idx], 16, 1.35, .15, "right")
            elif category == "stage":
                s.label((2, 0, w-4, h), stages[idx], 17 if ko else 16, 1.15, .16,
                        "right", ink=(255, 255, 255))
                s.clear((0, 0, 2, h))
                s.clear((w-4, 0, w, h))
            elif category == "bg_name":
                s.clear((0, 0, w, h))
                s.label((24, 0, max(200, original[2]), h), stages[idx], 23, 1.75, .14, "right")
            elif category in ("command_names", "p_name"):
                s.clear((0, 0, w, h))
                s.label((3, 0, w-6, h), names[idx], 21 if category == "command_names" else 23,
                        1.55, .17, "right")
            else:
                border = (107, 32, 36) if idx == 97 and key.endswith(".dds") else (0, 0, 0)
                s.label((0, 0, w, h), names[idx], 19 if category == "story" else 17,
                        1.55, .12, border=border)
            yield category, s


# Proof sheets use only decoded file bytes for the examples.
NAVY, PANEL, WHITE, MUTED, MINT = "#0c1423", "#16233a", "#f1f5ff", "#91a6c7", "#72edc4"


def put(im, pos, text, size=14, color=WHITE, bold=False):
    ImageDraw.Draw(im).text(pos, text, font=face(R_BOLD if bold else R_REG, size),
                            fill=color, anchor="lt")


def canvas(width, height, title, details):
    im = Image.new("RGB", (width, height), NAVY)
    d = ImageDraw.Draw(im)
    d.rectangle((0, 0, 6, 74), fill=MINT)
    put(im, (24, 12), title, 25, WHITE, True)
    put(im, (25, 46), details, 15, MUTED)
    return im


def panel(im, box, title):
    l, t, r, b = box
    ImageDraw.Draw(im).rounded_rectangle((l, t, r, b), 7, fill=PANEL)
    put(im, (l+14, t+10), title, 14, MINT, True)


def paste(im, tile, x, y, scale=1):
    if scale > 1:
        tile = tile.resize((tile.width*scale, tile.height*scale), Image.Resampling.NEAREST)
    require(0 <= x <= im.width-tile.width and 0 <= y <= im.height-tile.height, "Proof clipping")
    if tile.mode == "L":
        im.paste(WHITE, (x, y, x+tile.width, y+tile.height), tile)
    else:
        im.paste(tile, (x, y), tile.getchannel("A"))


def kor_proof(fonts):
    samples = ("시온과 아키타입: 어스", "히스이 & 코하쿠… 메카히스이!", "한여름의 눈, 달빛 — 마법사의 밤")
    steps = {code: korean_advance(c) for c, code in fonts.codes.items()}
    glyphs = sorted(c for c in fonts.codes if "가" <= c <= "힣")
    count = len(glyphs)
    im = canvas(1280, 925, "KOR    /    Bitmap type specimen",
                f"Malgun Gothic     •     {count} Hangul syllables     •     {fonts.unified} unified stock slots     •     {fonts.remaining} free carriers")
    for i, name in enumerate(NAMES):
        f = check_font(fonts[name], 8 if i == 2 else 24)
        y = 86+i*167
        panel(im, (20, y, 1260, y+153), f"{name}      {f.width} × {f.height}      {f.count} glyphs      {f.stride} B / tile")
        for n, s in enumerate(samples):
            raw = fonts.encode(s)
            x, top = 40, y+40+n*36
            for j in range(0, len(raw), 2):
                tile = read_glyph(f, index(raw[j:j+2]))
                paste(im, tile, x, top, 3 if i == 2 else 1)
                x += 24 if i == 2 else steps.get(raw[j:j+2], 24)
        raw = fonts.encode("안녕하세요!?…")
        zoom = 9 if i == 2 else 3
        for j in range(0, len(raw), 2):
            tile = read_glyph(f, index(raw[j:j+2]))
            x = 636+j//2*74
            ImageDraw.Draw(im).rectangle((x, y+49, x+71, y+120), fill="#243550")
            paste(im, tile, x, y+49, zoom)
            put(im, (x+18, y+127), raw[j:j+2].hex().upper(), 12, MUTED)
    panel(im, (20, 590, 1260, 905), "Coverage sample    /    360 positions across the encoded Hangul range")
    f = check_font(fonts["font.fnt"], 24)
    for i, code in enumerate(np.linspace(0, len(glyphs)-1, num=min(360, len(glyphs)), dtype=int)):
        paste(im, read_glyph(f, index(fonts.codes[glyphs[code]])), 38+i%45*27, 634+i//45*32)
    return im


def rus_proof(f):
    im = canvas(1320, 848, "RUS    /    Proportional dialogue",
                f"Segoe UI     •     66 Cyrillic letters     •     {len(RUS_PUNCT)} punctuation marks     •     {f.count} tiles     •     {len(f.advance):,} advance bytes")
    for r, line in enumerate((CYR[:17], CYR[17:33], CYR[33:50], CYR[50:], RUS_PUNCT)):
        for i, c in enumerate(line):
            code = encode_rus_bitmap(c)
            slot = rus_slot(code)
            x, y = 24+i*75, 85+r*78
            ImageDraw.Draw(im).rectangle((x, y, x+69, y+72), fill=PANEL if c != "Ы" else "#22525b")
            paste(im, read_glyph(f, slot), x+(70-2*f.advance[slot])//2, y+2, 2)
            put(im, (x+7, y+53), code.hex().upper(), 11, MUTED)
            put(im, (x+43, y+52), str(f.advance[slot]), 12, MINT, True)
    panel(im, (20, 480, 1300, 570), "Latin reference    /    stock Latin and new Cyrillic at the same scale")
    for i, c in enumerate("AА BВ EЕ KК MМ HН OО PР CС TТ XХ yу aа eе"):
        slot = rus_slot(encode_rus_bitmap(c))
        tile = read_glyph(f, slot)
        if i == 0:
            pen = 42
        paste(im, tile, pen, 512, 2)
        pen += 2*f.advance[slot]+2
    examples = [("MD", "«Ты всё ещё здесь, Сики?» — тихо спросила Арквейд."),
                ("XM", "Ёж, щука и рысь… Акиха, где ключ от комнаты № 12?"),
                ("WIN", "Мы победили! Ещё один бой, Сион?"),
                ("WIN", "МЕХА-ХИСУИ И НЕКО-АРК — СИЛЬНЫЙ ДУЭТ!")]
    panel(im, (20, 583, 1300, 831), "Advance accumulation    /    native pixel limits, 1× display size")
    records = []
    for i, (mode, line) in enumerate(examples):
        steps = list(rus_steps(f, line, mode))
        limit, factor = (516, .8) if mode == "WIN" else (608, .85)
        y = 634+i*47
        source_px = sum(f.advance[slot] for slot, _, _ in steps)
        pen_px = steps[-1][2] if mode == "WIN" else ceil(float(np.float32(source_px)*np.float32(.85)))
        width = max(pen_px, max(v[2] for v in steps))
        require(source_px <= 992 and source_px - f.advance[steps[-1][0]] + 24 <= 992, line)
        require(width <= limit and (mode == "WIN" or width <= 580), f"Proof overflow {line}")
        put(im, (39, y+4), mode, 16, MINT, True)
        put(im, (98, y+4), f"{width:.2f} / {limit} px", 15)
        d = ImageDraw.Draw(im)
        d.rectangle((264, y-4, 264+limit, y+26), fill="#213555")
        d.line((264+limit, y-4, 264+limit, y+26), fill="#ed998b")
        for slot, start, end in steps:
            glyph = read_glyph(f, slot)
            if not glyph.getbbox():
                continue
            w = f.advance[slot]
            require(glyph.getbbox()[2] <= w+1, "Unexpected overhang")
            dest = glyph.crop((0, 0, w, 24)).resize((round(end)-round(start), round(24*factor)), LANCZOS)
            paste(im, dest, 264+start, y+1)
        put(im, (919, y+4), "sum(floor(0.80 × advance))" if mode == "WIN" else "ceil(0.85f × prefix) + ceil(0.85f × width)", 15, MUTED)
        records.append(dict(mode=mode, text=line, encoded=encode_rus_bitmap(line).hex(),
                            limit_px=limit, width_px=width, next_pen_px=pen_px, source_px=source_px, advances=[f.advance[x[0]] for x in steps]))
    return im, records


def ui_proof(lang, tiles, page, rows, letters):
    im = canvas(1640, 1640, f"{lang.upper()}    /    Interface textures",
                f"Native slot {SLOTS[lang]}     •     {sum(map(len, tiles.values()))} stock textures     •     354 menu routes     •     Decoded sprites at 1× unless noted")
    panel(im, (20, 84, 729, 654), "01    Character select     /     P1 and P2")
    for side in (0, 1):
        image = tiles["select_names"][side].crop((0, 0, 340, 512))
        paste(im, image, 31+side*348, 125)
    panel(im, (741, 84, 1270, 654), "02    Style selection")
    paste(im, tiles["style"][0], 750, 125)
    panel(im, (1282, 84, 1620, 654), "03    Menu labels    /    1×")
    for i, row_id in enumerate([24, 25, 26, 27, 28, 29, 30, 31, 37, 65, 66, 67, 138, 352, 353, 293, 300, 325, 338]):
        row = rows[row_id]
        if row["sprite"]:
            _, x, y, w, h, _, advance = row["placement"]
            tile = page.crop((x, y, x+w, y+h)).resize((advance, 24), LANCZOS)
        else:
            mask = menu.stock_label(row["label"], letters)
            tile = Image.new("RGBA", mask.size, (254, 254, 254))
            tile.putalpha(mask)
        paste(im, tile, 1296, 122+i*27+(24-tile.height)//2)
    panel(im, (20, 667, 553, 1235), "04    Stage selection    /    legacy cells")
    paste(im, tiles["select_map"][0], 31, 706)
    panel(im, (565, 667, 1098, 1235), "05    Move list and conditions")
    for side in (0, 1):
        paste(im, tiles["command"][side], 575, 706+side*256)
    panel(im, (1110, 667, 1620, 1235), "06    Loading and duo speaker tags")
    paste(im, tiles["option_loading"][0].crop((125, 128, 448, 385)), 1200, 708)
    paste(im, tiles["loading"][0], 1224, 973)
    paste(im, tiles["speaker"][0].crop((0, 0, 124, 100)), 1242, 1029, 2)
    panel(im, (20, 1248, 1620, 1620), "07    Stage plates, match names and story labels")
    for x, tag in ((35, "BG NAME"), (556, "STAGE"), (824, "C NAME"), (1095, "P NAME"), (1360, "STORY")):
        put(im, (x, 1291), tag, 12, MUTED, True)
    for row, idx in enumerate([0, 1, 4, 12, 18, 25, 30, 31]):
        y = 1318+row*36
        for x, group in ((35, "bg_name"), (556, "stage"), (824, "c_name"), (1095, "p_name"), (1360, "story")):
            paste(im, tiles[group][idx], x, y)
    return im


def merge(target, additions):
    for k, v in additions.items():
        if isinstance(v, dict) and isinstance(target.get(k), dict):
            merge(target[k], v)
        else:
            target[k] = v


def strings(obj):
    if isinstance(obj, str):
        yield obj
    elif isinstance(obj, (list, tuple, dict)):
        for child in obj.values() if isinstance(obj, dict) else obj:
            yield from strings(child)


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2, sort_keys=True) + "\n").encode("utf8")


def local_inputs(args, lang, inputs):
    folder = ROOT/"source/content"/lang/"base"
    result = {}
    for key in ("base_ui", "moves", "eboss"):
        obj = result[key] = {}
        paths = [folder/f"{key}.json"]
        if key == "base_ui":
            library = folder.parent/"drama/library.json"
            if library.is_file():
                obj["drama_library"] = read_unique_json(library)
                inputs[library.relative_to(ROOT).as_posix()] = digest(library)
            paths = [folder/k for k in ("menu.json", "ui_labels.json", "ui_textures.json", "base_ui.json")]
        if key == "eboss":
            paths.insert(0, folder.parent/"eboss/eboss.json")
        template = getattr(args, key)
        for path in paths:
            if path.is_file():
                merge(obj, read_unique_json(path))
                inputs[path.relative_to(ROOT).as_posix()] = digest(path)
        if template:
            path = Path(template.replace("{lang}", lang))
            data = read_unique_json(path)
            if any(i in data for i in SLOTS):
                data = data.get(lang, {})
            merge(obj, data)
            inputs[f"override/{lang}/{key}"] = digest(path)
    return result["base_ui"], result["moves"], result["eboss"]


def korean_inventory(glossary, content, args, inputs):
    # Start with KS X 1001's ordinary 2,350 Hangul syllables. Additional
    # authored copy takes priority if all of those no longer fit.
    standard = {bytes((i, j)).decode("cp949") for i in range(0xB0, 0xC9) for j in range(0xA1, 0xFF)}
    need = set("안녕하세요시온과아키타입어스히스이코하쿠메카한여름의눈달빛마법사밤…·—“”‘’")
    for group in ("characters", "lore_terms", "stages", "ui_terms", "extra_cast"):
        for row in glossary.get(group, {}).values():
            if isinstance(row.get("kor"), str):
                need.update(c for c in row["kor"] if "가" <= c <= "힣" or "ㄱ" <= c <= "ㅣ")
    for s in strings(content):
        need.update(c for c in s if "가" <= c <= "힣" or "ㄱ" <= c <= "ㅣ")
    for s in strings(content[1].get("com_moves", {})):
        need.update(s)
    for s in strings(content[2].get("g_akiha_win_quotes", {})):
        need.update(s)
    for src in ("base/story.json", "base/story_ko.json", "base/team_names.json", "base/gametext.json",
                "mbac/mbac.json", "mbac/mbac_ko.json", "react/react.json", "react/react_ko.json",
                "react/react_wins_ko.json", "react/react_ending_ko.json", "boss_rush/boss_rush.json",
                "boss_rush/boss_rush_ko.json"):
        path = ROOT/"source/content/kor"/src
        if path.is_file():
            inputs["source/content/kor/"+src] = digest(path)
            gdi_only = src == "base/team_names.json"
            for s in strings(read_unique_json(path)):
                if gdi_only:
                    need.update(c for c in s if "가" <= c <= "힣" or "ㄱ" <= c <= "ㅣ")
                else:
                    need.update(c for c in s if c.isprintable() and not c.isascii())
    if args.kor_chars:
        need.update(args.kor_chars.read_text("utf-8-sig"))
        inputs["override/kor/chars"] = digest(args.kor_chars)
    runs = []
    if args.latin_runs:
        runs = read_unique_json(args.latin_runs)
        inputs["override/kor/latin_runs"] = digest(args.latin_runs)
    # Atomic repertoire selection avoids partial runs and recycled slots.
    return need, standard, runs


def check_menu(page, data, rows):
    require(page.width == 2048 and page.height <= 2048 and len(data) == 128+4*page.width*page.height and
            struct.unpack_from("<5I", data, 88) == (32, 0xff0000, 0xff00, 0xff, 0xff000000),
            "Menu DDS layout")
    decoded = opening(data)
    require(page.tobytes() == decoded.tobytes(), "Menu atlas pixel mismatch")
    covered = Image.new("L", page.size)
    cells = set()
    require([r["id"] for r in rows] == list(range(354)), "Menu IDs")
    require([r["id"] for r in rows if not r["sprite"]] == [66, 67], "Native language labels")
    sprites = [r for r in rows if r["sprite"]]
    for row in sprites:
        bank, x, y, w, h, offset, adv = row["placement"]
        require((bank, h, offset) == (0, MENU_LINE_HEIGHT*MENU_TEXTURE_SCALE, 0) and 1 <= adv <= 320 and
                min(x, y, page.width-x-w, page.height-y-h) >= 2, row["label"])
        box = (x, y, x+w, y+h)
        if box in cells:
            continue
        require(not covered.crop((x-1, y-1, x+w+1, y+h+1)).getbbox(), "Menu overlap")
        covered.paste(255, box)
        cells.add(box)
        a = decoded.crop(box).getchannel("A")
        bounds = a.getbbox()
        require(bounds and min(*bounds[:2], w-bounds[2], h-bounds[3]) >= 1, "Menu gutter")
        for size in (14, 16):
            small = a.resize((max(1, adv*size//16), size), LANCZOS)
            require(small.getextrema()[1] > 64, row["label"])
    return dict(menu_ids=len(rows), unique_cells=len(cells), size=page.size, min_gutter=1,
                max_advance=max(row["placement"][-1] for row in sprites), sprites=len(sprites))


def font_metrics(f):
    return dict(count=f.count, size=[f.width, f.height], stride=f.stride, pixels_per_byte=f.group,
                shades=f.shades, table_words=len(f.table), bitmap_offset=BITMAPS,
                bitmap_end=len(f.raw), advance_bytes=len(getattr(f, "advance", b"")))


def verify_moves(lang, source, font):
    mapping = source.get("com_moves", {})
    maximum = max_bytes = 0
    for text in mapping.values():
        line = pick(text, lang)
        if lang == "kor":
            raw = font.encode(line)
            extent = 24*(len(raw)//2)
        else:
            raw = encode_rus_bitmap(line)
            slots = [rus_slot(raw[i:i+2]) for i in range(0, len(raw), 2)]
            require(all(font.table[s] < font.count and font.advance[s] for s in slots), line)
            extent = sum(font.advance[s] for s in slots)
            require(extent-font.advance[slots[-1]]+24 <= 1024, line)
        require(0 < len(raw) <= 254 and len(raw)%2 == 0 and extent <= 1024, line)
        maximum, max_bytes = max(maximum, extent), max(max_bytes, len(raw))
    return dict(checked=len(mapping), max_source_width=maximum, max_encoded_bytes=max_bytes)


def build(args):
    import itertools
    require(sys.dont_write_bytecode, "Use python -B")
    rules = check_native(args.game)
    pack, base, story = (FilePac(args.game/k) for k in ("0003.p", "0004.p", "0007.p"))
    inputs = {}
    glossary = {}
    for name in ("glossary_5lang_seed.json", "glossary_5lang.json"):
        path = DATA/name
        if path.is_file():
            data = read_unique_json(path)
            characters = data.get("characters", {})
            if "roster" in characters:
                data["extra_cast"] = characters.get("extra_cast", {})
                data["characters"] = characters["roster"]
            merge(glossary, data)
            inputs["source/data/"+name] = digest(path)
    require(glossary, "Missing glossary")
    for key in ("source/content/jpn/base/base_ui_jp.json", "source/content/common/base/trilang_menu_spec.json",
                "source/patch/trilang_base_ui.py"):
        inputs[key] = digest(ROOT/key)
    files, meta = {}, {}
    def register(key, data, category, **info):
        require(key not in files and data and (OUT/key).resolve().is_relative_to(OUT.resolve()), f"Output {key}")
        files[key] = data
        meta[key] = dict(category=category, bytes=len(data), sha256=sha256(data).hexdigest(), **info)
    summary = {}
    for lang in SLOTS:
        root = f"{lang}/base/"
        ui, moves, eboss = local_inputs(args, lang, inputs)
        names, stages, short, lore = locale_copy(lang, glossary, ui, moves, eboss)
        summary[lang] = record = dict(nativeSlot=SLOTS[lang], encoding="bitmap-"+lang)
        if lang == "kor":
            need, standard, runs = korean_inventory(glossary, (ui, moves, eboss), args, inputs)
            try:
                fonts = build_kor_fonts(base, need | standard, runs)
            except ValueError as e:
                if not str(e).startswith("bitmap-kor needs "):
                    raise
                fonts = build_kor_fonts(base, need, runs)
            for name, data in fonts.items():
                register(root+name, data, "font", **font_metrics(check_font(data, 8 if name == "fonts.fnt" else 24)))
            review = kor_proof(fonts)
            register("review_kor_fonts.png", encoded(review, "PNG"), "review", size=review.size)
            syllables = sorted(c for c in fonts.codes if "가" <= c <= "힣")
            codes = {c: v.hex() for c, v in fonts.codes.items()}
            require(len(set(codes.values())) == len(codes), "Korean code alias")
            large = check_font(fonts["fontl.fnt"], 24)
            bounds = {c: read_glyph(large, index(code)).getbbox() for c, code in fonts.codes.items()}
            # getbbox returns the exclusive integer right edge after 4bpp packing.
            # Retain both the measured fit and the runtime's fixed type classes.
            measured = {c: min(22, max(9, box[2]+2)) if box else 9 for c, box in bounds.items()}
            advances = {c: korean_advance(c) for c in codes}
            for c, box in bounds.items():
                if c not in MARKERS and c != " ":
                    require(box and box[0] >= 2 and box[2] <= advances[c], f"Korean ink outside step: {c} {box}")
            info = dict(codes=codes, reverse={v: c for c, v in codes.items()},
                        advances=advances, measured_advances=measured, ink_bounds_24=bounds,
                        latin_runs={s: v.hex() for s, v in fonts.latin_runs.items()},
                        reserved_markers=MARKERS+"∂", schema="bitmap-kor")
            register("bitmap-kor.json", json_bytes(info), "encoding")
            record.update(carriers=3538, used=3538-fonts.remaining, remaining=fonts.remaining,
                          syllables=len(syllables), unique_8x8=len(syllables), unique_24x24=len(syllables),
                          unified_stock_slots=fonts.unified, ksx1001_syllables=len(standard.intersection(syllables)),
                          moves=verify_moves(lang, moves, fonts))
            print("KOR font", record, flush=True)
        else:
            raw = build_rus_font(base)
            f = check_font(raw, 24, True)
            register(root+"fontl_eng.fnt", raw, "font", **font_metrics(f))
            review, samples = rus_proof(f)
            register("review_rus_fontl_eng.png", encoded(review, "PNG"), "review", size=review.size)
            alphabet = CYR + RUS_PUNCT + "".join(chr(i) for i in range(32, 126))
            mapping = {c: encode_rus_bitmap(c) for c in alphabet}
            require(len(set(mapping.values())) == len(mapping), "Russian code alias")
            require(len({read_glyph(f, rus_slot(mapping[c])).tobytes() for c in CYR}) == 66, "Cyrillic collision")
            info = dict(codes={c: v.hex() for c, v in mapping.items()}, reverse={v.hex(): c for c, v in mapping.items()},
                        advances={c: f.advance[rus_slot(v)] for c, v in mapping.items()}, samples=samples,
                        reserved_markers=MARKERS+"∂", schema="bitmap-rus")
            register("bitmap-rus.json", json_bytes(info), "encoding")
            record.update(cyrillic=66, punctuation=RUS_PUNCT, uppercase_yery="8492", forbidden="845c",
                          advance_bytes=len(f.advance), moves=verify_moves(lang, moves, f))
            print("RUS font", record, flush=True)
        rows, aliases = menu_rows(lang, glossary, ui)
        page = render_menu_atlas(lang, rows)
        stem = root + "menu_atlas_" + lang
        data = encoded(page, "DDS")
        record["menu"] = check_menu(page, data, rows)
        register(stem+".dds", data, "atlas", format="DDS_BGRA32", size=page.size)
        register(stem+".json", json_bytes(dict(locale=lang, size=page.size, aliases=aliases, rows=rows)), "placements")
        tiles = {}
        for group, sprite in itertools.chain(grouped_art(pack, lang, rules[lang], names, stages, short, lore, ui, moves),
                                             single_art(pack, story, lang, names, stages)):
            data, image, details = sprite.finish()
            if group == "speaker":
                box = (0, 64, 32, 96)
                require(image.crop(box).tobytes() == sprite.original.crop(box).tobytes(), "FontEx heart")
            if group == "command" and sprite.key.endswith("00_eng.bmp"):
                require(not image.crop((248, 32, 352, 48)).getbbox(), "Command overlap")
            if group == "command" and "sys_com02" in sprite.key:
                x, y, w, h = rules[lang][18]
                require(image.crop((x, y, x+w, y+h)).getbbox(), "Empty HEAT suffix")
            if details["format"] in ("DXT2", "DXT4"):
                image = unpremultiply(image)
            tiles.setdefault(group, []).append(image)
            register(root+sprite.key, data, group, **details)
        record["groups"] = counts = {k: len(v) for k, v in tiles.items()}
        record["textures"] = sum(counts.values())
        required = dict(command_names=32, stage=53, bg_name=55, c_name=33, p_name=32, story=40, speaker=1,
                        select_names=2, style=1, select_map=1, command=2, option_loading=1, loading=1)
        if lang == "rus":
            required["select_names_alt"] = 2
        require(counts == required, counts)
        review = ui_proof(lang, tiles, page, rows, menu.stock_font(args.game, base, pack))
        register(f"review_base_ui_{lang}.png", encoded(review, "PNG"), "review", size=review.size)
        print(lang, counts, record["menu"], flush=True)

    manifest = dict(schema=1, builder_sha256=digest(Path(__file__)), stock=STOCK, inputs=inputs,
                    font_sha256={p.name: digest(p) for p in (K_REG, K_BOLD, R_REG, R_BOLD, MENU_FACE)},
                    locales=summary, files=meta, files_excluding_manifest=len(files),
                    groups=Counter(row["category"] for row in meta.values()),
                    routing=[
                        "Use the 00 character-select primary pair in both languages. Russian 01 sheets are an alternative. Keep the stock Roman 01 companion for the dual-layer draw.",
                        "Both languages use BG00 and PN00 with the stock Roman 01/02 companions. Stage 55 and 58 allow the later MBAC overlay.",
                        "The map-select and loading families are compatibility candidates. File-open behavior was not tested.",
                        "Command IDs 3 and 6 have overlapping stock English UVs. Their intersection is blank. Short forms occupy exclusive strips.",
                        "Only finalized source dictionaries listed in inputs are included. Unmerged story shards do not form the final script inventory.",
                    ])
    data = json_bytes(manifest)
    require(not re.search(rb"(?i)[a-z]:[\\/]|\\\\users\\\\", data), "Nonportable manifest path")
    files["manifest.json"] = data
    for key, content in files.items():
        path = OUT/key
        path.parent.mkdir(exist_ok=True, parents=True)
        if not path.exists() or path.read_bytes() != content:
            path.write_bytes(content)
        require(digest(path) == sha256(content).hexdigest(), f"Disk readback {key}")
    print("Outputs", len(files), "manifest SHA-256", sha256(data).hexdigest(), flush=True)
    return manifest


def unpremultiply(image):
    """Convert decoded DXT2/4 for the straight-alpha contact sheet only."""
    pixels = np.array(image)
    a = pixels[:, :, 3:4].astype(np.uint32)
    channels = pixels[:, :, :3].astype(np.uint32)
    pixels[:, :, :3] = np.minimum(255, (channels*255+a//2)//np.maximum(1, a))
    return Image.fromarray(pixels)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=default_game_dir())
    parser.add_argument("--base-ui")
    parser.add_argument("--moves")
    parser.add_argument("--eboss")
    parser.add_argument("--kor-chars", type=Path, help="Additional UTF-8 paired-stream copy")
    parser.add_argument("--latin-runs", type=Path, help="JSON list of Latin runs or dictionary of hex carriers")
    build(parser.parse_args())


if __name__ == "__main__":
    main()

