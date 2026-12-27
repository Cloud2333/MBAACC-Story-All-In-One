"""Zero-latency ITU-R BS.1770 loudness calibration referenced to stock MBAACC audio."""

from __future__ import annotations

from functools import lru_cache
import math
from pathlib import Path

import numpy as np
import pyloudnorm
from scipy.ndimage import maximum_filter1d, uniform_filter1d
from scipy.signal import resample_poly

# Stock MBAACC reference targets measured on actual stereo speaker playback output
# (mono DirectSound / Heroine12 buffers duplicate 1.0x to both L and R = +3.01 dB vs 1ch).
# Verified from Steam stock 0001.p (73 stereo BGM tracks) and 0005.p (80 mono normal_se tracks):
MBAACC_BGM_STEREO_LUFS = -12.67
MBAACC_SE_STEREO_LUFS = -9.97


@lru_cache(maxsize=16)
def _meter(rate: int) -> pyloudnorm.Meter:
    return pyloudnorm.Meter(rate)


def stereo_playback_lufs(samples: np.ndarray, rate: int) -> float:
    """Measure integrated ITU-R BS.1770 LUFS of the actual stereo speaker output."""
    arr = np.asarray(samples, dtype=np.float32)
    is_mono = arr.ndim == 1 or arr.shape[1] == 1
    if arr.ndim == 2 and arr.shape[1] == 1:
        arr = arr[:, 0]
    divisor = math.gcd(int(rate), 16000)
    up, down = 16000 // divisor, int(rate) // divisor
    res = resample_poly(arr, up, down, axis=0) if up != down else arr
    if len(res) < 6400:
        pad = (0, 6400 - len(res)) if res.ndim == 1 else ((0, 6400 - len(res)), (0, 0))
        res = np.pad(res, pad)
    if is_mono:
        res = np.column_stack([res, res])
    return float(_meter(16000).integrated_loudness(res))


def _zero_latency_limit(samples: np.ndarray, rate: int, limit: float) -> np.ndarray:
    """Channel-linked zero-latency smooth lookahead peak limiter (exact 0-sample delay, C1-continuous)."""
    abs_peak = np.max(np.abs(samples), axis=1) if samples.ndim == 2 else np.abs(samples)
    if float(abs_peak.max()) <= limit:
        return samples
    # Mathematical guarantee: if held = max over radius R and smoothed twice with box radius r (2r <= R),
    # then env[t] >= abs_peak[t] EVERYWHERE without any instantaneous gain step or hard-clip harmonics!
    r = max(1, int(round(rate * 0.005)))          # 5 ms half-width per box smooth
    smooth_win = 2 * r + 1                        # ~10 ms
    look_win = 4 * r + 3                          # ~20 ms (radius 2r+1 > 2r => strictly >= abs_peak)
    held = maximum_filter1d(abs_peak, size=look_win, mode="nearest")
    env = uniform_filter1d(held, size=smooth_win, mode="nearest")
    env = uniform_filter1d(env, size=smooth_win, mode="nearest")
    gain = np.where(env > limit, limit / np.maximum(env, 1e-9), 1.0).astype(np.float32)
    if samples.ndim == 2:
        return samples * gain[:, None]
    return samples * gain


def calibrate_samples(
    samples: np.ndarray,
    rate: int,
    target_stereo_lufs: float,
    peak_limit: float = 0.86,
    max_boost_db: float = 15.0,
) -> tuple[np.ndarray, float, float]:
    """Calibrate audio samples to target_stereo_lufs with exact 0-sample latency & smooth peak ceiling.

    Returns (calibrated_float32, original_lufs, calibrated_lufs).
    """
    arr = np.asarray(samples, dtype=np.float32)
    orig_lufs = stereo_playback_lufs(arr, rate)
    if not math.isfinite(orig_lufs) or orig_lufs < -45.0:
        out = _zero_latency_limit(arr, rate, peak_limit)
        cur_lufs = orig_lufs if out is arr else stereo_playback_lufs(out, rate)
        return out.astype(np.float32, copy=False), orig_lufs, cur_lufs

    total_db = 0.0
    out = _zero_latency_limit(arr, rate, peak_limit)
    cur_lufs = orig_lufs if out is arr else stereo_playback_lufs(out, rate)
    if not math.isfinite(cur_lufs):
        return out.astype(np.float32, copy=False), orig_lufs, cur_lufs
    for _ in range(4):
        err = target_stereo_lufs - cur_lufs
        if abs(err) <= 0.08:
            break
        total_db = max(-24.0, min(max_boost_db, total_db + err))
        lin = float(10.0 ** (total_db / 20.0))
        out = _zero_latency_limit(arr * lin, rate, peak_limit)
        cur_lufs = stereo_playback_lufs(out, rate)
        if not math.isfinite(cur_lufs):
            break
    return out.astype(np.float32, copy=False), orig_lufs, cur_lufs


def calibrate_to_vorbis(
    samples: np.ndarray,
    rate: int,
    target_stereo_lufs: float,
    out_path: Path,
    peak_limit: float = 0.85,
    max_decoded_peak: float = 0.98,
    compression_level: float = 0.75,
) -> tuple[float, float, float]:
    """Calibrate samples and encode to Ogg Vorbis, guaranteeing exact frame count & decoded peak < max_decoded_peak.

    Returns (orig_lufs, actual_decoded_lufs, actual_decoded_peak).
    """
    import soundfile as sf

    orig_frames = len(samples)
    orig_ch = samples.shape[1] if samples.ndim == 2 else 1
    limit = peak_limit
    orig_lufs = float("-inf")
    actual_lufs = float("-inf")
    actual_peak = 0.0
    for _ in range(5):
        calibrated, orig_lufs, _ = calibrate_samples(samples, rate, target_stereo_lufs, peak_limit=limit)
        write_vorbis_chunked(out_path, calibrated, rate, compression_level=compression_level)
        decoded, dec_rate = sf.read(out_path, dtype="float32", always_2d=True)
        if dec_rate != rate or decoded.shape != (orig_frames, orig_ch):
            raise ValueError(f"Vorbis frame/channel mismatch on {out_path}: {decoded.shape} != {(orig_frames, orig_ch)}")
        actual_peak = float(np.abs(decoded).max())
        actual_lufs = stereo_playback_lufs(decoded, rate)
        if actual_peak < max_decoded_peak:
            return orig_lufs, actual_lufs, actual_peak
        # Smoothly lower the pre-Vorbis ceiling so MDCT ringing stays cleanly below max_decoded_peak
        limit = min(limit * 0.90, limit * (max_decoded_peak - 0.05) / actual_peak)
    raise ValueError(f"Failed to keep decoded Vorbis peak < {max_decoded_peak} on {out_path} (got {actual_peak:.4f})")


def write_vorbis_chunked(path: Path, samples: np.ndarray, rate: int, compression_level: float = 0.75) -> None:
    """Write float32 PCM to Ogg Vorbis in 65536-frame chunks (avoids libsndfile large-write crash)."""
    import soundfile as sf

    arr = np.ascontiguousarray(samples, dtype=np.float32)
    channels = arr.shape[1] if arr.ndim == 2 else 1
    with sf.SoundFile(path, "w", int(rate), channels, format="OGG", subtype="VORBIS",
                      compression_level=compression_level) as enc:
        for i in range(0, len(arr), 65536):
            enc.write(arr[i:i + 65536])
