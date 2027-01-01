"""Audit the local 2002 MB release without exporting any asset payload."""
from collections import Counter
from dataclasses import dataclass
from functools import lru_cache
from hashlib import sha256
from pathlib import Path
import argparse
import json
import re
import struct
import sys

import pefile


BASE = Path(__file__).resolve().parents[2]
COUNT_AND_SIZE_MASK = 0xE3DF59AC
ENTRY_BYTES = 0x44
PAYLOAD_WINDOW = 0x2173
ROUTE_TABLE = 0x6D148
ROUTE_COUNT = 59
COMMAND = re.compile(rb"^[ \t]*([A-Z]{2})(?:[ \t]+(.*))?$")
NUMBERS = re.compile(rb"[+-]?\d+(?:\.\d+)?(?:[ \t,]+[+-]?\d+(?:\.\d+)?)*")
_ARG_SPLIT_RE = re.compile(rb"[ \t,]+")
_MP3_NAME_RE = re.compile(r"\d+\.MP3")
_STAGE_INFO_RE = re.compile(r"BG\d{2}INFO\.TXT")
_EVENT_OPCODES = frozenset({"BT", "BP", "BS", "SE", "BI", "ED", "RT", "NS"})


@dataclass(frozen=True)
class Entry:
    name: str
    offset: int
    size: int

    @property
    def extension(self):
        return Path(self.name).suffix.lower() or "(none)"


class Pack:
    def __init__(self, path):
        self.path = path
        self.entries = {}
        size = path.stat().st_size
        with path.open("rb") as stream:
            flags, count = struct.unpack("<II", stream.read(8))
            count ^= COUNT_AND_SIZE_MASK
            end_index = 8 + count * ENTRY_BYTES
            if flags not in (0, 1) or count == 0 or end_index >= size:
                raise ValueError(f"{path.name}: invalid header")
            self.raw_payload = bool(flags)
            expected_offset = end_index
            for index in range(count):
                record = stream.read(ENTRY_BYTES)
                name = bytes(value ^ ((0x3D + index * column * 3) & 0xFF)
                             for column, value in enumerate(record[:0x3B])).split(b"\0", 1)[0]
                name = name.decode("cp932")
                offset, packed_size = struct.unpack_from("<II", record, 0x3C)
                length = packed_size ^ COUNT_AND_SIZE_MASK
                if (not name or name.upper() in self.entries or length == 0 or
                        offset != expected_offset or offset + length > size):
                    raise ValueError(f"{path.name}:{index}: invalid entry range/name")
                self.entries[name.upper()] = Entry(name, offset, length)
                expected_offset = offset + length
            if expected_offset != size:
                raise ValueError(f"{path.name}: entry ranges do not cover the payload")

    def read(self, entry, limit=None):
        with self.path.open("rb") as stream:
            stream.seek(entry.offset)
            raw = stream.read(entry.size if limit is None else min(limit, entry.size))
        if self.raw_payload:
            return raw
        name = entry.name.upper().encode("cp932")
        head = bytes(value ^ ((name[i % len(name)] + i + 3) & 0xFF)
                     for i, value in enumerate(raw[:PAYLOAD_WINDOW]))
        return head + raw[PAYLOAD_WINDOW:]


def decode_llif(data):
    """Decompress an MB2002 EX3 LLIF byte-pair-encoded payload."""
    if not data.startswith(b"LLIF"):
        raise ValueError("EX3 LLIF signature mismatch")
    if len(data) < 0x44:
        raise ValueError("Truncated LLIF header")
    size, = struct.unpack_from("<I", data, 0x40)
    cursor = 0x44
    if not size:
        if len(data) < 0x48:
            raise ValueError("Truncated LLIF header")
        size, = struct.unpack_from("<I", data, cursor)
        cursor += 4
    output = bytearray()
    while len(output) < size:
        left = list(range(256))
        right = [0] * 256
        index = 0
        while index < 256:
            if cursor >= len(data):
                raise ValueError("Truncated LLIF dictionary")
            count = data[cursor]
            cursor += 1
            if count > 127:
                index += count - 127
                count = 0
            for _ in range(count + 1):
                if index >= 256:
                    break
                if cursor >= len(data):
                    raise ValueError("Truncated LLIF dictionary")
                left[index] = data[cursor]
                cursor += 1
                if left[index] != index:
                    if cursor >= len(data):
                        raise ValueError("Truncated LLIF dictionary")
                    right[index] = data[cursor]
                    cursor += 1
                index += 1
        if cursor + 2 > len(data):
            raise ValueError("Truncated LLIF block length")
        length, = struct.unpack_from(">H", data, cursor)
        cursor += 2
        end = cursor + length
        if not length or end > len(data):
            raise ValueError("LLIF compressed block outside entry")
        active = set()

        @lru_cache(maxsize=256)
        def expand(symbol):
            if left[symbol] == symbol:
                return bytes((symbol,))
            if symbol in active:
                raise ValueError("LLIF dictionary cycle")
            active.add(symbol)
            value = expand(left[symbol]) + expand(right[symbol])
            active.remove(symbol)
            if len(value) > size:
                raise ValueError("LLIF expansion exceeds declared size")
            return value

        encoded = data[cursor:end]
        symbols = {symbol: expand(symbol) for symbol in set(encoded)}
        output.extend(b"".join(map(symbols.__getitem__, encoded)))
        if len(output) > size:
            raise ValueError("LLIF output exceeds declared size")
        cursor = end
    return bytes(output)


def iso_files(image):
    """Walk the ISO9660 primary volume and keep source offsets for digest checks."""
    sector = 2048
    with image.open("rb") as stream:
        stream.seek(16 * sector)
        descriptor = stream.read(sector)
        if not descriptor.startswith(b"\x01CD001\x01"):
            raise ValueError("ISO9660 primary volume signature mismatch")

        def walk(record, parent=""):
            lba, size = struct.unpack_from("<I4xI", record, 2)
            stream.seek(lba * sector)
            children = stream.read(size)
            index = 0
            while index < len(children):
                length = children[index]
                if not length:
                    index = (index // sector + 1) * sector
                    continue
                item = children[index:index + length]
                index += length
                name = item[33:33 + item[32]]
                if name in (b"\0", b"\1"):
                    continue
                path = parent + name.decode("ascii", "backslashreplace").split(";")[0]
                if item[25] & 2:
                    yield from walk(item, path + "/")
                else:
                    child_lba, child_size = struct.unpack_from("<I4xI", item, 2)
                    yield path, (child_lba * sector, child_size)

        return dict(walk(descriptor[156:156 + descriptor[156]]))


def digest(path, start, size):
    result = sha256()
    with path.open("rb") as stream:
        stream.seek(start)
        while size:
            block = stream.read(min(size, 1 << 20))
            if not block:
                raise ValueError(f"{path}: shortened file")
            result.update(block)
            size -= len(block)
    return result.hexdigest()


def route_target(value, names):
    if value < len(names):
        return {"kind": "chapter", "index": value, "chapter": names[value]}
    return {"kind": "native_marker", "raw": f"0x{value:08X}"}


def script_metadata(pack, entry, has_music, stages):
    raw = pack.read(entry)
    raw.decode("cp932", errors="strict")
    commands = Counter()
    events = []
    for number, line in enumerate(raw.splitlines(), 1):
        line = line.split(b"//", 1)[0].rstrip()
        command = COMMAND.fullmatch(line)
        if not command:
            continue
        opcode = command.group(1).decode("ascii")
        commands[opcode] += 1
        arg = command.group(2) or b""
        if opcode not in _EVENT_OPCODES:
            continue
        row = {"line": number, "opcode": opcode}
        if NUMBERS.fullmatch(arg):
            tokens = _ARG_SPLIT_RE.split(arg)
            row["args"] = [float(token) if b"." in token else int(token) for token in tokens]
        if opcode == "BT":
            player, cpu, stage, music = row["args"]
            row.update(player_actor=None if player == 255 else player,
                       keep_current_player_actor=player == 255, cpu_actor=cpu, stage_id=stage,
                       stage_info_entry=stages.get(stage), bgm_id=music,
                       bgm_mp3_entry=has_music.get(music))
        if opcode == "BP" and row.get("args"):
            music = row["args"][0]
            row.update(bgm_id=music, bgm_mp3_entry=has_music.get(music))
        if opcode == "SE" and row.get("args"):
            name = f"S{row['args'][0]:02d}.WAV"
            row["sound_entry"] = name if name in pack.entries else None
        events.append(row)
    return {"commands": dict(sorted(commands.items())), "events": events}


def audit(root):
    disc = root / "mb2002_iso" / "MELTY_BLOOD.ISO"
    exe = root / "MELTYB~1_MB.EXE"
    data_dir = root / "mb2002_iso" / "MeltyBlood"
    disc_entries = iso_files(disc)
    packs = [Pack(data_dir / f"data{i:02}.p") for i in range(4)]

    inputs = []
    for path, inner in [(exe, "MB.EXE"), *((pack.path, pack.path.name.upper()) for pack in packs)]:
        inner_path = f"MELTYB~1/{inner}"
        offset, iso_size = disc_entries[inner_path]
        size = path.stat().st_size
        checksum = digest(path, 0, size)
        if iso_size != size or digest(disc, offset, iso_size) != checksum:
            raise ValueError(f"{path.name} differs from the ISO")
        inputs.append({"file": path.name, "bytes": size, "sha256": checksum,
                       "iso_path": inner_path, "iso_offset": offset})

    track_files = {int(name[:-4]): name for name in packs[0].entries if _MP3_NAME_RE.fullmatch(name)}
    for name in track_files.values():
        header = packs[0].read(packs[0].entries[name], 3)
        if not (header.startswith(b"ID3") or len(header) >= 2 and header[0] == 0xFF and header[1] & 0xE0 == 0xE0):
            raise ValueError(f"{name}: MPEG header mismatch")
    stages = {int(name[2:4]): name for name in packs[1].entries if _STAGE_INFO_RE.fullmatch(name)}
    for pack in packs[1:]:
        for entry in pack.entries.values():
            if entry.extension == ".wav":
                header = pack.read(entry, 12)
                if header[:4] != b"RIFF" or header[8:] != b"WAVE":
                    raise ValueError(f"{pack.path.name}:{entry.name}: WAVE header mismatch")

    with pefile.PE(str(exe)) as pe:
        if pe.FILE_HEADER.Machine != 0x14C:
            raise ValueError("Unexpected machine type")
        table = pe.get_data(ROUTE_TABLE, ROUTE_COUNT * 0x20)
    records = list(struct.iter_unpack("<16s4I", table))
    names = [record[0].split(b"\0", 1)[0].decode("ascii") for record in records]
    expected = {name + ".TXT" for name in names}
    actual = {name for name, entry in packs[2].entries.items() if entry.extension == ".txt"}
    if len(expected) != ROUTE_COUNT or actual != expected:
        raise ValueError(f"Route table/script set mismatch: {expected ^ actual}")
    chapters = []
    for index, (_, win, loss, gate, gate_target) in enumerate(records):
        name = names[index]
        item = {"index": index, "chapter": name, "script_entry": name + ".TXT",
                "success_or_advance": route_target(win, names),
                "failure_or_alternate": route_target(loss, names),
                "success_condition_override": {"kind": gate, "destination": route_target(gate_target, names)}
                if gate else None}
        item.update(script_metadata(packs[2], packs[2].entries[item["script_entry"]], track_files, stages))
        chapters.append(item)
    inventory = []
    for pack in packs:
        counts = Counter(entry.extension for entry in pack.entries.values())
        inventory.append({"pack": pack.path.name, "raw_payload": pack.raw_payload,
                          "count": len(pack.entries), "by_extension": dict(sorted(counts.items())),
                          "entries": [vars(entry) for entry in pack.entries.values()]})
    return {
        "inputs": inputs, "packs": inventory, "route_table_rva": hex(ROUTE_TABLE), "chapters": chapters,
        "numbered_mp3": track_files, "stage_info": stages,
        "iso_loose_bgm_config_found": any(path.upper().endswith("/BGM.TXT") for path in disc_entries),
    }


def simulate_results(root, chapters):
    """Execute the original result comparison and route-target function in x86 emulation."""
    sys.path.insert(0, str(BASE / "source/patch"))
    from native_x86 import unicorn
    from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EBX, UC_X86_REG_EIP, UC_X86_REG_ESP

    with pefile.PE(str(root / "MELTYB~1_MB.EXE")) as pe:
        image = pe.get_memory_mapped_image()
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(0x400000, 0x1510000)
    cpu.mem_write(0x400000, image)
    flags = (0x18F8C3A, 0x18F8C38, 0x18F8C36, 0x18F8C34, 0x18F8C32, 0x18F8C2F, 0x18F8C2D)

    def target_value(target):
        return target["index"] if target["kind"] == "chapter" else int(target["raw"], 16)

    cases = 0
    for chapter in chapters:
        index = chapter["index"]
        advance = target_value(chapter["success_or_advance"])
        alternate = target_value(chapter["failure_or_alternate"])
        override = chapter["success_condition_override"]
        cpu.mem_write(0x18FEC3C, struct.pack("<I", index))
        for enabled in (False, True):
            for flag in flags:
                cpu.mem_write(flag, bytes([int(enabled)]))
            for player in (0, 1):
                for winner in (0, 1):
                    cpu.mem_write(0x189553C, bytes([player]))
                    cpu.mem_write(0x1895A3E, bytes([winner]))
                    cpu.reg_write(UC_X86_REG_EBX, 0)
                    cpu.reg_write(UC_X86_REG_ESP, 0x150FFF0)
                    end = 0x43A18E
                    cpu.emu_start(0x43A175, end, count=180)
                    if player == winner:
                        expected = target_value(override["destination"]) if enabled and override else (
                            alternate if advance == 0xF0 else advance)
                    else:
                        expected = 0xF000 if advance == 0xF0 else alternate
                    actual = cpu.reg_read(UC_X86_REG_EAX)
                    if cpu.reg_read(UC_X86_REG_EIP) != end or actual != expected:
                        raise ValueError(f"{chapter['chapter']}: side {player}/{winner}, "
                                         f"conditions {enabled}, got {actual:#x}, expected {expected:#x}")
                    cases += 1
    return cases


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path)
    parser.add_argument("--out", type=Path, default=Path(__file__).with_name("mb2002_catalog.json"))
    parser.add_argument("--simulate-results", action="store_true")
    args = parser.parse_args()
    root = args.source_root or Path((BASE / ".build" / "original-path.txt").read_text(encoding="utf-8-sig").strip())
    result = audit(root)
    chapters = result["chapters"]
    if args.simulate_results:
        result["native_result_simulations"] = simulate_results(root, chapters)
        print(f"{result['native_result_simulations']} native route selections match for both player sides.")
    args.out.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    battle_count = sum(sum(event["opcode"] == "BT" for event in row["events"]) for row in chapters)
    print(f"{sum(pack['count'] for pack in result['packs'])} indexed entries; "
          f"{len(chapters)} matching chapters; {battle_count} battle events.")


if __name__ == "__main__":
    main()
