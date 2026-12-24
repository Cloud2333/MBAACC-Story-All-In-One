"""Localize baked lettering in Steam's APM cards and command conditions."""

import re
import struct
from collections import Counter
from functools import lru_cache

import cv2
import numpy as np
from PIL import Image, ImageFont

from preview_text import glyph_masks, move_name
from textures import CHARACTERS, CHINESE_FACE


APM_CARD = re.compile(r"apm_com/jpn/apm_com_(\d\d)_([12])p_([012])\.bmp")
APM_NAME_BOX = (7, 342, 153, 369)
APM_MOON_TOP = (110, 354, 153, 369)
APM_MOON_MATTE = (102, 350, 160, 369)
APM_HALF_MOON = 2
# These names end before the moon in both stock player layouts.
APM_MOON_REFERENCES = (0, 2, 5, 6, 18)
APM_FINISHERS = {
    0: "バレルレプリカ", 1: "空想具現化", 2: "第七聖典", 3: "赤主・檻髪",
    4: "開打靠靭琥珀脚", 5: "暗黒翡翠拳", 6: "開打靠靭琥珀脚", 7: "直死の魔眼",
    8: "究極奥義", 9: "ナイトオン　ザ　ブラッドライアー（アンザニティ）",
    10: "武装９９９", 11: "クルーエル・ブラッド", 12: "プルート・ディ・シュヴェスタァ",
    13: "赤主・遍生", 14: "Ｌ・Ｓ・Ｏ（超人姉妹同盟）", 15: "閃鞘・迷獄沙門",
    17: "怒ったんだからっ……！", 18: "ウタカタ", 19: "第七聖典・原罪弾劾",
    20: "ドーン・オブ・ザ・キャット", 22: "スヴィア・ブレイク", 23: "ウタカタ",
    25: "ダスク・オブ・ザ・キャット", 28: "独角・閻浮炎上", 29: "赤主・檻髪",
    30: "正式外典", 31: "天の崩雷", 33: "直死の魔眼　五景崩落",
    34: "Ｌ・Ｓ・Ｏ（超人姉妹同盟）", 35: "開打靠靭琥珀脚", 51: "きおく",
}
APM_SHORT_NAMES = {
    "空想具現化": "空想具现化",
    "ナイトオン　ザ　ブラッドライアー（アンザニティ）": "血之伪夜（失常）",
}
APM_MOVE_Y = (415, 471, 527, 583, 643)
APM_COMMAND_Y = (436, 492, 548, 604, 664)
APM_DUO_CONDITIONS = {
    0: {0: "翡翠", 1: "琥珀", 3: "翡翠", 4: "琥珀"},
    1: {1: "翡翠", 2: "琥珀", 3: "翡翠", 4: "琥珀"},
    2: {0: "翡翠", 1: "琥珀", 3: "翡翠", 4: "琥珀"},
}
SMALL_CONDITIONS = (
    (32, (32, 112, 192, 272, 352, 432), ("命中时", "抓取中", "设置后", "着地时", "BE蓄满时")),
    (48, (32, 112, 224), ("防御中", "后撤中")),
)
BADGES = (
    (0, (0, 48, 112, 176, 272, 368, 432, 496),
     ("空中可", "可按住", "可追加输入", "消耗100%魔力", "消耗150%魔力", "转入A", "转入B")),
    (24, (0, 48, 128, 256, 320, 432), ("在空中", "防御中", "后撤中", "近身时", "空中近身时")),
    # The half-moon condition is a second stock UV (48,48,64,24) inside the 112px label.
    # Keep both parts independent so sampling the suffix cannot include the preceding 或.
    (48, (0, 48, 112, 240, 448), ("MAX或", "HEAT时", "BLOOD HEAT时", "MAX、HEAT或BLOOD HEAT时")),
    (72, (0, 256, 512), ("BLOOD HEAT时地面EX盾防成功", "BLOOD HEAT时空中EX盾防成功")),
    (120, (0, 96, 208), ("靠近匕首时", "可空中受身时")),
)


def open_bmp(raw, width, height, mode):
    channels = len(mode)
    offset = struct.unpack_from("<I", raw, 10)[0]
    size = width * height * channels
    layout = struct.unpack_from("<iiHHI", raw, 18)
    if raw[:2] != b"BM" or layout != (width, height, 1, channels * 8, 0) or len(raw) < offset + size:
        raise ValueError(f"unsupported command BMP layout {layout}")
    if width * channels % 4:
        raise ValueError("unexpected padded command BMP rows")
    pixel_mode = {"RGB": "BGR", "RGBA": "BGRA"}[mode]
    return Image.frombytes(mode, (width, height), raw[offset:offset + size], "raw", pixel_mode, 0, -1), offset


def save_bmp(raw, offset, image):
    pixel_mode = {"RGB": "BGR", "RGBA": "BGRA"}[image.mode]
    pixels = image.tobytes("raw", pixel_mode, 0, -1)
    return raw[:offset] + pixels + raw[offset + len(pixels):]


def command_fonts():
    fonts = {}
    for weight in (430, 500, 560):
        font = ImageFont.truetype(str(CHINESE_FACE), 72)
        font.set_variation_by_axes([weight])
        fonts[weight] = font
    return fonts


def apm_ink(pixels, red, *, threshold):
    r, g, b = pixels.transpose(2, 0, 1).astype(np.int16)
    white = (g >= threshold) & (abs(g - b) <= 2) & (abs(r - b) <= 4)
    if red:
        white |= (r >= 40) & (r >= g + 20) & (abs(g - b) <= 3)
    return white


def apm_glyph_box(mask):
    points = cv2.findNonZero(mask.astype(np.uint8))
    if points is None:
        raise ValueError("expected original APM lettering")
    x, y, w, h = cv2.boundingRect(points)
    return x, y, x + w, y + h


def letter_apm(image, bounds, lines, fonts, *, right=False, red=False, donors=(), backing=None):
    patch = image.crop(bounds)
    pixels = np.asarray(patch)
    core = apm_ink(pixels, red=False, threshold=125)
    x0, y0, x1, y1 = apm_glyph_box(core)
    is_name = bounds[1] == 342
    is_pair = len(lines) == 2
    edge = 2 if is_name or red else 1
    kernel = np.ones((5, 5), dtype=np.uint8)
    erase_threshold = 108 if is_name else 72
    mask = cv2.dilate(apm_ink(pixels, red, threshold=erase_threshold).astype(np.uint8), kernel)
    cleared = pixels.copy()
    if donors:
        first, second = (np.asarray(donor.crop(bounds)) for donor in donors)
        clean = (np.all(first == second, axis=2) &
                 ~cv2.dilate(apm_ink(first, red, threshold=95).astype(np.uint8), kernel).astype(bool))
        # Recover matched violet artwork exactly wherever both stock moon cards show it.
        restore = clean & mask.astype(bool) & (first[:, :, 2] > first[:, :, 1])
        cleared[restore] = first[restore]
        mask[restore] = 0
    cleared = Image.fromarray(cv2.inpaint(cleared, mask, 2, cv2.INPAINT_NS)).convert("RGBA")
    if backing is not None:
        box, pixels = backing
        cleared.paste(Image.fromarray(pixels), (box[0] - bounds[0], box[1] - bounds[1]))

    weight = 560 if is_name else 500 if is_pair else 430
    line_boxes = [(x0, y0, x1, y1)]
    if is_pair:
        split = (y0 + y1) // 2
        line_boxes = [apm_glyph_box(core[:split]), apm_glyph_box(core[split:])]
        x, top, end, bottom = line_boxes[1]
        line_boxes[1] = (x, top + split, end, bottom + split)
    for label, (left, top, end, bottom) in zip(lines, line_boxes, strict=True):
        padding = edge + 1
        if is_name:
            target_h = 22
            anchor_left = left
            available = patch.width - anchor_left + padding
        elif is_pair:
            target_h = 10
            anchor_left = left
            available = patch.width - anchor_left + padding
        else:
            target_h = 14
            anchor_end = 139
            anchor_left = 7
            available = (anchor_end + padding) if right else (patch.width - anchor_left + padding)
        fill, stroke = glyph_masks(label, fonts[weight], available, target_h, edge)
        glyph = Image.new("RGBA", fill.size, (110, 0, 0) if red else (0, 0, 0))
        glyph.putalpha(stroke)
        white = Image.new("RGBA", fill.size, (255, 255, 255))
        white.putalpha(fill)
        glyph.alpha_composite(white)
        if not is_name and not is_pair:
            x = anchor_end + padding - glyph.width if right else anchor_left - padding
            y_pos = max(0, min(patch.height - glyph.height, (patch.height - glyph.height) // 2))
        else:
            x = end + padding - glyph.width if right else left - padding
            y_pos = max(0, min(patch.height - glyph.height, (top + bottom - glyph.height) // 2))
        cleared.alpha_composite(glyph, (x, y_pos))
    image.paste(cleared.convert("RGB"), bounds[:2])


def apm_moon_reference(card):
    samples = np.array([
        [card(f"apm_com/jpn/apm_com_{character:02}_{player}p_{moon}.bmp")[1].crop(APM_MOON_TOP)
         for character in APM_MOON_REFERENCES for player in (1, 2)]
        for moon in range(3)
    ], dtype=np.float64)
    # The Half-Moon cap leaves the other phases' crowns mostly exposed.
    # Fit the stock phase colors over those exposed pixels.
    centered = samples - samples.mean(axis=1, keepdims=True)
    exposed = samples[APM_HALF_MOON]
    base = centered[APM_HALF_MOON]
    energy = np.square(base).sum(axis=(0, 3))
    transmission = (centered * base).sum(axis=(1, 4)) / np.maximum(energy, 1)
    transmission = np.clip(transmission, 0, 1)
    foreground = np.median(samples - transmission[:, None, :, :, None] * exposed, axis=1)
    return transmission, foreground


def letter_apm_name(image, character, player, moon, donors, card, fonts, reference):
    name = "远野秋叶（制服）" if character == 29 else CHARACTERS[character]
    if character in APM_MOON_REFERENCES:
        # The stock names leave the entire cap unobstructed on these cards.
        letter_apm(image, APM_NAME_BOX, [name], fonts, donors=donors,
                   backing=(APM_MOON_TOP, np.asarray(image.crop(APM_MOON_TOP))))
        return

    transmission, foreground = reference
    phases = iter(donors)
    japanese = [image if style == moon else next(phases) for style in range(3)]
    english = {
        style: card(f"apm_com/eng/apm_com_{character:02}_{player}p_{style}.bmp")[1]
        for style in {moon, APM_HALF_MOON}
    }
    exposed = np.array([card.crop(APM_MOON_MATTE) for card in
                        (japanese[APM_HALF_MOON], english[APM_HALF_MOON])])
    # Name strokes are neutral, while the portrait matte carries color.
    chroma = exposed.max(axis=-1) - exposed.min(axis=-1)
    y, x = np.indices(chroma.shape[1:])
    matte = exposed[chroma.argmax(axis=0), y, x]
    covered = (chroma.max(axis=0) <= 2).astype(np.uint8)
    covered = cv2.dilate(covered, np.ones((3, 3), dtype=np.uint8))
    matte = cv2.inpaint(matte, covered, 2, cv2.INPAINT_NS)
    left, top, right, bottom = APM_MOON_TOP
    matte_left, matte_top = APM_MOON_MATTE[:2]
    base = matte[top - matte_top:bottom - matte_top, left - matte_left:right - matte_left]
    restored = np.rint(base * transmission[moon, :, :, None] + foreground[moon])
    restored = np.clip(restored, 0, 255).astype(np.uint8)
    # Keep stock pixels whenever either language has an unobstructed copy.
    colors = np.array([card.crop(APM_MOON_TOP) for card in (image, english[moon])],
                      dtype=np.int16)
    y, x = np.indices(restored.shape[:2])
    distance = np.max(abs(colors - restored), axis=-1)
    nearest = colors[distance.argmin(axis=0), y, x]
    colored = colors[0].max(axis=-1) - colors[0].min(axis=-1) > 2
    covered_top = covered[top - matte_top:bottom - matte_top, left - matte_left:right - matte_left]
    shared = np.all(colors[0] == colors[1], axis=-1) & colored & ~covered_top.astype(bool)
    clean = (distance.min(axis=0) <= 2) | shared
    restored[clean] = nearest[clean]
    letter_apm(image, APM_NAME_BOX, [name], fonts, donors=donors,
               backing=(APM_MOON_TOP, restored))


def build_apm_cards(pack, translations, rows, *, characters=None, fonts=None):
    if fonts is None:
        fonts = command_fonts()
    # Neighbouring cards share the three Japanese and three English phase originals.
    @lru_cache(maxsize=12)
    def card(path):
        raw = pack.read(path)
        image, offset = open_bmp(raw, 160, 720, "RGB")
        return raw, image, offset

    moons = apm_moon_reference(card)
    changes = {}
    for path in pack.entries:
        match = APM_CARD.fullmatch(path)
        if not match:
            continue
        character, player, moon = map(int, match.groups())
        if characters is not None and character not in characters:
            continue
        moves = list(rows[f"vs_com{character:02}_{moon}.png"])
        if character == 4:
            moves[3:] = ["暗黒翡翠拳"]
        if character == 29 and moon == 2:
            moves[2] = "月を焦がす"
        if len(moves) > 4:
            raise ValueError(f"too many APM move rows for {path}")
        moves.extend([None] * (4 - len(moves)))
        moves.append(APM_FINISHERS[character])
        raw, original, offset = card(path)
        image = original.copy()
        donors = [card(f"apm_com/jpn/apm_com_{character:02}_{player}p_{style}.bmp")[1]
                  for style in range(3) if style != moon]
        letter_apm_name(image, character, player, moon, donors, card, fonts, moons)
        for row, (y, source) in enumerate(zip(APM_MOVE_Y, moves)):
            if source is None:
                continue
            label = APM_SHORT_NAMES.get(source) or move_name(source, translations)
            red = row == 4 or (character == 4 and row == 3)
            letter_apm(image, (7, y, 153, y + 21), [label], fonts,
                       right=player == 1, red=red, donors=donors)
        if character == 4:
            for row, name in APM_DUO_CONDITIONS[moon].items():
                y = APM_COMMAND_Y[row]
                letter_apm(image, (7, y + 2, 39, y + 34), [name, "操作时"], fonts)
        changes[path] = save_bmp(raw, offset, image)
    expected = (len(characters) if characters is not None else len(APM_FINISHERS)) * 6
    if len(changes) != expected:
        raise ValueError("APM cards are missing from the stock archive")
    return changes


def letter_condition(image, box, label, fonts, matte, *, boxed=False, target_h=None):
    x0, y0, x1, y1 = box
    stock = np.array(image.crop(box))
    alpha = stock[:, :, 3]
    distance = np.max(abs(stock[:, :, :3].astype(np.int16) - matte), axis=2)
    core = (alpha >= 125) & (distance >= 65)
    left, top, right, bottom = apm_glyph_box(core)
    tint = (255, 255, 255)
    if boxed:
        inks = Counter(map(tuple, stock[:, :, :3][(alpha == 255) & core]))
        tint = inks.most_common(1)[0][0]
    height = target_h if target_h is not None else (bottom - top)
    fill, edge = glyph_masks(label, fonts[430 if boxed else 560], x1 - x0,
                             height, 0 if boxed else 0.75, slant=0.24)
    # The stock atlas stores feathered alpha separately from the RGB ink/matte blend.
    coverage = np.asarray(fill).astype(np.float32)[:, :, None] / 255
    rgb = np.rint(np.asarray(matte) + coverage * (np.asarray(tint, dtype=int) - matte)).astype(np.uint8)
    glyph = Image.fromarray(np.dstack((rgb, np.asarray(edge))))
    x = min(max(0, (left + right - glyph.width) // 2), x1 - x0 - glyph.width)
    y = max(0, min((y1 - y0) - glyph.height, (top + bottom - glyph.height) // 2))
    layer = Image.new("RGBA", (x1 - x0, y1 - y0), (*matte, 0))
    layer.paste(glyph, (x, y))
    # Trim to the sprite's own text area and keep its frame and UV gutters byte-for-byte.
    active = (distance > 0) | (alpha > 0)
    rendered = np.array(layer)
    mask = active | (rendered[:, :, 3] > 0)
    stock[mask] = rendered[mask]
    image.paste(Image.fromarray(stock), (x0, y0))


def build_command_conditions(pack, *, fonts=None):
    changes = {}
    if fonts is None:
        fonts = command_fonts()
    for page, rows in ((0, SMALL_CONDITIONS), (2, BADGES)):
        path = f"grp/command/sys_com0{page}.bmp"
        raw = pack.read(path)
        image, offset = open_bmp(raw, 512, 256, "RGBA")
        for y, edges, labels in rows:
            for left, right, label in zip(edges[:-1], edges[1:], labels, strict=True):
                if page == 0:
                    box = (left, y, right, y + 16)
                    matte = (33, 34, 49)
                    target_h = 14
                elif y == 0:
                    box = (left + 3, y + 4, right - 3, y + 19)
                    matte = image.getpixel((left + 1, y + 2))[:3]
                    target_h = 12
                else:
                    # HEAT starts at x49 in the shared stock glyph strip. Its
                    # left side is ink, not a gutter between two badges.
                    inset = 0 if y == 48 and left == 48 else 2
                    box = (left + inset, y + 3, right - 2, y + 21)
                    matte = (31, 65, 210)
                    target_h = 15
                letter_condition(image, box, label, fonts, matte,
                                 boxed=page == 2 and y == 0, target_h=target_h)
        changes[path] = save_bmp(raw, offset, image)
    return changes
