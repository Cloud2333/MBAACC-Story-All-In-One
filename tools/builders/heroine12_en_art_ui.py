"""Heroine12 English title art, palace map, encounters and battle controls.

Run with python -B tools/builders/heroine12_en_art_ui.py to export the standalone
comparison set. render_part1 accepts the directory that will contain hub/ and
image/. All coordinates refer to the original, unscaled game textures.
"""
from functools import lru_cache
from io import BytesIO
import json
import math
from pathlib import Path
import sys

import cv2
import numpy as np
from PIL import Image, ImageColor, ImageDraw, ImageFilter, ImageFont

PATCH = str(Path(__file__).resolve().parents[2] / "source/patch")
if PATCH not in sys.path:
    sys.path.insert(0, PATCH)
from asset_io import sha256_bytes


# --- UI Catalog & Image Primitives ---

ROOT = Path(__file__).resolve().parents[2]
SITE = ROOT / ".build/tmfools2013/site"
WORK = ROOT / ".build/work/heroine12_v2"
COPY = ROOT / "source/content/eng/heroine12"
JP, ZH = (WORK / lang / "heroine12" for lang in ("jpn", "zh"))
ROWS = json.loads((COPY / "image_text_plan.json").read_text("utf-8"))["images"]
CATALOG = json.loads((COPY / "ui_and_hub.json").read_text("utf-8"))
REPO_FONTS = ROOT / "source/fonts"
FONTS = Path("C:/Windows/Fonts")
AA = 4
CLOCKS = (109, 115, 45, 65, 81, 9, 107, 67, 42, 106, 58, 62)
SKY = (82, 114, 55, 104, 23, 86, 71, 4)
ILLUSTRATED = (1, 105, 118, 22)
FIGHTERS = (97, 56, 89, 20, 33)
BUTTONS = (73, 48, 103, 32, 59, 78, 93, 36, 24)
SPECIAL = (51, 29, 54, 98, 41, 69, 112, 113)
HUB = tuple(range(120, 138))
ORDER = HUB + FIGHTERS + BUTTONS + CLOCKS + SKY + ILLUSTRATED + SPECIAL
PART1_PATHS = frozenset(ROWS[i]["path"] for i in ORDER)


def source_path(i, root=JP):
    row = ROWS[i]
    if root == JP:
        cand = SITE / row["original"]
        if cand.is_file():
            return cand
    elif root == ZH:
        cand = ROOT / "extra/heroine12" / row["path"]
        if cand.is_file():
            return cand
    return root / row["path"]


@lru_cache(None)
def source(i, root=JP):
    row = ROWS[i]
    path = source_path(i, root)
    data = path.read_bytes()
    if root == JP and sha256_bytes(data) != row["jp_sha256"]:
        raise ValueError(f"Unexpected JP plate for row {i}: {path}")
    if root == ZH and row.get("zh_sha256") and sha256_bytes(data) != row["zh_sha256"]:
        raise ValueError(f"Unexpected ZH plate for row {i}: {path}")
    with Image.open(BytesIO(data)) as im:
        return im.copy()


@lru_cache(None)
def plate(name):
    with Image.open(SITE / name) as im:
        return np.asarray(im.convert("RGB"))


def array(i, root=JP):
    return np.array(source(i, root))


def u8(a):
    return np.clip(a + .5, 0, 255).astype(np.uint8)


def blend(a, b, mask):
    f = np.clip(mask.astype(np.float32), 0, 1)[..., None]
    return u8(a * (1 - f) + b * f)


def blur(a, radius):
    return cv2.GaussianBlur(a, (0, 0), radius)


@lru_cache(maxsize=64)
def _ellipse_kernel(radius):
    w = radius * 2 + 1
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (w, w))


@lru_cache(maxsize=64)
def _opacity_lut(opacity):
    return [min(255, n * opacity) for n in range(256)]


@lru_cache(maxsize=1)
def _grid_600x800():
    y, x = np.mgrid[:600, :800]
    y.setflags(write=False)
    x.setflags(write=False)
    return y, x


def dilate(a, radius):
    return cv2.dilate(a, _ellipse_kernel(radius))


def poly(shape, points):
    m = np.zeros(shape[:2], np.uint8)
    return cv2.fillPoly(m, [np.rint(points).astype(np.int32)], 255, cv2.LINE_AA)


def warp(a, mat, w=800, h=600):
    return cv2.warpAffine(a, np.float32(mat), (w, h), flags=cv2.INTER_CUBIC,
                          borderMode=cv2.BORDER_REFLECT_101)


@lru_cache(160)
def font(face, size):
    file = REPO_FONTS / (face + ".ttf")
    if not file.is_file():
        file = FONTS / (face + ".ttf")
    if not file.is_file():
        raise FileNotFoundError(file)
    return ImageFont.truetype(str(file), size)


def rgb(c):
    return ImageColor.getrgb(c) if isinstance(c, str) else tuple(c)


def ramp(stops, t):
    pos, colors = zip(*stops)
    colors = np.float32([rgb(c) for c in colors]).T
    return u8(np.stack([np.interp(t, pos, channel) for channel in colors], -1))


def gradient(stops, w, h, y0, y1):
    strip = ramp(stops, (np.arange(h) - y0) / (y1 - y0))
    return Image.fromarray(strip[:, None, :]).resize((w, h), Image.Resampling.NEAREST)


def ink(text, face, height, limit, *, tracking=0, stretch=False, bold=0):
    """Fit the actual rasterized ink, including accents, negative bearings and tails."""
    if not text.strip():
        raise ValueError("Empty inscription")
    f = font(face, max(64, round(AA * height * 1.6)))
    stroke = round(bold * AA)
    if tracking:
        # Adjust the advances before scaling to keep letter spacing proportional.
        advance = tracking * f.size / height
        length = sum(f.getlength(ch) for ch in text) + advance * (len(text) - 1)
    else:
        length = f.getlength(text)
    size = f.size
    m = Image.new("L", (int(length + size * 2), size * 3))
    d = ImageDraw.Draw(m)
    x = size
    for chunk in text if tracking else [text]:
        d.text((x, size), chunk, font=f, fill=255, stroke_width=stroke)
        if tracking:
            x += f.getlength(chunk) + advance
    m = m.crop(m.getbbox())
    w = limit if stretch else min(limit, m.width * height / m.height)
    return m.resize((round(w * AA), round(height * AA)), Image.Resampling.LANCZOS)


def paint(canvas, mask, color, opacity=1, offset=(0, 0)):
    layer = (color.copy() if isinstance(color, Image.Image)
             else Image.new("RGB", mask.size, rgb(color)))
    layer.putalpha(mask if opacity == 1 else mask.point(_opacity_lut(opacity)))
    canvas.alpha_composite(layer, offset)


def expand(m, n):
    if n <= 0:
        return m
    return Image.fromarray(dilate(np.asarray(m), round(n * AA)))


def apply(im, layer, pos):
    if im.mode == "RGBA":
        im.alpha_composite(layer, pos)
    else:
        im.paste(layer, pos, layer)


# --- Lettering & Episode Cards ---

def lettering(im, text, face, center, height, limit, *, fill="#ffffff", edge=(),
              glow=(), shade=None, tracking=0, stretch=False, left=False,
              bold=0, angle=0, bevel=0):
    raw = ink(text, face, height, limit, tracking=tracking, stretch=stretch, bold=bold)
    pad = math.ceil(max([4] + [3 * r + 2 for r, _, _ in glow] +
                        [r + 2 for r, _ in edge] + ([3 * shade[2] + 5] if shade else []))) * AA
    m = Image.new("L", (raw.width + 2 * pad, raw.height + 2 * pad))
    m.paste(raw, (pad, pad))
    layer = Image.new("RGBA", m.size)
    outline = expand(m, edge[0][0]) if edge else m
    if shade:
        x, y, r, color, k = shade
        paint(layer, outline.filter(ImageFilter.GaussianBlur(r * AA)), color, k,
              (round(x * AA), round(y * AA)))
    for r, color, strength in glow:
        paint(layer, outline.filter(ImageFilter.GaussianBlur(r * AA)), color, strength)
    for radius, color in edge:
        paint(layer, expand(m, radius), color)
    if isinstance(fill, list):
        fill = gradient(fill, *m.size, pad, pad + raw.height)
    paint(layer, m, fill)
    if bevel:
        v = np.asarray(m).astype(float)
        diff = v - np.roll(v, round(AA * bevel), axis=(0))
        paint(layer, Image.fromarray(u8(diff)), "#fffad3", .86)
        paint(layer, Image.fromarray(u8(-np.roll(diff, -round(AA * bevel), axis=0))), "#934b08", .76)
    if angle:
        layer = layer.rotate(angle, Image.Resampling.BICUBIC, expand=True)
    layer = layer.resize(tuple(round(n / AA) for n in layer.size), Image.Resampling.LANCZOS)
    x, y = center
    apply(im, layer, (round(x - (pad / AA if left else layer.width / 2)),
                      round(y - layer.height / 2)))


def fighter(i):
    # Sample the JP frame itself, including its warm white edge illumination.
    # Restore the empty centre and continue both straight runs of the outline
    # through the locations where the old glyph shadows overlap the frame.
    frame = array(i)
    frame[11:66, 11:205] = 0
    frame[9:11, 22:196] = frame[9:11, 22:23]
    frame[66:68, 22:195] = frame[66:68, 22:23]
    frame[73:, 61:155] = frame[73:, 60:61]
    im = Image.fromarray(frame)
    warm = tuple(int(c) for c in frame[1, 20, :3])
    style = dict(fill="#ffffff", glow=[(1.72, warm, 1.28)], stretch=True)
    text, number = ROWS[i]["eng"].rsplit(" ", 1)
    lettering(im, text.upper(), "seguibl", (107.5, 37.5), 42, 185, **style)
    lettering(im, "No. " + number, "ariblk", (107.5, 89.5), 23, 69, **style)
    return im


@lru_cache(None)
def wheel(n=0):
    # Subpixel registration of the 1102x832 hub clock and the 800x600 cards.
    base = Image.fromarray(plate("img/bg_db63b7e51abcf05f33deaad6a6440acd.jpg"))
    if n:
        p = CATALOG["palaces"][n-1]
        with Image.open(SITE / ("img/btn_" + p["hash"] + "_on.png")) as lit:
            base.paste(lit, (p["x"], p["y"]), lit)
    return warp(np.array(base), [[.73666, 0, -5.94], [0, .73626, -6.93]])


def flame_mask(i, p):
    y, x = _grid_600x800()
    # Only white ink within the type bands. Suppress false detections on
    # the cold, self-illuminated stone of the selected hour.
    upper = (y >= 184) & (y < 258) & (x > 265) & (x < 536)
    lower = (y >= (262 if i == 67 else 279)) & (y < 325) & (x > 55) & (x < 740)
    if i == 65:
        lower &= x < 599
    if i not in (107, 67):
        lower |= (y >= 325) & (y < (374 if i != 81 else 395)) & (x > 54) & (x < 740)
    bright = p.min(axis=2) > 224
    mask = (upper | lower) & bright
    if i == 81:
        mask[326:395, 457:600] = True
    if i == 42:
        mask[340:372, 115:221] = True
    return dilate(mask.astype(np.uint8)*255, 10)


@lru_cache(None)
def flame_donors():
    # Accumulate undamaged exposures of the same flame. Do not mix lit and
    # extinguished animals. The eighth card has an unlettered lower arc.
    y, x = _grid_600x800()
    total = np.zeros((600, 800, 3), np.float32)
    counts = np.zeros(total.shape[:2], np.float32)
    for i in (67, 9, 109, 115, 45, 81, 106, 58):
        p = array(i)
        good = flame_mask(i, p) == 0
        if i in (106, 58):
            good &= (x > 328) & (x < 460)
        elif i in (67, 9, 81):
            good &= x < 461
        elif i == 45:
            good &= y > 243
        total[good] += p[good]
        counts[good] += 1
    return total / np.maximum(counts, 1)[..., None], counts


def stone_card(i):
    n = int(ROWS[i]["eng"].splitlines()[0].split()[1])
    raw = array(i)
    y, x = _grid_600x800()
    if n == 13:
        mask = ((abs(y-222)<41) & (abs(x-400)<145)) | ((abs(y-326)<57) & (abs(x-400)<201))
        return Image.fromarray(blend(raw, wheel(13), blur(mask.astype("f"), 2)))
    mask = flame_mask(i, raw)
    donor, count = flame_donors()
    cold = wheel(n).astype("f")
    # Carry only the local illumination across the lost pixels. The stone
    # relief comes from the source clock, never from the inpainted image.
    good = (count > 0) & (mask > 0)
    good &= ((x < 411) & (n <= 8)) | ((x > 410) & (n <= 2)) | (abs(x-394) < 57)
    if n == 9:
        good |= (count > 0) & (mask > 0) & (x < 411) & (y < 346)
    good &= (abs(x-394) < 61) | (y > 257)
    filled = raw.astype("f")
    filled[good] = donor[good]
    missing = (mask > 0) & ~good
    delta = filled - cold
    hole = missing.astype("uint8")
    for k in range(3):
        delta[:, :, k] = cv2.inpaint(delta[:, :, k], hole, 4, cv2.INPAINT_NS)
    corrected = cold + blur(delta, 1.8)
    # The reflected glint of the current hour is available text-free.
    active = CATALOG["palaces"][n-1]
    with Image.open(SITE / ("img/btn_" + active["hash"] + "_on.png")) as tile:
        cx = (active["x"] + tile.width/2) * .73666 - 5.94
        cy = (active["y"] + tile.height/2) * .73626 - 6.93
    dist = np.hypot(x-cx, y-cy)
    corrected = blend(corrected, cold, (83-dist)/28)
    repaired = blend(filled, corrected, missing)
    if n == 5:
        # Use the unobstructed rim from the sixth frame under the small
        # phonetic gloss on this one. Its adjacent outer hour is different.
        clean = np.asarray(stone_card(9))
        weight = np.clip((78 - np.hypot(x-472, y-314))/23, 0, 1)
        repaired = blend(repaired, clean, weight)
    if n == 9:
        # The flame tapers into the adjacent extinguished stone. Retain the
        # warm relief right up to the gout of fire, then fade to cool stone.
        reach = np.hypot((x-171)*.79, y-289)
        pair = blend(cold, donor, (91-reach)/46)
        repaired = blend(repaired, pair, np.clip((y-326)/7, 0, 1) *
                         np.clip((255-x)/15, 0, 1) * np.clip((x-98)/35, 0, 1) * (count > 0))
    return Image.fromarray(blend(raw, repaired, blur(mask, 1.55)/255))


def episode_copy(i):
    title, *lines = ROWS[i]["eng"].splitlines()
    if not title.startswith("Episode "):
        raise ValueError(f"Missing episode heading at row {i}")
    return title.upper(), lines


def heading_width(title):
    return 318 + 38 * (len(title.split()[-1]) - 1)


def clock_card(i):
    im = stone_card(i)
    title, lines = episode_copy(i)
    # Match the white Mincho lettering in the JP cards. The warm colour is
    # supplied by the wheel and its flames, including through open counters.
    lettering(im, title, "timesbd", (400, 221), 51, heading_width(title),
              edge=[(.75, "#252423")], glow=[(3.65, "#111010", 2.1)],
              shade=(0, 1.35, 1.45, "#0e0d0d", .94), tracking=2.7)
    for j, line in enumerate(lines):
        typeset(im, line, "sylfaen", (400, 316 + j * 51), 43, 716,
                edge=[(.65, "#211f1e")], glow=[(2.55, "#111010", 2.3)],
                shade=(0, 1.2, 1.25, "#100f0e", 1.05), bold=.42)
    return im


@lru_cache(None)
def starfield():
    # The short title has the smallest printed area. Mirror the unaffected
    # stars from its neighbouring bands while preserving the top nebula.
    img = array(114)
    mask = (img.min(axis=2) > 55).astype(np.uint8)*255
    mask[:195] = 0
    mask[355:] = 0
    mask[:, :165] = 0
    mask[:, 640:] = 0
    mask = dilate(mask, 7)
    donor = img.copy()
    donor[192:362] = img[362:532][::-1, ::-1]
    return Image.fromarray(blend(img, donor, blur(mask, 3.0)/255))


def sky_card(i):
    im = starfield().copy()
    if i == 29:
        lettering(im, ROWS[i]["eng"], "seguibl", (400, 307), 100, 687,
                  shade=(2, 4, 2, "#000011", 1.5), edge=[(1, "#110e1a")])
        return im
    title, lines = episode_copy(i)
    if i == 23:
        lines = ["Back Alley Sweets!", "Caramel on Konjac?!"]
    if i == 71:
        lines = ["These Seeds Are Tomorrow’s Hope!", "Tomorrow Matters More!"]
    face = "palab" if i == 104 else "sylfaen"
    shade = (1, 2, 1.5, "#00000f", 1.65)
    lettering(im, title, face, (400, 242), 51, heading_width(title), tracking=3.2, shade=shade)
    for j, line in enumerate(lines):
        typeset(im, line, face, (400, 334 + j*50), 43, 721, shade=shade)
    return im


def desolate():
    raw = array(6)
    # The final subtitle crosses the armour's diagonal joins. Continue those
    # seams before lifting the remaining white ink over the darker sections.
    x0, x1 = 254, 657
    y0, y1 = 475, 515
    area = raw[y0:y1, x0:x1]
    mask = np.zeros(raw.shape[:2], np.uint8)
    mask[y0:y1, x0:x1] = (area.min(axis=2) > 224)*255
    mask = dilate(mask, 3)
    base = cv2.inpaint(raw, mask, 3, cv2.INPAINT_NS)
    # Original monochrome grading is halfway between red and blue, within
    # about one level of JPEG error. Preserve the rest of the JP exposure.
    gray = u8(base[:, :, [0, 2]].mean(axis=2))
    y, x = _grid_600x800()
    zones = (((abs(x-400) < 114) & (abs(y-240) < 46)) |
             ((abs(x-401) < 165) & (abs(y-311) < 49)) |
             ((abs(x-453) < 211) & (abs(y-495) < 25)))
    return Image.fromarray(blend(array(1), gray[..., None], blur(zones.astype("f"), 3.5)))


def illustrated(i):
    title, lines = episode_copy(i)
    style = dict(edge=[(1, "#252126")], glow=[(3.2, "#08060a", 2.55)],
                 shade=(0, 1.7, 1.4, "#151215", 1.5))
    if i == 1:
        im = desolate()
        lettering(im, lines.pop(), "segoeuib", (452, 495), 31, 534,
                  edge=[(1, "#242424")], shade=(0, 1, 1.3, "#151515", 1.25))
    elif i == 105:
        im = Image.fromarray(plate("image/c0ba70c1f2d2fbb8dfc6ad60feb333f8.jpg"))
    elif i == 118:
        im = Image.new("RGB", (800, 600), "#ffffff")
        style["glow"] = [(3, "#171416", 1.5)]
    else:
        im = Image.fromarray(plate("image/e2ec9ad63b0e2e1004c718b41c97b37b.jpg"))
        lead, cast = lines
        split = cast.index("Cast ")
        for j, line in enumerate((title, lead, cast[:split].rstrip(), cast[split:])):
            lettering(im, line, "timesbd", (220, (48, 103, 148, 187)[j]),
                      (43, 32, 28, 28)[j], (313, 389, 395, 362)[j], **style)
        return im
    lettering(im, title, "sylfaen", (400, 241), 51, heading_width(title), tracking=3.2, **style)
    for j, line in enumerate(lines):
        typeset(im, line, "sylfaen", (400, 334 + j*49), 43, 716, **style)
    return im


# --- Character Bios & Palace Story Map ---

def paper_clean(i):
    """Lift lettering only. Clone parchment vertically in its own grain band."""
    raw = array(i)
    h, w = raw.shape[:2]
    yy, xx = np.mgrid[:h, :w]
    area = (xx > (30 if i == 128 else 245)) & (xx < 802) & (yy >= 22)
    area &= yy <= {123: 194, 124: 171, 125: 194, 126: 145, 127: 176, 128: 265}[i]
    if i == 123:
        # ZH has no last line of copy over Satsuki's folded white sleeve.
        raw[168:199, 240:350] = array(i, ZH)[168:199, 240:350]
        area[144:, :265] = False
        area[167:, :346] = False
        area[66:96, :265] = False
    if i == 124:
        # Retain the fingertips which the longer Japanese first line covers.
        raw[64:133, 228:282] = array(i, ZH)[64:133, 228:282]
        area[65:132, :281] = False
        area[123:132, 277:281] = True
    if i == 125:
        area[:26, :320] = False
        area[65:96, :263] = False
    if i == 127:
        area[69:116, :264] = False
        area[145:, :260] = False
    mask = dilate(((raw[:, :, 1] < 222) & area).astype(np.uint8)*255, 5)
    mask = cv2.morphologyEx(mask, cv2.MORPH_CLOSE, np.ones((7, 7), np.uint8))
    mask[~area] = 0
    # Blank Ciel parchment contains the undamaged fold and texture. Reseed
    # the grain at each turn so that it cannot form a visible tiled pattern.
    paper = array(126)
    src_y = 145 + np.abs((yy - 10) % 104 - 52)
    src_x = np.maximum(253, xx)
    clean = paper[src_y, src_x]
    if i == 128:
        clean[:, :258] = array(120)[yy[:, :258] + 263, xx[:, :258] + 80]
    if i == 125:
        # Extend the original diagonal striations of Riesbyfe's sword.
        bx = (xx + (yy-24)*1.18).round().astype(int)
        blade = (yy <= 69) & (xx >= 241) & (bx <= 308)
        mask[:67, :250] = 0
        clean[blade] = raw[24, bx[blade]]
    if i == 127:
        # Continue the silhouette and its two pointed tails behind the quote.
        tail = poly(raw.shape, [(244,114),(257,114),(268,119),(278,128),(287,139),
                     (292,148),(298,133),(307,124),(320,118),(335,114),(332,126),
                     (328,132),(343,130),(363,135),(375,142),(363,156),(349,166),
                     (328,175),(309,176),(292,172),(278,164),(270,154),(265,143),
                     (243,145)])
        mask[113:177, 246:376] = 255
        clean = blend(clean, np.zeros_like(clean), blur(tail, .52)/255)
    return Image.fromarray(blend(raw, clean, blur(mask, .86)/255))


def typeset(im, line, face, baseline, pt, width, **kw):
    """Place a line at a consistent baseline and point size within a paragraph."""
    f = font(face, round(pt*AA))
    l, t, r, b = f.getbbox(line, anchor="ls")
    x, y = baseline
    lettering(im, line, face, (x, y + (t+b)/(2*AA)), (b-t)/AA,
              min(width, (r-l)/AA), stretch=True, **kw)


def bio(i):
    im = paper_clean(i)
    name, paragraph = ROWS[i]["eng"].split(" — ")
    marks = {123: (10, 18, 26), 124: (8, 17), 125: (9, 18, 27),
             126: (9, 14), 127: (8, 12, 17), 128: (12, 22, 34, 46, 59)}
    words = paragraph.split()
    cuts = [0, *marks[i], len(words)]
    lines = [" ".join(words[l:r]) for l, r in zip(cuts, cuts[1:])]
    assert " ".join(lines) == paragraph
    x = 40 if i == 128 else 263
    style = dict(left=True, glow=[(2.1, "#512c28", 1.3)], shade=(.5, 1.4, 1.25, "#402021", .95))
    # Leave the diagonal blade behind Riesbyfe clear of the heading.
    name_x = 316 if i == 125 else x
    lettering(im, name, "constanb", (name_x, 45), 32, 514, fill="#fffffa",
              edge=[(1.85, "#411f21")], **style)
    for j, line in enumerate(lines):
        start = x + (0 if i == 128 else 13)
        if i == 127 and j >= 2:
            start = 378
        if i in (123, 124):
            start = 287
        y = (91 + j*30 if i == 128 else (91+j*27 if len(lines)==4 else 95+j*33))
        typeset(im, line, "segoeuib", (start, y), 21.5 if i == 128 else 20.5,
                797-start, fill="#fffefb", edge=[(1.25, "#412225")], **style)
    return im


# Palace nicknames follow ch01, ch03..ch09 and ch11. The remaining jokes
# are read directly from the map. Baselines follow the stepped path.
PALACES = (
    (660, 1634, "Proto Gate"), (506, 1629, "Milk Hall"),
    (348, 1620, "The Zoo"), (205, 1591, "Beheading Grounds"),
    (241, 1493, "Dragon Princess Prison"), (390, 1492, "Summer Orange"),
    (536, 1479, "Observation Deck"), (684, 1460, "Future Hill"),
    (646, 1378, "Hollow Monkey Star"), (517, 1352, "Yakitori Shop"),
    (373, 1350, "Dog Ear Society"), (230, 1313, "Ogre Island"),
)


def restore_palace(raw, number, x, y):
    """Remove only the two outlined JP text runs, in the original map coordinates."""
    patch = raw[y-28:y+42, x-60:x+60]
    yy, xx = np.mgrid[-28:42, -60:60]
    gray = cv2.cvtColor(patch, cv2.COLOR_RGB2GRAY)
    neutral = np.ptp(patch, axis=2) < 32
    # The first line has four cells except for 第十一の宮 and 第十二の宮.
    # Trace dark contours bordering white ink, separately for each baseline.
    baseline = (0, 1, 1, 0, 0, -1, -2, 0, -1, -1, -1, -1)[number-1]
    mask = np.zeros_like(gray)
    kernel = _ellipse_kernel(2)
    for center, half in ((baseline, 45 if number >= 11 else 36), (baseline+18, 27)):
        strip = (abs(yy-center) <= 8) & (abs(xx) <= half) & neutral
        # Keep the lighter outline of 第 against the gold foot connected.
        edge = strip & (gray < 103)
        white = strip & (gray > 216) & (dilate(np.uint8(edge), 2) > 0)
        glyph = edge & (dilate(np.uint8(white), 3) > 0)
        closed = cv2.morphologyEx(np.uint8(glyph), cv2.MORPH_CLOSE, kernel)
        contours, _ = cv2.findContours(closed, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
        cv2.drawContours(mask, contours, -1, 255, cv2.FILLED)
    mask = dilate(mask, 1)  # Include the antialiased edge of the printed outline.

    # Offsets of the repeated stonework relative to palace 1. The lettering
    # moves independently of the pillars and the 95px elliptical plinth.
    ox, oy = ((0, 0), (-1, -2), (0, -6), (.5, -10), (0, 1), (-3, -5),
              (-2, -7), (0, -4), (5, -7), (2, -7), (.5, -13), (9, -12))[number-1]
    dx, dy = xx-ox-.5, yy-oy
    dist = dy + 1 - 31.6*np.sqrt(np.maximum(0, 1-(dx/47.5)**2))
    if number == 1:
        mask[(dist > -1.8) | (yy > 26)] = 0  # Visible underside of the plinth.
    if number == 12:
        # Protect the gold and its dark rim. GOAL starts below the last kanji.
        mask[(~neutral & (patch[:, :, 0] > 95)) | (yy > 25) |
             ((yy > 6) & (xx < -27)) | ((yy < -9) & (xx < -32))] = 0

    def local(samples):
        # Exclude other materials from the donors so the rim cannot bleed
        # into the parchment. Only the glyph mask is ever written back.
        missing = (mask != 0) | ~samples
        return cv2.inpaint(patch, np.uint8(missing), 3, cv2.INPAINT_NS)

    paper = local(neutral & (gray > 237) & (dist > 1))
    stone = local(neutral & (gray > 207) & (gray < 246) & (dist < -7))
    rim = local(neutral & (gray > 51) & (gray < 130) & (dist > -7) & (dist < 0))
    # Continue the fluted columns from the last visible row down to each face.
    inset = np.minimum(9.2 + dx*.33, 26-dx) - dy
    above = raw[y+min(-11, baseline-10), x+xx]
    body = blend(stone, above, inset-1)
    body = blend(body, stone*.5, np.clip(1.35-abs(inset), 0, 1)*.89)
    body = blend(body, rim, dist+6.3)
    body = blend(body, rim*.21, dist+2)
    healed = blend(body, paper, dist+.36)
    if number == 12:
        # 第 hides part of the cup's foot. Sample its exposed left half.
        mirror = raw[y+yy, x+np.minimum(-47, -90-xx)]
        cup = (xx < -25) & (yy < 8) & ((np.ptp(mirror, axis=2) > 38) | (mirror.max(axis=2) < 95))
        healed = blend(healed, mirror, cup)
    alpha = blur(mask, .58) / 255
    alpha[mask == 0] = 0
    patch[:] = blend(patch, healed, alpha)


def story():
    raw = array(120)
    # Header paper tapers in brightness towards the top edge.
    yy, xx = np.mgrid[:1817, :893]
    mask = ((yy > 22) & (yy < 144) & (xx > 330) & (xx < 586) &
            ((raw[:, :, 1] < 198) | (raw[:, :, 2] < 135)))
    m = dilate(mask.astype("uint8")*255, 6)
    patch = raw[210:354, 335:585].copy()
    for y in range(144):
        tone = np.mean(raw[y, [*range(310, 334), *range(586, 609)]], axis=0)
        patch[y] = u8(patch[y].astype(float) + tone - patch[y].mean(axis=0))
    bg = raw.copy()
    bg[16:143, 335:585] = patch[16:143]
    raw = blend(raw, bg, blur(m, 1.2)/255)
    for number, (x, y, _) in enumerate(PALACES, 1):
        restore_palace(raw, number, x, y)
    im = Image.fromarray(raw)
    place_logo(im, (337, 30, 242, 110), .4)
    for number, (x, y, nick) in enumerate(PALACES, 1):
        if number == 12:
            x, y = x+18, y-5  # Clear both the cup on the left and GOAL below.
        elif number == 1:
            y -= 3
        limits = (78, 80) if number == 12 else (87, {7: 128, 11: 123}.get(number, 119))
        for j, text in enumerate((f"Palace {number}", nick)):
            lettering(im, text, "seguibl" if not j else "segoeuib", (x, y+17*j), 14,
                      limits[j],
                      edge=[(1.7, "#160d18")], shade=(0, 1, .75, "#221518", .8))
    return im


# --- Logo Crest, Cover & Hub Prologue ---

# Stops sampled from the JP and ZH e111be splash (notably x=275 y=45..200)
# and the darker foiled counter area on the right. Keep the central white
# reflection narrow enough to read on both a starfield and ivory paper.
FOIL = [(0, "#fffde9"), (.08, "#fff9cd"), (.22, "#ffe678"),
        (.31, "#fffced"), (.36, "#ffffff"), (.5, "#ffffff"),
        (.57, "#fff7ae"), (.63, "#fae565"), (.79, "#c19705"),
        (.84, "#cca610"), (1, "#f9e834")]
COUNTER = [(0, "#1e0a00"), (.27, "#422f04"), (.34, "#a27e03"),
           (.39, "#755404"), (.66, "#473505"), (1, "#160c00")]
RIM = [(0, "#fff8dc"), (.27, "#fff1a6"), (.51, "#f3d016"),
       (.8, "#c79f0c"), (.94, "#fffcc4"), (1, "#e2c44c")]


# The cover is 800 px wide. At y=29..219 the ZH outer edges run from
# x=187..599 to x=114..683. Include their JPEG fringe on both sides.
CREST_W, CREST_H, TAPER = 576, 194, 72
TAGLINE = "Rojiura SATSUKI Chapter Heroine Sanctuary"


@lru_cache(1)
def crest():
    """One symmetric high-resolution master for the splash and every miniature."""
    w, h = CREST_W, CREST_H
    size = w * AA, h * AA
    im = Image.new("RGBA", size)

    def foil(stops):
        return gradient(stops, *size, 0, size[1] - 1)

    # Sample at pixel centres. Moving each wall along its normal keeps the
    # bevel the same thickness on the diagonals as on the horizontal edges.
    slope = TAPER / h
    normal = math.hypot(1, slope)
    y, x = np.ogrid[:size[1], :size[0]]
    y, x = (y + .5) / AA, (x + .5) / AA
    wall = (w/2 - abs(x-w/2) - slope*(h-y)) / normal
    distance = np.minimum(wall, np.minimum(y, h-y))

    def inset(d):
        return Image.fromarray(u8(255 * ((distance-d)*AA + .5)))

    paint(im, inset(0), "#986111")
    paint(im, inset(.85), foil(RIM))
    paint(im, inset(5.3), "#fff6b1")
    paint(im, inset(6.3), "#744006")
    paint(im, inset(7), foil(COUNTER))

    # Project both rows about the same centre. Their baselines stay flat.
    # The inner edges of the two upper words diverge away from the ruby.
    def margin(v):
        return slope*(h-v) + 18*normal

    def project(word, face, top, bottom, tracking):
        def span(v):
            left = margin(v)
            gap = 37 * (w/2 - left) / (w/2 - margin(top))
            if word == "BACK":
                return left, w/2 - gap
            if word == "ALLEY":
                return w/2 + gap, w - left
            return left, w - left

        l, r = span(top)
        ll, rr = span(bottom)
        g = np.asarray(ink(word, face, bottom-top, r-l, tracking=tracking, stretch=True))
        gh, gw = g.shape
        src = np.float32([(0, 0), (gw, 0), (gw, gh), (0, gh)])
        dst = np.float32([(l, top), (r, top), (rr, bottom), (ll, bottom)]) * AA
        return cv2.warpPerspective(g, cv2.getPerspectiveTransform(src, dst), size)

    words = np.maximum.reduce([project("BACK", "ariblk", 17, 57, 1.3),
                               project("ALLEY", "ariblk", 17, 57, 1.1),
                               project("SATSUKI", "impact", 71, 175, 2.6)])
    mask = Image.fromarray(words)
    paint(im, expand(mask, 3.2), "#180800", .94, (0, AA * 2))
    paint(im, expand(mask, 1.3), "#6c3d00")
    paint(im, mask, foil(FOIL))
    m = words.astype(np.float32)
    delta = m - np.roll(m, (7, 4), (0, 1))
    paint(im, Image.fromarray(u8(delta)), "#fffdd6")
    paint(im, Image.fromarray(u8(-np.roll(delta, (-7, -4), (0, 1)))), "#996007", .88)

    # Include the gold setting in the clearance above, below and to the sides.
    cx, cy = w/2, 41
    theta = np.arange(10)*math.pi/5
    radii = np.tile([24.5, 10.3], 5)
    points = np.c_[cx + radii*np.sin(theta), cy - radii*np.cos(theta)]
    star = poly(words.shape, points * AA - .5)
    ruby = Image.fromarray(cv2.addWeighted(star, .5, star[:, ::-1], .5, 0))
    paint(im, expand(ruby, 3), "#fff5bd")
    paint(im, expand(ruby, 1.75), "#230900")
    l, t, r, b = ruby.getbbox()
    jewel = ramp([(0, "#ffffa9"), (.26, "#ffcb28"), (.53, "#ff3a00"),
                  (.77, "#c90404"), (1, "#790204")], np.hypot(x[:, l:r]-cx, y[t:b]-cy)/21)
    paint(im, ruby.crop((l, t, r, b)), Image.fromarray(jewel), offset=(l, t))
    return im


def subtitle(width, height):
    im = Image.new("RGBA", (width, height))
    k = height / 46
    lettering(im, CATALOG["title"].split(": ", 1)[1], "constanb", (width/2, height*.48),
              height*.67, width*.95, stretch=True, fill=FOIL,
              edge=[(max(.9, 2*k), "#281203"), (max(.4, .8*k), "#9c640f")],
              shade=(0, 1.6*k, 1*k, "#240d00", .97), bevel=.95*k)
    return im


def tagline(im, center, width, height):
    # Set the small print at its delivery size, even on the two hub PNGs.
    lettering(im, TAGLINE, "georgiab", center, height, width, stretch=True,
              fill=[(0, "#fff9cb"), (.44, "#fffdf0"), (.7, "#ffdf5d"), (1, "#f4bb30")],
              edge=[(max(.9, height*.105), "#291405")], shade=(0, .8, .55, "#190b00", .8))


def flourish(width):
    """Gold rule with mirrored, upswept ends. The lower rule is its reflection."""
    w, h = AA*width, round(AA*width*.038)
    # Curve from the outer tip up to the shoulder of the finial.
    t = np.linspace(0, 1, 32)
    left = [(.006 + .068*v, .79 - .73*v*v) for v in t] + [(.073, .58)]
    outline = left + [(1-x, y) for x, y in reversed(left)] + [(.925, .9), (.075, .9)]
    mask = Image.fromarray(poly((h, w), np.float32(outline) * [w-1, h-1]))
    bar = Image.new("RGBA", (w, h))
    paint(bar, expand(mask, width*.002), "#321503")
    paint(bar, mask, gradient([(0, "#fffad9"), (.51, "#d99807"), (.6, "#fffde2"),
                               (.76, "#ffdc35"), (.93, "#a56d00")], w, h, 0, h-1))
    return bar.resize((width, round(h/AA)), Image.Resampling.LANCZOS)


@lru_cache(6)
def logo(width, height):
    im = Image.new("RGBA", (width, height))
    # Avoid upscaling the JP 291px raster, including its tiny credit and bars.
    cw = width - 2*round(width*.13)
    ch = round(cw*CREST_H/CREST_W)
    mark = crest().resize((cw, ch), Image.Resampling.LANCZOS)
    im.alpha_composite(mark, ((width-cw)//2, 0))
    rule = flourish(width)
    upper, lower = round(height*.61), round(height*.82)
    im.alpha_composite(rule, (0, upper-rule.height))
    im.alpha_composite(subtitle(width, lower-upper), (0, upper))
    im.alpha_composite(rule.transpose(Image.Transpose.FLIP_TOP_BOTTOM), (0, lower))
    # The 242x110 hub mark needs ten pixels below the centre for the shadow.
    tagline(im, (width/2, min(height*.916, height-10)), width*.824, height*.088)
    return im


def place_logo(im, box, k=1):
    l, t, w, h = box
    mark = logo(w, h)
    # Fade the halo beyond the mark instead of cutting it at the PNG bounds.
    pad = 12
    halo = Image.new("L", (w + 2*pad, h + 2*pad))
    halo.paste(mark.getchannel("A"), (pad, pad))
    back = Image.new("RGBA", halo.size, "#ffd182")
    back.putalpha(halo.filter(ImageFilter.GaussianBlur(4)).point(_opacity_lut(.52 * k)))
    apply(im, back, (l-pad, t-pad))
    apply(im, mark, (l, t))


def cover():
    # Retain the heads, hair strands, and raised hand that cross in front
    # of the title. Use the JP starfield outside the enlarged cover crest.
    im = source(98).copy()
    fg = np.zeros((600, 800), np.uint8)
    for contour in (
        [(160,231),(174,210),(185,204),(192,202),(218,203),(219,208),(218,220),(225,230)],
        [(348,225),(349,209),(343,210),(340,217),(342,207),(351,194),
         (365,178),(355,181),(330,182),(324,184),(320,189),(324,180),
         (327,175),(319,176),(313,181),(316,175),(325,170),(338,166),
         (351,166),(365,172),(374,164),(386,159),(400,158),(413,161),
         (424,171),(435,170),(438,165),(450,163),(454,164),(456,171),
         (466,171),(475,175),(480,179),(469,177),(476,184),(479,189),
         (467,182),(457,181),(458,189),(462,192),(463,201),(467,206),
         (469,224),(446,224),(444,211),(435,208),(438,224)],
        [(528,233),(546,211),(560,202),(574,198),(591,198),(604,201),(614,205),
         (623,217),(628,234)],
        [(555,189),(563,181),(574,178),(584,179),(592,184),(594,189),(594,196),
         (592,199),(591,191),(586,184),(577,180),(565,183)],
    ):
        fg = np.maximum(fg, poly(fg.shape, contour))
    gap = poly(fg.shape, [(426,180),(438,184),(445,191),(445,202),(430,190)])
    fg = cv2.subtract(fg, gap)
    apply(im, crest().resize((CREST_W, CREST_H), Image.Resampling.LANCZOS),
          ((im.width-CREST_W)//2, 27))
    raw = blend(np.array(im), array(98), blur(fg, .4)/255)
    # The original has a very bright radial burst between two hairline
    # flourishes. Continue the same light across the removed glyphs.
    region = raw[395:450, 224:578].copy()
    h, w = region.shape[:2]
    yy, xx = np.mgrid[:h, :w]
    background = 248 + 7 * np.cos((xx - w/2) / 101) + 2*np.sin((xx+yy*.6)/14)
    patch = u8(background[..., None] + np.array([3, 0, 5]))
    # Retain the original soft border and end-caps by feathering inwards.
    weight = np.clip(np.minimum.reduce([xx, w-1-xx, yy*2, (h-1-yy)*2])/5, 0, 1)
    raw[395:450, 224:578] = blend(region, patch, weight)
    # Clear the old credit between the two lower finials, keeping the legs
    # behind the white glow and the native bar itself.
    credit = raw[455:483, 228:573]
    yy, xx = np.mgrid[:credit.shape[0], :credit.shape[1]]
    fade = np.minimum.reduce([(172-abs(xx-172))/3, yy/3, (27-yy)/8])
    credit[:] = blend(credit, np.full_like(credit, 255), fade)
    im = Image.fromarray(raw)
    apply(im, subtitle(402, 54), (199, 395))
    tagline(im, (400, 466), 332, 15)
    return im


def prologue():
    raw = array(137)
    bg = plate("img/bg_body02.jpg")[:1021, 680:1580]
    # The hub plate is an exact, pixel-for-pixel crop of the page sky.
    # Avoid the two legs crossing the upper edge of the crest.
    mask = poly(raw.shape, [(293,397),(563,397),(593,468),(617,484),(677,492),
                            (677,609),(225,609),(225,496),(253,483),(283,477)])
    mask[607:] = 255
    mask[396:405, 311:353] = 0
    mask[392:404, 444:469] = 0
    im = Image.fromarray(blend(raw, bg, blur(mask, 1.1)/255))
    place_logo(im, (236, 402, 428, 195))
    hues = [("#ffe47a", "Gold Heroines"), ("#dce7ff", "Silver Heroines"),
            ("#f4bd95", "Bronze Heroines")]
    for j, line in enumerate(ROWS[137]["eng"].splitlines()[1:]):
        if not line:
            continue
        y = 626 + j * 26.8
        style = dict(glow=[(2.6, "#6a2d1b", 1.48)], edge=[(1, "#301821")],
                     shade=(0, 1.2, 1, "#130819", .98))
        if 8 <= j <= 10:
            color, word = hues[j - 8]
            body = line[len(word):].strip()
            word_width = font("segoeuib", 19*AA).getlength(word + " ") / AA
            body_width = font("segoeuib", 17*AA).getlength(body) / AA
            x = (im.width - word_width - body_width) / 2
            typeset(im, word, "segoeuib", (x, y+6), 19, word_width, left=True, fill=color, **style)
            typeset(im, body, "segoeuib", (x+word_width, y+6), 17, body_width,
                    left=True, fill="#fff8ed", **style)
        else:
            size = 22 if j == 0 else (19 if j in (6, 14) else 17)
            width = font("segoeuib", size*AA).getlength(line) / AA
            size = min(size, math.floor(840*AA*size/width)/AA)
            typeset(im, line, "segoeuib", (450, y+6), size, 840, fill="#fff9eb", **style)
    return im


# --- Gem Buttons, Battle Controls & Special Overlays ---

# A map of the repeated facets running behind the inscription. Coordinates are
# on the ruby's 170 x 177 grid. Each facet uses one of the pairs of sampled
# reflection/shadow colours and a linear change of luminance across its cut.
FACETS = (
    (2, 3, [(22, 56), (45, 53), (65, 77), (48, 98), (23, 86)]),
    (5, 3, [(24, 81), (53, 93), (45, 128), (23, 108)]),
    (0, 1, [(45, 54), (65, 71), (79, 91), (56, 120), (51, 92)]),
    (1, 0, [(56, 101), (94, 124), (74, 128)]),
    (2, 4, [(60, 73), (74, 56), (84, 80), (71, 109), (59, 98)]),
    (3, 1, [(71, 104), (86, 75), (103, 81), (99, 112), (78, 114)]),
    (2, 3, [(78, 61), (96, 63), (108, 74), (105, 98), (84, 86)]),
    (4, 6, [(85, 73), (105, 77), (94, 94), (86, 92)]),
    (6, 5, [(89, 92), (95, 122), (74, 122)]),
    (4, 2, [(94, 93), (112, 83), (107, 105), (96, 119)]),
    (5, 6, [(99, 63), (112, 59), (127, 79), (108, 94), (106, 73)]),
    (3, 4, [(113, 68), (141, 64), (148, 83), (123, 94), (112, 83)]),
    (1, 0, [(103, 110), (115, 97), (139, 96), (153, 122), (119, 129)]),
    (4, 6, [(115, 98), (140, 84), (150, 109)]),
)
GEMS = {
    121: ("100422 671998 b633f0 d278ff e097ff f4d8ff fffaff", "#330e42", 54, 18),
    131: ("2d0107 94000b e50b16 ff4547 ff9396 ffd9de fffafa", "#481318", 103, 41),
    133: ("040601 224000 5a9e00 94dc00 b9f219 e7ffa2 ffffff", "#27320b", 89, 30),
    135: ("00072a 001c7b 0250ba 0688f9 49acff c1e6ff f8feff", "#0a2245", 99, 34),
}


@lru_cache(maxsize=1)
def _facet_geometry():
    sy, sx = np.mgrid[:177 * AA, :170 * AA].astype("f") / AA
    layers = []
    for lo, hi, points in FACETS:
        p = np.float32(points)
        factor = ((sy - p[:, 1].min()) / np.ptp(p[:, 1]) * .69 +
                  (sx - p[:, 0].min()) / np.ptp(p[:, 0]) * .31)
        cut = poly(sx.shape, p * AA) > 0
        layers.append((lo, hi, cut, factor[cut, None]))
    return sx.shape, layers


def jewel(i):
    base = i if i % 2 else i - 1
    colors, stroke, width, height = GEMS[base]
    colors = np.float32([rgb("#" + c) for c in colors.split()])
    hover = i != base and base != 121
    if hover:
        colors += (np.array([285, 221, 223]) - colors) * np.array([.43, .28, .29])
    raw = array(i)
    h, w = raw.shape[:2]
    x0, y0, radius = {121: (40, 43, 26.6), 131: (84.7, 91.7, 57.3),
                      133: (69.2, 74.8, 46.4), 135: (69.2, 74.8, 46.4)}[base]
    yy, xx = np.mgrid[:h, :w].astype(np.float32)
    r = np.hypot(xx - x0, yy - y0)
    # The Cast lettering reaches over the bezel. Clone at equal radii so
    # neither side of the gold ring gets stretched into the crystal.
    dx = np.where(xx < x0, -1, 1)
    dy = np.where(yy < y0, -1, 1)
    theta = np.maximum(np.abs(np.arctan2(abs(yy - y0), abs(xx - x0))), .51)
    sample = cv2.remap(raw[:, :, :3], (x0 + r * dx * np.cos(theta)).astype("f"),
                       (y0 + r * dy * np.sin(theta)).astype("f"),
                       cv2.INTER_CUBIC, borderMode=cv2.BORDER_REFLECT)
    if base == 133:
        # The identically sized Story frame has no type across the outer rim.
        other = array(i + 2)
        sample = blend(sample, other[:, :, :3], np.clip(r - 51, 0, 1))
    facet_shape, facet_layers = _facet_geometry()
    facets = np.full(facet_shape + (3,), colors[2], "f")
    for lo, hi, cut, weights in facet_layers:
        facets[cut] = colors[lo] + weights * (colors[hi] - colors[lo])
    facets = cv2.remap(blur(facets, AA * .62),
                       (85 + (xx - x0) * 57.3 / radius) * AA,
                       (92 + (yy - y0) * 57.3 / radius) * AA, cv2.INTER_LINEAR)
    mask = np.clip((radius + 1 - r) / 1.7, 0, 1)
    repair = blend(sample, facets, mask)
    edge = {121: 22, 131: 61, 133: 60, 135: 52}[base]
    fade = {121: 14, 131: 22, 133: 17, 135: 16}[base]
    loss = np.minimum(np.clip((fade - abs(yy - y0)) / 4, 0, 1),
                      np.clip((edge - abs(xx - x0)) / 2.5, 0, 1))
    raw[:, :, :3] = blend(raw[:, :, :3], repair, loss)
    im = Image.fromarray(raw)
    if hover:
        stroke = "#9c582c"
    rim = "#fff3bd" if hover else "#f5cd64"
    k = width / 100
    lettering(im, ROWS[i]["eng"], "georgiab", (x0, y0 - .5), height, width,
              fill=[(0, "#fffbea"), (.26, "#ffffff"), (.51, "#ffffff"),
                    (.78, "#fff4cd"), (1, "#f5cf64")],
              edge=[(3.5*k, stroke), (2.65*k, rim), (1.95*k, "#8c4b1f" if hover else stroke)],
              shade=(0, 1.5*k, 1.5*k, stroke, .93),
              glow=[(4*k, "#fffbdc", 1.8), (2*k, "#ffffff", 1.1)],
              bevel=.6*k, stretch=True)
    im.putalpha(source(i).getchannel("A"))
    return im


@lru_cache(None)
def button_plate():
    # All nine sheets share a continuous highlight. Start has the shortest JP
    # label. Carry the clean column profiles inwards from both ends and add
    # the horizontal falloff measured from the two unprinted scanlines.
    b = array(73)
    x0, x1 = 115, 307
    ys, xs = np.mgrid[16:61, x0:x1]
    t = ((xs - x0) / (x1 - x0))[..., None]
    f = np.clip((ys - 16) / 8, 0, 1)[..., None]
    g = np.clip((60 - ys) / 8, 0, 1)[..., None]
    fg = f * g
    one_m_f = 1 - f
    one_m_g = 1 - g
    for state in range(3):
        panel = b[:, 423 * state:423 * (state + 1), :3]
        p = panel.astype(np.float32)
        lateral = p[ys, x0] * (1 - t) + p[ys, x1] * t
        c16 = p[16, xs] - (p[16, x0] * (1 - t) + p[16, x1] * t)
        c60 = p[60, xs] - (p[60, x0] * (1 - t) + p[60, x1] * t)
        mid = (c16 + c60) * .5
        # The bright edge roll-off is stronger in the two hot states.
        panel[ys, xs] = u8(lateral + mid * fg + c16 * one_m_f + c60 * one_m_g)
    return Image.fromarray(b)


def battle_label(i):
    label = ROWS[i]["eng"]
    if i in (48, 103, 32, 59, 78) and label.startswith("Send "):
        # Each unit_select choice immediately enters that heroine's action.
        name = label[5:]
        if name[:3].lower() == "in ":
            name = name[3:]
        return "Send in " + name
    return label


def button(i):
    im = button_plate().copy()
    for j in range(3):
        height = 37 if i in (24, 36) else 30
        lettering(im, battle_label(i), "seguibl", (211.5 + 423 * j, 38.5), height, 327,
                  fill="#ffffff" if j else "#4d3131", tracking=.25,
                  shade=(0, 1, 1.6, "#b2580e" if j else "#ff9639", .68 if j else .56),
                  glow=[(2.6, "#ffffff", .68)] if j == 1 else [])
    im.putalpha(source(i).getchannel("A"))
    return im


def game_over():
    # Preserve the hand-lettered GAME OVER and the entire fallen cast.
    raw = array(51)
    y, x = _grid_600x800()
    region = (y > 275) & (y < 319) & (x > 312) & (x < 504)
    mask = dilate(((raw.min(axis=2) < 108) & region).astype("uint8")*255, 3)
    left, right = raw[:, 289:305].mean(axis=1), raw[:, 516:537].mean(axis=1)
    t = np.clip((x-297)/229, 0, 1)[..., None]
    spot = left[:, None, :]*(1-t) + right[:, None, :]*t
    spot += (np.maximum(0, 1 - ((x-404)/113)**2)*3)[..., None]
    im = Image.fromarray(blend(raw, spot, blur(mask, .9)/255))
    lettering(im, ROWS[51]["eng"].split(" / ")[1], "comicbd", (400, 302), 36, 358,
              fill="#020103", bold=1.4, angle=-2)
    return im


def next_episode():
    raw = array(54)
    # Register both starfields in this composite independently. The pink
    # nebula and turquoise star are rotated just under six degrees.
    stars = warp(plate("img/bg_body02.jpg"), [[.362, 0, 50.2], [0, .3618, -1.17]])
    nebula = warp(plate("image/cfa519ec7846f104a321b8b0907dffb4.jpg"),
                  [[.90797, -.09295, 56.7], [.09347, .90773, 145.85]])
    y, x = _grid_600x800()
    fade = np.clip((y-160)/173, 0, 1)
    fade *= .5 - .5*np.cos(np.pi*fade)
    target = blend(stars.astype("f") * (.22 + y/770)[..., None],
                   nebula.astype("f") * np.array([.89, .86, .98]), fade)
    strength = np.clip(np.minimum.reduce([(x-21)/49, (779-x)/49, (y-13)/35, (526-y)/47]), 0, 1)
    # Outside the title use the unchanged edges, keeping the source vignette.
    strength *= np.maximum(np.clip((y-195)/49, 0, 1),
                           np.clip(np.minimum((x-141)/58, (656-x)/58), 0, 1))
    strength *= np.clip(1 - (y-473)/83, 0, 1)
    im = Image.fromarray(blend(raw, target, strength))
    place_logo(im, (208, 55, 384, 174))
    head, tail = ROWS[54]["eng"].splitlines()[1].upper().split()
    lettering(im, head, "ariblk", (400, 341), 130, 560, stretch=True, tracking=8,
              glow=[(24, "#aea2ff", 1.28), (11, "#c6d3ff", 1.14)])
    lettering(im, tail, "segoeui", (400, 453), 36, 552, tracking=50, stretch=True,
              glow=[(6, "#c0beff", 1.4)])
    return im


def whispers(i):
    im = Image.new("RGBA", (800, 50))
    copy = ROWS[i]["eng"]
    if i == 41:
        parts = [(copy, 255, 493)]
    elif i == 69:
        parts = [("Drop dead.", x, 202) for x in (147, 391, 635)]
    else:
        parts = [("Ugh, people with lives...", x, 344) for x in (177, 565)]
    assert " ".join(s for s, _, _ in parts) == copy
    for text, x, limit in parts:
        lettering(im, text, "segoeui", (x, 25), 29, limit, edge=[(1, "#070409")],
                  shade=(0, 1, .6, "#000000", .92), tracking=.3)
    return im


def sacchin():
    # The ZH red core is intact up to its handwritten strokes. Remove only
    # dark ink there, leaving the original transparent radial streaks alone.
    a = array(113, ZH)
    y, x = np.mgrid[:383, :400]
    d = np.hypot((x - 196)/57, (y - 193)/51)
    mask = (d < 1.015) & (a[:, :, 0] < 134)
    mask &= (x >= 148) & (x <= 248) & (y >= 150) & (y <= 234)
    repair = blur(dilate(mask.astype(np.uint8)*255, 3), .95)/255
    radial = ramp([(0, "#f13f3c"), (.6, "#d8322f"), (.83, "#aa2527"),
                   (1, "#711a20"), (1.19, "#44212a")], d)
    a[:, :, :3] = blend(a[:, :, :3], radial, repair)
    im = Image.fromarray(a)
    for line, x, y, tilt in (("Love you,", 198, 177, 11), ("Sacchin!", 199, 209, -7)):
        lettering(im, line, "Inkfree", (x, y), 25, 95, angle=tilt, bold=1.45,
                  fill="#47070f", shade=(1, .5, .85, "#370a0a", .72))
    im.putalpha(source(113).getchannel("A"))
    return im


# --- Render Dispatch, Export & Comparison Sheets ---

def render(i):
    if i in GEMS or i-1 in GEMS:
        return jewel(i)
    if i in (129, 130):
        return logo(*source(i).size)
    if i in CLOCKS:
        return clock_card(i)
    if i in SKY or i == 29:
        return sky_card(i)
    if i in ILLUSTRATED:
        return illustrated(i)
    if i in FIGHTERS:
        return fighter(i)
    if i in BUTTONS:
        return button(i)
    if i in (41, 69, 112):
        return whispers(i)
    if 123 <= i <= 128:
        return bio(i)
    return {120: story, 137: prologue, 98: cover, 51: game_over,
            54: next_episode, 113: sacchin}[i]()


def render_part1(out_dir):
    """Render the English plates and validate the actual encoded image data."""
    if len(PART1_PATHS) != 64 or len(ORDER) != len(PART1_PATHS):
        raise ValueError("Unexpected number of unique art paths")
    out = Path(out_dir)
    for i in ORDER:
        row = ROWS[i]
        original = source(i)
        dest = out / row["path"]
        dest.parent.mkdir(parents=True, exist_ok=True)
        art = render(i)
        with Image.open(SITE / row["original"]) as jp:
            art.save(dest, jp.format, quality=99, subsampling=0)
            with Image.open(dest) as check:
                check.load()
                if (check.format, check.mode, check.size) != (jp.format, jp.mode, jp.size):
                    raise ValueError(f"Texture metadata changed: {dest}")
                if check.mode == "RGBA":
                    alpha = np.asarray(check.getchannel("A"))
                    if not np.any(alpha) or alpha.min() != 0:
                        raise ValueError(f"Lost transparency: {dest}")
                    if i in BUTTONS or i in (121, 122, 113) or 131 <= i <= 136:
                        if not np.array_equal(alpha, np.asarray(original.getchannel("A"))):
                            raise ValueError(f"Source alpha changed: {dest}")
                    if i in FIGHTERS:
                        if alpha[63, 108] != 0 or np.any(alpha[80:, :50]):
                            raise ValueError(f"Unexpected fighter backdrop: {dest}")
                        if not np.array_equal(np.array(check)[:8], np.array(original)[:8]):
                            raise ValueError(f"JP fighter frame changed: {dest}")
    return set(PART1_PATHS)


DETAIL = (129, 130, 121, 122, 131, 132, 133, 134, 135, 136, 98, 137)


def comparison(out, ids, width, *, detail=False):
    """One labelled row per actual texture. The checker is preview-only."""
    blocks = []
    y = 44
    for i in ids:
        w, h = source(i).size
        scale = min(width/w, 3 if detail and w < 300 else 1)
        dims = round(w * scale), round(h * scale)
        blocks.append((i, dims, y))
        y += dims[1] + 32
    sheet = Image.new("RGB", (3 * (width+10) + 10, y+4), "#1b1c25")
    d = ImageDraw.Draw(sheet)
    for j, title in enumerate(("JP   /   Original", "ZH   /   Reference", "EN   /   New artwork")):
        d.text((12 + j*(width+10), 7), title, font=font("segoeuib", 21),
               fill=("#fff3bf" if j == 2 else "#e6e7f3"))
    for i, size, top in blocks:
        src_im = source(i)
        d.text((11, top), f'{i:03d}    {ROWS[i]["path"]}     {src_im.width} x {src_im.height}',
               font=font("seguisb", 14), fill="#b2c3d3")
        if src_im.mode == "RGBA":
            yy, xx = np.mgrid[:size[1], :size[0]]
            shade = ((xx//16 + yy//16) % 2) * 15
            check = Image.fromarray((shade[..., None]+np.array([54, 57, 74])).astype(np.uint8))
        for j, root in enumerate((JP, ZH, out)):
            plate_path = source_path(i, root) if j < 2 else (root / ROWS[i]["path"])
            with Image.open(plate_path) as img:
                t = img.resize(size, Image.Resampling.LANCZOS)
                if t.mode == "RGBA":
                    base = check.copy()
                    base.paste(t, (0, 0), t)
                    t = base
            sheet.paste(t, (10 + j*(width+10) + (width-size[0])//2, top+22))
    name = "review_en_part1_orbs_logos.png" if detail else "review_en_part1_ui.png"
    sheet.save(WORK / name, compress_level=4)
    print(name, sheet.size, flush=True)


if __name__ == "__main__":
    output = WORK / "en_art_part1"
    print("Rendered", len(render_part1(output)), "textures", flush=True)
    comparison(output, ORDER, 640)
    comparison(output, DETAIL, 900, detail=True)
