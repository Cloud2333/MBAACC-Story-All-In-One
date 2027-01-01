"""Build MBAACC-referenced levels for the imported arcade audio."""

import argparse
from collections import defaultdict
from concurrent.futures import ThreadPoolExecutor
import io
import json
import math
from pathlib import Path
import statistics
import subprocess
import sys
from tempfile import TemporaryDirectory

import imageio_ffmpeg
import numpy as np
import soundfile as sf

MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "source/patch"))
from asset_io import require
from catalog import atomic_write
from filepac import FilePac
from release_inputs import GAME, require_files
from story_audio import loudness, read


def level(job):
    source, dest, target, ffmpeg_exe = job
    data = source.read_bytes()
    samples, rate = read(data)
    original = loudness(samples, rate)
    if not math.isfinite(original) or original < -45:
        return source, None, None, target
    change = target - original
    if abs(change) <= 0.65:
        return source, original, original, target
    filters = [f"volume={change:.5f}dB"]
    if float(np.abs(samples).max()) * 10 ** (change / 20) > .891:
        filters.append("alimiter=limit=0.891:attack=5:release=50:level=false:latency=true")
    result = subprocess.run(
        [ffmpeg_exe, "-v", "error", "-xerror", "-f", "f32le",
         "-ar", str(rate), "-ac", str(samples.shape[1]), "-i", "pipe:0",
         "-af", ",".join(filters), "-c:a", "libvorbis", "-q:a", "8", "-f", "ogg", "pipe:1"],
        input=samples.astype("<f4", copy=False).tobytes(), capture_output=True, check=True,
    ).stdout
    adjusted, adjusted_rate = read(result)
    require(adjusted_rate == rate and adjusted.shape == samples.shape, (source, adjusted.shape, samples.shape))
    require(np.abs(adjusted).max() <= 1.0, source)
    actual = loudness(adjusted, rate)
    require(math.isfinite(actual), (source, actual))
    dest.parent.mkdir(parents=True, exist_ok=True)
    dest.write_bytes(result)
    return source, original, actual, target


def source_groups():
    # Only these generated file families are owned by this builder.
    for mode in ("mbac", "react"):
        for n in (71, 72, 73, 74):
            yield f"bgm/{mode}_talk{n}.ogg", str(n)
        for n in (98, 99):
            yield f"bgm/{mode}_special/bgmme{n}.ogg", str(n)
        yield f"bgm/{mode}_ed*.ogg", "ending"
    yield "se/story_se/mbac_*.ogg", "dialogue"
    yield "se/windemo_se/mbac_*.ogg", "victory"
    yield "se/battle_se/mbac_*.ogg", "battle"
    yield "bgm/bgmme*.ogg", "stage"


def reconcile(output, pending):
    """Promote successful encodes, then retire obsolete and now-unadjusted copies."""
    ready = {p.relative_to(pending) for p in pending.rglob("*.ogg")}
    previous = {p.relative_to(output) for pattern, _ in source_groups()
                for p in output.glob(pattern) if p.is_file()}
    for rel in sorted(ready):
        target = output / rel
        target.parent.mkdir(parents=True, exist_ok=True)
        (pending / rel).replace(target)
    for rel in sorted(previous - ready):
        (output / rel).unlink()
    return len(ready)


def main(output, include, game=GAME):
    extra = (MOD / "extra").resolve()
    output, include, game = output.resolve(), include.resolve(), game.resolve()
    require(output != extra and not output.is_relative_to(game) and not include.is_relative_to(game),
            "Use a dedicated calibration output outside Steam and distinct from the source tree")
    require(include.suffix.lower() not in {".json", ".ogg"}, "Expected a timing include file")
    require(not output.exists() or output.is_dir(), f"Calibration output is not a directory: {output}")
    require_files(game / "0001.p", game / "0005.p")
    inputs = {}
    for pattern, target in source_groups():
        sources = sorted(extra.glob(pattern))
        require(sources, f"Missing arcade audio: {extra / pattern}")
        require_files(*sources)
        for src in sources:
            require(src not in inputs, f"Overlapping audio group: {src}")
            inputs[src] = target
    ffmpeg_exe = imageio_ffmpeg.get_ffmpeg_exe()
    music = FilePac(game / "0001.p")
    voice = FilePac(game / "0005.p")

    with music.batch_reader() as read_music:
        def music_loudness(track):
            return loudness(*read(read_music(f"bgm/bgmme{track}.ogg")))

        targets = {str(n): music_loudness(n) for n in (71, 72, 73, 74, 98, 99)}
        targets["ending"] = statistics.median(music_loudness(n) for n in (90, 91, 92, 93, 94))
        targets["stage"] = statistics.median(music_loudness(f"{n:02}") for n in range(60)
                                             if f"bgm/bgmme{n:02}.ogg" in music.entries)

    voice_folders = ("se/story_se/", "se/windemo_se/", "se/battle_se/")
    by_folder = defaultdict(list)
    for name in voice.entries:
        if not name.endswith((".ogg", ".wav")):
            continue
        for folder in voice_folders:
            if name.startswith(folder):
                by_folder[folder].append(name)
                break

    audio = {}
    with voice.batch_reader() as read_voice:
        def audio_reference(folder, *, collect_ogg_info=False):
            names = sorted(by_folder[folder])
            values = []
            for name in names:
                raw = read_voice(name)
                if collect_ogg_info and name.endswith(".ogg"):
                    audio[name.split("/")[-1][:-4]] = sf.info(io.BytesIO(raw))
                values.append(loudness(*read(raw)))
            return statistics.median(value for value in values if math.isfinite(value) and value >= -45), len(names)

        targets["dialogue"], dialogue_count = audio_reference("se/story_se/", collect_ogg_info=True)
        targets["victory"], victory_count = audio_reference("se/windemo_se/")
        targets["battle"], battle_count = audio_reference("se/battle_se/")

    require(all(math.isfinite(t) for t in targets.values()), "Invalid stock audio reference")
    for path in (extra / "se/story_se").glob("mbac_*.ogg"):
        audio[path.stem] = sf.info(path)
    lines = ["// Generated from the installed dialogue audio by calibrate_arcade_audio.py."]
    lines += [f'    {{"{name}", {(info.frames * 60 + info.samplerate - 1) // info.samplerate}}},'
              for name, info in sorted(audio.items()) if info.frames > info.samplerate / 8]
    output.parent.mkdir(parents=True, exist_ok=True)
    include.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".calibrate-", dir=output.parent) as temp:
        pending = Path(temp)
        jobs = [(src, pending / src.relative_to(extra), targets[group], ffmpeg_exe)
                for src, group in inputs.items()]
        with ThreadPoolExecutor(max_workers=8) as pool:
            results = list(pool.map(level, jobs))
        report = {
            "reference_lufs": targets,
            "reference_voice_count": [dialogue_count, victory_count, battle_count],
            "recordings": {path.relative_to(extra).as_posix(): [start, actual, target]
                           for path, start, actual, target in results},
        }
        report_text = json.dumps(report, indent=2, allow_nan=False) + "\n"
        include_bytes = ("\n".join(lines) + "\n").encode("ascii")
        count = reconcile(output, pending)
        atomic_write(include, include_bytes)
        atomic_write(include.with_suffix(".json"), report_text.encode("utf-8"))
    print(f"{len(audio)} dialogue timings, {len(results)} imported recordings compared, "
          f"{count} files adjusted", flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    cli.add_argument("output", type=Path)
    cli.add_argument("include", type=Path)
    cli.add_argument("--game", type=Path, default=GAME)
    args = cli.parse_args()
    main(args.output, args.include, args.game)
