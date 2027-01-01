"""Build and read back the Korean, Russian, French and Spanish Drama CD / Radio artwork.

Run with python -B tools/builders/i18n_art/art_drama_5lang.py. Each run includes
the test alphabets and all available translated captions, comments and signs.
Only localized art goes into <lang>/drama. Shared clocks and UI stay in v2.
"""

from collections import Counter, defaultdict
from functools import cache
import json
import os
from pathlib import Path
import sys
import unicodedata

import cv2
from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import sha256_bytes, sha256_file as digest
V2 = ROOT / ".build/work/drama_v2"
OUT = ROOT / ".build/work/i18n_5lang_art/drama"
CONTENT = ROOT / "source/content"
FONTS = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
FACES = {"kor": "malgunbd.ttf", "rus": "arialbd.ttf", "fra": "arialbd.ttf", "spa": "arialbd.ttf"}
REFERENCE = {"kor": "jpn", "rus": "eng", "fra": "eng", "spa": "eng"}
GLOSSARY = ROOT / "source/data/glossary_5lang.json"
SCALE = 6
CELL_W, CELL_H, COLS = 20, 24, 32
ASCII = {chr(i) for i in range(33, 127)}
RUSSIAN = set("Ёё") | {chr(i) for i in range(0x410, 0x450)}
SYMBOLS = set("…—–“”‘’♪♥♡★☆")
PLATES_REVIEW = "review_drama_nameplates_7lang.png"
FONT_REVIEW = "review_drama_ed_font_4lang.png"


# --- Fonts & glyph coverage ---


def check(value, message):
    if not value:
        raise ValueError(message)


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def write_json(path, obj):
    path.write_text(json.dumps(obj, indent=2, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")


@cache
def face(filename, size):
    return ImageFont.truetype(str(FONTS / filename), size, layout_engine=ImageFont.Layout.BASIC)


@cache
def coverage(filename):
    with TTFont(FONTS / filename, fontNumber=0) as font:
        return {chr(cp) for cp, glyph in font.getBestCmap().items() if glyph != ".notdef"}


def glyph_face(lang, ch):
    # Keep the ASCII backslash distinct from the won sign on Korean faces.
    if lang == "kor" and ch == "\\":
        return "arialbd.ttf"
    # A font's .notdef rectangle also has nonempty alpha. Check cmap first.
    for name in (FACES[lang], "seguisym.ttf", "msyh.ttc"):
        if ch in coverage(name):
            return name
    raise ValueError(f"{lang}: no font for U+{ord(ch):04X}")


@cache
def ks_graphics():
    # Two-byte KS X 1001 rows only. Do not include CP949 extension syllables
    # here, they are collected from the actual translations below.
    chars = {bytes((a, b)).decode("euc_kr", "ignore")
             for a in range(0xA1, 0xFF) for b in range(0xA1, 0xFF)} - {"", "\u3000"}
    check(len(chars) == 8224 and sum("가" <= c <= "힣" for c in chars) == 2350, "KS X 1001")
    return chars


def test_alphabet(lang):
    if lang == "kor":
        return ASCII | SYMBOLS | ks_graphics() | set("₩〜・♫")
    if lang in ("fra", "spa"):
        chars = set(bytes(range(128, 256)).decode("cp1252", "ignore"))
        chars.update(map(chr, range(0xA1, 0x180)))
        return ASCII | SYMBOLS | set("№«»„€♫♬−") | {
            c for c in chars if unicodedata.category(c)[0] not in "CMZ"
        }
    # Include the printable CP1251 repertoire, Latin-1, Extended-A and all
    # standalone letters/symbols of the Unicode Cyrillic block.
    chars = set(bytes(range(128, 256)).decode("cp1251", "ignore"))
    chars.update(map(chr, range(0xA1, 0x180)))
    chars.update(map(chr, range(0x400, 0x500)))
    return ASCII | SYMBOLS | set("№«»„₽€♫♬") | {
        c for c in chars if unicodedata.category(c)[0] not in "CMZ"
    }


# --- ED bitmap font atlas ---


@cache
def english_advances():
    return advances(read(V2 / "eng/drama/ui/ed_font.json"))


def ed_face(lang, ch):
    return face(glyph_face(lang, ch), (20 if lang == "kor" else 22) * SCALE)


@cache
def drama_width(lang, ch):
    """Advance for build_drama.layout_v2, in unscaled pixels before compact mode."""
    if lang == "kor":
        return 10 if ch.isascii() else 12 if ch in "。，、！？）》」”（《「“" else 20
    check(lang in ("rus", "fra", "spa"), lang)
    widths = english_advances()
    if ch in widths:
        return widths[ch]
    if ch in "78":
        return widths["0"]
    # Match the v2 0.85 horizontal scale. Keep the same stroke weight for
    # mixed scripts by drawing both Latin and Cyrillic with the same face.
    return max(1, min(20, round(ed_face(lang, ch).getlength(ch) * .85 / SCALE)))


def font_meta(lang, letters):
    check(lang in FACES, lang)
    glyphs = "".join(sorted(set(letters) - {" ", "\n"}))
    check(glyphs, "An ED atlas must contain at least one visible glyph")
    for ch in glyphs:
        check(ord(ch) <= 0xFFFF and not ch.isspace() and ch != "\ufffd" and
              (unicodedata.category(ch)[0] not in "CM" or ch == "\xad"),
              f"{lang}: invalid ED character U+{ord(ch):04X}")
    return dict(glyphs=glyphs, widths=[drama_width(lang, c) for c in glyphs],
                space=drama_width(lang, " "), pace="fast" if lang in ("rus", "fra", "spa") else "normal")


def ed_tile(lang, ch, width):
    """Preserve bearings and overshoots without slicing glyphs at the cell edge."""
    font = ed_face(lang, ch)
    bitmap, (dx, dy) = font.getmask2(ch, mode="L", anchor="ls")
    raw = Image.frombytes("L", bitmap.size, bytes(bitmap))
    bounds = raw.getbbox()
    check(bounds, f"{lang}: blank source U+{ord(ch):04X}")
    ink = raw.crop(bounds)
    # Use one baseline per script. Only adjust glyphs taller than the
    # envelope for accents or deep descenders. Never crop to the advance.
    # Leave one transparent scanline at either edge, including after resampling.
    height = (CELL_H - 2) * SCALE
    baseline = (19 if lang in ("rus", "fra", "spa") else 18.5) * SCALE
    top = int(baseline + dy + bounds[1])
    bottom = top + ink.height
    if top < 0 or bottom > height:
        # Shift small marks (especially _) back inside instead of flattening them.
        minimum = min(ink.height, 3 * SCALE)
        top = max(0, min(top, height - minimum))
        bottom = max(minimum, min(bottom, height))
        ink = ink.resize((ink.width, bottom - top), Image.Resampling.LANCZOS)
    glyph_len = font.getlength(ch)
    advance = round(glyph_len)
    if lang == "kor":
        advance = (11 if width == 10 else width) * SCALE
    # The minimum gap applies in final pixels, even on condensed W, Ж, №.
    span = max(advance, round(ink.width * width / (width - 1)) if width > 1 else ink.width)
    margin = round((span - ink.width) / 2)
    if lang == "kor" and width == 12:
        x = margin
    else:
        pos = round((span - glyph_len) / 2) + dx + bounds[0]
        pad = min(margin, round(span * .45 / width))
        x = max(pad, min(span - ink.width - pad, pos))
    check(0 <= x <= span - ink.width and 0 <= top <= height - ink.height, (lang, ch))
    tile = Image.new("L", (span, height))
    tile.paste(ink, (x, top))
    cell = Image.new("L", (width, CELL_H))
    cell.paste(tile.resize((width, CELL_H - 2), Image.Resampling.LANCZOS), (0, 1))
    return cell


def build_drama_ed_font(lang, letters, output_dir):
    """Write the v2 pair under output_dir/ui and return the exact width table."""
    meta = font_meta(lang, letters)
    alpha = Image.new("L", (COLS * CELL_W, ((len(meta["glyphs"]) + COLS - 1) // COLS) * CELL_H))
    for i, (ch, width) in enumerate(zip(meta["glyphs"], meta["widths"], strict=True)):
        tile = ed_tile(lang, ch, width)
        check(tile.getbbox() and tile.size == (width, CELL_H), (lang, ch))
        alpha.paste(tile, (i % COLS * CELL_W, i // COLS * CELL_H))
    atlas = Image.new("RGBA", alpha.size, "white")
    atlas.putalpha(alpha)
    target = Path(output_dir) / "ui"
    target.mkdir(parents=True, exist_ok=True)
    atlas.save(target / "ed_font.png")
    write_json(target / "ed_font.json", meta)
    return meta


def verify_font(lang, folder, expected):
    path = folder / "ui"
    meta = read(path / "ed_font.json")
    check(meta == expected, "ED metadata readback")
    chars, widths = meta["glyphs"], meta["widths"]
    n = len(chars)
    check(len(set(chars)) == n == len(widths) == len(chars.encode("utf-16-le")) // 2,
          "ED glyph indices must be unique UTF-16 units")
    check(all(type(w) is int and 1 <= w <= 20 for w in [*widths, meta["space"]]), "ED widths")
    with Image.open(path / "ed_font.png") as image:
        check(image.mode == "RGBA" and image.size == (640, ((n + 31) // 32) * 24), image.size)
        rgba = np.asarray(image)
        check(np.all(rgba[:, :, :3] == 255), "ED RGB must be white")
        cells = rgba[:, :, 3].reshape(-1, 24, 32, 20).transpose(0, 2, 1, 3).reshape(-1, 24, 20)
        check(not cells[n:].any(), "Nonzero padding in the last row")
        check(not cells[:n, (0, -1), :].any(), "Ink in the vertical guard rows")
        peaks = cells[:n].max(axis=(1, 2))
        check(peaks.min() > 0, f"{lang}: empty glyph at {peaks.argmin()}")
        outside = np.arange(20) >= np.asarray(widths)[:, None]
        check(not cells[:n].max(axis=1)[outside].any(), "Ink beyond declared advance")
        # blitGlyph uses this exact nearest-neighbour map when compact is set.
        compact = cells[:n][np.array(widths) > 18][:, :, (np.arange(18) * 19 + 8) // 17]
        check(compact.any(axis=(1, 2)).all(), "Blank compact glyph")
        return dict(size=list(image.size), glyphs=n, space=meta["space"], pace=meta["pace"],
                    widths=dict(sorted(Counter(widths).items())), min_peak_alpha=int(peaks.min()),
                    padding_cells=len(cells) - n, compact_checked=len(compact), blank=0, overrun=0,
                    clear_vertical_border_px=1, alpha_sha256=sha256_bytes(rgba[:, :, 3].tobytes()),
                    faces=dict(Counter(glyph_face(lang, c) for c in chars)),
                    hangul_syllables=sum("가" <= c <= "힣" for c in chars),
                    ks_graphics=len(ks_graphics().intersection(chars)) if lang == "kor" else None,
                    russian_letters=len(RUSSIAN.intersection(chars)), ascii=len(ASCII.intersection(chars)))


# --- Speaker nameplates ---


def plate_names(lang, speakers):
    cast = read(GLOSSARY)["characters"]
    canonical = {entry["jpn"]: entry[lang] for group in ("roster", "extra_cast")
                 for entry in cast[group].values()}
    local = CONTENT / lang / "drama/library.json"
    translated = read(local).get("speakers", {}) if local.is_file() else {}
    result = {}
    check(len(speakers) == 12, "Unexpected speaker inventory")
    for role, row in speakers.items():
        candidate = translated.get(role)
        if isinstance(candidate, dict):
            candidate = candidate.get("name") or candidate.get(lang) or candidate.get("name_" + lang)
        fallback = canonical.get(row["name_jp"])
        name = candidate or fallback
        check(isinstance(name, str) and name.strip() == name and name, role)
        origin = "localized library" if candidate else "glossary_5lang"
        item = result[role] = dict(name=name, source=origin)
        if candidate and fallback and candidate != fallback:
            item["library_mismatch"] = candidate
            item["glossary_name"] = fallback
    return result


def ink_bounds(image):
    pixels = np.asarray(image)
    a = pixels[:, :, 3]
    white = (pixels[:, :, :3].min(axis=2) >= 155) & (a >= 80)
    # Match extra_plate's white threshold and drama_player.h plateInkLeft().
    return Image.fromarray(white).getbbox(), Image.fromarray(a >= 32).getbbox()


@cache
def plate_reference(lang):
    # The v2 custom-role templates use character 25, Neco-Arc Chaos.
    path = V2 / REFERENCE[lang] / "drama/nameplates/nechaos.png"
    with Image.open(path) as ref:
        _, top, _, bottom = ink_bounds(ref)[0]
        return top, bottom


@cache
def _plate_kernel():
    return cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (4 * SCALE + 1,) * 2)


def render_plate(lang, label):
    """v2 extra_plate tracking, slant, post-condensation 2 px circular outline."""
    korean = lang == "kor"
    label = label if korean else label.upper()
    check(not set(label) - coverage(FACES[lang]), f"Unsupported plate text: {label}")
    weight, tracking, skew = (1, 0, .18) if korean else (2, 5, .21)
    font = face(FACES[lang], 144)
    ink = Image.new("L", (len(label) * 200 + 64, 256))
    draw = ImageDraw.Draw(ink)
    pen, base = 32, 180
    for ch in label:
        draw.text((pen, base), ch, anchor="ls", font=font, fill=255, stroke_width=weight)
        pen += font.getlength(ch) + tracking
        if not korean and ch == " ":
            # Keep a visible word boundary even at the longest two-word name.
            pen += 26
    bounds = ink.getbbox()
    check(bounds and min(bounds[:2]) > 0 and bounds[2] < ink.width and bounds[3] < ink.height, label)
    top, bottom = plate_reference(lang)
    if korean:
        run = ink.crop(bounds)
    else:
        # Preserve a common cap baseline for e.g. СИОН, РИЗБАЙФЕ, АРКВЕЙД.
        # A breve needs space above the caps, Д and Ц need space below.
        cap = font.getbbox("OH" if lang in ("fra", "spa") else "ОН", anchor="ls", stroke_width=weight)
        edges = (bounds[1], base + cap[1], base + cap[3], bounds[3])
        above = edges[1] - edges[0] > 3
        below = edges[3] - edges[2] > 3
        cap_top = top + (4 if above else 0)
        bottom_extra = 2 if below else 0
        height = cap[3] - cap[1]
        sections = [(edges[1] if above else edges[0], edges[2] if below else edges[3], height)]
        if above:
            sections.insert(0, (edges[0], edges[1], round(4 * height / (bottom - cap_top))))
        if below:
            sections.append((edges[2], edges[3], round(bottom_extra * height / (bottom - cap_top))))
        run = Image.new("L", (bounds[2] - bounds[0], sum(part[2] for part in sections)))
        y = 0
        for a, b, h in sections:
            strip = ink.crop((bounds[0], a, bounds[2], b))
            run.paste(strip.resize((run.width, h), Image.Resampling.LANCZOS), (0, y))
            y += h
        bottom += bottom_extra
    offset = round(run.height * skew)
    run = run.transform((run.width + offset, run.height), Image.Transform.AFFINE,
                        (1, skew, -offset, 0, 1, 0), Image.Resampling.BICUBIC)
    run = run.crop(run.getbbox())
    height = bottom - top
    width = min(121, round(run.width * height / run.height))
    mask = Image.new("L", (128 * SCALE, 32 * SCALE))
    mask.paste(run.resize((width * SCALE, height * SCALE), Image.Resampling.LANCZOS),
               ((128 - width) * SCALE // 2, top * SCALE))
    edge = Image.fromarray(cv2.dilate(np.asarray(mask), _plate_kernel()))
    fill, alpha = (layer.resize((128, 32), Image.Resampling.BOX) for layer in (mask, edge))
    return Image.merge("RGBA", (fill, fill, fill, alpha))


def build_plates(lang, speakers, output_dir):
    folder = output_dir / "nameplates"
    folder.mkdir(parents=True, exist_ok=True)
    report = plate_names(lang, speakers)
    for role, entry in report.items():
        plate = render_plate(lang, entry["name"])
        path = folder / (role + ".png")
        plate.save(path)
        with Image.open(path) as image:
            check(image.mode == "RGBA" and image.size == (128, 32) and
                  image.tobytes() == plate.tobytes(), role)
            white, ink = ink_bounds(image)
            left, top, right, bottom = image.getchannel("A").getbbox()
            margin = min(left, top, 128 - right, 32 - bottom)
            check(margin > 0, f"{lang}: clipped {role}")
            check(white and ink and ink[0] < white[0] < white[2] < ink[2] and
                  ink[1] < white[1] < white[3] < ink[3], f"{lang}: missing outline {role}")
            check(abs((white[0] + white[2]) - 128) <= 2, f"{lang}: off-center {role}")
            entry.update(white_box=white, alpha32_box=ink, transparent_margin=margin)
    return report


# --- Translations & layout validation ---


def tracks(spec):
    for album in spec["albums"]:
        for i in range(1, len(album["chapters"]) + 1):
            key = f'{album["id"]}/{i:02d}'
            yield key, f"transcripts/{key}.json"
    for video in spec["videos"]:
        key = video["id"]
        yield key, f"{key}.json"


def read_translations(lang, spec):
    """Only ingest displayed fields. Never pick up Japanese references or translator notes."""
    source = CONTENT / lang / "drama"
    chapters, comments, inputs, missing = {}, {}, {}, []
    issues = []

    def translated(relative, field):
        path = source / relative
        if not path.is_file():
            missing.append(relative)
            return None
        raw = path.read_bytes()
        inputs[relative] = sha256_bytes(raw)
        doc = json.loads(raw.decode("utf-8-sig"))
        original = read(ROOT / "source/drama" / relative)
        rows = doc if isinstance(doc, list) else doc[field]
        jp = original if isinstance(original, list) else original[field]
        if field == "comments" and "sign" in original:
            if isinstance(doc, dict) and "sign" in doc:
                rows = [*rows, doc["sign"]]
            jp = [*jp, original["sign"]]
        if len(rows) != len(jp):
            issues.append(dict(file=relative, expected=len(jp), actual=len(rows)))
            return None
        values = []
        for i, (row, ref) in enumerate(zip(rows, jp, strict=True)):
            text = row[lang] if lang in row else row["text"]
            if (any(row.get(k) != ref[k] for k in ("start_ms", "end_ms", "speaker") if k in ref)
                    or bool(text) != bool(ref["ja"])):
                issues.append(dict(file=relative, row=i + 1, error="timing, speaker or empty cue mismatch"))
            values.append(text)
        return values

    for key, relative in tracks(spec):
        values = translated(relative, "cues")
        if values is not None:
            chapters[key] = values
        if key.startswith("radio/"):
            notes = translated(f"{key}.comments.json", "comments")
            if notes is not None:
                comments[key] = notes
    if (source / "library.json").is_file():
        inputs["library.json"] = digest(source / "library.json")
    else:
        missing.append("library.json")
    report = dict(chapters=len(chapters), cues=sum(map(len, chapters.values())),
                  comments_including_signs=sum(map(len, comments.values())), files=inputs,
                  missing=missing, issues=issues)
    return chapters, comments, report


def lane_geometry(lang, video, columns):
    if lang in ("rus", "fra", "spa"):
        limits = (764, 364) if video else (568, 280, 180)
        left, stride = (40, 400) if video else (24, 312)
    else:
        limits = (480, 240, 180)
        left, stride = (144, 427) if video else (64, 280)
    if columns == 3:
        left, stride = 10, 210
    return left, stride, limits[columns - 1]


def advances(meta):
    return dict(zip(meta["glyphs"] + " ", [*meta["widths"], meta["space"]], strict=True))


def check_content(lang, meta, chapters, comments, report, *, policy_locale=None):
    """Use the production grouping, including held narrow follow-ups, then test each reveal."""
    if str(ROOT / "tools/builders") not in sys.path:
        sys.path.insert(0, str(ROOT / "tools/builders"))
    import build_drama as drama
    width = advances(meta).__getitem__
    pace = 2 if meta["pace"] == "fast" else 1
    problems = report["issues"]
    lanes, maxima = Counter(), Counter()
    layout_locale = policy_locale or lang
    for key, texts in chapters.items():
        video = key.startswith("radio/")
        clock = read(V2 / "common/drama/chapters" / (key + ".json"))
        rows = [dict(cue, name=cue["nameplate"], zh=text)
                for cue, text in zip(clock["cues"], texts, strict=True)]
        try:
            drama.layout_v2(rows, clock["scenes"], locale=layout_locale, char_width=width, video=video)
        except ValueError as error:
            problems.append(dict(track=key, error=str(error)))
            continue
        for i, row in enumerate(rows):
            text = row["text"]
            columns = row["columns"]
            left, stride, limit = lane_geometry(lang, video, columns)
            lane = f"{'radio' if video else 'cd'}_{columns}"
            lanes[lane] += 1
            cap = 18 if row.get("compact") else 20
            lines = [sum(min(cap, width(c)) for c in line) for line in text.split("\n")]
            max_line = max(lines)
            start = row["start_ms"] * 60 // 1000
            end = (row["end_ms"] - 1) * 60 // 1000 + 1
            steps = (end * pace) // 3 - (start * pace) // 3
            maxima[lane] = max(maxima[lane], max_line)
            if (len(lines) > 3 or max_line > limit or len(text) > min(steps, 100) or
                    left + stride * row["slot"] + max_line + 24 > (854 if video else 640)):
                problems.append(dict(track=key, cue=i + 1, columns=columns, widths=lines,
                                     limit=limit, characters=len(text), steps=steps))
    for key, notes in comments.items():
        check(len(notes) <= 32, key)
        for i, text in enumerate(notes):
            pixels = sum(map(width, text.replace("\n", "")))
            maxima["danmaku"] = max(maxima["danmaku"], pixels)
            if not text or "\n" in text or pixels + 6 > 1024 or len(text) > 100:
                problems.append(dict(track=key, comment=i + 1, pixels=pixels, characters=len(text)))
    report.update(lanes=dict(lanes), max_widths=dict(maxima),
                  complete=not report["missing"] and not problems)


def probe_clocks(lang, meta, spec):
    """Stress v2 layout independently of translation progress. Test strings stay in memory."""
    width = advances(meta)
    if lang == "kor":
        # Preserve JP punctuation and spacing. Swap full cells for 20 px Hangul.
        table = {c for c in width if width[c] <= 12} | {"\n"}

        def probe(row):
            return "".join(c if c in table else "가" for c in row["ja"])
    else:
        # Substitute script-specific letters into the English timing fixtures without
        # changing measured word lengths. Keep ASCII Latin when no width matches.
        letters = sorted(RUSSIAN) if lang == "rus" else list("ÀÁÂÇÈÉÊËÎÏÑÓÔÙÚÛÜàáâçèéêëîïñóôùúûü")
        pool = defaultdict(list)
        for c in letters:
            w = width.get(c)
            if w is not None:
                pool[w].append(c)
        table = str.maketrans({ch: pool[w][ord(ch) % len(pool[w])] for ch, w in width.items()
                               if ch.isascii() and ch.isalpha() and pool[w]})

        def probe(row):
            return row["en"].translate(table)

    chapters, comments = {}, {}
    for key, relative in tracks(spec):
        src = read(ROOT / "source/drama" / relative)
        chapters[key] = list(map(probe, src if isinstance(src, list) else src["cues"]))
        if key.startswith("radio/"):
            notes = read(ROOT / "source/drama" / (key + ".comments.json"))
            rows = notes["comments"] + ([notes["sign"]] if "sign" in notes else [])
            comments[key] = list(map(probe, rows))
    result = dict(issues=[], missing=[], chapters=len(chapters), cues=sum(map(len, chapters.values())),
                  comments_including_signs=sum(map(len, comments.values())))
    check_content(lang, meta, chapters, comments, result,
                  policy_locale="jpn" if lang == "kor" else lang)
    check(result["complete"], result["issues"])
    return result


# --- Offline review sheets ---

# Offline specimen lines, never inserted into translated chapters.
SAMPLES = {
    "kor": [
        ("sion", ["사츠키, 피라미드에 올라가 볼까요?\n꼭대기에는 뭐가 있을까요?"]),
        ("sion satsuki", ["준비됐나요?", "응, 잠깐만!"]),
        ("sion satsuki ries", ["조심하세요!", "저기 봐!", "이쪽은 맡겨 주세요!"]),
        ("satsuki sion", ["시온, 이걸로 될까?", "네, 소리가 잘 들려요."]),
        "사츠키, 힘내! ㅋㅋㅋ  ♪",
        ["가각간갇갈감강 개꽃끝닭값괜찮앉읽밖얘힘힣", "시온, “뒷골목 동맹” 생방송!  0123456789  MBAACC"],
    ],
    "rus": [
        ("sion", ["Сацуки, поднимемся на пирамиду?\nИнтересно, что там, на вершине?"]),
        ("sion satsuki", ["Ты готова?", "Да, сейчас!"]),
        ("sion satsuki ries", ["Осторожно!", "Смотри!", "Я справлюсь!"]),
        ("satsuki sion", ["Сион, так нормально?", "Да, тебя отлично слышно."]),
        "Сацуки, мы за тебя!  «Ещё одну!»  ♪",
        ["АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ  № 0123456789",
         "абвгдеёжзийклмнопрстуфхцчшщъыьэюя  «Ёжик…» — MBAACC"],
    ],
    "fra": [
        ("sion", ["Satsuki, on monte sur la pyramide ?\nQu'est-ce qu'il y a tout en haut ?"]),
        ("sion satsuki", ["Tu es prête ?", "Oui, j'arrive !"]),
        ("sion satsuki ries", ["Attention !", "Regarde là !", "Je gère !"]),
        ("satsuki sion", ["Sion, ça va comme ça ?", "Oui, on t'entend très bien."]),
        "Allez Satsuki, on est avec toi !  « Encore ! »",
        ["ÀÂÆÇÈÉÊËÎÏÔŒÙÛÜŸ  N° 0123456789  ÉQUIPE",
         "àâæçèéêëîïôœùûüÿ  « Cœur d'été… » — MBAACC"],
    ],
    "spa": [
        ("sion", ["Satsuki, ¿subimos a la pirámide?\n¿Qué habrá allá en la cima?"]),
        ("sion satsuki", ["¿Estás lista?", "¡Sí, ya voy!"]),
        ("sion satsuki ries", ["¡Cuidado!", "¡Mira ahí!", "¡Yo me encargo!"]),
        ("satsuki sion", ["Sion, ¿así está bien?", "Sí, se te escucha muy bien."]),
        "¡Ánimo, Satsuki!  «¡Otra más!»",
        ["ÁÉÍÓÚÜÑ  ¡¿  N.º 0123456789  ESPAÑOL",
         "áéíóúüñ  «¡Pingüino…!» — MBAACC"],
    ],
}
GOLD, SKY, PAPER = "#ffca75", "#7addd3", "#edf3ff"


def caption(image, xy, text, size=16, color=PAPER, anchor="lm", draw=None):
    (draw or ImageDraw.Draw(image)).text(xy, text, fill=color, font=face("segoeuib.ttf", size), anchor=anchor)


def review_plates(speakers):
    langs = ("jpn", "kor", "zh", "rus", "fra", "spa", "eng")
    width = 144 + len(langs) * 276 + 20
    sheet = Image.new("RGB", (width, 1024), "#111b2a")
    draw = ImageDraw.Draw(sheet)
    caption(sheet, (24, 35), "DRAMA CD   /   SPEAKER PLATES", 24, draw=draw)
    caption(sheet, (width - 24, 35), "128 × 32 RGBA     /     2× nearest neighbour", 16, SKY, "rm", draw=draw)
    for i, role in enumerate(speakers):
        y = 118 + 74 * i
        caption(sheet, (25, y + 31), role, 16, draw=draw)
    for column, lang in enumerate(langs):
        x = 144 + column * 276
        local = lang in FACES
        folder = (OUT if local else V2) / lang / "drama/nameplates"
        caption(sheet, (x + 136, 87), lang.upper() + ("   /   NEW" if local else "   /   v2"),
                17, GOLD if local else SKY, "mm", draw=draw)
        for i, role in enumerate(speakers):
            y = 118 + i * 74
            draw.rectangle((x, y, x + 269, y + 64), fill=("#455674", "#364560")[i % 2])
            with Image.open(folder / (role + ".png")) as image:
                check(image.mode == "RGBA" and image.size == (128, 32), role)
                im = image.resize((256, 64), Image.Resampling.NEAREST)
                sheet.paste(im, (x + 7, y), im)
    sheet.save(OUT / PLATES_REVIEW)


def preview_line(image, atlas, meta, xy, text, *, comment=False, compact=False,
                 width=None, glyph_index=None):
    """Read final atlas pixels using blitGlyph's sample map and shadow passes."""
    x, y = xy
    if width is None:
        width = advances(meta)
    if glyph_index is None:
        glyph_index = {c: i for i, c in enumerate(meta["glyphs"])}
    glyphs = []
    for ch in text:
        w = width[ch]
        if ch != " ":
            index = glyph_index[ch]
            u, v = index % 32 * 20, index // 32 * 24
            mask = atlas.crop((u, v, u + w, v + 24))
            if compact and w > 18:
                tile = atlas.crop((u, v, u + 20, v + 24))
                mask = Image.fromarray(np.asarray(tile)[:, (np.arange(18) * 19 + 8) // 17])
            glyphs.append((x, mask))
        x += min(w, 18) if compact else w
    shadows = [(i, j, 0) for j in (-1, 0, 1) for i in (-1, 0, 1) if i or j] if comment else [(1, 1, 64)]
    for dx, dy, shade in shadows + [(0, 0, 255)]:
        for gx, mask in glyphs:
            image.paste((shade,) * 3, (gx + dx, y + dy, gx + dx + mask.width, y + dy + 24), mask)
    return x - xy[0]


def review_font(reports):
    rows = (len(FACES) + 1) // 2
    sheet = Image.new("RGB", (1780, 76 + rows * 912), "#111b2a")
    draw = ImageDraw.Draw(sheet)
    caption(sheet, (24, 31), "DRAMA CD   /   RADIO     •     ED FONT", 24, draw=draw)
    caption(sheet, (1756, 31), "Offline specimens     /     1× atlas readback", 16, SKY, "rm", draw=draw)
    common = V2 / "common/drama/ui"
    with Image.open(common / "st_win00.png") as window, Image.open(common / "ed_cursor.png") as page:
        band = window.crop((0, 8, 32, 136))
        cursor = page.crop((0, 0, 24, 24))
    for idx, lang in enumerate(FACES):
        column, band_row = idx % 2, idx // 2
        folder = OUT / lang / "drama"
        meta = read(folder / "ui/ed_font.json")
        widths_map = advances(meta)
        glyph_index = {c: i for i, c in enumerate(meta["glyphs"])}
        with Image.open(folder / "ui/ed_font.png") as texture:
            atlas = texture.getchannel("A")
        x0 = 24 + column * 878
        band_y = 79 + band_row * 912
        caption(sheet, (x0, band_y), f'{lang.upper()}    /    {len(meta["glyphs"]):,} glyphs', 19, GOLD, draw=draw)
        caption(sheet, (x0 + 854, band_y), f'{meta["pace"].upper()}    /    {meta["space"]} px space',
                15, SKY, "rm", draw=draw)
        samples = SAMPLES[lang]
        for i, line in enumerate(samples[5]):
            w = preview_line(sheet, atlas, meta, (x0, band_y + 23 + i * 29), line,
                             width=widths_map, glyph_index=glyph_index)
            check(w <= 854, (lang, line))
        metrics = reports[lang]["specimens"] = {}
        for i, (roles, texts) in enumerate(samples[:4]):
            video, n = i == 3, len(texts)
            area, origin = (854, 92) if video else (640, 39)
            left, stride, limit = lane_geometry(lang, video, n)
            stage = Image.new("RGB", (area, origin + 128), "#4b6082" if video else "#384c6b")
            win = band.resize((area, 128), Image.Resampling.NEAREST)
            stage.paste(win, (0, origin), win)
            label = "RADIO" if video else f"CD  /  {n} COL"
            widths = metrics[label] = []
            if video:
                w = preview_line(stage, atlas, meta, (21, 10), samples[4], comment=True,
                                 width=widths_map, glyph_index=glyph_index)
                check(w + 6 <= 1024 and w + 21 < area, (lang, "radio sample"))
                metrics["danmaku"] = w
            for slot, (role, text) in enumerate(zip(roles.split(), texts, strict=True)):
                x = left + stride * slot
                with Image.open(folder / "nameplates" / (role + ".png")) as plate:
                    if video:
                        px, py = x - ink_bounds(plate)[1][0], origin - 36
                    else:
                        px, py = 120 + 320 * slot // max(1, n - 1), origin - 32
                    stage.paste(plate, (px, py), plate)
                for j, line in enumerate(text.split("\n")):
                    y = origin + 14 + 36 * j
                    w = preview_line(stage, atlas, meta, (x, y), line, compact=False,
                                     width=widths_map, glyph_index=glyph_index)
                    check(w <= limit and x + w + 24 <= area and j < 3, (lang, label, line))
                    widths.append(w)
                stage.paste(cursor, (x + w, y), cursor)
            y0 = band_y + 95 + 185 * i
            if video:
                caption(sheet, (x0, y0), f"RADIO    /    2 COL    /    {limit} px", 15, SKY, draw=draw)
                y0 += 20
            else:
                caption(sheet, (x0 + 754, y0 + 66), label, 16, SKY, "mm", draw=draw)
                caption(sheet, (x0 + 754, y0 + 98), f"{limit} px", 19, PAPER, "mm", draw=draw)
            sheet.paste(stage, (x0, y0))
    sheet.save(OUT / FONT_REVIEW)


# --- Build & CLI ---


def sample_letters(lang):
    demo = SAMPLES[lang]
    return set("".join([line for _, lines in demo[:4] for line in lines] + [demo[4], *demo[5]]))


def build():
    spec = read(ROOT / "source/drama/library.json")
    speakers = spec["speakers"]
    reports = {}
    for lang in FACES:
        folder = OUT / lang / "drama"
        chapters, notes, content = read_translations(lang, spec)
        texts = [text for group in (*chapters.values(), *notes.values()) for text in group]
        used = set("".join(texts)) - {" ", "\n"}
        plates = build_plates(lang, speakers, folder)
        names = set("".join(entry["name"] for entry in plates.values()))
        letters = test_alphabet(lang) | sample_letters(lang) | used | names
        meta = build_drama_ed_font(lang, letters, folder)
        atlas = verify_font(lang, folder, meta)
        check(not used.difference(meta["glyphs"]), f"{lang} missing caption glyphs")
        content.update(unique_glyphs=len(used), missing_glyphs=0)
        for role, entry in plates.items():
            if "library_mismatch" in entry:
                content["issues"].append(dict(role=role, error="library differs from glossary"))
        check_content(lang, meta, chapters, notes, content)
        reports[lang] = dict(nameplates=plates, atlas=atlas, translations=content,
                             synthetic_layout=probe_clocks(lang, meta, spec))
        print(f"{lang} {len(plates)} plates, {atlas['glyphs']} glyphs, {content['chapters']}/21 tracks, "
              f"{content['comments_including_signs']}/36 comments and signs, "
              f"{len(content['issues'])} translation issues", flush=True)

    review_plates(speakers)
    review_font(reports)
    files = [OUT / PLATES_REVIEW, OUT / FONT_REVIEW]
    for lang in FACES:
        folder = OUT / lang / "drama"
        files.extend(folder / "nameplates" / f"{role}.png" for role in speakers)
        files.extend([folder / "ui/ed_font.png", folder / "ui/ed_font.json"])
    manifest = dict(
        version=1, languages=reports, builder_sha256=digest(Path(__file__)), glossary_sha256=digest(GLOSSARY),
        files={p.relative_to(OUT).as_posix(): digest(p) for p in sorted(files)},
        fonts={name: digest(FONTS / name) for name in sorted({
            f for report in reports.values() for f in report["atlas"]["faces"]})},
        artwork=dict(nameplates="128x32 RGBA, 2 px outline, 6x coverage, alpha >= 32 for radio",
                     kor="Malgun Gothic Bold, 0.18 slant before fitting, Japanese white band",
                     rus="Arial Bold capitals, 0.21 slant before fitting, English baseline",
                     fra="Arial Bold capitals, 0.21 slant before fitting, English baseline",
                     spa="Arial Bold capitals, 0.21 slant before fitting, English baseline",
                     atlas="32 columns, 20x24 cells, white RGB and straight alpha. UTF-8 JSON, one BMP code unit per glyph.",
                     ks="All 8224 KS X 1001 graphics including 2350 Hangul syllables. U+3000 is blank and omitted. Use U+0020 for spacing."),
        integration=[
            "drama_player.h Presentation::open(common, locale, code, chapter) must accept kor, rus, fra and spa.",
            "Timeline::read must set cue.english for rus, fra and spa as well as eng. This selects captionX at x=24+312*slot for CDs (1 or 2 lanes), x=40+400*slot for radio. Three lanes keep x=10+210*slot.",
            "Presentation::loadFont already handles glyphs, widths, space and pace. All objects enable singleStep. rus, fra and spa use fast pace. No edWidth or blitGlyph changes.",
            "Use layout_v2 with locale=lang (kor whole-word 480/240/180 without 18 px compacting; rus/fra/spa with unbreakable span protection), passing the JSON widths plus space. Retain kor/rus/fra/spa in library.json and chapters. Include signs and comments when collecting glyphs.",
            "Source common/drama/ui/ed_cursor.png and st_win00.png from the shared layer. Only nameplates and ed_font come from the local drama directory.",
        ],
        validation="Offline PNG and JSON readback. The synthetic_layout test uses the original 21 clocks with in-memory script substitutions. See translations for localized source coverage.",
    )
    write_json(OUT / "manifest.json", manifest)
    return reports


def main():
    reports = build()
    if any(r["translations"]["issues"] for r in reports.values()):
        raise SystemExit("See manifest.json for translated cue or name issues.")


if __name__ == "__main__":
    main()
