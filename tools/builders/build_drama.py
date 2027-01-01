"""Build or validate Drama CD and Radio with shared clocks and localized subtitles."""

from argparse import ArgumentParser
from bisect import bisect_right
from concurrent.futures import ThreadPoolExecutor
from functools import cache
from io import BytesIO
import json
import os
from pathlib import Path
import re
from shutil import copyfile
import struct
import sys
import textwrap

sys.dont_write_bytecode = True

from fontTools.ttLib import TTFont
import numpy as np
from PIL import Image, ImageDraw, ImageFont
import soundfile as sf

from audio_loudness import MBAACC_BGM_STEREO_LUFS, calibrate_to_vorbis

# --- Constants & Audio Preparation ---

ALBUMS = {
    "pyramid": ("ドラマCD 路地裏ピラミッドナイト", 10),
    "ladies": ("Drama CD -Ladies in the water-", 9),
}


def sources(root):
    for album, (folder, count) in ALBUMS.items():
        for number in range(1, count + 1):
            yield f"{album}/{number:02d}", root / folder / f"{number:02d}.mp3"

MOD = Path(__file__).resolve().parents[2]
AUTHOR = MOD / "source/drama"
CACHE = MOD / ".build/drama"
REACT = MOD / "vn_ingame/packages/react-story-opening"
FULL_WIDTH_ASCII = re.compile(r"[\uFF10-\uFF19\uFF21-\uFF3A\uFF41-\uFF5A]")
KEY = re.compile(r"[a-zA-Z0-9_-]+")
_CTRL_CHAR_RE = re.compile(r"[\x00-\x09\x0b-\x1f\ufffd]")
_NBSP_PUNCT_RE = re.compile(r" (?=[!?:;»])|(?<=«) ")
_WS_RE = re.compile(r"\s")
_ASCII_RUN_RE = re.compile(r"[ -~]+|[^ -~]")
_WORD_TOKEN_RE = re.compile(r"[A-Za-z0-9]+|.")
_ST_FACE_RE = re.compile(r"st_face(\d+)_")
_WEAK_LINE_END_WORDS = frozenset({
    "a", "an", "the", "in", "to", "of", "for", "my", "your",
    "de", "du", "des", "la", "le", "les", "un", "une", "au", "aux", "à", "en", "et", "ou",
    "el", "lo", "los", "las", "y", "o", "por", "con", "sin", "del", "al", "que",
})
_ALPHA_GT2_LUT = [0, 0, 0, *range(3, 256)]
MAX_CAPTION = 100
FONTS = Path(os.environ.get("WINDIR", "C:/Windows")) / "Fonts"

sys.path.insert(0, str(MOD / "source/patch"))
from asset_io import digest, read_json as read, read_unique_json, relative_files
from filepac import FilePac
from release_inputs import GAME as STOCK
from drama_menu import drama_catalog, drama_menu_items as base_drama_menu_items, RADIO_EPISODES, RADIO_DESCRIPTION
import drama_radio
from ui_textures import story_name
from textures import CHINESE_FACE, CHARACTERS, opening
from font_cn import BITMAPS, MISSING, BitmapFont, index as fnt_index
from latin_text import render_cell
from story import wrap_glyphs


def require(value, context):
    if not value:
        raise ValueError(f"Invalid Drama v2 data: {context}")


def drama_menu_items():
    """Return the labels and complete playback hints used in the Drama overlay."""
    labels, hints = base_drama_menu_items(drama_catalog())
    for action in hints:
        if action.rsplit("_", 1)[-1].isdigit():
            hints[action] += r"\n按暂停键打开暂停菜单，上下选择，向左从头播放。"
    return labels, hints


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    temp = path.with_suffix(path.suffix + ".tmp")
    try:
        temp.write_text(json.dumps(data, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        temp.replace(path)
    except Exception:
        temp.unlink(missing_ok=True)
        raise


def prepare_audio(root, cache):
    existing = cache / "audio.json"
    tracks = list(sources(root))
    source_hashes = {key: digest(path) for key, path in tracks}
    if existing.is_file():
        receipt = read(existing)
        if receipt.keys() == source_hashes.keys() and all(
            receipt[key]["source_sha256"] == fingerprint
            and receipt[key].get("calibration_version") == 2
            and receipt[key].get("target_lufs") == MBAACC_BGM_STEREO_LUFS
            and (cache / "audio" / (key + ".ogg")).is_file()
            and digest(cache / "audio" / (key + ".ogg")) == receipt[key]["sha256"]
            for key, fingerprint in source_hashes.items()
        ):
            return receipt

    def encode_one(item):
        key, path = item
        target = cache / "audio" / (key + ".ogg")
        target.parent.mkdir(parents=True, exist_ok=True)
        tmp = target.with_suffix(".tmp")
        samples, rate = sf.read(path, dtype="float32", always_2d=True)
        frames, channels = samples.shape
        if channels != 2:
            raise ValueError(f"{path}: expected original stereo")
        try:
            orig_lufs, actual_lufs, actual_peak = calibrate_to_vorbis(
                samples, rate, MBAACC_BGM_STEREO_LUFS, tmp, peak_limit=0.85, max_decoded_peak=0.98
            )
            tmp.replace(target)
        except Exception:
            tmp.unlink(missing_ok=True)
            raise
        print(f"{key} Ogg Vorbis: {frames} frames @ {rate} Hz ({orig_lufs:.2f} -> {actual_lufs:.2f} LUFS, pk={actual_peak:.3f})", flush=True)
        return key, {"source_sha256": source_hashes[key], "frames": frames,
                     "rate": rate, "channels": channels, "sha256": digest(target),
                     "duration_ms": (frames * 1000 + rate // 2) // rate,
                     "calibration_version": 2, "target_lufs": MBAACC_BGM_STEREO_LUFS,
                     "orig_lufs": round(orig_lufs, 2), "actual_lufs": round(actual_lufs, 2),
                     "peak": round(actual_peak, 4)}

    with ThreadPoolExecutor(max_workers=6) as pool:
        receipt = dict(pool.map(encode_one, tracks))
    write(existing, receipt)
    return receipt


# --- Validation & Overlap Analysis ---

def stage_assets(game):
    pack = FilePac(game / "0000.p")
    definitions = pack.read("bg/bglist.ini").decode("cp932").replace("\r", "")
    stages = re.findall(r"(?m)^\[Bg_(\d{3})\]\s*\nDataFile\s*=\s*(\w+)", definitions)
    return {int(number): f"bg/{name.lower()}.dat" for number, name in stages
            if f"bg/{name.lower()}.dat" in pack.entries}


def simultaneous_ranges(cues):
    # Radio cues are in playback order. Each surviving interval overlaps this cue.
    active, overlaps = [], []
    for cue in cues:
        start = cue["start_ms"]
        active = [prev for prev in active if prev["end_ms"] > start]
        for prev in active:
            pair = sorted((prev["nameplate"], cue["nameplate"]))
            overlaps.append([*pair, start, min(prev["end_ms"], cue["end_ms"])])
        active.append(cue)
    return overlap_ranges(overlaps)


def overlap_ranges(intervals):
    merged = []
    for speaker_a, speaker_b, begin, end in sorted(intervals):
        if merged and merged[-1][2:] == [speaker_a, speaker_b] and begin <= merged[-1][1]:
            merged[-1][1] = max(merged[-1][1], end)
        else:
            merged.append([begin, end, speaker_a, speaker_b])
    return sorted(merged)


def validate_track(key, item, timeline, audio, speakers, portraits, backgrounds, native_stages, font):
    require(timeline["source_sha256"] == audio["source_sha256"], key)
    duration = audio["duration_ms"]
    require(item["duration_ms"] == timeline["duration_ms"] == duration, key)
    require(timeline["scenes"] and timeline["scenes"][0]["start_ms"] == 0, key)
    require(timeline["cues"], key)
    previous = -1
    stages = []
    for scene in timeline["scenes"]:
        require(previous < scene["start_ms"] < duration and scene["background"] in backgrounds, (key, scene))
        require(all(role in speakers for role in scene.get("cast", [])), (key, scene))
        require(len(set(scene.get("cast", []))) == len(scene.get("cast", [])), (key, scene))
        if "stage" in scene:
            stage = scene["stage"]
            require(type(stage) is int and stage in native_stages, (key, scene))
            stages.append(stage)
        previous = scene["start_ms"]

    previous = -1
    bilingual = 0
    simultaneous = []
    simultaneous_dialogue = []
    active = []
    for cue in timeline["cues"]:
        begin, end = cue["start_ms"], cue["end_ms"]
        require(type(begin) is int and type(end) is int and 0 <= begin < end <= duration and begin >= previous, (key, cue))
        previous = begin
        speaker = cue.get("speaker")
        portrait = cue.get("portrait")
        if speaker not in speakers or cue.get("unresolved"):
            raise ValueError(f"{key}: unresolved speaker or text at {begin}")
        default = speakers[speaker].get("portrait", "")
        if portrait and (portrait not in portraits or portrait.partition("_")[0] != default.partition("_")[0]):
            raise ValueError(f"{key}: portrait {portrait} does not match {speaker} at {begin}")
        text = cue["zh"]
        ja = cue["ja"]
        require(bool(ja) == bool(text), (key, cue))
        require(text or portrait or default, (key, cue))
        require(text == text.strip() and not FULL_WIDTH_ASCII.search(text) and len(text) <= MAX_CAPTION, (key, cue))
        require(not _CTRL_CHAR_RE.search(text) and all(
            ch in "\n" or ord(ch) in font for ch in text
        ), (key, cue))
        bilingual += bool(ja and text)
        active = [item for item in active if item["end_ms"] > begin]
        for other in active:
            if other["speaker"] != speaker:
                overlap = (*sorted((other["speaker"], speaker)), begin, min(end, other["end_ms"]))
                simultaneous.append(overlap)
                if text and other["zh"]:
                    simultaneous_dialogue.append(overlap)
        active.append(cue)
    return {"cues": len(timeline["cues"]), "bilingual_cues": bilingual, "no_confirmed_speaker_or_text": 0,
            "scenes": len(timeline["scenes"]), "native_stages": stages,
            "simultaneous_intervals": overlap_ranges(simultaneous),
            "simultaneous_dialogue_intervals": overlap_ranges(simultaneous_dialogue)}


# --- ED Subtitle Layout & Legacy Font Rendering ---

def ed_lines(text, columns, char_width=None):
    limit = (480, 240, 180)[columns - 1] if char_width else (48, 24, 18)[columns - 1]

    def units(token):
        return sum(char_width(c) for c in token) if char_width else sum(1 if c.isascii() else 2 for c in token)

    lines = []
    for line in text.split("\n"):
        words = _WORD_TOKEN_RE.findall(line)
        for part in wrap_glyphs(words, limit, units):
            value = "".join(part).strip()
            if units(value) > limit:
                return None
            lines.append(value)
    if len(lines) > 3:
        return None
    return "\n".join(lines)


def ed_layout(cues, scenes=(), *, compact=False, char_width=None, english_limits=None, locale="eng"):
    """Assign stable slots before revealing text, testing each lane with its actual font."""
    def fit(text, columns):
        if english_limits:
            return wrap_english(text, english_limits[columns - 1], char_width, locale=locale)
        return ed_lines(text, columns, char_width)

    scene_starts = sorted(scene["start_ms"] for scene in scenes)

    def same_scene(a, b):
        return bisect_right(scene_starts, a["start_ms"]) == bisect_right(scene_starts, b["start_ms"])

    previous = {}
    i = 0
    while i < len(cues):
        end = cues[i]["end_ms"]
        j = i + 1
        while j < len(cues) and cues[j]["start_ms"] < end:
            end = max(end, cues[j]["end_ms"])
            j += 1
        group = cues[i:j]
        held = {}
        columns = 1
        for row in group:
            held = {k: v for k, v in held.items() if v["end_ms"] > row["start_ms"]}
            if any(x["name"] == row["name"] for x in held.values()):
                raise ValueError(f"Overlapping tracks for the same actor: {row}")
            slot = next(n for n in range(len(held) + 1) if n not in held)
            held[slot] = row
            columns = max(columns, slot + 1)
            row["slot"] = slot
        if columns > 3:
            raise ValueError(f"Too many concurrent speakers: {group}")
        # When another voice joins the next line, keep the returning
        # speaker on their current side and put the new voice opposite.
        lead = group[0]
        returning = previous.get(lead["name"])
        if (columns > 1 and returning and returning["columns"] == columns and returning["slot"]
                and same_scene(returning, lead)):
            swap = {0: returning["slot"], returning["slot"]: 0}
            for row in group:
                row["slot"] = swap.get(row["slot"], row["slot"])
        for row in group:
            # A solo follow-up can keep both its caption and its portrait in
            # the previous lane. A new scene or an overlong line resets it.
            last = previous.get(row["name"])
            if (columns == 1 and last and last["slot"] and row["zh"] and last["portrait"]
                    and same_scene(last, row)):
                narrow = fit(row["zh"], last["columns"])
                if narrow is not None:
                    row.update(slot=last["slot"], columns=last["columns"], zh=narrow)
                    continue
            row["columns"] = columns
            lines = fit(row["zh"], columns)
            if lines is None and compact and columns == 3:
                wfn = char_width or width
                parts = [part for line in row["zh"].split("\n")
                         for part in wrap_glyphs(list(line), 180, lambda ch: min(18, wfn(ch)))]
                if len(parts) <= 3:
                    lines = "\n".join("".join(part) for part in parts)
                    row["compact"] = True
            if lines is None:
                raise ValueError(f"ED page overflow: {row}")
            row["zh"] = lines
        previous = {row["name"]: row for row in group if row["end_ms"] == end}
        previous[group[-1]["name"]] = group[-1]
        i = j


def ed_tile(tile, ch):
    """Rasterize in isolation at the final XM width, before texture packing."""
    if ch in "。，、！？）》」”":
        # Keep the circular stop and comma tail intact at native resolution.
        return tile[:, :12]
    if ch in "（《「“":
        return tile[:, -12:]
    if ch in "…—·":
        # The source font centers the advance box, not the visible ink.
        rows = np.flatnonzero((tile >= 51).any(axis=1))
        shift = (23 - int(rows[0]) - int(rows[-1])) // 2
        tile = np.roll(tile, shift, axis=0)
        if ch == "—":
            tile = np.repeat(tile[:, 12:13], 20, axis=1)
            return tile
    width = 10 if ch.isascii() else 20
    ink = Image.fromarray(tile[:, :width * 6 // 5].copy())
    return np.asarray(ink.resize((width, 24), Image.Resampling.LANCZOS))


def ed_font(output, pack, letters):
    """Same 4-bit glyph rasterizer and Latin half cells as localized font.fnt."""
    font = BitmapFont(pack.read("font.fnt"))
    require((font.width, font.height, font.group) == (24, 24, 2), "ending bitmap format")
    face, y = font.render_face(CHINESE_FACE)
    top, bottom = face.getbbox("国")[1::2]
    letters = "".join(sorted(letters - {"\n", " "}))
    alpha = np.zeros(((len(letters) + 31) // 32 * 24, 32 * 20), np.uint8)
    for i, ch in enumerate(letters):
        raw = (render_cell(ch, font, face, y + top, bottom - top) if ch.isascii()
               else font.render(ch, face, ref_y=y))
        pixels = np.frombuffer(raw, dtype=np.uint8)
        tile = np.column_stack((pixels >> 4, pixels & 15)).reshape(24, 24) * 17
        if not tile.any() or ord(ch) > 0xffff:
            raise ValueError(f"Missing ED character {ch!r}")
        display = ed_tile(tile, ch)
        x0, y0 = i % 32 * 20, i // 32 * 24
        alpha[y0:y0+24, x0:x0+display.shape[1]] = display
    sheet = Image.new("RGBA", (alpha.shape[1], alpha.shape[0]), "white")
    sheet.putalpha(Image.fromarray(alpha))
    sheet.save(output / "ui/ed_font.png")
    write(output / "ui/ed_font.json", letters)


# --- Legacy Drama Package Build & Verification ---

def build(author, game, output, audio, source=None):
    source = source or Path(os.environ.get("MBAACC_SOURCE_DIR", "."))
    output.mkdir(parents=True, exist_ok=True)
    spec = read(author / "library.json")
    stock = FilePac(game / "0007.p")
    native_stages = stage_assets(game)
    portraits, backgrounds = spec["portraits"], spec["backgrounds"]
    speakers = spec["speakers"]
    localized_path = MOD / read(MOD / "coverage.json")["pack_directory"]
    localized = FilePac(localized_path / "0007.p")
    text_pack = FilePac(game / "0004.p")
    select = text_pack.read("charaselect.txt").decode("cp932")
    native_ids = {name.lower(): int(number) for number, name in
                  re.findall(r"\[CharaNo_(\d{3})\]\s*Name\s*=\s*(\w+)", select)}
    for pose, asset in portraits.items():
        cid = int(_ST_FACE_RE.search(asset)[1])
        if native_ids[pose.partition("_")[0]] != cid:
            raise ValueError(f"{pose}: {asset} belongs to a different MBAACC character")
    nameplates, custom = {}, {}
    for role, speaker in speakers.items():
        portrait = speaker.get("portrait")
        if portrait:
            cid = _ST_FACE_RE.search(portraits[portrait])[1]
            asset = f"story/st_name/jpn/st_name00_{cid}.dds"
            if asset in localized.entries and CHARACTERS[int(cid)] == speaker["name"]:
                nameplates[role] = asset
                continue
        custom[role] = speaker["name"]
    letters = set()
    library = {"version": 2, "speakers": speakers, "albums": []}
    font_path = FONTS / "msyh.ttc"
    with TTFont(font_path, fontNumber=0) as font:
        glyphs = set(font.getBestCmap())
    for mappings in (portraits, backgrounds, speakers):
        require(all(KEY.fullmatch(key) for key in mappings), "invalid resource key")
    for speaker in speakers.values():
        require(not speaker.get("portrait") or speaker["portrait"] in portraits, speaker)
        require(all(ord(ch) in glyphs for ch in speaker["name"]), speaker)

    report = {}
    chapters = output / "chapters"
    for album in spec["albums"]:
        album_id = album["id"]
        require(album["cover"] in backgrounds, album_id)
        require(len(album["chapters"]) == ALBUMS[album_id][1], album_id)
        entry = {**album, "chapters": []}
        for index, item in enumerate(album["chapters"], 1):
            track = f"{index:02d}"
            key = f"{album_id}/{track}"
            timeline = read(author / "transcripts" / (key + ".json"))
            item = {**item, "id": track, "duration_ms": audio[key]["duration_ms"]}
            report[key] = validate_track(key, item, timeline, audio[key], speakers, portraits,
                                         backgrounds, native_stages, glyphs)
            entry["chapters"].append(item)
            cues = []
            for cue in timeline["cues"]:
                speaker = cue["speaker"]
                role = speakers[speaker]
                cues.append({
                    "start_ms": cue["start_ms"], "end_ms": cue["end_ms"],
                    "name": role["name"], "portrait": cue.get("portrait") or role.get("portrait", ""),
                    "nameplate": speaker, "zh": cue["zh"],
                })
            ed_layout(cues, timeline["scenes"])
            for row in cues:
                letters.update(row["zh"])
            write(chapters / (key + ".json"), {
                "duration_ms": item["duration_ms"], "scenes": timeline["scenes"], "cues": cues,
            })
            copyfile(CACHE / "audio" / (key + ".ogg"), chapters / (key + ".ogg"))
        library["albums"].append(entry)
    require(sorted(item["id"] for item in library["albums"]) == sorted(ALBUMS), "album inventory")

    # Videos are direct picks below the two albums. Their MP4 picture,
    # host Vorbis audio and timed captions all use the recording's PTS.
    videos, video_audio = drama_radio.prepare(source, CACHE / "radio-cache", RADIO_EPISODES)
    audio = {**audio, **video_audio}
    library["videos"] = []
    for title, (key, path) in zip(RADIO_EPISODES, videos.items()):
        timeline = drama_radio.compile_episode(author / (key + ".json"), speakers,
                                               audio[key]["duration_ms"], ed_layout)
        text = read(author / (key + ".comments.json"))
        # This exact recording has 36 s of silent black after the last comment.
        if text.get("source_sha256") == audio[key]["source_sha256"] and "play_until_ms" in text:
            stop = text["play_until_ms"]
            require(timeline["cues"][-1]["end_ms"] <= stop <= timeline["duration_ms"], key)
            audio[key]["play_until_ms"] = timeline["duration_ms"] = stop
        moving = text["comments"]
        notes = [*moving]
        if "sign" in text:
            notes.append({**text["sign"], "fixed": True})
        timeline["comments"] = []
        for note in sorted(notes, key=lambda n: n["start_ms"]):
            require(note["ja"] and note["text"] and not FULL_WIDTH_ASCII.search(note["text"]), (key, note))
            require(0 <= note["start_ms"] < note["end_ms"] <= timeline["duration_ms"], (key, note))
            require(0 <= note["y"] <= 270 and sum(10 if c.isascii() else 20 for c in note["text"]) <= 1018, (key, note))
            letters.update(note["text"])
            timeline["comments"].append({k:v for k,v in note.items() if k != "ja"})
        for cue in timeline["cues"]:
            letters.update(cue["zh"])
        cues = timeline["cues"]
        overlaps = simultaneous_ranges(cues)
        report[key] = dict(cues=len(cues), bilingual_cues=len(cues), scenes=1, native_stages=[],
                           simultaneous_intervals=overlaps, simultaneous_dialogue_intervals=overlaps,
                           no_confirmed_speaker_or_text=0, comments=len(moving), signs=len(notes)-len(moving))
        write(chapters / (key+".json"), timeline)
        copyfile(path, chapters / (key+".mp4"))
        copyfile(CACHE / "radio-cache" / (key+".ogg"), chapters / (key+".ogg"))
        library["videos"].append(dict(id=key, title=title, duration_ms=timeline["duration_ms"]))

    with stock.batch_reader() as get:
        for key, src in portraits.items():
            path = output / "portraits" / (key + ".png")
            path.parent.mkdir(exist_ok=True)
            with Image.open(BytesIO(get(src))) as image:
                rgba = image.convert("RGBA")
                bounds = rgba.getchannel("A").getbbox()
                if not bounds:
                    raise ValueError(f"{src}: missing original portrait art")
                rgba.save(path)
        frame = output / "ui/st_win00.png"
        frame.parent.mkdir(exist_ok=True)
        with Image.open(BytesIO(get("story/window/st_win00.dds"))) as image:
            image.convert("RGBA").save(frame)
        # The ED page marker is the same three frames as the native XM text renderer.
        with Image.open(BytesIO(get("story/window/window01.dds"))) as image:
            image.convert("RGBA").crop((440, 488, 512, 512)).save(output / "ui/ed_cursor.png")
        ed_font(output, FilePac(localized_path / "0004.p"), letters)
        template = get("story/st_name/jpn/st_name00_25.dds")
    with localized.batch_reader() as get:
        for role in speakers:
            path = output / "nameplates" / (role + ".png")
            path.parent.mkdir(exist_ok=True)
            raw = (get(nameplates[role]) if role in nameplates else story_name(template, custom[role]))
            with Image.open(BytesIO(raw)) as image:
                rgba = image.convert("RGBA")
                require(image.size == (128, 32) and rgba.getchannel("A").getbbox(), role)
                rgba.save(path)
    for key, src in backgrounds.items():
        path = output / "backgrounds" / (key + ".png")
        path.parent.mkdir(exist_ok=True)
        copyfile(REACT / src, path)
        with Image.open(path) as image:
            image.verify()
    _, hints = drama_menu_items()
    menu = read(MOD / "source/data/menu_zh.json")["gamemenuinfo.ini"]
    hints.update({key: menu[key] for key in ("MENU_DRAMA", "MENU_STORY", "VISUAL_NOVEL", "HEROINE12")})
    fields = set(hints)
    for language in ("jpn", "eng"):
        relative = Path("information") / language / "gamemenuinfo.ini"
        base = MOD / "extra/boss_rush" / relative
        text = (base.read_bytes() if base.is_file() else
                text_pack.read(relative.as_posix())).decode("gbk")
        lines = [line for line in text.splitlines() if line.partition("=")[0].strip() not in fields]
        lines.extend(f"{key} = {value}" for key, value in hints.items())
        target = output / relative
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(("\r\n".join(lines) + "\r\n").encode("gbk"))
    write(output / "library.json", library)
    used_stages = {stage for item in report.values() for stage in item["native_stages"]}
    paths = ["library.json", "ui/st_win00.png", "ui/ed_cursor.png", "ui/ed_font.png", "ui/ed_font.json", "information/jpn/gamemenuinfo.ini",
             "information/eng/gamemenuinfo.ini"]
    paths.extend(f"chapters/{key}.mp4" for key in videos)
    paths.extend(f"chapters/{key}.{ext}" for key in report for ext in ("json", "ogg"))
    for folder, items in (("portraits", portraits), ("nameplates", speakers), ("backgrounds", backgrounds)):
        paths.extend(f"{folder}/{key}.png" for key in items)
    write(output / "manifest.json", {
        "files": {name: digest(output / name) for name in sorted(paths)},
        "audio": audio, "tracks": report,
        "art_sources": {"portraits": portraits, "nameplates": nameplates, "extra_nameplates": custom,
                        "frame": "0007.p/story/window/st_win00.dds", "backgrounds": backgrounds,
                        "native_stages": {stage: f"0000.p/{native_stages[stage]}" for stage in sorted(used_stages)}},
    })


def verify(package):
    manifest = read(package / "manifest.json")
    for key, value in manifest["files"].items():
        require(digest(package / key) == value, key)
    catalog = read(package / "ui/ed_font.json")
    letters = set(catalog)
    with Image.open(package / "ui/ed_font.png") as image:
        require(len(catalog) == len(letters), "glyph count")
        require(image.size == (32 * 20, (len(catalog) + 31) // 32 * 24), "glyph sheet dimensions")
        alpha = np.asarray(image.getchannel("A"))
        for i, ch in enumerate(catalog):
            x, y = i % 32 * 20, i // 32 * 24
            cell = alpha[y:y+24, x:x+20]
            require(cell.any(), ch)
            if ch in "。，、！？）》」”（《「“":
                require(not cell[:, 12:].any(), ch)
    tracks = manifest["tracks"]
    require(tracks.keys() == manifest["audio"].keys(), "mismatched chapter list")
    allowed_cue_chars = letters | {"\n", " "}
    allowed_comment_chars = letters | {" "}
    bilingual_total = overlap_total = dialogue_overlap_total = stage_total = unresolved_total = 0
    for key, entry in tracks.items():
        bilingual_total += entry["bilingual_cues"]
        overlap_total += len(entry["simultaneous_intervals"])
        dialogue_overlap_total += len(entry["simultaneous_dialogue_intervals"])
        stage_total += len(entry["native_stages"])
        unresolved_total += entry["no_confirmed_speaker_or_text"]
        chapter = read(package / "chapters" / (key + ".json"))
        require(chapter["duration_ms"] == manifest["audio"][key].get("play_until_ms", manifest["audio"][key]["duration_ms"]), key)
        require(len(chapter["cues"]) == entry["cues"] and len(chapter["scenes"]) == entry["scenes"], key)
        for cue in chapter["cues"]:
            require(cue["nameplate"] and 0 <= cue["slot"] < cue["columns"] <= 3, (key, cue))
            require(set(cue["zh"]) <= allowed_cue_chars, cue)
            for field in ("portrait", "nameplate"):
                if cue[field]:
                    require(f"{field}s/{cue[field]}.png" in manifest["files"], (key, cue))
        if key.startswith("radio/"):
            require(manifest["files"][f"chapters/{key}.mp4"] == manifest["audio"][key]["source_sha256"], key)
            require(all(set(note["text"]) <= allowed_comment_chars for note in chapter["comments"]), key)
            require(len(chapter["comments"]) == entry["comments"] + entry["signs"], key)
            require(all(not cue["portrait"] for cue in chapter["cues"]), key)
            continue
        require(all(f"backgrounds/{scene['background']}.png" in manifest["files"] for scene in chapter["scenes"]), key)
    peak = 0.0
    for key, info in manifest["audio"].items():
        path = package / "chapters" / (key + ".ogg")
        require(manifest["files"][f"chapters/{key}.ogg"] == info["sha256"], key)
        count, power, track_peak = 0, 0.0, 0.0
        with sf.SoundFile(path) as audio:
            require((audio.samplerate, audio.channels, audio.format, audio.subtype) == (
                info["rate"], info["channels"], "OGG", "VORBIS"), key)
            for block in audio.blocks(65536, dtype="float32", always_2d=True):
                count += len(block)
                power += float(np.square(block).sum(dtype="float64"))
                track_peak = max(track_peak, float(np.abs(block).max()))
        require(count > 0 and count == info["frames"] and power / (count * info["channels"]) > 1e-8 and track_peak < 1, key)
        peak = max(peak, track_peak)
    print(f"{len(tracks)} tracks, {bilingual_total} bilingual cues, "
          f"{overlap_total} attributed overlaps "
          f"({dialogue_overlap_total} with two captions)")
    print(f"{stage_total} scenes use original native stages")
    print(f"{unresolved_total} cues with unresolved attribution/text")
    print(f"All Vorbis frames decoded, highest sample peak {peak:.3f}")


# --- V2 Multilingual Fonts, Wrapping & Compilation ---

V2_ROOT = MOD / ".build/work/drama_v2"
RADIO_CACHE = V2_ROOT.parent / "drama_radio"
LEGACY = MOD / "extra/drama"
ART = V2_ROOT.parent / "i18n_5lang_art/drama"
ART_PACE = {"kor": "normal", "rus": "fast", "fra": "fast", "spa": "fast"}
# Cue key, catalog suffix, ED face.
LOCALES = {
    "jpn": ("ja", "_jp", "YuGothB.ttc"),
    "eng": ("en", "_en", "segoeuib.ttf"),
    "zh": ("zh", "", "msyh.ttc"),
    "kor": ("kor", "", None),
    "rus": ("rus", "", None),
    "fra": ("fra", "", None),
    "spa": ("spa", "", None),
}
UI = {
    "jpn": dict(pause="一時停止", resume="続ける", return_title="メインメニューへ戻る",
                confirm_return="メインメニューに戻りますか？", yes="はい", no="いいえ",
                chapter="第{}話", radio="ろじうらじお", menu="ドラマCD・ラジオ",
                select="ドラマCDの各話やラジオの映像を字幕付きで再生します。",
                playback="ポーズで一時停止・メニューへ。上下で選択、左で最初から再生。"),
    "eng": dict(pause="PAUSE", resume="Resume", return_title="Return to Main Menu",
                confirm_return="Return to Main Menu?", yes="Yes", no="No",
                chapter="Chapter {}", radio="Back Alley Alliance Radio", menu="Drama CD & Radio",
                select="Choose a drama CD chapter or radio video with English subtitles.",
                playback="Pause to open the menu. Up/Down to switch, Left to replay."),
    "zh": dict(pause="暂停", resume="继续", return_title="返回主菜单",
               confirm_return="确定返回主菜单？", yes="是", no="否",
               chapter="第{}节", radio="小巷子广播", menu="广播剧与小巷子广播",
               select="选择广播剧章节或《小巷子广播》录像，欣赏附有中文字幕的原声演出。",
               playback="按暂停键打开暂停菜单，上下选择，向左从头播放。"),
}
EN_DISC_HINT = "Choose a drama CD chapter with English subtitles."
EN_RADIO_HINT = "Choose a radio episode with English subtitles."
JP_DISC_HINT = "ドラマCDの各話を字幕付きで再生します。"
JP_RADIO_HINT = "ラジオの映像を字幕付きで再生します。"
COMPACT = "。，、！？）》」”（《「“"
_COMPACT_SET = frozenset(COMPACT)


def width(ch):
    return 10 if ch.isascii() else 12 if ch in _COMPACT_SET else 20


STOCK_ENG_SCALE = 0.85
JP_HALF_KATA = {"ﾌ": "フ", "ﾞ": "゛", "ﾜ": "ワ", "ｯ": "ッ"}
JP_LEFT_COMPACT = set("。，、）》」")
JP_RIGHT_COMPACT = set("（《「")
JP_CENTER_COMPACT = set("！？“")


def stock_ed_fonts(game):
    """Extract native 0004.p/fontl.fnt (JP) and 0004.p/fontl_eng.fnt 0xF040 proportional bank (EN)."""
    pack = FilePac(game / "0004.p")
    with pack.batch_reader() as get:
        jp_font = BitmapFont(get("fontl.fnt"))
        raw_en = get("fontl_eng.fnt")
    cnt, fw, fh, grp, _ = struct.unpack_from("<3H2B", raw_en, 0)
    stride = (fw // grp) * fh
    bm_end = 8 + 0xFDFE + cnt * stride
    en_font = BitmapFont(raw_en[:bm_end])
    wt_off = bm_end + struct.unpack_from("<I", raw_en, bm_end + 0x14)[0]

    def decode_4bit(font, code_bytes):
        g = font.table[fnt_index(code_bytes)]
        require(g != MISSING, f"Missing stock glyph {code_bytes.hex()}")
        off = BITMAPS + g * font.stride
        raw = np.frombuffer(font.raw[off:off + font.stride], dtype=np.uint8)
        return np.column_stack((raw >> 4, raw & 15)).reshape(font.height, font.width) * 17

    # Native MBAACC 0xF040..0xF09E proportional English bank (remapped by MBAA.exe 0x50d520).
    en_widths = {}
    en_tiles = {}
    for code in range(0x20, 0x7F):
        ch = chr(code)
        f0 = 0xF040 + (code - 0x20)
        raw_w = raw_en[wt_off + ((f0 + 0x7F00) & 0xFFFF)]
        dw = max(1, int(round(raw_w * STOCK_ENG_SCALE)))
        require(1 <= dw <= 20, (ch, raw_w, dw))
        en_widths[ch] = dw
        if ch != " ":
            px = decode_4bit(en_font, struct.pack(">H", f0))
            crop = Image.fromarray(px[:, :min(24, max(1, raw_w))].copy(), mode="L")
            tile = np.asarray(crop.resize((dw, 24), Image.Resampling.BILINEAR))
            require(tile.any(), f"Blank stock EN glyph {ch!r}")
            en_tiles[ch] = tile

    @cache
    def jp_glyph(ch):
        if ch == " ":
            return en_widths[" "], None
        if 0x20 < ord(ch) <= 0x7E:
            # Render ASCII from stock fontl.fnt's fullwidth bank so digits and
            # Latin match Japanese kanji/kana stroke weight identically.
            px = decode_4bit(jp_font, chr(ord(ch) + 0xFEE0).encode("cp932"))
            scaled = np.asarray(Image.fromarray(px, mode="L").resize((18, 24), Image.Resampling.LANCZOS))
            cols = np.flatnonzero((scaled >= 20).any(axis=0))
            require(len(cols) > 0, f"Blank stock JP ASCII glyph {ch!r}")
            l, r = int(cols[0]), int(cols[-1]) + 1
            w = min(20, (r - l) + 1)
            tile = np.zeros((24, w), dtype=np.uint8)
            src_w = min(w, r - l)
            tile[:, :src_w] = scaled[:, l:l + src_w]
            return w, tile
        if ch in JP_HALF_KATA:
            px = decode_4bit(jp_font, JP_HALF_KATA[ch].encode("cp932"))
            tile = np.asarray(Image.fromarray(px, mode="L").resize((10, 24), Image.Resampling.LANCZOS))
            return 10, tile
        mapped = "―" if ch == "—" else ch
        px = decode_4bit(jp_font, mapped.encode("cp932"))
        px.setflags(write=False)
        if ch in JP_LEFT_COMPACT:
            return 12, px[:, :12]
        if ch in JP_RIGHT_COMPACT:
            return 12, px[:, 12:]
        if ch in JP_CENTER_COMPACT:
            cols = np.flatnonzero(px.any(axis=0))
            mid = (int(cols[0]) + int(cols[-1]) + 1) // 2
            x0 = max(0, min(12, mid - 6))
            return 12, px[:, x0:x0 + 12]
        if ch == "”":
            return 12, np.asarray(Image.fromarray(px[:, 6:19], mode="L").resize((12, 24), Image.Resampling.LANCZOS))
        tile = np.asarray(Image.fromarray(px, mode="L").resize((20, 24), Image.Resampling.LANCZOS))
        return 20, tile

    return en_widths, en_tiles, jp_glyph


EN_NAMES = re.compile(
    r"\b(?:Dead Apostles?|True Ancestors?|Back Alley|Burial Agency|Atlas (?:Academy|Institute)|"
    r"Dust of Osiris|Seventh Holy Scripture|Mystic Eyes|Reality Marbles?|Great Cats (?:Village|Room)|"
    r"Amber Ground|Doctor Amber|Melty Blood)\b", re.IGNORECASE)
FR_ES_NAMES = re.compile(
    r"\b(?:Tohno (?:Akiha|Shiki|SHIKI)|Yumizuka Satsuki|Arima Miyako|Nanaya Shiki|Aozaki Aoko|"
    r"Kishima Kouma|Ryougi Shiki|Dr Ambre|Dra\. Ámbar|Melty Blood|"
    r"Apôtres? Morts?|Apóstoles? Muertos?|Vrais? Ancêtres?|Ancestros? Verdaderos?|"
    r"Yeux Mystiques|Ojos Místicos|Poussière d'Osiris|Polvo de Osiris|"
    r"Institut Atlas|Instituto Atlas|Agence d'Inhumation|Agencia de Sepultura)\b", re.IGNORECASE)
FR_ES_HONORIFIC = re.compile(
    r"(?<!\w)(?:M\.|Mme|Mlle|Dr|Dra\.|Sr\.|Sra\.|Srta\.|n°|n\.°|N°|N\.°) \S+", re.IGNORECASE)


def wrap_english(original, limit, char_width, *, locale="eng"):
    # Preserve names as single tokens. Prefer fewer lines, then minimize squared slack.
    # Break only at whitespace. A narrow lane can split a multiword
    # proper name when necessary, but never a contraction or compound.
    original = " ".join(original.split())
    original = _NBSP_PUNCT_RE.sub("\xa0", original)
    def protect(m):
        return m[0].replace(" ", "\xa0") if sum(map(char_width, m[0])) <= limit else m[0]
    if locale in ("fra", "spa"):
        original = FR_ES_NAMES.sub(protect, original)
        original = FR_ES_HONORIFIC.sub(protect, original)
    words = EN_NAMES.sub(protect, original).split(" ")
    words = [word.replace("\xa0", " ") for word in words]
    widths = [sum(map(char_width, word)) for word in words]
    space = char_width(" ")
    best = {0: (0, [])}
    for _ in range(3):
        following = {}
        for start, (cost, lines) in best.items():
            used = 0
            for end in range(start + 1, len(words) + 1):
                used += widths[end - 1] + (space if end > start + 1 else 0)
                slack = limit - used
                if slack < 0:
                    break
                score = cost + slack ** 2
                if end < len(words):
                    last_word = words[end - 1]
                    if last_word.lower() in _WEAK_LINE_END_WORDS:
                        score += limit ** 2 // 12
                    if last_word.endswith((".", "!", "?", ",")):
                        score -= limit ** 2 // 40
                elif start and end == start + 1:
                    score += limit ** 2
                if end not in following or score < following[end][0]:
                    following[end] = score, lines + [" ".join(words[start:end])]
        if len(words) in following:
            return "\n".join(following[len(words)][1])
        best = following
    return None


def layout_v2(rows, scenes=(), *, locale="zh", char_width=None, video=False):
    wfn = char_width or width
    for row in rows:
        row["original"] = row["zh"]
    # Match captionX in drama_player.h. Leave room for a 24 px cursor
    # and at least 6 px between it and the next lane (or canvas edge).
    require(locale in LOCALES, locale)
    latin_pace = locale in ("eng", "rus", "fra", "spa")
    limits = ((764, 364) if video else (568, 280, 180)) if latin_pace else ((480, 240, 180) if locale == "kor" else None)
    ed_layout(rows, scenes, compact=not limits, char_width=wfn if locale != "zh" else None,
              english_limits=limits, locale=locale)
    for row in rows:
        text = row.pop("zh")  # legacy layout's internal display slot
        # Prefer complete words over the legacy punctuation-first breaks.
        original = row.pop("original")
        limit_px = (limits or (480, 240, 180))[row["columns"] - 1]
        compact = row.get("compact", False)
        if not limits and original.isascii() and "\n" not in original:
            wrapped = textwrap.wrap(original, (48, 24, 18)[row["columns"] - 1],
                                    break_long_words=False, break_on_hyphens=False)
            if len(wrapped) <= 3 and all(
                sum((min(18, wfn(c)) if compact else wfn(c)) for c in s) <= limit_px
                for s in wrapped
            ):
                text = "\n".join(wrapped)
        if limits:
            require(text.split() == original.split() and text.count("\n") < 3, row)
        require(_WS_RE.sub("", text) == _WS_RE.sub("", original), row)
        for line in text.split("\n"):
            line_px = sum((min(18, wfn(c)) if compact else wfn(c)) for c in line)
            require(line_px <= limit_px, (locale, line_px, limit_px, row))
        row["text"] = text
        require(len(text) <= MAX_CAPTION and row["columns"] <= 3, row)
        start_tick = row["start_ms"] * 60 // 1000
        end_tick = (row["end_ms"] - 1) * 60 // 1000 + 1
        if latin_pace:
            # Smooth 1-character-at-a-time proportional reveal (2 chars / 3 frames, max 1 char/frame).
            steps = (end_tick * 2) // 3 - (start_tick * 2) // 3
            require(len(text) <= steps, f"Insufficient {locale} reveal time ({len(text)} > {steps}): {row}")
        elif locale in ("jpn", "kor"):
            # Native MBAA.exe 1-character per 3-frame reveal (no 2-char ASCII batch jumps).
            steps = end_tick // 3 - start_tick // 3
            require(len(text) <= steps, f"Insufficient {locale} reveal time ({len(text)} > {steps}): {row}")
        else:
            # Preserve the native 3-tick XM phase for Chinese (and legacy mixed ASCII).
            ticks = end_tick // 3 - start_tick // 3
            lengths = [len(run) for run in _ASCII_RUN_RE.findall(text)]
            for batch in (2, 3):
                cells = sum((n + batch - 1) // batch for n in lengths)
                if cells <= ticks:
                    if batch > 2:
                        row["ascii_batch"] = batch
                    break
            else:
                raise ValueError(f"Insufficient reveal time: {row}")


def localized_art(locales):
    require(locales and set(locales) <= LOCALES.keys() and len(set(locales)) == len(locales), locales)
    requested = ART_PACE.keys() & set(locales)
    if not requested:
        return {}
    manifest = read(ART / "manifest.json")
    require(manifest["version"] == 1, "Drama art manifest version")
    result = {}
    for locale in requested:
        info = manifest["languages"][locale]
        status = info["translations"]
        require(status["complete"] and not status["issues"] and not status["missing"],
                f"Incomplete {locale} art. Run python -B tools/builders/i18n_art/art_drama_5lang.py")
        prefix = f"{locale}/drama/"
        files = {k.removeprefix(prefix): v for k, v in manifest["files"].items() if k.startswith(prefix)}
        plates = info["nameplates"]
        require(len(plates) == 12 and files.keys() == {
            "ui/ed_font.png", "ui/ed_font.json", *(f"nameplates/{role}.png" for role in plates)
        }, (locale, "art inventory"))
        path = ART / prefix / "ui/ed_font.json"
        require(digest(path) == files["ui/ed_font.json"], path)
        font = read(path)
        letters = font["glyphs"]
        require(font["pace"] == ART_PACE[locale] and len(set(letters)) == len(letters) == len(font["widths"])
                and len(letters) == info["atlas"]["glyphs"] and all(
                    type(w) is int and 1 <= w <= 20 for w in [*font["widths"], font["space"]]),
                (locale, "ED advances"))
        result[locale] = dict(files=files, font=font, plates=plates, sources=status["files"])
    return result


def ordered_comments(notes):
    comments = list(notes["comments"])
    if "sign" in notes:
        # Keep the fixed caption just below the board, clear of Sion.
        comments.append(dict(notes["sign"], fixed=True, y=260))
    return sorted(comments, key=lambda note: note["start_ms"])


def attach_translation(locale, spec, tracks, art):
    """Bind only translated text to the validated master clocks, including the fixed radio sign."""
    root = MOD / "source/content" / locale / "drama"
    hashes = {}

    def source(relative):
        path = root / relative
        data = read_unique_json(path, encoding="utf-8-sig", hashes=hashes)
        require(hashes[path] == art["sources"].get(relative),
                f"Stale {locale} art for {relative}. Run python -B tools/builders/i18n_art/art_drama_5lang.py")
        if isinstance(data, dict):
            require(data.get("locale", locale) == locale, path)
        return data

    catalog = source("library.json")
    require(catalog["locale"] == locale and catalog["speakers"].keys() == spec["speakers"].keys()
            == art["plates"].keys(), (locale, "speakers"))
    for role, row in catalog["speakers"].items():
        require(row["name"] and row["name"] == art["plates"][role]["name"], (locale, role))
    require(all(catalog["ui"][key] for key in (*UI["eng"], "disc_hint", "radio_hint")), (locale, "player UI"))
    for section in ("albums", "videos"):
        require([x["id"] for x in catalog[section]] == [x["id"] for x in spec[section]], (locale, section))
    for album in catalog["albums"]:
        expected = [f"{i+1:02}" for i in range(ALBUMS[album["id"]][1])]
        require([c["id"] for c in album["chapters"]] == expected, (locale, album["id"]))

    def bind(master, translated, keys, name):
        require(len(master) == len(translated), (locale, name, "row count"))
        for i, (row, local) in enumerate(zip(master, translated, strict=True)):
            require(all(row[k] == local[k] for k in keys), (locale, name, i, "clock or speaker"))
            row[locale] = local[locale]

    for key, track in tracks.items():
        radio = key in drama_radio.RECORDINGS
        path = ("" if radio else "transcripts/") + key + ".json"
        document = source(path)
        if isinstance(document, dict):
            require(document.get("id", key) == key, (locale, path))
            document = document["cues"]
        bind(track["cues"], document, ("start_ms", "end_ms", "speaker"), path)
        if radio:
            path = key + ".comments.json"
            comments = ordered_comments(source(path))
            bind(track["comments"], comments, ("start_ms", "end_ms", "y"), path)
    require(len(hashes) == len(art["sources"]) == 24, (locale, "translation inventory"))
    return catalog


def compile_v2(author, game, stock_fonts=None, locales=LOCALES, art=None):
    if art is None:
        art = localized_art(locales)
    spec = read(author / "library.json")
    speakers = spec["speakers"]
    native = stage_assets(game)
    legacy_audio = read(LEGACY / "manifest.json")["audio"]
    radio = read(RADIO_CACHE / "radio.json")
    audio, tracks = {}, {}
    for group in (speakers, spec["portraits"], spec["backgrounds"]):
        require(all(KEY.fullmatch(k) for k in group), group)
    require([a["id"] for a in spec["albums"]] == list(ALBUMS), "album order")
    for album in spec["albums"]:
        aid = album["id"]
        require(len(album["chapters"]) == ALBUMS[aid][1] and album["cover"] in spec["backgrounds"], aid)
        for i in range(1, len(album["chapters"]) + 1):
            key = f"{aid}/{i:02}"
            data = read(author / "transcripts" / (key + ".json"))
            meta = audio[key] = legacy_audio[key]
            validate_track(key, meta, data, meta, speakers, spec["portraits"], spec["backgrounds"],
                           native, range(65536))
            tracks[key] = data
    require([v["id"] for v in spec["videos"]] == list(drama_radio.RECORDINGS), "video order")
    for i, (key, (_, sha)) in enumerate(drama_radio.RECORDINGS.items()):
        notes = read(author / (key + ".comments.json"))
        meta = audio[key] = radio[key]
        require(meta["source_sha256"] == notes["source_sha256"] == sha and
                meta["calibration_version"] == drama_radio.VERSION and meta["gap_samples"] == 0 and
                (meta["video_frames"], meta["fps"]) == ((22800, 24300)[i], 30), key)
        stop = notes.get("play_until_ms", meta["duration_ms"])
        require(stop == (meta["duration_ms"], 774410)[i], key)
        if "play_until_ms" in notes:
            meta["play_until_ms"] = stop
        comments = ordered_comments(notes)
        require(len(comments) == (10, 26)[i] and ("sign" in notes) == (i == 0), key)
        tracks[key] = dict(duration_ms=stop, scenes=[dict(start_ms=0, background="video")],
                           cues=read(author / (key + ".json")), comments=comments)
    common, localized = {}, {}
    for key, data in tracks.items():
        video = key in radio
        cues = []
        for row in data["cues"]:
            role = row["speaker"]
            pose = "" if video else row.get("portrait") or speakers[role].get("portrait", "")
            require(not pose or pose in spec["portraits"], pose)
            require(0 <= row["start_ms"] < row["end_ms"] <= data["duration_ms"] and
                    (not cues or cues[-1]["start_ms"] <= row["start_ms"]), (key, row))
            cues.append(dict(start_ms=row["start_ms"], end_ms=row["end_ms"], nameplate=role, portrait=pose))
        clock = common[key] = dict(id=key, duration_ms=data["duration_ms"], scenes=data["scenes"], cues=cues)
        if video:
            clock["comments"] = []
            for note in data["comments"]:
                require(0 <= note["start_ms"] < note["end_ms"] <= clock["duration_ms"] and
                        0 <= note["y"] <= 270, note)
                clock["comments"].append({k: note[k] for k in ("start_ms", "end_ms", "y", "fixed") if k in note})
    if {"jpn", "eng"}.intersection(locales):
        en_widths, _, jp_glyph = stock_fonts or stock_ed_fonts(game)

    def locale_width(locale):
        if locale in art:
            font = art[locale]["font"]
            advances = dict(zip(font["glyphs"], font["widths"], strict=True))
            advances[" "] = font["space"]
            return advances.__getitem__
        if locale == "eng":
            return en_widths.__getitem__
        if locale == "jpn":
            return lambda ch: jp_glyph(ch)[0]
        return width

    expected_menu_keys = set(base_drama_menu_items(spec["albums"])[0])
    for locale in locales:
        field, suffix, _ = LOCALES[locale]
        catalog = attach_translation(locale, spec, tracks, art[locale]) if locale in art else spec
        wfn = locale_width(locale)
        def select(row):
            value = row["text"] if field == "zh" and field not in row else row[field]
            require(value == value.strip() and bool(value) == bool(row["ja"]) and
                    not _CTRL_CHAR_RE.search(value), row)
            return value

        ui = catalog["ui"] if locale in art else UI[locale]
        descriptions = locale == "zh" or locale in art
        names = {k: {"name": v["name" + suffix]} for k, v in catalog["speakers"].items()}
        library = dict(version=3, locale=locale, speakers=names, ui=ui, albums=[], videos=[])
        labels, hints = {"STORY_DRAMA": ui["menu"]}, {"MENU_DRAMA": ui["select"]}
        for album, base in zip(catalog["albums"], spec["albums"], strict=True):
            aid = album["id"]
            page = "DRAMA_" + aid.upper()
            title = labels[page] = album["title" + suffix]
            if descriptions:
                hints[page] = album["description"]
            else:
                hints[page] = title + r"\n" + (EN_DISC_HINT if locale == "eng" else JP_DISC_HINT)
            entry = dict(id=aid, title=title, cover=base["cover"], chapters=[])
            for i, chapter in enumerate(album["chapters"], 1):
                key, action = f"{aid}/{i:02}", f"{page}_{i:02}"
                title = chapter["title" + suffix]
                entry["chapters"].append(dict(id=f"{i:02}", title=title, duration_ms=common[key]["duration_ms"]))
                labels[action] = ui["chapter"].format(i) + " " + title
                caption = chapter["description"] if descriptions else title
                hints[action] = caption + r"\n" + ui["playback"]
            library["albums"].append(entry)
        labels["DRAMA_RADIO"] = ui["radio"]
        radio_hint = ui.get("radio_hint", EN_RADIO_HINT if locale == "eng" else JP_RADIO_HINT)
        hints["DRAMA_RADIO"] = RADIO_DESCRIPTION if locale == "zh" else ui["radio"] + r"\n" + radio_hint
        for video in catalog["videos"]:
            key = video["id"]
            action = "DRAMA_" + key.upper().replace("/", "_")
            title = labels[action] = video["title" + suffix]
            hints[action] = (video.get("description", title) if locale in art else title) + r"\n" + ui["playback"]
            library["videos"].append(dict(id=key, title=title, duration_ms=common[key]["duration_ms"]))
        require(set(labels) - {"STORY_DRAMA"} == expected_menu_keys, locale)
        files = localized[locale] = {"library.json": library, "drama_menu.json": dict(labels=labels, hints=hints)}
        for key, data in tracks.items():
            clock = common[key]
            rows = [dict(cue, name=cue["nameplate"], zh=select(row))
                    for cue, row in zip(clock["cues"], data["cues"])]
            layout_v2(rows, clock["scenes"], locale=locale, char_width=wfn, video=key in radio)
            chapter = dict(locale=locale, id=key, cues=[
                {k: row[k] for k in ("text", "slot", "columns", "ascii_batch", "compact") if k in row}
                for row in rows])
            if key in radio:
                require(all(r["columns"] <= 2 and r["text"] for r in rows), key)
                chapter["comments"] = [{"text": select(row)} for row in data["comments"]]
                for note in chapter["comments"]:
                    text = note["text"]
                    require(text and "\n" not in text and len(text) <= 100 and
                            sum(map(wfn, text)) <= 1018, note)
            files[f"chapters/{key}.json"] = chapter
    return spec, audio, common, localized


# --- V2 Packaging, Review Sheets & CLI ---

def alphabet(files):
    return "".join(sorted({ch for k, data in files.items() if k.startswith("chapters/")
                           for row in data["cues"] + data.get("comments", [])
                           for ch in row["text"] if ch not in " \n"}))


def font_meta_v2(locale, letters, stock_fonts):
    if locale == "zh":
        return letters
    en_widths, _, jp_glyph = stock_fonts
    if locale == "eng":
        return dict(glyphs=letters, widths=[en_widths[ch] for ch in letters],
                    space=en_widths[" "], pace="fast")
    return dict(glyphs=letters, widths=[jp_glyph(ch)[0] for ch in letters],
                space=en_widths[" "], pace="normal")


def render_v2(dest, locale, files, stock_fonts, *, letters=None, metadata=None):
    if letters is None:
        letters = alphabet(files)
    if metadata is None:
        metadata = font_meta_v2(locale, letters, stock_fonts)
    (dest / "ui").mkdir(exist_ok=True)
    (dest / "nameplates").mkdir(exist_ok=True)
    sheet = Image.new("L", (640, (len(letters) + 31) // 32 * 24))
    if locale in ("jpn", "eng"):
        en_widths, en_tiles, jp_glyph = stock_fonts
        for i, ch in enumerate(letters):
            if locale == "eng":
                w, tile = en_widths[ch], en_tiles[ch]
            else:
                w, tile = jp_glyph(ch)
            require(tile is not None and tile.shape == (24, w) and tile.any(), (locale, ch))
            sheet.paste(Image.fromarray(tile, mode="L"), (i % 32 * 20, i // 32 * 24))
    else:
        _, _, body = LOCALES[locale]
        faces = []
        for filename in dict.fromkeys((body, "YuGothB.ttc", "msyh.ttc")):
            with TTFont(FONTS / filename, fontNumber=0) as face:
                faces.append((ImageFont.truetype(str(FONTS / filename), 80), set(face.getBestCmap())))
        # Use a common baseline for Latin runs. Preserve punctuation placement in
        # full em cells and trim the empty half of compact Japanese punctuation.
        for i, ch in enumerate(letters):
            font = next((f for f, cmap in faces if ord(ch) in cmap), None)
            require(font and ord(ch) <= 65535, (locale, ch))
            tile = Image.new("L", (160, 128))
            draw = ImageDraw.Draw(tile)
            latin = ch.isascii()
            draw.text((80, 92 if latin else 94), ch, font=font, anchor="ms", fill=255)
            bounds = tile.getbbox()
            require(bounds, (locale, ch))
            left, top, right, bottom = bounds
            w = width(ch)
            span = max(right - left, 44 if latin else 48 if w == 12 else 80)
            x = (left + right - span) // 2 if w == 12 else 80 - span // 2
            x = min(left, max(right - span, x))
            y = min(top, max(bottom - 96, 16))
            tile = tile.crop((x, y, x + span, y + 96)).resize((w, 24), Image.Resampling.LANCZOS)
            require(tile.getbbox(), (locale, ch))
            sheet.paste(tile, (i % 32 * 20, i // 32 * 24))
    atlas = Image.new("RGBA", sheet.size, "white")
    atlas.putalpha(sheet)
    atlas.save(dest / "ui/ed_font.png")
    write(dest / "ui/ed_font.json", metadata)


def nameplates_v2(spec, locale, pack, legacy):
    from build_eng_extra_art import extra_plate

    # The localized bank uses the jpn slot. Both native languages use the
    # portrait's character ID (05 Hisui, 06 Kohaku). Amber shares Kohaku's face.
    bank = "jpn" if locale == "zh" else locale
    prefix = f"story/st_name/{bank}/st_name00_"
    sources = legacy["art_sources"]
    native, extra = sources["nameplates"], sources["extra_nameplates"]
    require(len(native) == 9 and set(extra) == {"amber", "mask_voice", "osiris"}
            and native.keys() | extra.keys() == spec["speakers"].keys(), "speaker inventory")
    template = opening(pack.read(prefix + "25.dds")) if locale != "zh" else None
    for role, speaker in spec["speakers"].items():
        if role in native:
            portrait = spec["portraits"][speaker["portrait"]]
            cid = _ST_FACE_RE.search(portrait)[1]
            require(native[role] == f"story/st_name/jpn/st_name00_{cid}.dds"
                    and CHARACTERS[int(cid)] == speaker["name"], (role, portrait))
            # Preserve the full 128x32 DDS, including native bearings, outlines
            # and low-alpha DXT5 pixels. No resampling or alpha compositing.
            image = opening(pack.read(prefix + cid + ".dds"))
            if locale == "eng" and role == "nechaos":
                # The stock DDS spells Neco-Arc as NEKO-ARC.
                image = extra_plate(template.copy(), speaker["name_en"].upper(), japanese=False)
        elif locale == "zh":
            key = f"nameplates/{role}.png"
            require(extra[role] == speaker["name"] and digest(LEGACY / key) == legacy["files"][key], key)
            image = opening((LEGACY / key).read_bytes())
        else:
            name = speaker["name" + LOCALES[locale][1]]
            image = extra_plate(template.copy(), name.upper() if locale == "eng" else name,
                                japanese=locale == "jpn")
        yield role, image


def verify_audio(item):
    path, meta = item
    frames, peak = 0, 0.
    with sf.SoundFile(path) as sound:
        require((sound.samplerate, sound.channels, sound.format, sound.subtype) ==
                (meta["rate"], 2, "OGG", "VORBIS"), path)
        for block in sound.blocks(65536, dtype="float32", always_2d=True):
            frames += len(block)
            maximum = float(np.abs(block).max())
            require(maximum < 1, path)
            peak = max(peak, maximum)
    require(frames == meta["frames"] and 0 < peak and abs(peak - meta["peak"]) < .001 and
            meta["target_lufs"] == MBAACC_BGM_STEREO_LUFS, path)
    return peak


def package_v2(root, author, game, radio_dir, verify_only, locales=LOCALES):
    art = localized_art(locales)
    stock_fonts = stock_ed_fonts(game) if {"jpn", "eng"}.intersection(locales) else None
    spec, audio, clocks, languages = compile_v2(author, game, stock_fonts, locales, art)
    expected = set()
    common = root / "common/drama"
    legacy = read(LEGACY / "manifest.json")
    legacy_files = legacy["files"]

    def include(path):
        expected.add(path.relative_to(root).as_posix())

    def document(path, data):
        include(path)
        if not verify_only:
            write(path, data)
        require(read(path) == data, path)

    def media(src, relative, sha, dest=common):
        path = dest / relative
        include(path)
        if not verify_only:
            require(digest(src) == sha, src)
            path.parent.mkdir(parents=True, exist_ok=True)
            if path.exists() and digest(path) == sha:
                return
            copyfile(src, path)
        require(digest(path) == sha, path)

    for folder in ("backgrounds", "portraits", "ui"):
        for key in (spec[folder] if folder != "ui" else ("ed_cursor", "st_win00")):
            relative = f"{folder}/{key}.png"
            media(LEGACY / relative, relative, legacy_files[relative])
            with Image.open(common / relative) as image:
                image.verify()
    decodes = []
    for key, clock in clocks.items():
        document(common / f"chapters/{key}.json", clock)
        meta = audio[key]
        src = LEGACY / "chapters"
        if key in drama_radio.RECORDINGS:
            filename, sha = drama_radio.RECORDINGS[key]
            media(radio_dir / filename, f"chapters/{key}.mp4", sha)
            src = RADIO_CACHE
        relative = f"chapters/{key}.ogg"
        media(src / (key + ".ogg"), relative, meta["sha256"])
        decodes.append((common / relative, meta))
    stock = FilePac(game / "0007.p") if {"jpn", "eng"} & languages.keys() else None
    localized = None
    if "zh" in languages:
        localized = FilePac(MOD / read(MOD / "coverage.json")["pack_directory"] / "0007.p")
    for locale, files in languages.items():
        dest = root / locale / "drama"
        for name, data in files.items():
            document(dest / name, data)
        letters = alphabet(files)
        if locale in art:
            expected_font = art[locale]["font"]
            require(set(letters) <= set(expected_font["glyphs"]), (locale, "unmapped caption glyph"))
            # The reviewed atlas also includes the full test alphabet. Keep its indices intact.
            letters = expected_font["glyphs"]
            for name, sha in art[locale]["files"].items():
                media(ART / locale / "drama" / name, name, sha, dest)
        else:
            expected_font = font_meta_v2(locale, letters, stock_fonts)
            if not verify_only:
                render_v2(dest, locale, files, stock_fonts, letters=letters, metadata=expected_font)
        include(dest / "ui/ed_font.json")
        require(read(dest / "ui/ed_font.json") == expected_font, locale)
        widths_list = expected_font["widths"] if isinstance(expected_font, dict) else [width(ch) for ch in letters]
        include(dest / "ui/ed_font.png")
        with Image.open(dest / "ui/ed_font.png") as sheet:
            require(sheet.mode == "RGBA" and sheet.size == (640, (len(letters) + 31) // 32 * 24), locale)
            alpha = np.asarray(sheet.getchannel("A"))
            for i, (ch, w) in enumerate(zip(letters, widths_list)):
                x, y = i % 32 * 20, i // 32 * 24
                cell = alpha[y:y+24, x:x+20]
                require(cell.any() and not cell[:, w:].any(), (locale, ch, w))
        if locale in art:
            plates = ((role, None) for role in spec["speakers"])
        else:
            plates = nameplates_v2(spec, locale, localized if locale == "zh" else stock, legacy)
        for role, reference in plates:
            path = dest / "nameplates" / (role + ".png")
            include(path)
            if not verify_only and reference is not None:
                reference.save(path)
            with Image.open(path) as image:
                require(image.size == (128, 32) and image.mode == "RGBA" and
                        (reference is None or image.tobytes() == reference.tobytes()), path)
                # Stock DXT5 can have alpha 1-2 in the first row.
                bounds = image.getchannel("A").point(_ALPHA_GT2_LUT).getbbox()
                require(bounds and bounds[1] > 0 and bounds[3] < 32, path)
        print(f"{locale}: {len(clocks)} tracks, {len(letters)} glyphs, 0 missing", flush=True)
    actual = relative_files(root, "common", *languages)
    require(expected == actual, expected ^ actual)
    with ThreadPoolExecutor(max_workers=4) as pool:
        peak = max(pool.map(verify_audio, decodes))
    tracks_summary = {key: dict(cues=len(c["cues"]), scenes=len(c["scenes"]),
                                comments=len(c.get("comments", []))) for key, c in clocks.items()}
    manifest = dict(version=2, files={k: digest(root / k) for k in sorted(expected)}, audio=audio,
                    tracks=tracks_summary)
    receipt = root / "drama_v2_manifest.json"
    if not verify_only:
        write(receipt, manifest)
    require(read(receipt) == manifest, receipt)
    print(f"Verified {len(actual)} files, {len(decodes)} decoded OGGs (peak {peak:.5f}), "
          f"{sum(t['cues'] for t in tracks_summary.values())} cues per language")


def review_v2(root, locales=LOCALES):
    """Assemble review sheets from fresh native D3D9 preview captures."""
    sheet = Image.new("RGB", (648 * len(locales), 1096), "#101727")
    radio = Image.new("RGB", (640 * len(locales), 1080))
    plates = Image.new("RGB", (552 * len(locales) + 8, 508), "#465572")
    sheet_draw = ImageDraw.Draw(sheet)
    plates_draw = ImageDraw.Draw(plates)
    title = ImageFont.truetype(str(FONTS / "segoeuib.ttf"), 20)
    built = (root / "drama_v2_manifest.json").stat().st_mtime_ns
    labels = dict(jpn="Japanese", eng="English", zh="Simplified Chinese",
                  kor="Korean", rus="Russian", fra="French", spa="Spanish")
    for column, locale in enumerate(locales):
        def frame(name):
            path = root / "native_preview" / locale / (name + ".png")
            require(path.stat().st_mtime_ns >= built, f"Rerun native preview: {path}")
            with Image.open(path) as src:
                return src.convert("RGB")

        x = column * 648 + 4
        heading = locale.upper() + "   /   " + labels[locale]
        sheet_draw.text((x+8, 20), heading, font=title, anchor="lm")
        plates_draw.text((column*552+16, 22), heading, font=title, anchor="lm")
        sheet.paste(frame("single"), (x, 44))
        sheet.paste(frame("triple").crop((0, 216, 640, 480)), (x, 532))
        for row, key in enumerate(("01-294166", "01-738783", "02-694900")):
            panel = frame(key).resize((640, 360), Image.Resampling.LANCZOS)
            radio.paste(panel, (640*column, 360*row))
        sheet.paste(panel.crop((0, 220, 640, 360)), (x, 804))
        names = sorted((root / locale / "drama/nameplates").glob("*.png"))
        require(len(names) == 12, locale)
        for i, path in enumerate(names):
            with Image.open(path) as image:
                sheet.paste(image, (x+14+i%4*158, 962+i//4*43), image)
                zoom = image.resize((256, 64), Image.Resampling.NEAREST)
                plates.paste(zoom, (column*552+12+i%2*272, 50+i//2*76), zoom)
    sheet.save(root / "review_trilang.png")
    radio.save(root / "review_radio.png")
    plates.save(root / "review_plates.png")


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=STOCK)
    parser.add_argument("--source", type=Path, default=Path(os.environ.get("MBAACC_SOURCE_DIR", ".")))
    parser.add_argument("--authoring", type=Path, default=AUTHOR)
    parser.add_argument("--output", type=Path, help="Defaults to extra/drama for verification, .build/drama/package for builds")
    parser.add_argument("--audio-only", action="store_true")
    parser.add_argument("--verify-only", action="store_true")
    parser.add_argument("--v2-output", type=Path)
    parser.add_argument("--locales", nargs="+", choices=LOCALES, help="Build the selected v2 languages")
    parser.add_argument("--v2-verify-only", action="store_true")
    parser.add_argument("--v2-review-only", action="store_true",
                        help="Create contact sheets from the current native_preview captures")
    parser.add_argument("--radio-dir", type=Path)
    args = parser.parse_args()
    if args.v2_review_only:
        review_v2(args.v2_output or V2_ROOT, args.locales or LOCALES)
        return
    if args.v2_output or args.v2_verify_only or args.locales:
        if args.audio_only or args.verify_only or args.output:
            parser.error("Use v2 flags separately from legacy output/verification flags")
        package_v2(args.v2_output or V2_ROOT, args.authoring, args.game,
                   args.radio_dir or args.source, args.v2_verify_only, args.locales or LOCALES)
        return
    if args.output is None:
        args.output = MOD / "extra/drama" if args.verify_only else CACHE / "package"
    if not args.verify_only:
        audio = prepare_audio(args.source, CACHE)
        if args.audio_only:
            return
        build(args.authoring, args.game, args.output, audio, args.source)
    verify(args.output)


if __name__ == "__main__":
    main()
