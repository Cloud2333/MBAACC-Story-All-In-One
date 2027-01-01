"""Standalone illustrations embedded in MB 2002 and Re-ACT character DATs."""
from __future__ import annotations

import numpy as np
from pefile import PE
from PIL import Image

from mb2002_catalog import Pack
from prepare_stage_titles import BgCg
from unpack_mb2002 import DAT_HEADER, DAT_KEYS, DAT_MAGIC, mix, words
from .ps2_media import DiscMember
from .scenarios import IDS


def graphics(pack, name, keys=None):
    raw = pack.read(pack.entries[name])
    header = mix(raw[:DAT_HEADER], keys[0]) if keys else raw[:DAT_HEADER]
    start, length, second, size = words(header, 20, 4)
    if (not header.startswith(DAT_MAGIC if keys else b"Hantei4\0") or
            not (DAT_HEADER <= start <= start + length == second <= second + size <= len(raw))):
        raise ValueError(f"Invalid character DAT: {pack.path.name}/{name}")
    pages = raw[start:second]
    if keys:
        return mix(pages, keys[2]), None
    return pages, raw[second:second + size]


def page(section, edition, name):
    # The two PAni versions have different record banks before the texture
    # table. The 50 offsets, 64-byte names and side lengths use the same slots.
    base, = words(section, 0x8CB8 if edition == "mb2002" else 0x9C68, 1)
    count, = words(section, base + 0x18, 1)
    if not 0 < count <= 50:
        raise ValueError(f"Invalid texture count for {name}: {count}")
    target = name.encode("ascii")
    for i in range(count):
        pos = base + 0xE4 + 64 * i
        if section[pos:pos + 64].split(b"\0", 1)[0] != target:
            continue
        offset, = words(section, base + 0x1C + 4 * i, 1)
        side, = words(section, base + 0xD64 + 4 * i, 1)
        start = base + offset
        if not offset or side != 512 or start + side * side * 4 > len(section):
            raise ValueError(f"Invalid texture page: {name}")
        return Image.frombytes("RGBA", (side, side), section[start:start + side * side * 4], "raw", "BGRA")
    raise ValueError(f"Missing texture page: {name}")


class BattleCg(BgCg):
    """Battle bounds are inclusive. Decode onto the entire original canvas."""
    def image_info(self, index):
        info = super().image_info(index)
        if info:
            info["bounds"] = (0, 0, info["width"], info["height"])
        return info

    def artwork(self, slot, name, size):
        info = self.image_info(slot)
        offset = self.indices[slot]
        if (not info or self.data[offset:offset + 32].split(b"\0", 1)[0] != name.encode("ascii")
                or (info["type_id"], info["bpp"]) != (1, 32)
                or (info["width"], info["height"]) != size):
            raise ValueError(f"Unexpected BMP Cutter3 artwork: {slot}/{name}")
        return self.sprite(slot)[0]


def straight(image):
    """Undo black matting only on the three premultiplied illustrations."""
    rgba = np.array(image)
    alpha = rgba[:, :, 3]
    if np.any(rgba[:, :, :3] > alpha[:, :, None]):
        raise ValueError("Expected premultiplied battle art")
    edge = (alpha > 0) & (alpha < 255)
    weight = alpha[edge, None].astype(np.uint16)
    rgba[edge, :3] = (rgba[edge, :3].astype(np.uint16) * 255 + weight // 2) // weight
    return Image.fromarray(rgba)


def collect(g):
    iso = g.ctx.mb
    mb = Pack(DiscMember("DATA03.P", iso["MELTYB~1/DATA03.P"]))
    with PE(data=iso["MELTYB~1/MB.EXE"].read(), fast_load=True) as exe:
        keys = tuple(exe.get_data(addr - exe.OPTIONAL_HEADER.ImageBase, 64).split(b"\0", 1)[0]
                     for addr in DAT_KEYS)
    react = g.ctx.react["01"]
    _, sprites = graphics(react, "WLEN.DAT")
    front = BattleCg(sprites).artwork(792, "REN6599.BMP", (640, 480))
    g.add("react", "ren6599", "cutin", straight(front), IDS["wlen"], label="front_cutin")

    # The same painting shipped twice. Keep one entry under its first edition.
    pages, _ = graphics(mb, "GAKIHA.DAT", keys)
    bust = page(pages, "mb2002", "g_akiha01.bmp")
    later, _ = graphics(react, "GAKIHA.DAT")
    if bust.tobytes() != page(later, "react", "g_akiha01.bmp").tobytes():
        raise ValueError("G-Akiha no longer shares the same page across editions")
    g.add("mb2002", "g_akiha01", "portrait", straight(bust.crop((0, 160, 480, 512))),
          IDS["g_akiha"], label="bust")
    pages, _ = graphics(mb, "MIYAKO.DAT", keys)
    wide = page(pages, "mb2002", "cut_miyako_1.bmp")
    g.add("mb2002", "cut_miyako_1_wide", "cutin", straight(wide), IDS["miyako"], label="wide_cutin")

    original, _ = graphics(mb, "KOHAKU.DAT", keys)
    later, sprites = graphics(react, "KOHAKU.DAT")
    creature = BattleCg(sprites).artwork(895, "KOH63_013.BMP", (320, 240))
    g.add("react", "koh63_013", "special", creature, IDS["kohaku"], label="creature")
    # These five sprites already have straight RGB. The lettering, stars
    # and speech bubbles occupy separate cells above and to the left.
    zero_alpha_lut = [255] + [0] * 255
    for edition, pages, names in (("mb2002", original, ["butukari"]),
                                  ("react", later, [f"butukari_p{i}" for i in range(4)])):
        for name in names:
            cat = page(pages, edition, name + ".bmp").crop((192, 144, 512, 512))
            cat.paste((0, 0, 0, 0), mask=cat.getchannel("A").point(zero_alpha_lut))
            g.add(edition, name, "special", cat, IDS["kohaku"], label="cat_ears")
