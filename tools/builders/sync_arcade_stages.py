"""Check donor arcade stage mappings and prepare edition-specific local assets."""

import argparse
from collections import Counter
from collections.abc import Mapping
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import struct
import sys
from tempfile import TemporaryDirectory

from PIL import Image, ImageOps
import pefile

MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "source/patch"))
from build_v2_release import GAME
ROOT = Path.cwd() if (Path.cwd() / "MBAA.exe").is_file() else GAME
from arcade_stages import MBAC_DEFAULT_STAGES, MBAC_STAGE_FILES, VARIANT_STAGES, battle_stage, fit_bg07_fog
from filepac import FilePac
from asset_io import read_json
import legacy_stories as legacy

SOURCE_ROW = re.compile(r"(?m)^[ \t]*(\d+)[ \t]*,[ \t]*(\d+)[ \t]*,")
ROUTE_ROW = re.compile(rb"(?m)^([ \t]*\d+[ \t]*,[ \t]*)(\d+)(?=[ \t]*,)")


def installed_route(raw, expected, name):
    rows = iter(expected)

    def replace(match):
        actor, stage = next(rows)
        if int(match[1].split(b",")[0]) != actor:
            raise ValueError(f"{name}: actor differs from donor route")
        return match[1] + f"{stage:02}".encode()

    if len(ROUTE_ROW.findall(raw)) != len(expected):
        raise ValueError(f"{name}: route row count differs from donor")
    return ROUTE_ROW.sub(replace, raw)


def donor_data(pack, name, decrypt, limit):
    archive, entries = pack
    offset, size = entries[name]
    return decrypt(archive[offset:offset + size], name, limit)


def check_native_tables(root):
    with pefile.PE(str(root / "MBACPC_mbacPC.exe")) as ac:
        records = struct.iter_unpack("<II", ac.get_data(0x91050, len(MBAC_STAGE_FILES) * 8))
        assert tuple(file_id for file_id, _ in records) == MBAC_STAGE_FILES
        defaults = struct.unpack("<28I", ac.get_data(0x92EE0, 28 * 4))
        assert all(defaults[24 if actor == 28 else actor] == stage
                   for actor, stage in MBAC_DEFAULT_STAGES.items())
        assert ac.get_data(0x38AB, 7) == b"\x8b\x2c\xc5\x50\x10\x49\x00"
    with pefile.PE(str(root / "react_ext/mbr.exe")) as react:
        assert react.get_data(0x1144, 7) == b"\x8b\x84\x24\x0c\x01\x00\x00"


def bglist_datafiles(path=None):
    raw = (path or (MOD / "extra/bg/bglist.ini")).read_bytes()
    datafiles = {}
    current = None
    for line in raw.splitlines():
        body = line.split(b"//", 1)[0].strip()
        if not body:
            continue
        section = re.fullmatch(rb"\[Bg_(\d+)\]", body)
        if section:
            current = int(section[1])
        elif current is not None and b"=" in body:
            key, value = body.split(b"=", 1)
            if key.strip() == b"DataFile":
                datafiles[current] = value.strip().decode("ascii")
    return datafiles


def check_aacc_stage_loader(stage_ids):
    from native_x86 import unicorn
    from unicorn.x86_const import UC_X86_REG_ECX, UC_X86_REG_ESP

    if isinstance(stage_ids, Mapping):
        items = sorted(stage_ids.items())
    else:
        bglist = MOD / "extra/bg/bglist.ini"
        datafiles = bglist_datafiles(bglist) if bglist.is_file() else {}
        items = [(stage, datafiles.get(stage, f"bg{stage:02}")) for stage in sorted(stage_ids)]

    with pefile.PE(str(ROOT / "MBAA.exe")) as host:
        image = host.get_memory_mapped_image()
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(0x400000, 0xF40000)
    cpu.mem_write(0x400000, image)
    cpu.mem_map(0x1600000, 0x4000)
    stage_info, stack = 0x1601000, 0x1603000

    # Stop just before native sprintf. Its argument is the selected stage's DataFile.
    for stage, datafile in items:
        text = datafile.encode("ascii") + b"\0"
        assert len(text) <= 32, (stage, datafile)
        cpu.mem_write(stage_info, b"\0" * 32)
        cpu.mem_write(stage_info, text)
        cpu.mem_write(0x7B6230 + stage * 4, struct.pack("<I", stage_info))
        cpu.reg_write(UC_X86_REG_ECX, stage)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.emu_start(0x5077D0, 0x507824, count=50)
        sp = cpu.reg_read(UC_X86_REG_ESP)
        args = struct.unpack("<5I", cpu.mem_read(sp, 5 * 4))
        assert args[1] == 0x58AD64 and args[2] == 0x5B4DF4 and args[3] == 0x581D6C and args[4] == stage_info, (stage, datafile)
        actual = bytes(cpu.mem_read(args[4], len(text)))
        assert actual == text, (stage, actual, text)
        fmt = bytes(cpu.mem_read(args[1], 16)).split(b"\0", 1)[0]
        base_dir = bytes(cpu.mem_read(args[2], 16)).split(b"\0", 1)[0]
        sep = bytes(cpu.mem_read(args[3], 8)).split(b"\0", 1)[0]
        assert fmt % (base_dir, sep, actual[:-1]) == f".\\Bg\\{datafile}.dat".encode("ascii"), (stage, datafile)


def inspect_and_prepare(source, output):
    sys.path.insert(0, str(source.parent))
    import port_edition_ui as import_original

    check_native_tables(source)
    templates = read_json(legacy.TEMPLATES_PATH)
    aacc_bg = FilePac(ROOT / "0000.p")
    aacc_ui = FilePac(ROOT / "0003.p")
    localized_ui = FilePac(MOD / read_json(MOD / "coverage.json")["pack_directory"] / "0003.p")
    stages = (MOD / "extra/bg/bglist.ini").read_bytes()
    stage_slots = set(map(int, re.findall(rb"(?m)^\[Bg_(\d+)\]", stages)))
    aacc_bgm = FilePac(ROOT / "0001.p")
    battle = MOD / "extra/story/battle"
    copied_files = []
    route_edits = []
    report = {}

    def write(relative, data):
        target = output / relative
        if not target.is_file() or target.read_bytes() != data:
            target.parent.mkdir(parents=True, exist_ok=True)
            pending = target.with_suffix(target.suffix + ".tmp")
            pending.write_bytes(data)
            pending.replace(target)
        copied_files.append(relative.as_posix())

    for edition in ("mbac", "react"):
        ac = edition == "mbac"
        if ac:
            reader = import_original.read_mbac_pk
            pack = reader(source / "mbac_iso/MBACPC/05.p")
            raw_lights = donor_data(pack, "BG28LIGHT.TXT", import_original.decrypt_payload, 0x7B9)
            donor_scripts = reader(source / "mbac_iso/MBACPC/01.p")
        else:
            reader = import_original.read_react_pk
            pack = reader(source / "react_ext/02.p")
            donor_scripts = reader(source / "react_ext/05.p")
        limit = 0x7B9 if ac else 0x2173
        edition_counts = Counter()
        used = set()
        files = []
        for name, script in sorted(templates[edition].items()):
            if "_TABLE." not in name:
                continue
            original = donor_data(donor_scripts, name, import_original.decrypt_payload, limit)
            native_rows = SOURCE_ROW.findall(import_original.decode_llif(original).decode("cp932"))
            if native_rows != SOURCE_ROW.findall(script):
                raise ValueError(f"{name}: template route rows differ from the donor archive")
            stem = name.split("_TABLE.")[0]
            if ac:
                names = [stem.lower() + "_table.txt"]
                if stem == "XNECHAOS":
                    names.append("nechaosex_table.txt")
            else:
                if stem not in legacy.REACT_CHARS:
                    continue
                names = [legacy.REACT_CHARS[stem][0] + "_table.txt"]
                if stem == "ARC":
                    names.append("common_table.txt")
            expected = []
            for cid, stage in native_rows:
                cid, stage = int(cid), int(stage)
                destination = battle_stage(edition, cid, stage)
                logical = (stage or MBAC_DEFAULT_STAGES[cid]) if ac else stage
                edition_counts[(logical, destination)] += 1
                used.add(destination)
                if destination not in stage_slots:
                    raise ValueError(f"{name}: no AACC configuration for stage {destination}")
                expected.append(((legacy.MBAC_TABLE_CID_MAP if ac else legacy.REACT_TABLE_CID_MAP)
                                 .get(cid, cid), destination))
            for leaf in names:
                table = battle / edition / leaf
                before = table.read_bytes()
                after = installed_route(before, expected, table)
                files.append(leaf)
                if before != after:
                    route_edits.append((table, after))
                    write(Path(edition, "story", "battle", edition, leaf), after)

        world_ids = set(used)
        # Intro GB uses the image/landscape number directly in the donor.
        world_ids.update(int(value) for script in templates[edition].values()
                         for value in re.findall(r"(?m)^[ \t]*GB[ \t]+(\d+)", script))
        assets = []
        for stage in sorted(world_ids):
            name = f"BG{stage:02}.DAT"
            key = f"bg/{name.lower()}"
            data = donor_data(pack, name, import_original.decrypt_payload, limit)
            assert data[:16].rstrip(b"\0") == b"bgmake"
            ver, pat_off, pat_sz, cg_off, cg_sz = struct.unpack_from("<5I", data, 16)
            assert (ver == 1 and pat_off >= 64 and pat_off + pat_sz <= cg_off
                    and cg_off + cg_sz <= len(data) and cg_off + 11 <= len(data)), name
            if edition == "react" and stage == 7:
                data = fit_bg07_fog(data)
            loose = MOD / "extra" / key
            current = loose.read_bytes() if loose.is_file() else aacc_bg.read(key)
            different = current != data
            if different:
                write(Path(edition, key), data)
            assets.append({"datafile": name, "placement": "edition" if different else "host",
                           "sha256": sha256(data).hexdigest()})
        report[edition] = {
            "tables": files, "rows": sum(edition_counts.values()),
            "routes": [{"logical": logical, "aacc_slot": dest, "uses": uses}
                       for (logical, dest), uses in sorted(edition_counts.items())],
            "background_data": assets,
        }

    from textures import STAGES
    stage_ids = {row["aacc_slot"] for edition in report.values() for row in edition["routes"]}
    check_aacc_stage_loader(stage_ids | set(VARIANT_STAGES))
    ui_paths = (
        "grp/nextstage_aa/info_bg/map_infobg{:02}.dds",
        "grp/nextstage_aa/bg_name/map_bg00{:02}.dds",
        "grp/nextstage_aa/bg_name/map_bg01{:02}.dds",
        "grp/nextstage_aa/bg_name/map_bg02{:02}.png",
        "grp/bgselect/stsel_jp/chr_stsel_jp{:02}.dds",
        "grp/bgselect/stsel_en/chr_stsel_en{:02}.dds",
        "grp/bgselect/stsel_view/chr_stsel_view{:02}.dds",
    )
    for stage in stage_ids:
        for path_format in ui_paths:
            path = path_format.format(stage)
            if path not in localized_ui.entries and not (MOD / "extra" / path).is_file():
                raise ValueError(f"Missing AACC stage UI asset: {path}")
        for title_format in (ui_paths[1], ui_paths[4]):
            path = title_format.format(stage)
            if path in aacc_ui.entries and localized_ui.read(path) == aacc_ui.read(path):
                raise ValueError(f"Missing localized AACC stage name: {path}")

    # AC's logical 26 is the older presentation of Modernism Street, slot 28.
    # Read the original card, resize to the existing host layouts, and preserve
    # the AACC scene's localized name textures.
    ui = import_original.read_mbac_pk(source / "mbac_iso/MBACPC/00.p")
    raw = donor_data(ui, "MAP_INFO26.EX3", import_original.decrypt_payload, 0x7B9)
    preview = Image.open(BytesIO(import_original.decode_llif(raw))).convert("RGBA")
    assert preview.size == (256, 128)
    next_stage = "grp/nextstage_aa/info_bg/map_infobg28.dds"
    stage_select = "grp/bgselect/stsel_view/chr_stsel_view28.dds"
    for path, image in ((next_stage, preview),
                        (stage_select, ImageOps.fit(preview.crop((0, 0, 226, 128)), (256, 96),
                                                      Image.Resampling.LANCZOS))):
        assert image.size == import_original.open_dds_bytes(aacc_ui.read(path)).size
        buffer = BytesIO()
        image.save(buffer, format="DDS")
        assert Image.open(BytesIO(buffer.getvalue())).size == image.size
        write(Path("mbac", path), buffer.getvalue())

    light_rows = [line.partition(b"//")[0].strip() for line in raw_lights.splitlines()]
    count, *lights = [line for line in light_rows if line]
    assert int(count) == len(lights)
    info = ["[Data]", f"LightNum = {len(lights)}"]
    for index, light in enumerate(lights):
        position, power = map(int, light.split(b","))
        info.extend((f"Light{index:02}Pos = {position}", f"Light{index:02}Power = {power}"))
    write(Path("mbac/bg/bg28info.txt"), ("\r\n".join(info) + "\r\n").encode("ascii"))

    # Keep this stage's own recording and loop while matching stock stage 28 loudness.
    from calibrate_arcade_audio import level
    from story_audio import loudness, read
    ac_music = import_original.read_mbac_pk(source / "MBACPC_10.p")
    offset, size = ac_music[1]["28.OGG"]
    track = ac_music[0][offset:offset + size]
    reference = loudness(*read(aacc_bgm.read("bgm/bgmme28.ogg")))
    with TemporaryDirectory() as temporary:
        original = Path(temporary, "28.ogg")
        adjusted = Path(temporary, "adjusted.ogg")
        original.write_bytes(track)
        _, _, actual, _ = level((original, adjusted, reference))
        assert actual is not None and abs(actual - reference) < 1.0
        track = adjusted.read_bytes() if adjusted.is_file() else track
    write(Path("mbac/bgm/bgmme28.ogg"), track)
    report["mbac"]["slot_28_loudness"] = {"stock_lufs": reference, "prepared_lufs": actual}
    report["ui"] = [{"aacc_slot": stage, "zh": STAGES[stage], "checked_files": len(ui_paths)}
                    for stage in sorted(stage_ids)]
    report["loose_assets"] = sorted(copied_files)
    return report, route_edits


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    original = Path((MOD / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    report, route_edits = inspect_and_prepare(original, args.output)
    (args.output / "stage_audit.json").write_text(
        json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"AC {report['mbac']['rows']} rows, Re-ACT {report['react']['rows']} rows. "
          f"Prepared {len(route_edits)} corrected route tables and {len(report['loose_assets'])} files.")


if __name__ == "__main__":
    main()
