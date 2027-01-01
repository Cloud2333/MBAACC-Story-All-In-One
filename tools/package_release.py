"""Package one verified v2 revision. The Steam source is always read-only."""
from argparse import ArgumentParser
from pathlib import Path
import shutil
import struct
import sys
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED, ZipInfo

sys.dont_write_bytecode = True
MOD = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(MOD / "source/patch"))
from asset_io import read_unique_json, sha256_bytes
from release_inputs import GAME, STAGE
from release_assembler import verify_master
from catalog import ABI, SCHEMA, ActivePointer, file_hash, require, verify_release_tree

REQUIRED_PROXY_TOKENS = (
    b"v2 catalog active",
    b"Manifest revision mismatch",
    b"grp/menu_atlas_jpn",
    b"grp/menu_atlas_eng",
    b"grp/menu_atlas_zh",
    b"grp/menu_atlas_kor",
    b"grp/menu_atlas_rus",
    b"grp/menu_atlas_fra",
    b"grp/menu_atlas_spa",
)
STORE_EXTENSIONS = (".mp4", ".ogg", ".jpg", ".png")


# --- PE32 proxy verification ---


def check_exports(raw, pe):
    """Follow PE32 RVAs into file-backed sections. Reject extra ordinal exports too."""
    count = struct.unpack_from("<H", raw, pe + 6)[0]
    size = struct.unpack_from("<H", raw, pe + 20)[0]
    opt = pe + 24
    sections = opt + size
    sections_end = sections + count * 40
    require(size >= 104 and 0 < count <= 96 and sections_end <= len(raw)
            and struct.unpack_from("<I", raw, opt + 92)[0], "Invalid PE32 data directories")
    section_rows = [
        (*struct.unpack_from("<4I", raw, pos + 8), struct.unpack_from("<I", raw, pos + 36)[0])
        for pos in range(sections, sections_end, 40)
    ]

    def offset(rva, length, *, code=False):
        for virtual, start, stored, address, characteristics in section_rows:
            delta = rva - start
            if 0 <= delta and delta + length <= min(virtual or stored, stored):
                require(address >= sections_end and address + stored <= len(raw),
                        "Truncated PE section")
                if code:
                    require(characteristics & 0x20000000, "Proxy export is not executable")
                return address + delta
        raise ValueError(f"Unmapped PE export RVA: {rva:#x}")

    directory, length = struct.unpack_from("<II", raw, opt + 96)
    require(directory and length >= 40, "Missing PE export directory")
    functions, names, eat, pointers, ordinals = struct.unpack_from("<5I", raw, offset(directory, length) + 20)
    require(functions == names == 1 and struct.unpack_from("<H", raw, offset(ordinals, 2))[0] == 0,
            "Expected exactly one named export")
    name = struct.unpack_from("<I", raw, offset(pointers, 4))[0]
    expected = b"DirectInput8Create\0"
    pos = offset(name, len(expected))
    require(raw[pos:pos + len(expected)] == expected, "Wrong proxy export name")
    target = struct.unpack_from("<I", raw, offset(eat, 4))[0]
    require(target and not directory <= target < directory + length, "Null or forwarded proxy export")
    offset(target, 1, code=True)


def proxy(path):
    """Check PE32/i386 and the v2 proxy interface without loading executable code."""
    raw = path.read_bytes()
    require(raw[:2] == b"MZ" and len(raw) > 64, "Missing DLL header")
    pe = struct.unpack_from("<I", raw, 60)[0]
    require(64 <= pe <= len(raw) - 26 and raw[pe:pe+6] == b"PE\0\0\x4c\x01" and raw[pe+24:pe+26] == b"\x0b\x01"
            and struct.unpack_from("<H", raw, pe+22)[0] & 0x2000, "Expected x86 PE DLL")
    check_exports(raw, pe)
    require((SCHEMA, ABI) == (2, 1) and all(token in raw for token in REQUIRED_PROXY_TOKENS),
            "Missing v2 catalog or 7-language proxy support")
    return raw


# --- Receipt & player files ---


def check_receipt(root, catalog, dll, *, staged):
    active = ActivePointer.from_dict(read_unique_json(root / "active.json"))
    require(active.rev == catalog.rev and file_hash(root / active.manifest) == active.manifest_sha256,
            "Active manifest changed since verification")
    path = root / "build_receipt.json"
    digest = sha256_bytes(dll)
    if not staged and not path.exists():
        # Player ZIPs deliberately omit the developer receipt.
        path = STAGE / "build_receipt.json"
        require(file_hash(MOD / "bin/dinput8.dll") == digest, "Installed DLL differs from project build")
    require(path.is_file(), f"Missing post-link build receipt: {path}")
    receipt = read_unique_json(path)
    require(receipt == dict(rev=catalog.rev, manifest_sha256=active.manifest_sha256, dll_sha256=digest),
            f"Build receipt does not match the active revision, manifest and DLL: {path}")
    return digest


def player_files(dll):
    third = MOD / "vn_ingame/third_party"
    source = (third / "stb_vorbis.c").read_text("utf-8")
    license_text = source.split("ALTERNATIVE A - MIT License\n", 1)[1].split("---", 1)[0]
    files = {
        "dinput8.dll": dll,
        "MBAACC_CN/licenses/json-LICENSE.txt": (third / "json-LICENSE.txt").read_bytes(),
        "MBAACC_CN/licenses/stb_vorbis-LICENSE.txt": license_text.encode(),
        "MBAACC_CN/玩家说明.txt": (MOD / "tools/玩家说明.txt").read_bytes(),
    }
    require(all(files.values()) and "v2".encode() in files["MBAACC_CN/玩家说明.txt"], "Incomplete player files")
    return files


# --- Archive assembly & readback ---


def output_path(target, root, game, dry_run=False):
    target = Path(target).resolve()
    root = Path(root).resolve()
    game = Path(game).resolve()
    require(target.suffix.lower() == ".zip" and target.name.lower() != "mbaacc_cn_steam_v1.0.zip",
            "Expected a ZIP destination distinct from the protected v1.0 archive")
    require(not target.is_relative_to(root) and not target.is_relative_to(game),
            "Do not package into the source release or Steam")
    require(not target.exists() or target.is_file(), f"Output path is not a file: {target}")
    if not dry_run and target.is_file():
        with ZipFile(target) as previous:
            try:
                previous.getinfo("MBAACC_CN/active.json")
                has_active = True
            except KeyError:
                has_active = False
            if not has_active:
                backup = target.with_name("MBAACC_CN_Steam_v1.0.zip")
                require(backup.is_file() and file_hash(backup) == file_hash(target),
                        "Archive the previous player ZIP as MBAACC_CN_Steam_v1.0.zip first")
    return target


def package(root, game, hook, output, dry_run=False, *, staged=False):
    target = output_path(output, root, game, dry_run)
    catalog = verify_master(root, game)
    dll = proxy(hook)
    digest = check_receipt(root, catalog, dll, staged=staged or root.resolve() == STAGE.resolve())
    extras = player_files(dll)
    prefix = f"releases/{catalog.rev}/"
    paths = ["active.json", prefix + "manifest.json", *(prefix + r.rel_path for r in catalog.files)]
    entries = {**extras, **{"MBAACC_CN/" + path: root / path for path in paths}}
    names = sorted(entries)
    require(len(names) == len({k.casefold() for k in names}) == len(catalog.files) + len(extras) + 2,
            "ZIP collision")
    print(f"rev={catalog.rev} files={len(entries)} stock=11/11 DLL={digest}",
          flush=True)
    if dry_run:
        print("PASS dry-run (no ZIP written)")
        return
    target.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".v2-", dir=target.parent) as tmp:
        pending = Path(tmp) / "pending.zip"
        extracted = Path(tmp) / "check"
        with ZipFile(pending, "w", allowZip64=True) as archive:
            for name in names:
                source = entries[name]
                item = ZipInfo(name)  # fixed DOS timestamp, portable attributes
                item.create_system = 0
                item.external_attr = 0x20
                item.compress_type = ZIP_STORED if name.endswith(STORE_EXTENSIONS) else ZIP_DEFLATED
                with archive.open(item, "w") as dest:
                    if isinstance(source, bytes):
                        dest.write(source)
                    else:
                        with source.open("rb") as stream:
                            shutil.copyfileobj(stream, dest, 1 << 20)
        with ZipFile(pending) as archive:
            require(archive.namelist() == names, "Unexpected ZIP member or order")
            # extractall reads every member to EOF, checking its CRC before SHA-256 readback.
            archive.extractall(extracted)
        check = verify_release_tree(extracted / "MBAACC_CN", catalog.stock_hashes)
        require(check.rev == catalog.rev, "Revision changed while packaging")
        check.require_same_content(catalog)
        require(file_hash(extracted / "MBAACC_CN" / f"releases/{check.rev}/manifest.json")
                == file_hash(root / f"releases/{catalog.rev}/manifest.json"),
                "Extracted manifest.json SHA-256 mismatch")
        for name, data in extras.items():
            require((extracted / name).read_bytes() == data, f"ZIP content mismatch: {name}")
        require((root / "active.json").read_bytes() == (extracted / "MBAACC_CN/active.json").read_bytes()
                and hook.read_bytes() == extras["dinput8.dll"], "Release changed while packaging")
        digest = file_hash(pending)
        pending.replace(target)
    print(f"PASS ZIP CRC, SHA-256 and route readback: {target} ({target.stat().st_size} bytes, {digest})")


# --- CLI ---


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=GAME, help="Steam directory containing MBAA.exe")
    parser.add_argument("--staged", action="store_true", help="Use .build/stage/v2_release and bin/dinput8.dll")
    parser.add_argument("--output", type=Path, default=MOD / "release/MBAACC_CN_Steam.zip")
    parser.add_argument("--dry-run", action="store_true", help="Verify inputs and ZIP inventory without writing")
    args = parser.parse_args()
    game = args.game.resolve()
    root = STAGE if args.staged else game / "MBAACC_CN"
    hook = (MOD / "bin" if args.staged else game) / "dinput8.dll"
    package(root, game, hook, args.output, args.dry_run, staged=args.staged)


if __name__ == "__main__":
    main()
