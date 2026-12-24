"""Build the isolated AA Boss Rush assets from the user-provided installations."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import math
from pathlib import Path
import re
import statistics
import struct
import subprocess
import sys

import imageio_ffmpeg
import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy.signal import resample_poly

MOD = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(MOD / "source/patch"))
import story
from asset_io import sha256_bytes as digest, sha256_file
from base_zh_updates import _latin, build_zh_story_overrides
from build_react_ending_subtitles import encoding_session, installed_encoding
from trilang_legacy_arcades import WinFont, format_wins
from filepac import FilePac
from story_audio import loudness, read
from latin_text import narrow_latin
from textures import CHINESE_FACE, encoded, opening
from ui_textures import reletter, write_sprite

STAGES = (1, 3, 5, 7, 8)
MISSING_VOICES = {"boss_e2aa50", "boss_e2aa51", "boss_s2aa081_082", "boss_s2aa150"}
BOSS_ART = {3: 53, 8: 58, 9: 59, 22: 72, 23: 73, 35: 85}
CHARACTER_ART = re.compile(
    r"^grp/(?:gauge_aa/face/face|c_sel_aa/(?:palette/color_c|chara/csel_c)|cut/cut_|"
    r"nextstage_aa/(?:chara_s/map_cs|face/map_c|c_name/(?:eng|jpn)/map_cn)|"
    r"roundcall_aa/ko/ko_name/ko_name|vsdemo_aa/(?:vs_cut/vs_cut|"
    r"vs_name0[01]/vs_name0[01]_|vs_prf/vs_prf[12]p_|vs_color/vs_chcolor|vs_flash/vs_fl)|"
    r"win_aa/(?:win_chara/win_chara_|win_chara_red/win_charar_|win_name/win_name))"
    r"(\d{2})(?:_?\d{2})?\.(?:png|dds|bmp)$"
)

def calibrate(job):
    source, target = job
    samples, rate = read(source)
    return calibrate_samples(samples, rate, target, source)


def calibrate_samples(samples, rate, target, source=None):
    before = float(loudness(samples, rate))
    peak = float(np.abs(samples).max())
    if not peak or not math.isfinite(before):
        if source is None:
            raise ValueError("Missing samples in mixed Boss Rush cue")
        return source, None, None, target
    gain = min(10 ** ((target - before) / 20), 0.78 / peak)
    result = subprocess.run(
        [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-xerror", "-f", "f32le",
         "-ar", str(rate), "-ac", str(samples.shape[1]), "-i", "pipe:0",
         "-c:a", "libvorbis", "-q:a", "8", "-f", "ogg", "pipe:1"],
        input=(samples * gain).astype("<f4").tobytes(), capture_output=True, check=True,
    ).stdout
    adjusted, adjusted_rate = read(result)
    if adjusted_rate != rate or adjusted.shape != samples.shape or float(np.abs(adjusted).max()) > 1:
        raise ValueError("Encoded Boss Rush audio changed length or exceeded full scale")
    return result, before, float(loudness(adjusted, rate)), target


def write(root, relative, data):
    target = root / relative
    target.parent.mkdir(parents=True, exist_ok=True)
    if not target.exists() or target.read_bytes() != data:
        pending = target.with_suffix(target.suffix + ".tmp")
        pending.write_bytes(data)
        pending.replace(target)


def build_character_art(pack, output):
    counts = {actor: 0 for actor in BOSS_ART.values()}
    for path in pack.entries:
        id_match = CHARACTER_ART.fullmatch(path)
        if not id_match or int(id_match[1]) not in BOSS_ART:
            continue
        actor = BOSS_ART[int(id_match[1])]
        target = path[:id_match.start(1)] + f"{actor:02}" + path[id_match.end(1):]
        write(output, target, pack.read(path))
        counts[actor] += 1
    for actor in counts:
        assert (output / f"grp/c_sel_aa/chara/csel_c{actor:02}.png").is_file()
        assert (output / f"grp/cut/cut_{actor:02}00.png").is_file()
        for side in range(2):
            assert (output / f"grp/gauge_aa/face/face{actor:02}_{side:02}.png").is_file()
        assert (output / f"grp/win_aa/win_name/win_name{actor:02}.dds").is_file()
    return sum(counts.values())


def build_victory_scripts(pack, output):
    prefix = "story/battle/jpn/"
    shared = {path.removeprefix(prefix): pack.read(path) for path in pack.entries
              if path.startswith(prefix) and path.endswith("_win.txt")}
    aliases = {
        "b_akiha": "akiha",
        "b_aoko": "aoko",
        "b_hermes": "hermes",
        "b_mech_and_kohaku": "mech_and_kohaku",
        "b_miyako": "miyako",
        "b_warakia": "warakia",
        "b_wlen": "wlen",
        "g_akiha": "gakiha",
    }
    for actor, base in aliases.items():
        shared[f"{actor}_win.txt"] = shared[f"{base}_win.txt"]
    for leaf, raw in sorted(shared.items()):
        write(output, "scripts/" + leaf, raw)
    return len(shared)


def decode_ps2_agi(raw, dimensions):
    width, height, palette_start = struct.unpack_from("<HHI", raw, 0x18)
    if (raw[0x10] != 4 or (width, height) != dimensions or
        palette_start != 0x30 + width * height or len(raw) != palette_start + 1024):
        raise ValueError("Unexpected PS2 texture layout")
    palette = np.frombuffer(raw, dtype=np.uint8, offset=palette_start).reshape(256, 4)
    indexes = np.arange(256)
    # PS2 PSMT8 stores CLUT bits 3 and 4 swapped and uses 0x80 for opaque alpha.
    palette = palette[(indexes & 0xE7) | ((indexes & 8) << 1) | ((indexes & 16) >> 1)]
    palette[:, 3] = np.minimum((palette[:, 3].astype(np.uint16) * 255 + 64) // 128, 255)
    pixels = np.frombuffer(raw[0x30:palette_start], dtype=np.uint8).reshape(height, width)
    return Image.fromarray(palette[pixels])


def ps2_sprites(path):
    archive = path.read_bytes()
    count, payload = struct.unpack_from("<II", archive, 32)
    assets = {}
    for index in range(count):
        name, size, offset = struct.unpack_from("<32sII", archive, 40 + index * 40)
        assets[name.rstrip(b"\0")] = archive[payload + offset:payload + offset + size]
    return assets


def akiha_portrait(donor, graphics):
    prefix = "grp/nextstage_aa/"
    atlas = ps2_sprites(donor / "SPR/FACECHARA16.ARX")
    # FACE16 contains both HUD sides. The top-left crop holds the portrait
    # separately from the name and fits the opponent card's 128px-high tile.
    face = decode_ps2_agi(atlas[b"FACE16.AGI"], (256, 256)).crop((0, 0, 84, 94))
    face = face.crop(face.getchannel("A").getbbox())
    template = graphics.read(prefix + "face/map_c03.dds")
    original = opening(template)
    left, top, right, bottom = original.getchannel("A").getbbox()
    face.thumbnail((right - left, bottom - top), Image.Resampling.LANCZOS)
    portrait = Image.new("RGBA", original.size)
    portrait.paste(face, ((left + right - face.width) // 2, bottom - face.height))
    return write_sprite(template, original, portrait)


def build_akiha_nextstage_art(donor, graphics, output):
    prefix = "grp/nextstage_aa/"
    write(output, prefix + "face/map_c16.dds", akiha_portrait(donor, graphics))

    # The legacy install uses its jpn folder for Chinese display.
    specs = json.loads(FIXES.read_bytes())["nameplates"]["map_cn16.dds"]
    for lang in ("eng", "jpn"):
        folder = prefix + f"c_name/{lang}/"
        template = graphics.read(folder + "map_cn03.dds")
        display = "zh" if lang == "jpn" else lang
        write(output, folder + "map_cn16.dds", render_map16(template, display, specs[display]))


def akiha_art(donor):
    source = donor / "SPR"
    picture = Image.new("RGBA", (640, 480))
    for index, (offset, width) in enumerate(((0, 512), (512, 128))):
        tile = decode_ps2_agi((source / f"IV_BOSSG{index:02}.AGI").read_bytes(), (width, 512))
        picture.paste(tile.crop((0, 0, width, 480)), (offset, 0))
    yield "grp/ending/ed_bg/ed_chabg97_00.png", encoded(picture, "PNG")

    # G-Akiha uses a VS close-up and flash art. Her PS2 archive has no CSEL body layer.
    assets = ps2_sprites(source / "VSCHARA16.ARX")
    for name, target, size in (
        (b"VS_CUT16.AGI", "grp/vsdemo_aa/vs_cut/vs_cut16.png", (256, 512)),
        (b"VS_FL16.AGI", "grp/vsdemo_aa/vs_flash/vs_fl16.png", (512, 512)),
        (b"VS_CHCOLOR16.AGI", "grp/vsdemo_aa/vs_color/vs_chcolor16.png", (256, 256)),
    ):
        yield target, encoded(decode_ps2_agi(assets[name], size), "PNG")


def ps2_voice(donor, cue):
    source = donor / "ADX" / f"{cue.upper()}.ADX"
    return subprocess.run(
        [imageio_ffmpeg.get_ffmpeg_exe(), "-v", "error", "-i", str(source),
         "-c:a", "libvorbis", "-q:a", "8", "-f", "ogg", "pipe:1"],
        capture_output=True, check=True,
    ).stdout


def mix_collapse_voice(donor, target):
    # AA plays the spoken line and the collapse simultaneously via two SE channels.
    # AACC replaces the previous story sound even when the second SE has a channel argument.
    voice, rate = read(ps2_voice(donor, "boss_e2aa08"))
    effect, effect_rate = read(ps2_voice(donor, "boss_e2aa50"))
    divisor = math.gcd(rate, effect_rate)
    effect = resample_poly(effect, rate // divisor, effect_rate // divisor)
    channels = max(voice.shape[1], effect.shape[1])
    length = max(len(voice), len(effect))
    mixed = np.zeros((length, channels), dtype=np.float32)
    mixed[:len(voice)] += voice
    # The crash should be audible under Kohaku's voice.
    mixed[:len(effect)] += effect * 0.40
    return calibrate_samples(mixed, rate, target)


def apply_ps2_subtitles(name, original, translations, encoding):
    spans = []
    for page in story.scan(name, original):
        lines = story.wrapped_lines(translations[page.key])
        if not lines or len(lines) > 3:
            raise ValueError(f"Expected one to three subtitle lines for {page.key}")
        text = b"\r\n".join(encoding.encode(line) for line in lines)
        spans.append((page.begin, page.end, text))
    return story.replace_spans(original, spans)


def adapt_boss_script(name, raw):
    if name == "shiki_boss_rash08.txt":
        # AACC parses CG without drawing. XH displays the same full-screen artwork.
        raw, count = re.subn(rb"(?m)^CG iv_bossG(?=\r?$)", b"XH 9700 1", raw)
        require(count == 1, name)
        # Fade the full-screen G-Akiha CG smoothly to black before ED so the
        # dialogue-to-battle handoff never exposes un-reset fighters on bg44.
        raw, ed_count = re.subn(rb"(?m)^ED(?=\r?$)", b"MC 0\r\nMC 1\r\nEF 0 3 30\r\nED", raw, count=1)
        require(ed_count == 1, name)
    if name == "shiki_boss_end.txt":
        raw, count = re.subn(rb"(?im)^SE Boss_E2AA50 1\r?\n", b"", raw)
        require(count == 1, name)
    return raw


def build_menu(pack, output):
    description = "游玩《Actress Again》PS2 版头目连战模式（共 8 场对战）。"
    text = FilePac(pack / "0004.p")
    for lang in ("jpn", "eng"):
        path = f"information/{lang}/gamemenuinfo.ini"
        data = text.read(path).rstrip(b"\r\n\x00") + b"\r\n"
        line = f"ARCADE_BOSS_RUSH = {narrow_latin(description)}\r\n".encode("gbk")
        write(output, path, data + line)


def build(game, donor, output):

    coverage = json.loads((MOD / "coverage.json").read_text(encoding="utf8"))
    pack = MOD / coverage["pack_directory"]
    subtitles = FilePac(pack / "0007.p")
    sound = FilePac(game / "0005.p")
    graphics = FilePac(pack / "0003.p")
    art_count = build_character_art(graphics, output)
    victory_count = build_victory_scripts(subtitles, output)
    # The PS2's story name for G-Akiha is Tohno Akiha. Keep actor 16's portrait.
    for language in ("jpn", "eng"):
        prefix = f"story/st_name/{language}/st_name00_"
        write(output, prefix + "16.dds", subtitles.read(prefix + "03.dds"))
    build_menu(pack, output)
    for path, data in akiha_art(donor):
        write(output, path, data)
    build_akiha_nextstage_art(donor, graphics, output)
    scripts = {f"boss_rash_start{n:02}.txt" for n in range(3)}
    scripts.update(("shiki_boss_start.txt", "shiki_boss_end.txt"))
    scripts.update(f"shiki_boss_rash{stage:02}.txt" for stage in STAGES)
    translations = json.loads((MOD / "source/data/story_corrections.json").read_bytes())
    encoding = installed_encoding(game, exclude_scripts=scripts)
    voices = set()
    dialogue_music = set()
    for name in sorted(scripts):
        original = (donor / "SCR" / name.upper()).read_bytes()
        raw = apply_ps2_subtitles(name, original, translations, encoding)
        voices.update(cue.decode("ascii").lower() for cue in re.findall(rb"(?im)^SE[ \t]+(\w+)", original))
        dialogue_music.update(map(int, re.findall(rb"(?m)^BP[ \t]+(\d+)", original)))
        write(output, "scripts/" + name, adapt_boss_script(name, raw))

    stage_music = set()
    for name in ("boss_rash_table.txt", "shiki_boss_table.txt"):
        raw = (donor / "SCR" / name.upper()).read_bytes()
        rows = re.findall(rb"(?m)^\s*(\d+),[ \t]*(\d+),", raw)
        assert len(rows) == 8 and tuple(int(actor) for actor, _ in rows) == (59, 58, 73, 72, 85, 82, 53, 16)
        stage_music.update(int(stage) for _, stage in rows)
        # AACC registers Hermes as 32. Its geometry is shared with AA's boss 82.
        raw, changed = re.subn(rb"(?m)^82,", b"32,", raw)
        assert changed == 1
        write(output, "scripts/" + name, raw)

    actors = FilePac(game / "0002.p")
    for source, target in (
        ("b_hermes_9_c.txt", "hermes_0_c.txt"),
        ("b_hermes.cpf", "hermes.cpf"),
        ("b_hermes.wmt", "hermes.wmt"),
    ):
        write(output, "data/" + target, actors.read("data/" + source))

    music = FilePac(game / "0001.p")
    bgm_config = (MOD / "extra/bgm/bgm.txt").read_bytes()
    tracks = {
        int(slot): file.decode("ascii").lower() for slot, file in re.findall(
            rb"(?m)^\[BGM_(\d+)\][\r\n]+File[ \t]*=[ \t]*([\w-]+)", bgm_config)
    }
    missing = set()
    native_voices = {}
    for cue in sorted(voices):
        key = f"se/story_se/{cue}.ogg"
        if key in sound.entries:
            native_voices[key] = sound.read(key)
        else:
            missing.add(cue)
    assert missing == MISSING_VOICES, missing

    def median(values):
        levels = [loudness(*read(raw)) for raw in values]
        return statistics.median(value for value in levels if math.isfinite(value) and value >= -45)

    voice_target = median(native_voices.values())
    jobs = {}

    def add(key, raw, target):
        jobs[key] = raw, target

    for key, raw in native_voices.items():
        if key != "se/story_se/boss_e2aa08.ogg":
            add(key, raw, voice_target)
    for cue in sorted(missing):
        if cue != "boss_e2aa50":
            add(f"se/story_se/{cue}.ogg", ps2_voice(donor, cue), voice_target)
    targets = {"voice": voice_target}
    for group, slots in (("dialogue_bgm", dialogue_music), ("battle_bgm", stage_music)):
        bank = {f"bgm/{tracks[slot]}.ogg": music.read(f"bgm/{tracks[slot]}.ogg") for slot in slots}
        targets[group] = median(bank.values())
        for key, raw in bank.items():
            add(key, raw, targets[group])

    measurements = {}
    with ThreadPoolExecutor(max_workers=4) as pool:
        for key, (data, old, actual, target) in zip(jobs, pool.map(calibrate, jobs.values())):
            write(output, key, data)
            measurements[key] = {"source": old, "installed": actual, "target": target}
    key = "se/story_se/boss_e2aa08.ogg"
    data, old, actual, target = mix_collapse_voice(donor, voice_target)
    write(output, key, data)
    measurements[key] = {"source": old, "installed": actual, "target": target}
    report = {"targets_lufs": targets, "audio": measurements,
              "voices_from_ps2": sorted(missing | {"boss_e2aa08"})}
    write(output, "audio-audit.json", (json.dumps(report, indent=2) + "\n").encode())
    print(f"{len(scripts)} scripts, 2 routes, {len(voices)} voices, "
          f"{len(stage_music | dialogue_music)} BGM slots, {art_count} character textures, "
          f"{victory_count} victory scripts. Targets {targets}")



FIXES = MOD / "source/data/boss_rush_fixes.json"
SUBTITLES = MOD / "source/data/boss_rush_subtitles.json"
LANGS = ("jpn", "eng", "zh")
MAP_DIR = "grp/nextstage_aa/c_name/"
STORY_PLATE = "story/st_name/st_name00_16.dds"
JAPANESE = re.compile(r"[\u3041-\u309f\u30a1-\u30fa\u30fc-\u30ff\u3400-\u9fff\uf900-\ufaff\uff66-\uff9f]")


def require(ok, detail):
    if not ok:
        raise ValueError(detail)


def as_json(data):
    return (json.dumps(data, ensure_ascii=False, indent=2, sort_keys=True, allow_nan=False) + "\n").encode()


def repair_ciel(raw, jp, fixes):
    name = "f_ciel_win.txt"
    skeleton = list(story.scan(name, jp))
    records = list(re.finditer(rb"(?m)^ *\d+[ \t]+\d+[ \t]+[^\r\n]+", raw))
    require(len(skeleton) == len(records) == 18, name)
    spans, diff = [], []
    for row, page in zip(records, skeleton):
        fields = list(map(int, page.voice.split()))
        prefix, body = re.fullmatch(rb"( *\d+ +\d+ +)(.+)", row[0]).groups()
        require(list(map(int, prefix.split())) == fields[:2], page.key)
        if page.ordinal == 18:
            require(fields == [17, 0, 1] and body.startswith("Ｉ".encode("cp932")), page.key)
        else:
            require(fields[2] in (0, 1) and body[:2] == "０１"[fields[2]].encode("cp932"), page.key)
            body = body[2:]
        after = prefix + str(fields[2]).encode() + b"\t" + body
        spans.append((row.start(), row.end(), after))
        diff.append(dict(key=page.key, fields=fields, before=row[0].decode("cp932"),
                         after=after.decode("cp932")))
    require(diff == fixes["eng/f_ciel_win.txt"]["diff"], "f_ciel repair drift")
    return story.replace_spans(raw, spans)


def repair_riesex(eng, jp, fixes):
    name, base = "riesex_win.txt", "ries_win.txt"
    rule = fixes["eng/riesex_win.txt:WIN:36"]
    rows = [list(story.scan(n, bank[n]))[35] for bank in (jp, eng) for n in (name, base)]
    for page in rows:
        require(page.ordinal == 36 and page.voice.split() == ["10", "0", "0", "Ries_W0AA21.adx"],
                page.key)
    for page in rows[:3]:
        require(digest(page.source.rstrip().encode()) == rule["jp_rstrip_utf8_sha256"], page.key)
    old, new = rows[2:]
    require((old.source, new.source) == (rule["before"], rule["after"]), old.key)
    return eng[name][:old.begin] + eng[base][new.begin:new.end] + eng[name][old.end:]


def controls(name, raw, pages=None):
    if pages is None:
        pages = list(story.scan(name, raw))
    masked = story.replace_spans(raw, [(p.begin, p.end, b"@") for p in pages])
    commands = [line.split() for line in masked.splitlines()
                if line.strip() and not line.lstrip().startswith(b"//")]
    return commands, [(p.key, p.voice) for p in pages]


def check_legacy_wins(banks, donor):
    jp = banks["jpn"]
    for name in ("gakiha_win.txt", "g_chaos_win.txt"):
        raw = (donor / "SCR" / name.upper()).read_bytes()
        require(all(b[name] == raw for b in banks.values()), name)
        bodies = re.findall(r"(?ms)^ *\d+ +\d+ +\d+\r\n(.*?)\\", raw.decode("cp932"))
        expected = [""] * 21 if name == "gakiha_win.txt" else [
            p.source.replace("■", "") for p in story.scan("f_ciel_win.txt", jp["f_ciel_win.txt"])]
        require([v.replace("\r\n", "") for v in bodies] == expected, name)


def build_wins(files, origins, packs, donor, rules, font, game):
    zh_overrides = build_zh_story_overrides(game)
    banks = {}
    for lang, (pack, source) in packs.items():
        prefix = f"story/battle/{source}/"
        banks[lang] = {p[len(prefix):]: zh_overrides[p] if lang == "zh" and p in zh_overrides else pack.read(p)
                       for p in pack.entries
                       if p.startswith(prefix) and p.endswith("_win.txt")}
    jp = banks["jpn"]
    require(len(jp) == 38 and all(b.keys() == jp.keys() for b in banks.values()), "win inventory")
    check_legacy_wins(banks, donor)
    jp_controls = {name: [(p.key, p.voice.split()) for p in story.scan(name, raw)]
                   for name, raw in jp.items()}
    for lang, bank in banks.items():
        folder = f"{lang}/boss_rush/scripts/"
        for name, original in bank.items():
            raw = original
            if name == "g_chaos_win.txt":
                raw = b"END\r\n"
            elif lang == "eng" and name == "f_ciel_win.txt":
                raw = repair_ciel(original, jp[name], rules)
            elif lang == "eng" and name == "riesex_win.txt":
                raw = repair_riesex(bank, jp, rules)
            if lang != "eng":
                raw = format_wins(name, raw, lang)
            pages = list(story.scan(name, raw))
            signature = [(p.key, p.voice.split()) for p in pages]
            require(signature == jp_controls[name], lang + "/" + name)
            if lang == "eng":
                for page in pages:
                    require(not JAPANESE.search(page.source), page.key)
                    font.check_stock_bytes(page.key, raw[page.begin:page.end])
            target = folder + name
            files[target] = raw
            origins[target] = dict(source=f"story/battle/{packs[lang][1]}/{name}",
                                   source_sha256=digest(original), status=rules.get(name, {}).get("status", "active"),
                                   rows=dict(signature))
        for alias, base in rules["aliases"].items():
            target, ref = folder + alias + "_win.txt", folder + base + "_win.txt"
            require(target not in files, target)
            files[target] = files[ref]
            origins[target] = dict(fileId=ref, status=origins[ref]["status"])


def restore_speech(name, raw, lang, subtitles):
    spans = []
    for page in story.scan(name, raw):
        row = subtitles.get(page.key)
        if not row or lang not in row:
            continue
        require(page.voice == row["voice"], f"Voice mismatch: {page.key}")
        text = row[lang]
        if lang == "eng":
            text = story.to_fullwidth_dialogue(text)
        lines = text.split("\n")
        require(1 <= len(lines) <= 3 and all(line.strip() for line in lines)
                and not re.search(r"[\\\x00-\x09\x0b-\x1f\x7f]", text), page.key)
        if "<" in text or ">" in text or "<" in page.source or ">" in page.source:
            # Postfix ruby must stay with its base. Only reflow the donor's exact Japanese.
            require(lang == "jpn" and text.replace("\n", "") == page.source.replace("\n", "")
                    and all(re.fullmatch(r"(?:[^<>\s](?:<[^<>\r\n]+>)?|\s)+", line)
                            for line in lines), page.key)
        encoded = "\r\n".join(lines).encode("cp932")
        if lang == "eng":
            # Match stock Steam's native 0xFA56 proportional apostrophe (0x572EA0[7]), never 0xEEFB.
            encoded = encoded.replace(b"\xee\xfb", b"\xfa\x56")
            require(b"\xee\xfb" not in encoded and b"\xee\xfc" not in encoded, page.key)
        spans.append((page.begin, page.end, encoded))
    return story.replace_spans(raw, spans)


def build_stories(files, origins, stock, game, donor, spec):
    scripts = spec["story_units"]
    subtitles = json.loads(SUBTITLES.read_bytes())
    restored = set()
    translations = json.loads((MOD / "source/data/story_corrections.json").read_bytes())
    encoding = installed_encoding(game, exclude_scripts=scripts)
    latin = _latin(encoding)
    for name in [*scripts, *spec["routes"]["tables"]]:
        jp, eng = [stock.read(f"story/battle/{lang}/{name}") for lang in ("jpn", "eng")]
        require(jp == (donor / "SCR" / name.upper()).read_bytes(), "PS2 mismatch " + name)
        require(controls(name, jp) == controls(name, eng), "stock control drift " + name)
        if name not in scripts:
            target = "common/boss_rush/routes/" + name
            files[target], count = re.subn(rb"(?m)^82,", b"32,", jp)
            require(count == 1, name)
            origins[target] = dict(source_sha256=digest(jp), steam_eng_sha256=digest(eng))
            continue
        zh = apply_ps2_subtitles(name, jp, translations, encoding)
        adapted_jp = adapt_boss_script(name, jp)
        skeleton = controls(name, adapted_jp)
        for lang, source in zip(LANGS, (jp, eng, zh)):
            raw = adapted_jp if lang == "jpn" else adapt_boss_script(name, source)
            if lang in ("jpn", "eng"):
                raw = restore_speech(name, raw, lang, subtitles)
            pages = list(story.scan(name, raw))
            require(len(pages) == scripts[name] and controls(name, raw, pages) == skeleton, lang + "/" + name)
            for p in pages:
                if lang != "zh" and p.key in subtitles and lang in subtitles[p.key]:
                    restored.add((p.key, lang))
                if lang == "eng":
                    require(not JAPANESE.search(p.source), p.key)
                if lang == "zh":
                    lines = story.wrapped_lines(translations[p.key])
                    require(translations[p.key].strip() and raw[p.begin:p.end] ==
                            b"\r\n".join(encoding.encode(line) for line in lines), p.key)
            if lang == "zh":
                raw = latin.script(name, raw)
                require(not latin.new_runs, latin.new_runs)
                require(controls(name, raw) == skeleton, name)
            target = f"{lang}/boss_rush/scripts/{name}"
            files[target] = raw
            origins[target] = dict(source_sha256=digest(eng if lang == "eng" else jp),
                                   pages={p.key: p.voice for p in pages})
    require(restored == {(key, lang) for key, row in subtitles.items() for lang in row if lang != "voice"}
            and {key for key, _ in restored} == subtitles.keys(), "Unmatched Boss Rush subtitles")
    sample = (donor / "SCR/BOSSTEST.TXT").read_bytes()
    pages = list(story.scan("sion09.txt", stock.read("story/battle/jpn/sion09.txt")))[:4]
    require([p.source for p in story.scan("bosstest.txt", sample)] == [p.source for p in pages]
            and [p.key for p in pages] == spec["research"]["BOSSTEST.TXT"]["matches"], "BOSSTEST")
    return {"BOSSTEST.TXT": dict(spec["research"]["BOSSTEST.TXT"], source_sha256=digest(sample))}


def render_map16(template, lang, labels):
    original = opening(template)
    if lang == "eng":
        from build_eng_extra_art import extra_plate
        return write_sprite(template, original, extra_plate(original, labels[-1]))
    label = original.copy()
    split = 114
    font = ImageFont.truetype(str(CHINESE_FACE.with_name("YuGothB.ttc")), 72) if lang == "jpn" else None
    reletter(label, (0, 0, split, 32), labels[0], align="left", weight=660, font=font)
    italic = ImageFont.truetype(str(CHINESE_FACE.with_name("timesbi.ttf")), 72)
    reletter(label, (split, 0, 256, 32), labels[-1], align="left", font=italic, slant=0, edge=1.25)
    return write_sprite(template, original, label)


def build_plates(files, origins, stories, graphics, spec):
    donors = {}
    for lang, (subtitles, source) in stories.items():
        prefix = f"{lang}/boss_rush/"
        pack = graphics[lang]
        for actor, base in {16: 3, **{int(k): v for k, v in spec["map"].items()}}.items():
            src = f"{MAP_DIR}{source}/map_cn{base:02}.dds"
            if (pack, src) not in donors:
                donors[pack, src] = pack.read(src)
            raw = donors[pack, src]
            path = prefix + MAP_DIR + f"map_cn{actor}.dds"
            files[path] = render_map16(raw, lang, spec["map_cn16.dds"][lang]) if actor == 16 else raw
            origins[path] = dict(source=src, source_sha256=digest(raw))
        src = f"story/st_name/{source}/st_name00_03.dds"
        files[prefix + STORY_PLATE] = subtitles.read(src)
        origins[prefix + STORY_PLATE] = dict(source=src, source_sha256=digest(files[prefix + STORY_PLATE]))


def review_sheet(files):
    sheet = Image.new("RGB", (1750, 780), "#172133")
    draw = ImageDraw.Draw(sheet)
    font = ImageFont.truetype(str(CHINESE_FACE.with_name("arialbd.ttf")), 21)
    paths = [MAP_DIR + f"map_cn{n}.dds" for n in (16, *BOSS_ART.values())] + [STORY_PLATE]
    for col, lang in enumerate(LANGS):
        left = 165 + col * 526
        draw.text((left + 255, 27), lang.upper(), font=font, anchor="mm")
        for row, path in enumerate(paths):
            top = 56 + 90 * row
            if not col:
                draw.text((12, top + 36), Path(path).stem, font=font, anchor="lm")
            raw = files[f"{lang}/boss_rush/{path}"]
            sprite = opening(raw)
            if raw[84:88] in (b"DXT2", b"DXT4"):
                sprite = Image.frombytes("RGBa", sprite.size, sprite.tobytes()).convert("RGBA")
            sprite = sprite.resize((sprite.width * 2, sprite.height * 2), Image.Resampling.NEAREST)
            draw.rectangle((left, top, left + 512, top + 72), "#465572")
            sheet.paste(sprite, (left + (512 - sprite.width) // 2, top + 4), sprite)
    return encoded(sheet, "PNG")


def build_common(files, origins, game, donor, graphics):
    root = "common/boss_rush/"
    for path in graphics.entries:
        match = CHARACTER_ART.fullmatch(path)
        if not match or "/c_name/" in path or int(match[1]) not in BOSS_ART:
            continue
        actor = BOSS_ART[int(match[1])]
        dst = root + path[:match.start(1)] + str(actor) + path[match.end(1):]
        files[dst] = graphics.read(path)
        origins[dst] = dict(source=path, source_sha256=digest(files[dst]), actor=actor)
    for path in ("grp/roundcall_aa/ko/ko_name/ko_name16.bmp", "grp/win_aa/win_name/win_name16.dds"):
        files[root + path] = (MOD / "extra" / path).read_bytes()
        origins[root + path] = dict(source="extra/" + path, source_sha256=digest(files[root + path]),
                                    consumers=["boss_rush"], legacy_visibility="global")
    for path, data in akiha_art(donor):
        files[root + path] = data
    files[root + "grp/nextstage_aa/face/map_c16.dds"] = akiha_portrait(donor, graphics)
    actors = FilePac(game / "0002.p")
    for source, target in (("b_hermes_9_c.txt", "hermes_0_c.txt"),
                           ("b_hermes.cpf", "hermes.cpf"), ("b_hermes.wmt", "hermes.wmt")):
        path = root + "data/" + target
        files[path] = actors.read("data/" + source)
        origins[path] = dict(source="data/" + source, source_sha256=digest(files[path]))


def calibrated_audio(files, spec):
    legacy = MOD / "extra/boss_rush"
    audit = (legacy / "audio-audit.json").read_bytes()
    require(digest(audit) == spec["audit_sha256"], "legacy audio audit has changed")
    report = json.loads(audit)
    require(report["audio"].keys() == spec["ogg_sha256"].keys(), "audio inventory")

    def measure(path):
        data = (legacy / path).read_bytes()
        require(digest(data) == spec["ogg_sha256"][path], path)
        samples, rate = read(data)
        peak = float(np.abs(samples).max())
        level = float(loudness(samples, rate))
        record = report["audio"][path]
        require(0 < peak <= 1 and abs(level - record["installed"]) < 0.01, "audio levels " + path)
        record.update(peak=peak, measured_lufs=level, sha256=digest(data))
        return data

    with ThreadPoolExecutor(max_workers=4) as pool:
        for path, data in zip(report["audio"], pool.map(measure, report["audio"])):
            files["common/boss_rush/" + path] = data
    files["common/boss_rush/audio-audit.json"] = as_json(report)


@encoding_session()
def v2_assets(game, donor):
    spec = json.loads(FIXES.read_bytes())
    localized = MOD / json.loads((MOD / "coverage.json").read_bytes())["pack_directory"]
    stock = FilePac(game / "0007.p")
    stories = {"jpn": (stock, "jpn"), "eng": (stock, "eng"),
               "zh": (FilePac(localized / "0007.p"), "jpn")}
    art = FilePac(game / "0003.p")
    graphics = {"jpn": art, "eng": art, "zh": FilePac(localized / "0003.p")}
    files, origins = {}, {}
    research = build_stories(files, origins, stock, game, donor, spec)
    build_wins(files, origins, stories, donor, spec["wins"], WinFont(game), game)
    build_common(files, origins, game, donor, art)
    build_plates(files, origins, stories, graphics, spec["nameplates"])
    calibrated_audio(files, spec["audio"])
    files["boss_rush_menu.json"] = as_json(spec["menu"])
    files["review_nameplates.png"] = review_sheet(files)
    inputs = {"fixes": FIXES, "subtitles": SUBTITLES,
              "translations": MOD / "source/data/story_corrections.json",
              "lore_review": MOD / "source/data/story_lore_review.json"}
    for label, directory in (("steam", game), ("localized", localized)):
        for pack in ("0003.p", "0004.p", "0007.p"):
            inputs[label + "/" + pack] = directory / pack
    for path in ("IV_BOSSG00.AGI", "IV_BOSSG01.AGI", "VSCHARA16.ARX", "FACECHARA16.ARX"):
        inputs["ps2/SPR/" + path] = donor / "SPR" / path
    hashes = {key: sha256_file(path) for key, path in inputs.items()}
    for name, expected in spec["stock_sha256"].items():
        require(hashes["steam/" + name] == expected, f"Steam source mismatch: {name}")
    manifest = dict(schema=2, mode="boss_rush", edition=3, research=research, inputs=hashes,
                    sources=spec["nameplates"]["sources"],
                    files={key: dict(sha256=digest(data), size=len(data), **origins.get(key, {}))
                           for key, data in files.items()})
    files["boss_rush_manifest.json"] = as_json(manifest)
    return files


def build_v2(game, donor, output):
    output = output.resolve()
    for reserved in (game, donor, MOD / "extra/boss_rush"):
        require(not output.is_relative_to(reserved.resolve()), "reserved output root")
    files = v2_assets(game, donor)
    extras = {p.relative_to(output).as_posix() for p in output.rglob("*") if p.is_file()} - files.keys()
    require(not extras, f"Unexpected files in staging directory: {sorted(extras)}")
    for path, raw in files.items():
        require((output / path).resolve().is_relative_to(output), path)
        write(output, path, raw)
    print(f"Staged {len(files)} files in {output}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, required=True)
    parser.add_argument("--donor", type=Path, required=True)
    outputs = parser.add_mutually_exclusive_group()
    outputs.add_argument("--output", type=Path, default=MOD / "extra/boss_rush")
    outputs.add_argument("--v2-output", type=Path, help="Stage isolated multilingual Boss Rush assets")
    args = parser.parse_args()
    if args.v2_output:
        build_v2(args.game, args.donor, args.v2_output)
    else:
        build(args.game, args.donor, args.output)
