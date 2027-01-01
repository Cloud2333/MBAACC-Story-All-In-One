"""Build the eight non-stock English MBAC plates and review the extended stages."""
import argparse
from functools import lru_cache
from pathlib import Path
import sys

import cv2
from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import default_game_dir
from filepac import PackPool
from prepare_stage_titles import english_titles
from textures import opening
from ui_textures import write_sprite

GAME = default_game_dir()
OUTPUT = ROOT / ".build/work/legacy_arcades_v2"
FONTS = Path("C:/Windows/Fonts")
STORY = "story/st_name"
MAP = "grp/nextstage_aa/c_name"
MAP_NAMES = {26: "DAMIEN ARMIES", 27: "NECO CHAOS BLACK G666"}
STORY_NAMES = {26: "DAMIEN ARMIES", 27: "BLACK G666",
               70: "NECO-ARC BLACK", 71: "NECO-ARC NOIR",
               72: "NECO-ARC SCHWARZ", 73: "NECO-ARC NERO"}
STAGES = (11, 14, 15, 33, 55, 57, 58, *range(68, 85))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def ink_box(image):
    pixels = np.asarray(image)
    y, x = np.where((pixels[:, :, :3].min(axis=2) >= 155) & (pixels[:, :, 3] >= 80))
    return int(x.min()), int(y.min()), int(x.max()) + 1, int(y.max()) + 1


@lru_cache(maxsize=2)
def _plate_font(japanese: bool):
    face = FONTS / ("YuGothB.ttc" if japanese else "arialbd.ttf")
    with TTFont(face, fontNumber=0) as file:
        cmap = frozenset(file.getBestCmap())
    return ImageFont.truetype(str(face), 144), cmap


@lru_cache(maxsize=4)
def _ellipse_kernel(radius: int):
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * radius + 1,) * 2)


def extra_plate(template, label, *, japanese=False):
    """Use the white ink bounds of the DDS, independent of the font's em/ascenders."""
    story = template.size == (128, 32)
    require(story or template.size == (256, 32), template.size)
    font, cmap = _plate_font(japanese)
    require(all(ord(ch) in cmap for ch in label), label)
    left, top, _, bottom = ink_box(template)
    height = bottom - top
    # Keep the next-stage left bearing and the native story centre. Condense
    # the entire slanted run, so longer names also have a shallower slant.
    scale = 6
    # The stage name has more tracking and a wider word gap than the story tile.
    if not story:
        label = label.replace(" ", "  ")
    weight, tracking = (1, 0) if japanese else (2, 5)
    ink = Image.new("L", (len(label) * 180, 200))
    draw = ImageDraw.Draw(ink)
    pen = 8
    for char in label:
        draw.text((pen, 4), char, font=font, fill=255, stroke_width=weight)
        pen += font.getlength(char) + tracking
    ink = ink.crop(ink.getbbox())
    slant = .18 if japanese else .21
    skew = round(ink.height * slant)
    ink = ink.transform((ink.width + skew, ink.height), Image.Transform.AFFINE,
                        (1, slant, -skew, 0, 1, 0), Image.Resampling.BICUBIC)
    ink = ink.crop(ink.getbbox())
    maximum = 121 if story else 196
    width = min(maximum, round(ink.width * height / ink.height * (1 if story else .77)))
    x = (template.width - width) // 2 if story else left
    run = ink.resize((width * scale, height * scale), Image.Resampling.LANCZOS)
    mask = Image.new("L", (template.width * scale, template.height * scale))
    mask.paste(run, (x * scale, top * scale))
    # The black outline has constant thickness in screen pixels, even when the
    # white glyphs have to be compressed to fit the 128-pixel speaker gutter.
    radius = 12 if story else 10
    edge = Image.fromarray(cv2.dilate(np.asarray(mask), _ellipse_kernel(radius)))
    fill, alpha = (layer.resize(template.size, Image.Resampling.BOX) for layer in (mask, edge))
    return Image.merge("RGBA", (fill, fill, fill, alpha))


def stages(output, art, graphics):
    folder = art / "grp/bgselect"
    common_base = output / "common/base"
    has_staged_titles = common_base.is_dir()
    require({p.name for p in folder.glob("chr_stsel*.dds")} ==
            {f"chr_stsel{i:02}.dds" for i in STAGES}, "stage inventory")
    originals = []
    for i in STAGES:
        key = f"grp/bgselect/stsel_en/chr_stsel_en{i:02}.dds"
        raw = (folder / f"chr_stsel{i:02}.dds").read_bytes()
        expected = english_titles(graphics, i)[key] if has_staged_titles else (ROOT / "extra" / key).read_bytes()
        require(raw == expected, key)
        # The English title and subtitle use 01 and 02. 00 is the JP/ZH slot.
        images = []
        for prefix, suffix, size in (("01", "dds", (256, 32)), ("02", "png", (128, 16))):
            key = f"grp/nextstage_aa/bg_name/map_bg{prefix}{i:02}.{suffix}"
            staged_path = common_base / key
            data = staged_path.read_bytes() if staged_path.is_file() else (ROOT / "extra" / key).read_bytes()
            if prefix == "01" and key in graphics.entries:
                require(data == graphics.read(key), key)
                originals.append(i)
            image = opening(data)
            require(image.size == size and image.getbbox(), key)
            images.append(image)
        select = opening(raw)
        require(select.size == (256, 32) and select.getbbox(), i)
        yield i, select, *images
    print("Verified 24 stage selections and 24 English title/subtitle pairs. Stock map_bg01:", originals)


def build(game, output, verify=False, *, packs=None):
    packs = PackPool.coerce(packs)
    p3, p7 = (packs.open(game / path) for path in ("0003.p", "0007.p"))
    with p3.batch() as graphics, p7.batch() as story:
        _build(output, verify, graphics, story)


def _build(output, verify, p3, p7):
    art = output / "eng/mbac/art"
    rows = list(stages(output, art, p3))
    sheet = Image.new("RGBA", (980, 1250), "#1c273c")
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.truetype(str(FONTS / "segoeuib.ttf"), 16)

    def title(x, y, text):
        draw.text((x, y), text, font=font, fill="#acd7ff", anchor="lm")

    def plate(x, y, image):
        sheet.alpha_composite(image.resize((image.width*2, image.height*2), Image.Resampling.NEAREST), (x, y))

    for story, pack, folder, stem, donor, names in (
        (True, p7, STORY, "st_name00_", 25, STORY_NAMES),
        (False, p3, MAP, "map_cn", 3, MAP_NAMES),
    ):
        raw = pack.read(f"{folder}/eng/{stem}{donor:02}.dds")
        original = opening(raw)
        orig_y_bounds = ink_box(original)[1::2]
        require(raw[84:88] == b"DXT5", stem)
        title(16 if story else 413, 22, f"{stem}{donor:02}   /   Steam")
        plate(131 if story else 440, 37, original)
        if story:
            # The game's 16 slot is absent. Boss Rush takes it from 03.
            akiha = opening(pack.read(f"{STORY}/eng/st_name00_03.dds"))
            require(ink_box(akiha)[1::2] == orig_y_bounds, "story baseline")
            title(413, 290, "st_name00_03   /   Steam (Boss Rush 16)")
            plate(440, 308, akiha)
        for row, (i, label) in enumerate(names.items()):
            key = f"{stem}{i:02}.dds"
            require(f"{folder}/eng/{key}" not in pack.entries, f"Native plate available: {key}")
            sprite = extra_plate(original, label)
            data = write_sprite(raw, original, sprite)
            path = art / folder / key
            if not verify:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(data)
            require(path.read_bytes() == data and data[:128] == raw[:128], path)
            decoded = opening(data)
            require(decoded.size == original.size and decoded.getbbox(), path)
            require(ink_box(decoded)[1::2] == orig_y_bounds, (path, ink_box(decoded)))
            y = 105 + 68 * row
            title(16 if story else 413, y + 32, str(i))
            plate(131 if story else 440, y, decoded)
    for x, label in ((16, "ID"), (82, "Stage select"), (404, "English title   /   map_bg01"),
                     (760, "Subtitle   /   map_bg02")):
        title(x, 538, label)
    for row, (i, select, card, subtitle) in enumerate(rows):
        y = 558 + row * 28
        title(16, y + 16, str(i))
        for x, im in ((82, select), (404, card), (760, subtitle)):
            sheet.alpha_composite(im, (x, y + (32 - im.height) // 2))
    review = output / "review_eng_extra_art.png"
    sheet_rgb = sheet.convert("RGB")
    if not verify:
        sheet_rgb.save(review)
    with Image.open(review) as actual:
        require(actual.tobytes() == sheet_rgb.tobytes(), review)
    print("Verified 6 story plates, 2 next-stage plates and", review)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    build(args.game, args.output, args.verify_only)
