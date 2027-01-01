"""Reletter the Japanese pre-fight move cards using the current command glossary."""

from functools import lru_cache
from math import ceil

import cv2
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFont

from extra_text import MOVES, keyed
from latin_text import narrow_latin
from textures import CHINESE_FACE, encoded, opening


DIRECTORY = "grp/vsdemo_aa/vs_command/jpn/"
ALIASES = {
    "ハイロゥ": "ハイロゥ　（Ａ）",
    "フルール・フリーズ・クルール": "フルール・フリーズ・クルールー",
    "フルール・フリーズ・ミジュワーフ": "フルール・フリーズ・ムシュワーフ",
    "マジック・ザ・ボウ": "マジック・ザ・ポゥ",
    "マルチウェポンサービス": "マルチウエポンサービス",
    "レプリカント・コーディネイター（イド）": "レプリカントコーディネーター（イド）",
    "切り札そのいち": "切り札そのいち（大斬り）",
    "切り札そのに": "切り札そのに（下段掬い）",
    "切り札そのさん": "切り札そのさん（閃鞘・八花鏡）",
    "本気の構え": "本気の構え（閃走・名月）",
    "獣を描く": "獣を挫く",
    "琥珀カバリヤー": "琥珀力バリヤー",
    "空対地おぷぱ": "空対地おぷば",
    "突発的にでる蹴り": "突発的にでる蹴り（閃走・六鹿）",
    "自分でもよくわからない蹴り": "自分でもよくわからない蹴り（閃走・六魚）",
    "青子ムーンソルト": "青子ムーンサルト",
    "鳥を潰切る": "鳥を渦切る",
    "鳥を潰撒く": "鳥を渦撒く",
    "黄泉返りキャットＰ": "黄泉返りキャットＰ（プロフェッサー）",
    "黄泉返りキャットＲ": "黄泉返りキャットＲ（リターンズ）",
}
PREVIEW_ONLY = {
    "お嬢ジャイアントアッパー": "大小姐巨型上勾拳",
    "エンドロール（アーミラリ）": "终幕（浑天仪）",
    "エンドロール（ゲオメトリア）": "终幕（几何）",
    "トライヘルメス・ブラックランド": "三重赫尔墨斯·黑色大地",
    "ヘキサエチル・エーテライト": "六乙基以太光纤",
    "幻視カマイタチ": "幻视镰鼬",
    "当主エルボー": "当主肘击",
    "当主ビーム": "当主光束",
    "Ｓ．Ｏ．Ｓ": "Ｓ．Ｏ．Ｓ",
    "ｚｏｏ！ｚｏｏ！ｚｏｏ！": "ｚｏｏ！ｚｏｏ！ｚｏｏ！",
}


def move_name(source, translations):
    if source in PREVIEW_ONLY:
        return PREVIEW_ONLY[source]
    canonical = ALIASES.get(source, source)
    if canonical in MOVES:
        return MOVES[canonical]
    key, checksum = keyed("move", canonical)
    row = translations.get(key)
    if not row or row["source_hash"] != checksum:
        raise ValueError(f"missing command glossary entry for {source}")
    return " ".join(row["zh"].split())


@lru_cache(maxsize=16)
def _dilate_kernel(size):
    return np.ones((size, size), dtype=np.uint8)


def glyph_masks(label, font, width, height, edge, slant=0):
    label = narrow_latin(label)
    scale = 4
    padding = ceil(edge) + 1
    x0, y0, x1, y1 = font.getbbox(label)
    _, ref_y0, _, ref_y1 = font.getbbox("国")
    ref_h = ref_y1 - ref_y0
    top = min(y0, ref_y0)
    bottom = max(y1, ref_y1)
    source = Image.new("L", (x1 - x0, bottom - top))
    ImageDraw.Draw(source).text((-x0, -top), label, font=font, fill=255)
    target_h = max(1, round(height * source.height / ref_h))
    natural_w = max(1, round(height * source.width / ref_h))
    max_w = max(1, width - 2 * padding - round(target_h * slant))
    # Condense horizontally to fit while preserving uniform row height across every label.
    pixels_wide = min(natural_w, max_w)
    source = source.resize((pixels_wide * scale, target_h * scale), Image.Resampling.LANCZOS)
    if slant:
        skew = round(source.height * slant)
        source = source.transform((source.width + skew, source.height), Image.Transform.AFFINE,
                                  (1, slant, -skew, 0, 1, 0), Image.Resampling.BICUBIC)
    size = (source.width + 2 * padding * scale, source.height + 2 * padding * scale)
    fill = Image.new("L", size)
    fill.paste(source, (padding * scale, padding * scale))
    radius = round(edge * scale) if edge else 0
    if radius > 0:
        # Rectangular dilation matches Pillow's MaxFilter bit-for-bit on zero-padded masks.
        stroke = Image.fromarray(cv2.dilate(np.asarray(fill), _dilate_kernel(2 * radius + 1)))
    else:
        stroke = fill
    target = ((size[0] + scale - 1) // scale, size[1] // scale)
    return tuple(layer.resize(target, Image.Resampling.BOX) for layer in (fill, stroke))


_ALPHA_LUT = [255 if value > 32 else 0 for value in range(256)]
_FACE_LUT = [255 if value >= 150 else 0 for value in range(256)]
_QUANT17_LUT = [round(value / 17) * 17 for value in range(256)]


def build_preview_cards(pack, translations, manifest):
    changes = {}
    font = ImageFont.truetype(str(CHINESE_FACE), 72)
    font.set_variation_by_axes([690])
    name_column = 158
    edge = 1.75
    padding = ceil(edge) + 1
    target_h = 13
    with pack.batch_reader() as get:
        for name, source_rows in manifest.items():
            path = DIRECTORY + name
            image = opening(get(path))
            if image.size != (512, 80):
                raise ValueError(f"unexpected move card size for {name}")
            alpha = image.crop((0, 0, name_column, 80)).getchannel("A").point(_ALPHA_LUT)
            for row in range(4):
                y = row * 20
                row_box = (0, y, name_column, y + 20)
                alpha_row = alpha.crop(row_box)
                has_name = alpha_row.getbbox() is not None
                if has_name != (row < len(source_rows)):
                    raise ValueError(f"move row layout differs in {name}, row {row + 1}")
                if not has_name:
                    continue
                label = move_name(source_rows[row], translations)
                stock = image.crop(row_box)
                stock_face = stock.getchannel("R").point(_FACE_LUT)
                core = ImageChops.multiply(stock_face, alpha_row)
                left, _, _, _ = core.getbbox()
                x = max(0, left - padding)
                fill, stroke = glyph_masks(label, font, name_column - x, target_h, edge, slant=0.22)
                fill = fill.point(_QUANT17_LUT)
                glyph = Image.merge("RGBA", (fill, fill, fill, stroke))
                row_image = Image.new("RGBA", (name_column, 20))
                paste_y = max(0, min(20 - glyph.height, (20 - glyph.height) // 2))
                row_image.paste(glyph, (x, paste_y))
                image.paste(row_image, (0, y))
            changes[path] = encoded(image, "PNG")
    return changes
