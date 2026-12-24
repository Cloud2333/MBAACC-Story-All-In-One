"""Encode the imported EX portraits, battle cut-ins and empty cards as native ARGB DDS."""

from pathlib import Path
import struct

from PIL import Image


def rgba_dds(image):
    w, h = image.size
    header = struct.pack(
        "<31I", 124, 0x100F, h, w, w * 4, 0, 0, *([0] * 11),
        32, 0x41, 0, 32, 0xFF0000, 0xFF00, 0xFF, 0xFF000000, 0x1000, 0, 0, 0, 0,
    )
    return b"DDS " + header + image.tobytes("raw", "BGRA")


def main():
    mod = Path(__file__).resolve().parents[2]
    vs = mod / "extra/grp/vsdemo_aa"
    target = mod / "extra/arcade_revised/grp/vsdemo_aa"
    for actor in (26, 27):
        # The battle texture loader probes DDS before PNG. Preserve both AC
        # layers without DXT block loss on their translucent edges.
        for layer in range(2):
            path = mod / f"extra/grp/cut/cut_{actor}{layer:02}.png"
            with Image.open(path) as source:
                image = source.convert("RGBA")
                assert image.size == (512, 512) and image.getbbox()
                path.with_suffix(".dds").write_bytes(rgba_dds(image))
        for rel in (f"vs_flash/vs_fl{actor}", f"vs_cut/vs_cut{actor}"):
            with Image.open(vs / (rel + ".png")) as source:
                data = source.convert("RGBA")
                assert data.getchannel("A").getbbox()
                file = target / (rel + ".dds")
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(rgba_dds(data))
        for lang in ("jpn", "eng"):
            for style in range(4):
                rel = f"vs_command/{lang}/vs_com{actor}_{style}.dds"
                with Image.open(vs / rel) as source:
                    data = source.convert("RGBA")
                    assert not data.getchannel("A").getbbox() and data.size == (512, 80)
                    transparent = rgba_dds(data)
                file = target / rel
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_bytes(transparent)


if __name__ == "__main__":
    main()
