"""Render and verify Korean/Russian/French/Spanish Re-ACT VN cards and the original 80-slot roll.

Run with python -B. The only target is .build/work/i18n_5lang_art/vn.
Optional source/content/{kor,rus,fra,spa}/vn/vn_{ko,ru,fr,es}.json supplies ui and credits.
Use bg_cards there or in vn_{ko,ru,fr,es}_bg_cards.json, keyed by BG number.
Values are strings or arrays of lines. BG90 uses ○○ as a drawing instruction.
The last layer wins. Missing translations come from the Japanese-based copy below.
"""

import argparse
from functools import lru_cache
from io import BytesIO
import json
import os
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
from fontTools.ttLib import TTFont
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import require, require_file_set, sha256_bytes as digest, sha256_file
PACKAGE = ROOT / "vn_ingame/packages/react-story-opening"
V2 = ROOT / ".build/work/vn_v2"
OUT = ROOT / ".build/work/i18n_5lang_art/vn"
FONTS = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
sys.path.insert(0, str(ROOT / "vn_ingame"))
import background_text as bg

LANGS = {"kor": "ko", "rus": "ru", "fra": "fr", "spa": "es"}
HEADINGS = {0, 17, 28, 44, 50}
IDS = sorted(i for i in range(124) if bg.regions(i))
IDS_SET = frozenset(IDS)
TITLES = {i: "chapter.mb" + key for i, key in zip(bg.CHAPTER, bg.TITLE_KEYS, strict=True)}
TITLE_TO_ID = {key: i for i, key in TITLES.items()}
LOGO_SHA = "d67d562d3888701080fbc098a5064e3ba2fabffee8d7cc7fdcfb12a54880b217"
BLACK, WHITE, RED = bg.BLACK_SHADOW, bg.WHITE, bg.RED

_SKIP_CARD_KEYS = frozenset(("meta", "schema", "language", "credits", "ui"))
_GROUP_CARD_KEYS = frozenset((
    "opening", "openings", "chapter", "chapters", "locations", "calculations",
    "panels", "stops", "cards_71_72", "status", "cards", "bg_cards",
))
_CARD_KEY_RE = re.compile(r"(?:.*[\\/])?(?:BG[_-]?)?(\d+)(?:\.png)?", re.I)
_UI_PREFIX_RE = re.compile(r"^[A-O]\s*[·•:—–.\-/]\s*")
_BG90_OO_RE = re.compile(r"\bOO\b")
_CJK_RE = re.compile(r"[\u3041-\u3096\u30a1-\u30fa\u3400-\u9fff]")
_SCRIPT_RE = {
    "kor": re.compile(r"[가-힣]"),
    "rus": re.compile(r"[А-Яа-яЁё]"),
    "fra": re.compile(r"[A-Za-zÀ-ÿŒœŸ]"),
    "spa": re.compile(r"[A-Za-zÀ-ÿŒœŸ]"),
}
_NOBREAK_RE = re.compile(
    r"(?<=\d) (?=\d{3}\b)|(?<=№) (?=\d)|(?<=[Nn]°) (?=\d)|(?<=[Nn]\.º) (?=\d)| (?=[!?:;»])|(?<=[«¡¿]) "
)
_WRAP_LINKS = frozenset({
    "и", "а", "но", "в", "с", "к", "на", "от", "из", "же", "о", "у", "по", "я", "не", "за", "для", "№",
    "le", "la", "les", "de", "du", "des", "un", "une", "à", "au", "aux", "en", "et", "ou", "ce", "se", "ne",
    "el", "lo", "los", "las", "y", "o", "a", "por", "con", "sin", "del", "al", "que", "su", "n°", "n.º",
})
_BG_FILE_RE = re.compile(r"(?:prologue/)?backgrounds/BG(\d+)\.png")
_STAR_SPLIT_RE = re.compile("(★)")
_DIM_BAND_LUT_RGB = [max(1, round(v * .216)) for v in range(256)] * 3
_RING_BIN_LUT = [0] * 71 + [255] * 185


# Right-only credits keep their original slots and professional aliases.
STAFF_SLOTS = (
    0, 3, 6, 9, 10, 13, 17, 18, 19, 20, 21, 22, 23, 24, 28, 29, 30, 31, 32, 33, 36,
    38, 42, 44, 45, 46, 50, 51, 52, 53, 55, 56, 58, 59, 60, 62, 63, 64, 70, 71, 78,
)
STAFF_KEYS = frozenset(f"staff_{n:02}" for n in STAFF_SLOTS)


# --- Source loading & text helpers ---


def relative(path):
    return path.relative_to(ROOT).as_posix()


def read(path, inputs):
    data = path.read_bytes()
    inputs[relative(path)] = digest(data)
    return json.loads(data.decode("utf-8-sig"))


def card_values(table):
    """Allow a flat mapping, or named groups containing the same mapping."""
    for key, value in table.items():
        key_lower = key.lower()
        if key_lower in _SKIP_CARD_KEYS:
            continue
        if isinstance(value, dict) and key_lower in _GROUP_CARD_KEYS:
            yield from card_values(value)
            continue
        match = _CARD_KEY_RE.fullmatch(key)
        i = int(match[1]) if match else TITLE_TO_ID.get(key)
        require(i in IDS_SET, f"Unknown VN card {key}")
        if isinstance(value, dict):
            value = next((value[k] for k in ("text", "lines", "rows", "title", "label") if k in value), None)
        if isinstance(value, list):
            if i in bg.CALCULATIONS:
                value = "\n".join(value)
            elif 71 <= i <= 76:
                require(len(value) in (1, len(bg.regions(i))), key)
                value = value[-1]
        require(isinstance(value, str) and value.strip(), f"Empty or invalid BG{i}")
        yield i, value.strip()


def translations(lang, inputs):
    short = LANGS[lang]
    stem = ROOT / f"source/content/{lang}/vn/vn_{short}"
    glossary = read(ROOT / "source/data/glossary_5lang.json", inputs)
    texts = {}
    credits = {}
    sources = {}
    credit_sources = {}
    for suffix in (".json", "_ui.json", "_bg_cards.json"):
        path = stem.with_name(stem.name + suffix)
        if not path.is_file():
            continue
        doc = read(path, inputs)
        name = relative(path)
        ui = doc.get("ui", doc if suffix == "_ui.json" else {})
        for i, key in TITLES.items():
            if key in ui:
                title = _UI_PREFIX_RE.sub("", ui[key].strip())
                require(title, key)
                texts[i], sources[i] = title, name + "#" + key
        for key, line in doc.get("credits", {}).items():
            require(key in STAFF_KEYS and isinstance(line, str) and line.strip(), key)
            credits[key], credit_sources[key] = line.strip(), name
        layer = doc.get("bg_cards", doc if suffix == "_bg_cards.json" else {})
        for i, value in card_values(layer):
            texts[i], sources[i] = value, name + f"#BG{i}"
    require(credits.keys() == STAFF_KEYS, f"{lang} missing staff credit keys")
    if lang == "rus":
        # BG63 ends in the nominative institution name. Limit this spelling
        # correction to the caption, without replacing inflected prose.
        atlas = glossary["lore_terms"]["atlas_institute"][lang]
        texts[63] = texts[63].replace("{atlas_institute}", atlas)
        if texts[63].endswith("Институт Атлас."):
            texts[63] = texts[63].removesuffix("Институт Атлас.") + atlas + "."
    if lang in ("fra", "spa"):
        texts[90] = _BG90_OO_RE.sub("○○", texts[90])
    if 62 not in texts:
        texts[62], sources[62] = texts[61], sources[61]
    require(sorted(texts) == IDS and texts[61] == texts[62], f"{lang} BG61/62 mismatch")
    require(texts[90].count("○○") == 1, f"{lang} BG90 must contain the ○○ pair")
    marks = "★*" if lang in ("fra", "spa") else "★"
    require(sum(credits["staff_59"].count(mark) for mark in marks) == 1,
            f"{lang} expected one Hiiragi mark")
    script_re = _SCRIPT_RE[lang]
    for i, value in texts.items():
        require(script_re.search(value) and not _CJK_RE.search(value),
                f"{lang} BG{i} lacks localized text")
    return texts, sources, credits, credit_sources


@lru_cache(None)
def cmap(name):
    with TTFont(FONTS / name, fontNumber=0) as tt:
        return frozenset(tt.getBestCmap())


used_fonts = set()


@lru_cache(None)
def font(name, size):
    used_fonts.add(name)
    return ImageFont.truetype(str(FONTS / name), size)


def face(name, size, text):
    glyph_cmap = cmap(name)
    missing = {c for c in text if c != "\n" and ord(c) not in glyph_cmap}
    require(not missing, (name, "missing glyphs", missing))
    return font(name, size)


# --- Card renderers ---


def ink(text, f, stroke=0):
    """Tight ink with spare raster margins so bearings and accents cannot be cut."""
    l, t, r, b = f.getbbox(text, stroke_width=stroke)
    mask = Image.new("L", (r-l+10, b-t+10))
    ImageDraw.Draw(mask).text((5-l, 5-t), text, font=f, fill=255, stroke_width=stroke)
    bbox = mask.getbbox()
    require(bbox and min(bbox[:2]) > 0 and bbox[2] < mask.width and bbox[3] < mask.height,
            ("Empty or clipped glyph", text))
    return mask.crop(bbox)


def slant(mask, lean):
    pad = round(lean * mask.height) + 3
    tilted = mask.transform((mask.width+pad+3, mask.height), Image.Transform.AFFINE,
                            (1, lean, -pad, 0, 1, 0), Image.Resampling.BICUBIC)
    return tilted.crop(tilted.getbbox())


def fit(mask, height, width):
    w = min(width, round(mask.width * height / mask.height))
    require(w > 0, "No room for lettering")
    return mask.resize((w, height), Image.Resampling.LANCZOS)


def inside(rect, bounds):
    l, t, r, b = rect
    return bounds[0] <= l < r <= bounds[2] and bounds[1] <= t < b <= bounds[3]


def paint(image, mask, xy, bounds, color=WHITE):
    x, y = xy
    box = (x, y, x+mask.width, y+mask.height)
    require(inside(box, bounds) and inside(bounds, (0, 0, *image.size)), ("Overflow", box, bounds))
    before = image.crop(box)
    image.paste(color, xy, mask)
    require(mask.getextrema()[1] >= 128 and ImageChops.difference(before, image.crop(box)).getbbox(),
            ("Invisible ink", box))
    return box


def shadow(image, mask, xy, bounds, color=WHITE, shade=BLACK):
    x, y = xy
    paint(image, mask, (x+2, y+2), bounds, shade)
    return paint(image, mask, xy, bounds, color)


def location(image, i, lang, text, donor):
    _, rect, _ = bg.LOCATIONS[i]
    l, t, r, b = rect
    # The same softened transition as location_label(), with a separate glyph pass.
    dim = i in (33, 34)
    clean = (donor.filter(ImageFilter.GaussianBlur(3)) if dim else donor).crop(rect)
    band = clean.crop((0, 416-t, r-l, b-t))
    band = (band.point(_DIM_BAND_LUT_RGB) if dim else Image.new("RGB", band.size, BLACK))
    clean.paste(band, (0, 416-t))
    blend = Image.new("L", clean.size)
    ImageDraw.Draw(blend).rectangle((4, 4, r-l-5, b-t-5), fill=255)
    image.paste(clean, rect, blend.filter(ImageFilter.GaussianBlur(1.6)))
    name = "malgunbd.ttf" if lang == "kor" else "timesbd.ttf"
    mask = slant(ink(text, face(name, 124, text)), .24)
    # Keep the right edge and visual centre tied to the black bar on every card.
    w = 624-l-5
    h = min(31, max(22, round(w * mask.height / mask.width * 1.13)))
    mask = fit(mask, h, w)
    x, y = 624-mask.width, 398+(31-h)//2
    blurred = Image.new("L", (mask.width+8, h+8))
    blurred.paste(mask, (4, 4))
    blurred = blurred.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(.85))
    paint(image, blurred, (x-2, y-2), rect, BLACK)
    return {"font": name, "ink": [paint(image, mask, (x, y), rect)]}


def opening(image, rect, lang, text):
    name = "malgun.ttf" if lang == "kor" else "georgia.ttf"
    f = face(name, 72, text)
    spacing = 28 if lang == "kor" else 16
    width = sum(f.getlength(c) for c in text) + spacing * (len(text)-1)
    mask = Image.new("L", (round(width)+100, 160))
    x = 50
    draw = ImageDraw.Draw(mask)
    for ch in text:
        draw.text((x, 80), ch, fill=255, font=f, anchor="lm")
        x += f.getlength(ch)+spacing
    mask = mask.crop(mask.getbbox())
    mask = mask.resize((min(600, round(mask.width/4)), min(19, round(mask.height/4))),
                       Image.Resampling.LANCZOS)
    box = paint(image, mask, (320-mask.width//2, 281-mask.height//2), rect)
    return {"font": name, "ink": [box]}


def wrap(text, f, preserve_lines=False):
    """Choose whole-word breaks by pixel width. Keep short Russian prepositions attached."""
    rows = text.splitlines()

    def fits(line):
        l, _, r, _ = f.getbbox(line)
        return max(f.getlength(line), r-l) <= 404

    if (1 < len(rows) <= 5 and all(s.strip() and fits(s) for s in rows)
            and not any(s.lstrip()[0] in "!?:;»" for s in rows[1:])
            and not any(s.rstrip()[-1] in "«¡¿" for s in rows[:-1])):
        return rows
    if preserve_lines:
        return []
    # Do not split a figure such as 102 500, leave №/N°/N.º on its own, or orphan French punctuation.
    text = _NOBREAK_RE.sub("\N{NO-BREAK SPACE}", " ".join(text.split()))
    words = [word.replace("\xa0", " ") for word in text.split(" ")]
    # Work backwards, minimizing ragged edges and avoiding isolated last words.
    best = {len(words): (0, [])}
    for a in reversed(range(len(words))):
        for end in range(a+1, len(words)+1):
            line = " ".join(words[a:end])
            length = f.getlength(line)
            if length > 404:
                break
            if end not in best or len(best[end][1]) == 5 or not fits(line):
                continue
            tail_cost, tail = best[end]
            gap = 404-length
            cost = tail_cost + gap*gap*(.45 if not tail else 1)
            if tail and words[end-1].lower() in _WRAP_LINKS:
                cost += 4500
            if tail and line.endswith((".", "?", "!")):
                cost -= 650
            proposal = [line] + tail
            if a not in best or (len(proposal), cost) < (len(best[a][1]), best[a][0]):
                best[a] = cost, proposal
    return best.get(0, (0, []))[1]


def panel(image, i, lang, text, picture):
    donor, y, _ = bg.CALCULATIONS[i]
    rect, = bg.regions(i)
    image.paste(picture(donor).crop(rect), rect)
    name = "malgunbd.ttf" if lang == "kor" else "georgia.ttf"
    # Prefer the translator's line breaks at a readable size before reflowing.
    chosen = None
    for preserve in ((True, False) if "\n" in text else (False,)):
        for size in range(18, 13, -1):
            f = face(name, size, text)
            rows = wrap(text, f, preserve)
            if not rows:
                continue
            rendered = []
            fits = True
            for n, line in enumerate(rows):
                mask, top, _ = bg._render_title_mask(line, f)
                line_w = f.getlength(line)
                x, y0 = 155, y+21+22*n+round(size*.33)+top
                if max(mask.width, line_w) > 404:
                    fits = False
                    break
                bottom = y0 + mask.height + 1
                if rendered and rendered[-1][3] + 2 > y0:
                    fits = False
                    break
                rendered.append((mask, x, y0, bottom, line_w))
            if fits:
                chosen = (size, rows, rendered)
                break
        if chosen:
            break
    require(chosen is not None, ("Panel fit failed", i, lang))
    size, rows, rendered = chosen
    require("".join(text.split()) == "".join("".join(rows).split()), ("Dropped text", i))
    boxes = []
    # A common baseline avoids jumps between lines with and without descenders.
    for (mask, x, y0, _, line_w), line in zip(rendered, rows, strict=True):
        require(max(mask.width, line_w) <= 404, ("Panel overflow", i, line))
        require(not boxes or boxes[-1][3]+2 <= y0, ("Panel collision", i, line))
        boxes.append(shadow(image, mask, (x, y0), rect))
    return {"font": name, "font_size": size, "rows": rows, "ink": boxes,
            "widths": [round(item[4], 2) for item in rendered]}


def alerts(image, i, lang, texts, picture):
    stop = i in (71, 72)
    name = "malgunbd.ttf" if lang == "kor" else ("georgiab.ttf" if stop else "segoeuib.ttf")
    boxes, lines = [], []
    for n, rect in enumerate(bg.regions(i)):
        l, t, r, b = rect
        if stop:
            # Leave the lead-in dash in the original panel.
            clean = picture(62+n).crop(rect)
        else:
            clean = image.crop((l, b, r, b+4)).resize((r-l, b-t), Image.Resampling.BILINEAR)
        image.paste(clean, rect)
        text = texts[(71 if stop else 73)+n]
        lines.append(text)
        for size in range(17 if stop else 16, 12, -1):
            mask = ink(text, face(name, size, text))
            if mask.width <= r-l-5 and mask.height <= b-t-4:
                break
        x, y = l+(3 if stop else 1), (t+b-mask.height)//2-1
        boxes.append(shadow(image, mask, (x, y), rect,
                            RED if stop and n else WHITE, RED if stop and not n else BLACK))
    return {"font": name, "rows": lines, "ink": boxes}


def prefix(source, i, paper):
    """Extract the native numeral and slash *before* clearing the Japanese title."""
    cut = bg.CHAPTER[i][0]
    if i in (94, 97):
        cut = 483  # on the stock cards 5/ extends beyond the old localized mask
    if i == 90:
        # Overlapping x-ranges, but a clear diagonal gap between slash and 戦.
        piece = source.crop((306, 210, 357, 250))
        ImageDraw.Draw(piece).polygon(((50, 10), (50, 39), (21, 39)), fill=paper)
    else:
        piece = source.crop((cut-80, 210, cut, 250))
    box = bg._ink_box(piece, (0, 0, *piece.size), paper)
    require(box and 28 <= box[2]-box[0] <= 50, ("Bad prefix", i, box))
    return piece.crop(box), 210+box[1]


def playful_korean(text, f):
    # The stock dead-end title uses irregular, hand-lettered glyphs.
    result = Image.new("L", (160*len(text), 192))
    x = 4
    for n, ch in enumerate(text):
        if ch.isspace():
            x += 46
            continue
        glyph = ink(ch, f, 2).rotate((-7, 6, -5, 8)[n % 4], Image.Resampling.BICUBIC, expand=True)
        glyph = glyph.crop(glyph.getbbox())
        pos = (x, (35, 24, 39, 29)[n % 4])
        require(x+glyph.width <= result.width and pos[1]+glyph.height <= 192, text)
        result.paste(glyph, pos)
        x += glyph.width+7
    return result.crop(result.getbbox())


def fighting(text, lang, width):
    name = "malgunbd.ttf" if lang == "kor" else "segoeuib.ttf"
    lead, tail = (s.strip() for s in text.split("○○"))
    require(lead and tail, "BG90 needs text on both sides of ○○")
    f = face(name, 128, lead+tail)
    masks = [slant(ink(s, f, 3 if lang == "kor" else 2), .21) for s in (lead, tail)]
    # Reserve the untouched pair of tall, slanted rings even for a long translation.
    ring = bg.fighting_chapter_ring((22, 33))
    max_h = max(m.height for m in masks)
    scale = min(33/max_h, (width-62)/sum(m.width for m in masks))
    parts = [fit(m, round(33*m.height/max_h), round(m.width*scale)) for m in masks]
    w = sum(p.width for p in parts)+62
    require(w <= width and 2*ring.width+2+16 == 62, "BG90 ring spacing")
    out = Image.new("L", (w, 33))
    out.paste(parts[0], (0, 0))
    for x in (parts[0].width+8, parts[0].width+32):
        out.paste(ring, (x, 0))
        # The hole must be enclosed after rasterization, with no solid disc or gap.
        test = out.crop((x, 0, x+22, 33)).point(_RING_BIN_LUT)
        require(test.getpixel((11, 16)) == 0 and test.getbbox(), "Solid BG90 ring")
        ImageDraw.floodfill(test, (11, 16), 128)
        require(all(test.getpixel(p) != 128 for p in ((0, 0), (21, 32))), "Open BG90 ring")
    out.paste(parts[1], (w-parts[1].width, 0))
    return name, out, 216


def chapter_mask(i, lang, text, width):
    if i == 90:
        return fighting(text, lang, width)
    if lang == "kor":
        name = "malgun.ttf" if i == 83 else "malgunbd.ttf"
        f = face(name, 120, text)
        if i == 83:
            return name, fit(playful_korean(text, f), 34, width), 214
        glyphs = slant(ink(text, f, 2 if i == 98 else 0), .065 if i != 98 else .13)
        return name, fit(glyphs, 33 if i == 98 else 30, width), 215 if i == 98 else 217
    name = {83: "segoesc.ttf", 98: "timesbd.ttf"}.get(i, "georgia.ttf")
    f = face(name, 144, text)
    glyphs, top, _ = bg._render_title_mask(text, f)
    cap = ink("H" if lang in ("fra", "spa") else "Н", f).height
    h = min(37, round(glyphs.height * (28 if i == 98 else 27) / cap))
    y = max(211, min(249-h, 244+round(top*h/glyphs.height)))
    return name, fit(glyphs, h, width), y


def chapter(image, source, i, lang, text):
    rect, = bg.regions(i)
    paper = source.getpixel(rect[:2])
    frame = bg._chapter_frame(source, rect, paper)
    require(bool(frame) == (i != 93), ("Unexpected subtitle frame", i))
    old_l, old_r, leg = frame or (400, 580, None)
    number, y = prefix(source, i, paper)
    minimum = 36+old_l-leg if leg is not None else 16
    room = (608 if i == 91 else 580-minimum)-number.width-8
    name, title, top = chapter_mask(i, lang, text, room)
    span = number.width+8+title.width
    if i == 91:
        left = min(old_l, (640-span)//2)
        right = 640-left
    else:
        left, right = min(old_l, 580-span), 580
    new_leg = None if leg is None else leg+left-old_l
    require(left >= minimum and span <= right-left, ("Chapter overflow", i))
    # Keep BG77's edge pixels. Only the title band, subtitle and actual rule
    # segments are allowed to change. Outer side rules retain their source AA.
    title_area = (left, 210, max(right, old_r)+2, 250)
    subtitle_area = (left, 250, max(right, old_r)+2, 270)
    edits = [title_area, subtitle_area]
    image.paste(paper, title_area)
    if frame:
        inner = (old_l+4, 253, old_r-3, 267)
        if (left, right) != (old_l, old_r):
            rebuilt = source.copy()
            rebuilt.paste(paper, subtitle_area)
            bg._draw_extended_frame(rebuilt, source, paper, old_l, old_r,
                                    left, right, leg, new_leg)
            if leg is not None and new_leg != leg:
                edits.extend([(leg-2, 259, leg+3, 372), (new_leg-2, 259, new_leg+3, 372),
                              (new_leg+3, 369, leg+3, 372)])
            for box in edits[1:]:
                image.paste(rebuilt.crop(box), box)
    else:
        inner = (old_l, 250, old_r, 270)
        image.paste(paper, subtitle_area)
    # Copy the original subtitle with all its edge pixels and its native y.
    subtitle = source.crop(inner)
    box = bg._ink_box(subtitle, (0, 0, *subtitle.size), paper)
    require(box, ("Empty subtitle", i))
    subtitle = subtitle.crop(box)
    if not frame or (left, right) != (old_l, old_r):
        sub_xy = ((left+right+1-subtitle.width)//2, inner[1]+box[1])
        image.paste(subtitle, sub_xy)
    else:
        sub_xy = (inner[0]+box[0], inner[1]+box[1])
    sub = (*sub_xy, sub_xy[0]+subtitle.width, sub_xy[1]+subtitle.height)
    require(inside(sub, subtitle_area) and image.crop(sub).tobytes() == subtitle.tobytes(),
            ("Subtitle changed", i))
    x = left+(right-left-span)//2
    require(inside((x, y, x+number.width, y+number.height), title_area), ("Clipped prefix", i))
    image.paste(number, (x, y))
    color = (0, 0, 0) if i in (91, 98) else WHITE
    title_box = paint(image, title, (x+number.width+8, top), title_area, color)
    return {"font": name, "ink": [title_box], "regions": edits, "subtitle": sub,
            "frame": [left, right, new_leg] if frame else None}


# --- Credits roll & verification ---


def staff_spans(text, name, size, draw):
    if not text:
        return []
    if "★" not in text:
        f = face(name, size, text)
        return [(text, f, draw.textlength(text, f), name)]
    runs = []
    for part in _STAR_SPLIT_RE.split(text):
        if part:
            selected = "seguisym.ttf" if part == "★" and ord(part) not in cmap(name) else name
            f = face(selected, size, part)
            runs.append((part, f, draw.textlength(part, f), selected))
    return runs


def occupied(sheet):
    return [n for n in range(80) if sheet.crop((0, n*60, 512, n*60+60)).getbbox()]


def staff(lang, credits, sources, slots):
    image = Image.new("RGB", (512, 4800))
    draw = ImageDraw.Draw(image)
    layout = {}
    for key, line in sorted(credits.items()):
        slot = int(key[-2:])
        name = (("malgunbd.ttf" if slot in HEADINGS else "malgun.ttf") if lang == "kor" else
                ("segoeuib.ttf" if slot in HEADINGS else "segoeui.ttf"))
        # Retain the source tokens in layout["text"] for the release input check.
        rendered = line.replace("　", "  ")
        if key == "staff_59" and lang in ("fra", "spa"):
            rendered = rendered.replace("*", "★")
        left, sep, right = rendered.partition("  ")
        if slot in HEADINGS:
            left, right = rendered, ""
        elif not sep:
            left, right = "", rendered
        for size in range(20, 12, -1):
            sides = [staff_spans(s, name, size, draw) for s in (left, right)]
            widths = [sum(run[2] for run in runs) for runs in sides]
            if sum(widths) <= 432:
                break
        require(sum(widths) <= 432, ("Credit overflow", lang, key, widths))
        y = slot*60+20
        region = (0, slot*60, 512, slot*60+40)
        boxes = []
        for runs, x in zip(sides, (32, 480-widths[1]), strict=True):
            for part, f, advance, _ in runs:
                box = draw.textbbox((x, y), part, font=f, anchor="lm")
                require(inside(box, region), ("Credit outside slot", key, box))
                draw.text((x, y), part, font=f, fill=WHITE, anchor="lm")
                require(image.crop(box).getbbox(), ("Empty credit", key, part))
                boxes.append(box)
                x += advance
        bounds = image.crop(region).getbbox()
        require(bounds and bounds[1] <= 20 <= bounds[3], ("Misaligned credit", key))
        layout[key] = {"text": line, "source": sources[key], "size": size, "y": y,
                       "widths": widths, "boxes": boxes,
                       "fonts": sorted({s[3] for side in sides for s in side})}
    require(occupied(image) == slots, f"{lang} staff slot drift")
    return image, layout


def png(image):
    data = BytesIO()
    image.save(data, format="PNG")
    return data.getvalue()


def checked_image(raw, mode="RGB", size=(640, 480)):
    with Image.open(BytesIO(raw)) as im:
        require((im.format, im.mode, im.size) == ("PNG", mode, size), ("Unexpected PNG", im.mode, im.size))
        im.load()
        return im.copy()


def check_card(result, source, layout):
    diff = ImageChops.difference(result, source)
    require(diff.getbbox() and result.getbbox(), "Unchanged or blank card")
    for box in layout["ink"]:
        require(diff.crop(box).getbbox(), ("No new lettering", box))
    for rect in layout["regions"]:
        require(inside(rect, (0, 0, 640, 480)), ("Invalid edit bounds", rect))
        diff.paste((0, 0, 0), rect)
    require(not diff.getbbox(), ("Pixels changed outside lettering", diff.getbbox()))
    frame = layout.get("frame")
    if frame:
        left, right, leg = frame
        rect, = bg.regions(layout["id"])
        paper = source.getpixel(rect[:2])
        current = bg._chapter_frame(result, rect, paper)
        require(current and current[:2] == (left, right), ("Subtitle frame drift", current))
        px = result.load()
        for y in (251, 268):
            require(all(abs(px[x, y][0]-paper[0]) > 90
                        for x in range(left+5, right-3)), ("Broken frame", frame, y))
        if leg is not None:
            old = bg._chapter_frame(source, rect, paper)[2]
            require(source.crop((old-2, 261, old+3, 369)).tobytes() ==
                    result.crop((leg-2, 261, leg+3, 369)).tobytes(), ("Rule edge changed", frame))
            require(all(any(abs(px[x, y][0]-paper[0]) > 90 for y in (369, 370, 371))
                        for x in range(leg, 640)), ("Broken lower rule", frame))


def render(i, source, lang, texts, picture):
    image = source.copy()
    rects = bg.regions(i)
    if i in bg.OPENING:
        info = opening(image, rects[0], lang, texts[i])
    elif i in bg.CHAPTER:
        info = chapter(image, source, i, lang, texts[i])
    elif i in bg.LOCATIONS:
        info = location(image, i, lang, texts[i], picture(bg.LOCATIONS[i][0]))
    elif i in bg.CALCULATIONS:
        info = panel(image, i, lang, texts[i], picture)
    else:
        info = alerts(image, i, lang, texts, picture)
    info.setdefault("regions", rects)
    info.update(id=i, text=texts[i])
    return image, info


# --- Contact sheets & build ---


def review_sheet(size, title, label):
    sheet = Image.new("RGB", size, "#101725")
    draw = ImageDraw.Draw(sheet)
    draw.text((20, 15), title, font=font("segoeuib.ttf", 26), fill="#f3f7ff")
    draw.text((size[0]-20, 31), label, anchor="rm", font=font("segoeui.ttf", 19), fill="#a5d8ff")
    draw.line((20, 62, size[0]-20, 62), fill="#495872")
    return sheet


def bg_contact(lang, cards):
    # Keep every full card at native resolution, including both paths of BG34.
    order = sorted(cards, key=lambda p: (0 if p.startswith("prologue/") else 1, int(Path(p).stem[2:])))
    sheet = review_sheet((5*656+24, 10*524+84), "MELTY BLOOD   /   Re-ACT",
                         f"{lang.upper()}    /    06 PROLOGUE    +    44 STORY")
    draw = ImageDraw.Draw(sheet)
    for n, path in enumerate(order):
        x, y = 20+n%5*656, 106+n//5*524
        draw.text((x, y-27), path, font=font("segoeuib.ttf", 16), fill="#a5d8ff")
        sheet.paste(cards[path], (x, y))
    return sheet


def credit_contact(staffs, logo, slots):
    sheet = review_sheet((80 + len(staffs) * 532, 210 + 40 * len(slots)),
                         "MELTY BLOOD   /   Re-ACT", "STAFF    /    SOURCE SLOTS")
    draw = ImageDraw.Draw(sheet)
    for row, slot in enumerate(slots):
        y = 190 + row * 40
        draw.text((48, y + 20), f"{slot:02}", anchor="mm", font=font("segoeui.ttf", 14), fill="#a5d8ff")
    for n, (lang, image) in enumerate(staffs.items()):
        x = 80 + n * 532
        draw.text((x + 8, 70), lang.upper(), font=font("segoeuib.ttf", 18), fill="#a5d8ff")
        sheet.paste(logo, (x, 100), logo)
        for row, slot in enumerate(slots):
            y = 190 + row * 40
            sheet.paste(image.crop((0, slot * 60, 512, slot * 60 + 40)), (x, y))
    return sheet


def extra_58(package, inputs):
    """BG58 has no deployed path. Decode only this review card from the original archive."""
    sys.path.insert(0, str(ROOT / "vn_ingame/research"))
    from mb2002_catalog import Pack
    from unpack_mb2002 import decode_llif

    path = Path(os.environ.get("MB2002_DATA02", ROOT / ".build/mb2002_iso/MeltyBlood/data02.p"))
    inputs["archive:data02.p"] = sha256_file(path)
    require(inputs["archive:data02.p"] == package["source_archives"]["data02.p"]["sha256"],
            "Unexpected data02.p")
    archive = Pack(path)
    data = archive.read(archive.entries["BG58.EX3"])
    with Image.open(BytesIO(decode_llif(data) if data.startswith(b"LLIF") else data)) as im:
        require(im.size == (640, 480), "BG58 dimensions")
        return im.convert("RGB")


def build(verify):
    inputs = {relative(p): sha256_file(p) for p in (Path(__file__).resolve(), Path(bg.__file__))}
    package = read(PACKAGE / "manifest.json", inputs)
    v2 = read(V2 / "vn_v2_manifest.json", inputs)
    require(v2["checks"]["jpn_backgrounds"] == "stock", "Expected stock Japanese art")
    jp = read(ROOT / "source/content/jpn/vn/vn_jp.json", inputs)
    require(set(jp["ui"]) >= set(TITLES.values()), "Japanese chapter IDs changed")
    paths = {k: int(m[1]) for k in package["files"]
             if (m := _BG_FILE_RE.fullmatch(k)) and bg.regions(int(m[1]))}
    require(len(paths) == 50 and sum(p.startswith("prologue/") for p in paths) == 6
            and IDS_SET - set(paths.values()) == {58} and list(paths.values()).count(34) == 2,
            "Unexpected runtime background inventory")
    files, summaries, staffs = {}, {}, {}

    def stock(base, name):
        raw = (base / name).read_bytes()
        table = v2 if base == V2 else package
        checksum = digest(raw)
        require(checksum == table["files"][name]["sha256"], ("Stale input", name))
        inputs[relative(base / name)] = checksum
        return raw

    @lru_cache(None)
    def picture(i):
        return checked_image(stock(PACKAGE, f"backgrounds/BG{i:02}.png"))

    @lru_cache(None)
    def jpn_card(path):
        return checked_image(stock(V2, "jpn/vn/" + path))

    out_root = OUT.resolve()

    def output(name, raw):
        path = OUT / name
        require(path.resolve().is_relative_to(out_root), "Invalid output name")
        if not verify:
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_bytes() != raw:
                tmp = path.with_suffix(path.suffix+".tmp")
                try:
                    tmp.write_bytes(raw)
                    tmp.replace(path)
                except BaseException:
                    tmp.unlink(missing_ok=True)
                    raise
        require(path.is_file() and path.read_bytes() == raw, ("Missing or stale output", name))

    def emit(name, image, raw=None, **details):
        require(name not in files, ("Duplicate output", name))
        require(not details.keys() & {"sha256", "bytes", "mode", "size"}, ("Reserved PNG metadata", name))
        data = raw if raw is not None else png(image)
        output(name, data)
        decoded = checked_image((OUT/name).read_bytes(), image.mode, image.size)
        require(decoded.tobytes() == image.tobytes(), ("Readback mismatch", name))
        files[name] = {"sha256": digest(data), "bytes": len(data), "mode": decoded.mode,
                       "size": decoded.size, **details}
        return decoded

    logo_raw = stock(PACKAGE, "ui/title_logo.png")
    logo = checked_image(logo_raw, "RGBA", (512, 75))
    require(digest(logo_raw) == LOGO_SHA and jp["ui"]["title"] == "MELTY BLOOD", "Logo needs review")
    if "common/vn/ui/title_logo.png" in v2["files"]:
        require(stock(V2, "common/vn/ui/title_logo.png") == logo_raw, "Unshared logo")
    else:
        for src in ("jpn", "eng", "zh"):
            require(stock(V2, src+"/vn/ui/title_logo.png") == logo_raw, ("Unshared logo", src))
    slots = occupied(checked_image(stock(PACKAGE, "credits/staff.png"), "RGB", (512, 4800)))
    require(slots == list(STAFF_SLOTS) == sorted(int(k[-2:]) for k in jp["credits"]) and len(slots) == 41,
            "Staff source slot mismatch")
    extra = extra_58(package, inputs)
    for lang in LANGS:
        texts, sources, credits, credit_sources = translations(lang, inputs)
        base = lang+"/vn/"
        cards = {}
        for path, i in sorted(paths.items()):
            original = jpn_card(path)
            result, layout = render(i, original, lang, texts, picture)
            cards[path] = emit(base+path, result, source=sources[i], **layout)
            check_card(cards[path], original, layout)
        require(cards["backgrounds/BG34.png"].tobytes() == cards["prologue/backgrounds/BG34.png"].tobytes(),
                "Divergent BG34 copies")
        result, layout = render(58, extra, lang, texts, picture)
        check_card(emit(f"supplemental/{lang}/BG58.png", result, source=sources[58], **layout), extra, layout)
        sheet, rows = staff(lang, credits, credit_sources, slots)
        staffs[lang] = emit(base+"credits/staff.png", sheet, slots=rows)
        require(occupied(staffs[lang]) == slots, "Staff readback slot drift")
        emit(base+"ui/title_logo.png", logo, logo_raw)
        emit(f"review_vn_bg_{lang}.png", bg_contact(lang, cards))
        summaries[lang] = {
            "backgrounds": 44, "prologue_backgrounds": 6, "supplemental_ids": [58],
            "builtin_ids": [i for i in IDS if sources[i] == "builtin"],
            "builtin_credits": [k for k, src in credit_sources.items() if src == "builtin"],
            "staff_nonempty": slots, "staff_empty": sorted(set(range(80))-set(slots)),
            "max_staff_width": max(sum(row["widths"]) for row in rows.values()),
            "max_panel_width": max(max(files[base+p]["widths"]) for p, i in paths.items() if i in bg.CALCULATIONS),
            "blank_cards": 0, "overflow": 0, "clipped": 0, "outside_region_changes": 0,
        }
        require_file_set(OUT, {k for k in files if k.startswith(base)},
                         ("Unexpected runtime files", lang), lang)
    emit("review_vn_credits_4lang.png", credit_contact(staffs, logo, slots))
    manifest = {"schema": "vn-art-5lang-v1", "languages": list(LANGS), "inputs": inputs,
                "fonts": {name: sha256_file(FONTS / name) for name in sorted(used_fonts)},
                "title_logo": {"text": "MELTY BLOOD", "shared": True, "sha256": LOGO_SHA},
                "checks": summaries, "files": files}
    output("manifest.json", (json.dumps(manifest, ensure_ascii=False, indent=2)+"\n").encode("utf-8"))
    for lang, result in summaries.items():
        print("Verified" if verify else "Built", lang, "44+6 backgrounds, BG58 supplemental, 41/80 staff,",
              f"staff max {result['max_staff_width']}/432, panels max {result['max_panel_width']}/404,",
              f"{len(result['builtin_ids'])} built-in card texts, {len(result['builtin_credits'])} built-in credits")
    print(f"{len(files)} PNGs checked, no clipping, overflow, missing ink or outside-region changes.")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify-only", action="store_true", help="Regenerate in memory and compare to disk")
    build(parser.parse_args().verify_only)
