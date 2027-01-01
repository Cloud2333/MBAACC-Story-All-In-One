"""Render imported and variant stage previews, titles, and roundcall banners."""

import argparse
from io import BytesIO
import json
from pathlib import Path
import struct

import cv2
import numpy as np
from PIL import Image, ImageDraw

from arcade_stages import VARIANT_STAGES
from asset_io import MOD, require
from command_textures import open_bmp, save_bmp
from filepac import FilePac
from textures import CHINESE_FACE, STAGES, encoded, opening
from ui_textures import fixed_font, reletter


# --- Stage Title Tables ---


TITLES = {
    11: ("LOST SIGNAL", "LOST SIGNAL"),
    14: ("DEAD SIGNAL (G AKIHA)", "G AKIHA"),
    15: ("RUINED TOHNO MANSION", "TOHNO RUINS"),
    33: ("G'S TABLE", "GREAT CAT CHAOS"),
    55: ("...and nothing heart.", "raining encounter"),
    57: ("G TABLE (1)", "G TABLE (1)"),
    58: ("G TABLE (2)", "G TABLE (2)"),
    68: ("TOHNO RUINS (KOHAKU)", "TOHNO RUINS"),
    69: ("narvous stray vanguard (MBAC)", "human gate"),
    70: ("Classic home,Evening party (OLD)", "night home"),
    71: ("Classic home,Invade (OLD)", "invade"),
    72: ("Tohno's mansion,Main gate (OLD)", "main gate"),
    73: ("Magical Kohaku Prison (OLD)", "underground"),
    74: ("Hologram Summer (MBAC)", "snow crossing"),
    75: ("Starlight crossing (OLD)", "starlight"),
    76: ("Forest of king Cruel (MBAC)", "deep forest"),
    77: ("Artificial Eden (Re-ACT)", "shrine"),
    78: ("sabbath (Re-ACT)", "sabbath"),
    79: ("School rush! (Re-ACT)", "school rush!"),
    80: ("Hologram Summer (Re-ACT)", "snow crossing"),
    81: ("Witch on the Holy night (Re-ACT)", "holy night"),
    82: ("LOST SIGNAL (STATIC)", "LOST SIGNAL"),
    83: ("RUINED TOHNO MANSION (STATIC)", "TOHNO RUINS"),
    84: ("G'S TABLE (STATIC)", "GREAT CAT CHAOS"),
}

ROUNDCALL_TITLES = {
    11: "LOST SIGNAL",
    14: "DEAD SIGNAL (G AKIHA)",
    15: "RUINED TOHNO MANSION",
    33: "G'S TABLE",
    57: "G TABLE (1)",
    59: "good morning,anima mundi",
    68: "TOHNO RUINS (KOHAKU)",
    69: "narvous stray vanguard (AC)",
    70: "Classic home (OLD)",
    71: "Classic home,Invade (OLD)",
    72: "Tohno's mansion,Main gate (OLD)",
    73: "Magical Kohaku Prison (OLD)",
    74: "Hologram Summer (AC)",
    75: "Starlight crossing (OLD)",
    76: "Forest of king Cruel (AC)",
    77: "Artificial Eden (Re-ACT)",
    78: "sabbath (Re-ACT)",
    79: "School rush! (Re-ACT)",
    80: "Hologram Summer (Re-ACT)",
    81: "Witch on the Holy night (RE)",
    82: "LOST SIGNAL (STATIC)",
    83: "TOHNO RUINS (STATIC)",
    84: "G'S TABLE (STATIC)",
}

SCALE = 8
FONT_DIR = CHINESE_FACE.parent
_VARIANT_CROP_Y = {77: 360, 81: 380}


# --- BMP Cutter3 Stage Decoder & Scene Compositor ---


class BgCg:
    """Minimal BMP Cutter3 atlas decoder for bgmake v1 stage files."""

    def __init__(self, buf):
        if not buf or len(buf) < 0x4F30 or not buf.startswith(b"BMP Cutter3"):
            raise ValueError("Invalid BMP Cutter3 CG payload")
        self.data = buf
        base = 0x10 + 4 + 0x800 * 4
        self.indices = struct.unpack_from("<3001I", buf, base + 12 * 4)
        self.n_images = struct.unpack_from("<I", buf, base + 12)[0]
        align_off = self.indices[3000]
        n_align = max(0, (len(buf) - align_off) // 24) if align_off <= len(buf) else 0
        self.aligns = [
            struct.unpack_from("<4i4h", buf, align_off + i * 24)
            for i in range(n_align)
        ]
        max_img = max((a[6] for a in self.aligns if a[6] >= 0), default=0) + 1
        self.image_table = [
            [[0, 0, 0, 0, 0, 0] for _ in range(256)] for _ in range(max_img)
        ]
        for i in range(min(self.n_images, 3000)):
            info = self.image_info(i)
            if info is None:
                continue
            a0, alen = info["align_start"], info["align_len"]
            if a0 + alen > len(self.aligns):
                continue
            addr = info["data_off"]
            if info["bpp"] == 32:
                if info["type_id"] == 3:
                    addr += 4
                elif info["type_id"] in (2, 4):
                    addr += 1024
            for j in range(alen):
                _x, _y, aw, ah, sx, sy, simg, copy_flag = self.aligns[a0 + j]
                if copy_flag != 0:
                    continue
                w, h, x, y = aw // 16, ah // 16, sx // 16, sy // 16
                if 0 <= simg < len(self.image_table) and 0 <= x < 16 and 0 <= y < 16:
                    im = self.image_table[simg]
                    w = min(w, 16 - x)
                    h = min(h, 16 - y)
                    mult = 4 if info["type_id"] == 1 else 1
                    cell_n = y * 16 + x
                    for row in range(h):
                        cell = cell_n + row * 16
                        for col in range(w):
                            im[cell + col] = [
                                addr, aw, ah,
                                (col * 16 + row * aw * 16) * mult,
                                info["type_id"], info["bpp"],
                            ]
                stride_mult = 2 if info["type_id"] == 4 else (4 if info["type_id"] == 1 else 1)
                addr += aw * ah * stride_mult

    def image_info(self, index):
        if index < 0 or index >= min(self.n_images, 3000):
            return None
        idx = self.indices[index]
        if idx + 76 > len(self.data):
            return None
        (_name, type_id, w, h, bpp,
         bx1, by1, bx2, by2, align_start, align_len) = struct.unpack_from("<32s4I4i2I", self.data, idx)
        return {
            "type_id": type_id, "width": w, "height": h, "bpp": bpp,
            "bounds": (bx1, by1, bx2, by2),
            "align_start": align_start, "align_len": align_len,
            "data_off": idx + 72,
        }

    def sprite(self, index):
        info = self.image_info(index)
        if info is None:
            return None
        bx1, by1, bx2, by2 = info["bounds"]
        w, h = bx2 - bx1, by2 - by1
        if w <= 0 or h <= 0:
            return None
        data = self.data
        dlen = len(data)
        ty = info["type_id"]
        pal = None
        if info["bpp"] == 32 and ty == 3:
            color = struct.unpack_from("<I", data, info["data_off"])[0] & 0xFFFFFF
            pal = np.zeros((256, 4), dtype=np.uint8)
            pal[1:, 0] = color & 0xFF
            pal[1:, 1] = (color >> 8) & 0xFF
            pal[1:, 2] = (color >> 16) & 0xFF
            pal[1:, 3] = np.arange(1, 256, dtype=np.uint8)
        elif info["bpp"] == 32 and ty in (2, 4):
            if info["data_off"] + 1024 > dlen:
                return None
            raw_pal = np.frombuffer(data, dtype=np.uint8, count=1024, offset=info["data_off"]).reshape(256, 4)
            pal = raw_pal.copy()
            if ty == 2:
                pal[:, 3] = np.arange(256, dtype=np.uint8)
                pal[0] = 0
            else:
                pal[:, 3] = 255
        else:
            pal = np.zeros((256, 4), dtype=np.uint8)

        out = np.zeros((h, w, 4), dtype=np.uint8)
        a0, alen = info["align_start"], info["align_len"]
        if a0 + alen > len(self.aligns):
            return None
        for j in range(alen):
            ax, ay, aw, ah, sx, sy, simg, _cf = self.aligns[a0 + j]
            if not (0 <= simg < len(self.image_table)):
                continue
            im = self.image_table[simg]
            cw, ch, cx, cy = aw // 16, ah // 16, sx // 16, sy // 16
            if not (0 <= cx < 16 and 0 <= cy < 16):
                continue
            cw = min(cw, 16 - cx)
            ch = min(ch, 16 - cy)
            cell_n = cy * 16 + cx
            for row in range(ch):
                base = cell_n + row * 16
                for col in range(cw):
                    start, cell_w, cell_h, cell_off, _ctype, _cbpp = im[base + col]
                    if start == 0:
                        continue
                    dx = ax + col * 16 - bx1
                    dy = ay + row * 16 - by1
                    src_off = start + cell_off
                    y0, y1 = max(0, dy), min(h, dy + 16)
                    x0, x1 = max(0, dx), min(w, dx + 16)
                    if y0 >= y1 or x0 >= x1:
                        continue
                    sy0, sy1 = y0 - dy, y1 - dy
                    sx0, sx1 = x0 - dx, x1 - dx
                    n = sx1 - sx0
                    if ty == 1:
                        row_bytes = n * 4
                        for c in range(sy0, sy1):
                            so = src_off + c * cell_w * 4 + sx0 * 4
                            if so + row_bytes > dlen:
                                continue
                            px = np.frombuffer(data, dtype=np.uint8, count=row_bytes, offset=so).reshape(n, 4)
                            out[dy + c, x0:x1, 0] = px[:, 2]
                            out[dy + c, x0:x1, 1] = px[:, 1]
                            out[dy + c, x0:x1, 2] = px[:, 0]
                            out[dy + c, x0:x1, 3] = px[:, 3]
                    elif ty == 4:
                        alpha_delta = cell_w * cell_h
                        for c in range(sy0, sy1):
                            so = src_off + c * cell_w + sx0
                            ao = so + alpha_delta
                            if so + n > dlen:
                                continue
                            idx_row = np.frombuffer(data, dtype=np.uint8, count=n, offset=so)
                            out[dy + c, x0:x1, :3] = pal[idx_row, :3]
                            if ao + n <= dlen:
                                out[dy + c, x0:x1, 3] = np.frombuffer(data, dtype=np.uint8, count=n, offset=ao)
                            else:
                                out[dy + c, x0:x1, 3] = 0
                    else:
                        for c in range(sy0, sy1):
                            so = src_off + c * cell_w + sx0
                            if so + n > dlen:
                                continue
                            idx_row = np.frombuffer(data, dtype=np.uint8, count=n, offset=so)
                            out[dy + c, x0:x1] = pal[idx_row]
        return Image.fromarray(out, "RGBA"), bx1, by1


def load_stage_dat(stages, slot):
    _datafile, kind, rel, _bgm, _color = VARIANT_STAGES[slot]
    if kind == "0000.p":
        return stages.read(rel)
    if kind == "arcade_stages":
        return (MOD / "extra/arcade_stages" / rel).read_bytes()
    return (MOD / "extra" / rel).read_bytes()


def compose_stage_scene(raw):
    """Composite frame-0 bgmake CG layers in native Z-priority order onto a 1200x900 canvas."""
    if len(raw) < 84 + 4 * 32:
        raise ValueError("Truncated bgmake stage payload")
    cg_off = struct.unpack_from("<I", raw, 28)[0]
    if cg_off >= len(raw):
        raise ValueError("Invalid bgmake CG offset")
    cg = BgCg(raw[cg_off:])
    layers = []
    for slot in range(32):
        off = struct.unpack_from("<I", raw, 84 + 4 * slot)[0]
        if off == 0 or off >= cg_off:
            continue
        n_frames = struct.unpack_from("<I", raw, off)[0]
        if not (0 < n_frames < 500) or off + 60 + 132 > len(raw):
            continue
        prio = struct.unpack_from("<i", raw, off + 8)[0]
        img_id, x, y, _dur, blend, alpha = struct.unpack_from("<6h", raw, off + 60)
        if img_id >= 10000:
            layers.append((prio, slot, img_id - 10000, x, y, blend, alpha))
    # Native stage coordinates are centered near (0, 0) with background origin around (-470, -590).
    canvas = Image.new("RGBA", (1200, 900), (0, 0, 0, 255))
    ox, oy = 480, 600
    for _, _slot, sprite_idx, x, y, blend, alpha in sorted(layers, key=lambda item: (item[0], item[1])):
        res = cg.sprite(sprite_idx)
        if res is None:
            continue
        spr, bx1, by1 = res
        px, py = ox + x + bx1, oy + y + by1
        if blend == 512:
            # Additive highlight/glow layer: blend softly over existing pixels.
            scale = min(max(alpha, 0), 512) / 512.0
            if scale <= 0:
                continue
            sx0, sy0 = max(0, -px), max(0, -py)
            dx0, dy0 = max(0, px), max(0, py)
            cw = min(spr.width - sx0, canvas.width - dx0)
            ch = min(spr.height - sy0, canvas.height - dy0)
            if cw <= 0 or ch <= 0:
                continue
            dst_arr = np.array(canvas.crop((dx0, dy0, dx0 + cw, dy0 + ch)), dtype=np.float32)
            src_arr = np.array(spr.crop((sx0, sy0, sx0 + cw, sy0 + ch)), dtype=np.float32)
            a = (src_arr[:, :, 3:4] / 255.0) * scale
            dst_arr[:, :, :3] = np.clip(dst_arr[:, :, :3] + src_arr[:, :, :3] * a, 0, 255)
            dst_arr[:, :, 3] = 255
            canvas.paste(Image.fromarray(dst_arr.astype(np.uint8), "RGBA"), (dx0, dy0))
        else:
            if blend == 256 and 0 <= alpha < 512:
                arr = np.array(spr)
                arr[:, :, 3] = np.clip(arr[:, :, 3].astype(np.float32) * (alpha / 512.0), 0, 255).astype(np.uint8)
                spr = Image.fromarray(arr, "RGBA")
            sx0, sy0 = max(0, -px), max(0, -py)
            dx0, dy0 = max(0, px), max(0, py)
            if sx0 < spr.width and sy0 < spr.height and dx0 < canvas.width and dy0 < canvas.height:
                canvas.alpha_composite(spr, (dx0, dy0), (sx0, sy0))
    return cg, canvas


def variant_previews(stages, slot):
    """Return (view_256x96_rgba, info_256x128_rgba) for a variant stage slot (68-84)."""
    if slot == 69:
        mbac = MOD / "extra/arcade_stages/mbac/grp"
        view = opening((mbac / "bgselect/stsel_view/chr_stsel_view28.dds").read_bytes())
        raw_info = opening((mbac / "nextstage_aa/info_bg/map_infobg28.dds").read_bytes())
        info = raw_info.crop((0, 0, 226, 128)).resize((256, 128), Image.Resampling.LANCZOS)
        return view, info

    raw = load_stage_dat(stages, slot)
    cg, scene = compose_stage_scene(raw)

    if slot == 68:
        # Highlight Kohaku embedded in the cracked wall under the right staircase.
        bg0, _bx1, _by1 = cg.sprite(0)
        view = bg0.crop((412, 451, 1052, 691)).resize((256, 96), Image.Resampling.LANCZOS)
        info = bg0.crop((412, 396, 1052, 716)).resize((256, 128), Image.Resampling.LANCZOS)
        return view, info

    # Standard fighting camera sits near the lower-middle of the 1200x900 world
    # (slot 77 frames the pyramid roof/skyscrapers; slot 81 frames the moonlit hill).
    y_info = _VARIANT_CROP_Y.get(slot, 400)
    info = scene.crop((216, y_info, 984, y_info + 384)).resize((256, 128), Image.Resampling.LANCZOS)
    view = scene.crop((216, y_info + 48, 984, y_info + 336)).resize((256, 96), Image.Resampling.LANCZOS)
    return view, info


# --- Title & Roundcall Texture Rendering ---


def title_sprite(text, size, font_name, points, top, inset, *, edge=0):
    font = fixed_font(FONT_DIR / font_name, round(points * SCALE))
    left, y0, right_edge, y1 = font.getbbox(text)
    mask = Image.new("L", (right_edge - left, y1 - y0))
    ImageDraw.Draw(mask).text((-left, -y0), text, fill=255, font=font)
    mask = mask.crop(mask.getbbox())
    width, height = size
    radius = round(edge * SCALE)
    margin = SCALE + radius
    available = (width - inset - 4) * SCALE
    size_limit = min(available, mask.width), min(height * SCALE - 2 * margin, mask.height)
    if mask.size != size_limit:
        mask = mask.resize(size_limit, Image.Resampling.BICUBIC)
    y = max(margin, min(top * SCALE, height * SCALE - margin - mask.height))
    fill = Image.new("L", (width * SCALE, height * SCALE))
    fill.paste(mask, (inset * SCALE, y))
    # A rectangular dilation is the same square maximum as MaxFilter.
    stroke = fill
    if radius:
        kernel = np.ones((2 * radius + 1,) * 2, np.uint8)
        stroke = Image.fromarray(cv2.dilate(np.asarray(fill), kernel))
    ink = fill.resize(size, Image.Resampling.BOX) if edge else Image.new("L", size, 255)
    return Image.merge("RGBA", (ink, ink, ink, stroke.resize(size, Image.Resampling.BOX)))


def roundcall_stage_bmp(template_raw, text):
    """Render a 256x16 white-on-alpha 32-bit BGRA BMP matching native rd_stNN.bmp."""
    _base, offset = open_bmp(template_raw, 256, 16, "RGBA")
    quoted = f"\u201c{text}\u201d"
    font = fixed_font(FONT_DIR / "times.ttf", 13 * SCALE)
    left, y0, right_edge, y1 = font.getbbox(quoted)
    mask = Image.new("L", (right_edge - left + 4, y1 - y0 + 4))
    ImageDraw.Draw(mask).text((-left + 2, -y0 + 2), quoted, fill=255, font=font)
    bbox = mask.getbbox()
    mask = mask.crop(bbox)
    max_w = (256 - 8) * SCALE
    max_h = 12 * SCALE
    w, h = mask.size
    if h > max_h:
        w = max(1, round(w * max_h / h))
        h = max_h
        mask = mask.resize((w, h), Image.Resampling.BICUBIC)
    if w > max_w:
        mask = mask.resize((max_w, h), Image.Resampling.BICUBIC)
    canvas = Image.new("L", (256 * SCALE, 16 * SCALE))
    top = max(1 * SCALE, (16 * SCALE - mask.height) // 2)
    canvas.paste(mask, (4 * SCALE, top))
    alpha = canvas.resize((256, 16), Image.Resampling.BOX)
    white = Image.new("L", (256, 16), 255)
    image = Image.merge("RGBA", (white, white, white, alpha))
    data = save_bmp(template_raw, offset, image)
    check, _ = open_bmp(data, 256, 16, "RGBA")
    require(check.size == (256, 16) and check.getchannel("A").getbbox(),
            "Invalid dimensions or empty alpha in round-call BMP")
    return data


def title_bytes(key, image):
    buffer = BytesIO()
    if key.endswith(".dds"):
        image.save(buffer, "DDS", pixel_format="DXT5")
    else:
        image.save(buffer, "PNG")
    data = buffer.getvalue()
    restored = opening(data)
    require(restored.size == image.size and restored.getbbox(),
            f"Invalid dimensions or empty stage title: {key}")
    return data


def english_titles(pack, stage):
    """Render the three English plates without touching previews or donor files."""
    title, short_title = TITLES[stage]
    select = title_sprite(title, (256, 32), "arialbi.ttf", 17, 9, 5, edge=1.5)
    subtitle = title_sprite(short_title, (128, 16), "timesi.ttf", 15, 2, 5)
    select_key = f"grp/bgselect/stsel_en/chr_stsel_en{stage:02}.dds"
    subtitle_key = f"grp/nextstage_aa/bg_name/map_bg02{stage:02}.png"
    card_key = f"grp/nextstage_aa/bg_name/map_bg01{stage:02}.dds"
    if card_key in pack.entries:
        card_data = pack.read(card_key)
    else:
        model = "0148" if "(" in title else "0157"
        card = opening(pack.read(f"grp/nextstage_aa/bg_name/map_bg{model}.dds"))
        reletter(card, (0, 0, *card.size), title, align="right", fit_height=True,
                 font=fixed_font(FONT_DIR / "timesbi.ttf", 72), slant=0, edge=2.0)
        card_data = title_bytes(card_key, card)
    return {select_key: title_bytes(select_key, select), subtitle_key: title_bytes(subtitle_key, subtitle),
            card_key: card_data}


def roundcall_titles(stock):
    template = stock.read("grp/roundcall_aa/round/rd_stage/rd_st01.bmp")
    for stage, text in sorted(ROUNDCALL_TITLES.items()):
        yield f"grp/roundcall_aa/round/rd_stage/rd_st{stage:02}.bmp", roundcall_stage_bmp(template, text)


# --- Batch Builder & CLI ---


def build(game, output, *, only_variants=False, preview_sheet=None, stock=None, pack_dir=None):
    if pack_dir is None:
        pack_dir = MOD / json.loads((MOD / "coverage.json").read_bytes())["pack_directory"]
    pack = FilePac(pack_dir / "0003.p")
    stock = stock or FilePac(game / "0003.p")
    stages = FilePac(game / "0000.p")
    with stock.batch() as gfx, pack.batch() as translated, stages.batch() as maps:
        _build_titles(output, only_variants, preview_sheet, gfx, translated, maps)


def _build_titles(output, only_variants, preview_sheet, stock, pack, stages):
    def write_asset(rel, data):
        target = output / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)

    select_model = opening(stock.read("grp/bgselect/stsel_jp/chr_stsel_jp48.dds"))
    preview_alpha = opening(stock.read("grp/bgselect/stsel_view/chr_stsel_view54.dds")).getchannel("A")
    card_model = opening(pack.read("grp/nextstage_aa/bg_name/map_bg0048.dds"))

    target_stages = sorted(VARIANT_STAGES) if only_variants else sorted(TITLES)
    sheet_rows = []
    for stage in target_stages:
        titles = english_titles(pack, stage)
        zh = select_model.copy()
        reletter(zh, (0, 0, *zh.size), STAGES[stage], align="right", slant=0.18, edge=1)
        preview_key = f"grp/bgselect/stsel_view/chr_stsel_view{stage:02}.dds"
        info_key = f"grp/nextstage_aa/info_bg/map_infobg{stage:02}.dds"
        if stage in VARIANT_STAGES:
            preview, info = variant_previews(stages, stage)
            write_asset(info_key, encoded(info, "DDS"))
        else:
            preview = opening((MOD / "extra" / preview_key).read_bytes())
            # Slots 55 and 58 use Steam's info plate and have no extra copy.
            info = opening(stock.read(info_key) if info_key in stock.entries
                           else (MOD / "extra" / info_key).read_bytes())
        preview.putalpha(preview_alpha)
        write_asset(preview_key, encoded(preview, "DDS"))
        card_zh = card_model.copy()
        reletter(card_zh, (0, 0, *card_zh.size), STAGES[stage], align="right", serif=True,
                 weight=650, slant=0.12, edge=1.25)
        jp_key = f"grp/bgselect/stsel_jp/chr_stsel_jp{stage:02}.dds"
        card_key = f"grp/nextstage_aa/bg_name/map_bg00{stage:02}.dds"
        titles[jp_key] = title_bytes(jp_key, zh)
        titles[card_key] = title_bytes(card_key, card_zh)
        for key, data in titles.items():
            write_asset(key, data)
        if preview_sheet is not None:
            en = opening(titles[f"grp/bgselect/stsel_en/chr_stsel_en{stage:02}.dds"])
            sheet_rows.append((stage, preview.copy(), info.copy(), zh.copy(), en.copy()))

    for key, data in roundcall_titles(stock):
        write_asset(key, data)

    if preview_sheet is not None and sheet_rows:
        row_h = 132
        sheet = Image.new("RGBA", (256 * 3 + 20, row_h * len(sheet_rows)), (20, 22, 30, 255))
        draw = ImageDraw.Draw(sheet)
        for idx, (stage, view, info, zh, en) in enumerate(sheet_rows):
            y = idx * row_h + 2
            sheet.alpha_composite(view, (4, y + 16))
            sheet.alpha_composite(info, (268, y))
            sheet.alpha_composite(zh, (532, y + 12))
            sheet.alpha_composite(en, (532, y + 48))
            rd_path = output / f"grp/roundcall_aa/round/rd_stage/rd_st{stage:02}.bmp"
            if rd_path.is_file():
                rd_img, _ = open_bmp(rd_path.read_bytes(), 256, 16, "RGBA")
                sheet.alpha_composite(rd_img, (532, y + 88))
            draw.text((8, y + 2), f"#{stage}", fill=(255, 220, 120, 255))
        preview_sheet.parent.mkdir(parents=True, exist_ok=True)
        sheet.save(preview_sheet)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--game", type=Path, default=Path.cwd())
    parser.add_argument("--only-variants", action="store_true",
                        help="Generate only slots 68-84 previews/titles plus missing/variant rd_stNN.bmp")
    parser.add_argument("--preview-sheet", type=Path, default=None)
    arguments = parser.parse_args()
    build(arguments.game, arguments.output,
          only_variants=arguments.only_variants,
          preview_sheet=arguments.preview_sheet)
