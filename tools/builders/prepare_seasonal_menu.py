"""Build six shared, straight-alpha menu textures from the retail AC Ver.B disc."""
import argparse
from contextlib import ExitStack
from io import BytesIO
import json
import os
from pathlib import Path
import struct
import sys
import zipfile

from PIL import Image

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "source/patch"), str(ROOT / "vn_ingame/research")]
from asset_io import require, require_file_set, sha256_bytes as digest
from catalog import atomic_write
from ac_pack import AcPack
from mb2002_catalog import iso_files
from unpack_mb2002 import decode_llif

OUTPUT = ROOT / ".build/work/seasonal_menu_v2"
MANIFEST = "seasonal_menu_v2_manifest.json"
PREFIX = "common/base/seasonal/"
DISC = Path(os.environ["MBAACC_MBAC_SOURCE"]) if os.environ.get("MBAACC_MBAC_SOURCE") else None
PACK_SHA = "83cdbc8e6ea3173f955db8b2ffbde21f2a381a28a2bc491838e83ddce08a1655"
HOST_SHA = "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46"
# Zero-based EX3 color index, exclusive source crop, full-frame nonzero alpha
# count (including the fan), and the approved raw RGBA digest of the crop.
BODIES = {
    "birthday00": (10, (0, 251, 355, 480), 59900, "5f2cb604ce1e5a9e19e203a6c242eae7305402d512c8cc97d71fb396ed4cd7d8"),
    "christmas": (85, (11, 257, 360, 475), 33591, "055d64da41f704b0d5ec227fd831fa9ed7c480f7ef6122c154f5b397016e9448"),
    "newyear00": (1683, (42, 282, 298, 475), 28334, "49dd5114fa1d0f059fb8e95101d79b8fca2bedc8e1fd061a7db03d755c455ccd"),
    "newyear01": (1685, (20, 250, 388, 475), 32015, "1e7d82b6ec6220282349a2de09b59afbb8f8ff0232c9dc6ea755e9d6a6579565"),
}
FAN = (283, 27, 355, 67)
FAN_SHA = "498303226e85ce3cb739701ce8f9a5385c8e60fecef1fdd7e2e5f74a399f43ff"
SNOW_SHA = "4c4400b019c46f3f3bbfa92a3e7b836e319d2d847269d34884d9a020c6881de3"


def encode(obj):
    return (json.dumps(obj, indent=2, ensure_ascii=False, sort_keys=True) + "\n").encode()


def read_pack(source):
    if source.is_dir():
        source = (source / "MBACPC" if (source / "MBACPC").is_dir() else source) / "00.p"
    if source.suffix.lower() in (".zip", ".iso"):
        with ExitStack() as stack:
            if source.suffix.lower() == ".zip":
                disc = stack.enter_context(zipfile.ZipFile(source))
                source = zipfile.Path(disc, "MBACverB.iso")
            pos, size = iso_files(source)["MBACPC/00.p"]
            with source.open("rb") as stream:
                stream.seek(pos)
                pack = stream.read(size)
    else:
        pack = source.read_bytes()
    require(digest(pack) == PACK_SHA and pack.startswith(b"PKFileInfo"), "Wrong retail MBACPC/00.p")
    require(AcPack(pack).count == 2564, "Wrong file count")
    return pack


def channel(pack, index, stem, bpp):
    archive = pack if isinstance(pack, AcPack) else AcPack(pack)
    record = archive.record(index)
    require(record.leaf == (stem.upper() + ".EX3").encode("ascii"), f"Wrong entry {index}")
    bmp = decode_llif(record.payload(archive.raw))
    require(struct.unpack_from("<H", bmp, 28)[0] == bpp, f"Wrong BMP depth {stem}")
    with Image.open(BytesIO(bmp), formats=("BMP",)) as image:
        return image.convert("RGB")  # expand indexed masks through the original palette


def gray(image):
    r, g, b = image.split()
    require(r.tobytes() == g.tobytes() == b.tobytes(), "Expected grayscale")
    return b


def visible(image):
    return sum(image.getchannel("A").histogram()[1:])


def extract(pack):
    pack = AcPack(pack)
    images = {}
    for name, (index, crop, count, _) in BODIES.items():
        rgb = channel(pack, index, name, 24)
        mask = channel(pack, index+1, name + "_m", 24 if index == 10 else 8)
        require(rgb.size == mask.size == (640, 480), name)
        rgb.putalpha(gray(mask))
        images[name] = rgb.crop(crop)
        covered = visible(images[name])
        if name.startswith("newyear"):
            fan = rgb.crop(FAN)
            require(images.setdefault("fan", fan).tobytes() == fan.tobytes(), "Fan variants differ")
            covered += visible(fan)
        require(covered == visible(rgb) == count, f"Lost alpha coverage for {name}")
    snow = channel(pack, 2455, "title_f01", 24)
    snow.putalpha(gray(snow).point([0] + [255]*255))
    images["snowflake"] = snow
    return images


def metadata(name, data):
    if name in BODIES:
        index, rect, _, pin = BODIES[name]
        indices = [index, index+1]
    elif name == "fan":
        rect, pin, indices = FAN, FAN_SHA, [1683, 1684, 1685, 1686]
    else:
        rect, pin, indices = (0, 0, 32, 32), SNOW_SHA, [2455]
    w, h = rect[2] - rect[0], rect[3] - rect[1]
    bounds = (1, 1, 31, 31) if name == "snowflake" else (0, 0, w, h)
    with Image.open(BytesIO(data), formats=("PNG",)) as image:
        require(image.mode == "RGBA" and image.size == (w, h) and image.n_frames == 1, name)
        require(image.getchannel("A").getbbox() == bounds and digest(image.tobytes()) == pin, name)
        if name == "snowflake":
            require(all(r == g == b and a == (255 if r+g+b else 0)
                        for r, g, b, a in struct.iter_unpack("4B", image.tobytes())),
                    "Snow must use grayscale RGB and binary alpha")
        count = visible(image)
    leaf = name + ".png"
    return dict(rel_path=PREFIX + leaf, bytes=len(data), sha256=digest(data), encoding="binary",
                allowed_modes=["base"], route_keys=["seasonal/" + leaf], dimensions=[w, h],
                alpha_bounds=bounds, alpha_pixels=count, rgba_sha256=pin, source_rect=rect, indices=indices)


def contract(pin):
    # Exact text edits against the existing dispatch, native menu and lifecycle callbacks.
    return {
        "schema": 1, "host_sha256": HOST_SHA, "manifest_sha256": pin, "new_hooks": 0,
        "clock": {"iat_rva": "0x16B06C", "calls": ["0x099E76", "0x09B6CE"], "refresh_dispatches": 60},
        "queue": "i18n::menuQuad(&handle, box) with NativeTexture** at 0x06C160, caller pops 44 bytes",
        "edits": {
            "source/runtime/hook.cpp": [
                {"after": '#include "runtime_special.h"', "insert": '#include "runtime_seasonal.h"'},
                {"after": "    gameImage = base;", "insert": "    seasonal_menu::initialize(gameImage);"}],
            "source/runtime/expansion/special_host.h": [
                {"after": "void beforeDispatch() noexcept {", "insert": "    seasonal_menu::tick();"},
                {"after": "bool screenChanged(DWORD screen) noexcept {",
                 "insert": "    if (screen != 25) seasonal_menu::leave();"},
                {"after": "void localeChanged() noexcept {", "insert": "    seasonal_menu::releaseTextures();"},
                {"after": "void shutdown() noexcept {", "insert": "    seasonal_menu::shutdown();"}],
            "source/runtime/runtime_locale.h": [
                {"before": "        special::lost();", "insert": "        seasonal_menu::releaseTextures();"}],
            "source/runtime/expansion/render.h": [
                {"after": "    const auto original = host<void(__thiscall*)(void*)>(0x128EA0);",
                 "insert": "\n".join([
                     "    if (!deviceLost && seasonal_menu::active() && teamHudDevice()) {",
                     "        bindDevice();",
                     "        const bool exclusive = (session.nav.viewing && gallery()) || special::movie::owns() ||",
                     "            special::scenario::owns() || quotes::native::owns() || (special::active() && selecting() && !css.form);",
                     "        seasonal_menu::draw(manager, special::active() && skin::menu.right, exclusive, 0);",
                     "    }"])},
                {"after": "void present(IDirect3DDevice9* device) noexcept {",
                 "insert": "    seasonal_menu::drained();"}],
            "source/patch/build_v2_release.py": [
                {"after": "STAGE_PINS = {", "insert": f'    "seasonal_menu_v2": "{pin}",'},
                {"after": "INPUTS = {", "insert": '    "seasonal_menu_v2": (6, {"base"}),'},
                {"replace": '("eboss_v2", "prebattle_v2", "system_voices_v2")',
                 "with": '("eboss_v2", "prebattle_v2", "system_voices_v2", "seasonal_menu_v2")', "count": 2}],
        },
        "notes": [
            "Build with python -B tools/builders/prepare_seasonal_menu.py before release staging.",
            "Only common/base/seasonal/*.png goes into the catalog. No deployment of tests, manifest or contract.",
            "Keep original drawPage and RightColumn logic unchanged. draw measures active and fading rows itself.",
            "Pass 0 for native rows. A separate unknown-height overlay reaching beyond x=432 suppresses drawing.",
            "The right flag applies only to a visible SPECIAL_LIST. Present drains retired nodes without drawing.",
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=DISC, help="Retail ZIP, ISO, directory or MBACPC/00.p")
    parser.add_argument("--verify-only", action="store_true", help="Read back outputs without requiring the disc")
    args = parser.parse_args()
    if not args.verify_only:
        require(args.source is not None and args.source.exists(),
                "Supply --source or MBAACC_MBAC_SOURCE pointing to the retail AC Ver.B archive, directory, or 00.p")
        blobs = {}
        for name, image in extract(read_pack(args.source)).items():
            buf = BytesIO()
            image.save(buf, "PNG", compress_level=9)
            data = buf.getvalue()
            metadata(name, data)
            blobs[name] = data
        for name, data in blobs.items():
            atomic_write(OUTPUT / PREFIX / (name + ".png"), data)
    names = sorted([*BODIES, "fan", "snowflake"])
    require_file_set(OUTPUT, {PREFIX + name + ".png" for name in names},
                     "Unexpected or missing seasonal assets", "common")
    rows = [metadata(name, (OUTPUT / PREFIX / (name + ".png")).read_bytes()) for name in names]
    manifest = encode(dict(schema=2, source="MBACPC/00.p", source_sha256=PACK_SHA, asset_count=len(rows), files=rows))
    manifest_sha = digest(manifest)
    for name, data in [(MANIFEST, manifest), ("integration_contract.json", encode(contract(manifest_sha)))]:
        if not args.verify_only:
            atomic_write(OUTPUT / name, data)
        require((OUTPUT / name).read_bytes() == data, f"Stale {name}")
    for row in rows:
        print(row["rel_path"], row["dimensions"], row["alpha_bounds"], row["alpha_pixels"], row["sha256"])
    print("verified", MANIFEST, manifest_sha)


if __name__ == "__main__":
    main()
