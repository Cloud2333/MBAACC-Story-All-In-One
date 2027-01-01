"""Build the three additional character-select tracks entirely in memory.

Run with python -B tools/builders/prepare_css_bgm.py --verify. Set MB02_CSS_MP3,
MBAA_CSS_MP3 or UNI_CSS_MP3 to relocate an identical source. The MB 2002 disc
is also supported directly via MB2002_DATA00 or MB2002_ZIP.
"""

import argparse
from contextlib import ExitStack
from dataclasses import dataclass
from hashlib import sha256
from io import BytesIO
import json
import logging
import math
import os
from pathlib import Path
import subprocess
import sys
from zipfile import ZipFile

import imageio_ffmpeg
import numpy as np
from scipy.signal import resample_poly
import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import require, sha256_bytes
from story_audio import loudness, native_track_loudness, read

LOG = logging.getLogger(__name__)
RATE = 44100
TARGET = -11.798254  # story_audio.loudness of AACC #99
CACHE_DIR = ROOT / ".build/work/css_bgm"


@dataclass(frozen=True)
class BgmEntry:
    slot: int
    stem: str
    mp3_name: str | None
    source_sha256: str
    source_frames: int
    k: int
    end: int
    gain_db: float
    expected_size: int
    expected_sha256: str
    crossfeed: float = 0.0

    @property
    def route_key(self) -> str:
        return f"bgm/{self.stem}.ogg"

    @property
    def rel_path(self) -> str:
        return "common/base/" + self.route_key

    @property
    def loop_pos(self) -> str:
        # The INI parser rounds to float32 before the native double-precision seek.
        return format((self.k + 0.25) / RATE, ".6f")


# Keep the intro once and cut at physical EOF, before the OST fade. Periods
# were refined against the stereo waveform after spectral-flux autocorrelation.
BGM_ENTRIES = (
    # Melty Blood (2002), DATA00.P/99.MP3 ("I will begin"). 16 bars at 130 BPM.
    # 55/45 stereo crossfeed corrects the original master's +5.8 dB left-mid skew.
    BgmEntry(122, "mb02_css", None,
             "6260d4243d6268db609f5103f561bf8c56adc058f90f9ee4d84fe17211b8cbf2",
             2_691_072, 1_130_942, 2_433_588, -0.88208, 1_363_806,
             "66b9d02eab9bea948cef0efaa9886cf8e1b85d8811f0dfbb49e788bfda083f86",
             crossfeed=0.45),
    # Act Cadenza Ver.A (Ver.B BGM Collection). 8 bars at 145 BPM.
    BgmEntry(123, "mbaa_css", "来兎 - Victimize  キャラセレクト(ver.A).mp3",
             "396d8275023f4e0b6a025f294fe764f22a067ac7bc1207dc435aba25951dc0a0",
             2_305_199, 847_666, 1_431_611, -1.73349, 1_158_951,
             "3e5dc97ca10a8ae9664590e4d31e9079a24ec4629e695094819d0ea45479d88a"),
    # Under Night In-Birth (SIDE-ABYSS). 24 bars at approximately 160 BPM.
    BgmEntry(124, "uni_css", "来兎 - Gathers Under Night... (キャラクターセレクト).mp3",
             "5d0f44b105d185a3389187e7620480adcf1db755b321842e323e2a00364a9027",
             4_292_400, 1_619_262, 3_206_926, -3.56738, 2_467_144,
             "9a0e06edb0beecc5ad32b98591c125ace195905395ef7f9a34a4387189791e4c"),
)
BGM_SECTIONS: bytes = b"".join(
    (f"\r\n[BGM_{track.slot:03d}]\r\nFile = {track.stem}\r\n"
     f"IsLoop = 1\r\nLoopPos = {track.loop_pos}\r\n").encode("ascii")
    for track in BGM_ENTRIES
)


def _mb02_mp3() -> bytes:
    """Read the catalogued raw 99.MP3 from the original disc without extraction."""
    path = Path(os.environ.get("MB2002_DATA00", ROOT / ".build/mb2002_iso/MeltyBlood/data00.p"))
    zip_env = os.environ.get("MB2002_ZIP")
    unpacked = "MB2002_DATA00" in os.environ or (zip_env is None and path.is_file())
    with ExitStack() as files:
        if unpacked:
            stream = files.enter_context(path.open("rb"))
        else:
            if not zip_env:
                raise FileNotFoundError("MB 2002 source not configured (set MB2002_DATA00 or MB2002_ZIP)")
            archive = files.enter_context(ZipFile(zip_env))
            stream = files.enter_context(archive.open("MELTY_BLOOD.ISO"))

        catalog_path = ROOT / "vn_ingame/research/mb2002_catalog.json"
        require(catalog_path.is_file(), f"Missing MB 2002 source catalogue: {catalog_path}")
        catalog = json.loads(catalog_path.read_bytes())
        source = next(row for row in catalog["inputs"] if row["file"] == "data00.p")
        pack = next(row for row in catalog["packs"] if row["pack"] == "data00.p")
        entry = next(row for row in pack["entries"] if row["name"] == "99.MP3")
        require(pack["raw_payload"] and entry["offset"] + entry["size"] == source["bytes"],
                "MB 2002 DATA00.P layout changed")
        if unpacked:
            require(path.stat().st_size == source["bytes"], "MB 2002 DATA00.P size mismatch")
        else:
            stream.seek(source["iso_offset"])

        # Track 99 is the last entry. Verify the pack without retaining its 141 MB prefix.
        digest = sha256()
        remaining = entry["offset"]
        while remaining:
            block = stream.read(min(remaining, 1 << 20))
            require(block, "Truncated MB 2002 DATA00.P")
            digest.update(block)
            remaining -= len(block)
        mp3 = stream.read(entry["size"])
        digest.update(mp3)
        require(digest.hexdigest() == source["sha256"], "MB 2002 DATA00.P SHA-256 mismatch")
        return mp3


def _source(track: BgmEntry, source_dir: Path | None = None) -> bytes:
    override = os.environ.get(track.stem.upper() + "_MP3")
    if override is not None:
        return Path(override).read_bytes()
    if track.mp3_name is None:
        return _mb02_mp3()
    base = source_dir or (Path(os.environ["CSS_BGM_SOURCE_DIR"]) if "CSS_BGM_SOURCE_DIR" in os.environ else None)
    if base is None:
        raise FileNotFoundError(f"{track.stem}: set {track.stem.upper()}_MP3 or CSS_BGM_SOURCE_DIR")
    return (base / track.mp3_name).read_bytes()


def _ffmpeg(data: bytes, *args: str) -> subprocess.CompletedProcess:
    command = [imageio_ffmpeg.get_ffmpeg_exe(), "-nostdin", "-hide_banner", "-nostats", "-xerror", *args]
    return subprocess.run(command, input=data, capture_output=True, check=True)


def _encode(track: BgmEntry, mp3: bytes) -> bytes:
    require(sha256_bytes(mp3) == track.source_sha256, f"{track.stem}: source MP3 SHA-256 mismatch")
    samples, rate = read(mp3)
    if LOG.isEnabledFor(logging.INFO):
        LOG.info("%s input: %d Hz, %d ch, %d frames, %.9f s, %.9f LUFS", track.stem, rate,
                 samples.shape[1], len(samples), len(samples) / rate, loudness(samples, rate))
    if rate != RATE:
        divisor = math.gcd(rate, RATE)
        samples = resample_poly(samples, RATE // divisor, rate // divisor, axis=0)
    if samples.shape[1] == 1:
        samples = np.repeat(samples, 2, axis=1)
    require(samples.shape == (track.source_frames, 2) and np.isfinite(samples).all(),
            f"{track.stem}: unexpected input PCM")
    if track.crossfeed > 0.0:
        keep = np.float32(1.0 - track.crossfeed)
        bleed = np.float32(track.crossfeed)
        mixed = np.empty_like(samples)
        mixed[:, 0] = keep * samples[:, 0] + bleed * samples[:, 1]
        mixed[:, 1] = bleed * samples[:, 0] + keep * samples[:, 1]
        samples = mixed
    filters = (f"volume={track.gain_db:.5f}dB,"
               "alimiter=limit=0.8550:attack=5:release=50:level=false:latency=true")
    return _ffmpeg(
        samples[:track.end].astype("<f4", copy=False).tobytes(),
        "-loglevel", "error", "-f", "f32le", "-ar", str(RATE), "-ac", "2", "-i", "pipe:0",
        "-af", filters, "-map_metadata", "-1", "-c:a", "libvorbis", "-q:a", "8",
        "-flags:a", "+bitexact", "-fflags", "+bitexact", "-serial_offset", "0", "-f", "ogg", "pipe:1",
    ).stdout


def _verify(track: BgmEntry, ogg: bytes, deep: bool = False) -> None:
    name = track.stem
    digest = sha256_bytes(ogg)
    require(len(ogg) == track.expected_size and digest == track.expected_sha256,
            f"{name}: unexpected OGG, got {len(ogg)} bytes, SHA-256 {digest}")
    k = int(float(np.float32(track.loop_pos)) * RATE)
    require(k == track.k and 2048 <= k < track.end, f"{name}: native seek would land at {k}")
    if not deep:
        LOG.info("%03d %s: pinned hash verified (K=%d E=%d LoopPos=%s, %d bytes SHA-256=%s)",
                 track.slot, track.rel_path, k, track.end, track.loop_pos, len(ogg), digest)
        return
    with sf.SoundFile(BytesIO(ogg)) as stream:
        require(stream.format == "OGG" and stream.subtype == "VORBIS" and stream.samplerate == RATE
                and stream.channels == 2, f"{name}: expected 44.1 kHz stereo Vorbis")
        y = stream.read(dtype="float32", always_2d=True)
        require(y.shape == (track.end, 2) and np.isfinite(y).all(), f"{name}: bad OGG decode")
        require(stream.seek(k) == k, f"{name}: Vorbis seek failed")
        loop = stream.read(dtype="float32", always_2d=True)
        require(np.array_equal(loop.view("uint32"), y[k:].view("uint32")), f"{name}: seek PCM differs")

    a, b = y[-2048:].astype(float), y[k - 2048:k].astype(float)
    aa, bb = np.sum(a * a), np.sum(b * b)
    require(aa > 0 and bb > 0, f"{name}: silent loop seam")
    rho = np.sum(a * b) / math.sqrt(aa * bb)
    rms = 10 * math.log10(aa / bb)
    jump = float(np.max(np.abs(y[-1] - y[k])))
    require(rho > 0.95 and abs(rms) < 0.35 and jump < 0.015,
            f"{name}: seam rho={rho:.6f}, RMS delta={rms:.6f} dB, jump={jump:.8f}")

    level = loudness(y, RATE)
    require(abs(level - TARGET) <= 0.05, f"{name}: {level:.6f} LUFS")
    report = _ffmpeg(ogg, "-i", "pipe:0", "-af", "loudnorm=I=-14:LRA=11:TP=-1:print_format=json",
                     "-f", "null", "-").stderr
    meter = json.loads(report[report.rindex(b"{"):report.rindex(b"}") + 1])
    peak = float(meter["input_tp"])
    require(math.isfinite(peak) and peak <= -1, f"{name}: true peak {peak:.2f} dBTP")
    LOG.info("%03d %s: %.9f LUFS, %.2f dBTP, K=%d E=%d LoopPos=%s loop=%.9f s, "
             "rho=%.9f RMS=%+.9f dB jump=%.9f seek=bit-exact, %d bytes SHA-256=%s",
             track.slot, track.rel_path, level, peak, k, len(y), track.loop_pos, len(loop) / RATE,
             rho, rms, jump, len(ogg), digest)


def make_css_bgms(stock_bgm, fallback_release_dir=None, *, source_dir=None, write_cache=False,
                  deep_verify=False) -> list[tuple[str, str, bytes]]:
    """Return (release path, base route, OGG) rows. Standalone checks use the pinned #99 level."""
    if stock_bgm is not None:
        reference = native_track_loudness(stock_bgm, 99)
        require(abs(reference - TARGET) < 0.001, f"AACC #99 reference changed: {reference:.6f} LUFS")
    rows = []
    for track in BGM_ENTRIES:
        try:
            mp3 = _source(track, source_dir)
        except FileNotFoundError:
            candidates = []
            if fallback_release_dir is not None:
                candidates.append(Path(fallback_release_dir) / track.rel_path)
            candidates.append(CACHE_DIR / track.rel_path)
            cached = next((p for p in candidates if p.is_file()), None)
            if cached is None:
                raise
            LOG.info("%s source missing, checking %s", track.stem, cached)
            ogg = cached.read_bytes()
        else:
            ogg = _encode(track, mp3)
        _verify(track, ogg, deep=deep_verify)
        if write_cache:
            dst = CACHE_DIR / track.rel_path
            dst.parent.mkdir(parents=True, exist_ok=True)
            dst.write_bytes(ogg)
        rows.append((track.rel_path, track.route_key, ogg))
    return rows


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify", action="store_true", required=True, help="Build and verify in memory")
    parser.add_argument("--source-dir", type=Path, help="Optional directory containing the MP3 sources")
    parser.add_argument("--fallback-release-dir", type=Path, help="Pinned OGGs for absent sources only")
    parser.add_argument("--write-cache", action="store_true", help="Write verified OGGs to .build/work/css_bgm")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(message)s", stream=sys.stdout)
    make_css_bgms(None, args.fallback_release_dir, source_dir=args.source_dir,
                  write_cache=args.write_cache, deep_verify=True)
    print(repr(BGM_SECTIONS))
