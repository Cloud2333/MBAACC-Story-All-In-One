"""Audit native presentation control flow without exporting dialogue or images."""
from collections import Counter
from pathlib import Path
import argparse
import json
import struct
import sys

import pefile

from mb2002_catalog import BASE, Pack, iso_files


WINDOWS = 0x18FD2F8
WINDOW_STRIDE = 0x13C
SCRIPT_CURSOR = 0x18FEC40
ACTIVE_WINDOW = 0x18FC690
GRAPHIC_OPS = {"GW", "GF", "GC", "FI", "FC", "FS", "GB", "EF", "WI", "WS"}
MESSAGE_OPS = {"MD", "MP", "MS"}


def audit_scripts(data):
    chapters = {}
    portrait_use = Counter()
    backgrounds = Counter()
    totals = Counter()
    absent_backgrounds = []
    separators = []
    for chapter, entry in sorted(data.entries.items()):
        if entry.extension != ".txt":
            continue
        lines = data.read(entry).decode("cp932").splitlines()
        events = []
        banks = {}
        line = 0
        while line < len(lines):
            source_line = lines[line]
            line += 1
            command, _, parameters = source_line.partition("//")[0].strip().partition(" ")
            if command not in GRAPHIC_OPS | MESSAGE_OPS:
                continue
            args = [int(value) for value in parameters.split()]
            event = {"line": line, "op": command, "args": args}
            events.append(event)
            totals[command] += 1
            if "\u3000" in parameters:
                separators.append({
                    "chapter": chapter, "line": line, "op": command,
                    "source_separator": "U+3000",
                    "ascii_scan_args": [int(value) for value in parameters.split("\u3000", 1)[0].split()],
                })
            if command in MESSAGE_OPS:
                # Decode first so a CP932 trailing byte 0x5C cannot end a message.
                rows = []
                while line < len(lines):
                    body = lines[line]
                    line += 1
                    content, end, _ = body.partition("\\")
                    rows.append(len(content))
                    if end:
                        break
                else:
                    raise ValueError(f"{chapter}:{event['line']}: missing message end")
                event.update(last_line=line, row_characters=rows)
            elif command == "GF":
                slot, bank = args
                banks[slot] = bank
            elif command == "FC":
                window, slot, expression = args[:3]
                bank = banks[slot]
                page, tile = divmod(expression, 12)
                sheet = f"FACE{bank:02}_{page:02}.EX3"
                mask = f"FACE{bank:02}_{page:02}_M.EX3"
                if sheet not in data.entries or mask not in data.entries:
                    raise ValueError(f"{chapter}:{line}: missing {sheet} or {mask}")
                portrait_use[bank, expression] += 1
                event.update(window=window, bank=bank, sheet=sheet, mask=mask,
                             tile_column=tile % 4, tile_row=tile // 4)
            elif command == "GB":
                background = args[0]
                name = f"BG{background:02}.EX3"
                backgrounds[background] += 1
                found = name in data.entries
                event.update(resource=name, present_in_story_pack=found)
                if not found:
                    absent_backgrounds.append({"chapter": chapter, "line": line, "resource": name})
        chapters[chapter] = events
    return {
        "chapters": chapters,
        "control_counts": dict(sorted(totals.items())),
        "portrait_expressions": [
            {"bank": bank, "expression": expression, "uses": uses}
            for (bank, expression), uses in sorted(portrait_use.items())
        ],
        "backgrounds": [
            {"id": background, "uses": uses} for background, uses in sorted(backgrounds.items())
        ],
        "missing_story_backgrounds": absent_backgrounds,
        "non_ascii_parameter_separators": separators,
    }


def simulate(exe):
    sys.path.insert(0, str(BASE / "source/patch"))
    from native_x86 import unicorn
    from unicorn.x86_const import (
        UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_EDX, UC_X86_REG_EIP, UC_X86_REG_ESP
    )

    with pefile.PE(str(exe)) as pe:
        base = pe.OPTIONAL_HEADER.ImageBase
        image = pe.get_memory_mapped_image()
        glyph_metrics = struct.unpack("<4I", pe.get_data(0x6D8AC, 16))
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(base, 0x1510000)
    cpu.mem_write(base, image)
    scratch = 0x1605000
    stack = 0x1608000
    calls = []

    def u32(address):
        return struct.unpack("<I", cpu.mem_read(address, 4))[0]

    def write(address, value):
        cpu.mem_write(address, struct.pack("<I", value & 0xFFFFFFFF))

    def cstring(address):
        return bytes(cpu.mem_read(address, 128)).split(b"\0", 1)[0]

    def call_boundary(machine, address, size, _):
        sp = machine.reg_read(UC_X86_REG_ESP)
        args = [u32(sp + 4 + 4 * index) for index in range(11)]
        if address == 0x443D70:  # DirectDraw/font work.
            calls.append(("text", args[:10]))
            answer = 1
        elif address in (0x42E9A0, 0x42EA20):  # File and texture I/O.
            path = cstring(args[1]).decode("ascii")
            calls.append(("texture", args[0], path))
            answer = int(not path.endswith("\\bg40.bmp"))
        elif address == 0x4306E0:
            calls.append(("draw", args))
            answer = 1
        else:  # Surface allocation, clear, and copying the prior background for transitions.
            assert address in (0x405FE0, 0x40B290, 0x42C6A0)
            answer = 1
        machine.reg_write(UC_X86_REG_EAX, answer)
        machine.reg_write(UC_X86_REG_ESP, sp + 4)
        machine.reg_write(UC_X86_REG_EIP, u32(sp))

    for address in (0x443D70, 0x42E9A0, 0x42EA20, 0x405FE0, 0x40B290, 0x42C6A0, 0x4306E0):
        cpu.hook_add(unicorn.UC_HOOK_CODE, call_boundary, begin=address, end=address)

    def run(start, stop, statement=b"", fields=()):
        cpu.mem_write(stack, bytes(0x200))
        cpu.mem_write(scratch, statement + bytes(0x100))
        write(SCRIPT_CURSOR, scratch)
        for offset, value in fields:
            write(stack + offset, value)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.reg_write(UC_X86_REG_EBP, 0)
        cpu.reg_write(UC_X86_REG_EDX, scratch)
        cpu.emu_start(start, stop, count=6000)
        assert cpu.reg_read(UC_X86_REG_EIP) == stop, hex(start)

    # Native text-window state and independent visibility.
    geometry = [(64, 24, 28), (156, 32, 23), (156, 336, 23)]
    for slot, expected in enumerate(geometry):
        command = "WI %d %d %d %d\r\n" % (slot, *expected)
        run(0x444FFC, 0x445084, command.encode("ascii"))
        region = WINDOWS + WINDOW_STRIDE * slot
        assert tuple(u32(region + offset) for offset in (4, 8, 12)) == expected
    window = WINDOWS + WINDOW_STRIDE * 2
    run(0x444CB8, 0x445084, b"FI 2 24 296\r\n")
    assert (u32(window + 0x124), u32(window + 0x128)) == (24, 296)
    run(0x445AA4, 0x4450CF, b"WS 2 0\r\n")
    assert u32(window) == 0 and u32(WINDOWS + WINDOW_STRIDE) == 1
    run(0x445AA4, 0x4450CF, b"WS 2 1\r\n")
    assert u32(window) == 1
    run(0x445131, 0x4451B3)
    panel_rectangles = [call[1][1:5] for call in calls[-2:]]
    assert panel_rectangles == [[64, 22, 512, 128], [64, 320, 512, 128]]

    # The second CP932 byte of U+8868 is 0x5C, followed by a real CRLF.
    body = b"AB\x95\x5cC\r\nD\\\r\nEND\r\n"
    message_results = []
    for command, start, append in ((b"MD", 0x445861, 0), (b"MP", 0x4458F8, 1)):
        write(window + 0x30, 13)
        header = command + b" 2 1\r\n"
        run(start, 0x4450CF, header + body)
        call, args = calls[-1]
        assert call == "text" and args[3] == scratch + len(header)
        assert args[7] == window and args[6] == append
        assert u32(window + 0x30) == (13 if append else 0)
        assert u32(window + 0x18) == 2 and u32(window + 0x134) == 1
        assert u32(SCRIPT_CURSOR) == scratch + len(header) + body.index(b"END")
        message_results.append({"op": command.decode("ascii"), "append": bool(append), "rows": 2})

    # Check chapter-local face-bank binding, and changing pages only when needed.
    run(0x444D97, 0x445084, b"GF 0 7\r\n")
    assert calls[-1] == ("texture", 0x6B8, ".\\story\\face\\face07_00.bmp")
    run(0x4452C8, 0x4450CF, b"FC 2 0 15\r\n")
    assert calls[-1] == ("texture", 0x6B8, ".\\story\\face\\face07_01.bmp")
    assert u32(window + 0x130) == 3
    before = len(calls)
    run(0x4452C8, 0x4450CF, b"FC 2 0 16\r\n")
    assert len(calls) == before and u32(window + 0x130) == 4
    run(0x445517, 0x4450CF, b"FS 2 0\r\n")
    assert u32(window + 0x12C) == 0 and u32(window) == 1
    run(0x4452C8, 0x4450CF, b"FC 2 0 16\r\n")
    assert u32(window + 0x12C) == 1 and u32(window + 0x130) == 4
    run(0x444CB8, 0x445084, b"FI 1 24 0\r\n")
    run(0x4452C8, 0x4450CF, b"FC 1 0 13\r\n")
    run(0x445517, 0x4450CF, b"FS 2 1\r\n")
    run(0x445C33, 0x445CCB)
    face_rectangles = [call[1][1:5] for call in calls[-2:]]
    face_tile_rectangles = [call[1][5:9] for call in calls[-2:]]
    assert face_rectangles == [[24, 0, 128, 172], [24, 296, 128, 172]]
    assert face_tile_rectangles == [[64, 0, 64, 86], [0, 86, 64, 86]]
    # A face may be bound to slot zero or to a hidden dialogue window.
    # The native draw loop skips both and keeps the binding for later use.
    run(0x4452C8, 0x4450CF, b"FC 0 0 13\r\n")
    run(0x445AA4, 0x4450CF, b"WS 1 0\r\n")
    before = len(calls)
    run(0x445C33, 0x445CCB)
    assert [args[1:5] for _, args in calls[before:]] == [[24, 296, 128, 172]]
    run(0x445AA4, 0x4450CF, b"WS 1 1\r\n")

    run(0x445716, 0x4450CF, b"GC 0 0\r\n")
    assert calls[-1] == ("texture", 0x6CA, ".\\story\\chara\\chara00.bmp")
    assert u32(0x18FEC44) == 30
    before = len(calls)
    run(0x445716, 0x4450CF, b"GC 0 -1\r\n")
    assert len(calls) == before and u32(0x18FEC44) == 30

    # Background changes defer rendering to the transition handler and alternate surface slots.
    write(0x18FC684, 30000)
    write(0x18FEC44, 0)
    background_results = []
    for identifier, args, slot, duration, transition in (
        (42, b"42", 0x6C7, 0, 0), (43, b"43 20 1", 0x6C8, 20, 1),
        (99, b"99 0", 0x6C7, 60, 0), (5, b"5\x81\x4010\x81\x401", 0x6C8, 60, 0),
        (40, b"40", 0x6C7, 60, 0),
        (41, b"41 -1", 0x6C8, 0, 0), (14, b"14 -1", 0x6C7, 0, 0),
    ):
        run(0x44564B, 0x4450CF, b"GB " + args + b"\r\n")
        assert calls[-1] == ("texture", slot, f".\\story\\bg\\bg{identifier:02}.bmp")
        assert u32(0x18FEC44) == duration and u32(0x18FCECC) == 1
        if duration:
            assert u32(0x46D8A8) == 30002 + transition
        background_results.append({"id": identifier, "surface": slot, "frames": duration,
                                   "mode": transition, "mock_load_success": identifier != 40})

    def message_frame(speed, frame, visible, confirm, active=2):
        write(0x18F8BFC, speed)
        write(0x18FEBF8, frame)
        write(0x18FEC38, 0)
        write(ACTIVE_WINDOW, active)
        write(window + 0x14, visible)
        write(window + 0x24, 5)
        run(0x445D44, 0x445E6F, fields=((0x3C, window + 0x14),
                                        (0x40, 2), (0x13, confirm)))
        return u32(window + 0x14), u32(ACTIVE_WINDOW)

    assert message_frame(0, 1, 0, 0) == (5, 2)
    assert message_frame(1, 1, 0, 0) == (1, 2)
    assert message_frame(2, 1, 0, 0) == (0, 2)
    assert message_frame(2, 3, 0, 0) == (1, 2)
    assert message_frame(2, 1, 0, 1) == (5, 2)
    assert message_frame(2, 2, 5, 1) == (5, 0xFFFFFFFF)

    # MS options can set the player actor. The option index and actor ID are separate.
    run(0x445972, 0x4450CF, b"MS 2 3 7 13 0\r\nP\r\nA\r\nB\r\nC\\\r\n")
    assert u32(ACTIVE_WINDOW) == 102
    assert u32(window + 0x18 + 100 * WINDOW_STRIDE) == 4
    assert u32(window + 0x138) == 3
    assert [u32(0x18FEC0C + 4 * index) for index in range(3)] == [7, 13, 0]
    assert message_frame(2, 1, 0, 1, 102) == (5, 102)
    run(0x445D44, 0x445E6F, fields=((0x3C, window + 0x14), (0x40, 2), (0x46, 2)))
    assert u32(0x18FEC34) == 1 and u32(0x18FEBE0) == 13
    return {"window_text_xy_and_columns": geometry, "dialogue_panel_xywh": panel_rectangles,
            "portrait_xywh": face_rectangles, "character_overlay_starts_30_frame_transition": True,
            "glyph_metrics": list(glyph_metrics), "messages": message_results,
            "background_requests": background_results,
            "reveal_mode_samples": ["instant", "one_per_frame", "one_per_three_frames"],
            "confirm_reveals_then_advances": True, "option_index_and_actor_selection": True}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--root", type=Path, default=None)
    parser.add_argument("--out", type=Path, default=Path(__file__).with_suffix(".json"))
    args = parser.parse_args()
    root = args.root or Path((BASE / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    disc = root / "mb2002_iso"
    story = Pack(disc / "MeltyBlood/data02.p")
    result = audit_scripts(story)
    lookup = iso_files(disc / "MELTY_BLOOD.ISO")
    other_packs = [Pack(disc / f"MeltyBlood/data{index:02}.p") for index in (0, 1, 3)]
    for record in result["missing_story_backgrounds"]:
        name = record["resource"]
        stem = Path(name).stem
        record["other_pack_entries"] = [
            f"{pack.path.name}:{name}" for pack in other_packs if name in pack.entries
        ]
        record["iso_loose_matches"] = [
            path for path in lookup if Path(path).stem.upper() == stem
        ]
    result["native_simulation"] = simulate(root / "MELTYB~1_MB.EXE")
    args.out.write_text(json.dumps(result, ensure_ascii=True, separators=(",", ":")) + "\n",
                        encoding="utf-8")
    print(f"{len(result['chapters'])} chapters, {sum(result['control_counts'].values())} controls, "
          f"{len(result['portrait_expressions'])} portrait expressions, "
          f"{len(result['backgrounds'])} background IDs, "
          f"{len(result['missing_story_backgrounds'])} missing requests. "
          "Native CPU fixtures passed.")


if __name__ == "__main__":
    main()
