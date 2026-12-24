"""Fit the two EX bosses' VS layers to the AACC layout and export a review sheet."""

import argparse
from io import BytesIO
from pathlib import Path
import sys

from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "source/patch"))
from filepac import FilePac


def place_text(text, template, font_name, align):
    left, top, right, bottom = template.getbbox()
    font = ImageFont.truetype(str(Path(r"C:\Windows\Fonts") / font_name), 100)
    mask = Image.new("L", (int(font.getlength(text)) + 20, 150))
    ImageDraw.Draw(mask).text((4, 0), text, font=font, fill=255)
    mask = mask.crop(mask.getbbox())
    height = bottom - top
    width = min(right - left, round(mask.width * height / mask.height))
    mask = mask.resize((width, height), Image.Resampling.LANCZOS)
    x = left if align == "left" else right - width if align == "right" else (left + right - width) // 2
    tile = Image.new("RGBA", template.size)
    tile.paste((255, 255, 255), (x, top, x + width, bottom), mask)
    return tile


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("game", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    stock = FilePac(args.game / "0003.p")
    source = args.game / "MBAACC_CN/extra/grp/vsdemo_aa"
    if not source.is_dir():
        source = Path(__file__).resolve().parents[2] / "extra/grp/vsdemo_aa"
    target = args.output / "grp/vsdemo_aa"
    sheet = Image.new("RGB", (1152, 500), (36, 36, 46))
    draw = ImageDraw.Draw(sheet)
    header = ImageFont.truetype(r"C:\Windows\Fonts\arialbd.ttf", 19)
    caption = ImageFont.truetype(r"C:\Windows\Fonts\arial.ttf", 14)
    columns = ("Silhouette", "Flash portrait", "Palette", "VS names and profile labels")
    for label, x in zip(columns, (16, 206, 454, 654), strict=True):
        draw.text((x, 8), label, fill="white", font=caption)
    for row, (boss, label) in enumerate(((26, "Damien Armies"), (27, "Neco Chaos Black G666"))):
        textures = {}
        flash_path = f"vs_flash/vs_fl{boss}.png"
        with Image.open(source / flash_path) as original:
            face = original.crop(original.getbbox())
            flash = Image.new("RGBA", original.size)
            flash.paste(face, (0, 277 - face.height // 2))
        textures[flash_path] = flash
        for path, family, align in (
            (f"vs_name00/vs_name00_{boss}.png", "arial.ttf", "center"),
            (f"vs_name01/vs_name01_{boss}.png", "arialbi.ttf", "center"),
            (f"vs_prf/vs_prf1p_{boss}.png", "timesi.ttf", "left"),
            (f"vs_prf/vs_prf2p_{boss}.png", "timesi.ttf", "right"),
        ):
            reference = path[:-6] + "25.png"
            template = Image.open(BytesIO(stock.read("grp/vsdemo_aa/" + reference))).convert("RGBA")
            text = label.upper() if path.startswith("vs_name") else label
            textures[path] = place_text(text, template, family, align)
        for path, tile in textures.items():
            destination = target / path
            destination.parent.mkdir(parents=True, exist_ok=True)
            tile.save(destination)
            with Image.open(destination) as readback:
                assert readback.mode == "RGBA" and readback.tobytes() == tile.tobytes()
        y = 28 + row * 234
        draw.text((654, y + 4), f"{boss}  {label}", fill="white", font=header)
        for path, position, size in (
            (f"vs_cut/vs_cut{boss}.png", (16, y), (172, 224)),
            (flash_path, (206, y), (224, 224)),
            (f"vs_color/vs_chcolor{boss}.png", (454, y), (180, 180)),
        ):
            if path in textures:
                tile = textures[path].copy()
            else:
                with Image.open(source / path) as img:
                    tile = img.convert("RGBA")
            tile.thumbnail(size)
            sheet.paste(tile, position, tile)
        for i, tile in enumerate(list(textures.values())[1:]):
            tile = tile.copy()
            tile.thumbnail((472, 44))
            sheet.paste(tile, (654, y + 35 + i * 46), tile)
    sheet.save(args.output / "EX-VS-assets.png")


if __name__ == "__main__":
    main()
