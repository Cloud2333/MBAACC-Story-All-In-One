"""Compile the Re-ACT VN with shared media and PC-identical localized instruction streams."""
import argparse
from collections import Counter
from functools import lru_cache
from io import BytesIO
import json
import os
from pathlib import Path
import re
import sys

from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
from import_vn_trilang import (
    AUDIT_SHA256, EN_PATH, FILES, LS, PACKAGE, ROOT, STAFF_ZH,
    Pack, decode_llif, digest, editorial_tables, encode, read, require,
)
from asset_io import iter_relative_files, sha256_file
from background_text import letter_card, regions
import prepare_prebattle_intros as prebattle
from story_audio import read as read_audio

DEFAULT = ROOT / ".build/work/vn_v2"
ART = ROOT / ".build/work/i18n_5lang_art/vn"
EXTRA = {"kor": "ko", "rus": "ru", "fra": "fr", "spa": "es"}
LANGS = ("jpn", "eng", "zh", *EXTRA)
FONTS = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"
STAFF_FACES = {"eng": "segoeui.ttf", "zh": "msyh.ttc"}
HEADINGS = frozenset((0, 17, 28, 44, 50))
LOCAL = {"story.json", "text.json", "prologue/story.json", "credits/staff.png"}
EXCLUDED = LOCAL | {"ui/story-font.ttf"}  # Old private SC font is only used by single-root playback.
_ZH_KANA_RE = re.compile(r"[ぁ-ヿ]")
_RUBY_RE = re.compile(r"<([^,<>]+),([^<>]+)>")
_CTRL_RE = re.compile(r"[\x00-\x1f\ufffd]")
_BG_RE = re.compile(r"(?:prologue/)?backgrounds/BG(\d+)(?:_(\d+)_fade\d+_\d+)?\.png")


def png(image):
    data = BytesIO()
    image.save(data, format="PNG")
    return data.getvalue()


def render_staff(lang, credits):
    if lang == "jpn":
        return (PACKAGE / "credits/staff.png").read_bytes()
    sheet = Image.new("RGB", (512, 4800))
    draw = ImageDraw.Draw(sheet)
    face = FONTS / STAFF_FACES[lang]
    with TTFont(face, fontNumber=0) as font:
        supported = font.getBestCmap()
    fonts = [ImageFont.truetype(str(face), n) for n in range(20, 12, -1)]
    star_font = None
    for name, line in credits.items():
        slot = int(name[-2:])
        left, sep, right = line.partition("　")
        if slot in HEADINGS:
            left, right = line.replace("　", "  "), ""
        elif not sep:
            left, right = "", line
        if lang == "zh":
            require(not _ZH_KANA_RE.search(left), ("Japanese role", name, left))
        # Segoe UI lacks the solid star in the Hiiragi credit.
        candidates = fonts
        if lang == "eng" and "★" in line:
            if star_font is None:
                star_font = ImageFont.truetype(str(FONTS / "YuGothM.ttc"), 20)
            candidates = [star_font]
        else:
            require(all(ord(ch) in supported for ch in left + right), (lang, name, line))
        for font in candidates:
            if draw.textlength(left, font) + draw.textlength(right, font) <= 432:
                break
        else:
            raise ValueError(line)
        for text, x, anchor in ((left, 32, "lm"), (right, 480, "rm")):
            if text:
                draw.text((x, slot * 60 + 20), text, font=font, fill="white", anchor=anchor)
    require([n for n in range(80) if sheet.crop((0, n*60, 512, n*60+60)).getbbox()] ==
            [int(k[-2:]) for k in credits], "Staff slot drift")
    return png(sheet)


def contact(art, slots, logo_bytes):
    sheet = Image.new("RGB", (len(art)*528, 132 + 40*len(slots)), "#111a2c")
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.truetype(str(FONTS / "segoeuib.ttf"), 19)
    with Image.open(BytesIO(logo_bytes)) as image:
        logo = image.convert("RGBA")
    logo.thumbnail((500, 82))
    for column, (lang, data) in enumerate(art.items()):
        x = column*528 + 8
        draw.text((x+12, 6), lang.upper(), font=font, fill="#a5d8ff")
        sheet.paste(logo, (x+(512-logo.width)//2, 36), logo)
        staff = Image.open(BytesIO(data))
        for i, slot in enumerate(slots):
            sheet.paste(staff.crop((0, slot*60, 512, slot*60+40)), (x, 124+i*40))
    return png(sheet)


def display(value):
    # Same inline reading convention as local_opening.entries. Raw ruby and
    # explicit hard breaks remain recoverable from the canonical message file.
    return _RUBY_RE.sub(r"\1（\2）", value).replace("|", LS)


def compile_rows(rows, section, table, pages):
    used, options, out = set(), Counter(), []
    for source in rows:
        row = source.copy()
        op, key = row[:2]
        if op == "page":
            require(key not in used, key)
            used.add(key)
            page = pages.get(key, {})
            speaker = page.get("speaker")
            row[3] = table["speakers"][speaker] if speaker else ""
            value = table[section][key]
            if page.get("op") == "MS":
                row[4] = value.split("|")[0]
                options[key] = 0
            else:
                row[4] = display(value)
        elif op == "choice":
            require(key in options, key)
            options[key] += 1
            row[3] = table[section][key].split("|")[options[key]].strip()
        elif op == "chapter-title":
            row[2] = table["ui"]["chapter." + key]
        elif op == "ending-title":
            row[2:4] = [table["ui"][prefix + key] for prefix in ("ending.", "subtitle.")]
        out.append(row)
    require(used == table[section].keys(), section)
    require(all(table[section][k].count("|") == n for k, n in options.items()), options)
    return {"language": table["meta"]["language"], "instructions": out}


def encode_cue(name, raw):
    samples, rate = read_audio(raw)
    if name.startswith("battle/"):
        require((rate, samples.shape[1]) == (22050, 1), name)
        # The shared VS / TAG take must round to the stock median at two decimal places.
        shared = "common/vn/" + name == prebattle.VN95
        if shared:
            require(digest(raw) == prebattle.VN_SOURCE_HASH, name)
        ogg, _ = prebattle.encode(raw, tolerance=.0025 if shared else .08)
        if shared:
            require(digest(ogg) == prebattle.VN_HASH, f"Shared prebattle cue changed: {name}")
    else:
        require((rate, samples.shape[1]) == (44100, 2), name)
        ogg = prebattle.vorbis(samples, rate)
    decoded, hz = read_audio(ogg)
    require(hz == rate and decoded.shape == samples.shape and 0 < np.max(np.abs(decoded)) < 1,
            f"Invalid decoded cue: {name}")
    return ogg


def read_translation(lang, jp, artwork, hashes):
    stem = ROOT / f"source/content/{lang}/vn/vn_{EXTRA[lang]}"
    source = stem.with_suffix(".json")
    cards = stem.with_name(stem.name + "_bg_cards.json")
    table = read(source, hashes)
    require(table.keys() == jp.keys() and table["meta"] == dict(jp["meta"], language=lang), source)
    for section in jp.keys() - {"meta"}:
        require(table[section].keys() == jp[section].keys(), (lang, section, "keys"))
        for key, text in table[section].items():
            require(isinstance(text, str) and text.strip() and not _CTRL_RE.search(text)
                    and text.count("|") == jp[section][key].count("|"), (lang, section, key))
    read(cards, hashes)
    for path in (source, cards):
        require(artwork["inputs"].get(path.relative_to(ROOT).as_posix()) == hashes[path],
                f"Stale {lang} art for {path.name}. Run python -B tools/builders/i18n_art/art_vn_5lang.py")
    checks = artwork["checks"][lang]
    require(not checks["builtin_ids"] and not checks["builtin_credits"], (lang, "incomplete art"))
    slots = artwork["files"][f"{lang}/vn/credits/staff.png"]["slots"]
    require({k: v["text"] for k, v in slots.items()} == table["credits"], (lang, "credit mismatch"))
    return table


def build(output, verify, locales=LANGS):
    require(locales and set(locales) <= set(LANGS) and len(set(locales)) == len(locales), locales)
    hashes = {}
    jp, zh, audit = (read(path, hashes) for path in FILES)
    require(hashes[FILES[-1]] == AUDIT_SHA256, "Unexpected v1 audit revision")
    require(hashes[FILES[0]] == "d12dece87bdf12f1952742553737c9cd27b63fa176dcda9b02cade337b18ab51",
            "Unexpected reviewed Japanese reflow")
    zh, en, checks = editorial_tables(jp, zh, audit, hashes)
    require(hashes.get(EN_PATH) == digest(encode(en)), f"Missing or stale English merge: {EN_PATH}")
    tables = {"jpn": jp, "eng": en, "zh": zh}
    extra = [lang for lang in locales if lang in EXTRA]
    if extra:
        artwork = read(ART / "manifest.json", hashes)
        require(artwork["schema"] == "vn-art-5lang-v1", "VN art schema")
        for lang in extra:
            tables[lang] = read_translation(lang, jp, artwork, hashes)

    def localized_image(lang, name):
        key = f"{lang}/vn/{name}"
        record = artwork["files"][key]
        raw = (ART / key).read_bytes()
        require(len(raw) == record["bytes"] and digest(raw) == record["sha256"], key)
        return raw

    manifest = read(PACKAGE / "manifest.json", hashes)
    require(len(manifest["chapters"]) == 59 and len(audit["pages"]) == 4888, "VN source coverage")
    files = {}

    def emit(path, raw):
        if not verify:
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_bytes() != raw:
                pending = path.with_suffix(path.suffix + ".tmp")
                pending.write_bytes(raw)
                pending.replace(path)
        require(path.read_bytes() == raw, f"Missing or stale: {path}")

    def put(name, raw):
        require(name not in files, name)
        emit(output / name, raw)
        files[name] = {"bytes": len(raw), "sha256": digest(raw)}

    stock = Path(os.environ.get("MB2002_DATA02", ROOT / ".build/mb2002_iso/MeltyBlood/data02.p"))
    archive = None
    if "jpn" in locales and (stock.is_file() or "MB2002_DATA02" in os.environ):
        require(sha256_file(stock) == manifest["source_archives"]["data02.p"]["sha256"], stock)
        archive = Pack(stock)
    if "jpn" in locales:
        checks["jpn_backgrounds"] = "stock" if archive else "reconstructed"
        print("Japanese background source:", checks["jpn_backgrounds"])

    @lru_cache(None)
    def picture(key):
        path = PACKAGE / "backgrounds" / (key + ".png")
        if not path.exists():
            path = PACKAGE / "prologue/backgrounds" / (key + ".png")
        return Image.open(path).convert("RGB")

    conversions = {name: name[:-4] + ".ogg" for name in manifest["files"] if name.lower().endswith(".wav")}
    require(len(conversions) == 38 and sum(k.startswith("battle/") for k in conversions) == 14,
            "Expected 14 battle and 24 story WAV inputs")
    split = 0
    logo = (PACKAGE / "ui/title_logo.png").read_bytes()
    if extra:
        require(artwork["title_logo"] == dict(text="MELTY BLOOD", shared=True, sha256=digest(logo)),
                "Shared VN logo changed")
    for name, record in manifest["files"].items():
        raw = logo if name == "ui/title_logo.png" else (PACKAGE / name).read_bytes()
        require(digest(raw) == record["sha256"] and len(raw) == record["bytes"], name)
        match = _BG_RE.fullmatch(name)
        if match and match[2]:
            require(not any(regions(int(n)) for n in match.groups()), f"Lettered fade needs recomposition: {name}")
        if match and regions(int(match[1])):
            key = "BG" + match[1]
            index = int(match[1])
            for lang in locales:
                if lang in EXTRA:
                    card = localized_image(lang, name)
                elif lang == "zh":
                    card = raw
                elif lang == "jpn" and archive:
                    data = archive.read(archive.entries[key + ".EX3"])
                    card = png(Image.open(BytesIO(decode_llif(data) if data.startswith(b"LLIF") else data)).convert("RGB"))
                else:
                    source = Image.open(BytesIO(raw)).convert("RGB")
                    card = png(letter_card(index, source, picture, lang, tables[lang]["ui"]))
                put(lang + "/vn/" + name, card)
            stale = output / "common/vn" / name
            if not verify and stale.exists():
                require(stale.read_bytes() == raw, stale)
                stale.unlink()
            split += 1
        elif name in conversions:
            dest = conversions[name]
            put("common/vn/" + dest, encode_cue(dest, raw))
        elif name not in EXCLUDED:
            if name == "audio-levels.json":
                levels = json.loads(raw)
                remapped = {conversions.get(k, k): gain for k, gain in levels.items()}
                require(len(remapped) == len(levels) and not any(k.lower().endswith(".wav") for k in remapped),
                        "Invalid audio gain bindings")
                raw = encode(remapped)
            put("common/vn/" + name, raw)
    require(split == 50 and len(files) == 288 + len(locales) * split, "Shared asset inventory")
    streams = {"story": read(PACKAGE / "story.json")["instructions"],
               "prologue": read(PACKAGE / "prologue/story.json")["instructions"]}
    # Common PC index is also used by the native traversal to prove coverage.
    index = {key: {k: page[k] for k in ("chapter", "package_pc", "source_pc", "event_index", "window", "op", "speaker")}
             for key, page in audit["pages"].items()}
    put("common/vn/nodes.json", encode(index))
    art = {}
    for lang in locales:
        table = tables[lang]
        base = lang + "/vn/"
        require(table["meta"]["language"] == lang, lang)
        for section, rows in streams.items():
            compiled = compile_rows(rows, section, table, index)
            put(base + ("story.json" if section == "story" else "prologue/story.json"), encode(compiled))
        put(base + "text.json", encode({k: display(v) for k, v in table["overrides"].items()}))
        put(base + "ui.json", encode({k: table[k] for k in ("meta", "ui", "speakers", "credits")}))
        art[lang] = (localized_image(lang, "credits/staff.png") if lang in EXTRA
                     else render_staff(lang, table["credits"]))
        put(base + "credits/staff.png", art[lang])
    put("review_credits_ui.png", contact(art, [int(k[-2:]) for k in zh["credits"]], logo))
    inputs = [ROOT / "vn_ingame/background_text.py", *FILES, STAFF_ZH, EN_PATH, PACKAGE / "manifest.json",
              ROOT / "vn_ingame/runtime/overlay.h", ROOT / "vn_ingame/runtime/story.h",
              Path(__file__).resolve(), Path(__file__).with_name("import_vn_trilang.py").resolve(),
              Path(prebattle.__file__).resolve()]
    seen_inputs = set(inputs)
    inputs.extend(p for p in hashes if p not in seen_inputs)
    result = dict(schema="vn-v2", languages=locales, chapters=manifest["chapters"], checks=checks,
                  inputs={p.relative_to(ROOT).as_posix(): hashes[p] if p in hashes else sha256_file(p)
                          for p in inputs}, files=files)
    # Only retire known v1 copies after every replacement has been written and read back.
    if not verify:
        for lang in locales:
            stale = output / lang / "vn/ui/title_logo.png"
            if stale.exists():
                require(stale.resolve().is_relative_to(output) and stale.read_bytes() == logo, stale)
                stale.unlink()
        for name in conversions:
            stale = output / "common/vn" / name
            if stale.exists():
                require(stale.resolve().is_relative_to(output) and
                        sha256_file(stale) == manifest["files"][name]["sha256"], stale)
                stale.unlink()
    layers = {"common", *locales}
    actual = set()
    has_wav = False
    for name in iter_relative_files(output):
        layer, slash, _ = name.partition("/")
        if slash and layer in layers:
            actual.add(name)
        if name.lower().endswith(".wav"):
            has_wav = True
    require(actual == files.keys() - {"review_credits_ui.png"}, "Unexpected layer files")
    require(not has_wav, "Stale VN WAV output")
    emit(output / "vn_v2_manifest.json", encode(result))
    print("Verified" if verify else "Built", output, Counter(p.split("/")[0] for p in actual), checks)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=DEFAULT)
    parser.add_argument("--locales", nargs="+", choices=LANGS, default=LANGS)
    parser.add_argument("--verify-only", action="store_true")
    args = parser.parse_args()
    build(args.output.resolve(), args.verify_only, args.locales)
