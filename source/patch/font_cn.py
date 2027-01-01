"""Add simplified Chinese glyphs to the original MBAACC bitmap font format."""

from dataclasses import dataclass
from itertools import chain
from operator import or_
import struct

from PIL import Image, ImageDraw, ImageFont


DIALOGUE_WEIGHT = 520


TABLE_WORDS = 0x7EFF
BITMAPS = 8 + 2 * TABLE_WORDS
MISSING = 0xFFFF
UNIFIED_PUNCT = set("、。，．：；？！（）「」『』【】《》〈〉—―…～·“”‘’－＋＝／％＆＃＠・〃々〇ー‐∥‥〔〕±×÷≠≦≧∞°′″℃￥")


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
    if len(font) < BITMAPS:
        raise ValueError("fontl_eng")
    count, width, height, group, shades = struct.unpack_from("<3H2B", font)
    if (not (count and width and height) or (group, shades) not in {(2, 4), (8, 0)}
            or width % group):
        raise ValueError("fontl_eng")
    offset = BITMAPS + count * (width // group) * height
    if (len(font) != offset + 24 + TABLE_WORDS
            or font[offset:offset + 16] != b"FNT MAKE EX\0\0\0\0\0"
            or struct.unpack_from("<II", font, offset + 16) != (1, 24)):
        raise ValueError("fontl_eng")
    return count, get_table(font), font[offset + 24:]


_HI_NIBBLE = tuple(((v + 8) // 17) << 4 for v in range(256))
_LO_NIBBLE = tuple((v + 8) // 17 for v in range(256))


def pack_pixels(pixels, group):
    if group == 2:
        if len(pixels) % 2:
            raise IndexError("odd pixel buffer length for 4-bit FNT packing")
        return bytes(map(or_, map(_HI_NIBBLE.__getitem__, pixels[::2]),
                         map(_LO_NIBBLE.__getitem__, pixels[1::2])))
    if group == 8:
        return bytes([
            ((pixels[k] >= 72) << 7) | ((pixels[k + 1] >= 72) << 6)
            | ((pixels[k + 2] >= 72) << 5) | ((pixels[k + 3] >= 72) << 4)
            | ((pixels[k + 4] >= 72) << 3) | ((pixels[k + 5] >= 72) << 2)
            | ((pixels[k + 6] >= 72) << 1) | (pixels[k + 7] >= 72)
            for k in range(0, len(pixels), 8)
        ])
    raise ValueError(f"unsupported FNT pixel group: {group}")


@dataclass
class BitmapFont:
    raw: bytes

    def __post_init__(self):
        if len(self.raw) < BITMAPS:
            raise ValueError("unsupported FNT layout")
        self.count, self.width, self.height, self.group, self.shades = struct.unpack_from(
            "<3H2B", self.raw
        )
        if not (self.count and self.width and self.height):
            raise ValueError("unsupported FNT layout")
        if (self.group, self.shades) not in {(2, 4), (8, 0)}:
            raise ValueError("unsupported FNT pixel packing")
        if self.width % self.group:
            raise ValueError("unsupported FNT layout")
        self.table = list(get_table(self.raw))
        self.stride = (self.width // self.group) * self.height
        if len(self.raw) != BITMAPS + self.stride * self.count:
            raise ValueError("unsupported FNT layout")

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
        pixels = mask.resize((self.width, self.height), Image.Resampling.LANCZOS).tobytes()
        return pack_pixels(pixels, self.group)

    def render_face(self, face_path):
        px_size = 90 if self.height == 24 else (min(self.width, self.height) - 1) * 4
        font = ImageFont.truetype(str(face_path), px_size)
        font.set_variation_by_axes([DIALOGUE_WEIGHT])
        probe = ImageDraw.Draw(Image.new("L", (self.width * 4, self.height * 4)))
        ref = probe.textbbox((0, 0), "国", font=font)
        return font, (self.height * 4 - ref[1] - ref[3]) // 2
