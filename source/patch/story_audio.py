"""Native audio levels shared by the VN exporter and arcade builders."""
from functools import lru_cache
import io
import json
import math
import statistics
import subprocess

import imageio_ffmpeg
import numpy as np
import pyloudnorm
from scipy.signal import resample_poly
import soundfile as sf

from filepac import FilePac


def read(data):
    return sf.read(io.BytesIO(data), dtype="float32", always_2d=True)


@lru_cache(maxsize=16)
def _meter(rate):
    return pyloudnorm.Meter(rate)


def loudness(samples, rate):
    divisor = math.gcd(rate, 16000)
    up, down = 16000 // divisor, rate // divisor
    if up != down:
        samples = resample_poly(samples, up, down)
    if len(samples) < 6400:
        samples = np.pad(samples, ((0, 6400 - len(samples)), (0, 0)))
    return _meter(16000).integrated_loudness(samples)


def story_bgm_levels(profile, dialogue, ending):
    gains = {}
    for folder in (profile / "bgm", profile / "prologue/bgm"):
        for path in sorted(folder.glob("*.ogg")):
            samples, rate = read(path.read_bytes())
            peak_lin = float(np.abs(samples).max()) if len(samples) else 0.0
            if peak_lin <= 0.0:
                continue
            measured = loudness(samples, rate)
            if not math.isfinite(measured):
                continue
            target = ending if path.stem == "mb96" else dialogue
            peak = 20 * math.log10(peak_lin)
            gain = math.floor(100 * min(target - measured, -0.3 - peak))
            gains[path.relative_to(profile).as_posix()] = gain
    return gains


def native_track_loudness(pack, track):
    return loudness(*read(pack.read(f"bgm/bgmme{track}.ogg")))


def story_levels(profile, game):
    music = FilePac(game / "0001.p")
    sounds = FilePac(game / "0005.p")

    with music.batch_reader() as read_music:
        def track_loudness(track):
            return loudness(*read(read_music(f"bgm/bgmme{track}.ogg")))

        targets = {
            "dialogue": statistics.median(track_loudness(track) for track in range(71, 75)),
            "ending": statistics.median(track_loudness(track) for track in range(90, 95)),
            "battle": statistics.median(track_loudness(f"{track:02}") for track in range(60)
                                        if f"bgm/bgmme{track:02}.ogg" in music.entries),
        }
    with sounds.batch_reader() as read_sound:
        effects = [loudness(*read(read_sound(name))) for name in sounds.entries
                   if name.startswith("se/normal_se/") and name.endswith((".wav", ".ogg"))]
    targets["effects"] = float(np.quantile([value for value in effects if value >= -45], 0.9))

    rows = story_bgm_levels(profile, targets["dialogue"], targets["ending"])
    for wave in sorted(profile.glob("**/sounds/*.wav")):
        samples, rate = read(wave.read_bytes())
        peak = float(np.abs(samples).max()) if len(samples) else 0.0
        if peak > 0.0:
            measured = float(loudness(samples, rate))
            if not math.isfinite(measured):
                continue
            adjustment = targets["effects"] - measured
            attenuation = math.floor(100 * min(0.0, adjustment, -1.0 - 20 * math.log10(peak)))
            if attenuation:
                rows[wave.relative_to(profile).as_posix()] = attenuation
    (profile / "audio-levels.json").write_text(json.dumps(rows, indent=2) + "\n", encoding="utf8")

    # These four original recordings feed the native battle player when a venue has no host track.
    for source in sorted((profile / "battle" / "bgm").glob("*.ogg")):
        original, rate = read(source.read_bytes())
        peak_lin = float(np.abs(original).max()) if len(original) else 0.0
        if peak_lin <= 0.0:
            continue
        measured = loudness(original, rate)
        if not math.isfinite(measured):
            continue
        peak = 20 * math.log10(peak_lin)
        adjustment = min(0.0, targets["battle"] - measured, -1.5 - peak)
        if not adjustment:
            continue
        result = subprocess.run(
            [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-xerror", "-f", "f32le",
             "-ar", str(rate), "-ac", str(original.shape[1]), "-i", "pipe:0",
             "-af", f"volume={adjustment:.5f}dB", "-c:a", "libvorbis", "-q:a", "6", "-f", "ogg", "pipe:1"],
            input=original.astype("<f4", copy=False).tobytes(), capture_output=True, check=True,
        ).stdout
        adjusted, adjusted_rate = read(result)
        if adjusted_rate != rate or adjusted.shape != original.shape or np.abs(adjusted).max() > 1.0:
            raise ValueError(f"Invalid calibrated story battle music: {source.name}")
        source.write_bytes(result)
    return targets
