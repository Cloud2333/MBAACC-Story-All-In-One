"""Build and observe the VN candidate without starting MBAA.exe."""
from pathlib import Path
from shutil import copyfile
import argparse
from itertools import product
import struct
import subprocess
import sys
import wave

from PIL import Image, ImageDraw
import pefile

MODULE = Path(__file__).resolve().parent
MOD = MODULE.parent
BUILD = MOD / ".build" / "vn_ingame"
sys.path.insert(0, str(MOD / "source/patch"))
from build_v2_release import GAME as DEFAULT_GAME


def check_host(game: Path = DEFAULT_GAME) -> str:
    with pefile.PE(str(game / "MBAA.exe")) as host, pefile.PE(str(BUILD / "dinput8.dll")) as candidate:
        tick_call = host.get_data(0x08B41C, 5)
        assert tick_call[0] == 0xE8 and 0x08B421 + int.from_bytes(tick_call[1:], "little", signed=True) == 0x085760
        for call, target in ((0x0857B9, 0x076200), (0x0857C0, 0x076240), (0x0853AC, 0x083FC0),
                             (0x07AD89, 0x07AFA0), (0x07ADE4, 0x07AFA0), (0x0943D2, 0x08B760),
                             (0x0CDCBA, 0x0CE120),
                             (0x0CB9F2, 0x113730),
                             (0x083CC0, 0x06EB20), (0x083E82, 0x09F280), (0x083EAC, 0x079650),
                             (0x082EEC, 0x06E420), (0x0E688E, 0x028770),
                             (0x085EB0, 0x085F30), (0x0CB28E, 0x1213A0)):
            code = host.get_data(call, 5)
            assert code[0] == 0xE8 and call + 5 + int.from_bytes(code[1:], "little", signed=True) == target
        assert host.get_data(0x857EA, 6) == bytes.fromhex("8D8E18050000")
        assert host.get_data(0x85824, 6) == bytes.fromhex("8D8E44050000")
        image_base = host.OPTIONAL_HEADER.ImageBase
        menu_init = host.get_data(0x085788, 7)
        assert menu_init[:2] == b"\x80\x3d" and int.from_bytes(menu_init[2:6], "little") == image_base + 0x1C9C96
        assert menu_init[-1] == 0
        cleanup = host.get_data(0x0858DA, 21)
        assert cleanup[:1] == b"\xe8" and 0x0858DF + int.from_bytes(cleanup[1:5], "little", signed=True) == 0x0852B0
        assert b"\x6a\x01\xff\x10" in cleanup
        assert candidate.FILE_HEADER.Machine == 0x14C
        assert any(symbol.name == b"DirectInput8Create" for symbol in candidate.DIRECTORY_ENTRY_EXPORT.symbols)
        check_native_battle(host.get_memory_mapped_image())
    return ("PASS: native screen dispatch, arcade route fields for both sides and separate dialogue/no-dialogue branches\n")


def check_native_battle(image: bytes) -> None:
    sys.path.insert(0, str(MOD / "source/patch"))
    from native_x86 import unicorn
    from unicorn.x86_const import UC_X86_REG_EAX, UC_X86_REG_EBP, UC_X86_REG_ECX, UC_X86_REG_EIP, UC_X86_REG_ESP

    cpu = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    cpu.mem_map(0, 0x1000)
    cpu.mem_map(0x400000, 0xF40000)
    cpu.mem_write(0x400000, image)
    cpu.mem_map(0x1600000, 0x10000)
    context, stop, stack = 0x1600000, 0x160D000, 0x160F000
    # The native mode, route and match transitions execute on the CPU.
    # IO, GPU resources and character costume checks are test fixtures.
    for address in (0x46EB20, 0x521680, 0x473290, 0x48A4A0, 0x491B90, 0x507750, 0x49FFD0, 0x4737F0):
        cpu.mem_write(address, b"\xc3")
    cpu.mem_write(0x479650, b"\xc2\x04\x00")
    for address in (0x4E6160, 0x507400):
        cpu.mem_write(address, b"\xb8\x01\x00\x00\x00\xc3")

    def put(address, value):
        cpu.mem_write(address, struct.pack("<I", value))

    def get(address):
        return struct.unpack("<I", cpu.mem_read(address, 4))[0]

    def invoke(address, *arguments):
        put(stack, stop)
        for index, arg in enumerate(arguments, 1):
            put(stack + index * 4, arg)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.emu_start(address, stop, count=3000000)
        assert cpu.reg_read(UC_X86_REG_EIP) == stop, hex(address)
        return cpu.reg_read(UC_X86_REG_EAX)

    battles = ((7, 0, 1, 1), (7, 2, 8, 8), (0, 2, 8, 8), (3, 2, 8, 8),
               (7, 3, 4, 4), (7, 4, 2, 2), (0, 4, 2, 2), (0, 1, 8, 8), (7, 1, 8, 8),
               (7, 15, 10, 10), (7, 10, 11, 11), (0, 10, 11, 11),
               (7, 10, 10, 10), (0, 10, 10, 10), (3, 10, 10, 10), (7, 15, 4, 4), (0, 15, 4, 4),
               (0, 2, 9, 9), (3, 2, 9, 9), (7, 6, 5, 5),
               (7, 14, 2, 2), (13, 14, 2, 2), (0, 14, 2, 2),
               (7, 11, 1, 1), (7, 13, 4, 4), (0, 13, 4, 4), (7, 16, 14, 14), (7, 8, 15, 15),
               (0, 10, 11, 91), (7, 12, 13, 13), (0, 12, 13, 13), (7, 11, 6, 6))
    for side, (player, opponent, stage, music) in product((0, 1), battles):
        cpu.mem_write(0x5C9C97, bytes([side]))
        put(stack, 0)     # Saved EDI in the native menu branch.
        put(stack + 4, 0) # Saved ESI.
        put(stack + 8, stop)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.reg_write(UC_X86_REG_EBP, stack + 0x14)
        put(stack + 0x18, stop)
        cpu.emu_start(0x4853A4, stop, count=3000000)
        assert cpu.reg_read(UC_X86_REG_EIP) == stop
        assert get(0x5CA794) == 0x11 and get(0x5CA9B4) == 20
        assert cpu.mem_read(0x5C9C97, 1)[0] == side
        assert cpu.mem_read(0x5C9C96, 1)[0] == 1
        assert get(0x7E9C54) == side
        # Prepare a scripted arcade battle after the native reset, with no CSS writes.
        put(0x7E9B94, 0)
        invoke(0x49F280)
        assert get(0x5CA794) == 0x10
        cpu.mem_write(0x5C9C97, bytes([side]))
        put(0x7E9C54, side)
        invoke(0x479650, 1 << side)
        difficulty = invoke(0x428770)
        for port in (0, 1):
            cpu.reg_write(UC_X86_REG_ECX, 0x7D5EE0 + port * 0x12A0)
            invoke(0x46E420)
            fields = [int(port != side), 0, player if port == side else opponent, 0, port, 0, 0, 100, difficulty, 0, 0]
            cpu.mem_write(0x7B4370 + port * 0x2C, struct.pack("<11I", *fields))
        route = 0x7D5EE0 + side * 0x12A0
        cpu.mem_write(route, struct.pack("<12I", 0, 1, 0, opponent, 0xFF, 0, 0, stage, music, 0, 0, 0))
        put(0x7B4378 + (side ^ 1) * 0x2C, 7)  # Assert that the loader itself installs the route opponent.
        put(0x7B4370 + (side ^ 1) * 0x2C, 0)
        put(0x5CA9B4, 8)
        cpu.mem_write(0x5C9C96, b"\x01")
        # The VN commits the queued match before this native switch reloads the
        # screen ID. State 8 must select the native loader/VS object, not the menu.
        cpu.emu_start(0x48B3F3, 0x48B494, count=16)
        assert cpu.reg_read(UC_X86_REG_EIP) == 0x48B494
        put(context, 0x006762)
        put(0x7B6234, context)
        cpu.reg_write(UC_X86_REG_ECX, context + 0x100)
        invoke(0x485E40, context + 0x20, context + 0x24)
        assert get(0x5CA9B4) == 8 and get(0x7B6228) == stage
        assert [get(0x7B4378 + port * 0x2C) for port in (side, side ^ 1)] == [player, opponent]
        assert [get(0x7B4370 + port * 0x2C) for port in (side, side ^ 1)] == [0, 1]
        cpu.reg_write(UC_X86_REG_ECX, 1)
        cpu.reg_write(UC_X86_REG_ESP, stack)
        cpu.emu_start(0x5077D0, 0x507824, count=50)
        assert cpu.reg_read(UC_X86_REG_EIP) == 0x507824
        assert get(cpu.reg_read(UC_X86_REG_ESP) + 16) == context
        cpu.emu_start(0x4CB287, 0x4CB28E, count=2)
        assert cpu.reg_read(UC_X86_REG_ECX) == music
        cpu.emu_start(0x491B2A, 0x491B4F, count=30)
        assert cpu.reg_read(UC_X86_REG_EIP) == 0x491B4F and get(0x5CA9B4) == 1
        # The novel returns 0 at the arcade dialogue loader. A normal encounter
        # with a loaded script returns 1 and enters the dialogue state.
        for script_loaded, target, expected in ((0, 0x4CB687, 2), (1, 0x4CBA0C, 0xFB)):
            cpu.mem_write(0x513730, bytes([0xB8, script_loaded, 0, 0, 0, 0xC3]))
            cpu.ctl_remove_cache(0x513730, 0x513736)
            cpu.reg_write(UC_X86_REG_ESP, stack)
            cpu.emu_start(0x4CB9F2, target, count=40)
            assert cpu.reg_read(UC_X86_REG_EIP) == target
            assert get(0x7B40A4) == expected
            assert cpu.mem_read(0x5CB64A, 1)[0] == music
        put(0x5C5140, 0xFF)
        cpu.reg_write(UC_X86_REG_ECX, 0xFF)
        assert invoke(0x4CE120) == 0xFFFFFFFF
        for winner in (0, 1, 0xFF):
            put(0x131EB98, 1)
            put(0x5CA98C, 0)
            put(0x5CA9B4, 1)
            cpu.mem_write(0x5C5107, b"\x01")
            cpu.mem_write(0x5BB6A1, bytes([winner]))
            put(stack, stop)
            cpu.reg_write(UC_X86_REG_ESP, stack)
            cpu.reg_write(UC_X86_REG_ECX, context)
            cpu.emu_start(0x47AFA0, stop, count=200)
            assert cpu.reg_read(UC_X86_REG_EIP) == stop and get(0x5CA9B4) == 5
            assert cpu.mem_read(0x5BB6A1, 1)[0] == winner
            assert get(context + 4) == 3
            invoke(0x48B760)
            assert get(0x5CA9B4) == 25
            assert cpu.mem_read(0x5C9C96, 1)[0] == 1
            assert cpu.mem_read(0x5BB6A1, 1)[0] == winner


def fixture() -> Path:
    directory = BUILD / "fixture"
    portraits = directory / "portraits"
    portraits.mkdir(parents=True, exist_ok=True)
    copyfile(MODULE / "data/story.tsv", directory / "story.tsv")
    sample_audio = directory / "sample-bgm"
    (sample_audio / "bgm").mkdir(parents=True, exist_ok=True)
    copyfile(MODULE / "data/story.tsv", sample_audio / "story.tsv")
    copyfile(MODULE / "data/bgm.tsv", sample_audio / "bgm.tsv")
    copyfile(MODULE / "bgm" / "pier_night_demo.wav", sample_audio / "bgm" / "pier_night_demo.wav")
    picture = Image.new("RGBA", (100, 100))
    ImageDraw.Draw(picture).rectangle((50, 0, 99, 99), fill=(255, 64, 0, 255))
    picture.save(portraits / "preview_neutral.png")
    audio = directory / "audio-test"
    audio.mkdir(exist_ok=True)
    for name, frames in (("music", 7600), ("voice", 3000)):
        with wave.open(str(audio / f"{name}.wav"), "wb") as track:
            track.setparams((1, 2, 8000, 0, "NONE", ""))
            track.writeframes(b"\0\0" * frames)
    voiced = directory / "voice-scene"
    (voiced / "voices").mkdir(parents=True, exist_ok=True)
    copyfile(audio / "music.wav", voiced / "voices" / "sample.wav")
    (voiced / "story.tsv").write_text(
        "start\tvoice\npage\tvoice\tdone\t\tOne spoken line.\t\t\t\tsample\n"
        "page\tdone\t-\t\tAfter voice.\t\t\t\t\n", encoding="utf-8"
    )
    soundtrack = directory / "battle-audio"
    (soundtrack / "bgm").mkdir(parents=True, exist_ok=True)
    copyfile(audio / "music.wav", soundtrack / "bgm" / "test.wav")
    (soundtrack / "story.tsv").write_text(
        "start\tintro\npage\tintro\tfight\t\tBefore battle.\t\t\ttest\t\n"
        "battle\tfight\tend\tend\tend\npage\tend\t-\t\tAfter battle.\t\t\ttest\t\n",
        encoding="utf-8"
    )
    layers = directory / "layered"
    (layers / "portraits").mkdir(parents=True, exist_ok=True)
    (layers / "backgrounds").mkdir(exist_ok=True)
    Image.new("RGBA", (100, 100), (218, 55, 37, 255)).save(layers / "portraits/upper.png")
    Image.new("RGBA", (100, 100), (32, 82, 224, 255)).save(layers / "portraits/lower.png")
    Image.new("RGBA", (10, 10), (52, 99, 68, 255)).save(layers / "backgrounds/sky.png")
    (layers / "story.tsv").write_text(
        "start\tintro\n"
        "page\tintro\treply\tAlpha\tFirst.\tupper\tsky\t\t\n"
        "page\treply\tmore\tBeta\tReply.\tlower\t\t\t\n"
        "page\tmore\tfight\t\tAdditional.\t\t\t\t\n"
        "battle\tfight\tafter\tafter\tafter\n"
        "page\tafter\t-\t\tAfter the battle.\t\t\t\t\n"
        "window\tintro\tupper\treplace\tfast\n"
        "window\treply\tlower\treplace\tslow\n"
        "window\tmore\tupper\tappend\tinstant\n"
        "window\tafter\tnarration\treplace\tinstant\n"
        "clear\tafter\tlower\n",
        encoding="utf-8",
    )
    transition = directory / "transition"
    (transition / "backgrounds").mkdir(parents=True, exist_ok=True)
    copyfile(layers / "backgrounds/sky.png", transition / "backgrounds/sky.png")
    Image.new("RGBA", (10, 10), (148, 139, 32, 255)).save(transition / "backgrounds/dusk.png")
    (transition / "ui").mkdir(exist_ok=True)
    Image.new("RGBA", (512, 128), (106, 45, 128, 255)).save(transition / "ui/dialogue.png")
    (transition / "story.tsv").write_text(
        "layout\tstacked\nstart\tday\n"
        "page\tday\tdusk\t\tFirst.\t\tsky\t\t\n"
        "page\tdusk\t-\t\tSecond.\t\tdusk\t\t\n"
        "window\tday\tupper\treplace\tinstant\n"
        "window\tdusk\tlower\treplace\tinstant\n"
        "fade\tdusk\t60\n", encoding="utf-8",
    )
    pilot = directory / "pilot"
    pilot.mkdir(exist_ok=True)
    copyfile(MODULE / "pilot" / "story.tsv", pilot / "story.tsv")
    prologue = pilot / "prologue"
    for name in ("portraits", "backgrounds", "bgm"):
        (prologue / name).mkdir(parents=True, exist_ok=True)
    copyfile(layers / "portraits/upper.png", prologue / "portraits/neutral.png")
    copyfile(layers / "portraits/lower.png", prologue / "portraits/reply.png")
    copyfile(layers / "backgrounds/sky.png", prologue / "backgrounds/sky.png")
    copyfile(transition / "backgrounds/dusk.png", prologue / "backgrounds/dusk.png")
    copyfile(audio / "music.wav", prologue / "bgm/opening.wav")
    (prologue / "story.tsv").write_text(
        "start\topening_a\n"
        "page\topening_a\topening_cut\tAlpha\tOpening.\tneutral\tsky\topening\t\n"
        "scene\topening_cut\topening_hide\t60\tdusk\t\n"
        "scene\topening_hide\topening_b\t2\t\t\n"
        "page\topening_b\t-\tAlpha\tLast line.\treply\t\t\t\n"
        "window\topening_a\tupper\treplace\tinstant\n"
        "window\topening_b\tupper\treplace\tinstant\n"
        "visibility\topening_cut\tupper\twindow\thide\n"
        "visibility\topening_hide\tupper\twindow\tshow\n"
        "visibility\topening_hide\tupper\tportrait\thide\n"
        "visibility\topening_b\tupper\tportrait\tshow\n"
        "fade\topening_cut\t60\n", encoding="utf-8",
    )
    invalid = directory / "invalid-prologue"
    (invalid / "prologue").mkdir(parents=True, exist_ok=True)
    copyfile(pilot / "story.tsv", invalid / "story.tsv")
    copyfile(prologue / "story.tsv", invalid / "prologue/story.tsv")
    return directory


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=Path.cwd() if (Path.cwd() / "MBAA.exe").is_file() else DEFAULT_GAME)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--local-opening", action="store_true", help="Verify playback from the local original archives")
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("--rounds must be positive")
    BUILD.mkdir(exist_ok=True)
    subprocess.run(["cmd.exe", "/d", "/c", "vn_ingame\\build_candidate.cmd"], cwd=MOD, check=True)
    executable = BUILD / "offline_check.exe"
    subprocess.run(["cl.exe", "/nologo", "/O2", "/MT", "/EHsc", "/std:c++17", "/utf-8", "/W4",
                    f"/Fo{BUILD / 'offline_check.obj'}", f"/Fe{executable}",
                    str(MODULE / "offline_check.cpp")], cwd=MOD, check=True)
    assets = fixture()
    with (BUILD / "offline_check.txt").open("w", encoding="utf-8") as report:
        host = check_host(args.game)
        report.write(host)
        print(host, end="")
        for round_number in range(1, args.rounds + 1):
            result = subprocess.run([str(executable), str(assets)], capture_output=True, text=True)
            line = f"Round {round_number}\n{result.stdout}{result.stderr}"
            print(line, end="")
            report.write(line)
            if result.returncode:
                raise SystemExit(result.returncode)
        if args.local_opening:
            original = subprocess.run([sys.executable, str(MODULE / "local_opening.py"), "--check", str(executable)],
                                      capture_output=True, text=True)
            result_text = original.stderr + original.stdout
            print(result_text, end="")
            report.write(result_text)
            if original.returncode:
                raise SystemExit(original.returncode)


if __name__ == "__main__":
    main()
