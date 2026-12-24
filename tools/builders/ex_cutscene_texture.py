"""Replace the lettering page in the original Black G666 PAni archive."""

import argparse
from pathlib import Path
import struct

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont


PAGE_SIZE = (512, 512)
PAGE_BYTES = 512 * 512 * 4
SIGNATURE = (0, 309, 49, 449)
SCALE = 4

# The right-to-left brush columns reproduce the timing card's descending layout.
COLUMNS = (
    ("混沌猫也要", ((434, 50, 125, 72, 10), (431, 122, 119, 66, -5),
                    (426, 195, 132, 70, 7), (437, 269, 113, 63, -7),
                    (428, 338, 124, 66, 7))),
    ("对月姬格斗", ((285, 149, 104, 62, 7), (280, 218, 101, 60, -6),
                    (279, 288, 123, 65, 6), (284, 354, 119, 64, -5),
                    (272, 417, 112, 58, 9))),
    ("深信不疑", ((132, 241, 139, 55, 7), (124, 290, 116, 43, -3),
                   (121, 338, 106, 43, 5), (123, 387, 110, 44, -3))),
)


def lettering_page(pat):
    if pat[:8] != struct.pack("<II", 2, 0x01234567):
        raise ValueError("Expected the original PAni version 2 archive")
    atlas, = struct.unpack_from("<I", pat, 0x9c68)
    for index, relative in enumerate(struct.unpack_from("<50I", pat, atlas + 0x1c)):
        name = atlas + 0xe4 + 0x40 * index
        if pat[name:name+32].split(b"\0", 1)[0] != b"chaos_M00.bmp":
            continue
        offset = atlas + relative
        if not relative or len(pat) - offset < PAGE_BYTES:
            break
        return offset
    raise ValueError("Missing Black G666 brush lettering page")


def draw_lettering(stock, font_file):
    brush = ImageFont.truetype(str(font_file), 130 * SCALE)
    fill = Image.new("L", (PAGE_SIZE[0]*SCALE, PAGE_SIZE[1]*SCALE))
    for label, metrics in COLUMNS:
        for char, (x, y, w, h, rotation) in zip(label, metrics, strict=True):
            left, top, right, bottom = brush.getbbox(char)
            glyph = Image.new("L", (right-left, bottom-top))
            ImageDraw.Draw(glyph).text((-left, -top), char, font=brush, fill=255)
            glyph = glyph.crop(glyph.getbbox())
            glyph = glyph.resize((w*SCALE, h*SCALE), Image.Resampling.LANCZOS)
            glyph = glyph.rotate(rotation, Image.Resampling.BICUBIC, expand=True)
            xy = (x*SCALE-glyph.width//2, y*SCALE-glyph.height//2)
            fill.paste(255, (xy[0], xy[1], xy[0]+glyph.width, xy[1]+glyph.height), glyph)

    # Match the pair of broad, slanted brush exclamation marks at the foot.
    draw = ImageDraw.Draw(fill)
    stroke = ((29, 0), (37, 0), (43, 5), (40, 12), (12, 39), (4, 42),
              (0, 39), (12, 27), (24, 15), (26, 6))
    for x, y in ((90, 409), (141, 405)):
        draw.polygon([((x+px)*SCALE, (y+py)*SCALE) for px, py in stroke], fill=255)
        draw.ellipse(((x-1)*SCALE, (y+45)*SCALE, (x+11)*SCALE, (y+52)*SCALE), fill=255)

    diameter = 2 * 4 * SCALE + 1
    outline = cv2.dilate(np.asarray(fill), cv2.getStructuringElement(cv2.MORPH_ELLIPSE,
                                                                     (diameter, diameter)))
    ink = Image.new("RGBA", PAGE_SIZE, (0, 0, 0, 255))
    ink.putalpha(Image.fromarray(outline).resize(PAGE_SIZE, Image.Resampling.LANCZOS))
    white = Image.new("RGBA", PAGE_SIZE, "white")
    white.putalpha(fill.resize(PAGE_SIZE, Image.Resampling.LANCZOS))
    ink.alpha_composite(white)
    ink.paste(stock.crop(SIGNATURE), SIGNATURE[:2])
    return ink


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original_pat", type=Path)
    parser.add_argument("brush_font", type=Path, help="Ma Shan Zheng Regular")
    parser.add_argument("output_pat", type=Path)
    args = parser.parse_args()
    if args.output_pat.resolve() == args.original_pat.resolve():
        parser.error("write to a separate PAT for verification")
    original = args.original_pat.read_bytes()
    start = lettering_page(original)
    stop = start + PAGE_BYTES
    stock = Image.frombytes("RGBA", PAGE_SIZE, original[start:stop], "raw", "BGRA")
    translated = draw_lettering(stock, args.brush_font)
    args.output_pat.write_bytes(original[:start] + translated.tobytes("raw", "BGRA") + original[stop:])


if __name__ == "__main__":
    main()
