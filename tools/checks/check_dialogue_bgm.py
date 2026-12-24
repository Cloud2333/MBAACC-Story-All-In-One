"""Check original dialogue loop metadata and native application of it."""

from collections import Counter
import io
import re
import struct

import pefile
import soundfile as sf

from check_arcade_endings import MOD, ROOT, settings
from filepac import FilePac
from native_x86 import unicorn
from unicorn.x86_const import UC_X86_REG_EBX, UC_X86_REG_ECX, UC_X86_REG_ESP


def loop_values(config, track):
    row = config[f"BGM_{track:03}"]
    return row["File"], row.getint("IsLoop"), row.getfloat("LoopPos")


def check_native_loop(image, track, loop, seconds):
    uc = unicorn.Uc(unicorn.UC_ARCH_X86, unicorn.UC_MODE_32)
    uc.mem_map(0x400000, 0xF40000)
    uc.mem_write(0x400000, image)
    uc.mem_map(0x1600000, 0x2000)
    sound, decoder = 0x1600000, 0x1600400
    uc.reg_write(UC_X86_REG_EBX, track * 0x30)
    uc.reg_write(UC_X86_REG_ECX, sound)
    uc.reg_write(UC_X86_REG_ESP, 0x1601000)
    uc.mem_write(0x7CF224 + track * 0x30, struct.pack("<Id", loop, seconds))
    uc.mem_write(sound + 0x54, struct.pack("<I", 2))
    uc.mem_write(sound + 0x38, struct.pack("<I", decoder))
    uc.emu_start(0x5215B1, 0x5215E1, count=20)
    assert struct.unpack("<I", uc.mem_read(sound + 0x80, 4))[0] == loop
    assert struct.unpack("<d", uc.mem_read(sound + 0x88, 8))[0] == seconds
    assert struct.unpack("<d", uc.mem_read(decoder + 0x308, 8))[0] == seconds


def main():
    bgm = FilePac(ROOT / "0001.p")
    stock = settings(bgm.read("bgm/bgm.txt"))
    extra = MOD / "extra"
    config = settings((extra / "bgm/bgm.txt").read_bytes())
    with pefile.PE(str(ROOT / "MBAA.exe")) as host_pe:
        host = host_pe.get_memory_mapped_image()
    pack = __import__("json").loads((MOD / "coverage.json").read_text(encoding="utf-8"))["pack_directory"]
    localized = FilePac(MOD / pack / "0007.p")

    for edition, ids in [("AACC", {71, 72, 73, 74, 75, 93}),
                         ("mbac", {64, 65, 66, 67}), ("react", {60, 61, 62, 63})]:
        if edition == "AACC":
            original, offset = stock, 0
            scenes = {name: localized.read(name) for name in localized.entries if "/battle/jpn/" in name}
        else:
            original = settings((extra / f"bgm/bgm_{edition}.txt").read_bytes())
            offset = 7 if edition == "mbac" else 11
            paths = {p.name: p for p in (extra / f"story/battle/{edition}").glob("*.txt")}
            paths.update({p.name: p for p in (extra / f"arcade_revised/story/battle/{edition}").glob("*.txt")})
            scenes = {name: path.read_bytes() for name, path in paths.items()}
        uses = Counter()
        checked = 0
        for name, data in scenes.items():
            if name.endswith(("_win.txt", "_ending.txt", "_table.txt")):
                continue
            tracks = [int(v) for v in re.findall(rb"(?m)^\s*BP[ \t]+(\d+)", data)]
            if re.search(rb"(?m)^\s*MD[ \t]+", data):
                assert tracks, name
            checked += 1
            uses.update(tracks)
        assert set(uses) == ids, (edition, uses)
        for track in sorted(ids):
            name, loop, seconds = loop_values(config, track)
            ref_name, ref_loop, ref_seconds = loop_values(original, track + offset)
            expected_name = ref_name if edition == "AACC" else f"{edition}_talk{track + offset}"
            assert (name, loop, seconds) == (expected_name, ref_loop, ref_seconds), (edition, track)
            rel = f"bgm/{name.lower()}.ogg"
            calibrated = extra / "audio_aacc" / rel
            if edition == "AACC":
                assert not calibrated.exists()
                info = sf.info(io.BytesIO(bgm.read(rel)))
            else:
                info = sf.info(calibrated if calibrated.is_file() else extra / rel)
                raw = sf.info(extra / rel)
                assert (raw.frames, raw.samplerate, raw.channels) == (info.frames, info.samplerate, info.channels)
            start = round(seconds * info.samplerate)
            assert 0 <= start < info.frames
            check_native_loop(host, track, loop, seconds)
            print(f"{edition:>5} {track:03} {name:>12} | {uses[track]:2} uses | "
                  f"{'loop' if loop else 'once'} @ {seconds:6.3f} s | {info.duration:6.2f} s")
        print(f"{edition}: {checked} scripts")


if __name__ == "__main__":
    main()
