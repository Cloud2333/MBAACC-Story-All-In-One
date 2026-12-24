"""Build and verify the 138 localized Heroine12 textures.

build_v2 consumes eng_gfx_cache. Use --art-only to refresh just the English
image/ and hub/ layers and their two review sheets during text review.
"""
import argparse
import hashlib
from pathlib import Path
from tempfile import TemporaryDirectory

from PIL import Image, ImageChops, ImageDraw

if __package__:
    from . import heroine12_en_art_scenes as scenes, heroine12_en_art_ui as ui
else:
    import heroine12_en_art_scenes as scenes
    import heroine12_en_art_ui as ui

DEFAULT = scenes.WORK
ROWS = scenes.ROWS
ORDER_HASH = "0babf8c99b059cf58e1ca200acf22d7b73f6afa8ec35dc384bc20ea42066df94"
LOGO = "hub/img_logo03.png"
HILL = 63


def check_catalog():
    paths = [r["path"] for r in ROWS]
    if (ui.ROWS != ROWS or len(paths) != 138 or
            hashlib.sha256("".join(paths).encode()).hexdigest() != ORDER_HASH):
        raise ValueError("Reconcile image layouts with the new catalog first")
    first, second = ui.PART1_PATHS, scenes.PART2_PATHS
    if (len(first) != 64 or len(second) != 74 or first & second or
            first | second != set(paths) or LOGO not in first):
        raise ValueError("The two art passes must cover exactly 64 + 74 unique paths")
    for i, row in enumerate(ROWS):
        for language, key in (("jpn", "jp_sha256"), ("zh", "zh_sha256")):
            path = scenes.reference_path(i, language)
            if hashlib.sha256(path.read_bytes()).hexdigest() != row[key]:
                raise ValueError(f"Unexpected artwork reference: {path}")
    return paths


def render_art(stage):
    # The standalone UI renderer normally reads the staged layers directly.
    # On a first build the same verified files still live in the two archives.
    source = ui.source
    try:
        if any(not (root / row["path"]).is_file() for root in (ui.JP, ui.ZH) for row in ROWS):
            def archive_source(i, root=ui.JP):
                return scenes.source(i, "jpn" if root == ui.JP else "zh")
            ui.source = archive_source
        first = ui.render_part1(stage)
    finally:
        ui.source = source
    if first != ui.PART1_PATHS:
        raise ValueError("Incomplete Heroine12 UI pass")
    with Image.open(stage / LOGO) as logo:
        second = scenes.render_part2(stage, logo_img=logo)
    if second != scenes.PART2_PATHS:
        raise ValueError("Incomplete Heroine12 scene pass")


def check_art(path, i):
    """Decode the saved file and compare visible pixels, ignoring hidden RGB."""
    fmt, mode = {".jpg": ("JPEG", "RGB"), ".png": ("PNG", "RGBA")}[path.suffix]
    expected = (tuple(ROWS[i]["size"]), fmt, mode, 1)
    with Image.open(scenes.reference_path(i)) as jp, Image.open(path) as en:
        for im in (jp, en):
            im.load()
            if (im.size, im.format, im.mode, getattr(im, "n_frames", 1)) != expected:
                raise ValueError(f"Unexpected dimensions, format or mode: {im.filename}")
        if mode == "RGBA":
            lo, hi = en.getchannel("A").getextrema()
            if not hi or (jp.getchannel("A").getextrema()[0] == 0 and lo != 0):
                raise ValueError(f"Lost alpha coverage: {path}")
            # Premultiply so fully transparent RGB never counts as ink.
            jp = jp.convert("RGBa")
            en = en.convert("RGBa")
        diff = ImageChops.difference(jp, en)
        if (all(lo == hi for lo, hi in en.getextrema()) or
                max(hi for lo, hi in diff.getextrema()) <= 16):
            raise ValueError(f"Blank or unlocalized artwork: {path}")


def sheet(paths, output, cols, width, height):
    board = Image.new("RGB", (cols*width, ((len(paths)+cols-1)//cols)*height), "#242238")
    for idx, path in enumerate(paths):
        with Image.open(path) as src:
            im = src.convert("RGBA")
        im.thumbnail((width-6, height-6), Image.Resampling.LANCZOS)
        pos = (idx%cols*width+(width-im.width)//2, idx//cols*height+(height-im.height)//2)
        board.paste(im, pos, im)
    board.save(output)


def showcase(art, dest):
    groups = (
        ("Story & episode titles", (98, 109, 1)),
        ("Challengers", (44, 39, 31)),
        ("Next episode & final curtain", (19, 111, 15)),
        ("Manga", (HILL, 68, 79)),
        ("Credits & game over", (96, 47, 51)),
    )
    board = Image.new("RGB", (1504, 622 + 420 * len(groups)), "#171627")
    draw = ImageDraw.Draw(board)

    def place(i, x, y, width, height):
        with Image.open(art / ROWS[i]["path"]) as im:
            thumb = im.convert("RGBA")
        thumb.thumbnail((width, height), Image.Resampling.LANCZOS)
        board.paste(thumb, (x+(width-thumb.width)//2, y+(height-thumb.height)//2), thumb)

    place(130, 16, 14, 291, 132)
    draw.text((350, 28), "English artwork", font=scenes.font("georgiab", 48), fill="#ffedbe")
    draw.text((352, 98), "HEROINE12     /     120 CHAPTER IMAGES     /     18 HUB ASSETS",
              font=scenes.font("seguisb", 20), fill="#c9c4d8")
    for n, i in enumerate((132, 134, 136)):
        place(i, 1038 + 150*n, 10, 140, 140)
    place(137, 16, 166, 380, 430)
    place(123, 412, 166, 836, 215)
    place(124, 412, 381, 836, 215)
    place(20, 1264, 166, 224, 106)
    place(89, 1264, 272, 224, 106)
    place(113, 1264, 378, 224, 218)
    for n, (title, ids) in enumerate(groups):
        top = 608 + n*420
        draw.text((16, top+8), title, font=scenes.font("seguisb", 26), fill="#ffdf99")
        draw.line((388, top+29, 1487, top+29), fill="#64516a")
        for col, i in enumerate(ids):
            place(i, 16+496*col, top+54, 480, 360)
    board.save(dest, compress_level=4)


def build_gfx(out, verify=False, *, art_only=False):
    out = Path(out)
    art = out / ("eng/heroine12" if art_only else "eng_gfx_cache")
    paths = check_catalog()
    expected = set(paths)
    existing = {p.relative_to(art).as_posix() for sub in ("image", "hub")
                for p in (art / sub).rglob("*") if p.is_file()}
    if existing - expected:
        raise ValueError(f"Unexpected English artwork: {sorted(existing - expected)}")

    # A failed render must not partially replace the previous set. Verification
    # also regenerates the two passes, but never writes into the destination.
    with TemporaryDirectory(prefix="heroine12-art-") as folder:
        stage = Path(folder)
        render_art(stage)
        actual = {p.relative_to(stage).as_posix() for p in stage.rglob("*") if p.is_file()}
        if actual != expected:
            raise ValueError(f"Incorrect English output set: {sorted(actual ^ expected)}")
        for i, rel in enumerate(paths):
            check_art(stage / rel, i)
        for rel in paths:
            dest = art / rel
            data = (stage / rel).read_bytes()
            if not verify:
                dest.parent.mkdir(parents=True, exist_ok=True)
                dest.write_bytes(data)
            if not dest.is_file() or dest.read_bytes() != data:
                raise ValueError(f"Stale English artwork: {dest}")

    if not verify:
        scenes.comparison(art, scenes.PREVIEWS + (HILL,), out / "review_en_yokoku_unified_logo.png", 800)
        showcase(art, out / "review_en_gfx.png")
        if not art_only:
            sheet([art / rel for rel in paths], out / "review_all.png", 6, 270, 205)
    print("Verified English site artwork: 120 chapter, 18 hub (64 UI + 74 scenes)")


if __name__ == "__main__":
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--output", type=Path, default=DEFAULT)
    ap.add_argument("--verify-only", action="store_true")
    ap.add_argument("--art-only", action="store_true",
                    help="Target eng/heroine12 directly, leaving the v2 cache and review_all.png alone")
    args = ap.parse_args()
    build_gfx(args.output, args.verify_only, art_only=args.art_only)
