"""Bake localized lettering into Re-ACT story background cards (v1 ZH export and v2 EN/JP cards)."""
from functools import lru_cache
from pathlib import Path
import os

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont


# --- Constants & Chinese Card Tables ---

WHITE = (255, 255, 255)
BLACK_SHADOW = (1, 1, 1)
RED = (255, 1, 1)
_DIFF_GT3_LUT_RGB = ([0] * 4 + list(range(4, 256))) * 3
_DIM_SHADE_LUT_RGB = [max(1, round(v * 0.216)) for v in range(256)] * 3


OPENING = {
    120: "月姬",
    121: "倘若是场狂梦",
    122: "幻影之夏，血色谎言之夜",
    123: "六号程序异常",
}

CHAPTER = {
    77: (442, "邂逅与再来"),
    78: (452, "阿特拉斯之女"),
    79: (381, "阿特拉斯的炼金术师"),
    80: (357, "酷热，局部有谎言。"),
    81: (387, "高歌吧，汝等如蝇"),
    82: (407, "出战的大小姐们"),
    83: (450, "这下糟了"),
    84: (484, "遥远的别离"),
    85: (400, "怀旧本身已是罪"),
    86: (370, "若在夜里呼唤其名"),
    87: (441, "自称混沌"),
    88: (441, "自称七夜"),
    89: (439, "在剪影之城"),
    90: (322, "战斗吧，我们的○○翡翠"),
    91: (236, "幻影之夏，谎言之王"),
    92: (482, "谎言之王"),
    93: (444, "等天亮以后"),
    94: (459, "幻影之夏"),
    95: (476, "TATARI之夜"),
    96: (483, "闲话月姬"),
    97: (459, "最强之敌"),
    98: (436, "真·最强之敌"),
}

LOCATIONS = {
    33: (13, (541, 393, 638, 442), "公园"),
    34: (14, (224, 389, 640, 439), "高层大厦「神殿」前"),
    39: (19, (198, 389, 638, 440), "高层大厦「神殿」楼顶"),
    54: (20, (353, 386, 640, 440), "远野家地下王国"),
    55: (1, (470, 389, 638, 440), "小巷子"),
    56: (4, (410, 384, 639, 441), "远野家大厅"),
    57: (5, (459, 387, 638, 437), "剪影之城"),
    58: (6, (394, 387, 638, 440), "远野家本馆前"),
}

# The two panels alternate. Each source card has a matching, empty panel in
# another original background, so the lettering can be removed pixel for pixel.
FIRST_CALCULATION = (
    "经度无法衡量它，时间也没有规律。",
    "即便如此，它仍会出现在预定的区间。",
    "麻烦在于，它并非凭空诞生。别寄望于偶然。",
    "看似巧合的事，恰是命数。棋子已全部就位。",
    "走法既已确定，未来便不难推算。",
)
CALCULATIONS = {
    61: (60, 170, FIRST_CALCULATION),
    62: (63, 170, FIRST_CALCULATION),
    63: (62, 22, (
        "我为什么会主动请缨？",
        "那件事发生在西欧的一座山村。",
        "若是需要炼金术师，从布拉格选人就好。",
        "可教会还是来向我们阿特拉斯院求援了。",
    )),
    64: (63, 170, (
        "先限定条件。它容易出现的土地、文化、人口，",
        "再加上对世界局势的模拟。还要把偶然崭露头角的",
        "佼佼者考虑在内。建立两千种左右的模型就够了。",
        "数值齐了就开始吧。不必穷举所有可能。",
    )),
    65: (62, 22, (
        "是我自己举的手。他们说需要计算，",
        "我就想，那便由我来算。",
        "没错，我们必须计算。",
        "那是阿特拉斯炼金术师的根基，也是我们的全部。",
    )),
    66: (63, 170, (
        "优化并缩小候选范围。全球共有十万零两千五百个",
        "区间符合条件。它可能出现的地方就有这么多。",
        "测量气压便能推算台风会在何时、何地形成。",
        "同样，也能大致推算出它出现的先后顺序。",
    )),
    67: (62, 22, (
        "我们的魔术回路匮乏，无法施展依靠魔力的神秘。",
        "正因如此，我们才用唯一能自由支配的头脑",
        "来实现神秘。我们解读星象，解读风向，",
        "解读人心，也解读世界。",
    )),
    68: (63, 170, (
        "问题是，问题是，问题是……对了，",
        "得推测它把什么定为首要条件。",
        "这种现象最初因何而起？它究竟想要什么？",
        "永恒？怎么可能。为什么非得有这种想法？",
    )),
    69: (62, 22, (
        "汇总情报，建起现象的谱系树。",
        "拉普拉斯的恶魔始终附在我们脑中。",
        "我们干涉近乎无限的概率，写出有限的展开式，",
        "从中『读』出『未来』。",
    )),
    70: (63, 170, (
        "永远活着有意义吗？真的有吗？",
        "想让不可能成为可能？",
        "啊，说到底，我们为何执着于身为人类？",
    )),
}

# (first visible card, original glyph rectangle, number)
STATUS = (
    (73, (154, 51, 237, 73), "三"),
    (74, (464, 149, 547, 171), "七"),
    (75, (279, 264, 362, 286), "二"),
    (76, (390, 371, 473, 393), "六"),
)


# --- Font Cache & Region Geometry ---


@lru_cache(maxsize=256)
def _face(path, size, weight):
    face = ImageFont.truetype(str(path), size)
    if weight is not None:
        face.set_variation_by_axes([weight])
    return face


def font(name, size, weight=None):
    return _face(Path(os.environ["WINDIR"]) / "Fonts" / name, size, weight)


def regions(index):
    if index in LOCATIONS:
        return [LOCATIONS[index][1]]
    if index in OPENING:
        return [(0, 270, 640, 292)]
    if index in CHAPTER:
        if index == 91:
            return [(CHAPTER[index][0], 210, 444, 250)]
        return [(CHAPTER[index][0], 210, 583, 250)]
    if index in CALCULATIONS:
        _, y, _ = CALCULATIONS[index]
        return [(150, y + 7, 568, y + 122)]
    if index in (71, 72):
        return [(228, 75, 517, 101)] + ([(226, 224, 519, 251)] if index == 72 else [])
    if 73 <= index <= 76:
        return [rect for first, rect, _ in STATUS if index >= first]
    return []


def shadow_text(draw, position, text, face, fill=WHITE, shadow=BLACK_SHADOW, anchor=None):
    x, y = position
    draw.text((x + 2, y + 2), text, font=face, fill=shadow, anchor=anchor)
    draw.text((x, y), text, font=face, fill=fill, anchor=anchor)


# --- Chapter Frame & Glyph Mask Helpers ---


def _ink_box(image, box, paper):
    crop = image.crop(box)
    blank = Image.new("RGB", crop.size, paper)
    return ImageChops.difference(crop, blank).getbbox()


def _chapter_frame(source, rect, paper):
    """Read the original subtitle frame without depending on title glyphs."""
    # The top border uses a stable anti-aliased gray row on the stock cards.
    # BG93 has no frame, while the two light cards use the darker variant.
    pixels = source.load()
    runs = []
    for x in range(640):
        if pixels[x, 251][0] in (69, 188):
            if not runs or x > runs[-1][1] + 1:
                runs.append([x, x])
            else:
                runs[-1][1] = x
    runs = [run for run in runs if run[1] - run[0] >= 40]
    if not runs:
        return None
    top_run = min(runs, key=lambda run: abs((run[0] + run[1]) / 2 - rect[0]))
    left, right = top_run[0] - 4, top_run[1] + 3
    line = None
    # Use the actual paper sampled from the editable title area.  Sampling the
    # left edge is wrong for BG77, whose outer side rule is on the right and
    # whose background has a slightly different edge value.
    for y in (271, 275, 280):
        xs = [x for x in range(max(0, left - 100), left) if pixels[x, y] != paper]
        if xs:
            line = round(sum(xs) / len(xs))
            break
    return left, right, line


def _render_title_mask(text, face):
    left, top, right, bottom = face.getbbox(text, anchor="ls")
    mask = Image.new("L", (right - left, bottom - top))
    ImageDraw.Draw(mask).text((-left, -top), text, font=face, fill=255, anchor="ls")
    ink = mask.getbbox()
    if ink:
        mask = mask.crop(ink)
        top += ink[1]
        bottom = top + mask.height
    return mask, top, bottom


@lru_cache(maxsize=16)
def _chapter_face(name, target_cap):
    """Choose a face size from its rendered uppercase cap metric."""
    choices = []
    for size in range(18, 80):
        face = font(name, size)
        bbox = face.getbbox("H", anchor="ls")
        choices.append((abs((bbox[3] - bbox[1]) - target_cap), size, face))
    return min(choices, key=lambda choice: (choice[0], choice[1]))[2]


def _condense_chapter_mask(mask, width):
    """Condense a title horizontally while retaining its raster height."""
    if width >= mask.width:
        return mask
    # Work at four times the horizontal resolution before the final LANCZOS
    # reduction.  This keeps the condensed strokes clean at their new width.
    supersampled = mask.resize((mask.width * 4, mask.height), Image.Resampling.BICUBIC)
    return supersampled.resize((width, mask.height), Image.Resampling.LANCZOS)


def _mech_hisui_title(face):
    """Compose BG90's title with the two thin slanted hollow rings."""
    lead, name = "Fight On, Our", "Hisui!"
    lead_mask, top, bottom = _render_title_mask(lead, face)
    name_mask, name_top, name_bottom = _render_title_mask(name, face)
    space = round(face.getlength(" "))
    ring_h = name_bottom - name_top
    ring = fighting_chapter_ring((round(22 * ring_h / 33), ring_h))
    ring_gap = 2
    name_x = lead_mask.width + space + ring.width * 2 + ring_gap + space
    width = name_x + name_mask.width
    title = Image.new("L", (width, bottom - top))
    title.paste(lead_mask, (0, 0), lead_mask)
    ring_y = name_top - top
    title.paste(ring, (lead_mask.width + space, ring_y), ring)
    title.paste(ring, (lead_mask.width + space + ring.width + ring_gap, ring_y), ring)
    title.paste(name_mask, (name_x, name_top - top), name_mask)
    return title, top, bottom


@lru_cache(maxsize=2)
def _stock_five_prefix(index):
    # The localized package painted over the slash on these two cards.
    from io import BytesIO
    try:
        from research.mb2002_catalog import Pack, decode_llif
    except ImportError:
        from mb2002_catalog import Pack, decode_llif

    stock = Path(os.environ.get("MB2002_DATA02", Path(__file__).resolve().parents[1] /
                                ".build/mb2002_iso/MeltyBlood/data02.p"))
    archive = Pack(stock)
    data = archive.read(archive.entries[f"BG{index}.EX3"])
    with Image.open(BytesIO(decode_llif(data) if data.startswith(b"LLIF") else data)) as original:
        return original.convert("RGB").crop((444, 210, 483, 250))


def _paste_subtitle(image, inner, paper, new_left, new_right):
    diff = ImageChops.difference(inner, Image.new("RGB", inner.size, paper))
    bbox = diff.point(_DIFF_GT3_LUT_RGB).getbbox()
    if not bbox:
        return
    ink = inner.crop(bbox)
    x = round((new_left + new_right - ink.width + 1) / 2)
    y = 260 - ink.height // 2
    image.paste(ink, (x, y))


def _draw_extended_frame(image, source, paper, old_left, old_right, new_left, new_right, old_line, new_line):
    draw = ImageDraw.Draw(image)
    src_pixels = source.load()
    if new_line is not None:
        # Locate the actual lower L-corner in the full source frame and clear
        # the old vertical leg FIRST so erasing never punches a notch into the
        # widened subtitle box border when new_left <= old_line + 2.
        probe_x = min(639, old_line + 20)
        leg_rows = [
            y for y in range(300, min(source.height, 420))
            if src_pixels[probe_x, y] != paper and src_pixels[639, y] != paper
        ]
        top, end = (min(leg_rows), max(leg_rows) + 1) if leg_rows else (369, 371)
        if old_line != new_line:
            draw.rectangle((min(old_line, new_line) - 2, 261,
                            max(old_line, new_line) + 2, end - 1), fill=paper)
            # Transfer the AA corner intact. Extend only beyond the corner.
            corner = source.crop((old_line - 2, 261, old_line + 3, end))
            image.paste(corner, (new_line - 2, 261))
            if new_line < old_line:
                for y in range(top, end):
                    draw.line((new_line + 3, y, old_line + 2, y), fill=src_pixels[probe_x, y])

    # The stock cards do not all have both outer horizontal rules.  Restore
    # only the side rules that are present in the full source frame, using the
    # source colors instead of manufacturing a line across an absent side.
    if old_left is not None:
        lx, rx = max(0, old_left - 1), min(639, old_right + 1)
        for y in (259, 260):
            left_color = src_pixels[lx, y]
            right_color = src_pixels[rx, y]
            if left_color != paper:
                draw.line((0, y, new_left - 1, y), fill=left_color)
            if right_color != paper:
                draw.line((new_right + 1, y, 639, y), fill=right_color)

    # Reuse the stock frame's four anti-aliased horizontal colors.
    if paper[0] < 128:
        colors = ((14, 14, 14), (188, 188, 188), (22, 22, 22),
                  (82, 82, 82), (200, 200, 200), (6, 6, 6))
    else:
        colors = ((243, 243, 243), (69, 69, 69), (235, 235, 235),
                  (175, 175, 175), (57, 57, 57), (251, 251, 251))
    draw.line((new_left + 3, 250, new_right - 2, 250), fill=colors[0])
    draw.line((new_left + 4, 251, new_right - 3, 251), fill=colors[1])
    draw.line((new_left + 5, 252, new_right - 3, 252), fill=colors[2])
    draw.line((new_left + 4, 267, new_right - 3, 267), fill=colors[3])
    draw.line((new_left + 3, 268, new_right - 2, 268), fill=colors[4])
    draw.line((new_left + 1, 269, new_right - 1, 269), fill=colors[5])
    # The five-column left cap and the five-pixel right cap include the
    # antialiased corner pixels at both ends of the subtitle box.
    dst_pixels = image.load()
    cap_columns = (
        *((new_left + offset, old_left + offset) for offset in range(5)),
        *((new_right + offset, old_right + offset) for offset in range(-3, 2)),
    )
    for target_x, source_x in cap_columns:
        if 0 <= target_x < image.width and 0 <= source_x < source.width:
            for y in range(250, 270):
                dst_pixels[target_x, y] = src_pixels[source_x, y]

    if new_line is not None:
        image.paste(source.crop((old_line - 1, 259, old_line + 2, 261)), (new_line - 1, 259))


def handwritten_chapter_mask(text):
    font_file = Path(__file__).resolve().parents[1] / "source/fonts/LXGWWenKaiGBLite-Regular.ttf"
    lettering = Image.new("L", (418, 132))
    poses = ((10, 28, 93, -7), (113, 23, 83, 6), (208, 16, 97, -5), (316, 33, 82, 8))
    for character, (x, y, size, angle) in zip(text, poses):
        glyph = Image.new("L", (122, 122))
        face = _face(font_file, size, None)
        ImageDraw.Draw(glyph).text((61, 61), character, font=face, fill=255, anchor="mm")
        angled = glyph.rotate(angle, resample=Image.Resampling.BICUBIC, expand=True)
        ink = angled.crop(angled.getbbox())
        lettering.paste(ink, (x, y))
    return lettering.crop(lettering.getbbox())


def fighting_chapter_mask(text):
    font_file = Path(__file__).resolve().parents[1] / "source/fonts/YouSheBiaoTiHei-Regular.ttf"
    face = _face(font_file, 128, None)
    left, top, right, bottom = face.getbbox(text)
    ink = Image.new("L", (right - left, bottom - top))
    ImageDraw.Draw(ink).text((-left, -top), text, font=face, fill=255)
    shear = 0.16
    extra = round(ink.height * shear)
    ink = ink.transform((ink.width + extra, ink.height), Image.Transform.AFFINE,
                        (1, shear, -extra, 0, 1, 0), Image.Resampling.BICUBIC)
    return ink.crop(ink.getbbox())


def fighting_chapter_ring(size=(22, 33)):
    # Draw the tall, thin title mark at four times its final resolution.
    ink = Image.new("L", (88, 132))
    ImageDraw.Draw(ink).ellipse((0, 1, 74, 130), outline=255, width=6)
    tilt = 24
    ink = ink.transform(ink.size, Image.Transform.AFFINE, (1, 0.24, -tilt, 0, 1, 0),
                        Image.Resampling.BICUBIC)
    return ink.resize(size, Image.Resampling.LANCZOS)


# --- v1 Simplified Chinese Card Renderer ---


def location_label(image, index, picture, label=None):
    donor, rect, text = LOCATIONS[index]
    left, top, right, _ = rect
    border = 416
    source = picture(f"BG{donor:02}")
    # The park and entrance cards soften the scene and dim it under the border.
    shaded_scene = index in (33, 34)
    if shaded_scene:
        source = source.filter(ImageFilter.GaussianBlur(3))
    clean = source.crop(rect)
    shade = clean.crop((0, border - top, clean.width, clean.height))
    if shaded_scene:
        shade = shade.point(_DIM_SHADE_LUT_RGB)
    else:
        shade = Image.new("RGB", shade.size, BLACK_SHADOW)
    clean.paste(shade, (0, border - top))
    blend = Image.new("L", clean.size)
    ImageDraw.Draw(blend).rectangle((4, 4, clean.width - 5, clean.height - 5), fill=255)
    image.paste(clean, (left, top), blend.filter(ImageFilter.GaussianBlur(1.6)))

    if label:
        text = label
        face = font("timesbd.ttf" if text.isascii() else "msgothic.ttc", 114)
    else:
        face = font("NotoSerifSC-VF.ttf", 114, 740)
    x0, y0, x1, y1 = face.getbbox(text)
    ink = Image.new("L", (x1 - x0, y1 - y0))
    ImageDraw.Draw(ink).text((-x0, -y0), text, font=face, fill=255)
    lean = 0.24
    extra = round(ink.height * lean)
    tilted = ink.transform((ink.width + extra, ink.height), Image.Transform.AFFINE,
                           (1, lean, -extra, 0, 1, 0), Image.Resampling.BICUBIC)
    ink = tilted.crop(tilted.getbbox())
    height = 31
    if label and label.isascii() and index in (54, 56, 57):
        # Scale long English captions down around the border before fitting width.
        height = max(20, min(height, round((right - left - 19) * ink.height / ink.width)))
    width = min(round(ink.width * height / ink.height), right - left - 19)
    ink = ink.resize((width, height), Image.Resampling.LANCZOS)
    x, y = 624 - width, 398 + (31 - height) // 2
    shadow = ink.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.8))
    image.paste(BLACK_SHADOW, (x + 2, y + 2), shadow)
    image.paste(WHITE, (x, y), ink)


def localize(index, original, picture):
    """Keep everything outside the lettered regions identical to the original."""
    if not regions(index):
        return original
    if original.mode != "RGB" or original.size != (640, 480):
        raise ValueError(f"Unexpected dimensions or format for BG{index:02}")
    image = original.copy()
    draw = ImageDraw.Draw(image)
    if index in LOCATIONS:
        location_label(image, index, picture)
    elif index in OPENING:
        text = OPENING[index]
        face = font("simfang.ttf", 18)
        step = 25
        start = 320 - (len(text) - 1) * step / 2
        for i, character in enumerate(text):
            draw.text((start + i * step, 281), character, font=face, fill=WHITE, anchor="mm")
    elif index in CHAPTER:
        rect, = regions(index)
        crop = original.crop(rect).convert("L")
        paper = crop.getpixel((0, 0))
        blank = Image.new("L", crop.size, paper)
        editable = Image.new("L", crop.size, 255)
        if index == 90:
            # Keep the original slash, which runs diagonally alongside the first letter.
            ImageDraw.Draw(editable).polygon(((0, 0), (34, 0), (34, 10), (5, 39), (0, 39)), fill=0)
            image.paste((paper,) * 3, rect, editable)
            lead, name = CHAPTER[index][1].split("○○")
            for text, x, width in ((lead, 366, 117), (name, 533, 46)):
                brush = fighting_chapter_mask(text).resize((width, 33), Image.Resampling.LANCZOS)
                image.paste(WHITE, (x, 216), brush)
            ring = fighting_chapter_ring()
            for x in (485, 509):
                image.paste(WHITE, (x, 216), ring)
            return image
        original_ink = ImageChops.difference(Image.composite(crop, blank, editable), blank).getbbox()
        if not original_ink:
            raise ValueError(f"Missing original chapter title ink on BG{index:02}")
        left, top, right, bottom = original_ink
        image.paste((paper,) * 3, rect, editable)
        _, text = CHAPTER[index]
        if index == 83:
            brush = handwritten_chapter_mask(text)
        else:
            if index == 98:
                face = font("NotoSerifSC-VF.ttf", 52, 900)
            else:
                face = font("simhei.ttf", 30)
            x0, y0, x1, y1 = face.getbbox(text)
            brush = Image.new("L", (x1 - x0, y1 - y0))
            ImageDraw.Draw(brush).text((-x0, -y0), text, font=face, fill=255)
        brush = brush.resize((right - left, bottom - top), Image.Resampling.LANCZOS)
        ink = (0, 0, 0) if index in (91, 98) else WHITE
        image.paste(ink, (rect[0] + left, rect[1] + top), brush)
    elif index in CALCULATIONS:
        donor, y, rows = CALCULATIONS[index]
        rect, = regions(index)
        image.paste(picture(f"BG{donor:02}").crop(rect), rect)
        face = font("simhei.ttf", 18)
        if len(rows) > 5 or any(face.getlength(row) > 404 for row in rows):
            raise ValueError(f"BG{index:02} translation exceeds its original panel")
        for i, row in enumerate(rows):
            shadow_text(draw, (155, y + 11 + 22 * i), row, face)
    elif index in (71, 72):
        for i, rect in enumerate(regions(index)):
            image.paste(picture(("BG62", "BG63")[i]).crop(rect), rect)
            text = ("停下。停下。停下。停下。", "快停下。快停下。快停下。快停下。")[i]
            fill, shadow = (WHITE, RED) if i == 0 else (RED, BLACK_SHADOW)
            shadow_text(draw, (rect[0] + 2, rect[1] + 3), text, font("simhei.ttf", 17), fill, shadow)
    else:
        for first, rect, number in STATUS:
            if index < first:
                break
            left, top, right, bottom = rect
            # Reuse the clean tint from the adjoining strip in this same panel.
            strip = original.crop((left, bottom, right, bottom + 4))
            image.paste(strip.resize((right - left, bottom - top), Image.Resampling.BILINEAR), rect)
            shadow_text(draw, (left + 1, top + 11), f"{number}号停止。", font("simhei.ttf", 17), anchor="lm")
    return image


# --- v2 English & Japanese Card Tables & Renderer ---
# V2 keeps the shipped Chinese PNGs byte-for-byte. Reuse their clean donor
# panels and the original title geometry for the other lettering passes.
EN_LOCATIONS = dict(zip(LOCATIONS, (
    "Park", "Outside the Temple Tower", "Temple Tower Rooftop",
    "Tohno Underground Kingdom", "Back Alley", "Tohno Mansion Hall",
    "City of Silhouettes", "Outside Tohno Mansion",
), strict=True))
JP_LOCATIONS = dict(zip(LOCATIONS, (
    "公園", "高層ビル「神殿」前", "高層ビル「神殿」屋上",
    "遠野家地下王国", "路地裏", "遠野家大広間", "影絵の街", "遠野家本館前",
), strict=True))
TITLE_KEYS = ("01_2 02_2 03_3 04_3 05A_3 05B_4 06_3 07A_2 07B_3 08A_1_3 "
              "08B_3 09A_4 09B_3 10_1_3 11_1_3 12_1_3 13A_1_2 13B_1_2 14A_1_3 "
              "14B_1_4 15_1_3 15_3_3").split()
EN_PANELS = {
    61: ("Longitude cannot pin it down. Its timing is erratic.",
         "Yet it appears within a predictable range.",
         "It never comes from nothing. Trust nothing to chance.",
         "Apparent coincidences are fate. The pieces are set.",
         "Once the moves are fixed, the future is easy to predict."),
    63: ("Why did I volunteer?",
         "It happened in a mountain village in Western Europe.",
         "If they needed an alchemist, Prague had plenty.",
         "Yet the Church came to us at Atlas for help."),
    64: ("First, set the parameters. Terrain, culture, population.",
         "Simulate world events. Allow for exceptional people",
         "who happen to emerge. Two thousand models should",
         "suffice. Begin once the figures are in. There is no need",
         "to exhaust every possibility."),
    65: ("I raised my hand. They said it required calculation,",
         "so I thought I would do it myself.",
         "Yes, we must calculate. It is the foundation of",
         "alchemy at Atlas. It is everything we are."),
    66: ("Refine the search. Worldwide, 102,500 zones qualify.",
         "It could appear in any one of them. Air pressure tells",
         "us when and where a typhoon will form. Likewise,",
         "we can estimate the order in which it will appear."),
    67: ("We have too few Magic Circuits to work Mysteries",
         "with magical energy. We use the one thing we can",
         "freely command instead. Our minds. We read the",
         "stars, the wind, the human heart, and the world."),
    68: ("The problem, the problem, the problem... Yes.",
         "I must infer which condition it puts first.",
         "What gave rise to this phenomenon? What does it",
         "want? Eternity? Impossible. Why think that way?"),
    69: ("Gather the facts. Trace the lineage of phenomena.",
         "Laplace's demon inhabits our minds. We intervene",
         "in near-infinite probabilities, write a finite expansion",
         "and read the future in it."),
    70: ("Is there any point in living forever? Really?",
         "To make the impossible possible?",
         "Ah, why are we so attached to being human?"),
}
JP_PANELS = {
    61: ("経度では測れず、時間にも規則性はない。", "それでも予測した範囲内に現れる。",
         "無から生じるものではない。偶然を当てにするな。", "偶然に見えるものこそ必然。駒は揃った。", "手が決まれば未来の計算は容易だ。"),
    63: ("なぜ私は自ら志願したのか。", "西欧の山村で起きた事件だった。",
         "錬金術師ならプラハから選べばいい。", "それでも教会は我々アトラス院に助けを求めた。"),
    64: ("まず条件を限定する。土地、文化、人口、", "そして世界情勢のシミュレート。偶発的に", "現れる傑出した人材も考慮に入れる。",
         "モデルは二千ほどでいい。数値が揃えば開始。", "全ての可能性を尽くす必要はない。"),
    65: ("自分から手を挙げた。計算が必要だというから、", "ならば私が計算しようと思った。", "そう、我々は計算しなければならない。", "それがアトラスの錬金術師の根幹であり全てだ。"),
    66: ("候補を絞る。地球上で条件に合うのは十万二千", "五百区間。それだけの場所に出現し得る。", "気圧から台風の発生時刻と場所が分かるように、", "出現する順序もおおよそ予測できる。"),
    67: ("魔術回路に乏しい我々は魔力による神秘を行使", "できない。だから唯一自由になる頭脳で神秘を", "実現する。星を読み、風を読み、", "人の心を読み、世界を読む。"),
    68: ("問題は、問題は、問題は……そうだ。", "何を第一条件とするかを推測しなければ。", "何がこの現象を生んだのか。何を求めている？", "永遠？　まさか。なぜそんな発想が必要なのか。"),
    69: ("情報を集め、現象の系統樹を作る。", "ラプラスの悪魔は常に我々の脳に宿る。", "無限に近い確率に干渉し有限の展開式を書き、", "そこから『未来』を『読む』。"),
    70: ("永遠に生きる意味はあるのか。本当に？", "不可能を可能にしたい？", "ああ、なぜ我々は人間であることに拘るのか。"),
}


def letter_card(index, source, picture, lang, ui):
    image = source.copy()
    draw = ImageDraw.Draw(image)
    eng = lang == "eng"
    rect = regions(index)[0]
    if index in LOCATIONS:
        location_label(image, index, picture, (EN_LOCATIONS if eng else JP_LOCATIONS)[index])
    elif index in OPENING:
        # Clear the Chinese subtitle band in the package source before drawing (or omitting for EN).
        image.paste(source.getpixel((0, 280)), rect)
        if not eng:
            titles = ("月姫", "狂夢であるなら", "幻影の夏、血の嘘の夜", "第六プログラム異常")
            face = font("YuGothR.ttc", 18)
            step = 7
            text = titles[index - 120]
            widths = [face.getlength(c) for c in text]
            x = 320 - (sum(widths) + step * (len(text) - 1)) / 2
            for c, width in zip(text, widths):
                draw.text((x, 281), c, font=face, fill=WHITE, anchor="lm")
                x += width + step
    elif index in CHAPTER:
        title = ui["chapter.mb" + TITLE_KEYS[index-77]].split(" · ")[1]
        paper = source.getpixel(rect[:2])
        if index == 90:
            rect = (362, 210, 583, 250)
        if not eng:
            area = _ink_box(source, rect, paper)
            if not area:
                raise ValueError(f"Missing original chapter title ink on BG{index:02}")
            image.paste(paper, rect)
            x, y, right, bottom = area
            face = font("YuGothB.ttc", 100)
            mask = Image.new("L", (round(face.getlength(title))+100, 200))
            ImageDraw.Draw(mask).text((30, 0), title, fill=255, font=face)
            mask = mask.crop(mask.getbbox())
            image.paste((0, 0, 0) if index in (91, 98) else WHITE,
                        (rect[0] + x, rect[1] + y),
                        mask.resize((right - x, bottom - y), Image.Resampling.LANCZOS))
        else:
            frame = _chapter_frame(source, rect, paper)
            old_left, old_right, old_line = frame if frame else (None, None, None)
            prefix_area = (max(0, rect[0] - 80), 210, rect[0], 250)
            prefix = None
            prefix_y = 210
            if index in (94, 97):
                prefix = _stock_five_prefix(index)
            else:
                prefix_box = _ink_box(source, prefix_area, paper)
                if prefix_box:
                    prefix = source.crop(prefix_area).crop(prefix_box)
                    prefix_y = min(prefix_y + prefix_box[1], 249 - prefix.height)

            ink_color = (0, 0, 0) if index in (91, 98) else WHITE
            prefix_width = prefix.width if prefix else 0
            gap = 12 if index in (94, 97) else 8
            box_right = 444 if index == 91 else 580
            if index == 90:
                face = _chapter_face("arialbi.ttf", 30)
                mask, top, bottom = _mech_hisui_title(face)
            else:
                font_name, target_cap = {
                    83: ("segoesc.ttf", 27),
                    98: ("timesbd.ttf", 28),
                }.get(index, ("arial.ttf", 27))
                face = _chapter_face(font_name, target_cap)
                mask, top, bottom = _render_title_mask(title, face)

            # Keep the lower L-leg at or beyond its established safe point.
            # The available title width is then used for horizontal
            # condensation, so the cap height stays tied to the prefix.
            minimum_left = 16
            if old_left is not None and old_line is not None:
                minimum_left = max(minimum_left, 36 - old_line + old_left)
            maximum_span = 608 if index == 91 else box_right - minimum_left
            available_width = maximum_span - prefix_width - gap
            if available_width < 1:
                raise ValueError(f"English chapter title has no room on BG{index:02}")
            mask = _condense_chapter_mask(mask, min(mask.width, available_width))
            span = prefix_width + gap + mask.width
            if index == 91:
                span = max(span, 250)
                box_left = round(320 - span / 2)
                box_right = 640 - box_left
            else:
                box_left = (min(old_left, box_right - span)
                            if old_left is not None else box_right - span)
            candidate_line = None if old_line is None else old_line - (old_left - box_left)
            if box_left < minimum_left or (candidate_line is not None and candidate_line < 36):
                raise ValueError(f"English chapter title does not fit BG{index:02}")

            # Keep row 249 clear above the frame, including full descenders.
            baseline = min(243, 249 - top - mask.height)
            new_line = candidate_line

            image.paste(paper, (box_left, 210, 640, 250))
            if frame:
                image.paste(paper, (min(old_left, box_left), 250,
                                    max(old_right, box_right) + 2, 270))
                _draw_extended_frame(image, source, paper, old_left, old_right,
                                     box_left, box_right, old_line, new_line)
                inner = source.crop((old_left + 4, 253, old_right - 3, 267))
                _paste_subtitle(image, inner, paper, box_left, box_right)
            elif index == 93:
                subtitle_area = source.crop((0, 250, 640, 270))
                image.paste(paper, (0, 250, 640, 270))
                _paste_subtitle(image, subtitle_area, paper, box_left, box_right)
            if prefix:
                image.paste(prefix, (box_left, prefix_y))
            image.paste(ink_color, (box_right - mask.width, baseline + top), mask)
    elif index in CALCULATIONS:
        donor, y, _ = CALCULATIONS[index]
        image.paste(picture(f"BG{donor:02}").crop(rect), rect)
        rows = (EN_PANELS if eng else JP_PANELS)[61 if index == 62 else index]
        candidates = (font("arial.ttf" if eng else "msgothic.ttc", size) for size in range(18, 13, -1))
        face = next(f for f in candidates if all(f.getlength(row) <= 404 for row in rows))
        for i, row in enumerate(rows):
            shadow_text(draw, (155, y+21+22*i), row, face, anchor="lm")
    elif index in (71, 72):
        face = font("arial.ttf" if eng else "msgothic.ttc", 17)
        for i, box in enumerate(regions(index)):
            image.paste(picture(("BG62", "BG63")[i]).crop(box), box)
            text = (("Stop. " if not i else "Stop it. ") if eng else ("止まれ。" if not i else "やめろ。")) * 4
            shadow_text(draw, (box[0]+3, box[1]+12), text.strip(), face,
                        RED if i else WHITE, BLACK_SHADOW if i else RED, "lm")
    else:
        face = font("arial.ttf" if eng else "msgothic.ttc", 16)
        for first, box, number in STATUS:
            if index < first:
                break
            left, top, right, bottom = box
            image.paste(source.crop((left, bottom, right, bottom + 4)).resize((right - left, bottom - top)), box)
            text = f"No. {'3726'[first-73]} halt." if eng else f"{number}号停止。"
            shadow_text(draw, (left + 1, top + 10), text, face, anchor="lm")
    return image
