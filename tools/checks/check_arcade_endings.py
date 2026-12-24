"""Exercise legacy credits in the installed game interpreter with headless audio and drawing."""

import argparse
import configparser
import json
import os
import re
import struct
import sys
from functools import cache
from pathlib import Path

import pefile
import capstone

MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "source/patch"))
from filepac import FilePac
from asset_io import require
from build_v2_release import GAME, require_files

ROOT = GAME

try:
    from native_x86 import unicorn
    from unicorn.x86_const import (UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_ECX, UC_X86_REG_EDX,
                                   UC_X86_REG_EIP, UC_X86_REG_ESI, UC_X86_REG_ESP)
except ModuleNotFoundError as exc:
    if exc.name != "unicorn":
        raise
    unicorn = None


def settings(raw):
    config = configparser.ConfigParser(strict=False, inline_comment_prefixes=("//",))
    text = "\n".join(line.partition(b"//")[0].decode("ascii") for line in raw.splitlines())
    config.read_string(text[text.index("["):])
    return config


def installed_hook():
    with pefile.PE(os.environ.get("MBAACC_OFFLINE_DLL", str(ROOT / "dinput8.dll"))) as pe:
        raw = pe.get_memory_mapped_image()
        base = pe.OPTIONAL_HEADER.ImageBase
        image_size = pe.OPTIONAL_HEADER.SizeOfImage
    matches = list(re.finditer(rb"\x60\x50\xe8....\x61\x8b\x08\x6a\x00\x50\xff\x51\x44", raw, re.S))
    require(len(matches) == 1, "installed Present dispatch")
    call = matches[0].start()+2
    entry = call + 5 + struct.unpack_from("<i", raw, call+1)[0]
    md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
    # Enter the arcade section after updateVnPreview. The installed dispatch also
    # handles Heroine12 and drama, which require a real D3D9 device. Keep the
    # edition guard and the entire arcade path, including isArcadeMode(), intact.
    ops = list(md.disasm(raw[entry:entry+192], base+entry))
    edition_cmp = r"dword ptr \[(0x[0-9a-f]+)\], 1"
    starts = [i for i in range(2, len(ops) - 1)
              if ops[i - 2].mnemonic == "call" and ops[i - 1].mnemonic == "add"
              and ops[i - 1].op_str == "esp, 4" and ops[i].mnemonic == "cmp"
              and re.fullmatch(edition_cmp, ops[i].op_str) and ops[i + 1].mnemonic == "jne"]
    require(len(starts) == 1, "arcade section after VN preview")
    arcade = starts[0]
    instructions = iter(ops[arcade:])
    def absolute_operand(opcode, pattern):
        for op in instructions:
            match = re.fullmatch(pattern, op.op_str) if op.mnemonic == opcode else None
            if match:
                address = int(match[1], 16)
                require(base <= address < base + image_size, "dispatch operand outside image")
                return address
        raise AssertionError(f"missing {opcode} {pattern} in installed Present dispatch")
    edition = absolute_operand("cmp", edition_cmp)
    game = absolute_operand("mov", r"e[a-z]+, dword ptr \[(0x[0-9a-f]+)\]")
    return base, raw, ops[arcade].address, edition, game


def check_arcade_ko_dispatch(host, tables):
    """Exercise the installed routes from KO through victory and on to the next stage or ED."""
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(0, 0x1000)
    cpu.mem_map(0x400000, 0xf40000)
    cpu.mem_write(0x400000, host)
    cpu.mem_map(0x1600000, 0x10000)
    context, stop, stack = 0x1600000, 0x160d000, 0x160f000
    for routine in (0x4cc870, 0x464270, 0x464eb0, 0x521680, 0x517ce0):
        cpu.mem_write(routine, b"\x31\xc0\xc3")

    def put(addr, value):
        cpu.mem_write(addr, struct.pack("<I", value))

    def get(addr):
        return struct.unpack("<I", cpu.mem_read(addr, 4))[0]

    put(0x131eb98, 1)
    put(0x5ca794, 0x10)
    cases = 0
    for table in sorted(tables.glob("*_table.txt")):
        stage_table = MOD / "extra/arcade_stages/mbac/story/battle/mbac" / table.name
        text = (stage_table if tables.name == "mbac" and stage_table.is_file() else table).read_text("ascii")
        rows = [tuple(map(int, line.split(","))) for line in text.splitlines() if "," in line]
        route_count = int(text.splitlines()[0])
        require(len(rows) == 10 * route_count, table.name)
        for side in (0, 1):
            cpu.mem_write(0x5c9c97, bytes([side]))
            route = 0x7d5ee0 + 0x12a0 * side
            put(route + 4, 10)
            for match, (opponent, _, _, flags, _, _) in enumerate(rows):
                stage = match % 10
                put(route, stage)
                put(route + 36 * stage + 36, flags)
                put(0x7b40ac, 1)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.emu_start(0x4cd8aa, 0x4cdfab, count=100)
                require(cpu.reg_read(UC_X86_REG_EIP) == 0x4cdfab, (table.name, side, stage))
                event = cpu.mem_read(0x5c5107, 1)[0]
                if tables.name == "react" and stage == 9:
                    require(opponent == 22, (table.name, side, stage, opponent))
                require(event == 1, (table.name, side, stage, opponent, event))

                put(stack, stop)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.reg_write(UC_X86_REG_ECX, context)
                cpu.emu_start(0x47afa0, stop, count=200)
                require(cpu.reg_read(UC_X86_REG_EIP) == stop, "KO dispatch return")
                require(get(0x5ca9b4) == 5 and get(route) == stage, "KO route state")
                put(context + 0x54, 0)  # newly entered winner scene
                put(stack, stop)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.reg_write(UC_X86_REG_ECX, context)
                cpu.emu_start(0x4939c0, stop, count=400)
                require(cpu.reg_read(UC_X86_REG_EIP) == stop, "victory dispatch return")
                require(get(route) == stage + 1, "stage advance")
                require(get(context + 0x54) == (0x400 if stage == 9 else 0x401), "post-victory state")
                cases += 1
    require(cases == {"react": 1520, "mbac": 2120}[tables.name], (tables.name, cases))
    print(f"{tables.name}: {cases} native KO transitions reached victory, then the next stage or ending")


def check_outcomes(host, hook):
    base, dll, present, edition_var, game_var = hook
    # The mod must leave the host continue entry unpatched.
    legacy_continue = rb"\x51\xe8....\x59\x85\xc0\x75.\xc7\x41\x54\x0e\x00\x00\x00"
    require(not re.search(legacy_continue, dll, re.S), "legacy continue path")
    for side in (0, 1):
        for stage, used_continue, lost, expected in (
            (7, 1, False, "next"), (8, 0, False, "next"), (8, 1, False, "next"),
            (8, 1, True, "continue"), (9, 0, True, "continue"), (9, 1, True, "continue"),
            (9, 0, False, "character"), (9, 1, False, "character"),
        ):
            cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
            cpu.mem_map(0x400000, 0xf40000)
            cpu.mem_write(0x400000, host)
            cpu.mem_map(base, (len(dll) + 4095) & ~4095)
            cpu.mem_write(base, dll)
            cpu.mem_map(0x1600000, 0x10000)

            def put(addr, value):
                cpu.mem_write(addr, struct.pack("<I", value))

            def get(addr):
                return struct.unpack("<I", cpu.mem_read(addr, 4))[0]

            rest, stop, stack = 0x1600000, 0x160d000, 0x160f000
            route = 0x7d5ee0 + 0x12a0 * side
            for addr, value in (
                (edition_var, 2), (game_var, 0x400000), (0x5ca794, 16),
                (route, stage), (route + 4, 10), (route + 12 + 8 * 36, 23),
                (route + 28 + 8 * 36, 19), (route + 12 + 9 * 36, 22),
                (route + 28 + 9 * 36, 18), (0x5bf034 + 0x20c * side, used_continue),
            ):
                put(addr, value)
            cpu.mem_write(0x5c9c97, bytes([side]))
            put(stack, stop)
            put(stack + 4, 0)
            cpu.reg_write(UC_X86_REG_ESP, stack)
            cpu.emu_start(present, stop, count=400)
            require(cpu.reg_read(UC_X86_REG_EIP) == stop and get(route + 4) == 10, "battle outcome return")
            put(stack, stop)
            cpu.reg_write(UC_X86_REG_ESP, stack)
            cpu.reg_write(UC_X86_REG_ECX, rest)
            cpu.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.emu_stop(),
                         begin=0x493967, end=0x493967)
            cpu.emu_start(0x493960 if lost else 0x4939c0, stop, count=400)
            state = get(rest + 0x54)
            require(get(route) == stage + int(not lost), "route after battle")
            result = {0xE: "continue", 0x401: "next", 0x400: "character"}[state]
            require(result == expected, (side, stage, used_continue, lost, result))
            if stage == 9 and result == "continue":
                for address in (0x428060, 0x521680, 0x4e8e60, 0x4dcb50):
                    cpu.mem_write(address, b"\xc3")
                put(0x7b47b8, 3)  # the continue timer expired
                put(stack, stop)
                put(stack + 4, rest + 0x20)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.reg_write(UC_X86_REG_ECX, rest)
                cpu.emu_start(0x493e20, stop, count=400)
                require(get(rest + 0x54) == 0xf and get(route) == 9, "loss at final stage")
                put(rest + 0x54, 0xe)
                put(0x7b47a4, 1)  # the player accepted a continue
                put(stack, stop)
                put(stack + 4, rest + 0x20)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.reg_write(UC_X86_REG_ECX, rest)
                cpu.emu_start(0x493e20, stop, count=400)
                require(get(rest + 0x54) == 0x401 and get(rest + 0x20) == 1, "continue transition")
                require(get(route) == 9 and get(0x5bf034 + 0x20c * side) == used_continue + 1, "continue counter")
            if get(rest + 0x54) == 0x401 and get(route) == 9:
                # Build the actual next-stage map rows and select the heading, thumbnail
                # and background that the host will request for the tenth fight.
                cpu.reg_write(UC_X86_REG_EBP, stack - 0x200)
                cpu.reg_write(UC_X86_REG_ESI, side)
                cpu.emu_start(0x485a0d, 0x485a87, count=400)
                require(get(0x7b4a64) == 10 and get(0x7b4a68) == 9, "final route indexes")
                require(get(0x7b49a4 + 9 * 12) == 18 and get(0x7b6228) == 18, "final opponent")
    print("16 native Re-ACT outcomes: fight 10 after White Len; Aoko loss and rematch; character ED on victory")


def check_map_textures(host, hook, pack):
    base, dll, *_ = hook
    calls = (0x4fa40a, 0x4fa49d, 0x4fa52a, 0x4fa594)
    for call in calls:
        opcode, offset = struct.unpack_from("<Bi", host, call - 0x400000)
        require(opcode == 0xe8 and call + 5 + offset == 0x46c160, "map texture call")
    for stage in (18, 19):
        for name, size in ((f"bg_name/map_bg00{stage}.dds", (32, 512)),
                           (f"bg_name/map_bg01{stage}.dds", (32, 256)),
                           (f"info_bg/map_infobg{stage}.dds", (128, 256))):
            image = pack.read(f"grp/nextstage_aa/{name}")
            require(image[:4] == b"DDS " and struct.unpack_from("<II", image, 12) == size, "map DDS dimensions")
    guard = dll.index(bytes.fromhex("85d274188b0285c0741283780800750683780c007406ff25"))
    draw = struct.unpack_from("<I", dll, guard + 24)[0]
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(base, (len(dll) + 4095) & ~4095)
    cpu.mem_write(base, dll)
    cpu.mem_map(0x1600000, 0x10000)
    target, render, stop, stack = 0x1600000, 0x1600100, 0x160d000, 0x160f000
    cpu.mem_write(draw, struct.pack("<I", render))
    cpu.hook_add(unicorn.UC_HOOK_CODE, lambda uc, *_: uc.emu_stop(), begin=render, end=render)
    for pointer, graphic, has_surface, expected in ((0, 0, 0, stop), (target, 0, 0, stop),
                                                     (target, target+0x10, 0, stop),
                                                     (target, target+0x10, 1, render)):
        cpu.mem_write(target, struct.pack("<I", graphic))
        cpu.mem_write(target + 0x18, struct.pack("<I", has_surface))
        cpu.mem_write(stack, struct.pack("<I", stop))
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.reg_write(UC_X86_REG_EDX, pointer)
        cpu.emu_start(base + guard, stop, count=32)
        require(cpu.reg_read(UC_X86_REG_EIP) == expected, "map dispatch target")
    print("Next Stage: native White Len and Aoko cards exist; missing texture handles skip the solid quad")


def check_kohaku_intro_sprites():
    # The standing witch uses direct G-Chaos CG cells, separate from the boss's PAT animation.
    data = MOD / "extra/data"
    animation = (data / "g_chaos.ha6").read_bytes()
    atlas = (data / "g_chaos.cg").read_bytes()
    def action_frames(action):
        _, body = animation.split(b"PSTR" + struct.pack("<I", action))
        return re.findall(rb"FSTR(.*?)FEND", body.split(b"PEND", 1)[0], re.S)

    intro = action_frames(225)[0]
    require(b"EFTP" + struct.pack("<I", 1) + b"EFNO" + struct.pack("<I", 220) in intro, "Kohaku spawn")
    require(b"AFAL" + struct.pack("<ii", 1, 0) in intro, "parent transparency")  # only the spawning parent is transparent
    idle = action_frames(220)
    require(b"AFJP" + struct.pack("<I", 221) in idle[6], "Kohaku idle transition")
    for number, frame in enumerate(idle[:6] + action_frames(221)[:4]):
        bank, cell = struct.unpack_from("<ii", frame, frame.index(b"AFGP") + 4)
        require(bank == 0 and cell == 97 + number and b"AFAL" not in frame, (bank, cell, number))
        offset, = struct.unpack_from("<I", atlas, 0x2044 + 4 * cell)
        name, _, _, _, _, x1, y1, x2, y2, _, tiles = struct.unpack_from("<32s10I", atlas, offset)
        require(name.rstrip(b"\0") == f"GCH{9100 + number}.BMP".encode() and x2 > x1 and y2 > y1 and tiles, (name, cell))
    print("G-Chaos intro: action 225 spawns Kohaku's 220; idle and gesture resolve all ten original CG cells")


def check_ex_performances(host, active_pack):
    check_kohaku_intro_sprites()
    for stage, actions, wait in (
        (5, [219, 220, 221, 222, 223], [30, 150, 30, 140, 30, 140, 30, 140, 30, 100]),
        (10, [225, 226, 228], [30, 300, 20, 70, 220]),
    ):
        folder = Path("story/battle/mbac")
        filename = f"nechaosex{stage:02}.txt"
        raw = (active_pack / "loose" / folder / filename).read_bytes()
        if stage == 10:
            require(raw.startswith(b"CD 27 1\r\nXA 1 225\r\nTS\r\nSW 100\r\n"), filename)
        motion = rb"(?m)^(?:XC|CD \d+ [01]|XA 1 \d+|NP \d+)(?=\r?$)"
        commands = re.findall(motion, raw)
        for root in (active_pack / "loose", MOD / "extra"):
            for alias in (filename, f"xnechaos{stage:02}.txt"):
                require(re.findall(motion, (root / folder / alias).read_bytes()) == commands, alias)
        for player in (0, 1):
            cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
            cpu.mem_map(0x400000, 0xf40000)
            cpu.mem_write(0x400000, host)
            program, inputs, stack, stop = 0x1600000, 0x1602000, 0x160e000, 0x160f000
            cpu.mem_map(program, 0x10000)
            cpu.mem_write(program, b"\r\n".join([*commands, b"BT", b"ED", b"\0"]))

            def put(addr, value):
                cpu.mem_write(addr, struct.pack("<I", value & 0xffffffff))

            def get(addr):
                return struct.unpack("<I", cpu.mem_read(addr, 4))[0]

            def arg(n):
                return get(cpu.reg_read(UC_X86_REG_ESP) + n * 4)

            def scan(uc, *_):
                text = bytes(cpu.mem_read(arg(1), 64)).split(b"\r", 1)[0]
                terms = list(map(int, text.split()))
                for i, term in enumerate(terms, 3):
                    put(arg(i), term)
                uc.reg_write(UC_X86_REG_EAX, len(terms))

            observed_actions, observed_waits, toggles = [], [], []

            def animate(uc, *_):
                require(uc.reg_read(UC_X86_REG_ECX) == 0x5bc374 + (1-player)*0xafc, (stage, player))
                action = uc.reg_read(UC_X86_REG_EDX)
                require(get(0x5b509c) == int(action == 225), (player, action))
                require(get(0x7cdd90 + 4*(1-player)) == int(action != 219), (stage, player, action))
                require([arg(1), arg(2)] == [1, 1000], "action arguments")
                observed_actions.append(action)

            for entry, handler in [(0x52f409, scan), (0x4b69e0, animate)]:
                cpu.mem_write(entry, b"\xc3")
                cpu.hook_add(unicorn.UC_HOOK_CODE, handler, begin=entry, end=entry)
            for entry in (0x46c160, 0x46bfe0, 0x50e590):
                cpu.mem_write(entry, b"\xc3")
            cpu.mem_write(0x5144e0, b"\x33\xc0\xc3")  # dialogue rendering, with no graphics device
            put(inputs + 4, 1)
            put(0x7cf1fc, program)
            put(0x7cdd04, -1)
            put(0x5b509c, 1)
            cpu.mem_write(0x5c9c97, bytes([player]))
            # CD looks up the character by ID; XA selects the opposite player slot.
            for side in (0, 1):
                boss = 27 if stage == 10 else 26
                cpu.mem_write(0x5bc370 + side*0xafc, b"\x01")
                cpu.mem_write(0x5bc375 + side*0xafc, bytes([25 if side == player else boss]))
            previous_wait, previous_mask = 0, 1
            for tick in range(1600):
                put(stack, stop)
                cpu.reg_write(UC_X86_REG_ESP, stack)
                cpu.reg_write(UC_X86_REG_ECX, inputs)
                try:
                    cpu.emu_start(0x515990, stop, count=24000)
                except unicorn.UcError as exc:
                    raise RuntimeError((stage, player, tick, hex(cpu.reg_read(UC_X86_REG_EIP)))) from exc
                require(cpu.reg_read(UC_X86_REG_EIP) == stop, (stage, player, tick))
                pending_wait, mask = get(0x7cdd60), get(0x5b509c)
                if pending_wait > previous_wait:
                    observed_waits.append(pending_wait)
                if mask != previous_mask:
                    toggles.append(mask)
                previous_wait, previous_mask = pending_wait, mask
                if cpu.reg_read(UC_X86_REG_EAX) == 0xfe:
                    break
            require(tick < 1599 and observed_actions == actions and observed_waits == wait, (stage, player, tick))
            require(toggles == [n % 2 for n in range(commands.count(b"XC"))], (stage, player, toggles))
        print(f"MBAC EX stage {stage}: {len(actions)} opponent actions, {len(wait)} exact wait arguments and {len(toggles)} dialogue-layer toggles matched in both player slots")


def install_subtitle_code(cpu, hook, put):
    base, raw, _, edition, game = hook
    cpu.mem_map(base, (len(raw) + 4095) & ~4095)
    cpu.mem_write(base, raw)
    put(game, 0x400000)
    put(edition, 2)
    put(0x5CA794, 16)
    patterns = [
        ("8b542444515251e8", 0x51683D, 5, (0x516842, 0x5154E0)),
        ("8b4424148378040074", 0x517440, 8, (0x517448,)),
        ("ff460856e8", 0x5174DF, 15, (0x5174EE, 0x517514)),
    ]
    for signature, site, width, destinations in patterns:
        start = raw.index(bytes.fromhex(signature))
        original = list(re.finditer(rb"\xff([\x25\x35])(....)", raw[start:start+64], re.S))
        for ref, host in zip(original, destinations, strict=False):
            put(struct.unpack("<I", ref[2])[0], host)
        require(len(original) >= len(destinations), "subtitle dispatch targets")
        cpu.mem_write(site, b"\xe9" + struct.pack("<i", base + start - site - 5) + b"\x90" * (width - 5))
    bgm = re.search(rb"\x51\x51\xe8....\x59\xff\x25(....)", raw, re.S)
    require(bgm, "ending BGM hook")
    put(struct.unpack("<I", bgm[1])[0], 0x5213A0)
    cpu.mem_write(0x515D5D, b"\xe8" + struct.pack("<i", base + bgm.start() - 0x515D62))
    wait = re.search(rb"\xa1(....)\x8b\x00\x85\xc0\x79.\x60\x50\xe8....\x85\xc0\x61\x75."
                     rb"\xa1....\x8b\x00\x85\xc0\xff\x25(....)\xff\x25(....)", raw, re.S)
    require(wait, "subtitle wait hook")
    for ptr, value in zip(wait.groups(), (0x7CDD60, 0x515A9F, 0x5173A0)):
        put(struct.unpack("<I", ptr)[0], value)
    cpu.mem_write(0x515A98, b"\xe9" + struct.pack("<i", base + wait.start() - 0x515A9D) + b"\x90\x90")


@cache
def ending_inputs():
    return FilePac(ROOT / "0007.p").entries, json.loads((MOD / "source/data/react_ending_zh.json").read_bytes())


@cache
def ending_script(path):
    return path.read_bytes()


def check(script, actor, reveal, image, stock, tracks, staff, hook, reading_ticks=0, player=0, fps=60):
    ac = script.parent.name == "mbac"
    raw_script = ending_script(script)
    timed = b"\r\nXM 4 -" in raw_script
    # Begin the AC interpreter pass with the final epilogue CG already selected.
    if ac:
        epilogue, roll = raw_script.split(b"XR 75.0\r\n", 1)
        final_cg = int(re.findall(rb"(?m)^XH (\d+)", epilogue)[-1])
        require(roll == b"SW 4743\r\nED\r\n", (script.name, roll))
        first_bp = epilogue.split(b"\r\n", 1)[0]
        raw_script = first_bp + f"\r\nXH {final_cg} 60\r\nXR 75.0\r\n".encode() + roll
    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(0x400000, 0xF40000)
    cpu.mem_write(0x400000, image)
    script_ptr, inputs, stack, stop = 0x1600000, 0x1602000, 0x160e000, 0x160f000
    cpu.mem_map(script_ptr, 0x10000)
    cpu.mem_write(script_ptr, raw_script + b"\0")

    def put(addr, value):
        cpu.mem_write(addr, struct.pack("<I", value & 0xffffffff))

    def get(addr):
        return struct.unpack("<I", cpu.mem_read(addr, 4))[0]

    def cstr(addr):
        return bytes(cpu.mem_read(addr, 300)).split(b"\0", 1)[0]

    def arg(n):
        return get(cpu.reg_read(UC_X86_REG_ESP) + 4 * n)

    def stub(addr, callback):
        cpu.mem_write(addr, b"\xc3")
        cpu.hook_add(unicorn.UC_HOOK_CODE, callback, begin=addr, end=addr)

    def scan(uc, *_):
        values, fmt = cstr(arg(1)).split(b"\r", 1)[0].split(), cstr(arg(2)).split()
        for n, (typ, value) in enumerate(zip(fmt, values), 3):
            if typ == b"%s":
                cpu.mem_write(arg(n), value + b"\0")
            elif typ == b"%f":
                cpu.mem_write(arg(n), struct.pack("<f", float(value)))
            else:
                require(typ == b"%d", typ)
                put(arg(n), int(value))
        uc.reg_write(UC_X86_REG_EAX, min(len(values), len(fmt)))

    def format_path(uc, *_):
        fmt = cstr(arg(2))
        if fmt == b"%02d":
            value = fmt % arg(3)
        elif fmt == b"%sed_chaBG%s":
            value = fmt % (cstr(arg(3)), cstr(arg(4)))
        elif fmt in (b"%sst_face%02d_%02d", b"%sst_face%02d_%02d.dds"):
            value = fmt % (cstr(arg(3)), arg(4), arg(5))
        else:
            require(fmt in (b"%sed_chaBG%02d_00", b"%sst_name00_%02d"), fmt)
            value = fmt % (cstr(arg(3)), arg(4))
        cpu.mem_write(arg(1), value+b"\0")
        uc.reg_write(UC_X86_REG_EAX, len(value))

    textures, music, fades = [], [], []
    loaded_portraits = {}
    stock_portraits, authored_cues = ending_inputs() if timed else ({}, {})

    def texture(uc, *_):
        name = cstr(uc.reg_read(UC_X86_REG_ECX)).decode().lower().replace("\\", "/").removeprefix("./")
        if timed and (face := re.fullmatch(r"story/st_face/st_face(\d\d)_(\d\d)", name)):
            require(name + ".dds" in stock_portraits, (script.name, frame, name))
            handle = inputs + 0x4000 + len(loaded_portraits) * 4
            loaded_portraits[handle] = (int(face[1]), int(face[2]))
            uc.reg_write(UC_X86_REG_EAX, handle)
            return
        for ext in (".dds", ".png", ".bmp"):
            candidate = name + ext
            if (MOD / "extra" / candidate).exists() or candidate in stock.entries:
                if "/ending/" in candidate:
                    textures.append((frame, candidate.rsplit("/", 1)[-1]))
                uc.reg_write(UC_X86_REG_EAX, inputs + 64)
                return
        uc.reg_write(UC_X86_REG_EAX, 0)

    def music_start(uc, *_):
        track = uc.reg_read(UC_X86_REG_ECX)
        section = tracks[f"BGM_{track:03}"]
        require(section.getint("IsLoop") == 0, "looping ending BGM")
        name = section["File"].strip()
        require((MOD / "extra/bgm" / (name + ".ogg")).is_file(), name)
        put(0x7cf218, track)
        put(0x7d2748, 1)
        music.append((frame, name))

    stub(0x52f409, scan)
    stub(0x52c3de, format_path)
    stub(0x52d277, lambda uc, *_: uc.reg_write(UC_X86_REG_EAX, int(cstr(arg(1)))))
    stub(0x519d30, texture)
    stub(0x5213a0, music_start)
    cpu.hook_add(unicorn.UC_HOOK_CODE, lambda *_: fades.append(frame), begin=0x516089, end=0x516089)
    # File loading/decoding, quad submission, old texture release and the audio device.
    # Frame/scroll updates, dispatch, waits, effect durations and exit stay native.
    stub(0x501240, lambda *_: cpu.mem_write(0x7b5080, staff))
    for addr in (0x46c160, 0x46bfe0, 0x50e590, 0x521680, 0x521610):
        cpu.mem_write(addr, b"\xc3")
    cpu.mem_write(0x547920, bytes.fromhex("f3 0f 2c c0 c3"))  # float to int
    put(inputs + 4, 1)
    put(0x5b509c, 0)  # suppress ordinary dialogue drawing in the headless fixture
    put(0x7cf1fc, script_ptr)
    put(0x7cdd04, -1)
    put(0x7cf17c, reading_ticks)
    cpu.mem_write(0x5C9C97, bytes([player]))
    visible = []
    if timed:
        install_subtitle_code(cpu, hook, put)
        stream, buffers, sound, vtable = [inputs + pos for pos in (0x1000, 0x1100, 0x1120, 0x1140)]
        for address, value in ((0x7D4690, stream), (stream+4, buffers), (stream+0x54, 2),
                               (buffers, sound), (sound, vtable)):
            put(address, value)
        bytes_per_tick, ring = 3200, 6 * 60 * 3200

        def method(slot, argc, effect):
            addr = inputs + 0x1200 + slot * 8
            put(vtable + slot * 4, addr)
            cpu.mem_write(addr, b"\xc2" + struct.pack("<H", argc * 4))

            def call(uc, *_):
                effect()
                uc.reg_write(UC_X86_REG_EAX, 0)

            cpu.hook_add(unicorn.UC_HOOK_CODE, call, begin=addr, end=addr)

        method(3, 2, lambda: put(arg(2)+8, ring))  # GetCaps
        method(4, 3, lambda: put(arg(2), (frame * 60 // fps * bytes_per_tick) % ring))
        method(5, 4, lambda: put(arg(2)+8, bytes_per_tick * 60))  # GetFormat
        method(9, 2, lambda: put(arg(2), 1))  # GetStatus
        put(0x5BB170, inputs + 0x100)
        expected = re.findall(rb"(?m)^XM 4 -\d+\r\n((?:[^\r\n]+\r\n)*?[^\r\n]*?\\)\r\n", raw_script)
        authored = authored_cues[str(100 + actor)]
        expected_portraits = [(speaker, expression) if speaker is not None else None
                              for _, _, speaker, expression, _ in authored]
        captions = {}
        revealed = {}
        last_visible_tick = {}
        main_slot = 0x7CDF10

        def read_page(uc, *_):
            cursor = get(0x7CF1FC)
            data = cstr(cursor).split(b"\\", 1)[0]
            addr = 0x1604000 + len(captions) * 128
            require(len(data) < 120, "subtitle byte limit")
            cpu.mem_write(addr, data + b"\0")
            captions[addr] = data + b"\\"
            cpu.reg_write(UC_X86_REG_EAX, addr)

        def record_page(uc, *_):
            addr = get(main_slot + 0x54)
            if get(0x7CDD04) != 4 or addr not in captions:
                return
            glyphs = get(main_slot+0x14)
            if glyphs == 0:
                return
            last_visible_tick[addr] = frame * 60 // fps
            if not visible or visible[-1][0] != addr:
                portrait = None
                if get(main_slot + 0x40):
                    slot = get(main_slot + 0x30)
                    require(slot == 4, (script.name, player, frame, slot))
                    portrait = (get(0x7CEA80 + slot * 60), get(0x7CEA84 + slot * 60))
                    handle = get(0x7CDC20 + slot * 4)
                    require(loaded_portraits.get(handle) == portrait, (script.name, player, frame, portrait))
                require(glyphs == 1, (script.name, "first frame must reveal one glyph", glyphs))
                visible.append((addr, frame * 60 // fps, captions[addr], portrait))
            previous = revealed.get(addr)
            if previous is None or glyphs != previous[0]:
                if previous:
                    require(glyphs == previous[0] + 1 and frame == previous[1] + 3, (script.name, frame, glyphs))
                revealed[addr] = (glyphs, frame)

        stub(0x46FBF0, read_page)
        stub(0x52CF2D, lambda *_: None)  # sound/graphics allocations are mocked
        cpu.hook_add(unicorn.UC_HOOK_CODE, record_page, begin=0x5144E0, end=0x5144E0)
        if os.environ.get("MBAACC_CAPTION_TRACE"):
            def trace(uc, *_):
                cmd = cstr(cpu.reg_read(UC_X86_REG_ECX)).partition(b"\r")[0]
                if cmd[:2] in (b"XR", b"XH", b"XW", b"SW", b"FC", b"XM", b"FS", b"EF"):
                    print(frame, cmd.decode("ascii"))
            cpu.hook_add(unicorn.UC_HOOK_CODE, trace, begin=0x515AC0, end=0x515AC0)
    if ac:
        base, dll, present, edition, game = hook
        cpu.mem_map(base, (len(dll)+4095) & ~4095)
        cpu.mem_write(base, dll)
        put(game, 0x400000)
        put(edition, 1)
        put(0x5ca794, 16)
    frame = 0
    while frame <= 7500:
        put(stack, stop)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.reg_write(UC_X86_REG_ECX, inputs)
        try:
            cpu.emu_start(0x515990, stop, count=24000)
        except unicorn.UcError as exc:
            raise RuntimeError((script.name, frame, hex(cpu.reg_read(UC_X86_REG_EIP)))) from exc
        require(cpu.reg_read(UC_X86_REG_EIP) == stop, (script.name, frame, hex(cpu.reg_read(UC_X86_REG_EIP))))
        if cpu.reg_read(UC_X86_REG_EAX) == 0xfe:
            break
        require(cpu.reg_read(UC_X86_REG_EAX) == 1, (script.name, frame))
        if ac:
            put(stack, stop)
            put(stack+4, 0)
            cpu.reg_write(UC_X86_REG_ESP, stack)
            cpu.emu_start(present, stop, count=400)
            require(cpu.reg_read(UC_X86_REG_EIP) == stop, "installed ED music timing")
        remaining = get(0x7cdd60)
        if (actor != 17 or ac) and not timed and remaining > 3 and not get(0x7cdda0):
            skip = remaining - 2
            put(0x7cdd60, 2)
            put(0x7b5058, get(0x7b5058) + skip)
            put(0x7cf17c, get(0x7cf17c) + skip)
            frame += skip
        frame += 1
    if ac:
        page, variant = divmod(final_cg, 100)
        require(textures == [(0, f"ed_chabg{page}{chr(97+variant)}_00.dds")], (script.name, textures))
        track = int(first_bp.split()[1])
        length = {95: 6872, 97: 7191}[track]
        require(music == [(0, "mbac_ed" if track == 95 else "mbac_ed2")], (script.name, music))
        require(frame < 7500 and frame + reading_ticks >= length and abs(struct.unpack("<f", cpu.mem_read(0x7b5074,4))[0]-75) < .001, (script.name, frame, reading_ticks))
        print(f"AC {script.stem}: {music[0][1]}, credits hold {textures[0][1]}, exit {frame}, reading ticks {reading_ticks}")
        return frame
    if actor is None:
        require(music == [(0, "react_ed")] and textures == [(1, "ed_chabg98a_00.dds"), (6501, "ed_chabg59b_00.dds")], (music, textures))
    else:
        page = 56 if actor == 11 else 40 + actor
        require(music == [(0, f"react_ed{actor:02}")], (script.name, music))
        require([texture for _, texture in textures] == ["ed_chabg98a_00.dds", f"ed_chabg{page}_00.dds",
                                                         f"ed_chabg{page}b_00.dds"], (script.name, textures))
        require(all(abs(actual * 60 // fps - target) <= 3
                   for (actual, _), target in zip(textures, (1, reveal + 1, 6501))), (script.name, textures, fps))
    require(len(fades) == 1 and abs(fades[0] * 60 // fps - 7141) <= 2 and frame == fades[0] + 60, (script.name, fades, frame))
    if timed:
        require([row[2] for row in visible] == expected, (script.name, [row[1] for row in visible], len(expected)))
        observed_portraits = [row[3] for row in visible]
        require(observed_portraits == expected_portraits, (script.name, player, observed_portraits, expected_portraits))
        delta = [row[1] - cue[0] for row, cue in zip(visible, authored)]
        require(all(0 <= ticks <= 4 for ticks in delta), (script.name, player, fps, delta))
        for (addr, _, page, _), cue in zip(visible, authored):
            # Each native glyph slot is two bytes, including packed Latin and CRLF.
            glyph_bytes = len(page) - 1  # exclude the terminating backslash
            require(revealed[addr][0] * 2 == glyph_bytes, (script.name, cue, "incomplete subtitle"))
            require(1 <= cue[1] - last_visible_tick[addr] <= 2, (script.name, cue, last_visible_tick[addr]))
        print(f"{script.stem}: {len(visible)} complete native XM pages at {fps} fps; first-glyph offset {min(delta)}–{max(delta)} audio ticks; end markers matched")
    require(abs(struct.unpack("<f", cpu.mem_read(0x7b5074, 4))[0] - 75.0) < .001, script.name)
    print(f"Re-ACT {script.stem}: {music[0][1]}, textures {textures}, white fade {fades[0]}, completed {frame}")


def main():
    global ROOT
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--game", type=Path, default=GAME)
    donor = parser.add_mutually_exclusive_group(required=True)
    donor.add_argument("origin", nargs="?", type=Path, help="Re-ACT ending timing table")
    donor.add_argument("--donor", type=Path, help="Re-ACT ending timing table")
    args = parser.parse_args()
    ROOT = args.game.resolve()
    origin = args.donor or args.origin
    ending_inputs.cache_clear()
    ending_script.cache_clear()
    require_files(origin, ROOT / "MBAA.exe", ROOT / "0003.p", ROOT / "0007.p",
                  Path(os.environ.get("MBAACC_OFFLINE_DLL", ROOT / "dinput8.dll")),
                  MOD / "coverage.json", MOD / "extra/bgm/bgm.txt", MOD / "source/data/react_ending_zh.json",
                  MOD / "extra/data/g_chaos.ha6", MOD / "extra/data/g_chaos.cg")
    coverage = json.loads((MOD / "coverage.json").read_bytes())
    active_pack = MOD / coverage["pack_directory"]
    require_files(active_pack / "0003.p")
    for edition in ("mbac", "react"):
        tables = active_pack / "loose/story/battle" / edition
        require(tables.is_dir(), f"Missing {edition} script directory: {tables}")
    require(unicorn is not None, "Arcade ending emulation requires the unicorn Python package")
    source = [l.partition("//")[0].strip() for l in origin.read_text(encoding="cp932").splitlines()]
    source = [l for l in source if l]
    require(source[:4] == ["7200", "0.96", "60", "20"] and source[-1] == "6500", origin)
    reveals = dict(tuple(map(int, v.split()[:2])) for v in source[4:-1])
    actors = ("sion", "arc", "ciel", "akiha", "hisui_and_kohaku", "hisui", "kohaku", "shiki", "miyako",
              "warakia", "nero", "v_sion", "warc", "akaakiha", "m_hisui", "nanaya", None, "satsuki", "len")
    with pefile.PE(str(ROOT / "MBAA.exe")) as host_pe:
        image = host_pe.get_memory_mapped_image()
    stock = FilePac(ROOT / "0003.p")
    packed = FilePac(active_pack / "0003.p")
    roll = "grp/ending/staffroll.txt"
    staffroll = stock.read(roll)
    require(packed.read(roll) == staffroll, roll)
    for name in ["grp/ending/ed_stafflogo.bmp",
                 *(f"grp/ending/ed_staff{i:02}.png" for i in range(7))]:
        require(packed.read(name) == stock.read(name), name)
    rows = [settings(b"[Staff]" + part)["Staff"] for part in staffroll.split(b"[Staff]")[1:]]
    values = [[row.getint(k) for k in ("TPage", "XShift", "TexV", "TexH", "NextYPos")] for row in rows]
    require(len(values) == 75 and sum(row[4] for row in values) == 6260, "staff roll length")
    staff = b"".join(struct.pack("<5i", *row) for row in values) + struct.pack("<i", -1)
    print("AACC credits: 75 original rows, seven original texture sheets and original logo")
    tracks = settings((MOD / "extra/bgm/bgm.txt").read_bytes())
    hook = installed_hook()
    for edition in ("mbac", "react"):
        check_arcade_ko_dispatch(image, active_pack / "loose/story/battle" / edition)
    check_outcomes(image, hook)
    check_map_textures(image, hook, packed)
    check_ex_performances(image, active_pack)
    battle = MOD / "extra/story/battle"
    revisions = MOD / "extra/arcade_revised/story/battle/react"
    packed_scripts = active_pack / "loose/story/battle/react"
    override = os.environ.get("MBAACC_OFFLINE_REACT")
    for actor, stem in enumerate(actors):
        if stem:
            filename = f"{stem}_ending.txt"
            roots = [Path(override)] if override else [packed_scripts, revisions]
            script = next(path / filename for path in [*roots, battle / "react"] if (path / filename).is_file())
            check(script, actor, reveals[actor], image, stock, tracks, staff, hook)
            if b"XM 4 -" in ending_script(script):
                check(script, actor, reveals[actor], image, stock, tracks, staff, hook, player=1)
                if actor in (0, 15):
                    check(script, actor, reveals[actor], image, stock, tracks, staff, hook, fps=57)
    mbac = Path(os.environ.get("MBAACC_OFFLINE_MBAC", str(battle / "mbac")))
    for script in sorted(mbac.glob("*_ending.txt")):
        check(script, None, 0, image, stock, tracks, staff, hook, 300)
    check(mbac / "satsuki_ending.txt", None, 0, image, stock, tracks, staff, hook, 4000)


if __name__ == "__main__":
    main()
