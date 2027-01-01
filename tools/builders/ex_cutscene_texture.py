"""Build locale-specific Black G666 PAni lettering archives (JP/EN/ZH)."""

import argparse
from pathlib import Path
import struct
import sys

import cv2
import numpy as np
from PIL import Image, ImageDraw, ImageFont


sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "source/patch"))
from asset_io import sha256_bytes

PAGE_SIZE = (512, 512)
PAGE_BYTES = 512 * 512 * 4
SIGNATURE = (0, 309, 49, 449)
SCALE = 4
JP_ORIG_PAT_SHA256 = "60e04d05da1ad65083975b7632563f33cc22881327e538701ac5e71e4517f795"
ZH_PAT_SHA256 = "073d52a392281af19ac1fcc49613a76bd7c373712d7a95f8633fed53cb2fe77b"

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


def extract_page(pat):
    start = lettering_page(pat)
    return Image.frombytes("RGBA", PAGE_SIZE, pat[start:start + PAGE_BYTES], "raw", "BGRA")


def apply_page(pat, page):
    rgba = page.convert("RGBA")
    if rgba.size != PAGE_SIZE:
        raise ValueError(f"Expected {PAGE_SIZE} lettering page, got {rgba.size}")
    start = lettering_page(pat)
    stop = start + PAGE_BYTES
    return pat[:start] + rgba.tobytes("raw", "BGRA") + pat[stop:]


def _outline_and_seal(stock, fill):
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
    return _outline_and_seal(stock, fill)


def draw_mask_lettering(stock, mask_file):
    """Render a monochrome brush-calligraphy mask with matching white fill, 4px outline, and Kohaku seal."""
    with Image.open(mask_file) as raw:
        mask = raw.convert("L")
    bbox = mask.getbbox()
    if not bbox:
        raise ValueError(f"Empty brush mask: {mask_file}")
    cropped = mask.crop(bbox)
    scale = min((466 * SCALE) / cropped.width, (456 * SCALE) / cropped.height)
    nw, nh = round(cropped.width * scale), round(cropped.height * scale)
    resized = cropped.resize((nw, nh), Image.Resampling.LANCZOS)
    fill = Image.new("L", (PAGE_SIZE[0] * SCALE, PAGE_SIZE[1] * SCALE), 0)
    ox = (PAGE_SIZE[0] * SCALE - nw) // 2 + 12 * SCALE
    oy = (PAGE_SIZE[1] * SCALE - nh) // 2
    fill.paste(resized, (ox, oy))
    guard = np.asarray(fill)[303 * SCALE:455 * SCALE, 0:55 * SCALE]
    if int(guard.max()) != 0:
        raise ValueError(f"Brush lettering overlaps Kohaku signature box: max={int(guard.max())}")
    return _outline_and_seal(stock, fill)


def build_trilang_g_chaos(zh_pat_bytes, jp_page_png, en_mask_png):
    """Return locale-separated JP (bit-exact original), EN (brush calligraphy), and ZH g_chaos.pat bytes."""
    zh_sha = sha256_bytes(zh_pat_bytes)
    if zh_sha != ZH_PAT_SHA256:
        raise ValueError("Unexpected ZH donor g_chaos.pat SHA-256")
    with Image.open(jp_page_png) as raw_jp:
        jp_pat = apply_page(zh_pat_bytes, raw_jp)
    jp_sha = sha256_bytes(jp_pat)
    if jp_sha != JP_ORIG_PAT_SHA256:
        raise ValueError("Reconstructed original Japanese g_chaos.pat SHA-256 mismatch")
    stock = extract_page(jp_pat)
    en_pat = apply_page(jp_pat, draw_mask_lettering(stock, en_mask_png))
    if len({jp_sha, sha256_bytes(en_pat), zh_sha}) != 3:
        raise ValueError("Trilingual g_chaos.pat outputs are not distinct")
    return {"jpn": jp_pat, "eng": en_pat, "zh": zh_pat_bytes}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("original_pat", type=Path)
    parser.add_argument("brush_font", type=Path, help="Ma Shan Zheng Regular")
    parser.add_argument("output_pat", type=Path)
    args = parser.parse_args()
    if args.output_pat.resolve() == args.original_pat.resolve():
        parser.error("write to a separate PAT for verification")
    original = args.original_pat.read_bytes()
    stock = extract_page(original)
    translated = draw_lettering(stock, args.brush_font)
    args.output_pat.write_bytes(apply_page(original, translated))


if __name__ == "__main__":
    main()
