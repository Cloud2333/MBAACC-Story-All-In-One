"""Heroine12 scene localization. Run this module directly for both comparison sheets.

All art comes from the local archive. Coordinates and masks use the 800x600
Japanese layout, with a few smaller sprite canvases in the comic sequences.
"""
from bisect import bisect_left
from contextlib import nullcontext
from functools import lru_cache
import hashlib
from io import BytesIO
import json
import math
from pathlib import Path
import sys

import cv2
import numpy as np
from PIL import Image, ImageColor, ImageDraw, ImageFilter, ImageFont

if __package__:
    from .art_geometry import book_alpha
else:
    from art_geometry import book_alpha

PATCH = str(Path(__file__).resolve().parents[2] / "source/patch")
if PATCH not in sys.path:
    sys.path.insert(0, PATCH)
from asset_io import sha256_bytes


# --- Scene Catalog & Source Helpers ---

ROOT = Path(__file__).resolve().parents[2]
WORK = ROOT / ".build/work/heroine12_v2"
SITE = ROOT / ".build/tmfools2013/site"
PLAN = ROOT / "source/content/eng/heroine12/image_text_plan.json"
ROWS = json.loads(PLAN.read_text(encoding="utf8"))["images"]
REPO_FONTS = ROOT / "source/fonts"
FONTS = Path("C:/Windows/Fonts")
SS = 4
BOSSES = (44, 119, 95, 31, 10, 26, 100, 70, 39, 2, 74, 11, 77)
PREVIEWS = (19, 12, 35, 111, 83, 72, 91, 61, 88, 117, 38, 116, 15)
PREVIEW_HERO = dict(zip(PREVIEWS, BOSSES, strict=True))
BOARDS = (0, 94, 108)
PODIUMS = (14, 16, 34, 46, 66)
SIGNS = (8, 5, 25, 99, 52)
COMICS = (6, 43, 60, 63, 68, 79, 87, 101, 102)
CREDITS = tuple(i for i, r in enumerate(ROWS) if r["eng"].startswith(("Music &", "Series &")))
SCENES = BOSSES + PREVIEWS + COMICS + PODIUMS + BOARDS + SIGNS + CREDITS
PART2_PATHS = frozenset(ROWS[i]["path"] for i in SCENES)
_BOSSES_SET = frozenset(BOSSES)
_PREVIEWS_SET = frozenset(PREVIEWS)
_BOARDS_SET = frozenset(BOARDS)
_PODIUMS_SET = frozenset(PODIUMS)
_SIGNS_SET = frozenset(SIGNS)
_COMICS_SET = frozenset(COMICS)
_CREDITS_SET = frozenset(CREDITS)


def matching_titles(boss_id, preview_id):
    splash = ROWS[boss_id]["eng"].splitlines()[0]
    preview = ROWS[preview_id]["eng"].splitlines()[1 if preview_id == 15 else 2]
    return splash == preview


if len(PART2_PATHS) != 74 or not all(
        matching_titles(i, j) for i, j in zip(BOSSES, PREVIEWS, strict=True)):
    raise ValueError("Scene order changed in image_text_plan.json")


def reference_path(i, version="jpn"):
    # Always verify against the immutable source archives when present; v2 ZH may
    # apply reviewed patches (e.g. Nokitsu credit fixes) in WORK without mutating extra/.
    row = ROWS[i]
    archive = SITE / row["original"] if version == "jpn" else ROOT / "extra/heroine12" / row["path"]
    if archive.is_file():
        return archive
    return WORK / version / "heroine12" / row["path"]


def source(i, version="jpn"):
    with Image.open(reference_path(i, version)) as src:
        return src.copy()


@lru_cache(maxsize=1)
def _plate_index(folder, mtime_ns):
    return sorted((p.name.lower(), p) for p in folder.iterdir())


def plate(prefix):
    folder = SITE / "image"
    plates = _plate_index(folder, folder.stat().st_mtime_ns)
    key = prefix.lower()
    pos = bisect_left(plates, (key,))
    if (pos == len(plates) or not plates[pos][0].startswith(key)
            or pos + 1 < len(plates) and plates[pos + 1][0].startswith(key)):
        raise ValueError(f"Expected one image matching {prefix}*")
    with Image.open(plates[pos][1]) as src:
        return src.convert("RGB")


@lru_cache(maxsize=40)
def font(face, px):
    file = REPO_FONTS / (face + ".ttf")
    if not file.is_file():
        file = FONTS / (face + ".ttf")
    return ImageFont.truetype(str(file), px)


def rgb(c):
    return ImageColor.getrgb(c) if isinstance(c, str) else c


def gradient(size, stops, pad=0, direction=1):
    if isinstance(stops, str):
        return Image.new("RGB", size, stops)
    axis = size[direction]
    positions, colors = zip(*stops)
    c = np.array([rgb(color) for color in colors])
    t = (np.arange(axis) - pad) / max(1, axis - 2 * pad - 1)
    a = np.stack([np.interp(t, positions, v) for v in c.T], axis=-1).astype("uint8")
    return Image.fromarray(a[:, None] if direction else a[None]).resize(size)


# --- Lettering, Healing & Boss Logos ---

@lru_cache(maxsize=64)
def _ellipse_kernel(n):
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2*n+1, 2*n+1))


@lru_cache(maxsize=32)
def _scale_lut(alpha):
    return [round(v*alpha) for v in range(256)]


def inflated(a, n):
    n = round(n)
    if n < 1:
        return a
    return cv2.dilate(a, _ellipse_kernel(n))


def letter(im, box, text, face="seguibl", fill="white", edges=(), shadow=None,
           angle=0, shear=0, align="center", fit=False, texture=0, perspective=0,
           depth=0, depth_color="#351500", debug=False, *, resample=Image.Resampling.LANCZOS):
    """Optical ink bounds, with independent contour, shadow and extrusion radii."""
    x, y, x1, y1 = box
    tw, th = round((x1-x)*SS), round((y1-y)*SS)
    f = font(face, max(84, int(th*1.6)))
    a, b, c, d = f.getbbox(text)
    ink = Image.new("L", (c-a+8, d-b+8))
    ImageDraw.Draw(ink).text((4-a, 4-b), text, font=f, fill=255)
    ink = ink.crop(ink.getbbox())
    if fit:
        tw = min(tw, round(th*ink.width/ink.height))
    ink = ink.resize((tw, th), Image.Resampling.LANCZOS)
    outline = max([r for r, _ in edges] + [0])
    dx, dy, blur, shade, alpha = shadow or (0, 0, 0, "black", 0)
    pad = math.ceil((3 + outline + max(abs(dx), abs(dy)) + 2*blur + depth)*SS)
    mask = Image.new("L", (tw+2*pad, th+2*pad))
    mask.paste(ink, (pad, pad))
    arr = np.array(mask)
    outer = inflated(arr, outline*SS)
    art = Image.new("RGBA", mask.size)

    def coat(m, color, offset=(0, 0)):
        layer = gradient(mask.size, color, pad).convert("RGBA")
        layer.putalpha(m if isinstance(m, Image.Image) else Image.fromarray(m))
        art.alpha_composite(layer, offset)

    if shadow:
        m = Image.fromarray(outer).filter(ImageFilter.GaussianBlur(blur*SS))
        coat(m.point(_scale_lut(alpha)), shade, (round(dx*SS), round(dy*SS)))
    if depth:
        n = round(depth*SS)
        wall = cv2.dilate(outer, np.ones((n+1, 1), np.uint8), anchor=(0, n))
        coat(wall, depth_color)
    for radius, color in sorted(edges, reverse=True):
        coat(outer if radius == outline else inflated(arr, radius*SS), color)
    if texture:
        rng = np.random.default_rng(173)
        grain = rng.random((mask.height//3, mask.width//3))
        arr = (arr * (1-texture*cv2.resize(grain, mask.size))).astype("uint8")
    coat(arr, fill)
    # Premultiply before filtering so the outside of the strokes stays clean.
    art = art.convert("RGBa")
    if shear or perspective:
        W, H = art.size
        qa = np.float32([[pad, pad], [tw+pad, pad], [tw+pad, th+pad], [pad, th+pad]])
        delta = shear*th/2
        n = perspective*tw/2
        margin = int(abs(delta)+abs(n)+pad)
        qb = qa + np.float32([[n+delta, 0], [-n+delta, 0], [-n-delta, 0], [n-delta, 0]]) + margin
        M = cv2.getPerspectiveTransform(qa, qb)
        pixels = cv2.warpPerspective(np.asarray(art), M, (W+2*margin, H+2*margin), flags=cv2.INTER_CUBIC)
        art = Image.frombytes("RGBa", (pixels.shape[1], pixels.shape[0]), pixels.tobytes())
    if angle:
        art = art.rotate(angle, expand=True, resample=Image.Resampling.BICUBIC)
    art = art.resize(tuple(round(v/SS) for v in art.size), resample).convert("RGBA")
    cx = x + tw/(2*SS) if align == "left" else (x+x1)/2
    ox, oy = round(cx-art.width/2), round((y+y1-art.height)/2)
    if debug:
        print(text, ox, oy, art.getbbox())
    if im.mode == "RGBA":
        im.alpha_composite(art, (ox, oy))
    else:
        im.paste(art, (ox, oy), art)


def area(im, *regions):
    m = np.zeros((im.height, im.width), "uint8")
    for r in regions:
        if len(r) == 4:
            cv2.rectangle(m, r[:2], r[2:], 255, -1)
        else:
            cv2.fillPoly(m, [np.array(r, "int32").reshape(-1, 2)], 255)
    return m


def heal(im, mask, n=1, radius=3, donor=None, feather=0):
    """Replace only masked pixels. Inpainting is limited to the local crop."""
    mask = inflated(mask.astype("uint8") if mask.dtype != bool else mask.astype("uint8")*255, n)
    if not mask.any():
        return
    alpha = Image.fromarray(mask)
    if donor is None:
        x, y, w, h = cv2.boundingRect(mask)
        x0, y0 = max(0, x-12), max(0, y-12)
        sl = np.s_[y0:y+h+12, x0:x+w+12]
        patch = cv2.inpaint(np.array(im.convert("RGB"))[sl], mask[sl], radius, cv2.INPAINT_NS)
        donor = im.copy()
        donor.paste(Image.fromarray(patch), (x0, y0))
    if feather:
        alpha = alpha.filter(ImageFilter.GaussianBlur(feather))
    im.paste(donor, (0, 0), alpha)


def ink_mask(im, regions, test, n=1):
    a = np.array(im.convert("RGB")).astype("int16")
    mask = test(*a.transpose(2, 0, 1)) & (area(im, *regions) != 0)
    return inflated(mask.astype("uint8")*255, n)


def donor_image(bg, key, transform, outlines):
    a = source(key) if isinstance(key, int) else plate(key)
    x, y, s, t = transform
    patch = cv2.warpAffine(np.asarray(a), np.float32([[s, -t, x], [t, s, y]]), bg.size,
                           flags=cv2.INTER_CUBIC)
    heal(bg, area(bg, *outlines), 0, donor=Image.fromarray(patch), feather=.85)
    return bg


# Typography is sampled from the individual cards. Reuse the raster ordinals,
# CCC48 logo, party badges, star and original AYAKA logotype when possible.
GILT = ((0, "#fffdf1"), (.11, "#ffface"), (.23, "#f5db74"), (.31, "#e1ba37"),
        (.37, "#d4a20d"), (.55, "#d4a30c"), (.8, "#ebbc07"), (1, "#ffd604"))
RUBY = ((0, "#d60104"), (.47, "#ed4142"), (1, "#d80505"))
SCARLET = ((0, "#f90000"), (.4, "#ff0000"), (.42, "#c30000"), (1, "#a90000"))
BRASS = ((0, "#ffe27a"), (.5, "#fecc49"), (1, "#b7791a"))
DARK = "#411e10"
BLACK = "#080304"
PINK = "#fd479e"
POP = "seguibl"
HAND = "segoeprb"
BRUSH = "segoescb"


def logo(im, i, box, mini=False):
    """Compose the name in the original character's display style."""
    x, y, X, Y = box
    w, h = X-x, Y-y
    k = min(w/480, h/135) if mini else 1
    def ink(a, b, c, d, text, face=POP, fill="white", border=(), shade=None, **kw):
        edges = tuple((r*k, color) for r, color in border)
        if shade:
            dx, dy, blur, col, alpha = shade
            shade = (dx*k, dy*k, blur*k, col, alpha)
        if "depth" in kw:
            kw["depth"] *= k
        letter(im, (x+w*a, y+h*b, x+w*c, y+h*d), text, face, fill, edges, shade, **kw)
    if i == 2:
        if not mini:
            letter(im, (261, 262, 370, 292), "Red &", "georgiab")
            letter(im, (259, 303, 372, 333), "White", "georgiab")
            letter(im, (412, 276, 526, 320), "Idol", "georgiab", "#ef0013")
        title = ROWS[i]["eng"].removeprefix("Red & White Idol ").upper()
        ink(0, .12, 1, .88, title.replace(" ", "  "), "impact", GILT, [(2.4 if mini else 1.8, "#43210b")],
            None if mini else (4, 10, 4, BLACK, .9), depth=10, depth_color="#947304")
    elif i == 10:
        ink(0, 0, 1, 1, "Red Lancer", "timesbd", "#92081a", [(2.6, "#fffafd")],
            (1, 1, 5, "white", .98))
    elif i == 11:
        effect = dict(shear=.09, depth=3.5, depth_color="#3a0e0e")
        for rect, name in [((0, .24, .48, .83), "INTERVIEWER"), ((.50, 0, 1, 1), "AKIHA")]:
            ink(*rect, name, "impact", RUBY, [(1.6, "#240003")],
                (1, 2, 7, "black", .99), **effect)
    elif i == 26:
        if mini:
            ink(0, 0, 1, .24, "Sickly Kid Sister Idol", POP, "#ff8f93", [(5, "white")])
            ink(.1, .31, .9, .55, "in Quarantine", POP, "#ff8f93", [(5, "white")])
            ink(.02, .65, .98, 1, "Ishizue Kanata", POP, "#71b7fa", [(5, "white")])
        else:
            for pos, text, col in [((91, 148, 361, 185), "Sickly Kid", "#ff9094"),
                                   ((69, 204, 392, 241), "Sister Idol", "#ff9094"),
                                   ((47, 260, 417, 297), "in Quarantine", "#ff9094"),
                                   ((63, 327, 397, 387), "Ishizue", "#79b9fb"),
                                   ((96, 414, 424, 474), "Kanata", "#79b9fb")]:
                letter(im, pos, text, HAND, col, [(6, "white")], (2.3, 2.3, .8, "#55301d", .87), 4)
    elif i == 31:
        for coords, s in [((.09, 0, .93, .32), "Beheading Bunny"),
                          ((0, .4, 1, 1), ROWS[i]["eng"].removeprefix("Beheading Bunny "))]:
            ink(*coords, s, BRUSH, "white" if not mini else "black",
                [(1.5, "black" if not mini else "white")],
                (2, 4, 9, "black" if not mini else "white", 1), angle=2.7)
    elif i == 39:
        for pos, label, color in [((.16, 0, .84, .35), "Schoolgirl Idol", "#b68147"),
                                  ((0, .51, 1, 1), "Hinooka Homura", "#ffa5bf")]:
            ink(*pos, label, "ariblk", color, [(5, "white")], (1, 1, 5, "#714c66", .7), angle=-1)
    elif i == 44:
        ink(0, 0, 1, 1, "Mousney Idol", "ariblk", "#ff7484", [(4, "white"), (1, "#be424d")] if mini else [(1.4, "#bd4855")],
            (1, 3, 3, "#702c39", .81), shear=.042)
    elif i == 70:
        ink(.13, 0, .87, .23, "Fluffy Idol", "comicbd", "white", [(4, "#77451d")], angle=1.8)
        # Alternate the two original yolk colours on individual letters.
        advances = (61, 52, 62, 53, 53, 65, 62, 52, 28, 66)
        total = sum(advances)
        start = 0
        for j, (ch, advance) in enumerate(zip("FLUFFCUEID", advances)):
            end = start + advance/total
            # Leave room for both rotated contours. Area sampling confines
            # the antialiasing to the painted pixels on the miniature too.
            ink(start, .37-(j%3)*.026, end - (.031 if mini else .023), .97+(j%2)*.03, ch, "comicbd",
                "#ffb42c" if j%2 == 0 else "#ffdc04", [(4 if mini else 4.5, "#693b07")],
                (0, 2, 1, DARK, .7), angle=(1.5, -1.5, 1, -.5)[j%4], resample=Image.Resampling.BOX)
            start = end
    elif i == 74:
        for pos, s in [((0, 0, 1, .35), "Kamikaze Magical Girl"), ((0, .51, 1, 1), "JEANNE")]:
            ink(*pos, s, "georgiab", "#ff3424",
                [(1, "#2d0906"), (3.6, "white"), (5.6, "#200307")], (2, 3, 4, BLACK, .85))
    elif i == 77:
        ink(0, 0, 1, 1, "Ultimate Satsuki", "seguibli", "#ffa1a7",
            [(2.6, "white")], (0, 0, 7, "#ffa4c2", .94), angle=1.4)
    elif i == 95:
        for pos, s in [((.14, 0, .86, .32), "Idol Emperor"), ((0, .43, 1, 1), "Red Saber")]:
            ink(*pos, s, "georgiab", SCARLET, [(1.5, "#690000"), (6, BRASS)],
                (2, 4, 3.2, "black", 1), depth=4, depth_color="#3f0803")
    elif i == 100:
        # The dark field is the original, very deep extruded letter silhouette.
        ink(.038, 0, .962, .26, "Unidentified Flying Idol", "ariblk", "#98d9ff",
            [(8, "black")], perspective=.038, depth=9, depth_color="black")
        ink(0, .33, 1, 1, "AOZAKI AOKO", "ariblk", "#607efd",
            [(10, "black")], perspective=.067, depth=36, depth_color="black")
    elif i == 119:
        ink(0, 0, 1, 1, "ARMED GORGON", "georgiab", "black", [(2.4, "white")],
            (2, 2, 4, "#3c0a14", .82), shear=.085, angle=1.2)


def blackboard(im):
    # Same writing on the edge of the board across every classroom exposure.
    m = ink_mask(im, [(779, 131, 797, 242)], lambda r,g,b: (r>69) & (g>85), 1)
    heal(im, m, 0)
    for y, text in ((140, "Month"), (168, "Day"), (206, "On"), (218, "Duty")):
        letter(im, (774, y, 794, y+9), text, HAND, "#f5f6ef", angle=2, texture=.53, fit=True)


# --- Boss Introductions & Next-Episode Previews ---

def ray_repair(im, bg, mask, center, r0, r1):
    """Continue rays underneath missing ink along their original vanishing point."""
    y, x = np.indices(mask.shape, dtype=np.float32)
    dx, dy = x-center[0], y-center[1]
    length = np.hypot(dx, dy)
    scale = np.minimum((np.where(dx>0, 797, 2)-center[0])/(dx+1e-5),
                       (np.where(dy>0, 597, 2)-center[1])/(dy+1e-5))
    scale = np.maximum(1., np.minimum(1.5, scale))
    uv = (center[0]+dx*scale, center[1]+dy*scale)
    pattern = cv2.remap(np.array(im), *(z.astype("float32") for z in uv), cv2.INTER_CUBIC)
    fade = np.clip((length-r0)/(r1-r0), 0., 1.)
    fade *= np.clip((scale-1)*16, 0, 1)
    fade *= (cv2.remap(mask, *(z.astype("float32") for z in uv), cv2.INTER_NEAREST)==0)
    # On rays with no free outward sample, interpolate along the adjacent ray fan.
    lost = (length>r0)&(fade<.1)&(mask>0)
    if lost.any():
        filtered = cv2.inpaint(np.array(im), mask, 5, cv2.INPAINT_NS)
        pat = lost & (length>r1)
        if center[1] == 280:
            # Mirror the opposite side's matching streaks at the same elevation.
            mirrored = np.asarray(im)[:, ::-1]
            use = pat & (mask[:, ::-1]==0)
            filtered[use] = mirrored[use]
        pattern[pat] = filtered[pat]
        fade[pat] = .8
    return Image.composite(Image.fromarray(pattern), bg, Image.fromarray((fade*255).astype("uint8")))


def boss(i, im):
    def fix(regions, test, n, bg=None, soften=.35):
        mask = ink_mask(im, regions, test, n)
        heal(im, mask, 0, radius=5, donor=bg, feather=soften)
    if i == 2:
        # Trace the dress above the title, excluding the café floor on both sides.
        bg = donor_image(plate("84c5d08"), 117, (-24.54, -214.95, 1.2043, .2145), [
            (350, 367, 417, 367, 410, 416, 411, 430, 446, 480, 454, 515,
             337, 515, 304, 496, 348, 440, 355, 410, 349, 398, 352, 386)])
        # Below the photograph's frame, continue the two stocking edges to
        # the free original pixels at the feet.
        a = np.asarray(bg).copy()
        src = np.asarray(im)
        for y in range(514, 556):
            u = (y-514)/42
            for l, r, shift in [(331, 376, 6), (381, 460, 3)]:
                a[y, l:r] = (1-u)*a[512, l-int(u*shift):r-int(u*shift)] + u*src[557, l:r]
        bg = Image.fromarray(a)
        # The JP gold starts at radius 73. Clear just the flat lacquer
        # inside each seal, sampling the ink-free colour above the lettering.
        draw = ImageDraw.Draw(im)
        for cx in (315, 468):
            draw.ellipse((cx-70, 228, cx+70, 368), fill=im.getpixel((cx, 250)))
        m = ink_mask(im, [(5, 381, 795, 556)], lambda r,g,b: (g>105) & (r>=g-13) & (b<g-27) |
                     ((r>217)&(g>170)&(b<212)), 5)
        # Include the shadow of the JP strokes exposed above the English title.
        m[386:414, 431:445] = 255
        # Keep the exposed stockings and the lower edge of the cuffs.
        m[519:, 391:405] = 0
        m[535:, 416:450] = np.where(np.array(im)[535:, 416:450, 0] > 220,
                                       m[535:, 416:450], 0)
        bg = ray_repair(im, bg, m, (402, 287), 235, 342)
        y, x = np.indices(m.shape, dtype=np.float32)
        offset = (x-402)*.096
        donor = cv2.remap(np.asarray(im), x, y+offset, cv2.INTER_CUBIC)
        heal(bg, area(bg, (0, 365, 158, 402)), 0, donor=Image.fromarray(donor), feather=1.6)
        patch = np.array(bg)
        for yy in range(533, 558):
            u = (yy-532)/26
            patch[yy, 344:461] = ((1-u)*patch[532, 344:461]+u*src[558, 344:461])
        patch[558:564, 338:462] = src[558:564, 338:462]
        m[543:560, 352:458] = 255
        bg = Image.fromarray(patch)
        heal(im, m, 0, donor=bg, feather=.8)
        heal(im, area(im, (342, 560, 461, 588)), 0, donor=source(i), feather=.6)
        # Clear residual edge chroma along the outermost radial streak.
        fix([(693, 417, 799, 475)], lambda r,g,b: (r>138)&(g>69)&(g>b+32), 2)
        fix([(712, 422, 722, 438)], lambda r,g,b: g>25, 1)
        box = (20, 420, 781, 538)
    elif i == 10:
        # The small type below the original CCC48 square crosses both stockings.
        mask = area(im, (297, 465, 504, 515))
        a = np.array(im)
        for y in range(465, 516):
            t = (y-464)/52
            a[y, 292:509] = (1-t)*a[464, 292:509]+t*a[516, 292:509]
        bg = donor_image(Image.fromarray(a), 83, (-670.34, 368.59, 1.3824, -.7648),
                         [(329, 464, 384, 464, 394, 518, 344, 518),
                          (404, 464, 444, 464, 451, 518, 408, 518)])
        heal(im, mask, 0, donor=bg, feather=.55)
        box = (298, 473, 502, 508)
    elif i == 11:
        bg = donor_image(source(101), 116, (158.2, -57.3, 1.1926, 0), [
            (377, 236, 521, 231, 573, 266, 492, 262, 527, 296, 494, 286,
             466, 287, 498, 353, 448, 331, 466, 376, 388, 374)])
        fix([(406, 273, 576, 342), (570, 251, 772, 362)],
            lambda r,g,b: (r>128)&(r>g+67)&(r>b+70), 8, bg, 1.5)
        box = (389, 260, 766, 349)
    elif i == 26:
        bg = plate("ad2427")
        fix([(165, 193, 270, 543), (254, 103, 341, 526)],
            lambda r,g,b: ((r>218)&(g<185)&(b<180)) | ((b>213)&(r<170)&(g>116)) |
                          ((r>246)&(g>246)&(b>243)), 6, bg, .9)
        box = (0, 0, 450, 550)
    elif i == 31:
        # The kimono and obi are shared with the rotated portrait. The remainder
        # of the skirt extends beyond that plate, so use fine-grained local repair.
        regions = [(226, 169, 501, 250), (447, 196, 593, 215),
                   (157, 269, 360, 385), (310, 246, 480, 405), (476, 270, 629, 401)]
        mask = ink_mask(im, regions, lambda r,g,b: (r>194)&(g>183)&(b>179), 6)
        heal(im, mask, 0, radius=6)
        bg = donor_image(im.copy(), "45f80b", (-60, 299.2, .3198, -.5031),
                         [(137, 173, 410, 169, 416, 202, 280, 410, 149, 396)])
        heal(im, inflated(mask, 11), 0, donor=bg, feather=3)
        # Transfer the exposed calf, aligned along the axis of the raised leg.
        # Only the segment which was occluded by the white calligraphy is needed.
        a = np.array(im)
        y, x = np.indices(a.shape[:2])
        t = np.clip((x-532)/94, 0, 1)
        lower = 344.5 + .65*(x-549)
        upper = 312.5 + .85*(x-561)
        leg = (y<lower)&(y>upper)&(x>=546)&(x<638)
        raw = source(i)
        skin = np.asarray(raw)[417:427, 497:503].mean((0, 1))
        tint = np.clip(.67+.38*t-.12*np.exp(-abs(lower-y)/3.), .59, 1)
        a[leg] = tint[leg, None]*skin
        for v in (lower, upper):
            a[(abs(y-v)<.85)&(x>=550)&(x<635)] = (134, 81, 51)
        a = Image.fromarray(a)
        m = area(im, (548, 291, 626, 291, 626, 406, 548, 406))
        heal(im, m, 0, donor=a, feather=1.2)
        # Reinsert the original untouched cuff and the toe side of the shin.
        heal(im, area(im, (619, 359, 651, 377, 657, 411, 620, 393)), 0, donor=raw, feather=3.5)
        box = (151, 178, 620, 387)
    elif i == 39:
        s108 = source(108)
        bg = donor_image(s108.copy(), 88, (188.67, 16.7, 1.128, 0), [
            (278, 195, 467, 210, 454, 255, 441, 272, 423, 281, 422, 318, 457, 319, 471, 365,
             466, 380, 502, 406, 492, 418, 453, 406, 409, 434, 296, 429, 266, 382, 265, 344,
             240, 326, 236, 303, 247, 286, 273, 269, 249, 266, 253, 250, 260, 242, 244, 216)])
        heal(bg, area(im, (253, 316, 266, 289, 298, 276, 317, 300, 302, 309, 267, 330)),
             0, donor=s108)
        fix([(214, 224, 577, 301), (104, 296, 698, 409)],
            lambda r,g,b: ((r>230)&(g>135)&(g<205)&(b>153))|
                          ((r>145)&(r>g+31)&(b<105)) | ((r>242)&(g>236)&(b>236)), 4, bg, .7)
        blackboard(im)
        box = (111, 235, 689, 395)
    elif i == 44:
        bg = donor_image(plate("93e1e6"), 19, (174.4, .77, .998, 0), [
            (204, 204, 505, 211, 553, 251, 572, 286, 201, 284, 188, 243)])
        fix([(128, 212, 665, 276)], lambda r,g,b: (r>190)&(g<160)&(b<170), 5, bg, 1)
        box = (157, 222, 643, 266)
    elif i == 70:
        bg = donor_image(plate("85598b"), 61, (-103.22, -99.16, 1.2182, .2575), [
            (346, 207, 425, 204, 437, 265, 451, 265, 455, 258, 469, 262, 489, 291, 551, 274, 596, 290, 630, 325, 631, 364, 612, 397,
             599, 430, 561, 461, 367, 456, 365, 414, 380, 384, 394, 346, 372, 354, 316, 345,
             308, 357, 303, 334, 318, 318, 353, 324, 379, 318, 363, 290, 329, 297, 308, 278)])
        # Follow the outer ink of the arm and collar on the matching preview.
        bg = donor_image(bg, 61, (-103.22, -99.16, 1.2182, .2575),
                         [(360, 202, 432, 195, 424, 220, 427, 248, 444, 286,
                           397, 327, 365, 358, 303, 353, 309, 329, 334, 337, 363, 338,
                           375, 319, 369, 304, 335, 308, 316, 296, 308, 267, 345, 236)])
        fix([(123, 224, 662, 282), (76, 284, 724, 452)],
            lambda r,g,b: ((r>199)&(g>135)&(b<120)) | ((r>64)&(r>g+23)&(g>b+15)) |
                          ((r>230)&(g>225)&(b>223)), 4, bg, 1)
        box = (89, 230, 707, 429)
    elif i == 74:
        fix([(32, 203, 406, 270), (24, 274, 412, 376)],
            lambda r,g,b: (b<159)&(g<175), 6)
        box = (38, 215, 397, 364)
    elif i == 77:
        bg = donor_image(im.copy(), "e3a5aaa", (152.9, -9.55, .6437, 0),
                         [(154, 205, 666, 366)])
        m = ink_mask(im, [(98, 212, 701, 341)], lambda r,g,b:
                     (r>225)&(g>122)&(g<200)&(b>121)&(b<198)&(abs(g-b)<21), 5)
        heal(im, m, 0)
        m[:, :156] = m[:, 664:] = 0
        heal(im, m, 0, donor=bg, feather=1.7)
        box = (93, 238, 705, 319)
    elif i == 95:
        bg = donor_image(plate("072878"), 35, (-175.5, 2.68, .9936, 0), [
            (356, 199, 485, 189, 525, 248, 545, 291, 536, 334, 514, 381, 484, 411,
             433, 409, 409, 334, 411, 377, 396, 422, 348, 411, 242, 408, 221, 392,
             227, 370, 264, 322, 302, 259, 318, 230)])
        # Keep the black rose ornaments between the two tiers.
        fix([(201, 218, 585, 289), (148, 280, 666, 401)],
            lambda r,g,b: ((r>150)&(g<30)&(b<39))|((r>179)&(g>101)&(g>b+71)), 5, bg, .8)
        heal(im, area(im, (325, 210, 489, 231, 511, 356, 396, 398, 259, 395, 284, 289)),
             0, donor=bg, feather=1.6)
        box = (148, 223, 655, 389)
    elif i == 100:
        fix([(144, 279, 656, 460)], lambda r,g,b: (b>123)&(b>r+35)&(g>65), 3)
        box = (171, 293, 627, 449)
    elif i == 119:
        bg = donor_image(plate("b80608"), 12, (183.92, -42.87, 1.079, 0), [
            (263, 211, 484, 216, 585, 248, 618, 383, 225, 382, 247, 299)])
        m = ink_mask(im, [(36, 251, 224, 351), (162, 242, 630, 365), (604, 257, 763, 351)],
                     lambda r,g,b: ((r<35)&(g<29)&(b<42)) | ((r>205)&(g>190)&(b>188)), 3)
        bg = ray_repair(im, bg, m, (400, 280), 225, 338)
        # The leftmost rays run into the marble column at x=24. Draw the
        # fan from the same radial band immediately above the occlusion.
        y, x = np.indices(m.shape, dtype=np.float32)
        donor = cv2.remap(np.asarray(im), x, y-112*(400-x)/365, cv2.INTER_CUBIC)
        heal(bg, area(im, (24, 246, 140, 247, 140, 290, 31, 291)),
             0, donor=Image.fromarray(donor), feather=2.5)
        # Blend the recovered streaks into the free areas above and below.
        m = inflated(m, 2)
        heal(im, m, 0, donor=bg, feather=1.3)
        box = (49, 252, 751, 337)
    logo(im, i, box)


def rose_ink(r, g, b):
    return (r>198) & (r>g+52) & (b>g+27) & (b>92)


def pink_type(im, regions, white_edge=False):
    # Identify the ink first, then close counters. Pink borders surround the
    # white core of the large lettering, credit lines have the opposite order.
    m = ink_mask(im, regions, rose_ink, 1)
    if not white_edge:
        cc, _ = cv2.findContours(m, cv2.RETR_EXTERNAL, cv2.CHAIN_APPROX_SIMPLE)
        cv2.drawContours(m, cc, -1, 255, -1)
    heal(im, m, 3 if white_edge else 1, 4)


def sakura_preview(im):
    # The tilted photo uses the café background at 84% scale. Restore the
    # wood behind the original date's final "3" before compositing the logo.
    transform = np.float32([[.82613, .14796, 21.29], [-.14796, .82613, 92.53]])
    cafe = cv2.warpAffine(np.asarray(plate("20121165")), transform, im.size,
                          flags=cv2.INTER_CUBIC, borderMode=cv2.BORDER_REPLICATE)
    im.paste(Image.fromarray(cafe[457:477, 692:708]), (692, 457))

    # Continue the two straight edges of the 6px white frame through the
    # old title and artist credit. At the far right the title crosses a sock.
    y, x = np.mgrid[500:576, 62:232]
    edge = x - (.1787*y + 4.70)
    def blend(a, b, distance):
        return a + (b-a)*np.clip(distance[..., None]+.5, 0, 1)
    pink = np.asarray(im)[500:576, 58:59].astype(float)
    patch = blend(pink, 255., edge+6.2)
    patch = blend(patch, cafe[500:576, 62:232], edge)
    patch = blend(patch, np.asarray(im)[500:576, 240:241], x-(217+.44*(y-504)))
    patch = Image.fromarray(np.rint(patch).astype("uint8"))
    im.paste(patch.crop((0, 0, 170, 42)), (62, 500))
    im.paste(patch.crop((18, 42, 88, 76)), (80, 542))

    # Rebuild both small seals together so the bevel is continuous at
    # their shared seam. Downsample once, then set the lettering at final size.
    im.paste(Image.fromarray(cafe[469:502, 115:181]), (115, 469))
    scale = 8
    size = (66*scale, 34*scale)
    bevel = ((0, "#fff7d4"), (.24, "#ffdc75"), (.65, "#e7ab37"), (1, "#c67d21"))
    seals = gradient(size, bevel).convert("RGBA")
    alpha = Image.new("L", size)
    for cx, colour in [(17.5, "#e60012"), (48, "#ffffff")]:
        def disc(radius):
            return tuple(round(v*scale) for v in (cx-radius, 17-radius, cx+radius, 17+radius))
        ImageDraw.Draw(alpha).ellipse(disc(16), fill=255)
        ImageDraw.Draw(seals).ellipse(disc(14.2), fill=colour)
    seals.putalpha(alpha)
    seals = seals.resize((66, 34), Image.Resampling.LANCZOS)
    im.paste(seals, (115, 469), seals)
    # A full pixel between glyphs keeps the ampersand open at native size.
    for glyph, left, right in (("R", 121, 127), ("&", 128, 135), ("W", 136, 145)):
        letter(im, (left, 481, right, 491), glyph, "segoeuib")
    letter(im, (153, 481, 173, 491), "Idol", "verdanab", "#ef0013")


def clean_signature(im, i):
    # Independent title masks, keeping the English portions of logos intact.
    def fix(regions, test, n):
        heal(im, ink_mask(im, regions, test, n), 0, 4)
    dark = lambda r,g,b: (r<101)&(g<86)&(b<98)
    if i == 12:
        fix([(12, 501, 295, 541), (91, 496, 255, 510)], dark, 3)
    elif i == 15:
        fix([(16, 447, 307, 504)], lambda r,g,b: (r>222)&(g<191)&(abs(g-b)<24), 4)
    elif i == 19:
        fix([(56, 490, 189, 505)], lambda r,g,b: (r>222)&(g<174)&(b<180), 3)
    elif i == 35:
        fix([(72, 473, 216, 526), (207, 480, 242, 512)],
            lambda r,g,b: ((r>130)&(g<89)&(b<84))|((r>166)&(g>98)&(g>b+53)), 3)
        fix([(5, 267, 95, 303)], dark, 2)
        letter(im, (5, 272, 99, 291), "Tail slit", HAND, BLACK, [(1.5, "white")], angle=10)
    elif i == 38:
        fix([(65, 460, 233, 487), (63, 486, 235, 540)],
            lambda r,g,b: (r>144)&(r-g>56)&(g<137)&(b<144), 4)
    elif i == 61:
        fix([(45, 464, 210, 486), (32, 484, 222, 533)],
            lambda r,g,b: (r>81)&(r>g+24)&(g>b+20) | ((r>222)&(g>224)&(b>210)), 2)
    elif i == 72:
        # Neither line touches the leg. Reconstruct the narrow callout from
        # adjacent star dust on the very same colour wash.
        a = np.asarray(im)
        y, x = np.indices(a.shape[:2], dtype=np.float32)
        dust = cv2.remap(a, (785+np.abs(779-x)%11).astype("float32"),
                         y+np.sin(x*.28)*2, cv2.INTER_CUBIC)
        m = ink_mask(im, [(724, 410, 759, 530), (755, 372, 782, 518)],
                     lambda r,g,b: ((r>221)&(g<184)&(b<173)) | ((r<158)&(b>205)) |
                                   ((r>241)&(g>237)&(b>235)), 3)
        # Use the dust as a high-frequency detail layer on the inpainted gradient.
        m = inflated(m, 1)
        heal(im, m, 2, radius=6)
        grain = (dust.astype("int16")-cv2.GaussianBlur(dust, (7, 7), 1.8)).clip(-6, 7)
        restored = np.array(im).astype("int16")+grain
        heal(im, m, 0, donor=Image.fromarray(restored.clip(0, 255).astype("uint8")), feather=1.5)
    elif i == 83:
        fix([(674, 521, 772, 544)], lambda r,g,b: (r>110)&(r>g+33), 2)
    elif i == 88:
        fix([(87, 481, 202, 504), (57, 502, 236, 537)],
            lambda r,g,b: ((r>151)&(g>94)&(b<102)) | ((r>235)&(g>144)&(b>171)), 3)
    elif i == 91:
        fix([(571, 468, 723, 521)], lambda r,g,b: (b>146)&(b>r+30)&(g>72), 2)
    elif i == 111:
        fix([(598, 457, 724, 488), (585, 489, 738, 540), (574, 502, 586, 534)], dark, 3)
        # The JP calligraphy has a fine white outer stroke.
        pale = ink_mask(im, [(596, 455, 739, 540)], lambda r,g,b: (r>244)&(g>238)&(b>237), 2)
        heal(im, pale, 0, 4)
    elif i == 116:
        fix([(51, 494, 143, 532), (136, 485, 237, 537)],
            lambda r,g,b: (r>137)&(g<87)&(b<80), 4)
    elif i == 117:
        sakura_preview(im)


def shiki_notes(im):
    # Keep all original pen boxes and leader lines. Only the dark pen marks
    # within each callout are extracted. The rough sketches use separate masks.
    labels = [
        ((391, 3, 564, 24), ("Shiki concept",)),
        ((358, 109, 440, 148), ("Haori over", "shoulders")),
        ((325, 192, 350, 207), ("Sash",)),
        ((336, 299, 390, 317), ("Hand detail",)),
        ((414, 286, 461, 321), ("Bunny", "tail")),
        ((633, 396, 686, 429), ("Hakama", "skirt")),
        ((304, 472, 369, 515), ("Beheading", "Bunny", "crest")),
        ((404, 431, 462, 484), ("Bunny fur", "at wrists", "and ankles")),
        ((391, 552, 446, 569), ("Platform geta",))]
    m = ink_mask(im, [rect for rect, lines in labels] + [(276, 203, 290, 218),
                 (39, 65, 104, 77), (26, 63, 45, 70)], lambda r,g,b: (r<154)&(g<160)&(b<169), 1)
    heal(im, m, 0)
    # Free the upper margin from the older caption ink and retain the date.
    donor = source(111, "zh")
    heal(im, area(im, (21, 68, 104, 79)), 0, donor=donor, feather=1.1)
    heal(im, area(im, (393, 5, 561, 23)), 0, 4)
    for (x, y, X, Y), lines in labels:
        step = (Y-y)/len(lines)
        for j, line in enumerate(lines):
            letter(im, (x+1, y+j*step+2, X-1, y+(j+1)*step-2), line,
                   "Inkfree" if step>16 else HAND, "#302632", angle=1.1 if j==0 else -1.7, fit=True)


def rule(im, x, y, width, color="#f8cc59"):
    # Tapered, double-sided flourish in the original logo's gold.
    q = 4
    dec = Image.new("RGBA", (width*q, 11*q))
    d = ImageDraw.Draw(dec)
    for off, col in [(2, "#6e3f17"), (0, color)]:
        d.polygon([(0, 21+off), (width*2, 17+off), (width*4, 21+off),
                   (width*2, 25+off)], fill=col)
        for u in (23, width*4-23):
            d.polygon([(u-13, 21+off), (u, 9+off), (u+13, 21+off), (u, 33+off)], fill=col)
    dec = dec.resize((width, 11), Image.Resampling.LANCZOS)
    im.paste(dec, (x, y-5), dec)


def clear_bunny_crest(im):
    # The JP gold rules cross the bunny's ear and cheek, and the pink sign-off
    # cuts through its chin. Recover the surviving ink on adjacent blank paper.
    a = np.array(im)
    jp = np.asarray(source(111), dtype=np.int16)[533:570, 230:292]
    ink = (jp[..., 1] < 209) & (jp[..., 0] - jp[..., 1] < 45)
    a[533:570, 230:292] = np.where(ink[..., None], jp, a[543:580, 318:380])
    for line in ([(236, 479), (237, 484), (243, 495)],
                 [(243, 504), (239, 513), (235, 524)],
                 [(239, 536), (243, 540), (248, 542)],
                 [(286, 534), (279, 540), (271, 544)]):
        cv2.polylines(a, [np.int32(line)], False, (106, 81, 79), 1, cv2.LINE_AA)
    # Move the sketch into the 10px margin without scaling it or its callout.
    pen = Image.fromarray(a)
    mask = ink_mask(pen, [(232, 438, 290, 568)], lambda r, g, b: g < 198, 1)
    im.paste(pen)
    heal(im, mask, 1, 4)
    im.paste(pen, (10, 0), Image.fromarray(mask))


@lru_cache(maxsize=1)
def _emblem_template():
    original = source(130)
    size = (185, 83)
    alpha = original.getchannel("A").resize(size, Image.Resampling.LANCZOS)
    return original.size, (np.asarray(alpha) > 10).astype(np.uint8) * 255


def emblem(im, x, y, logo_img, *, shiki=False):
    # The JP template registers at 185 x 83 on all twelve cards and the curtain.
    # Remove its ink and JPEG fringe, preserving the art in the transparent gaps.
    size = (185, 83)
    orig_size, mask_patch = _emblem_template()
    mask = np.zeros((im.height, im.width), np.uint8)
    mask[y:y+83, x:x+185] = mask_patch
    heal(im, mask, 2, 5)
    if shiki:
        clear_bunny_crest(im)
    if logo_img is None:
        # Standalone scene renders use the same Part 1 master as production.
        if __package__:
            from . import heroine12_en_art_ui as ui
        else:
            import heroine12_en_art_ui as ui
        logo_img = ui.render(130)
    if logo_img.mode != "RGBA" or logo_img.size != orig_size:
        raise ValueError("Expected the RGBA hub/img_logo03.png master")
    mark = logo_img.convert("RGBa").resize(size, Image.Resampling.LANCZOS).convert("RGBA")
    im.paste(mark, (x, y), mark)


# Pixel bounds of each original miniature, keyed to its matching full size logo.
TITLES = {
    12:(16, 500, 293, 536), 15:(22, 457, 299, 494), 19:(54, 491, 191, 504),
    35:(72, 472, 241, 530), 38:(61, 459, 237, 530), 61:(35, 466, 222, 528),
    72:(590, 424, 786, 514), 83:(673, 524, 771, 541), 88:(56, 483, 235, 533),
    91:(575, 472, 715, 508), 111:(599, 461, 742, 536), 116:(30, 487, 259, 533),
    117:(46, 505, 250, 535)}


def preview(i, im, logo_img=None):
    lines = ROWS[i]["eng"].splitlines()
    hero = PREVIEW_HERO[i]
    dx, dy = {72:(-506, -236), 83:(-486, 0), 91:(-486, 0), 111:(-486, 0)}.get(i, (0, 0))
    # The two preview alignments follow the empty side of each portrait.
    if i != 15:
        pink_type(im, [(27, 21, 774, 70)])
        if i == 111:
            shiki_notes(im)
            # Rebuild the blurred speckled wash behind the corner annotation.
            stars = np.asarray(source(i))
            dust = np.roll(stars, -58, axis=0).copy()
            dust[:80, :116] = np.asarray(source(72))[68:148, :116][::-1]
            heal(im, area(im, (36, 40, 101, 73)), 1, donor=Image.fromarray(dust), feather=5)
            heal(im, area(im, (390, 7, 417, 27)), 0, 6, feather=1.4)
        top = ((0, "white"), (.62, "#fffdfd"), (1, "#ffd8ec"))
        letter(im, (68, 27, 732, 57), lines[0].replace("update", "Update"),
               POP, top, [(3.6, PINK)], (0, 1.5, 2, "#ac285f", .49))
        rule(im, 59, 65, 682, "#ffe18b")
    if i == 15:
        pink_type(im, [(343, 535, 777, 577)])
        pink_type(im, [(25, 514, 286, 575)], True)
    else:
        pink_type(im, [(513+dx, 528+dy, 780+dx, 576+dy)])
        pink_type(im, [(453 if i==72 else 510 if dx else 25, 546,
                        787 if dx else 316, 576)], True)
    clean_signature(im, i)
    if i == 88:
        # Restore the buckle from the localized exposure where the credit differs.
        heal(im, area(im, (251, 547, 291, 573)), 0, donor=source(i, "zh"), feather=1.5)
    if i == 111:
        # The left platform shoe is intact. Register its toe and strap over
        # the same shoe detail hidden by the artist credit on the right.
        shoe = np.asarray(source(111))
        M = np.float32([[-1.10, .22, 981], [.02, .99, -4]])
        donor = Image.fromarray(cv2.warpAffine(shoe, M, im.size, flags=cv2.INTER_CUBIC))
        heal(im, area(im, (552, 542, 598, 542, 609, 562, 608, 588, 550, 589)),
             0, donor=donor, feather=1.3)
        ankle = cv2.warpAffine(shoe, np.float32([[-1., 0., 1056], [0., 1., 4]]), im.size)
        heal(im, area(im, (575, 504, 595, 502, 594, 541, 578, 542)),
             0, donor=Image.fromarray(ankle), feather=1.2)
    emblem(im, 546+dx, 444+dy, logo_img, shiki=i == 111)
    logo(im, hero, TITLES[i], mini=True)
    last = (364, 543, 771, 569) if i == 15 else (516+dx, 538+dy, 772+dx, 567+dy)
    if i == 111:
        last = (16, 538, 237, 567)
    letter(im, last, lines[-1], "seguibli", "white", [(3, PINK)], (1, 1, 2, "#ad2d70", .53))
    credits = lines[2:4] if i == 15 else lines[3:4]
    for j, line in enumerate(credits):
        y = 519 + j*29 if i == 15 else 550
        x, X = (447, 765) if i == 72 else (610, 787) if i == 111 else (505, 780) if dx else (25, 304)
        letter(im, (x, y, X, y+20), line, POP, "#e74894", [(2.6, "white")],
               (0, 0, 2, "white", .74), fit=True, align="left" if not dx else "center")


# --- Podiums, Plaques, Comics & Credits ---

def podium_hair_mask(orig16):
    """Extract the exact foreground hair lock hanging in front of podium frame 16."""
    p14 = np.asarray(source(14).convert("RGB"))
    p16 = np.asarray(orig16.convert("RGB"))
    diff = np.abs(p16.astype(np.int16) - p14.astype(np.int16)).max(axis=2)
    mask = np.zeros(p16.shape[:2], np.uint8)
    sub = (diff[215:250, 204:252] > 14).astype(np.uint8) * 255
    sub = cv2.morphologyEx(sub, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
    mask[215:250, 204:252] = sub
    poly = area(orig16, (204, 205, 251, 205, 251, 248, 238, 241, 214, 231))
    mask &= poly
    return mask


def podium(i, im):
    # Clone the panel's own lit and shadowed fibres. In frame 16 the text stays at the
    # exact same box position as frames 14/34/46/66, and the hair lock composites in front.
    orig16 = im.copy() if i == 16 else None
    hair = podium_hair_mask(orig16) if i == 16 else None
    a = np.array(im)
    ink = area(im, (215, 237, 303, 279))
    if hair is not None:
        ink[hair != 0] = 0
    mask = inflated(((a[..., 0]<156) & (ink>0)).astype("uint8")*255, 1)
    if hair is not None:
        mask[hair != 0] = 0
    y, x = np.nonzero(mask)
    # Sample from the clean margins on the same face of the wooden box.
    a[y, x, :3] = a[y, np.where(x%6<3, 212+x%3, 305+x%3), :3]
    im.paste(Image.fromarray(a), mask=Image.fromarray(mask))
    # Keep the exact same alignment across every podium frame; composite hair back on top.
    for rect, word in zip(((228, 235, 292, 255), (220, 260, 300, 281)), ROWS[i]["eng"].split(), strict=True):
        letter(im, rect, word, BRUSH, "#1a0b0a", [(.55, "#1d0e0b")],
               angle=-1.0, perspective=.018, texture=.11)
    if hair is not None:
        im.paste(orig16, mask=Image.fromarray(hair))


def complaint(im):
    # The plaque is a narrow, translucent night-sky panel, outlined by hand.
    m = ink_mask(im, [(593, 344, 624, 413)], lambda r,g,b: (g>83)&(r>73), 1)
    heal(im, m, 0)
    for y, x, w, word in [(347, 592, 29, "Red"), (367, 590, 35, "is a"), (387, 590, 38, "pain")]:
        letter(im, (x, y, x+w, y+18), word, HAND, "#fffffa",
               [(.35, "#fffdf8")], angle=-2.8, texture=.38)


def comic(i, im):
    def white(*regions):
        # These are the original white drawing paper and the empty balloon.
        m = ink_mask(im, regions, lambda r,g,b: (r<255)&(b<255)&(g<255), 0)
        a = np.array(im)
        a[m>0, :3] = 255
        im.paste(Image.fromarray(a))
    def type_line(rect, text, face="comicbd", angle=0, col="#0c090e"):
        letter(im, rect, text, face, col, angle=angle)
    if i == 6:
        m = ink_mask(im, [(254, 478, 661, 514)], lambda r,g,b: (r>212)&(g>212)&(b>212), 2)
        heal(im, m, 0)
        letter(im, (232, 481, 674, 512), ROWS[i]["eng"], "segoeuib",
               "white", [(.9, "#30303c")], (1, 1, 1.2, BLACK, .82))
    elif i == 43:
        white((54, 44, 76, 84), (72, 83, 92, 117), (30, 114, 55, 150),
              (15, 189, 49, 259), (21, 258, 53, 325))
        call, beats, upper, lower = ROWS[i]["eng"].split(" / ")
        for (y, x, d), beat in zip([(53, 31, 46), (86, 43, 47), (124, 6, 50)],
                                    beats.split(), strict=True):
            type_line((x, y, x+d, y+15), beat, HAND, -9)
        for (y, x0, x1), s in zip([(200, 10, 48), (236, 16, 47), (272, 14, 54)],
                                  call.split(), strict=True):
            type_line((x0, y, x1, y+29), s, "comicz", 6)
        m = ink_mask(im, [(433, 230, 785, 288), (497, 344, 773, 425)],
                     lambda r,g,b: (r>97)&(g>92)&(b>92)&(abs(b-r)<32)&(abs(g-r)<31), 1)
        heal(im, m, 0)
        type_line((435, 239, 750, 281), upper, "comicz", 3, "#aaa5a5")
        type_line((509, 365, 749, 409), lower, "comicz", -7, "#aaa5a5")
    elif i == 60:
        m = ink_mask(im, [(618, 131, 724, 171), (734, 64, 799, 123), (733, 218, 799, 399)],
                     lambda r,g,b: r<163, 2)
        # Estimate the two paper gradients independently above and below the ink.
        arr = np.asarray(im)
        fill = arr.copy()
        for x0, x1, lo, hi in ((616, 727, 124, 181), (732, 800, 57, 125), (732, 800, 210, 414)):
            t = np.linspace(0, 1, hi-lo)[:, None, None]
            fill[lo:hi, x0:x1] = ((1-t)*arr[lo-4:lo, x0:x1].mean(0)+t*arr[hi:hi+4, x0:x1].mean(0))
        heal(im, m, 0, donor=Image.fromarray(fill), feather=1.55)
        for x, y, w, lines in [(618, 134, 102, ("Ciel covers", "her eyes.")),
                               (735, 72, 60, ("S.E.", "BANG!")),
                               (735, 221, 61, ("Ciel:", "“My", "eyes!", "My", "eyes!", "Aah!", "My", "eyes!", "Urk!", "My", "eyes!”"))]:
            for j, line in enumerate(lines):
                letter(im, (x, y+19*j, x+w, y+19*j+15), line, "timesbd", "#242021",
                       fit=True, align="left")
    elif i == 63:
        # Read the narration from upper left to lower right.
        white((117, 42, 231, 111), (119, 107, 192, 279), (125, 283, 141, 311),
              (578, 325, 730, 425), (578, 423, 692, 459), (578, 457, 650, 562))
        for x, y, w, lines in [(106, 54, 174, ("I've only", "just begun", "to climb...")),
                               (569, 333, 182, ("...this", "endless", "hill of", "heroines..."))]:
            for j, line in enumerate(lines):
                letter(im, (x, y+48*j, x+w, y+48*j+35), line, "comicbd", "black",
                       [(1, "black"), (3, "white")], fit=True)
    elif i == 68:
        m = ink_mask(im, [(126, 87, 173, 135), (179, 131, 244, 159)], lambda r,g,b: r<192, 1)
        heal(im, m, 0)
        if letter.__name__ == "letter":
            def warp_book(lines, face_name, quad, pad_ratio=0.14):
                f = font(face_name, 140)
                alpha = book_alpha(f, lines, quad, im.size, pad_x=pad_ratio, pad_y=pad_ratio)
                im.paste("#100d13", (0, 0), alpha)
            warp_book(["Serves", "you right!"], "comicbd", [(124, 73), (176, 114), (151, 153), (99, 113)])
            warp_book(["LOL"], "comicz", [(193, 126), (255, 136), (241, 166), (180, 156)])
    elif i == 79:
        white((91, 161, 153, 328), (102, 328, 154, 449), (156, 105, 226, 218), (224, 131, 229, 149),
              (153, 139, 215, 140, 238, 201, 207, 217, 153, 216),
              (152, 219, 246, 313), (144, 262, 254, 289), (161, 318, 240, 335), (161, 335, 234, 367))
        type_line((77, 167, 217, 218), "FOOD", "comicz", 5)
        type_line((103, 232, 183, 276), "IS", "comicz", -4)
        type_line((80, 290, 231, 344), "CALORIES!", "comicz", 5)
    elif i == 87:
        units = ((41, 18, 106, 57), (129, 111, 177, 141), (166, 49, 222, 81),
                 (263, 82, 324, 120), (373, 38, 421, 80), (443, 135, 491, 161),
                 (532, 50, 598, 87), (662, 20, 726, 52), (209, 461, 239, 487),
                 (160, 492, 184, 521), (189, 509, 214, 537), (271, 516, 296, 546),
                 (268, 555, 306, 580))
        # Clear black ink only, preserving the rounded edges of the paper.
        top_ink = ink_mask(im, units[:8], lambda r, g, b: r < 198, 1)
        im.paste("white", (0, 0, im.width, im.height), Image.fromarray(top_ink))
        a = np.asarray(im)
        _, labels, stats, _ = cv2.connectedComponentsWithStats((a[..., 0]<130).astype("uint8"))
        dots = [n for n, (x,y,w,h,size) in enumerate(stats)
                if 156<=x<=305 and 460<=y<=578 and w<25 and h<23 and size>23]
        mask = inflated(np.isin(labels, dots).astype("uint8")*255, 1)
        im.paste("white", (0, 0, im.width, im.height), Image.fromarray(mask))
        # The five silent balloons are part of the original drawing.
        above, below, silence = ROWS[i]["eng"].split(" / ")
        assert silence == "..." and len(above.split()) == 8
        for j, (rect, word) in enumerate(zip(units, above.split() + below.split(), strict=True)):
            x, y, X, Y = rect
            h = min(19, round((X-x)*.39))
            letter(im, (x, (y+Y-h)/2, X, (y+Y+h)/2), word, "comicz", "#0c090e",
                   [(1.6, "white")] if j >= 8 else (), angle=(6, -9, -6)[j%3])
    elif i == 101:
        # Reconstruct the smooth whiteboard gradient cleanly, removing both dark kanji and their bright [255,255,255] JP halo.
        arr = np.asarray(im, dtype=np.float32)
        x0, x1, y0, y1 = 345, 458, 391, 434
        top_row = np.median(arr[386:390, x0:x1], axis=0)
        bot_row = np.median(arr[434:438, x0:x1], axis=0)
        top_row = cv2.GaussianBlur(top_row[None, :, :], (15, 1), 0)[0]
        bot_row = cv2.GaussianBlur(bot_row[None, :, :], (15, 1), 0)[0]
        t = np.linspace(0.0, 1.0, y1 - y0)[:, None, None]
        grad = np.clip((1.0 - t) * top_row[None, :, :] + t * bot_row[None, :, :], 0, 255).astype(np.uint8)
        patch = arr.astype(np.uint8).copy()
        patch[y0:y1, x0:x1] = grad
        mask = np.zeros(arr.shape[:2], np.uint8)
        mask[y0:y1, x0:x1] = 255
        heal(im, mask, 0, donor=Image.fromarray(patch), feather=1.5)
        letter(im, (347, 397, 455, 426), "Interviews", BRUSH, "#191511", angle=1.2)
    elif i == 102:
        white((24, 26, 394, 508))
        # Leave x=[22..140], y=[425..492] clean for the delayed (laughs) overlay at (211, 457).
        for y, word, w in [(36, "The big", 216), (118, "difference", 318),
                           (200, "from Saber?", 346), (322, "Sex appeal?", 346)]:
            letter(im, ((421-w)/2, y, (421+w)/2, y+62), word, "palabi", "black")


def md5_name(tag):
    return hashlib.md5(tag.encode("ascii")).hexdigest()


_CREDIT_BG_MAP = {
    md5_name(f"credit-{ep}_0{side}"): (
        md5_name(f"credit-{({2: 1, 3: 1, 5: 4, 6: 4, 9: 8}.get(ep, ep) if side == 1 else ep)}_0{side}bg"),
        side,
    )
    for ep in range(1, 14)
    for side in (1, 2)
}


def credit_background(i):
    stem = Path(ROWS[i]["path"]).stem
    match = _CREDIT_BG_MAP.get(stem)
    if match is None:
        raise ValueError(ROWS[i]["path"])
    bg_hash, side = match
    return plate(bg_hash), side


@lru_cache(maxsize=1)
def _type_moon_monogram():
    a = np.asarray(source(75).crop((515, 519, 589, 580)))
    alpha = Image.fromarray(np.clip((a[..., 0].astype(float) - 50) * 1.32, 0, 255).astype("uint8"))
    return Image.fromarray(a), alpha, alpha.filter(ImageFilter.MaxFilter(5))


def credits(i):
    im, side = credit_background(i)
    lines = ROWS[i]["eng"].splitlines()
    if lines[-1] == "Red is a pain":
        complaint(im)
        lines.pop()
    light = i in (3, 47)
    outline = "#8f3f54" if light else "#193459"

    def run(x, y, w, s, h=16, title=False):
        letter(im, (x, y, x+w, y+h), s, "segoeuib" if title else "seguisb",
               "#fff2cf" if title else "#ffffff", [(1, outline)],
               (1, 1.6, 1.6, "#490e24" if light else "#07162f", .91),
               fit=True, align="left")

    def block(x, y, title, names, width=345, h=16):
        run(x, y, width, title, h-1, True)
        for j, line in enumerate(names):
            run(x, y+21+j*22, width, line, h)
        return y+31+22*len(names)

    if side == 1:
        p = lines.index("Gold Heroine")
        k = next(j for j, s in enumerate(lines) if s.startswith("Adventure Direction"))
        y = block(34, 23, "Series & Supervision", ["Kinoko Nasu"])
        prefix = "Script & Battle" if "& Battle" in lines[1] else "Script"
        y = block(34, y, prefix, [lines[1][len(prefix):].strip()])
        if p == 3:
            role, name = lines[2].split(": ")
            y = block(34, y, role, [name])
        heroine = [lines[p+1]]
        if i == 27:
            heroine = [lines[p+1].removesuffix(" Ishizue Kanata"), "Ishizue Kanata"]
        y = block(34, y, "Gold Heroine", heroine)
        y = block(34, y, lines[p+2], [lines[p+3]])
        x = 411
        y = block(x, 23, "Adventure Direction & Script", ["Seibee"])
        y = block(x, y, "Art", ["Takashi Takeuchi, Hirokazu Koyama,", "BLACK, Takao Aotsuki, Shimokoshi"])
        for s in lines[k+1:]:
            key, name = s.split(": ", 1)
            y = block(x, y, key, [name])
        for s in lines[p+4:k]:
            for j, field in enumerate(s.split(" / ")):
                run(34, 291+j*24, 355, field, 14)
    else:
        # Keep the complete right-hand celestial drawing exposed. The closing
        # frame has a different composition with the actors on both sides.
        fields = [s.split(": ", 1) if ": " in s else ["Engine", s] for s in
                  lines[:-1] + lines[-1].split(" / ")]
        def credit_row(x, y, label, names, width, h):
            # Keep the programme title, actors and studios on separate baselines.
            if label == "Engine":
                label, names = "O2 Engine", "NovelSphere"
            if label == "Web Radio":
                title, cast = names.split(" — ")
                actors, studios = cast.split(", Studio ")
                values = (title, actors, "Studio " + studios)
            else:
                values = (names,)
            run(x, y, 138, label, h, True)
            for j, value in enumerate(values):
                run(x+150, y+j*23, width, value, h)
            return y + 23*(len(values)-1)

        def production(x, y, logo_x, logo_y):
            label, name = fields[-1]
            if (label, name) != ("Planning & Production", "TYPE-MOON"):
                raise ValueError("Unexpected production credit")
            run(x, y, 166, label, 14, True)
            # Preserve the original TYPE-MOON wordmark and monogram together.
            monogram, alpha, dilated_alpha = _type_moon_monogram()
            if light:
                im.paste(outline, (logo_x, logo_y, logo_x+74, logo_y+61), dilated_alpha)
            im.paste(monogram, (logo_x, logo_y), alpha)

        if i == 47:
            # Keep all copy above the characters on the final spring plate.
            for x, column in ((20, fields[:6]), (411, fields[6:-1])):
                y = 16
                for label, names in column:
                    y = credit_row(x, y, label, names, 224, 14) + 26
            production(411, 159, 588, 135)
        else:
            y = 23
            for label, names in fields[:-3]:
                y = credit_row(26, y, label, names, 225, 15) + 29
            for x, (label, names) in zip((260, 476), fields[-3:-1], strict=True):
                run(x, 511, 130, label, 14, True)
                run(x, 539, 203 if x == 260 else 151, names, 17)
            production(614, 511, 660, 527)
    return im


# --- Scene Dispatch, Export & Comparison Sheets ---

def render_scene(i, logo_img=None, original=None):
    if i in _CREDITS_SET:
        return credits(i)
    im = source(i) if original is None else original.copy()
    if i in _BOSSES_SET:
        boss(i, im)
    elif i in _PREVIEWS_SET:
        preview(i, im, logo_img)
    elif i in _BOARDS_SET:
        blackboard(im)
    elif i in _PODIUMS_SET:
        podium(i, im)
    elif i in _SIGNS_SET:
        complaint(im)
    elif i in _COMICS_SET:
        comic(i, im)
    else:
        raise ValueError(i)
    return im


def render_part2(out_dir, logo_img=None):
    """Write image/<original hash>.<ext> below out_dir, checking every readback."""
    out = Path(out_dir)
    for i in SCENES:
        row = ROWS[i]
        reference = reference_path(i)
        data = reference.read_bytes()
        if sha256_bytes(data) != row["jp_sha256"]:
            raise ValueError(row["path"])
        # Rendering uses the verified JP plate. File format and alpha come from the site.
        site = SITE / row["original"]
        with (Image.open(BytesIO(data)) as original,
              (Image.open(site) if site != reference else nullcontext(original)) as src):
            dest = out / row["path"]
            dest.parent.mkdir(parents=True, exist_ok=True)
            result = render_scene(i, logo_img, original)
            result.save(dest, src.format, quality=100 if i in (2, 117) else 98, subsampling=0)
            with Image.open(dest) as check:
                check.load()
                if (check.size, check.format, check.mode) != (src.size, src.format, src.mode):
                    raise ValueError(dest)
                if src.mode == "RGBA" and not np.array_equal(np.asarray(src)[..., 3], np.asarray(check)[..., 3]):
                    raise ValueError(f"Alpha changed: {dest}")
    return set(PART2_PATHS)


def comparison(out_dir, rows, dest, width):
    h = [round(min(width/ROWS[i]["size"][0], 1.3)*ROWS[i]["size"][1]) for i in rows]
    sheet = Image.new("RGB", (3*(width+12)+12, sum(h)+len(h)*44+14), "#20232b")
    draw = ImageDraw.Draw(sheet)
    y = 10
    for i, height in zip(rows, h):
        for j, tag in enumerate(("JP Original", "ZH Reference", "NEW EN")):
            path = reference_path(i, ("jpn", "zh")[j]) if j < 2 else Path(out_dir)/ROWS[i]["path"]
            with Image.open(path) as im:
                w = round(im.width*height/im.height)
                thumb = im.convert("RGBA").resize((w, height), Image.Resampling.LANCZOS)
            x = 12+j*(width+12)
            draw.text((x, y), f"{tag}    /    {i:03}    {Path(ROWS[i]['path']).stem[:12]}",
                      font=font("seguisb", 20), fill="#ffe2a2" if j==2 else "#efeff1")
            sheet.paste(thumb, (x+(width-w)//2, y+32), thumb)
        y += height + 44
    sheet.save(dest, compress_level=3)


if __name__ == "__main__":
    output = WORK / "en_art_part2"
    print("Part 2:", len(render_part2(output)), "textures", flush=True)
    comparison(output, BOSSES, WORK / "review_en_part2_bosses.png", 800)
    comparison(output, PREVIEWS + COMICS + PODIUMS + BOARDS + SIGNS + CREDITS,
               WORK / "review_en_part2_yokoku_manga.png", 680)
