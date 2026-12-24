"""Recover draft Japanese timing from the original Re-ACT ending recordings."""

import argparse
import io
import json
import math
from pathlib import Path
import statistics
import sys

from faster_whisper import WhisperModel
import numpy as np
from scipy.signal import butter, resample_poly, sosfiltfilt
import soundfile as sf

MOD = Path(__file__).resolve().parents[2]
RATE = 16000


def audio(pack, track):
    blob, entries = pack
    offset, size = entries[f"{track}.MP3"]
    pcm, rate = sf.read(io.BytesIO(blob[offset:offset + size]), always_2d=True, dtype="float32")
    divisor = math.gcd(rate, RATE)
    return resample_poly(pcm, RATE // divisor, rate // divisor, axis=0)


def center_voice(mix, ref):
    band = butter(3, (240, 6500), btype="bandpass", fs=RATE, output="sos")
    center = mix.mean(axis=1)
    if len(mix) != len(ref):
        return sosfiltfilt(band, center).astype("float32")
    # Both channels contain the same voice, so the stereo side isolates the
    # common backing. Its gain drops while the original dialogue is present.
    sides = [sosfiltfilt(band, item[:, 0] - item[:, 1]) for item in (mix, ref)]
    step = RATE // 20
    centers = np.arange(0, len(mix), step)
    gain = []
    for pos in centers:
        lo, hi = max(0, pos - 2 * step), min(len(mix), pos + 2 * step)
        left, right = (side[lo:hi] for side in sides)
        denominator = np.dot(right, right)
        fit = np.dot(left, right) / denominator if denominator > .0001 else 0.18
        gain.append(min(1.2, max(0.0, fit)))
    gain = [statistics.median(gain[max(0, i-2):i+3]) for i in range(len(gain))]
    curve = np.interp(np.arange(len(mix)), centers, gain)
    residual = center - ref.mean(axis=1) * curve
    return sosfiltfilt(band, residual).astype("float32")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model", default="tiny")
    parser.add_argument("--device", default="cpu")
    parser.add_argument("--raw", action="store_true")
    parser.add_argument("tracks", nargs="*", type=int)
    args = parser.parse_args()
    donor = Path((MOD / ".build/original-path.txt").read_text().strip())
    sys.path.insert(0, str(donor.parent))
    from port_edition_ui import read_react_pk

    pack = read_react_pk(MOD / ".build/react-original/10.p")
    ref = audio(pack, 96)
    results = MOD / ".build/react-ending-transcripts" / (Path(args.model).name + ("-raw" if args.raw else ""))
    results.mkdir(parents=True, exist_ok=True)
    model = WhisperModel(args.model, device=args.device, compute_type="int8",
                         cpu_threads=8, local_files_only=True)
    default_tracks = [117, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110,
                      111, 112, 113, 114, 115, 118, 96]
    for track in args.tracks or default_tracks:
        output = results / f"{track}.json"
        if output.is_file():
            continue
        source = audio(pack, track)
        voice = source.mean(axis=1) if args.raw or track == 96 else center_voice(source, ref)
        sf.write(results / f"{track}-reference.wav", voice, RATE)
        segments, _ = model.transcribe(
            voice, language="ja", beam_size=5, word_timestamps=True,
            vad_filter=True, vad_parameters={"min_silence_duration_ms": 400},
            condition_on_previous_text=False,
        )
        rows = []
        for segment in segments:
            rows.append({
                "start": round(segment.start, 3), "end": round(segment.end, 3),
                "ja": segment.text.strip(), "score": round(segment.avg_logprob, 3),
                "words": [[round(w.start, 3), round(w.end, 3), w.word]
                          for w in segment.words or []],
            })
        output.write_text(json.dumps(rows, ensure_ascii=False, indent=2), encoding="utf-8")
        print(track, len(rows), flush=True)


if __name__ == "__main__":
    main()
