"""Build Back Alley Alliance Radio on the HD recordings' presentation clock."""

from argparse import ArgumentParser
import json
import os
from pathlib import Path
import sys

import numpy as np

from audio_loudness import MBAACC_BGM_STEREO_LUFS, calibrate_to_vorbis

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "source/patch"))
from asset_io import digest


# Authored timestamps already use these recordings. Do not shift them at playback.
RECORDINGS = {
    "radio/01": ("Back_Alley_Alliance_1.mp4", "0cf9029b2f406add1edb5eec5df6f4526d8f436b0999e53600668693d9937bf8"),
    "radio/02": ("Back_Alley_Alliance_2.mp4", "daca8342289c34749b349600c88277d074a2824e09235077ed6d9a21e4363310"),
}
VERSION = 3


def _source(filename, root, radio_dir):
    env_dir = os.environ.get("MBAACC_SOURCE_DIR")
    folders = [radio_dir, root, Path(env_dir) if env_dir else None]
    candidates = [Path(folder) / filename for folder in folders if folder is not None]
    for path in candidates:
        if path.is_file():
            return path
    raise FileNotFoundError(f"Missing HD recording. Tried {candidates}")


def _decode(file):
    import av
    with av.open(str(file)) as movie:
        video, audio = movie.streams.video[0], movie.streams.audio[0]
        if ((video.width, video.height, video.average_rate, video.start_time) != (640, 360, 30, 0)
                or video.codec_context.name != "h264" or audio.codec_context.name != "aac"
                or (audio.rate, audio.channels, audio.start_time) != (44100, 2, 0)):
            raise ValueError(f"Unexpected recording: {file}")
        frames = round(audio.duration * audio.time_base * audio.rate)
        if abs(frames / audio.rate - video.duration * video.time_base) > .06:
            raise ValueError(f"Different stream lengths: {file}")
        samples = np.empty((frames, 2), dtype=np.float32)
        pos = 0
        for frame in movie.decode(audio):
            if (frame.pts is None or frame.pts * frame.time_base * audio.rate != pos
                    or frame.format.name != "fltp" or frame.sample_rate != audio.rate
                    or frame.layout.name != "stereo" or pos + frame.samples > frames):
                raise ValueError(f"Unexpected AAC frame at sample {pos}: {file}")
            samples[pos:pos + frame.samples] = frame.to_ndarray().T
            pos += frame.samples
        if pos != frames or not np.isfinite(samples).all():
            raise ValueError(f"Incomplete or invalid AAC samples ({pos}/{frames}): {file}")
        return samples, dict(rate=audio.rate, channels=2, width=video.width, height=video.height,
                             frames=frames, duration_ms=round(frames*1000/audio.rate),
                             video_frames=video.frames, fps=int(video.average_rate),
                             gap_samples=frames-pos, orig_peak=float(np.abs(samples).max()))


def prepare(root, cache, titles, radio_dir=None):
    cache = Path(cache)
    cache.mkdir(parents=True, exist_ok=True)
    if len(titles) > len(RECORDINGS):
        raise ValueError("Missing radio recording manifest entry")
    sources = {}
    receipt = cache / "radio.json"
    saved = json.loads(receipt.read_bytes()) if receipt.exists() else {}
    result = {}
    for key, (filename, expected) in list(RECORDINGS.items())[:len(titles)]:
        file = sources[key] = _source(filename, root, radio_dir)
        sha = digest(file)
        if sha != expected:
            raise ValueError(f"Wrong recording for HD timings: {file} ({sha}, expected {expected})")
        path = cache / (key + ".ogg")
        path.parent.mkdir(parents=True, exist_ok=True)
        val = saved.get(key, {})
        if (val.get("calibration_version") == VERSION and val.get("source_sha256") == sha
                and val.get("target_lufs") == MBAACC_BGM_STEREO_LUFS
                and path.is_file() and digest(path) == val.get("sha256")):
            result[key] = val
            continue
        samples, val = _decode(file)
        tmp = path.with_suffix(".tmp")
        try:
            orig, actual, peak = calibrate_to_vorbis(
                samples, val["rate"], target_stereo_lufs=MBAACC_BGM_STEREO_LUFS, out_path=tmp,
                peak_limit=0.85, max_decoded_peak=0.98, compression_level=0.80)
            tmp.replace(path)
        except Exception:
            tmp.unlink(missing_ok=True)
            raise
        del samples
        val.update(source_file=filename, source_sha256=sha, sha256=digest(path),
                   calibration_version=VERSION, target_lufs=MBAACC_BGM_STEREO_LUFS,
                   orig_lufs=orig, actual_lufs=actual, peak=peak, compression_level=0.80)
        result[key] = val
        print(f"{key} Vorbis: {val['frames']} stereo frames @ 44100 Hz "
              f"({orig:.3f} -> {actual:.3f} LUFS, pk={peak:.5f})", flush=True)
    merged = {**saved, **result}
    receipt_tmp = receipt.with_suffix(".json.tmp")
    receipt_tmp.write_text(json.dumps(merged, indent=2) + "\n", "utf8")
    receipt_tmp.replace(receipt)
    return sources, result


def compile_episode(source, speakers, duration, layout, lang="zh"):
    """Select the locale before layout. The legacy player calls the display slot 'zh'."""
    text_key, name_key = {"jpn": ("ja", "name_jp"), "eng": ("en", "name_en"),
                          "zh": ("zh", "name")}[lang]
    cues = []
    last_end = {}
    for row in json.loads(source.read_bytes()):
        actor = row["speaker"]
        begin, end = row["start_ms"], row["end_ms"]
        raw_text = row.get(text_key)
        if raw_text is None and lang == "zh":
            raw_text = row.get("text")
        text = (raw_text or "").strip()
        name = speakers[actor][name_key].strip()
        if (not row["ja"].strip() or not text or not name or not 0 <= begin < end <= duration
                or (cues and begin < cues[-1]["start_ms"]) or begin < last_end.get(actor, 0)
                or (lang == "zh" and any("０" <= ch <= "９" or "Ａ" <= ch <= "Ｚ"
                                         or "ａ" <= ch <= "ｚ" for ch in text))):
            raise ValueError(f"Invalid {lang} subtitle {source}: {row}")
        last_end[actor] = end
        cues.append(dict(start_ms=begin, end_ms=end, name=name,
                         portrait="", nameplate=actor, zh=text))
    layout(cues)
    for row in cues:
        cells = len(row["zh"].replace("\n", ""))
        if row["end_ms"] - row["start_ms"] < cells * 50:
            raise ValueError(f"Not enough time to reveal {source}: {row}")
    return dict(duration_ms=duration, scenes=[dict(start_ms=0, background="video")], cues=cues)


if __name__ == "__main__":
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--radio-dir", type=Path)
    parser.add_argument("--cache", type=Path, default=Path(__file__).resolve().parents[2] / ".build/work/drama_radio")
    args = parser.parse_args()
    prepare(Path.cwd(), args.cache, RECORDINGS, radio_dir=args.radio_dir)
