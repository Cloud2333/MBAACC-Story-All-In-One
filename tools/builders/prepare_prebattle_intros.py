"""Build and audit private VS / TAG first-round assets without launching the game.

python -B tools/builders/prepare_prebattle_intros.py --mb2002 DISC.zip --react DIR --mbac DISC.zip
python -B tools/builders/prepare_prebattle_intros.py

The two disc sources can also be ISOs or extracted pack directories. Re-ACT
uses the extracted installation. MBAACC_{MB2002,REACT,MBAC}_SOURCE are the
corresponding environment overrides. A fresh build checks the active staged
v2 release. With no sources, replay the pinned cache even before staging.
Only .build/work/prebattle_v2 is written. No unpacked legacy files are saved.
"""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from contextlib import ExitStack
from functools import lru_cache
from io import BytesIO
import json
import math
import os
from pathlib import Path
import re
import struct
import subprocess
import sys
from types import SimpleNamespace
import zipfile

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / p) for p in ("source/patch", "vn_ingame/research")]

import imageio_ffmpeg
import numpy as np
import pefile
from PIL import Image
import pyloudnorm
from scipy.signal import correlate, resample_poly
import soundfile as sf

from asset_io import (
    STOCK_EXE, default_game_dir, relative_files, require, sha256_bytes as digest, sha256_file,
)
from catalog import ActivePointer, Catalog, LOCALES, MODES, atomic_write, normalize_path, resolve
from filepac import FilePac
from ac_pack import AcPack
from mb2002_catalog import iso_files, Pack
from story_audio import read
import tag_ha6 as ha
from unpack_mb2002 import DAT_HEADER, DAT_KEYS, DAT_MAGIC, mix

# --- Constants & Slot Tables ---

WORK = ROOT / ".build/work"
OUTPUT = WORK / "prebattle_v2"
STAGE = ROOT / ".build/stage/v2_release"
MANIFEST = "prebattle_v2_manifest.json"
CACHE_SHA = "92b43b35213e82aecd4702c9ea2fae2528e93269a433c9bafcd79626bdcf36fa"
PREFIX = "common/base/prebattle/"
SE = "se/battle_se/"
VN_BATTLE = "common/vn/battle/" + SE
VN95 = VN_BATTLE + "vn_gakiha95.ogg"
VN_HASH = "a9a49a09a4d14469aee2368a09ae30b25a1b14d272066d066794fffd0c6d20d2"
VN_SOURCE_HASH = "8b23a4694ca70695d6a9e48b947b30398c13f874e200b09ae3a5dc1f29e5b53a"
TARGET = -13.607776
# Canonical source evidence AND the hashes of all delivered Vorbis streams.
PROOF_SHA = "874eb83fa3c9595d7966aa23a348b780cc804400707f6c89d5d3b0b3fefd641c"
SOURCES = {
    "mb2002": {
        "mb.exe": "ca52fa1e1dd3f0dbc1eee7c420046bd2b4c4df23f48f946196bdf0c96c0fcc00",
        "data01.p": "ff13844ef10cc9e1567c2b418af927b755e721db6522e53866b74de52382973b",
        "data03.p": "7117f6a5288300aac184460195e3d724c01bfa5d079fe1b063f03ae86bc49b9d",
    },
    "react": {
        "mbr.exe": "119b36d50be6bfca73bf810afcc5f890f21e4103c82aac1f6b5c05c8eacdd5c6",
        "01.p": "8616b745b53bcbdb5d8f9319f0c71ae2246561779f43ff3954c043abf0e3162f",
        "06.p": "37bdaebb296946d1980714179af257151c6c320b863a15910ba8780c8b300231",
    },
    "mbac": {
        "mbacpc.exe": "702666cc1371a981e03953f423c912e8b95c76f7713aea6443888c86132a25f4",
        "02.p": "bf47507af39b71399e4019ec9fdc4c3d229a49dd4de5ba6cc43f1b6ba6ba2cb8",
        "04.p": "063b026070869b0d72fdb2ebe64baf71ed409636a4eea2b07fca1759ba00e242",
    },
}

# Never assign a silent slot with an unrelated HA6 user. In particular Shiki
# V5 and V49 are unbound but referenced outside PAT 50 in the Steam tables.
SLOTS = {
    "akiha": {"pb_akiha52_02": 248, "pb_akiha52_ra": 52},
    "kohaku": {"pb_kohaku61_02": 225, "pb_kohaku61_ra": 226},
    "akaakiha": {"pb_akaakiha36_02": 248},
    "shiki": {"pb_shiki48_02": 248, "pb_shiki49_02": 249,
              "pb_shiki05_ra": 236, "pb_shiki06_ac": 237},
    "arc": {"pb_arc46_02": 46, "pb_arc05_ra": 248},
    "hisui": {"pb_hisui46_leg": 248},
    "miyako": {"pb_miyako41_02": 41},
    "m_hisui": {"pb_m_hisui45_ra": 45, "pb_m_hisui46_ra": 46},
    "ciel": {"pb_ciel48_02": 48, "pb_ciel48_ra": 49, "ciel56": 56},
    "g_akiha": {"pb_gakiha95": 95},
    "m_hisui_m": {"m_hisui_b0aa500": 222},
    "neco_p": {"neco_b0aa502": 200},
    "kohaku_m": {"kohaku_b0aa500": 200},
    "m_hisui_p": {"m_hisui_b0aa600": 216},
    "nero": {"nero52": 52},
    "p_arc": {"sarc_b2aa000": 0, "arc_b0cc002": 152, "arc_b0cc003": 153},
}
TAKES = {key: ({"02": "mb2002", "leg": "mb2002", "ra": "react", "ac": "mbac"}[suffix], voice)
         for slots in SLOTS.values() for key in slots if key.startswith("pb_") and key != "pb_gakiha95"
         for voice, suffix in [key[3:].rsplit("_", 1)]}
CANDIDATES = ("akiha52 akaakiha36 akaakiha101 kohaku61 shiki05 shiki06 shiki48 shiki49 "
              "m_hisui45 m_hisui46 gakiha95 nero52 hisui46 arc05 arc46 miyako41 ciel48 ciel56 "
              "neco01 wlen01 nanaya27 nanaya28 nanaya01 nanaya02 nanaya03 nanaya04 nanaya05").split()


# --- Legacy Disc Extraction & PAT Evidence Audit ---

def serialize(obj):
    return (json.dumps(obj, sort_keys=True, ensure_ascii=False, allow_nan=False, indent=2) + "\n").encode()


def source_files(edition, path):
    """Read each requested file once in disc order. No mount, temp tree or installer."""
    pins = SOURCES[edition]
    with ExitStack() as stack:
        if path.is_dir():
            root = next((p for p in (path, path / "MBACPC", path / "MeltyBlood", path / "MELTYB~1")
                         if (p / next(iter(pins))).is_file()), path)
            regions = {k: (0, 0) for k in pins}
            stream = None
        else:
            disc = path
            if zipfile.is_zipfile(path):
                archive = stack.enter_context(zipfile.ZipFile(path))
                member, = [f for f in archive.namelist() if f.lower().endswith(".iso")]
                disc = zipfile.Path(archive, member)
            regions = {}
            for file, span in sorted(iso_files(disc).items(), key=lambda kv: kv[1]):
                name = Path(file).name.lower()
                if name in pins:
                    require(name not in regions, f"Duplicate disc entry {name}")
                    regions[name] = span
            require(regions.keys() == pins.keys(), f"{edition}: missing {pins.keys() - regions.keys()}")
            stream = stack.enter_context(disc.open("rb"))
        for name, (offset, length) in regions.items():
            if stream is None:
                raw = (root / name).read_bytes()
            else:
                stream.seek(offset)
                raw = stream.read(length)
            require(digest(raw) == pins[name], f"Unexpected {edition}/{name} SHA-256")
            yield name, raw
            del raw


def extract(raw, name, wanted, ac):
    """Project Pack for MB/Re-ACT and the 72-byte PKFileInfo variant for AC."""
    if not ac:
        view = SimpleNamespace(name=name, stat=lambda: SimpleNamespace(st_size=len(raw)),
                               open=lambda mode: BytesIO(raw))
        pack = Pack(view)
        require(not any("SELIST" in k for k in pack.entries), name)
        return {k: pack.read(pack.entries[k]) for k in wanted if k in pack.entries}
    require(raw.startswith(b"PKFileInfo\0"), name)
    pack = AcPack(raw)
    count, pos = pack.count, pack.body
    require(count in (190, 2174) and pos < len(raw), name)
    found, seen = {}, set()
    for i in range(count):
        record = pack.record(i)
        key = record.leaf.decode("cp932").upper()
        require(key and key not in seen and "SELIST" not in key
                and record.offset == pos and record.size, (name, i, key))
        seen.add(key)
        pos += record.size
        if key in wanted:
            found[key] = record.payload(raw)
    require(pos == len(raw), f"{name}: trailing data")
    return found


def legacy_pat(data, pid, old):
    """Bounds-check the frame, IF and EF tables and dereference frame-local slots."""
    offsets = struct.unpack_from("<256I", data, 0x44)
    end = struct.unpack_from("<I", data, 0x14)[0]
    start = offsets[pid]
    if start == 0xffffffff:
        return []
    require(DAT_HEADER <= start < end <= len(data), (pid, start, end))
    block = data[start:min((p for p in offsets if start < p < end), default=end)]
    if old:
        n, head, stride = block[0], 20, 116
        ia, ea = struct.unpack_from("<ii", block, 12)
        i_spec, e_spec = (82, 3, "<7i"), (88, 4, "<BB9h")
    else:
        n, head, stride = ha._word(block, 0), 68, 216
        ia, ea = struct.unpack_from("<ii", block, 20)
        i_spec, e_spec = (116, 8, "<13i"), (132, 8, "<hh12i")
    ea = len(block) if ea == -1 else ea
    ia = ea if ia == -1 else ia
    require(head + n * stride <= ia <= ea <= len(block), f"PAT {pid} table bounds")

    def commands(frame, spec, lo, hi):
        at, count, fmt = spec
        step = struct.calcsize(fmt)
        require((hi - lo) % step == 0, (pid, frame, fmt))
        for index in struct.unpack_from(f"<{count}h", block, head + frame * stride + at):
            if index == -1:
                continue
            require(0 <= index < (hi - lo) // step, (pid, frame, index))
            row = list(struct.unpack_from(fmt, block, lo + step * index))
            while len(row) > 2 and not row[-1]:
                row.pop()
            yield row

    return [(list(commands(i, i_spec, ia, ea)), list(commands(i, e_spec, ea, len(block))))
            for i in range(n)]


def voice_range(command):
    _, _, first, _, count = (command + [0, 0, 0])[:5]
    return range(first, first + max(1, count))


def evidence(edition, stem, data):
    old = edition == "mb2002"
    pats = [50]
    if stem == "miyako":
        pats.extend([80, 81, 82])
    elif stem == "m_hisui" and not old:
        pats.append(237)
    elif stem == "nero" and edition == "mbac":
        # Hantei4 frame 50.17, terminal transfer to PAT 46.
        at = ha._word(data, 0x44 + 50 * 4) + 68 + 17 * 216
        require(data[at + 11:at + 14] == b"\x00\x2e\x00", "Nero 50.17 -> 46")
        pats.append(46)
    result = {}
    for pid in pats:
        frames = legacy_pat(data, pid, old)
        require(frames, (edition, stem, pid))
        for i, (ifs, effects) in enumerate(frames):
            checks = [c for c in ifs if c[0] in (8, 14, 21, 32)]
            events = [e for e in effects if e[:2] in ([9, 1], [6, 254]) or e[0] == 1]
            if checks or events:
                result[f"{pid}.{i}"] = dict(conditions=checks, effects=events)
    if stem == "shiki" and edition == "react":
        uses = [(pid, f, n) for pid in range(256) for f, (_, effects) in enumerate(legacy_pat(data, pid, False))
                for e in effects if e[:2] == [9, 1] for n in voice_range(e) if n in (48, 49)]
        require(uses == [(50, 14, 48)], f"Re-ACT Shiki V48/49 references: {uses}")
    return result


def verify_legacy(edition, audit):
    """Match the actual condition, creation chain and E9 voice range, not a filename alone."""
    old = edition == "mb2002"
    ac = edition == "mbac"

    def check(stem, frame, kind, expected):
        rows = audit[stem][frame][kind]
        require(any(row[:len(expected)] == expected for row in rows), (edition, stem, frame, expected))

    def voice(stem, frame, slot, count=1):
        require(any(e[:2] == [9, 1] and voice_range(e) == range(slot, slot + count)
                    for e in audit[stem][frame]["effects"]), (edition, stem, frame, slot, count))

    for char, at, opponent, target, cue, slot in [
        ("akiha", 0, 6, 8, 17, 52), ("kohaku", 0, 3, 12 if ac else 21, 12 if ac else 21, 61),
        ("arc", 6, 7, 22, 23, 46 if old else 5), ("hisui", 1, 7, 10, 10, 46),
        ("gakiha", 1, 7, 12, 12, 95), ("shiki", 0, 1, 14, 14, 6 if ac else 48),
    ]:
        check(char, f"50.{at}", "conditions", [21, target, opponent])
        voice(char, f"50.{cue}", slot)
    check("shiki", "50.0", "conditions", [21, 15, 15])
    voice("shiki", "50.15", 49 if old else 5, 1 if old else 2)
    check("ciel", "50.0", "conditions", [32, 32])
    check("ciel", "50.0", "conditions", [8, 32, 128])
    voice("ciel", "50.33", 48, 3)
    voice("nanaya", "50.1", 27 if old else 1, 2 if old else 5)
    require(not any(c[0] == 21 for f in audit["nanaya"].values() for c in f["conditions"]), edition)
    for child in (80, 81, 82):
        check("miyako", "50.17", "effects", [1, child])
    check("miyako", "50.17", "conditions", [14, 1, 1, 4])
    check("miyako", "50.16", "effects", [6, 254])
    voice("miyako", "82.13", 41)
    if old:
        check("miyako", "50.0", "conditions", [8, 17, 6])
        check("akaakiha", "50.0", "conditions", [21, 7, 7])
        voice("akaakiha", "50.7", 36)
    else:
        require("50.0" not in audit["miyako"], edition)
        voice("akaakiha", "50.17", 101)
        voice("ciel", "50.36", 56)
        check("m_hisui", "50.0", "conditions", [8, 5, 3])
        check("m_hisui", "50.5", "effects", [1, 237])
        voice("m_hisui", "237.2", 45, 2)
        voice("neco", "50.0" if not ac else "50.1", 1, 2)
        voice("wlen", "50.0" if not ac else "50.1", 1, 3 if not ac else 2)
    if ac:
        check("nero", "50.0", "conditions", [21, 17, 27])
        voice("nero", "46.3", 52)


def legacy_sources(edition, path):
    old, ac = edition == "mb2002", edition == "mbac"
    ext = ".OGG" if ac else ".WAV"
    stems = {re.sub(r"\d+$", "", voice) for voice in CANDIDATES}
    if old:
        stems -= {"m_hisui", "neco", "wlen"}
    keys, audit, files = None, {}, {}
    for name, raw in source_files(edition, path):
        if name.endswith(".exe"):
            # These releases construct the name directly. There is no per-character
            # Steam-style SeList. Verify the native format and a code reference.
            with pefile.PE(data=raw, fast_load=True) as exe:
                base = exe.OPTIONAL_HEADER.ImageBase
                image = exe.get_memory_mapped_image()
                fmt = b".\\effect\\%s%02d" + ext.lower().encode() + b"\0"
                addr = base + image.index(fmt)
                require(struct.pack("<I", addr) in image, f"{edition}: battle sound loader")
                if old:
                    keys = [exe.get_data(k - base, 64).split(b"\0", 1)[0] for k in DAT_KEYS]
        elif name in ("data03.p", "01.p", "02.p"):
            table = extract(raw, name, {s.upper() + ".DAT" for s in stems}, ac)
            for stem in sorted(stems):
                data = table[stem.upper() + ".DAT"]
                if old:
                    head = mix(data[:DAT_HEADER], keys[0])
                    require(head.startswith(DAT_MAGIC), stem)
                    if stem == "miyako":
                        start, size = struct.unpack_from("<II", head, 28)
                        sprites = mix(data[start:start + size], keys[2])
                        require(sprites[0x3278:0x32e8] == SATSUKI_COLORS, "MB2002 cameo palette")
                    data = head + mix(data[DAT_HEADER:ha._word(head, 20)], keys[1])
                else:
                    require(data.startswith(b"Hantei4\0"), stem)
                audit[stem] = evidence(edition, stem, data)
            del table
        else:
            voices = extract(raw, name, {s.upper() + ext for s in CANDIDATES}, ac)
            files = {k[:-4].lower(): v for k, v in voices.items()}
        del raw
    verify_legacy(edition, audit)
    return files, dict(packs=SOURCES[edition], voice_format=fmt[:-1].decode().replace("\\", "/"),
                       format_va=hex(addr), pat=audit)


# --- Audio Measurement & Calibration ---

@lru_cache(maxsize=8)
def _meter(rate):
    return pyloudnorm.Meter(rate)


@lru_cache(maxsize=1)
def _ffmpeg_exe():
    return imageio_ffmpeg.get_ffmpeg_exe()


def loudness(y, rate):
    # Retain high-frequency content at the original sample rate. Only short
    # cues need zero padding to one BS.1770 integration block.
    if len(y) < int(rate * .4):
        y = np.pad(y, ((0, int(rate * .4) - len(y)), (0, 0)))
    return _meter(rate).integrated_loudness(y)


def measure(samples, rate):
    require(rate > 0 and len(samples) and np.isfinite(samples).all(), "Invalid audio")
    return dict(hz=rate, channels=samples.shape[1], frames=len(samples),
                seconds=round(len(samples) / rate, 5),
                lufs=round(float(loudness(samples, rate)), 5),
                rms_dbfs=round(10 * math.log10(np.mean(samples.astype(float) ** 2)), 5))


def signal(raw):
    samples, rate = read(raw)
    factor = math.gcd(11025, rate)
    x = resample_poly(samples.mean(axis=1), 11025 // factor, rate // factor)
    x -= x.mean()
    return x / np.linalg.norm(x)


def similarity(x, y):
    return round(float(np.max(np.abs(correlate(x, y, mode="full", method="fft")))), 5)


def ffmpeg(data, *args):
    return subprocess.run([_ffmpeg_exe(), "-nostdin", "-hide_banner", "-nostats",
                           "-xerror", *args], input=data, capture_output=True, check=True)


def inspect_audio(raw):
    y, rate = read(raw)
    stats = measure(y, rate)
    report = ffmpeg(raw, "-i", "pipe:0", "-af", "loudnorm=I=-14:LRA=11:TP=-1:print_format=json",
                    "-f", "null", "-").stderr
    meter = json.loads(report[report.rindex(b"{"):report.rindex(b"}") + 1])
    peak = 20 * math.log10(np.max(np.abs(resample_poly(y, 4, 1, axis=0))))
    stats.update(ffmpeg_lufs=float(meter["input_i"]), ffmpeg_dbtp=float(meter["input_tp"]),
                 peak_4x_dbtp=round(peak, 4))
    return stats


def vorbis(samples, rate, *filters):
    """Encode native PCM without timestamp metadata or randomized Ogg stream serials."""
    return ffmpeg(samples.astype("<f4", copy=False).tobytes(), "-loglevel", "error", "-f", "f32le",
                  "-ar", str(rate), "-ac", str(samples.shape[1]), "-i", "pipe:0", *filters,
                  "-map_metadata", "-1", "-c:a", "libvorbis", "-q:a", "6", "-flags:a", "+bitexact",
                  "-fflags", "+bitexact", "-serial_offset", "0", "-f", "ogg", "pipe:1").stdout


def encode(raw, *, tolerance=.08):
    """Adjust on decoded audio, retaining the full clip and its native mono rate."""
    y, rate = read(raw)
    require(y.shape[1] == 1 and rate in (22050, 44100), "Unexpected source PCM")
    gain, ceiling = TARGET - loudness(y, rate), -2.0
    for _ in range(20):
        filters = (f"volume={gain:.5f}dB,alimiter=limit={10 ** (ceiling / 20):.7f}:"
                   "attack=2:release=15:level=false:latency=true")
        ogg = vorbis(y, rate, "-af", filters)
        stats = inspect_audio(ogg)
        peak = max(stats["ffmpeg_dbtp"], stats["peak_4x_dbtp"])
        error = TARGET - stats["lufs"]
        if abs(error) <= tolerance and peak <= -1.05:
            return ogg, dict(gain_db=round(float(gain), 5), ceiling_db=round(ceiling, 5),
                             input=measure(y, rate), sha256=digest(ogg))
        if peak > -1.05:
            ceiling -= peak + 1.35
        gain += error * 1.35
    raise ValueError(f"Calibration did not converge: {stats}")


def source_build(paths, stock, release):
    files, inputs = {}, {}
    for ed, path in paths.items():
        files[ed], inputs[ed] = legacy_sources(ed, path)
    require(digest(files["react"]["gakiha95"]) == VN_SOURCE_HASH, "VN95 is not the RA take")
    clips, comparisons = {}, {}
    with stock.batch_reader() as read_stock:
        for key in CANDIDATES:
            data = {ed: voices[key] for ed, voices in files.items() if key in voices}
            waves = {ed: signal(b) for ed, b in data.items()}
            if SE + key + ".wav" in stock.entries:
                waves["steam"] = signal(read_stock(SE + key + ".wav"))
            row = {ed: dict(sha256=digest(b), seconds=round(sf.info(BytesIO(b)).duration, 5))
                   for ed, b in data.items()}
            for a, b in (("mb2002", "react"), ("react", "mbac"), ("react", "steam"), ("mbac", "steam")):
                if a in waves and b in waves:
                    row[f"rho_{a}_{b}"] = similarity(waves[a], waves[b])
            comparisons[key] = row
    for key in "akiha52 kohaku61 hisui46 shiki05 shiki06 arc05 miyako41 m_hisui45 m_hisui46 ciel48".split():
        require(comparisons[key]["rho_react_mbac"] > .98, key)
    for key in ("akiha52", "kohaku61", "ciel48"):
        require(comparisons[key]["rho_mb2002_react"] < .2, key)
    for key in ("hisui46", "miyako41"):
        require(comparisons[key]["rho_mb2002_react"] > .99, key)
    for key in ("nero52", "ciel56", "wlen01"):
        require(comparisons[key]["rho_react_steam"] > .98, key)
    for key in ("shiki48", "shiki49"):
        y, rate = read(files["react"][key])
        comparisons[key]["react"].update(measure(y, rate),
            rms_deciles=[round(float(np.sqrt(np.mean(p ** 2))), 4) for p in np.array_split(y, 10)])

    # Include unrelated stems, common SE, alternate names and both release layers.
    # Only this source audit needs to perform the exhaustive lag search.
    targets = {key: signal(files[ed][voice]) for key, (ed, voice) in TAKES.items()}
    best = {key: (0, "") for key in targets}
    def compare(name, raw):
        y = signal(raw)
        for key, x in targets.items():
            best[key] = max(best[key], (similarity(x, y), name))

    with stock.batch_reader() as get:
        for k in stock.entries:
            if k.startswith(SE):
                compare("0005.p/" + k, get(k))
    # Keep the duplicate-take proof against the original VN recordings, before gain and compression.
    for path in sorted((release / "common/mbac" / SE).glob("*")):
        compare("common/mbac/" + SE + path.name, path.read_bytes())
    source = ROOT / "vn_ingame/packages/react-story-opening"
    for path in sorted((source / "battle" / SE).glob("vn_gakiha*.wav")):
        compare(VN_BATTLE + path.name, path.read_bytes())
    encodes = {}
    for key, (ed, voice) in TAKES.items():
        score, match = best[key]
        require(score < .95, f"{key} duplicates {match} ({score})")
        clips[key], settings = encode(files[ed][voice])
        encodes[key] = dict(settings, edition=ed, source_key=voice, best_existing=match, rho=score)
    return clips, dict(inputs=inputs, comparison=comparisons, encodes=encodes)


def audio_assets(paths, stock, release):
    if paths:
        clips, proof = source_build(paths, stock, release)
    else:
        cached = json.loads((OUTPUT / MANIFEST).read_bytes())
        proof = cached["legacy"]
        clips = {k: (OUTPUT / PREFIX / SE / (k + ".ogg")).read_bytes() for k in TAKES}
    pin = digest(serialize(proof))
    require(pin == PROOF_SHA, f"Legacy evidence / Vorbis pin mismatch: {pin}")
    stats = {}
    for key, raw in clips.items():
        settings = proof["encodes"][key]
        require(digest(raw) == settings["sha256"], f"{key}: unverified cached OGG")
        info = sf.info(BytesIO(raw))
        row = inspect_audio(raw)
        require(info.format == "OGG" and info.subtype == "VORBIS" and row["channels"] == 1
                and all(row[k] == settings["input"][k] for k in ("frames", "hz"))
                and abs(row["lufs"] - TARGET) <= .08
                and abs(row["ffmpeg_lufs"] - TARGET) < .5
                and max(row["ffmpeg_dbtp"], row["peak_4x_dbtp"]) <= -1.05, (key, row))
        stats[key] = row
    return clips, proof, stats


def formats_and_levels(stock, release, vn_root, binding_keys):
    def inventory(records):
        formats, levels, bound = Counter(), [], []
        for key, raw in records:
            info = sf.info(BytesIO(raw))
            formats[f"{info.format}/{info.subtype}/{info.samplerate}Hz/{info.channels}ch"] += 1
            y, rate = read(raw)
            pair = (loudness(y, rate), 10 * math.log10(np.mean(y.astype(float) ** 2)))
            levels.append(pair)
            if key in binding_keys:
                bound.append(pair)
        def summary(data):
            lu, db = np.median(data, axis=0)
            return dict(count=len(data), median_lufs=round(float(lu), 6), median_rms_dbfs=round(float(db), 6))

        return dict(formats=dict(formats), **summary(levels)), summary(bound) if bound else None

    with stock.batch_reader() as get:
        stats, bound = inventory((k, get(k)) for k in stock.entries if k.startswith(SE))
    require(stats["count"] == 3615 and abs(stats["median_lufs"] - TARGET) < .001, stats)
    result = {"0005.p": stats, "bound_in_steam_selist": bound}
    for root, folder, count in ((release, "common/mbac/" + SE, 88), (vn_root, VN_BATTLE, 14)):
        result[folder], _ = inventory((p.name, p.read_bytes()) for p in sorted((root / folder).glob("*")))
        require(result[folder]["count"] == count, folder)
    require(result[VN_BATTLE]["formats"] == {"OGG/VORBIS/22050Hz/1ch": 14}, "Unexpected VN battle format")
    return result


# --- Steam SeList & HA6/CG/PAL Builders ---

_SELIST_ROW_RE = re.compile(r"(\d+)\s*=\s*([A-Za-z0-9_]+)")
_SELIST_VAL_RE = re.compile(r"(?m)^\s*\d+\s*=\s*(\w+)")


def verify_loader(game):
    """Pinned x86 call chain for SeList -> name without extension -> OGG then WAV."""
    require(sha256_file(game / "MBAA.exe") == STOCK_EXE, "Unsupported Steam build")
    with pefile.PE(str(game / "MBAA.exe"), fast_load=True) as exe:
        base = exe.OPTIONAL_HEADER.ImageBase
        image = exe.get_memory_mapped_image()
    for addr, data in ((0x5861b4, b"%s%s_SeList.txt\0"), (0x58619c, b".\\se\\battle_se\\\0"),
                       (0x58c058, b"ogg\0wav\0"), (0x521001, b"\x68" + ha._u32(0x58c058)),
                       (0x521041, b"\x68" + ha._u32(0x58c05c))):
        require(image.startswith(data, addr - base), hex(addr))
    for call, target in ((0x473245, 0x5212c0), (0x52131c, 0x520f90), (0x52100b, 0x4f0820),
                         (0x52103a, 0x466460), (0x52104b, 0x4f0820), (0x52107a, 0x4662a0)):
        require(image.startswith(b"\xe8" + ha._i32(target - call - 5), call - base), hex(call))
    return "473245 -> 5212C0 -> 520F90, 521001 ogg -> 466460, 521041 wav -> 4662A0"


def selist(raw):
    slots = {}
    section = None
    for line in raw.decode("cp932").splitlines():
        text = line.split("//", 1)[0].strip()
        if not text:
            continue
        if text.startswith("["):
            section = text
            continue
        m = _SELIST_ROW_RE.fullmatch(text)
        require(section == "[SeList]" and m, text)
        slot = int(m[1])
        require(0 <= slot < 250 and slot not in slots, text)
        slots[slot] = m[2].lower()
    return slots


def frames(body):
    # Unused title padding sometimes contains old FSTR bytes.
    pos = 0
    while pos < len(body) and body[pos:pos + 4] != b"FSTR":
        pos = ha._pattern_field_end(body, pos + 4, body[pos:pos + 4])
    rows = [b"FSTR" + raw for raw in body[pos:].split(b"FSTR")[1:]]
    require(len(rows) == len(ha._parse_pattern_frames(body)) and all(f.endswith(b"FEND") for f in rows),
            "HA6 frame boundary mismatch")
    return rows


def commands(row, kind=b"EF"):
    """Read typed IF/EF records, preserving zero parameters and range fields."""
    out = []
    for stream in row.split(kind + b"ST")[1:]:
        data, sep, _ = stream[4:].partition(kind + b"ED")
        require(sep, kind)
        command = [0, 0] if kind == b"EF" else [0]
        pos = 0
        while pos < len(data):
            key = data[pos:pos + 4]
            value = ha._word(data, pos + 4)
            pos += 8
            if key == kind + b"TP":
                command[0] = value
            elif key == b"EFNO":
                command[1] = value
            elif key == kind + b"PR":
                command.extend(struct.unpack_from(f"<{value}i", data, pos))
                pos += 4 * value
            else:
                raise ValueError(key)
        out.append(command)
    return out


def steam_references(battle, stem):
    users = defaultdict(list)
    ha6_re = re.compile(rf"data/{stem}(?:_[0-9])?(?:_r)?[.]ha6")
    for key in battle.entries:
        if not ha6_re.fullmatch(key):
            continue
        for pid, body in ha._split_ha6(battle.read(key))[2]:
            if stem in ("m_hisui", "miyako") and pid in (992, 993):
                require(not body, f"{key} PAT {pid} already used")
            if b"EFST" not in body:
                continue
            for i, fr in enumerate(frames(body)):
                for cmd in commands(fr):
                    if cmd[:2] == [9, 1]:
                        for slot in voice_range(cmd):
                            users[slot].append(f"{key}:{pid}.{i}")
    return users


def make_bindings(battle, stock, assets):
    bindings, audit = [], {}
    known = {("akiha", 52): ["data/akiha.ha6:50.17"], ("miyako", 41): ["data/miyako.ha6:82.13"]}
    with battle.batch() as battle_batch:
        for stem, slots in SLOTS.items():
            path = f"data/{stem}_selist.txt"
            before = battle_batch.read(path)
            active = selist(before)
            active_values = set(active.values())
            refs = steam_references(battle_batch, stem)
            added = {}
            for key, index in slots.items():
                private = key in TAKES or key == "pb_gakiha95"
                file = key + (".ogg" if private else ".wav")
                if not private:
                    require(SE + file in stock.entries, file)
                if index in active:
                    require(active[index] == key, f"{stem} V{index} already active: {active[index]}")
                else:
                    require(0 <= index < 250 and index not in added and key not in active_values, key)
                    require(refs[index] == known.get((stem, index), []), (stem, index, refs[index]))
                    added[index] = key
                bindings.append(dict(char_stem=stem, logical_voice_key=key, slot_index=index,
                                     audio_file_name=file, selist_key=key, new_binding=index in added,
                                     source="legacy" if key in TAKES else "vn_alias" if key == "pb_gakiha95" else "0005.p"))
            if added:
                after = before + b"\r\n" + b"".join(f"{i:03d} = {key}\r\n".encode("ascii")
                                                    for i, key in sorted(added.items()))
                require(after.startswith(before) and selist(after) == active | added, path)
                assets[path] = after
            audit[stem] = dict(stock_slots=len(active), added_slots=sorted(added), stock_sha256=digest(before))
    return bindings, audit


def pattern(title, rows):
    """Recompute PDS2 for the copied intro frames including movement aliases."""
    built = []
    for row in rows:
        require(not any(tag in row for tag in (b"ATST", b"HRAT", b"AFRT")), title)
        counts = Counter({t[:2]: row.count(t) for t in (b"AFST", b"IFST", b"EFST", b"ASST", b"HRNM")})
        counts[b"F"] = 1
        built.append((row, counts))
    body = ha._build_pattern_body(title.encode("ascii"), built)
    require(frames(body) == rows, title)
    return body


def check_sprites(battle, stem, pats, ids):
    """Check CG record and alignment extents for the intro's actual character sprites."""
    cg = battle.read("data/" + stem + ".cg")
    require(cg.startswith(b"BMP Cutter3"), stem)
    table = struct.unpack_from("<3001I", cg, 0x2044)
    count = ha._word(cg, 0x2020)
    sprites = {f["sprite"] for pid in ids for f in ha._parse_pattern_frames(pats[pid]) if not f["group"]}
    for sprite in sprites:
        require(0 <= sprite < count and 0 < table[sprite] <= table[-1] - 72, (stem, sprite))
        first, n = struct.unpack_from("<2I", cg, table[sprite] + 64)
        require(n and table[-1] + (first + n) * 24 <= len(cg), (stem, sprite, first, n))
    return dict(patterns=ids, unique_sprites=len(sprites), cg_images=count, highest_sprite=max(sprites))


# --- Cross-Counter & Miyako Cameo Animations ---

CROSS_PNG = "grp/arc_ciel_cross.png"
CROSS_RAW = "525374c35c4c149811dfa484195828f1667994104e2da668d8f8a93b4e612939"


def cross_picture(paths):
    if paths:
        pack = Pack(paths["react"] / "01.p")
        dat = pack.read(pack.entries["CIEL.DAT"])
        image_start, length = struct.unpack_from("<II", dat, 20)
        section = dat[image_start:image_start + length]
        require(digest(section) == "c7679802a286a64d7d1603255e117a4c95fffb1d6e05f74d88b1d47dca2673dd" and
                section[56996:].startswith("アルクVSシエル.bmp".encode("cp932")+b"\0"), "Re-ACT CIEL PAni")
        pixels = section[68608:]
        require(digest(pixels) == CROSS_RAW, "Wrong Re-ACT cut-in pixels")
        buf = BytesIO()
        Image.frombytes("RGBA", (512, 512), pixels, "raw", "BGRA").save(buf, "PNG")
        raw = buf.getvalue()
    else:
        raw = (OUTPUT / PREFIX / CROSS_PNG).read_bytes()
    with Image.open(BytesIO(raw)) as picture:
        require(picture.format == "PNG" and picture.size == (512, 512) and picture.mode == "RGBA" and
                digest(picture.tobytes("raw", "BGRA")) == CROSS_RAW, "Lossy or incorrect PAni image")
    return raw


def cross_patterns(battle, stock, emit):
    """Bake facing-local offsets and art only. Never inherit the attack scripts."""
    tables = {s: stock(s) for s in ("arc", "ciel")}
    for s, pats in tables.items():
        for suffix in ("", "_0", "_1", "_2", "_r", "_0_r", "_1_r", "_2_r"):
            require((stock(s + suffix) if suffix else pats).get(992) == b"", s + suffix + " PAT 992")

    def poses(s, pat, indices, limit=3):
        rows = ha._parse_pattern_frames(tables[s][pat])
        require(1 <= limit <= 3 and all(rows[i]["group"] == 0 and rows[i]["dur"] > 0 for i in indices),
                (s, pat))
        # Keep stock 1/2/3-tick poses. Cancel long holds, never extend a move.
        return [rows[i]["sprite"] for i in indices
                for _ in range(rows[i]["dur"] if pat == 0 else min(limit, rows[i]["dur"]))]

    def arc(*args):
        return poses("arc", *args)

    def ciel(*args):
        return poses("ciel", *args)

    timeline = []
    def phase(left, right, offsets, heights=None):
        require(len(left) == len(right) == len(offsets), ("Unsynchronized cross counter", len(timeline)))
        timeline.extend(zip(left, right, offsets, heights or [0]*len(left), strict=True))

    # 0..19: a breath, then both dash. SE028 and SE050 follow 46.2 and 45.3.
    phase(arc(0, [0,1])[:7], ciel(0, [0,1]), [0]*7)
    phase(arc(46, range(6)), ciel(45, [0,1,2,3,4,14]), [0,0,1,2,4,7,10,14,18,21,23,25,26])

    # 20..43: Ciel 5A -> 5AA. Arc takes the jab on guard and parries the follow-up.
    phase(arc(17, [0,1])[1:] + arc(320, [0]) + arc(17, [3]), ciel(1, range(5)),
          [28,30,32,34,33,32,31,31,31])
    phase(arc(18, [0,1]) + arc(73, [1], 2) + arc(73, range(2,5)), ciel(55, range(9)),
          [31]*6 + [29,28,28,28,28,29,30,31,31])

    # 44..91: Arc 5A -> uncharged 5B -> 5C. Match Ciel's guard, shield and
    # guard recovery to the different reach of each swing. Cancel on recovery.
    phase(arc(1, range(7))[:11], ciel(17, [0,1]) + ciel(320, [0]) + ciel(323, [0,1]),
          [31,32,33,34,37,36,35,34,33,32,31])
    phase(arc(2, [0,1,*range(19,26)])[:12], ciel(72, [5,1,2,3]),
          [31,31,30,29,28,28,29,28,27,27,27,27])
    phase(arc(3, [*range(18,24),7,*range(11,17)]),
          ciel(72, [4,5], 2) + ciel(17, [0,1])[1:] + ciel(320, [0]) + ciel(17, [3,4]) + ciel(0, range(3))[:9],
          [27]*9 + [28,27,26,25,24] + [23]*11)

    # 92..103: finish Ciel's idle pose as Arc starts her one-tick-longer wind-up.
    phase(arc(101, range(8)), ciel(0, [2])[:1] + ciel(56, range(5)),
          [23,22,21,21,21,21,21,21,22,24,29,36])

    # 104..154: the only extended hold. Four clean contact ticks, then the PAni.
    phase(arc(101, [13], 1)*51, ciel(56, [20], 1)*51, [48]*51)
    phase(arc(101, [14]), ciel(56, [21,22])[1:], [48]*3)

    # 158..183: a single 26-tick flight. Keep the grounded art for the landing SE.
    flight = 26
    phase(arc(101, range(15,27)),
          ciel(56, range(23,27), 2) + ciel(56, range(27,31)) + ciel(56, range(31,34), 2),
          [round(48*(1-t/flight)) for t in range(1,flight+1)],
          [round(-4*46*t*(flight-t)/flight**2) for t in range(1,flight+1)])

    # 184..215: native landing, idle loop tails, one handoff tick on PAT 0's first sprite.
    phase(arc(101, range(27,35)) + arc(0, range(19,24))[-15:] + arc(0, [0])[:1],
          ciel(56, range(34,41)) + ciel(0, [12,13]) + ciel(0, [0])[:1], [0]*32)
    require(len(timeline) == 216 and timeline[104:155] == [(598,45,48,0)]*51 and
            timeline[184] == (402,360,0,0), "Cross counter contact or landing")
    last = len(timeline) - 1
    stats = {}
    for index, stem in enumerate(tables):
        expected = [(row[index], row[2], row[3]+8+2*index) for row in timeline]
        rows = [ha._build_frame(cg, 1, ox, oy, as_vx=True, ani_type=int(j < last),
                                effects=[(6,254,[])] if j == last else None)
                for j, (cg, ox, oy) in enumerate(expected)]
        body = ha._build_pattern_body(b"PB cross counter", rows)
        stats[stem] = emit(stem, {992: body})
        stats[stem]["checked_tables"] = 8
        stats[stem]["cg"] = check_sprites(battle, stem, {992: body}, [992])
        for j, (f, meta) in enumerate(zip(frames(body), ha._parse_pattern_frames(body), strict=True)):
            require((meta["sprite"], meta["ox"], meta["oy"]) == expected[j] and
                    (meta["group"], meta["dur"]) == (0, 1) and
                    not any(tag in f for tag in (b"ATST", b"HRNS", b"HRAS", b"HRNM", b"HRAT", b"IFST",
                                                 b"AFJP", b"AFJC", b"ASV0", b"ASMV", b"ASAA", b"AFRT", b"ASSM")) and
                    (b"AFF1" in f) == (j < last) and commands(f) == ([[6,254]] if j == last else []),
                    (stem, "unsafe PAT 992", j))
    return stats


# MB2002 MIYAKO.DAT, second graphics section, palette indices 225..252.
# Verify against the donor on a full build. Cache-only builds need no legacy disc.
SATSUKI_COLORS = bytes.fromhex(
    "f8e0d001f8c0a001c8887001985848012d46d901162fa20100156201"
    "f5f5ff01c4ceff018596cd01576caf017738180154260c0131140001"
    "b9000001964d0001723800014f1f0001f8c01e01cd84000196500001"
    "ee637e0198284901ffffff0192b3e1010a0a0a01ff00000185000001")


def miyako_cameo(battle, assets):
    """Recover the original 13 cameo sprites without recoloring any other animation."""
    cg = bytearray(battle.read("data/miyako.cg"))
    pal = bytearray(battle.read("data/miyako.pal"))
    require(digest(cg) == "6c7e61caff3283359e617e10aadc6c1b42ce1a641cd854a3723f6b151d949030"
            and digest(pal) == "0f99d5c8faddfe3e85269fbb210c309a742da25cb57816ed78b2b6f7ae597c5b",
            "Changed Miyako atlas or palette")
    # MIY3102 (PAT 67) also uses 228. Only recolor the cameo's own tile data,
    # moving that shade to the unused 247. Shared tiles reference these same bytes.
    offsets = struct.unpack_from("<14I", cg, 0x2044 + 754 * 4)
    changed = 0
    for i, (start, end) in enumerate(zip(offsets, offsets[1:])):
        require(cg[start:start + 12] == f"miy95{i:02}.bmp\0".encode() and
                struct.unpack_from("<4I", cg, start + 32) == (0, 256, 256, 8), "Miyako cameo record")
        pixels = cg[start + 72:end]
        changed += pixels.count(228)
        cg[start + 72:end] = pixels.replace(b"\xe4", b"\xf7")
    require(changed == 720, "Miyako cameo tile count")
    slots = (*range(225, 246), *range(248, 253))
    for row in range(64):
        for src in slots:
            dst = 247 if src == 228 else src
            p = 4 + row * 1024 + dst * 4
            color = (src - 225) * 4
            require(pal[p:p + 4] == b"\0\0\0\1", "Occupied Miyako color")
            pal[p:p + 4] = SATSUKI_COLORS[color:color + 4]
    assets["data/miyako.cg"] = bytes(cg)
    assets["data/miyako.pal"] = bytes(pal)
    return dict(images=[754, 766], palettes=64, restored_colors=len(slots), remapped_pixels=changed)


def animations(battle, release, assets):
    def stock(stem):
        return dict(ha._split_ha6(battle.read(f"data/{stem}.ha6"))[2])

    def emit(stem, replacements):
        key = f"data/{stem}.ha6"
        raw = battle.read(key)
        header, size, before = ha._split_ha6(raw)
        pats = dict(before)
        require(all(pats[i] == b"" for i in replacements), key)
        require(not (release / "common/base/tag" / key).exists(), "Conflicting TAG HA6: " + stem)
        out = ha._reassemble_ha6(header, size, list((pats | replacements).items()))
        new_header, new_size, after = ha._split_ha6(out)
        require((header, size) == (new_header, new_size) and dict(after) == pats | replacements, key)
        require(ha._reassemble_ha6(header, size, [(i, b"" if i in replacements else b)
                                                for i, b in after]) == raw, f"Changed stock PAT in {key}")
        assets[key] = out
        return dict(stock_sha256=digest(raw), stock_patterns_preserved=sum(bool(b) for _, b in before),
                    filled_empty_slots=sorted(replacements), added_bytes=len(out) - len(raw))

    miyako, boss = stock("miyako"), stock("b_miyako")
    intro = frames(miyako[50])
    require(len(intro) == 51 and commands(intro[0], b"IF") == [[21, 17, 20], [21, 26, 7]]
            and not commands(intro[17]) and [6, 254] in commands(intro[16]), "Miyako stock intro")
    require(all(miyako[i] == boss[i] for i in (80, 81, 82))
            and [9, 1, 41] in commands(frames(miyako[82])[13]), "Miyako child mismatch")
    # The dormant B variant preserves all three spawns and the original
    # collision return to frame 1. AFF1 also gives the 999-tick wait an exit.
    spawn = frames(boss[49])[17]
    require(commands(spawn) == [[1, 80, 0, 0, 0, 1], [1, 81], [1, 82, -128, 0, 0, 1]]
            and commands(spawn, b"IF") == [[14, 1, 1, 4]] and b"AFDL" + ha._u32(999) in spawn
            and b"AFF" not in spawn, "Miyako spawn anchor")
    spawn = spawn.replace(b"AFED", b"AFF1AFED")
    rare = pattern("PB Miyako", [spawn, *intro[1:17]])
    require([6, 254] in commands(frames(rare)[16]), "Miyako completion")
    mi = emit("miyako", {992: rare})
    mi.update(entry=992, cameo=miyako_cameo(battle, assets),
              spawn="992.0 -> 80/81/82, IF14 -> 1, 999 tick fallback", end="992.16",
              voice="82.13 V41", stock="50.17 Neco / 50.26 Shiki",
              sprites=check_sprites(battle, "miyako", miyako | {992: rare}, [992, 80, 81, 82]))

    # Steam left the rare branch silent. The partner's intact PAT 237 has
    # precisely the missing event and otherwise identical frame records.
    mech = stock("m_hisui")
    original = frames(mech[237])
    voiced_child = stock("m_hisui_p")[237]
    child = frames(voiced_child)
    require(commands(child[2]) == [[9, 1, 45, 0, 2]] and not commands(original[2])
            and child[:2] + child[3:] == original[:2] + original[3:]
            and child[2].split(b"FSNE")[0] + b"FEND" == original[2], "Mech child differs")
    main = frames(mech[50])
    branch = main[5:9]
    require([1, 237, 29, 0, 0, 1] in commands(branch[0]) and [6, 254] in commands(branch[-1]),
            "Missing Mech entry or exit")
    branch[0] = branch[0].replace(b"EFNO" + ha._u32(237), b"EFNO" + ha._u32(993))
    # ASSM 3 in 50.7 points to the empty ASST in 50.3. Inline that record
    # in the detached branch. Wait for the long reply, with a finite timeout.
    require(b"ASSTASED" in main[3] and b"ASSM" + ha._u32(3) in branch[2], "Mech movement")
    wait = b"FSNI" + ha._u32(1) + b"IFST" + ha._u32(0) + b"IFTP" + ha._u32(33)
    wait += b"IFPR" + struct.pack("<3I", 2, 3, 255) + b"IFED"
    branch[2] = (branch[2].replace(b"ASSM" + ha._u32(3), b"ASSTASED" + wait)
                 .replace(b"AFD8", b"AFDL" + ha._u32(132)))
    rare = pattern("PB Mech", branch)
    require([1, 993, 29, 0, 0, 1] in commands(branch[0]) and commands(branch[2], b"IF") == [[33, 3, 255]]
            and ha._parse_pattern_frames(rare)[2]["dur"] == 132, "Mech child route")
    me = emit("m_hisui", {992: rare, 993: voiced_child})
    me.update(entry=992, spawn="992.0 -> 993 (voiced 237)", voice="993.2 V45 count 2",
              end="992.2 IF33 or 132 ticks -> 992.3", sprites=check_sprites(
                  battle, "m_hisui", {992: rare, 993: voiced_child}, [992, 993]))

    princess, old = stock("p_arc"), stock("b_arc_9")
    mirror = frames(princess[55])
    require([21, 12, 51] in commands(mirror[0], b"IF") and [25, 13, 4, 1, 2] in commands(mirror[12], b"IF")
            and [commands(mirror[i])[0][2] for i in (13, 14)] == [152, 153]
            and commands(mirror[1])[0][2:5] == [0, 0, 6]
            and commands(frames(old[50])[2])[0][2] == 0, "Princess mirror")
    for stem, allowed in (("p_arc", {990, 991}), ("g_akiha", {990, 991}),
                          ("hisui_0", {241}), ("hisui_1", {241})):
        original = stock(stem)
        tag = dict(ha._split_ha6((release / f"common/base/tag/data/{stem}.ha6").read_bytes())[2])
        require(original.keys() == tag.keys() and {i for i in tag if tag[i] != original[i]} == allowed, stem)
    return dict(miyako=mi, m_hisui=me, cross=cross_patterns(battle, stock, emit), kohaku="Use 50.1 -> 49.1 voice remap, retain 50.2 wait and 50.11 end",
                p_arc=check_sprites(battle, "p_arc", princess, [48, 49, 50, 55, 111]),
                b_arc_9=check_sprites(battle, "b_arc", old, [50, 70, 75, 76]),
                mirror="Use p_arc 55.1 V0 or 55.12 counter 4 = 1 -> 55.13/14 V152/153. "
                       "VS needs explicit selection. Do not transplant b_arc_9.",
                tag="No conflicting HA6. p_arc/g_akiha differ at 990/991, hisui_0/1 at 241 only.")


# --- Release Inputs, Route Verification & CLI ---

def release_inputs(game):
    pointer = ActivePointer.from_dict(json.loads((STAGE / "active.json").read_bytes()))
    raw = (STAGE / pointer.manifest).read_bytes()
    require(digest(raw) == pointer.manifest_sha256, "Active v2 manifest mismatch")
    release = (STAGE / pointer.manifest).parent
    manifest = json.loads(raw)
    stock_hashes = manifest["stock_hashes"]
    for key in ("0002.p", "0005.p"):
        require(sha256_file(game / key) == stock_hashes[key], f"Wrong Steam {key}")
    records = {r["rel_path"]: r for r in manifest["files"]}
    se_list = "common/mbac/data/g_chaos_selist.txt"
    require(selist((release / se_list).read_bytes())[10] == "mbac_g_chaos10", se_list)
    inputs = {}
    for rel, item in records.items():
        if rel == se_list or rel.startswith(("common/base/tag/data/", "common/mbac/" + SE)):
            require(sha256_file(release / rel) == item["sha256"], rel)
            if rel.startswith("common/base/tag/data/"):
                inputs[rel] = item["sha256"]

    # VN is built before prebattle. The active catalog may still contain the previous WAV layer.
    vn_root = WORK / "vn_v2"
    vn_manifest = vn_root / "vn_v2_manifest.json"
    if vn_manifest.is_file():
        vn_files = json.loads(vn_manifest.read_bytes())["files"]
    else:
        vn_root, vn_files = release, records
        require(records[VN95]["allowed_modes"] == ["vn"], VN95)
    for path in (vn_root / VN_BATTLE).glob("*"):
        rel = VN_BATTLE + path.name
        require(sha256_file(path) == vn_files[rel]["sha256"], rel)
    require(vn_files[VN95]["sha256"] == VN_HASH, VN95)
    inputs[VN95] = vn_files[VN95]["sha256"]
    return release, vn_root, stock_hashes, inputs


def verify_routes(game, assets, stock_hashes):
    from release_assembler import Assembler
    rows = []
    assembly = Assembler(game, retain_payloads=False)
    for local, data in sorted(assets.items()):
        path, key = PREFIX + local, "prebattle/" + local
        require(data and path == normalize_path(path) and key == normalize_path(key), local)
        row = dict(rel_path=path, route_keys=[key], bytes=len(data), sha256=digest(data),
                   allowed_modes=["base", "vs"], encoding="cp932" if local.endswith(".txt") else "binary")
        rows.append(row)
        assembly.add(path, data, [key], consumers=row["allowed_modes"], encoding=row["encoding"])
    catalog = Catalog.build([r for r, _ in assembly.payloads.values()], assembly.routes, stock_hashes)
    checks = 0
    for row in rows:
        key, = row["route_keys"]
        for lang in LOCALES:
            for mode in MODES:
                route = resolve(catalog, mode, lang, key)
                if mode in row["allowed_modes"]:
                    require(route.rel_path == row["rel_path"], (lang, mode, key))
                else:
                    require(route.action == "stock", (lang, mode, key))
                require(resolve(catalog, mode, lang, key.split("/", 1)[1]).action == "stock", key)
                checks += 1
    return rows, checks


def standalone_cache(game):
    """Verify an existing snapshot before the external v2 layers are staged."""
    raw = (OUTPUT / MANIFEST).read_bytes()
    require(digest(raw) == CACHE_SHA, "Unverified standalone manifest")
    cached = json.loads(raw)
    require(cached["voice_slots"] == SLOTS and digest(serialize(cached["legacy"])) == PROOF_SHA,
            "Mismatched standalone slot table or source receipts")
    for leaf, expected in (
        ("0002.p", "ed53798ffa17485f952d274286e05238bc749bbf82d51ec9a2614c49d5d0d113"),
        ("0005.p", "54fa007cdffff36503bbf593e243197095f36e78e608d646b7f03a8b679c1868"),
    ):
        require(sha256_file(game / leaf) == expected, f"Changed Steam {leaf}")
    vn = WORK / "vn_v2" / VN95
    if vn.is_file():
        require(sha256_file(vn) == cached["staged_inputs"][VN95] == VN_HASH, VN95)
    outputs = {}
    for row in cached["files"]:
        key = row["rel_path"]
        data = (OUTPUT / key).read_bytes()
        require(len(data) == row["bytes"] and digest(data) == row["sha256"], f"Cache mismatch: {key}")
        outputs[key] = data
    print("Standalone cache verified. Recheck staged_inputs when assembling v2.")
    return outputs | {MANIFEST: raw}


def build(paths):
    game = default_game_dir()
    loader = verify_loader(game)
    if not paths and not (STAGE / "active.json").exists():
        return standalone_cache(game)
    release, vn_root, stock_hashes, staged = release_inputs(game)
    battle, stock = FilePac(game / "0002.p"), FilePac(game / "0005.p")
    with battle.batch_reader() as read_battle:
        used = {SE + s.lower() + ".wav" for k in battle.entries if k.endswith("_selist.txt")
                for s in _SELIST_VAL_RE.findall(read_battle(k).decode("cp932"))}
    assets = {}
    bindings, slots = make_bindings(battle, stock, assets)
    patterns = animations(battle, release, assets)
    levels = formats_and_levels(stock, release, vn_root, used)
    print(f"Stock median {levels['0005.p']['median_lufs']} LUFS. "
          f"{'Reading legacy packs' if paths else 'Checking pinned cache'}", flush=True)
    clips, proof, audio = audio_assets(paths, stock, release)
    for key, data in clips.items():
        assets[SE + key + ".ogg"] = data
    assets[CROSS_PNG] = cross_picture(paths)
    patterns["cross"]["bgra_sha256"] = CROSS_RAW
    rows, checks = verify_routes(game, assets, stock_hashes)
    vn_raw = (vn_root / VN95).read_bytes()
    require(digest(vn_raw) == staged[VN95], VN95)
    vn = inspect_audio(vn_raw)
    require(proof["comparison"]["gakiha95"]["react"]["sha256"] == VN_SOURCE_HASH, "VN source mismatch")
    require(round(vn["lufs"], 2) == round(TARGET, 2) and max(vn["ffmpeg_dbtp"], vn["peak_4x_dbtp"]) <= -1.05,
            f"Uncalibrated {VN95}: {vn}")
    alias = dict(host_key=SE + "pb_gakiha95.ogg", target=VN95, sha256=staged[VN95], allowed_modes=["base", "vs"],
                 native_stats=vn, suggested_gain_db=0,
                 owner="Authorized prebattle routeScene only. Reuse the calibrated VN OGG via checkedFile.")
    verification = dict(
        loader=loader, formats=levels, calibration="Native-rate BS.1770, short cues padded to 400 ms, "
        "Vorbis q6, decoded 4x and FFmpeg true peaks", target_lufs=TARGET, audio=audio,
        encoded_bytes=sum(map(len, clips.values())), voice_inventory=slots, animations=patterns,
        private_route_checks=checks, unprefixed_stock_checks=checks, proof_sha256=PROOF_SHA,
        similarity="Absolute peak of full-lag correlation, zero-mean L2-normalized 11025 Hz mono. "
        "Every encoded take compared against 3615 stock, 88 MBAC and 14 VN battle clips.",
        decisions={
            "shiki48_ra": "50.0 IF21(14,1) -> 50.14 V48. Short exclamation, not a sustained line. "
                          "No attack PAT reference in Re-ACT. Omitted from the dialogue set.",
            "shiki49_ra": "No V49 reference in all 256 SHIKI.DAT slots. 50.15 uses V5..6.",
            "shiki06_ac": "50.14 versus Arc. Also the second member of the 50.15 Nanaya range V5..6.",
            "nanaya": "No IF21 for Shiki. 50.1 uses general V27..28 in MB2002, V1..5 in Re-ACT/AC.",
            "miyako": "Only MB2002 routes 50.0 IF8(17,6) past 50.16 END. No opponent requirement.",
            "akaakiha": "Only MB2002 50.7 V36 is the Shiki reply. IF21 target 15 is outside 8 frames. "
                        "Later 50.17 V101 has no such opponent branch.",
            "ciel": "50.33 V48 is one member of V48..50. Do not assume a fixed choice or import all three.",
            "neco_wlen": "General intros only. WLen01 also matches Steam.",
            "nero": "AC IF21(17,27) -> 50.17 -> PAT 46.3 V52. Release reuses stock Nero52.",
            "scope": "Offline asset and route checks only. No engine playback or VS/TAG acceptance."
        })
    manifest = dict(schema=2, asset_count=len(rows), files=rows, staged_inputs=staged, verification=verification,
                    voice_slots=SLOTS, voice_bindings=bindings, runtime_aliases={"prebattle/" + alias["host_key"]: alias},
                    legacy=proof)
    return {PREFIX + k: v for k, v in assets.items()} | {MANIFEST: serialize(manifest)}


def publish(outputs, check_only):
    unexpected = relative_files(OUTPUT) - outputs.keys()
    require(not unexpected, f"Unmanaged cache entries: {sorted(unexpected)}")
    out_root = OUTPUT.resolve()
    require(out_root == ROOT.resolve() / ".build/work/prebattle_v2" and
            all((OUTPUT / k).resolve().is_relative_to(out_root) for k in outputs), "Unsafe cache path")
    for rel, raw in outputs.items():  # manifest is committed last
        dest = OUTPUT / rel
        if not check_only:
            atomic_write(dest, raw)
        require(dest.read_bytes() == raw, f"Cache mismatch: {rel}")
    print(f"{len(outputs) - 1} assets, {sum(map(len, outputs.values())) - len(outputs[MANIFEST])} bytes")
    print(f"{MANIFEST} SHA-256 {digest(outputs[MANIFEST])}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    for name in SOURCES:
        parser.add_argument("--" + name, type=Path)
    parser.add_argument("--verify", action="store_true", help="Compare all outputs without writing")
    parser.add_argument("--cache-only", action="store_true", help="Ignore all legacy source environment variables")
    args = parser.parse_args()
    paths = {}
    for name in SOURCES:
        value = getattr(args, name)
        if args.cache_only:
            require(value is None, f"--cache-only conflicts with --{name}")
        else:
            value = value or os.environ.get(f"MBAACC_{name.upper()}_SOURCE")
            if value:
                paths[name] = Path(value)
    if paths:
        paths.setdefault("react", ROOT / ".build/react_iso/extracted")
        for name in SOURCES:
            require(name in paths and paths[name].exists(), f"Supply --{name} or MBAACC_{name.upper()}_SOURCE")
    else:
        require((OUTPUT / MANIFEST).is_file(), "First build requires --mb2002, --react and --mbac")
    publish(build(paths), args.verify)


if __name__ == "__main__":
    main()
