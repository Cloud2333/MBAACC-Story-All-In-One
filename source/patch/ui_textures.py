"""Reletter the stock UI sprites in their original cells and texture formats."""

from functools import lru_cache
from io import BytesIO
from math import ceil
from pathlib import Path

import numpy as np
import cv2
from PIL import Image, ImageDraw, ImageFont

from command_textures import open_bmp, save_bmp
from preview_text import glyph_masks
from textures import CHARACTER_SPRITE, CHARACTERS, CHINESE_FACE, NAME, STAGES, STAGE_SPRITE, encoded, opening


SELECT_IDS = (0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15,
              17, 18, 19, 20, 22, 23, 25, 28, 29, 30, 31, 32, 33, 34, 35, 51)
NEXT_NAME_SPLIT = {
    0: 94, 1: 120, 2: 94, 3: 114, 4: 122, 5: 74, 6: 74, 7: 114, 8: 114, 9: 141,
    10: 121, 11: 137, 12: 142, 13: 108, 14: 116, 15: 116, 17: 112, 18: 75,
    19: 137, 20: 126, 22: 108, 23: 96, 25: 127, 28: 111, 29: 114, 30: 122,
    31: 73, 32: 128, 33: 94, 34: 131, 35: 132, 51: 141, 99: 92,
}
SELECT_STYLE = (
    ((276, 66, 382, 87), "满月模式"),
    ((385, 66, 512, 87), "新月模式"),
    ((276, 98, 382, 119), "半月模式"),
    ((385, 98, 512, 119), "蚀月模式"),
)
STYLE_DESCRIPTIONS = (
    ("重视连段的", "速度型", "盾防持续时间较长", "可回避，可用反转节拍"),
    ("重视单次攻击的", "力量型", "长按A+B+C蓄积魔力", "可用盾防反击"),
    ("操作更简单的", "均衡型", "自动解放，可用反转节拍", "可用自动回路爆发"),
)
BOSS_DESCRIPTION = ("头目风格", "可回避，盾防可持续", "可用反转节拍", "魔术回路自动恢复")
STAGE_SELECT_ROWS = (
    ((1, 2, 3), (176, 320)), ((4, 5, 6), (95, 255)),
    ((7, 8, 9, 10), (191, 270, 400)), ((12, 13, 16, 17), (127, 320, 398)),
    ((18, 19, 20, 21), (112, 207, 303)), ((22, 23, 24), (160, 368)),
    ((25, 26, 27, 28, 29), (144, 221, 303, 412)), ((30, 31, 32), (62, 272)),
    ((34, 35, 36, 37), (78, 157, 286)), ((38, 39, 40, 41), (127, 255, 384)),
    ((42, 43, 44, 45, 46), (111, 207, 302, 414)), ((47, 48, 49, 50, 51), (45, 125, 255, 302)),
    ((52, 53, 54, 55), (110, 240, 319)), ((56, 58, 0), (136, 219)),
)


@lru_cache(maxsize=32)
def fixed_font(path, size):
    return ImageFont.truetype(str(path), size)


def next_name_overhang(index):
    """Kana beyond the split, excluding the stock Roman subtitle."""
    seam = NEXT_NAME_SPLIT[index]
    if index in (1, 51):
        return seam, 8, seam + 6, 15
    if index == 11:
        return seam, 16, seam + 1, 18
    return None


@lru_cache(maxsize=None)
def face(weight, serif):
    path = CHINESE_FACE.with_name("NotoSerifSC-VF.ttf") if serif else CHINESE_FACE
    font = ImageFont.truetype(str(path), 72)
    font.set_variation_by_axes([weight])
    return font


def reletter(image, box, label, *, align="center", weight=590, serif=False, slant=0.16,
             edge=1.5, ink=(255, 255, 255), border=(0, 0, 0), fit_width=False, font=None,
             fit_height=False):
    stock = np.array(image.crop(box))
    alpha = stock[:, :, 3]
    brightness = stock[:, :, :3].min(axis=2)
    core = (alpha >= 80) & (brightness >= 155)
    ys, xs = np.where(core)
    if not xs.size:
        raise ValueError(f"no original glyph pixels in {box}: {label}")
    left, right, top, bottom = int(xs.min()), int(xs.max()) + 1, int(ys.min()), int(ys.max()) + 1
    padding = ceil(edge) + 1
    width = stock.shape[1]
    if align == "left":
        width -= max(0, left - padding)
    elif align == "right":
        width = min(width, right + padding)
    if fit_width:
        width = min(width, right - left + 2 * padding)
    font = font or face(weight, serif)
    y = top - padding
    for height in range(bottom - top, 0, -1):
        fill, stroke = glyph_masks(label, font, width, height, edge, slant)
        if not fit_height:
            break
        # Descenders can extend below the reference glyph. Keep the original
        # scale if a shift alone fits the expanded ink between two guard rows.
        _, first, _, end = stroke.getbbox()
        if end - first <= stock.shape[0] - 2:
            y = max(1 - first, min(y, stock.shape[0] - 1 - end))
            break
    else:
        raise ValueError(f"stage outline does not fit in {box}: {label}")
    # The 2D atlases store fill and edge colors mixed, with coverage in the alpha channel.
    ratio = np.asarray(fill).astype(np.float32)[:, :, None] / 255
    rgb = np.rint(np.asarray(border) + ratio * (np.asarray(ink, dtype=int) - border)).astype(np.uint8)
    glyph = Image.fromarray(np.dstack((rgb, np.asarray(stroke))))
    if align == "left":
        x = max(0, left - padding)
    elif align == "right":
        x = min(stock.shape[1] - glyph.width, right + padding - glyph.width)
    else:
        x = max(0, min((left + right - glyph.width) // 2, stock.shape[1] - glyph.width))
    cleared = stock.copy()
    cleared[alpha > 0] = 0
    layer = Image.new("RGBA", (stock.shape[1], stock.shape[0]))
    layer.paste(glyph, (x, y))
    drawn = np.array(layer)
    coverage = drawn[:, :, 3] > 0
    cleared[coverage] = drawn[coverage]
    image.paste(Image.fromarray(cleared), box[:2])


def save_stock_dds(raw, original, image):
    if raw[84:88] not in (b"DXT2", b"DXT3", b"DXT4", b"DXT5"):
        return encoded(image, "DDS")
    original_pixels = np.asarray(original)
    data = np.array(image)
    changed = np.any(data != original_pixels, axis=2)
    if raw[84:88] in (b"DXT2", b"DXT4"):
        # Reuse all untouched compressed blocks, including their premultiplied RGB.
        alpha = data[:, :, 3:4].astype(np.uint16)
        data[:, :, :3] = (data[:, :, :3].astype(np.uint16) * alpha + 127) // 255
        data[~changed] = original_pixels[~changed]
    height, width = changed.shape
    if height % 4 or width % 4 or len(raw) != 128 + height * width:
        raise ValueError(f"unsupported stock DDS layout: {image.size}")
    blocks = changed.reshape(height // 4, 4, width // 4, 4).any(axis=(1, 3)).ravel()
    stream = BytesIO()
    pixel_format = "DXT3" if raw[84:88] in (b"DXT2", b"DXT3") else "DXT5"
    Image.fromarray(data).save(stream, format="DDS", pixel_format=pixel_format)
    stock_blocks = np.frombuffer(raw[128:], dtype=np.uint8).reshape(-1, 16).copy()
    generated = np.frombuffer(stream.getbuffer()[128:], dtype=np.uint8).reshape(-1, 16)
    stock_blocks[blocks] = generated[blocks]
    return raw[:128] + stock_blocks.tobytes()


def write_sprite(raw, original, image):
    if raw[:4] == b"DDS ":
        return save_stock_dds(raw, original, image)
    if raw[:2] == b"BM":
        _, offset = open_bmp(raw, *original.size, "RGBA")
        return save_bmp(raw, offset, image)
    return encoded(image, "PNG")


def _style_descriptions(image):
    # The engine samples one 144x64 cell per style and player at y=192/256/320.
    # Measure stock horizontal centers first, then clear the full 64px UV tiles
    # (including y=195 overhang and prior x=144..147 spill) and fit every
    # expanded outline into 14px inside a 15px row slot with 2px UV gutters.
    lines = ((196, 210, 224, 238, 253), (258, 273, 288, 302, 316), (323, 338, 352, 366, 381))
    arr = np.asarray(image)
    centers = {}
    for side, (sx0, sx1) in enumerate(((0, 144), (144, 286))):
        for block, heights in enumerate(lines):
            for row, (top, bottom) in enumerate(zip(heights[:-1], heights[1:], strict=True)):
                sub = arr[top:bottom, sx0:sx1]
                core = (sub[:, :, 3] >= 80) & (sub[:, :, :3].min(axis=2) >= 155)
                _, xs = np.where(core)
                if not xs.size:
                    raise ValueError(f"no original style description pixels in {(sx0, top, sx1, bottom)}")
                centers[(side, block, row)] = (int(xs.min()), int(xs.max()) + 1)
    image.paste((0, 0, 0, 0), (0, 192, 286, 384))
    font = face(415, False)
    for side, (left, right) in enumerate(((0, 144), (144, 286))):
        width = right - left
        for block, labels in enumerate(STYLE_DESCRIPTIONS):
            cell = Image.new("RGBA", (width, 64))
            for row, text in enumerate(labels):
                for height in range(14, 8, -1):
                    fill, stroke = glyph_masks(text, font, width - 4, height, 0.5)
                    box = stroke.getbbox()
                    if box and box[2] - box[0] <= width - 4 and box[3] - box[1] <= 14:
                        break
                else:
                    raise ValueError(f"Style description line does not fit: {text}")
                ink = fill.crop(box)
                glyph = Image.merge("RGBA", (ink, ink, ink, stroke.crop(box)))
                c_left, c_right = centers[(side, block, row)]
                x = max(2, min((c_left + c_right - glyph.width) // 2, width - 2 - glyph.width))
                cell.paste(glyph, (x, 2 + 15 * row))
            image.paste(cell, (left, 192 + 64 * block))


def _eclipse_description(image, y, right):
    # The engine samples one 144x64 cell per player. Fit the *outline*
    # before compositing, allowing two pixels of gutter on all four sides.
    cell = Image.new("RGBA", (144, 64))
    for row, text in enumerate(BOSS_DESCRIPTION):
        for height in range(14, 9, -1):
            fill, stroke = glyph_masks(text, face(415, False), 140, height, 0.5)
            box = stroke.getbbox()
            if box and box[3] - box[1] <= 15:
                break
        else:
            raise ValueError(f"Eclipse line does not fit: {text}")
        ink = fill.crop(box)
        glyph = Image.merge("RGBA", (ink, ink, ink, stroke.crop(box)))
        x = 142 - glyph.width if right else 2
        cell.paste(glyph, (x, 2 + 15 * row + (15 - glyph.height) // 2))
    image.paste(cell, (288, y))


def select_images(pack):
    result = {}
    for side in (0, 1):
        key = f"grp/c_sel_aa/csel_name00_{side}.png"
        image = opening(pack.read(key))
        if image.size != (512, 512):
            raise ValueError(f"character selection grid changed: {key}")
        # The stock right-aligned outline spills a few pixels beyond the
        # last occupied column. Keep that gutter clear for slots 32+.
        image.paste((0, 0, 0, 0), (336, 0, 340, 512))
        for slot, index in enumerate(SELECT_IDS):
            x, y = slot // 16 * 168, slot % 16 * 32
            reletter(image, (x, y, x + 168, y + 32), CHARACTERS[index],
                     align="right" if side else "left", weight=690, slant=0.22,
                     edge=2, border=(126, 0, 255))
        result[key] = encoded(image, "PNG")
    key = "grp/c_sel_aa/csel_style00.png"
    image = opening(pack.read(key))
    for box, label in SELECT_STYLE:
        reletter(image, box, label, weight=660, edge=1.5, border=(0, 0, 250),
                 ink=(250, 250, 250), slant=0.18, fit_width=True, fit_height=True)
    _style_descriptions(image)
    _eclipse_description(image, 368, right=False)
    _eclipse_description(image, 432, right=True)
    result[key] = encoded(image, "PNG")
    key = "grp/c_sel_aa/_mapsel_n00.png"
    image = opening(pack.read(key))
    for row, (indices, cuts) in enumerate(STAGE_SELECT_ROWS):
        edges = (0, *cuts, image.width)
        for left, right, index in zip(edges[:-1], edges[1:], indices, strict=True):
            reletter(image, (left, row * 32, right, (row + 1) * 32), STAGES[index], weight=455,
                     border=(0, 76, 250), edge=2.0, slant=0.19, fit_width=True)
    result[key] = encoded(image, "PNG")
    return result


def classic_name_tags(raw):
    image = opening(raw)
    for y, label in ((8, CHARACTERS[14]), (40, CHARACTERS[20]), (72, "莉兹")):
        reletter(image, (74, y + 2, 119, y + 15), label, weight=430, slant=0,
                 ink=(249, 249, 249), edge=0.65, fit_width=True)
    return image


def options_loading(raw):
    image = opening(raw)
    box = (147, 151, 348, 286)
    patch = np.array(image.crop(box))
    white = (patch[:, :, :3].min(axis=2) >= 242) & (patch[:, :, 3] >= 250)
    contours, _ = cv2.findContours(white.astype(np.uint8), cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
    inside = cv2.drawContours(np.zeros_like(white, dtype=np.uint8),
                             [max(contours, key=cv2.contourArea)], 0, 1, cv2.FILLED)
    inside = cv2.erode(inside, np.ones((5, 5), dtype=np.uint8)).astype(bool)
    patch[inside] = (255, 255, 255, 255)
    image.paste(Image.fromarray(patch), box[:2])
    font = fixed_font(CHINESE_FACE.with_name("simkai.ttf"), 22 * 4)
    lines = Image.new("L", (156 * 4, 50 * 4))
    draw = ImageDraw.Draw(lines)
    draw.text((7 * 4, 0), "放松点，", font=font, fill=255, stroke_width=2)
    draw.text((22 * 4, 23 * 4), "慢慢等就好喵", font=font, fill=255, stroke_width=2)
    mask = lines.rotate(24, Image.Resampling.BICUBIC, expand=True)
    mask = mask.resize((mask.width // 4, mask.height // 4), Image.Resampling.LANCZOS)
    ink = Image.new("L", inside.shape[::-1])
    ink.paste(mask, (17, 18))
    if np.any((np.asarray(ink) > 18) & ~inside):
        raise ValueError("localized Options text exceeds the original speech balloon")
    ink = Image.fromarray(np.where(inside, np.asarray(ink), 0))
    image.paste((0, 0, 0, 255), box, ink)
    return encoded(image, "PNG")


def menu_images(pack):
    result = select_images(pack)
    loading = "grp/system/loading_00.png"
    image = opening(pack.read(loading))
    reletter(image, (0, 0, *image.size), "正在载入……", weight=700,
             slant=0.23, edge=1.4, border=(67, 25, 174))
    result[loading] = encoded(image, "PNG")
    key = "grp/option/loading00.png"
    result[key] = options_loading(pack.read(key))
    for key in pack.entries:
        stage = STAGE_SPRITE.fullmatch(key)
        # map_bg01 and map_bg02 are the original companion English title and subtitle.
        if stage and "/bg_name/map_bg00" not in key and "/bgselect/" not in key:
            continue
        match = stage or CHARACTER_SPRITE.fullmatch(key)
        names = STAGES if stage else CHARACTERS
        if not match or (index := int(match[1])) not in names:
            continue
        raw = pack.read(key)
        original = open_bmp(raw, 256, 32, "RGBA")[0] if raw[:2] == b"BM" else opening(raw)
        if not original.getchannel("A").getbbox():
            continue
        image = original.copy()
        box = (0, 0, *image.size)
        options = dict(align="right", slant=0.18, edge=1)
        if "/c_name/jpn/" in key:
            box = (0, 0, NEXT_NAME_SPLIT[index], image.height)
            options.update(align="left", slant=0.15, weight=560, edge=1.35)
        elif "/com_cname/" in key:
            options.update(weight=430, slant=0.22, edge=1.25)
        elif "/bg_name/" in key:
            options.update(serif=True, weight=650, slant=0.12, edge=1.25, fit_height=True)
        reletter(image, box, names[index], **options)
        if "/c_name/jpn/" in key and (overhang := next_name_overhang(index)):
            image.paste((0, 0, 0, 0), overhang)
        result[key] = write_sprite(raw, original, image)
    return result


EX_SPEAKER_NAMES = {
    26: CHARACTERS[26],
    27: "混沌猫姬·黑G666",
    70: "猫姬·布莱克",
    71: "猫姬·诺瓦尔",
    72: "猫姬·施瓦茨",
    73: "猫姬·尼禄",
}
EX_VICTORY_NAME = "NECO CHAOS BLACK G666"


def story_name(raw, label, *, border=(0, 0, 0)):
    original = opening(raw)
    image = original.copy()
    reletter(image, (0, 0, *image.size), label, slant=0.16, weight=660,
             edge=1.75, border=border)
    return write_sprite(raw, original, image)


def story_names(pack):
    result = {}
    for key in pack.entries:
        if match := NAME.fullmatch(key):
            index = int(match[1])
            border = (107, 32, 36) if index == 97 and match[2] == "dds" else (0, 0, 0)
            result[key] = story_name(pack.read(key), CHARACTERS[index], border=border)
    return result


def ex_story_names(pack):
    # Use the native Neco-Arc Chaos tile for the EX speakers' text baseline and canvas.
    template = pack.read("story/st_name/jpn/st_name00_25.dds")
    return {f"story/st_name/jpn/st_name00_{index:02}.dds": story_name(template, label)
            for index, label in EX_SPEAKER_NAMES.items()}


def ex_win_name(pack, label=EX_VICTORY_NAME):
    raw = pack.read("grp/win_aa/win_name/win_name25.dds")
    original = opening(raw)
    image = original.copy()
    italic = fixed_font(CHINESE_FACE.with_name("timesbi.ttf"), 72)
    reletter(image, (0, 0, *image.size), label,
             align="right", slant=0, edge=1.25, font=italic)
    return write_sprite(raw, original, image)


def gakiha_ko_name(pack):
    folder = "grp/roundcall_aa/ko/ko_name/"
    raw = pack.read(folder + "ko_name13.bmp")  # AKIHA VERMILION
    akiha, offset = open_bmp(raw, 256, 24, "RGBA")
    riesbyfe, _ = open_bmp(pack.read(folder + "ko_name30.bmp"), 256, 24, "RGBA")
    # The final G in STRIDBERG shares a few shadow pixels with the preceding R.
    g = riesbyfe.crop((209, 0, 228, 24))
    for y, left in enumerate((7, 5, 3, 2, 2, 1, 1, 1, 0, 0, 0, 1, 1, 2, 3, 4, 5, 5, 7), 3):
        g.paste((0, 0, 0, 0), (0, y, left, y + 1))
    image = Image.new("RGBA", akiha.size)
    image.paste(g, (3, 0))
    image.paste(akiha.crop((3, 0, 76, 24)), (24, 0))
    return save_bmp(raw, offset, image)


def nextstage_player_names(pack):
    font_path = Path(__file__).resolve().parents[1] / "fonts" / "LXGWWenKaiGBLite-Regular.ttf"
    font = fixed_font(font_path, 72)
    result = {}
    for index in SELECT_IDS:
        # map_pn01 contains the separate original Roman-letter name.
        key = f"grp/nextstage_aa/p_name/map_pn00{index:02}.dds"
        raw = pack.read(key)
        original = opening(raw)
        image = original.copy()
        reletter(image, (0, 0, *image.size), CHARACTERS[index],
                 align="right", slant=0.17, edge=1.35, font=font)
        result[key] = write_sprite(raw, original, image)
    return result


def ex_nextstage_names(pack):
    raw = pack.read("grp/nextstage_aa/c_name/jpn/map_cn25.dds")
    original = opening(raw)
    italic = fixed_font(CHINESE_FACE.with_name("timesbi.ttf"), 72)
    seam = NEXT_NAME_SPLIT[25]
    names = {26: (EX_SPEAKER_NAMES[26], "DAMIEN ARMIES"),
             27: (EX_SPEAKER_NAMES[27], EX_VICTORY_NAME)}
    result = {}
    for index, (label, subtitle) in names.items():
        image = original.copy()
        reletter(image, (0, 0, seam, image.height), label, align="left",
                 slant=0.15, weight=560, edge=1.35)
        reletter(image, (seam, 0, image.width, image.height), subtitle, align="left",
                 slant=0, edge=1.15, font=italic)
        result[f"grp/nextstage_aa/c_name/jpn/map_cn{index:02}.dds"] = write_sprite(raw, original, image)
    return result
