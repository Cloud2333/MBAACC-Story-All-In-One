"""Compare installed arcade audio, route defaults and text templates to the original games."""
import argparse
import io
import math
import re
import struct
import subprocess
import sys
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import imageio_ffmpeg
import numpy as np
import pefile
import soundfile as sf
from scipy.signal import correlate, resample_poly
from PIL import Image

mod = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(mod / "source/patch"))
from asset_io import read_json, require
from build_v2_release import GAME, require_files
import legacy_stories as legacy
from arcade_stages import MBAC_DEFAULT_STAGES
from filepac import FilePac

extra = mod / "extra"


def mono(data):
    samples, rate = sf.read(io.BytesIO(data), dtype="float32", always_2d=True)
    divisor = math.gcd(rate, 8000)
    return resample_poly(samples.mean(axis=1), 8000//divisor, rate//divisor)


def track_pcm(data):
    cmd = [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-xerror", "-i", "pipe:0",
           "-ar", "8000", "-ac", "1", "-f", "f32le", "pipe:1"]
    return np.frombuffer(subprocess.run(cmd, input=data, capture_output=True, check=True).stdout, "<f4")


def compare(job):
    group, original, path = job
    decoder = track_pcm if group == "BGM" else mono
    a, b = decoder(original), decoder(path.read_bytes())
    require(min(len(a), len(b)) > 0 and abs(len(a)-len(b)) <= 650, (path.name, len(a), len(b)))
    limit = min(len(a), len(b))
    # Compressed WAVs and Vorbis can differ in initial decoder delay. Locate the
    # sub-frame shift on the loudest window, then compare the complete recording.
    window = min(4096, limit)
    starts = range(0, limit-window+1, window)
    i = max(starts, key=lambda j: np.dot(a[j:j+window], a[j:j+window]))
    low, high = max(0, i-650), min(len(b), i+window+650)
    offset = low + int(correlate(b[low:high], a[i:i+window], mode="valid", method="fft").argmax()) - i
    a, b = a[max(0,-offset):], b[max(0,offset):]
    limit = min(len(a),len(b))
    a, b = a[:limit], b[:limit]
    energy = float(np.dot(a,a) * np.dot(b,b))
    if energy < 1e-10:
        require(max(np.max(np.abs(a)), np.max(np.abs(b))) < .002, path.name)
    else:
        similarity = float(np.dot(a,b)) / math.sqrt(energy)
        require(similarity >= .94, (group, path.name, round(similarity, 4), offset))
    return group


def main():
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument("--game", type=Path, default=GAME)
    cli.add_argument("--donor", type=Path, help="MBAC/Re-ACT source root next to port_edition_ui.py")
    cli.add_argument("--react-music", type=Path, help="Re-ACT 10.p music archive")
    args = cli.parse_args()
    game = args.game.resolve()
    require_files(game / "0003.p", legacy.TEMPLATES_PATH)
    donor = args.donor
    if donor is None:
        hint = mod / ".build/original-path.txt"
        require(hint.is_file(), f"Specify --donor (missing {hint})")
        value = hint.read_text(encoding="utf-8-sig").strip()
        require(value, f"Specify --donor (empty {hint})")
        donor = Path(value)
    donor = donor.resolve()
    ac_dir = donor / "mbac_iso/MBACPC"
    react = donor / "react_ext"
    music = args.react_music or mod / ".build/react-original/10.p"
    if args.react_music is None and not music.is_file():
        music = react / "10.p" if (react / "10.p").is_file() else mod / ".build/react_iso/extracted/10.p"
    require_files(donor.parent / "port_edition_ui.py", donor / "MBACPC_mbacPC.exe", music,
                  donor / "MBACPC_10.p", donor / "MBACPC_04.p",
                  *(ac_dir / f"{n:02}.p" for n in (0, 1, 2)),
                  *(react / f"{n:02}.p" for n in (0, 1, 5, 6)))
    imageio_ffmpeg.get_ffmpeg_exe()
    sys.path.insert(0, str(donor.parent))
    import port_edition_ui as pkg

    def resource(pack, name, encryption=0):
        blob, table = pack
        offset, length = table[name]
        data = blob[offset:offset+length]
        return pkg.decrypt_payload(data, name, encryption) if encryption else data

    templates = read_json(legacy.TEMPLATES_PATH)
    with pefile.PE(str(donor / "MBACPC_mbacPC.exe")) as mbac_pe:
        defaults = struct.unpack("<28i", mbac_pe.get_data(0x92ee0, 28*4))
    for actor, stage in MBAC_DEFAULT_STAGES.items():
        require(stage == defaults[24 if actor == 28 else actor], (actor, stage))
    jobs = {}
    src_count = {}
    ac_voices = pkg.read_mbac_pk(ac_dir/"01.p")
    for edition, pack, limit in [("react", pkg.read_react_pk(react/"05.p"), 0x2173),
                                 ("mbac", ac_voices, 0x7b9)]:
        for name, script in templates[edition].items():
            source = pkg.decode_llif(resource(pack, name, limit)).decode("cp932", "replace").splitlines()
            require(source == script.splitlines(), (edition, name))
        src_count[edition] = len(templates[edition])
    ac_music = pkg.read_mbac_pk(donor/"MBACPC_10.p")
    react_music = pkg.read_react_pk(music)
    def enqueue(group, data, path):
        if path in jobs:
            other = jobs[path][1]
            if other != data:
                old, old_rate = sf.read(io.BytesIO(other), dtype="int16")
                new, new_rate = sf.read(io.BytesIO(data), dtype="int16")
                require(old_rate == new_rate and np.array_equal(old, new), (group, path))
            return
        jobs[path] = (group, data, path)
    for n in range(71,75):
        for ed, pack, ext in [("mbac", ac_music, "OGG"), ("react", react_music, "MP3")]:
            enqueue("BGM", resource(pack, f"{n}.{ext}"), extra/f"bgm/{ed}_talk{n}.ogg")
    for n in (98, 99):
        for ed, pack, ext in [("mbac", ac_music, "OGG"), ("react", react_music, "MP3")]:
            enqueue("BGM", resource(pack, f"{n}.{ext}"), extra/f"bgm/{ed}_special/bgmme{n}.ogg")
    for n, dest in [(90,"mbac_ed"),(91,"mbac_ed2")]:
        enqueue("BGM", resource(ac_music,f"{n}.OGG"), extra/f"bgm/{dest}.ogg")
    enqueue("BGM", resource(react_music, "96.MP3"), extra/"bgm/react_ed.ogg")
    for _, actor in legacy.REACT_CHARS.values():
        enqueue("BGM", resource(react_music,f"{100+actor}.MP3"), extra/f"bgm/react_ed{actor:02}.ogg")
    ac_wins = pkg.read_mbac_pk(donor/"MBACPC_04.p")
    ac_characters = pkg.read_mbac_pk(ac_dir/"02.p")
    for name, source in templates["mbac"].items():
        if name.endswith("_WIN.TXT"):
            actor = name.removesuffix("_WIN.TXT")
            rows = legacy._parse_win_entries((extra/"story/battle/mbac"/name.lower()).read_bytes())
            original_actor = "NECHAOS" if actor == "XNECHAOS" else actor
            wmt = resource(ac_characters, original_actor + ".WMT", 0x7b9)
            source_rows = legacy._parse_win_entries(source.encode("cp932"))
            require(len(wmt) == 4 + 294 * len(rows), name)
            require(struct.unpack_from("<I", wmt)[0] == len(source_rows) == len(rows), name)
            for i, (row, original) in enumerate(zip(rows, source_rows), 1):
                offset = 4 + (i - 1) * 294
                opponent, condition, expression, sound, text = struct.unpack_from("<3H32s256s", wmt, offset)
                require((opponent, condition, expression, sound.split(b"\0")[0], text.split(b"\0")[0]) == original, (name, i))
                require(row[:2] == (legacy.MBAC_WIN_CID_MAP.get(opponent, opponent), condition), (name, i))
                cue = row[3].decode().removesuffix(".adx")
                voice = f"{original_actor}_WIN{i:02}.OGG"
                if actor == "G_CHAOS" and voice not in ac_wins[1] and cue == "mbac_nechaos_v08":
                    voice = "NECHAOS_WIN08.OGG"
                enqueue("AC voice", resource(ac_wins, voice, 0x7b9), extra/f"se/windemo_se/{cue}.ogg")
        else:
            for cue in re.findall(r"(?m)^SE\s+(\w+)",source):
                enqueue("AC voice", resource(ac_voices,cue.upper()+".OGG",0x7b9), extra/f"se/story_se/mbac_{cue.lower()}.ogg")
    react_voices = pkg.read_react_pk(react/"06.p")
    for name, source in templates["react"].items():
        match = re.fullmatch(r"([A-Z_&]+?)(?:_START|\d\d)\.EX3",name)
        if not match or match[1] not in legacy.REACT_CHARS:
            continue
        char = match[1]
        actor = legacy.REACT_CHARS[char][1]
        for token in re.findall(r"(?m)^VP\s+(\S+)",source):
            enqueue("Re-ACT dialogue", resource(react_voices,f"{char}_AC{token}.WAV".upper(),0x2173),
                    extra/f"se/story_se/mbac_r{actor:02}_{token.lower()}.ogg")
    roles = {**legacy.REACT_CHARS, "WLEN": ("wlen",23), "AOKO": ("aoko",22), "F_CIEL": ("p_ciel",19)}
    win_tables = pkg.read_react_pk(react/"01.p")
    for char, (stem, _) in roles.items():
        wmt = resource(win_tables, char + ".WMT", 0x2173)
        rows = legacy._parse_win_entries((extra/f"story/battle/react/{stem}_win.txt").read_bytes())
        require(struct.unpack_from("<I",wmt)[0] == len(rows), char)
        poses = legacy.REACT_ARCADE_WIN_EXPRESSIONS.get(stem, {})
        for i, (opp, cond, expr, cue, _) in enumerate(rows):
            source_opp, source_cond, source_expr = struct.unpack_from("<3H", wmt, 4 + 262*i)
            require((legacy.REACT_TABLE_CID_MAP.get(source_opp, source_opp), source_cond,
                    poses.get(i + 1, source_expr)) == (opp, cond, expr), (char, i))
            name = f"{char}_WIN{i+1:02}.WAV"
            if cue == b"silent.adx":
                require(name not in react_voices[1] or react_voices[1][name][1] == 124, name)
                continue
            enqueue("Re-ACT victory", resource(react_voices,name,0x2173),
                    extra/"se/windemo_se"/(cue.decode().removesuffix(".adx")+".ogg"))
    stock_art = FilePac(game/"0003.p")
    portrait_count = 0
    for edition, pack, names, limit in (
        ("react", pkg.read_react_pk(react/"00.p"), {cid:name for name, (_,cid) in roles.items()}, 0x2173),
        ("mbac", pkg.read_mbac_pk(ac_dir/"00.p"), {
            **{cid:name.replace("&","_AND_") for name, (_,cid) in roles.items()},
            20:"NECO",25:"NECHAOS",26:"DAMIEN",27:"G_CHAOS",28:"KISHIMA"}, 0x7b9),
    ):
        ui = extra / f"ui_{edition}"
        for path in ui.glob("win_chara_*.png"):
            char, expr = re.fullmatch(r"win_chara_(\d\d)(\d\d)",path.stem).groups()
            require(char != "17", path)
            prefix = f"WIN_{names[int(char)]}{expr}_0"
            image = pkg.load_ex3_img(*pack, prefix+".EX3",limit)
            image.putalpha(pkg.load_ex3_img(*pack,prefix+"_M.EX3",limit).convert("L"))
            with Image.open(path) as actual:
                require(image.tobytes() == actual.convert("RGBA").tobytes(), path.name)
            portrait_count += 1
        for variant in range(3):
            require(f"grp/win_aa/win_chara/win_chara_17{variant:02}.png" in stock_art.entries, variant)
        for i in range(7 if edition=="react" else 6):
            prefix = f"ED_STAFF{i:02}"
            image = pkg.load_ex3_img(*pack,prefix+".EX3",limit)
            image.putalpha(pkg.load_ex3_img(*pack,prefix+"_M.EX3",limit).convert("L"))
            with Image.open(ui/f"ed_staff{i:02}.png") as actual:
                require(image.tobytes() == actual.convert("RGBA").tobytes(), (edition, i))
        if edition == "react":
            card = pkg.load_ex3_img(*pack,"ED_END01.EX3",limit)
            card.putalpha(pkg.load_ex3_img(*pack,"ED_END01_M.EX3",limit).convert("L"))
            board = Image.new("RGBA",(640,480),"black")
            board.alpha_composite(card.resize((128,64), Image.Resampling.LANCZOS),(512,416))
            with Image.open(extra/"grp/ending/ed_bg/ed_chabg59b_00.dds") as actual:
                require(board.tobytes() == actual.convert("RGBA").tobytes(), "Re-ACT ending card")
    with ThreadPoolExecutor(4) as pool:
        counts = Counter(pool.map(compare, jobs.values()))
    print(f"Donor scripts matched {src_count}, native AC stage defaults 29, victory portraits {portrait_count}, staff sheets 13, original TRY AGAIN card; recording matches {dict(counts)}")


if __name__ == "__main__":
    main()
