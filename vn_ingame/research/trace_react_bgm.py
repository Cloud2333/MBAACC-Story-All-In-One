"""Replay Re-ACT's original BGM lookup against the local installation files."""

from hashlib import sha256
import json
from pathlib import Path
import re
import struct
import subprocess
import sys

from pefile import PE

from mb2002_catalog import BASE, Pack

sys.path.insert(0, str(BASE / "source/patch"))
from native_x86 import unicorn
from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EIP, UC_X86_REG_ESP


def check_installer(root, executable, supplement):
    lzh = root / "react_iso/react.lzh"
    names = subprocess.check_output(["tar.exe", "-tf", str(lzh)]).decode("cp932").splitlines()
    archives = sorted(name for name in names if name.lower().endswith(".p"))
    media = sorted(name for name in names if re.search(r"\.(mp3|ogg|wav)$", name, re.I))
    verified = {}
    for path in (executable, supplement):
        data = subprocess.check_output(["tar.exe", "-xOf", str(lzh), path.name])
        if data != path.read_bytes():
            raise ValueError(f"Local Re-ACT {path.name} differs from the installer")
        verified[path.name] = sha256(data).hexdigest()
    return {"archives": archives, "loose_audio": media, "matching_files": verified}


def trace(executable, music, loose_roots):
    with PE(executable) as pe:
        image = pe.get_memory_mapped_image()
    machine = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    machine.mem_map(0x400000, 0x1510000)
    machine.mem_write(0x400000, image)
    scratch, stack, stop = 0x2000000, 0x2018000, 0x2019000
    machine.mem_map(scratch, 0x20000)
    records = 0x7C5208

    def put(address, *values):
        machine.mem_write(address, struct.pack(f"<{len(values)}I", *values))

    def read(address, count=1):
        return struct.unpack(f"<{count}I", machine.mem_read(address, count * 4))

    def string(address):
        return bytes(machine.mem_read(address, 256)).split(b"\0", 1)[0].decode("ascii")

    decoder_entries = {}
    for slot, (cursor, pack) in music.items():
        data = bytearray()
        for entry in pack.entries.values():
            decoder_entries.setdefault((slot, entry.size, entry.offset), entry)
            key = entry.name.upper().encode("ascii")
            data.extend(struct.pack("<60s2I", key, entry.offset, entry.size))
        machine.mem_write(cursor, bytes(data))
        put(records + slot * 0x1C, slot + 1, 0, 0, 1, len(pack.entries), 0, cursor)

    events = []

    def boundary(uc, address, size, _):
        sp = uc.reg_read(UC_X86_REG_ESP)
        target = read(sp)[0]
        arg = read(sp + 4, 3)
        answer = pop = 0
        if address == 0x462706:  # sprintf
            request = string(arg[1]) % arg[2]
            uc.mem_write(arg[0], request.encode("ascii") + b"\0")
            events.append({"request": request})
            answer = len(request)
        elif address == scratch:  # GlobalAlloc
            answer, pop = scratch + 0x300, 8
        elif address == scratch + 0x10:  # CharUpperA
            uc.mem_write(arg[0], string(arg[0]).upper().encode("ascii") + b"\0")
            answer, pop = arg[0], 4
        elif address == scratch + 0x20:  # GlobalFree
            pop = 4
        elif address == scratch + 0x30:  # mmioOpenA
            requested = string(arg[0])
            leaf = requested.replace("\\", "/").rsplit("/", 1)[-1]
            present = [str(root / "bgm" / leaf) for root in loose_roots if (root / "bgm" / leaf).is_file()]
            events.append({"loose_open": requested, "local_files": present})
            if present:
                raise ValueError(f"Real WAV needs verification before stubbing the mixer: {present}")
            answer, pop = 0xFFFFFFFF, 12
        elif address == 0x42C350:  # Observe the native lookup without replacing it.
            slot = (arg[0] - records) // 0x1C
            events.append({"archive_slot": slot, "lookup": string(arg[1]),
                           "archive": music[slot][1].path.name if slot in music else None})
            return
        elif address == 0x419020:  # MP3 decoder boundary; actual file handle unavailable in the emulator.
            slot = arg[0] - 1
            archive = music[slot][1]
            found = decoder_entries.get((slot, arg[1], arg[2]))
            if found is None:
                raise ValueError(f"Unexpected MP3 decoder arguments {arg} after {events}")
            events.append({"decoder_input": found.name, "archive": archive.path.name,
                           "offset": found.offset, "bytes": found.size})
            answer, pop = 1, 12
        elif address == 0x419A40:
            answer, pop = 1, 8
        elif address in (0x44FD10, 0x418480, 0x418360, 0x44FF30):
            pass
        else:
            raise AssertionError(hex(address))
        uc.reg_write(UC_X86_REG_EAX, answer)
        uc.reg_write(UC_X86_REG_ESP, sp + 4 + pop)
        uc.reg_write(UC_X86_REG_EIP, target)

    for address, stub in ((0x46E09C, 0), (0x46E280, 0x10), (0x46E0E0, 0x20), (0x46E0A0, 0x30)):
        put(address, scratch + stub)
    for address in (0x462706, 0x44FD10, 0x42C350, 0x418480, 0x418360, 0x419020, 0x419A40, 0x44FF30,
                    scratch, scratch + 0x10, scratch + 0x20, scratch + 0x30):
        machine.hook_add(unicorn.UC_HOOK_CODE, boundary, begin=address, end=address)

    def run(address, *args):
        put(stack, stop, *args)
        machine.reg_write(UC_X86_REG_ESP, stack)
        machine.emu_start(address, stop, count=100000)
        if machine.reg_read(UC_X86_REG_EIP) != stop:
            raise ValueError(f"Re-ACT native call did not return from {address:#x}")

    results = []
    for mode, cues in ((1, (0, 3, 70, 81, 83, 84, 88, 89, 96)), (0, (0, 83))):
        for cue in cues:
            events.clear()
            put(0xA487B4, mode)
            put(0x68F380, 1)  # Let the WAV branch reach the mmioOpenA boundary.
            run(0x44FB90, cue)
            run(0x44FCB0)
            results.append({"mode": "mp3" if mode else "wav", "cue": cue, "events": list(events),
                            "playback_started_at_stub": bool(read(0xA487AC)[0])})
    return results


def main():
    root = Path((BASE / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    base = root / "mb2002_iso/MeltyBlood"
    react = root / "react_ext"
    executable = react / "mbr.exe"
    supplement = BASE / ".build/react-original/10.p"
    installer = check_installer(root, executable, supplement)
    cases = trace(executable, {2: (0x2001000, Pack(supplement)), 4: (0x2003000, Pack(base / "data00.p"))},
                  (react, base))
    result = {(case["mode"], case["cue"]): case for case in cases}
    assert not result["mp3", 0]["playback_started_at_stub"] and not result["wav", 0]["playback_started_at_stub"]
    for cue, archive in ((3, "data00.p"), (70, "10.p"), (81, "data00.p"), (83, "data00.p"),
                         (84, "data00.p"), (88, "data00.p"), (89, "data00.p"), (96, "10.p")):
        case = result["mp3", cue]
        assert case["playback_started_at_stub"]
        assert any(event.get("decoder_input") == f"{cue:02}.MP3" and event["archive"] == archive
                   for event in case["events"])
    path = BASE / ".build/react-bgm-native-trace.json"
    path.write_text(json.dumps({"installer": installer, "native_trace": cases}, indent=2) + "\n",
                    encoding="utf-8")
    print(f"{len(cases)} native BGM lookups traced. Re-ACT 10.p and mbr.exe match the installer.")


if __name__ == "__main__":
    main()
