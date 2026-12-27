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
