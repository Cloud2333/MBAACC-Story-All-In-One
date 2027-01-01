"""Catalogue supplied game recordings. Reuse the existing masters before encoding."""
from concurrent.futures import ThreadPoolExecutor
from io import BytesIO
import json
import math
from pathlib import Path
import re
import subprocess

import numpy as np
from scipy.signal import correlate
import soundfile as sf

from audio_loudness import MBAACC_BGM_STEREO_LUFS, stereo_playback_lufs
from asset_io import sha256_bytes
from .ps2_media import adx, executable, ffmpeg
from .scenarios import CAST, EDITIONS, LANGS, localized


# Official English names are proper titles in each locale. Numbers are donor slots,
# not CD order. The AC spellings below come from SPR/SPECIAL_MUSIC00..04.AGI.
AC = {"00": "Starting Act Cadenza", "71": "Bad Presentiment I", "72": "Bad Presentiment II",
      "73": "Fairy Tale Transparently (Pre)", "74": "Melty Blood (Pre)", "80": "Abyss",
      "81": "Nightmare now...", "82": "Retort?", "83": "Tomorrow", "84": "Eyesore",
      "85": "Wanderer", "90": "Memories of ones", "91": "終わりない夢廻",
      "98": "Underdog!", "99": "Victimize"}
MB = {"11": "Emergency Occurrence", "14": "Gなアイツ", "15": "Chinese Girl",
      "96": "Memories of once", "97": "On the edge", "98": "Remember!", "99": "I will begin"}
REACT = {"15": MB["15"], "95": AC["91"], "96": MB["96"], "71": "Bad Presentiment",
         "72": "A Swelling Feeling", "73": AC["73"], "74": AC["74"],
         "97": "On the Edge (Re-ACT)", "98": "Remember! (Re-ACT)", "99": "I Will Begin! (Re-ACT)"}
SPECIAL = {"55": "空の境界 俯瞰風景", "90": "Everlasting Destiny", "90b": "Everlasting Destiny (Semi-Long)",
           "90c": "Everlasting Destiny (Long)", "92b": "Again with you... (Long)",
           "93b": "静寂のフォルティッシモ (Long)", "58": "Gなアイツ (ver.2009)",
           "36": 'Truth from "Melty Blood"'}
# For cues with no credited title in the donor use the game function, not a guessed CD title.
FUNCTIONS = {
    "70": localized("楽曲 70", "Track 70", "曲目 70", "트랙 70", "Трек 70", "Piste 70", "Pista 70"),
    "59": localized("姫ステージ", "Archetype: Earth", "真祖爱尔奎特舞台", "공주 알퀘이드 스테이지", "Арена Архетипа Земли",
                    "Arène d'Archétype : Terre", "Escenario de Arquetipo: Tierra"),
}
NOVEL = localized("ノベル", "Story", "剧情", "스토리", "История", "Histoire", "Historia")


_BGM_ENTRY_RE = re.compile(r"(?m)^\[BGM_(\d+)\]\s*File\s*=\s*bgmme(\w+)[ \t]*(?://([^\r\n]*))?")
_COMMENT_SPLIT_RE = re.compile(r"[（(]")
_AC_BGM_RE = re.compile(r"BGMME\d+\.ADX")


def native_tracks(pack):
    cues, titles = {}, dict(SPECIAL)
    text = pack.read("bgm/bgm.txt").decode("cp932")
    for slot, stem, comment in _BGM_ENTRY_RE.findall(text):
        if stem in cues:
            continue  # aliases such as 48 -> 16 are not additional tracks
        cues[stem] = int(slot)
        titles.setdefault(stem, _COMMENT_SPLIT_RE.split(comment.strip(), 1)[0].strip())
    names = {n[9:-4] for n in pack.entries if n.startswith("bgm/bgmme") and n.endswith(".ogg")}
    if names != cues.keys():
        raise ValueError(f"Stock BGM table mismatch: {names ^ cues.keys()}")
    return cues, titles


def track_label(edition, key, native):
    if edition == "mb2002" and 81 <= int(key) <= 91:
        return {lang: f"{v} · {key}" for lang, v in NOVEL.items()}
    if edition == "react" and int(key) >= 100:
        cid = int(key) - 100
        name = REACT["95" if cid in (9, 10, 11, 12, 15) else "96"]
        return {lang: f"{name} · {CAST[cid]['names'][lang]}" for lang in LANGS}
    if (edition == "react" and key == "70") or key == "59":
        return FUNCTIONS[key]
    overrides = {"mb2002": MB, "react": REACT, "mbac": AC}.get(edition, {})
    return localized(overrides[key] if key in overrides else native[key])


def mb_tracks(ctx):
    """Use the project's verified DATA00 offsets directly inside the 2002 ISO."""
    index = json.loads((ctx.root / "vn_ingame/research/mb2002_catalog.json").read_bytes())
    extent = ctx.mb["MELTYB~1/DATA00.P"]
    source = next(x for x in index["inputs"] if x["file"] == "data00.p")
    if sha256_bytes(extent.read()) != source["sha256"]:
        raise ValueError("Wrong MB2002 DATA00.P")
    pack = next(x for x in index["packs"] if x["pack"] == "data00.p")
    for entry in pack["entries"]:
        if entry["name"].endswith(".MP3"):
            yield entry["name"][:-4], extent.read(entry["offset"], entry["size"])


def donors(ctx, edition):
    if edition == "mb2002":
        yield from mb_tracks(ctx)
    elif edition == "react":
        pack = ctx.react["10"]
        for name, entry in sorted(pack.entries.items(), key=lambda pair: int(pair[0].split(".")[0])):
            if name.endswith(".MP3"):
                yield name[:-4], pack.read(entry)
    elif edition == "mbac":
        if ctx.ac["ADX/BGMME80.ADX"].read() != ctx.ac["BGMME80.ADX"].read():
            raise ValueError("Review alternative AC options cue")
        for name, file in sorted(ctx.ac.items()):
            if _AC_BGM_RE.fullmatch(name):
                yield name[5:-4], file.read()
    elif edition == "mbaa":
        # A second mono 24 kHz copy under SYS is used for the same VS sting.
        main = (ctx.aa / "BGMME84.ADX").read_bytes()
        alternate = (ctx.aa / "SYS/BGMME84.ADX").read_bytes()
        if not float(correlate(fingerprint(main), fingerprint(alternate), method="fft").max()) >= .99:
            raise ValueError("Review alternative AA VS cue")
        for path in sorted(ctx.aa.glob("BGMME*.ADX")):
            yield path.stem[5:].lower(), path.read_bytes()


def existing(edition, key):
    """Known edition-specific masters, including the already trimmed loop edits."""
    if edition == "mb2002":
        if key in ("11", "14", "15"):
            return f"vn/battle/bgm/bgmme{key}"
        if 81 <= int(key) <= 91:
            return "vn/bgm/" + key
        return {"96": "vn/bgm/mb96", "99": "base/bgm/mb02_css"}.get(key)
    if edition == "react":
        if int(key) >= 100:
            return "react/bgm/react_ed" + key[1:]
        if key in ("71", "72", "73", "74"):
            return "react/bgm/react_talk" + key
        if key in ("98", "99"):
            return "react/bgm/bgmme" + key
        return {"15": "vn/battle/bgm/bgmme15", "96": "react/bgm/react_ed"}.get(key)
    if edition == "mbac":
        if key in ("71", "72", "73", "74"):
            return "mbac/bgm/mbac_talk" + key
        return {"90": "mbac/bgm/mbac_ed", "91": "mbac/bgm/mbac_ed2"}.get(key)
    if edition == "mbaa":
        if key == "55":
            return "base/bgm/bgmme55"
        if key in ("09", "22", "44", "58", "71", "72", "73", "75"):
            return "boss_rush/bgm/bgmme" + key
    return None


def fingerprint(data):
    # Downmix before low-rate resampling, allowing codec delay and gain differences.
    mono = ffmpeg(data, "-t", "16", "-ac", "1", "-ar", "1024", "-f", "f32le", "-")
    x = np.frombuffer(mono, "<f4")[:15000].copy()
    if not len(x):
        raise ValueError("Empty audio track")
    x -= x.mean()
    norm = float(np.sqrt((x*x).sum()))
    if not (norm > 0 and math.isfinite(norm)):
        raise ValueError("Silent or invalid audio track")
    return x / norm


def encode(raw, path):
    if raw[:2] == b"\x80\x00":
        samples, rate = adx(raw)
    else:
        samples, rate = sf.read(BytesIO(raw), dtype="float32", always_2d=True)
    peak = float(np.max(np.abs(samples))) if len(samples) else 0.0
    # A bounded, static adjustment preserves dynamics. Avoid adding gain into peaks.
    target = MBAACC_BGM_STEREO_LUFS - stereo_playback_lufs(samples, rate)
    if not (peak > 0 and math.isfinite(target)):
        raise ValueError(f"Silent or invalid audio track: {path}")
    ceiling = 20 * np.log10(.90 / peak)
    gain = min(float(np.clip(target, -3, 3)), float(ceiling))
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(".ogg.tmp")
    try:
        # libsndfile randomizes the Ogg stream serial. The bitexact muxer does not.
        subprocess.run([executable("ffmpeg"), "-v", "error", "-nostdin", "-f", "f32le",
                        "-ar", str(rate), "-ac", str(samples.shape[1]), "-i", "pipe:0",
                        "-af", f"volume={gain:.6f}dB", "-map_metadata", "-1", "-fflags", "+bitexact",
                        "-flags:a", "+bitexact", "-c:a", "libvorbis", "-q:a", "6",
                        "-f", "ogg", "-y", str(tmp)],
                       input=samples.astype("<f4", copy=False).tobytes(), check=True)
        info = sf.info(tmp)
        if (info.frames, info.samplerate, info.channels) != (len(samples), rate, samples.shape[1]):
            raise ValueError(f"Audio frame count changed: {path}")
        tmp.replace(path)
    except Exception:
        tmp.unlink(missing_ok=True)
        raise


def build(ctx):
    stock = ctx.stock["0001.p"]
    slots, titles = native_tracks(stock)
    seen, editions = {}, []

    def resolve(edition, key, raw):
        dest = existing(edition, key)
        if dest:
            source = f"release:common/{dest}.ogg"
            reference = (ctx.release / source[8:]).read_bytes()
        elif edition == "mbaa":
            source = f"stock:0001.p:bgm/bgmme{key}.ogg"
            reference = stock.read(source.split(":")[2])
        else:
            relative = f"common/special/bgm/{edition}/{key}.ogg"
            encode(raw, ctx.output / relative)
            return "release:" + relative
        score = float(correlate(fingerprint(raw), fingerprint(reference), method="fft").max())
        if not score > .85:
            raise ValueError(f"Review {edition}/{key} vs {source}: {score:.3f}")
        return source

    with ThreadPoolExecutor(max_workers=3) as pool:
        for edition in ("mb2002", "react", "mbac", "mbaa", "mbaacc"):
            tracks = []
            entries = ((key, None) for key in sorted(slots)) if edition == "mbaacc" else donors(ctx, edition)
            for key, data in entries:
                if data is None:
                    source = f"stock:0001.p:bgm/bgmme{key}.ogg"
                else:
                    digest = sha256_bytes(data)
                    if digest not in seen:
                        seen[digest] = pool.submit(resolve, edition, key, data)
                    source = seen[digest]
                tracks.append(dict(id=f"{edition}_{key}", source=source, bgm_id=-1,
                                   titles=track_label(edition, key, titles)))
            editions.append(dict(id=edition, labels=EDITIONS[edition], tracks=tracks))
        for edition in editions:
            for track in edition["tracks"]:
                if not isinstance(track["source"], str):
                    track["source"] = track["source"].result()
                if track["source"].startswith("stock:"):
                    track["bgm_id"] = slots[Path(track["source"]).stem.removeprefix("bgmme")]
    return dict(schema=1, editions=editions)
