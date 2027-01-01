"""Generate authentic Japanese textures for MBAC nameplates and extended stages."""
from __future__ import annotations

import argparse
from io import BytesIO
from pathlib import Path
import sys

from PIL import Image, ImageDraw, ImageFont

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))

from asset_io import default_game_dir, require
from filepac import PackPool
from textures import opening
from ui_textures import reletter, write_sprite

GAME = default_game_dir()
OUT_DEFAULT = ROOT / ".build/work/legacy_arcades_v2"
JP_FONT_PATH = Path(r"C:\Windows\Fonts\YuGothB.ttc")
ITALIC_FONT_PATH = Path(r"C:\Windows\Fonts\timesbi.ttf")

MBAC_ST_NAMES_JP = {
    26: "ダミアン軍団",
    27: "ネコカオス・黒G666",
    70: "ネコアルク・ブラック",
    71: "ネコアルク・ノワール",
    72: "ネコアルク・シュヴァルツ",
    73: "ネコアルク・ネロ",
}

MBAC_MAP_CN_JP = {
    26: ("ダミアン軍団", "DAMIEN ARMIES"),
    27: ("ネコカオス・黒G666", "NECO CHAOS BLACK G666"),
}

STAGES_JP = {
    11: "電波異常空間",
    14: "電波異常空間・裏（G秋葉）",
    15: "遠野邸ホール・廃墟",
    33: "Gの食卓（MBAC）",
    55: "殺人考察／外",
    57: "Gの食卓（1）",
    58: "Gの食卓（2）",
    68: "遠野邸ホール・廃墟（琥珀）",
    69: "不夜の賑わい（MBAC）",
    70: "遠野邸ホール・夜（旧版）",
    71: "遠野邸ホール・異変（旧版）",
    72: "遠野邸・正面入り口（旧版）",
    73: "遠野家地下王国（旧版）",
    74: "真夏の雪（MBAC）",
    75: "星空の辻（旧版）",
    76: "狂王の森（MBAC）",
    77: "高層建築・シュライン（Re-ACT）",
    78: "シュライン最上階・朱月（Re-ACT）",
    79: "食後のひととき（Re-ACT）",
    80: "真夏の雪（Re-ACT）",
    81: "魔法使いの夜（Re-ACT）",
    82: "電波異常空間（静止）",
    83: "遠野邸ホール・廃墟（静止）",
    84: "Gの食卓（静止）",
}


def save_dds_dxt5(path: Path, image: Image.Image) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    buf = BytesIO()
    image.save(buf, "DDS", pixel_format="DXT5")
    data = buf.getvalue()
    restored = opening(data)
    require(restored.size == image.size and restored.getbbox(), f"Bad DDS output: {path}")
    path.write_bytes(data)


def build(game: Path, out_root: Path, *, packs=None) -> None:
    packs = PackPool.coerce(packs)
    p3 = packs.open(game / "0003.p")
    p7 = packs.open(game / "0007.p")
    jp_font = ImageFont.truetype(str(JP_FONT_PATH), 72)
    italic = ImageFont.truetype(str(ITALIC_FONT_PATH), 72)

    st_tpl = p7.read("story/st_name/jpn/st_name00_25.dds")
    st_orig = opening(st_tpl)
    with p3.batch_reader() as get:
        cn_tpl = get("grp/nextstage_aa/c_name/jpn/map_cn03.dds")
        cn_orig = opening(cn_tpl)
        sel_orig = opening(get("grp/bgselect/stsel_jp/chr_stsel_jp48.dds"))
        bg_orig = opening(get("grp/nextstage_aa/bg_name/map_bg0048.dds"))

    # 1. 6 MBAC story nameplates (Japanese)
    preview_items = []
    for cid, label in sorted(MBAC_ST_NAMES_JP.items()):
        # Use stock template and reletter with Yu Gothic Bold
        img = st_orig.copy()
        reletter(img, (0, 0, *img.size), label, align="center", font=jp_font, slant=0.14, edge=1.4)
        data = write_sprite(st_tpl, st_orig, img)
        dst = out_root / f"jpn/mbac/art/story/st_name/st_name00_{cid:02}.dds"
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(data)
        preview_items.append((f"st_name00_{cid:02}", opening(data)))

    # 2. 2 MBAC nextstage c_name plates (Japanese)
    for cid, (jp_text, en_sub) in sorted(MBAC_MAP_CN_JP.items()):
        img = cn_orig.copy()
        reletter(img, (0, 0, 114, 32), jp_text, align="left", font=jp_font, slant=0.12, edge=1.25)
        reletter(img, (114, 0, 256, 32), en_sub, align="left", font=italic, slant=0, edge=1.25)
        data = write_sprite(cn_tpl, cn_orig, img)
        dst = out_root / f"jpn/mbac/art/grp/nextstage_aa/c_name/map_cn{cid:02}.dds"
        dst.parent.mkdir(parents=True, exist_ok=True)
        dst.write_bytes(data)
        preview_items.append((f"map_cn{cid:02}", opening(data)))

    # 3. 24 extended stage selection + 24 nextstage bg_name plates (Japanese)
    for stage, jp_text in sorted(STAGES_JP.items()):
        sel = sel_orig.copy()
        reletter(sel, (0, 0, *sel.size), jp_text, align="right", font=jp_font, slant=0.18, edge=1.0)
        dst_sel = out_root / f"jpn/mbac/art/grp/bgselect/chr_stsel{stage:02}.dds"
        save_dds_dxt5(dst_sel, sel)

        card = bg_orig.copy()
        reletter(card, (0, 0, *card.size), jp_text, align="right", font=jp_font, slant=0.12,
                 edge=1.25, fit_height=True)
        dst_bg = out_root / f"jpn/mbac/art/grp/nextstage_aa/bg_name/map_bg00{stage:02}.dds"
        save_dds_dxt5(dst_bg, card)
        preview_items.append((f"st{stage:02}", sel))

    # Visual contact sheet
    cols = 2
    rows = (len(preview_items) + cols - 1) // cols
    sheet = Image.new("RGBA", (cols * 350, rows * 40 + 10), (22, 26, 36, 255))
    draw = ImageDraw.Draw(sheet)
    for i, (tag, im) in enumerate(preview_items):
        c, r = i % cols, i // cols
        x, y = c * 350 + 8, r * 40 + 6
        draw.text((x, y + 8), tag, fill=(180, 210, 255, 255))
        sheet.alpha_composite(im, (x + 84, y))
    sheet_path = out_root / "review_jpn_extra_art.png"
    sheet.save(sheet_path)
    print(f"Generated 56 authentic JP textures -> {out_root / 'jpn/mbac/art'} (sheet: {sheet_path})")


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--game", type=Path, default=GAME)
    p.add_argument("--output", type=Path, default=OUT_DEFAULT)
    args = p.parse_args()
    build(args.game, args.output)
