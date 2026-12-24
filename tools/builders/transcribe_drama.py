"""Recover editable, word-timed Japanese drafts from the supplied Drama CDs."""

import argparse
import sys
import json
from pathlib import Path

import numpy as np
from scipy.signal import resample_poly
import soundfile as sf


MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "source/patch"))
from asset_io import digest

AUDIO_RATE = 16000
ALBUMS = {
    "pyramid": ("ドラマCD 路地裏ピラミッドナイト", 10),
    "ladies": ("Drama CD -Ladies in the water-", 9),
}


def sources(root):
    for album, (folder, count) in ALBUMS.items():
        for number in range(1, count + 1):
            yield f"{album}/{number:02d}", root / folder / f"{number:02d}.mp3"


def main():
    from faster_whisper import BatchedInferencePipeline, WhisperModel
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path("G:/Downloads"))
    parser.add_argument("--out", type=Path, default=MOD / ".build/drama/asr")
    parser.add_argument("--model", default="turbo")
    parser.add_argument("--device", default="cuda", choices=("cpu", "cuda"))
    parser.add_argument("--batch", default=4, type=int)
    parser.add_argument("--channel", choices=("center", "left", "right"), default="center")
    parser.add_argument("--prompt")
    parser.add_argument("tracks", nargs="*")
    args = parser.parse_args()

    whisper = WhisperModel(args.model, device=args.device,
                           compute_type="float16" if args.device == "cuda" else "int8",
                           cpu_threads=8, local_files_only=True)
    model = BatchedInferencePipeline(whisper)
    for key, source in sources(args.source):
        if args.tracks and key not in args.tracks and key.partition("/")[0] not in args.tracks:
            continue
        target = args.out / f"{key}.json"
        if target.exists():
            continue
        source_sha256 = digest(source)
        stereo, rate = sf.read(source, dtype="float32", always_2d=True)
        voice = stereo.mean(axis=1) if args.channel == "center" else stereo[:, int(args.channel == "right")]
        divisor = int(np.gcd(rate, AUDIO_RATE))
        voice = resample_poly(voice, AUDIO_RATE // divisor, rate // divisor)
        print(f"{key}: {len(stereo) / rate:.3f} s, recognizing", flush=True)
        results, info = model.transcribe(
            voice, language="ja", task="transcribe", batch_size=args.batch, beam_size=5,
            vad_filter=True, vad_parameters={"min_silence_duration_ms": 320, "speech_pad_ms": 160},
            word_timestamps=True, without_timestamps=False, initial_prompt=args.prompt,
        )
        rows = []
        for segment in results:
            rows.append({
                "start_ms": round(segment.start * 1000),
                "end_ms": round(segment.end * 1000),
                "ja": segment.text.strip(),
                "avg_logprob": round(segment.avg_logprob, 3),
                "no_speech_prob": round(segment.no_speech_prob, 3),
                "words": [[round(w.start * 1000), round(w.end * 1000), w.word, round(w.probability, 3)]
                          for w in segment.words or []],
            })
        data = {
            "source_sha256": source_sha256, "sample_rate": rate, "frames": len(stereo),
            "duration_ms": round(len(stereo) * 1000 / rate), "model": args.model, "channel": args.channel,
            "vad_duration_ms": round(info.duration_after_vad * 1000), "segments": rows,
        }
        target.parent.mkdir(parents=True, exist_ok=True)
        temporary = target.with_suffix(".tmp")
        temporary.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        temporary.replace(target)
        print(f"{key}: {len(rows)} segments, {data['vad_duration_ms'] / 1000:.1f} s after VAD", flush=True)


if __name__ == "__main__":
    main()
