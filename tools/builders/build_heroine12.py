"""Build the legacy Heroine12 package or shared v2 media and localized chapters and art."""

import argparse
from collections import Counter, defaultdict
from functools import lru_cache
import hashlib
from io import BytesIO
import json
import os
from pathlib import Path
import re
import shutil
import sys
from tempfile import TemporaryDirectory, mkdtemp

from PIL import Image

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().with_name("i18n_art")))
from heroine12_common import (
    BUILD, CAL_SND, CHAPTER_HASHES, DEFAULT_OUT, EXTRACT, HUB_FILES, KANA_RE, LOC_GFX, ROOT,
    SITE, ZH, ZH_CHAPTER_OVERRIDES, extract, inject_chapter_zh,
    load_site_chapter, validate_zh_text,
)
from heroine12_common import check_english_beats as check_anchors
from asset_io import digest, sha256_bytes


# --- Legacy Package Helpers & Verification ---

def require_localized_images() -> list[dict]:
    # Generated independently by build_localized_gfx.py, including the hashed
    # chapter art. A missing or reverted translation must never silently pass.
    rows = json.loads((BUILD / "localized_preview" / "manifest.json").read_bytes())
    paths = {row["path"] for row in rows}
    if len(paths) != len(rows) or len(paths) < 138:
        raise ValueError("Incomplete localized graphics manifest")
    for row in sorted(rows, key=lambda r: r["path"]):
        rel = row["path"]
        expected = row.get("sha256", "").lower()
        if len(expected) != 64:
            raise ValueError(f"Missing sha256 in localized manifest for {rel}")
        path = LOC_GFX / rel
        if not path.is_file() or not path.stat().st_size:
            raise FileNotFoundError(f"Missing required localized image: {path}")
        actual = digest(path)
        if actual != expected:
            raise ValueError(f"Localized image hash mismatch for {rel}: expected {expected}, got {actual}")
        with Image.open(path) as image:
            image.verify()
    return rows


def copy_asset(rel_src: str, dst: Path, prefer_localized: bool = True) -> bool:
    """Copy asset from localized_gfx/ if available, else original site/. Returns True if localized was used."""
    loc = LOC_GFX / rel_src
    orig = SITE / rel_src
    used_loc = prefer_localized and loc.is_file() and loc.stat().st_size > 0
    src = loc if used_loc else orig
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    return used_loc


def _runtime_assets(root: Path):
    """Enumerate only assets reachable from the localized chapters and hub."""
    manifest = json.loads((root / "manifest.json").read_bytes())
    if [(row["id"], row["hash"]) for row in manifest["palaces"]] != CHAPTER_HASHES:
        raise ValueError("Heroine12 palace order or hash mismatch")
    yield root / "manifest.json", manifest
    for name in HUB_FILES:
        yield root / "hub" / name, None
    images, sounds = set(), set()
    for num, _ in CHAPTER_HASHES:
        path = root / "chapters" / f"{num:02d}.json"
        chapter = json.loads(path.read_bytes())
        if chapter["chapter_id"] != num or not chapter["script"]:
            raise ValueError(f"Invalid chapter {num}")
        yield path, chapter
        images.update(Path(v).name for v in chapter["imagelist"].values())
        sounds.update(Path(v).name + ".ogg" for v in chapter["soundlist"].values())
    counts = manifest["counts"]
    if (counts["chapters"], counts["hub_files"], counts["chapter_images"], counts["sounds"]) != (
            len(CHAPTER_HASHES), len(HUB_FILES), len(images), len(sounds)):
        raise ValueError("Heroine12 asset count mismatch")
    for name in sorted(images):
        if Path(name).suffix.lower() not in {".jpg", ".jpeg", ".png", ".gif"}:
            raise ValueError(f"Invalid chapter image {name}")
        yield root / "image" / name, None
    for name in sorted(sounds):
        yield root / "sound" / name, None


def runtime_files(root: Path):
    for path, _ in _runtime_assets(root):
        yield path


def verify_asset(path, payload, errors):
    if path.suffix == ".ogg":
        with path.open("rb") as stream:
            if path.stat().st_size < 100 or stream.read(4) != b"OggS":
                errors.append(f"Missing/invalid Ogg: {path}")
    elif path.suffix == ".json":
        if path.name == "manifest.json":
            for key in ("title", "subtitle", "top_prologue", "story_paragraphs", "palaces", "yokoku_subtitles"):
                blob = json.dumps(payload.get(key, ""), ensure_ascii=False)
                if KANA_RE.search(blob):
                    errors.append(f"Japanese kana leakage in manifest.{key}")
        elif path.parent.name == "chapters":
            for pc, node in enumerate(payload["script"]):
                if node["name"].lower() == "text":
                    validate_zh_text(f"{path.name}:pc{pc}", node["vars"]["text"]["val"])
    else:
        with Image.open(path) as image:
            image.load()


def verify_package(out_dir: Path) -> int:
    errors = []
    count = 0
    try:
        for path, payload in _runtime_assets(out_dir):
            count += 1
            try:
                verify_asset(path, payload, errors)
            except (OSError, ValueError) as e:
                errors.append(f"Invalid asset {path}: {e}")
    except (ValueError, OSError) as e:
        print(f"ERROR: {e}")
        return 1

    loc_manifest = BUILD / "localized_preview" / "manifest.json"
    if loc_manifest.is_file():
        try:
            rows = json.loads(loc_manifest.read_bytes())
            if len(rows) < 138:
                errors.append(f"Incomplete localized manifest: {len(rows)}")
            for row in rows:
                rel = row["path"]
                expected = row.get("sha256", "").lower()
                dst = (out_dir / "hub" / Path(rel).name) if rel.startswith("img/") else (out_dir / rel)
                if not dst.is_file():
                    errors.append(f"Missing localized package image: {dst}")
                elif digest(dst) != expected:
                    errors.append(f"Localized package image hash mismatch: {rel}")
        except (OSError, ValueError) as e:
            errors.append(f"Localized manifest verification failed: {e}")

    print(f"Verify {out_dir}: {len(CHAPTER_HASHES)} chapters, {count} files -> {len(errors)} errors")
    for e in errors[:30]:
        print("  ERROR:", e)
    return 1 if errors else 0


# --- Legacy Package Builder ---

def build_package(out_dir: Path, allow_jp_fallback: bool = False) -> int:
    # A failed rebuild must leave a working install and unrelated files intact.
    out_dir = Path(out_dir).resolve()
    out_dir.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="heroine12-", dir=out_dir.parent) as tmp:
        work = Path(tmp)
        staged = work / "package"
        rc = _build_package(staged, allow_jp_fallback)
        if rc:
            return rc
        if not os.path.lexists(out_dir):
            staged.replace(out_dir)
            return 0
        if not out_dir.is_dir():
            raise NotADirectoryError(f"Output path is not a directory: {out_dir}")
        staged_dirs = [p for p in sorted(staged.rglob("*")) if p.is_dir()]
        for src_dir in staged_dirs:
            dst_dir = out_dir / src_dir.relative_to(staged)
            if os.path.lexists(dst_dir) and not dst_dir.is_dir():
                raise NotADirectoryError(f"Refusing to overwrite non-directory with directory: {dst_dir}")
        staged_files = [p for p in sorted(staged.rglob("*")) if p.is_file()]
        for src in staged_files:
            dst = out_dir / src.relative_to(staged)
            if dst.is_dir():
                raise IsADirectoryError(f"Refusing to overwrite existing directory: {dst}")
        new_dirs = [
            out_dir / src_dir.relative_to(staged)
            for src_dir in staged_dirs
            if not os.path.lexists(out_dir / src_dir.relative_to(staged))
        ]
        backup = work / "backup"
        replaced: list[tuple[Path, Path]] = []
        created: list[Path] = []
        try:
            for dst_dir in new_dirs:
                dst_dir.mkdir(parents=True, exist_ok=True)
            for src in staged_files:
                rel = src.relative_to(staged)
                dst = out_dir / rel
                if os.path.lexists(dst):
                    bak = backup / rel
                    bak.parent.mkdir(parents=True, exist_ok=True)
                    dst.replace(bak)
                    replaced.append((dst, bak))
                else:
                    created.append(dst)
                src.replace(dst)
        except BaseException as exc:
            for p in reversed(created):
                try:
                    p.unlink(missing_ok=True)
                except OSError:
                    pass
            failed: list[str] = []
            for dst, bak in reversed(replaced):
                try:
                    if os.path.lexists(bak):
                        bak.replace(dst)
                except OSError as rb_exc:
                    failed.append(f"{dst}: {rb_exc}")
            for d in reversed(new_dirs):
                try:
                    d.rmdir()
                except OSError:
                    pass
            if failed:
                recovery = Path(mkdtemp(prefix=f"{out_dir.name}.recovery-", dir=out_dir.parent))
                saved = recovery / "backup"
                if backup.exists():
                    backup.replace(saved)
                raise RuntimeError(
                    f"Install failed ({exc}); rollback failed ({'; '.join(failed)}); "
                    f"original backups preserved in: {saved}"
                ) from exc
            raise
    return 0


def _build_package(out_dir: Path, allow_jp_fallback: bool) -> int:
    import soundfile as sf
    from audio_loudness import MBAACC_BGM_STEREO_LUFS, MBAACC_SE_STEREO_LUFS, calibrate_to_vorbis

    ui_path = ZH / "ui_and_hub.json"
    if not ui_path.is_file():
        print(f"ERROR: missing {ui_path}")
        return 1
    ui = json.loads(ui_path.read_text(encoding="utf-8"))
    require_localized_images()

    (out_dir / "chapters").mkdir(parents=True)

    # 1. Copy hub files (preferring localized_gfx/img/*)
    loc_hub_count = 0
    for fn in HUB_FILES:
        if copy_asset(f"img/{fn}", out_dir / "hub" / fn, prefer_localized=True):
            loc_hub_count += 1

    # 2. Build all 13 chapters & collect all referenced images and sounds
    all_imgs = set()
    all_snds = set()
    yokoku_hashes = {hashlib.md5(f"YOKOKU{i:02d}".encode()).hexdigest() for i in range(1, 13)}
    bgm_hashes = set(yokoku_hashes)
    zh_chapters = 0
    for num, h in CHAPTER_HASHES:
        data = load_site_chapter(h)
        units = json.loads((EXTRACT / f"ch{num:02d}.json").read_text(encoding="utf-8"))
        zh_file = ZH / f"ch{num:02d}.json"
        if zh_file.is_file():
            zh_map = json.loads(zh_file.read_text(encoding="utf-8"))
            zh_chapters += 1
        elif allow_jp_fallback:
            zh_map = {u["id"]: u["jp_full"] for u in units}
        else:
            raise FileNotFoundError(f"Missing Chinese translation file: {zh_file}")

        compiled = inject_chapter_zh(num, data, zh_map, units)
        dst = out_dir / "chapters" / f"{num:02d}.json"
        dst.write_text(json.dumps(compiled, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")

        for v in compiled["imagelist"].values():
            all_imgs.add(Path(v.lstrip("./")).name)
        for v in compiled["soundlist"].values():
            all_snds.add(Path(v.lstrip("./")).name)
        for node in compiled["script"]:
            tag = node["name"]
            if tag in ("playbgm", "fadeinbgm", "xchgbgm", "appearheroine"):
                field = "bgm" if tag == "appearheroine" else "storage"
                bgm_hashes.add(str((node["vars"].get(field) or {}).get("val", "")))

    # 3. Copy all chapter images (preferring localized_gfx/image/*)
    loc_img_count = 0
    for leaf in sorted(all_imgs):
        if copy_asset(f"image/{leaf}", out_dir / "image" / leaf, prefer_localized=True):
            loc_img_count += 1

    # 4. Calibrate and copy all 69 Ogg Vorbis audio files to MBAACC BGM / SE loudness.
    # Classify from chapter scripts: BGM (playbgm/fadeinbgm/xchgbgm/appearheroine.bgm) +
    # YOKOKU01..12 (mixed voice+BGM on BGM channel) -> MBAACC BGM loudness (-12.67 LUFS stereo-out);
    # SE (playse/fadeinse/appearheroine.se0) -> MBAACC SE loudness (-9.97 LUFS stereo-out).
    CAL_SND.mkdir(parents=True, exist_ok=True)
    cal_receipt_path = CAL_SND / "loudness_receipt.json"
    cal_receipt = json.loads(cal_receipt_path.read_text(encoding="utf-8")) if cal_receipt_path.is_file() else {}
    new_receipt = {}
    sound_dir = out_dir / "sound"
    sound_dir.mkdir(parents=True, exist_ok=True)
    for stem in sorted(all_snds):
        src = SITE / "sound" / f"{stem}.ogg"
        role = "yokoku" if stem in yokoku_hashes else ("bgm" if stem in bgm_hashes else "se")
        target_lufs = MBAACC_BGM_STEREO_LUFS if role in ("bgm", "yokoku") else MBAACC_SE_STEREO_LUFS
        src_sha = digest(src)
        cached = CAL_SND / f"{stem}.ogg"
        prev = cal_receipt.get(stem, {})
        if (
            prev.get("calibration_version") == 2
            and prev.get("source_sha256") == src_sha
            and prev.get("role") == role
            and prev.get("target_lufs") == target_lufs
            and cached.is_file()
            and digest(cached) == prev.get("sha256")
        ):
            new_receipt[stem] = prev
        else:
            samples, rate = sf.read(src, dtype="float32", always_2d=True)
            tmp = cached.with_suffix(".tmp")
            try:
                orig_lufs, actual_lufs, actual_peak = calibrate_to_vorbis(
                    samples, rate, target_lufs, tmp, peak_limit=0.85, max_decoded_peak=0.98
                )
                tmp.replace(cached)
            except BaseException:
                tmp.unlink(missing_ok=True)
                raise
            new_receipt[stem] = {
                "calibration_version": 2,
                "source_sha256": src_sha,
                "sha256": digest(cached),
                "role": role,
                "target_lufs": target_lufs,
                "orig_lufs": round(orig_lufs, 2),
                "actual_lufs": round(actual_lufs, 2),
                "peak": round(actual_peak, 4),
            }
        shutil.copy2(cached, sound_dir / cached.name)
    if new_receipt != cal_receipt:
        receipt_tmp = cal_receipt_path.with_suffix(".tmp")
        try:
            receipt_tmp.write_text(json.dumps(new_receipt, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
            receipt_tmp.replace(cal_receipt_path)
        except BaseException:
            receipt_tmp.unlink(missing_ok=True)
            raise

    # 5. Write manifest.json
    manifest = {
        "version": 1,
        "title": ui["title"],
        "subtitle": ui["subtitle"],
        "top_prologue": ui.get("top_prologue", []),
        "palaces": ui["palaces"],
        "story_paragraphs": ui["story_paragraphs"],
        "emb_display_names": ui["emb_display_names"],
        "yokoku_subtitles": ui["yokoku_subtitles"],
        "counts": {
            "chapters": 13,
            "localized_chapters": zh_chapters,
            "hub_files": len(HUB_FILES),
            "localized_hub_files": loc_hub_count,
            "chapter_images": len(all_imgs),
            "localized_chapter_images": loc_img_count,
            "sounds": len(all_snds),
        },
    }
    (out_dir / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"Built {out_dir}: {zh_chapters}/13 zh chapters, {loc_hub_count}/{len(HUB_FILES)} localized hub imgs, {loc_img_count}/{len(all_imgs)} localized chapter imgs, {len(all_snds)} sounds.")
    return verify_package(out_dir)



# --- V2 Text Compilation & Beat Checks ---

V2_ROOT = ROOT / ".build/work/heroine12_v2"
CONTENT = ROOT / "source/content"
ART = V2_ROOT.parent / "i18n_5lang_art/heroine12"
EXTRA = ("kor", "rus", "fra", "spa")
LANGS = ("jpn", "eng", "zh", *EXTRA)
_PROSE_BREAK_RE = re.compile(r"(?<=\S)\n(?=\S)")
_LATIN_CYRILLIC_PAIR_RE = re.compile(r"[A-Za-z\u00c0-\u024f\u0400-\u052f]{2}")
_PALACE_META_KEYS = ("id", "hash", "battle", "x", "y")
_ZH_OVERRIDES_BY_CHAPTER = defaultdict(list)
for (_ch, _pc), _pair in ZH_CHAPTER_OVERRIDES.items():
    _ZH_OVERRIDES_BY_CHAPTER[_ch].append((_pc, *_pair))


def require(ok, what):
    if not ok:
        raise ValueError(str(what))


def compact(data):
    return json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode()


def english_prose(text):
    # The VM lays out future gesture segments together. Both separators
    # are one UTF-8 byte, so cuts and partial reveals keep their offsets.
    # Preserve blank lines, indents and explicit script-level [r]/[lr].
    return _PROSE_BREAK_RE.sub(" ", text)


def check_english_beats(row, where):
    if where[0] == "eng":
        # Preserve the reviewed English resume strings, including deliberate stutters.
        check_anchors(row, where)
        return
    raw = row["text"].encode()
    for resume, offset in row["cuts"]:
        left, right = raw[:offset].decode()[-1:], raw[offset:].decode()[:1]
        require(not _LATIN_CYRILLIC_PAIR_RE.fullmatch(left + right), (*where, "mid-word beat", resume, offset))


def compile_locale(lang, num, reference, catalog, beats):
    source = json.loads(reference)
    cues = {c["pc"]: c for c in source["text_cues"]}
    # Battle macros use positioned, fixed-size text and authored line breaks.
    script = source["script"]
    battle = len(script)
    pcs = set()
    for i, op in enumerate(script):
        name = op["name"]
        if name == "text":
            pcs.add(str(i))
        elif battle == len(script) and name == "label" and op["vars"]["name"]["val"].endswith("__event_戦闘開始"):
            battle = i
    require(pcs == catalog.keys(), (lang, num, "text PCs"))
    for k, row in catalog.items():
        pc = int(k)
        cue = cues.get(pc, {"cuts": [], "append_r": False})
        text = row["text"]
        signature = (row["id"], row["append_r"], [p for p, _ in row["cuts"]])
        where = (lang, num, pc)
        if lang in ("eng", "rus", "fra", "spa") and pc < battle:
            text = english_prose(text)
        if row["id"] not in beats:
            beats[row["id"]] = {
                "chapter": num, "pc": pc, "append_r": row["append_r"],
                "beat_pc": [pc, *signature[2]], "reveal_offsets": {}
            }
        schedule = beats[row["id"]]
        require((schedule["chapter"], schedule["pc"]) == (num, pc), where)
        require(lang not in schedule["reveal_offsets"], where)
        schedule["reveal_offsets"][lang] = [0, *(offset for _, offset in row["cuts"])]
        require(signature[1:] == (cue["append_r"], [p for p, _ in cue["cuts"]]), where)
        require(bool(text.strip()), where)
        last = 0
        raw = text.encode()
        for resume, end in row["cuts"]:
            require(type(resume) is int and type(end) is int and last <= end <= len(raw) and pc < resume < len(script),
                    (*where, "cut range", resume, end, len(raw)))
            require(end == len(raw) or raw[end] & 0xc0 != 0x80, (*where, "cut inside UTF-8", end))
            prefix = raw[:end].decode()
            require(prefix.count("{") == prefix.count("}"), where)
            last = end
        if lang in ("eng", "rus", "fra", "spa"):
            check_english_beats(row, where)
        cue["cuts"] = row["cuts"]
        script[pc]["vars"]["text"]["val"] = text
    data = compact(source)
    if lang == "zh":
        # Derive the expected bytes independently of the editable catalog.
        expected = json.loads(reference)
        require(compact(expected) == reference, f"ZH chapter {num} noncanonical v1 bytes")
        for pc, expected_v1_zh, reviewed_v2_zh in _ZH_OVERRIDES_BY_CHAPTER.get(num, ()):
            op = expected["script"][pc]
            require(op["name"] == "text", (lang, num, pc, "expected v1 text"))
            old = op["vars"]["text"]["val"]
            require(old == expected_v1_zh, (lang, num, pc, "v1 ZH drift"))
            op["vars"]["text"]["val"] = reviewed_v2_zh
        require(compact(expected) == data, f"ZH chapter {num} differs from reviewed script")
    return data


# --- V2 ZH Artwork Patches & Laugh Overlay ---

ZH_CREDIT_NOKITSU = frozenset({
    "image/1730d503e06a25c252ca8928f7f7ad38.jpg",
    "image/2680bdb31daaaa81bc40ebec530b3461.jpg",
    "image/2cbe2dd6c9119fe600a750a164e245ce.jpg",
    "image/52e5287ac24a03957ad807e6effec3b7.jpg",
    "image/7f2afb6454b068eb06b6f9ee803165b5.jpg",
    "image/85e612c6e35f169900acb757b01096f9.jpg",
    "image/8682f0c321d5c0148d494e7ad355a609.jpg",
    "image/adb555683957535c344544fe8e391c44.jpg",
    "image/ae484e31db84d0c33ca46b8e257a5ce1.jpg",
    "image/c5243d2245ee9c8e57f8e8b04766119c.jpg",
    "image/c9e25c164e0db749b55a0afedde5844b.jpg",
    "image/cdf21d3d360dd9532274417dd011f382.jpg",
    "image/f55ee0d02e0db377b3e3e44a90dbf9a5.jpg",
})


@lru_cache(maxsize=2)
def _nokitsu_font(is_pink):
    from PIL import ImageFont
    return ImageFont.truetype(
        r"C:\Windows\Fonts\msyh.ttc" if is_pink else r"C:\Windows\Fonts\msyhbd.ttc", 21
    )


@lru_cache(maxsize=2)
def _nokitsu_mask(size):
    from PIL import ImageDraw, ImageFilter
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).rectangle((29, 526, 114, 549), fill=255)
    return mask.filter(ImageFilter.GaussianBlur(1.2))


@lru_cache(maxsize=1)
def _sc_row_index():
    import heroine12_en_art_scenes as sc
    return {r["path"]: i for i, r in enumerate(sc.ROWS)}


def patch_zh_credit_nokitsu(rel, data):
    """Correct the frozen v1 ZH credit typo 'Nosatsu' -> 'Nokitsu' without mutating extra/."""
    if rel not in ZH_CREDIT_NOKITSU:
        return data
    from PIL import ImageDraw, ImageFilter
    import heroine12_en_art_scenes as sc
    idx = _sc_row_index()[rel]
    bg, _ = sc.credit_background(idx)
    is_pink = rel == "image/7f2afb6454b068eb06b6f9ee803165b5.jpg"
    with Image.open(BytesIO(data)) as src:
        out = src.convert("RGBA")
    out = Image.composite(bg.convert("RGBA"), out, _nokitsu_mask(out.size))
    font = _nokitsu_font(is_pink)
    ox, oy = (32, 520) if is_pink else (31, 520)
    glow = Image.new("RGBA", out.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    glow_color = (242, 68, 96, 235) if is_pink else (68, 122, 232, 225)
    for dx in range(-2, 3):
        for dy in range(-2, 3):
            if dx * dx + dy * dy <= 5:
                gd.text((ox + dx, oy + dy), "Nokitsu", fill=glow_color, font=font)
    glow = glow.filter(ImageFilter.GaussianBlur(1.8 if is_pink else 2.0))
    out = Image.alpha_composite(out, glow)
    fg = Image.new("RGBA", out.size, (0, 0, 0, 0))
    td = ImageDraw.Draw(fg)
    if is_pink:
        td.text((ox, oy), "Nokitsu", fill=(255, 255, 255, 255), font=font,
                stroke_width=1, stroke_fill=(228, 76, 102, 220))
    else:
        td.text((ox, oy), "Nokitsu", fill=(255, 255, 255, 255), font=font)
    out = Image.alpha_composite(out, fg).convert("RGB")
    buf = BytesIO()
    out.save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


ZH_EPISODE_TITLE_PATCHES = {
    "image/f532334cf955b5e4bdab0ed692f33af3.jpg": (
        109, "第 1 话", "既是原点，又是最新！", "你真能等到大显身手的那一天吗！？",
    ),
    "image/9eab79c9e2977fa051814e4f60aaa0f0.jpg": (
        65, "第 4 话", "真正的黄金女主角！", "剑技无双，暴击的恐怖！",
    ),
    "image/139be52e548518d449d21c157875940a.jpg": (
        9, "第 6 话", "空白的七年！", "危险的XXX，重启遥遥无期！",
    ),
}


def patch_zh_episode_title(rel, data):
    """Align frozen v1 ZH episode 1/4/6 title plates with reviewed hub copy without mutating extra/."""
    spec = ZH_EPISODE_TITLE_PATCHES.get(rel)
    if spec is None:
        return data
    from PIL import ImageDraw, ImageFilter, ImageFont
    import heroine12_en_art_ui as ui
    idx, title_str, line1, line2 = spec
    im = ui.stone_card(idx).convert("RGBA")
    font_path = r"C:\Windows\Fonts\NotoSerifSC-VF.ttf"

    def draw_centered(text, cy, px, weight=700, stroke_w=1):
        f = ImageFont.truetype(font_path, px)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
        l, t, r, b = f.getbbox(text)
        x = (800 - (r - l)) // 2 - l
        y = cy - (b - t) // 2 - t
        glow = Image.new("RGBA", im.size, (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        for dx, dy in ((-2, -2), (0, -2), (2, -2), (-2, 0), (2, 0), (-2, 2), (0, 2), (2, 2), (0, 3)):
            gd.text((x + dx, y + dy), text, font=f, fill=(10, 8, 8, 235))
        glow = glow.filter(ImageFilter.GaussianBlur(2.8))
        im.alpha_composite(glow)
        fg = Image.new("RGBA", im.size, (0, 0, 0, 0))
        ImageDraw.Draw(fg).text(
            (x, y), text, font=f, fill=(255, 255, 255, 255),
            stroke_width=stroke_w, stroke_fill=(24, 20, 18, 255),
        )
        im.alpha_composite(fg)

    draw_centered(title_str, 220, 66, 800, 1)
    draw_centered(line1, 302, 36, 700, 1)
    draw_centered(line2, 356, 36, 700, 1)
    buf = BytesIO()
    im.convert("RGB").save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


CARD102_REL = "image/e5bff6381f2e8dfc6aa47e6d067c1559.jpg"
LAUGH_OVERLAY_REL = "image/c45fb5ef3a66992888d28fd2c09ffad1.jpg"
PODIUM14_REL = "image/197a416cda5f8458979155e291761bed.png"
PODIUM16_REL = "image/241a21a06f0fcaa2a3c34c28e3401d3e.png"
BOOK68_REL = "image/a1f8474bf65fcfce88059b728ac89590.png"


def patch_zh_podium16_and_book68(rel, data):
    """Sharpen ZH podium 16 hair occlusion (matching podium 14) and apply 4-point perspective to ZH book 68."""
    if rel == PODIUM16_REL:
        import heroine12_en_art_scenes as sc
        with Image.open(DEFAULT_OUT / PODIUM14_REL) as src14, Image.open(BytesIO(data)) as src16:
            zh14 = src14.convert("RGBA")
            zh16 = src16.convert("RGBA")
        jp16 = sc.source(16).convert("RGBA")
        hair = sc.podium_hair_mask(jp16)
        # Copy crisp podium face from ZH 14 onto ZH 16, then layer the exact JP 16 hair lock cleanly on top.
        face_box = (212, 232, 306, 284)
        zh16.paste(zh14.crop(face_box), face_box[:2])
        zh16.paste(jp16, (0, 0), Image.fromarray(hair))
        buf = BytesIO()
        zh16.save(buf, format="PNG", optimize=True)
        return buf.getvalue()
    if rel == BOOK68_REL:
        from PIL import ImageFont
        from art_geometry import book_alpha
        import heroine12_en_art_scenes as sc
        im = sc.source(68).convert("RGBA")
        m = sc.ink_mask(im, [(126, 87, 173, 135), (179, 131, 244, 159)], lambda r, g, b: r < 192, 1)
        sc.heal(im, m, 0)
        font_path = ROOT / "source/fonts/ZCOOLKuaiLe-Regular.ttf"
        if not font_path.is_file():
            font_path = Path(r"C:\Windows\Fonts\simhei.ttf")
        book_font = ImageFont.truetype(str(font_path), 140)
        for text, quad in (
            ("活该", [(118, 86), (171, 125), (153, 150), (100, 112)]),
            ("哈哈哈", [(193, 126), (255, 136), (241, 166), (180, 156)]),
        ):
            im.paste("#100d13", (0, 0), book_alpha(book_font, [text], quad, im.size, pad_x=0.14, pad_y=0.16))
        buf = BytesIO()
        im.save(buf, format="PNG", optimize=True)
        return buf.getvalue()
    return data


def patch_zh_card102(rel, data):
    """Repack the 6-char left column of ZH card 102 above y=412 so the (笑) overlay at (211,457) never covers '？'."""
    if rel != CARD102_REL:
        return data
    import numpy as np
    with Image.open(BytesIO(data)) as src:
        im = src.convert("RGB")
    arr = np.asarray(im)
    x0, x1 = 40, 118
    sub = arr[:, x0:x1]
    row_ink = (sub.min(axis=2) < 220).any(axis=1)
    bands = []
    start = None
    for y, has in enumerate(row_ink):
        if has and start is None:
            start = y
        elif not has and start is not None:
            bands.append((start, y))
            start = None
    if start is not None:
        bands.append((start, len(row_ink)))
    # Merge the dot of '？' with its hook (gap <= 14px inside a single glyph).
    merged = []
    for a, b in bands:
        if merged and a - merged[-1][1] <= 12 and (b - merged[-1][0]) <= 68:
            merged[-1] = (merged[-1][0], b)
        else:
            merged.append((a, b))
    require(len(merged) == 6, f"Expected 6 vertical characters in ZH card 102 left column, got {merged}")
    glyphs = [im.crop((x0, a, x1, b)) for a, b in merged]
    im.paste((255, 255, 255), (x0, 44, x1, 496))
    top_y, bottom_y = 50, 410
    total_h = sum(g.height for g in glyphs)
    gap = (bottom_y - top_y - total_h) / (len(glyphs) - 1)
    y_cur = float(top_y)
    for g in glyphs:
        im.paste(g, (x0, round(y_cur)))
        y_cur += g.height + gap
    buf = BytesIO()
    im.save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


def render_laugh_overlay(lang, original):
    """Localize the delayed Ch11 (笑) overlay (118x67) into matching serif lettering per locale."""
    if lang in ("jpn", "zh"):
        return original
    from PIL import ImageDraw, ImageFont
    spec = {
        "eng": ("(laughs)", Path(r"C:\Windows\Fonts\palabi.ttf")),
        "kor": ("(웃음)", ROOT / "source/fonts/SongMyung-Regular.ttf"),
        "rus": ("(смех)", Path(r"C:\Windows\Fonts\timesbi.ttf")),
        "fra": ("(rires)", Path(r"C:\Windows\Fonts\timesbi.ttf")),
        "spa": ("(risas)", Path(r"C:\Windows\Fonts\timesbi.ttf")),
    }[lang]
    text, font_path = spec
    w, h = 118, 67
    ss = 4
    canvas = Image.new("RGB", (w * ss, h * ss), (255, 255, 255))
    draw = ImageDraw.Draw(canvas)
    max_w, max_h = int((w - 10) * ss), int((h - 14) * ss)
    best_font = None
    best_box = None
    for px in range(220, 40, -4):
        f = ImageFont.truetype(str(font_path), px)
        l, t, r, b = f.getbbox(text)
        if (r - l) <= max_w and (b - t) <= max_h:
            best_font = f
            best_box = (l, t, r, b)
            break
    require(best_font is not None, f"Could not fit laugh overlay for {lang}")
    l, t, r, b = best_box
    ox = (w * ss - (r - l)) // 2 - l
    oy = (h * ss - (b - t)) // 2 - t
    draw.text((ox, oy), text, font=best_font, fill=(0, 0, 0))
    out = canvas.resize((w, h), Image.Resampling.LANCZOS)
    buf = BytesIO()
    out.save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


# --- V2 Staging Builder & CLI ---

def localized_art(lang, manifest, rows):
    from art_heroine12_5lang import resolve_plan

    copy, origin = resolve_plan(lang)
    require(manifest["plans"][lang] == origin,
            f"Stale {lang} lettering. Run python -B tools/builders/i18n_art/art_heroine12_5lang.py")
    records = [row for row in manifest["images"] if row["locale"] == lang]
    require(len(records) == manifest["plans"][lang]["count"] == len(rows)
            and {item["path"] for item in records} == rows.keys(), (lang, "art inventory"))
    result = {}
    for item in records:
        rel = item["path"]
        require(item["text"] == copy[item["index"]] and item["file"] == f"{lang}/{rel}"
                and item["size"] == rows[rel]["size"]
                and item["jp_sha256"] == rows[rel]["jp_sha256"], (lang, rel, "art source"))
        data = (ART / lang / rel).read_bytes()
        require(sha256_bytes(data) == item["sha256"], (lang, rel, "art hash"))
        with Image.open(BytesIO(data)) as image:
            image.load()
            require(list(image.size) == item["size"] and image.mode == item["mode"]
                    and image.format == item["format"], (lang, rel, "art geometry"))
        result[rel] = data
    return result


def build_v2(out, verify, locales=LANGS):
    from build_heroine12_en_gfx import build_gfx
    out = Path(out).resolve()
    require(locales and set(locales) <= set(LANGS) and len(set(locales)) == len(locales), locales)
    catalogs = ["ui_and_hub.json", *(f"ch{num:02}.json" for num, _ in CHAPTER_HASHES)]
    missing = [f"{lang}/heroine12/{name}" for lang in locales for name in catalogs
               if not (CONTENT / lang / "heroine12" / name).is_file()]
    require(not missing, f"Missing Heroine12 sources (use --locales for a subset): {', '.join(missing)}")
    cache = out / "eng_gfx_cache"
    files, inputs, beats = {}, {}, {}
    def read(path):
        data = path.read_bytes()
        inputs[path.relative_to(ROOT).as_posix()] = sha256_bytes(data)
        return data

    def emit(layer, rel, data):
        name = f"{layer}/heroine12/{rel}"
        dest = out / name
        require(name not in files and dest.resolve().is_relative_to(out), name)
        if not verify:
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        require(dest.is_file() and dest.read_bytes() == data, f"Stale file: {name}")
        files[name] = sha256_bytes(data)

    plan = json.loads(read(CONTENT / "eng/heroine12/image_text_plan.json"))
    rows = {x["path"]: x for x in plan["images"]}
    require(len(rows) == 138, "localized image inventory")
    dup = plan["reconciliation"]
    require(read(SITE/"image"/dup["unreferenced_duplicate"]) == read(SITE/"image"/dup["identical_to"]),
            "site duplicate changed")
    image_names = {p.name for p in (SITE/"image").iterdir() if p.is_file()}
    assets = list(runtime_files(DEFAULT_OUT))
    referenced = {p.name for p in assets if p.parent.name == "image"}
    require(image_names == referenced | {dup["unreferenced_duplicate"]}, "site image reconciliation")
    extra = [lang for lang in locales if lang in EXTRA]
    artwork = {}
    if extra:
        art_manifest = json.loads(read(ART / "manifest.json"))
        for lang in extra:
            plan_path = CONTENT / lang / "heroine12/image_text_plan.json"
            if plan_path.is_file():
                read(plan_path)
            artwork[lang] = localized_art(lang, art_manifest, rows)
    if "eng" in locales:
        build_gfx(out, verify)
    for p in (Path(__file__), Path(__file__).with_name("build_heroine12_en_gfx.py"),
              Path(__file__).with_name("heroine12_en_art_scenes.py"),
              Path(__file__).with_name("heroine12_en_art_ui.py"),
              Path(__file__).with_name("heroine12_common.py"),
              Path(__file__).with_name("art_geometry.py"),
              ROOT / "source/fonts/SongMyung-Regular.ttf",
              ROOT / "source/fonts/ZCOOLKuaiLe-Regular.ttf"):
        read(p)
    legacy = json.loads(read(DEFAULT_OUT / "manifest.json"))
    legacy_palace_meta = [tuple(r[k] for k in _PALACE_META_KEYS) for r in legacy["palaces"]]
    jp_ui = json.loads(read(CONTENT / "jpn/heroine12/ui_and_hub.json"))
    jp_names = jp_ui["emb_display_names"]
    for lang in locales:
        doc = jp_ui.copy() if lang == "jpn" else json.loads(read(CONTENT / lang / "heroine12/ui_and_hub.json"))
        require(doc.keys() == jp_ui.keys() and doc["emb_display_names"].keys() == jp_names.keys(), lang)
        subtitles = doc["yokoku_subtitles"]
        require(subtitles.keys() == jp_ui["yokoku_subtitles"].keys(), (lang, "preview inventory"))
        for key, cues in subtitles.items():
            require([c["t"] for c in cues] == [c["t"] for c in jp_ui["yokoku_subtitles"][key]]
                    and all(c["zh"].strip() for c in cues), (lang, key, "preview subtitles"))
        doc.pop("image_text")
        if lang in ("eng", "rus", "fra", "spa"):
            for cues in subtitles.values():
                for cue in cues:
                    cue["zh"] = english_prose(cue["zh"])
        doc["ui"] = doc.pop("player_ui")
        doc.update(locale=lang, version=2, counts=legacy["counts"])
        require(doc["ui"].keys() == jp_ui["player_ui"].keys() and all(doc["ui"].values()), lang)
        require([tuple(r[k] for k in _PALACE_META_KEYS) for r in doc["palaces"]] == legacy_palace_meta, (lang, "palaces"))
        doc["emb_display_names"] = {jp: doc["emb_display_names"][k] for k,jp in jp_names.items()}
        emit(lang, "manifest.json", compact(doc))
    chapter_hashes = dict(CHAPTER_HASHES)
    for path in assets:
        rel = path.relative_to(DEFAULT_OUT).as_posix()
        if rel == "manifest.json":
            continue
        data = read(path)
        if rel.startswith("chapters/"):
            num = int(path.stem)
            chapter_hash = chapter_hashes[num]
            site_bytes = read(SITE / (chapter_hash + ".js"))
            # Reconstruct the source runs and repaired PCs as data, never evaluate JS.
            jp, zh = extract(num, chapter_hash, native=json.loads(data), site_bytes=site_bytes)
            for lang in locales:
                catalog = json.loads(read(CONTENT/lang/"heroine12"/("ch"+path.name)))
                if lang in ("jpn", "zh"):
                    require(catalog == (jp if lang == "jpn" else zh), (num, lang, "source parity"))
                else:
                    require(catalog.keys() == jp.keys(), (lang, num, "text PCs"))
                    for pc, row in catalog.items():
                        require(row.keys() == jp[pc].keys() and row["id"] == jp[pc]["id"]
                                and row["append_r"] is jp[pc]["append_r"], (lang, num, pc, "node identity"))
                emit(lang, rel, compile_locale(lang, num, data, catalog, beats))
        elif rel.startswith("sound/"):
            emit("common", rel, data)
        else:
            original_path = SITE / ("img" if rel.startswith("hub/") else "image") / path.name
            original = read(original_path)
            with Image.open(BytesIO(original)) as image:
                for frame in range(getattr(image, "n_frames", 1)):
                    image.seek(frame)
                    image.load()
            if rel in rows:
                row = rows.pop(rel)
                require(SITE / row["original"] == original_path, rel)
                with Image.open(BytesIO(data)) as localized:
                    localized.load()
                    require(list(localized.size) == row["size"], rel)
                require(inputs[original_path.relative_to(ROOT).as_posix()] == row["jp_sha256"], rel)
                require(inputs[path.relative_to(ROOT).as_posix()] == row["zh_sha256"], rel)
                if "jpn" in locales:
                    emit("jpn", rel, original)
                if "zh" in locales:
                    emit("zh", rel, patch_zh_podium16_and_book68(
                        rel, patch_zh_card102(rel, patch_zh_episode_title(rel, patch_zh_credit_nokitsu(rel, data)))))
                if "eng" in locales:
                    emit("eng", rel, (cache/rel).read_bytes())
                for lang in extra:
                    emit(lang, rel, artwork[lang][rel])
            elif rel == LAUGH_OVERLAY_REL:
                require(original == data, f"Laugh overlay differs in legacy ZH: {rel}")
                for lang in locales:
                    emit(lang, rel, render_laugh_overlay(lang, original))
            else:
                require(original == data, f"Neutral asset differs: {rel}")
                emit("common", rel, original)
    require(not rows and len(beats) == 2209, "unresolved assets or beats")
    for layer in ("common", *locales):
        root = out/layer/"heroine12"
        folders = Counter()
        local_count = 0
        for p in root.rglob("*"):
            if not p.is_file():
                continue
            require(p.relative_to(out).as_posix() in files, f"Extra files: {layer}")
            folders[p.parent.name] += 1
            local_count += 1
        counts = tuple(folders[k] for k in ("image", "hub", "sound", "chapters"))
        require(counts == ((393,17,69,0) if layer=="common" else (121,18,0,13)), layer)
        print(layer, local_count, "image/hub/sound/chapters", counts)
    manifest = out/"heroine12_v2_manifest.json"
    payload = json.dumps(dict(schema=2, inputs=inputs, files=files, text_beats=beats), sort_keys=True, indent=2).encode()
    if not verify:
        manifest.write_bytes(payload)
    require(manifest.is_file() and manifest.read_bytes() == payload, "v2 hash manifest mismatch")
    print(f"Verified {len(files)} files, {len(beats)} text nodes x {len(locales)}")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", type=Path, default=DEFAULT_OUT)
    ap.add_argument("--verify-only", action="store_true")
    ap.add_argument("--allow-jp-fallback", action="store_true", help="Only for staging/engine testing before zh completes")
    ap.add_argument("--v2-output", type=Path)
    ap.add_argument("--v2-verify-only", action="store_true")
    ap.add_argument("--locales", nargs="+", choices=LANGS, help="Build the selected v2 languages")
    args = ap.parse_args()
    if args.v2_output or args.v2_verify_only or args.locales:
        if args.output != DEFAULT_OUT or args.allow_jp_fallback:
            ap.error("Use --v2-output for localized staging. Japanese fallback is unavailable in v2.")
        sys.exit(build_v2(args.v2_output or V2_ROOT, args.v2_verify_only or args.verify_only, args.locales or LANGS))
    rc = verify_package(args.output) if args.verify_only else build_package(args.output, args.allow_jp_fallback)
    sys.exit(rc)


if __name__ == "__main__":
    main()
