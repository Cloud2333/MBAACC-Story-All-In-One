"""Add simplified Chinese glyphs to the original MBAACC bitmap font format."""

from dataclasses import dataclass
from itertools import chain
import struct

from PIL import Image, ImageDraw, ImageFont


DIALOGUE_WEIGHT = 520


TABLE_WORDS = 0x7EFF
BITMAPS = 8 + 2 * TABLE_WORDS
MISSING = 0xFFFF
UNIFIED_PUNCT = set("、。，．：；？！（）「」『』【】《》〈〉—―…～·“”‘’－＋＝／％＆＃＠・〃々〇ー‐∥‥〔〕±×÷≠≦≧∞°′″℃￥")


def _should_unify_stock_char(ch):
    return ("\u4e00" <= ch <= "\u9fff") or ("\uff01" <= ch <= "\uff5e") or (ch in UNIFIED_PUNCT)


def index(code):
    return (int.from_bytes(code, "big") + 0x7F00) & 0xFFFF


def carriers():
    leads = chain(range(0xF0, 0xFA), range(0x81, 0xA0), range(0xE0, 0xF0),
                  range(0xFA, 0xFD))
    # '<' and '>' lie below the first trail byte. Exclude backslash.
    for lead in leads:
        for trail in chain(range(0x40, 0x7F), range(0x80, 0xFD)):
            if trail != 0x5C:
                yield bytes((lead, trail))


def get_table(data):
    return struct.unpack_from(f"<{TABLE_WORDS}H", data, 8)

CARRIER_SLOTS = tuple((code, index(code)) for code in carriers())


def available_carriers(fonts):
    return (code for code, slot in CARRIER_SLOTS
            if all(font.table[slot] == MISSING for font in fonts))


def english_layout(font):
    count, width, height, group = struct.unpack_from("<3HB", font)
    offset = BITMAPS + count * width * height // group
    if font[offset:offset + 11] != b"FNT MAKE EX":
        raise ValueError("fontl_eng")
    return count, get_table(font), font[offset + 24:]


def pack_pixels(pixels, group):
    if group == 2:
        return bytes(((pixels[k] + 8) // 17) << 4 | ((pixels[k + 1] + 8) // 17)
                     for k in range(0, len(pixels), 2))
    return bytes(sum((pixels[k + j] >= 72) << (7 - j) for j in range(8))
                 for k in range(0, len(pixels), 8))


@dataclass
class BitmapFont:
    raw: bytes

    def __post_init__(self):
        self.count, self.width, self.height, self.group, self.shades = struct.unpack_from(
            "<3H2B", self.raw
        )
        self.table = list(get_table(self.raw))
        self.stride = self.width * self.height // self.group
        if len(self.raw) != BITMAPS + self.stride * self.count:
            raise ValueError("unsupported FNT layout")
        if (self.group, self.shades) not in {(2, 4), (8, 0)}:
            raise ValueError("unsupported FNT pixel packing")

    def render(self, char, face, ref_y=None):
        high_res = 4
        width = self.width * high_res
        height = self.height * high_res
        mask = Image.new("L", (width, height))
        draw = ImageDraw.Draw(mask)
        box = draw.textbbox((0, 0), char, font=face)
        if box[2] <= box[0] or box[3] <= box[1]:
            raise ValueError(f"no bitmap rendered for {char}")
        x = (width - box[0] - box[2]) // 2
        if ref_y is not None and char not in "—…－―～·•":
            y = ref_y
            if y + box[1] < 0:
                y = -box[1]
            elif y + box[3] > height:
                y = height - box[3]
        else:
            y = (height - box[1] - box[3]) // 2
        draw.text((x, y), char, fill=255, font=face)
        pixels = list(mask.resize((self.width, self.height), Image.Resampling.LANCZOS).getdata())
        return pack_pixels(pixels, self.group)

    def render_face(self, face_path):
        px_size = 90 if self.height == 24 else (min(self.width, self.height) - 1) * 4
        font = ImageFont.truetype(str(face_path), px_size)
        font.set_variation_by_axes([DIALOGUE_WEIGHT])
        probe = ImageDraw.Draw(Image.new("L", (self.width * 4, self.height * 4)))
        ref = probe.textbbox((0, 0), "国", font=font)
        return font, (self.height * 4 - ref[1] - ref[3]) // 2

    def build(self, added, face_path, cache=None):
        font, ref_y = self.render_face(face_path)
        spec = (self.width, self.height, self.group, self.shades)
        glyph_cache = cache.setdefault(spec, {}) if cache is not None else {}

        def render_cached(ch):
            bmp = glyph_cache.get(ch)
            if bmp is None:
                bmp = self.render(ch, font, ref_y=ref_y)
                glyph_cache[ch] = bmp
            return bmp

        table = self.table.copy()
        bitmaps = bytearray(self.raw[BITMAPS:])
        # Replace ALL stock Japanese CP932 CJK ideographs, fullwidth alphanumerics, and CJK punctuation
        # with the unified Chinese font so there are zero Japanese-style glyphs or stroke-weight mismatches.
        for slot, gidx in enumerate(table):
            if gidx == MISSING:
                continue
            code_val = (slot - 0x7F00) & 0xFFFF
            try:
                ch = code_val.to_bytes(2, "big").decode("cp932")
            except UnicodeDecodeError:
                continue
            if _should_unify_stock_char(ch):
                start = gidx * self.stride
                bitmaps[start:start + self.stride] = render_cached(ch)

        extra = bytearray()
        for glyph_index, (char, code) in enumerate(added.items(), self.count):
            slot = index(code)
            if table[slot] != MISSING:
                raise ValueError(f"character table collision for {char}")
            table[slot] = glyph_index
            extra.extend(render_cached(char))
        header = struct.pack("<3H2B", self.count + len(added), self.width, self.height,
                             self.group, self.shades)
        return header + struct.pack(f"<{TABLE_WORDS}H", *table) + bytes(bitmaps) + extra


class ChineseEncoding:
    def __init__(self, fonts):
        self.custom = {}
        self.fonts = fonts
        self.free = available_carriers(fonts)

    def encode(self, text):
        out = bytearray()
        for char in text:
            if char.isascii():
                out.extend(char.encode("ascii"))
                continue
            try:
                stock = char.encode("cp932")
            except UnicodeEncodeError:
                stock = b""
            if len(stock) == 2 and stock[1] not in (0x3C, 0x3E, 0x5C):
                slot = index(stock)
                if stock == b"\x81\x40" or all(font.table[slot] != MISSING for font in self.fonts):
                    out.extend(stock)
                    continue
            if char not in self.custom:
                self.custom[char] = next(self.free)
            out.extend(self.custom[char])
        return bytes(out)

    def build(self, names, face_path):
        cache = {}
        return {name: font.build(self.custom, face_path, cache=cache) for name, font in zip(names, self.fonts)}
