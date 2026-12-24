"""Build or run an MBAACC VN profile using the local original archives."""
from argparse import ArgumentParser
from functools import lru_cache
from hashlib import sha256
from io import BytesIO
from functools import cached_property
from pathlib import Path
from tempfile import TemporaryDirectory
import json
import os
import re
import shutil
import struct
import subprocess
import sys

from imageio_ffmpeg import get_ffmpeg_exe
from PIL import Image

from background_text import CHAPTER, localize as localize_background, regions as background_regions
from research.mb2002_catalog import Pack, ROUTE_COUNT, ROUTE_TABLE


HERE = Path(__file__).resolve().parent
DATA = HERE / "data"
sys.path.insert(0, str(HERE.parent / "source/patch"))
from asset_io import digest
from arcade_stages import fit_bg07_fog
from filepac import FilePac
from latin_text import narrow_latin

GAME = Path.cwd() if (Path.cwd() / "MBAA.exe").is_file() else HERE.parents[1]
WINDOWS = ("narration", "upper", "lower")
SPEAKERS = {0: "紫苑", 1: "爱尔奎特", 2: "希耶尔", 3: "远野秋叶",
            5: "翡翠", 6: "琥珀", 7: "远野志贵", 8: "有间都古"}
TEXT_WINDOWS = ((64, 24, 28), (156, 32, 23), (156, 336, 23))
PORTRAIT_WINDOWS = {1: (24, 0), 2: (24, 296)}
SOURCE_ARCHIVES = ("data00.p", "data02.p")
PACKAGE_SCHEMA = "mbaacc-vn-opening-1"
# The first installed Re-ACT script revision. Keep this identity as the story grows.
REACT_SAVE_NAMESPACE = 12671324502345520061
# Parallel routes can occupy the same position on the chart with different title cards.
CHAPTER_LETTER = {
    77: "A", 78: "B", 79: "C", 80: "D", 81: "E", 82: "E", 83: "F",
    84: "G", 85: "G", 86: "H", 87: "H", 88: "I", 89: "I", 90: "J",
    91: "K", 92: "L", 93: "M", 94: "M", 95: "N", 96: "N", 97: "O", 98: "O",
}
# Verified one-match handoffs. The fourth source field is the Re-ACT music cue.
STORY_BATTLES = {
    "01": ((7, 0, 1, 3), "first_battle", "interrupted"),
    "02": ((255, 2, 8, 10), "mb02_battle_ciel", "mb02_battle_retry"),
    "03": ((7, 3, 4, 1), "mb03_battle_akiha", "mb03_battle_retry"),
    "04": ((0, 1, 8, 8), "mb04_battle_arc", "mb04_battle_retry"),
    "05A": ((7, 1, 8, 8), "mb05A_battle_arc", "mb05A_battle_retry"),
    "05B": ((255, 2, 8, 12), "mb05B_battle_ciel", "mb05B_battle_retry"),
    "06": ((255, 4, 2, 2), "mb06_battle_maids", "mb06_battle_retry"),
    "07A": ((7, 10, 8, 11), "mb07A_battle_nero", "mb07A_battle_retry"),
    "07B": ((7, 10, 8, 11), "mb07B_battle_nero", "mb07B_battle_retry"),
    "08A_1": ((0, 10, 11, 91), "mb08A_1_battle_nero", "mb08A_1_battle_retry"),
    "08A_2": ((7, 10, 11, 11), "mb08A_2_battle_nero", "mb08A_2_battle_retry"),
    "08A_3": ((7, 10, 11, 11), "mb08A_3_battle_nero", "mb08A_3_battle_retry"),
    "08B": ((255, 10, 10, 11), "mb08B_battle_nero", "mb08B_battle_retry"),
    "09A": ((7, 15, 10, 11), "mb09A_battle_nanaya", "mb09A_battle_retry"),
    "09B": ((255, 15, 4, 4), "mb09B_battle_nanaya", "mb09B_battle_retry"),
    "10_1": ((255, 2, 9, 12), "mb10_1_battle_ciel", "mb10_1_battle_retry"),
    "10_2": ((7, 6, 5, 5), "mb10_2_battle_kohaku", "mb10_2_battle_retry"),
    "10_3": ((255, 14, 2, 9), "mb10_3_battle_mech", "mb10_3_battle_retry"),
    "11_1": ((7, 11, 6, 6), "mb11_1_battle_sion", "mb11_1_battle_retry"),
    "11_2": ((255, 12, 13, 13), "mb11_2_battle_warc", "mb11_2_battle_retry"),
    "11_3": ((255, 9, 7, 7), "mb11_3_battle_tatari", "mb11_3_battle_retry"),
    "12_1": ((255, 12, 13, 13), "mb12_1_battle_warc", "mb12_1_battle_retry"),
    "13A_1": ((255, 12, 13, 13), "mb13A_1_battle_warc", "mb13A_1_battle_retry"),
    "13A_2": ((7, 11, 6, 88), "mb13A_2_battle_sion", "mb13A_2_battle_retry"),
    "13B_1": ((7, 11, 1, 6), "mb13B_1_battle_sion", "mb13B_1_battle_retry"),
    "14A_1": ((255, 10, 11, 11), "mb14A_1_battle_nero", "mb14A_1_battle_retry"),
    "14B_1": ((255, 13, 4, 85), "mb14B_1_battle_akiha", "mb14B_1_battle_retry"),
    "15_1": ((7, 16, 14, 14), "mb15_1_battle_gakiha", "mb15_1_battle_retry"),
    "15_3": ((7, 8, 15, 15), "mb15_3_battle_miyako", "mb15_3_battle_retry"),
}
STORY_ENDINGS = {"11_4": 1, "12_2": 3, "13A_3": 4, "14A_2": 5, "13B_2": 6, "14B_2": 7, "15_2": 2, "15_4": 2}
# Display order from Re-ACT's completion list, which follows route indices.
ENDING_TITLES = {
    "11_4": ("幻影之夏，谎言之王", "Night ON THE BLOOD LIAR"),
    "12_2": ("谎言之王", "AGITATOR"),
    "13A_3": ("等天亮以后", "GOODBYE"),
    "13B_2": ("幻影之夏", "Hologram Summer"),
    "14A_2": ("TATARI之夜", "Freaks Channel"),
    "14B_2": ("闲话月姬", "Other tale"),
    "15_2": ("最强之敌", "G."),
    "15_4": ("真·最强之敌", "oh my sister!"),
}
# Re-ACT checks the completion bytes for routes 34, 32, 30, 28, 26, 23
# at gate 1, and route 21 at gate 2.
STORY_UNLOCKS = {
    "07A": (1, ("mb15_2_389", "mb14B_2_462", "mb14A_2_297", "mb13B_2_296", "mb13A_3_619", "mb12_2_373")),
    "15_1": (2, ("mb11_4_818",)),
}


def shared_route_translations(story, chinese):
    for target, source in (("08A_3", "08A_2"), ("08A_3_G", "08A_2_G"), ("08A_1_G", "08A_2_G")):
        original, duplicate = map(story.entries.get, (f"{source}.TXT", f"{target}.TXT"))
        if not original or not duplicate or story.read(original) != story.read(duplicate):
            raise ValueError(f"{target} differs from its original shared script {source}")
        prefix = f"{source}_"
        for key, text in list(chinese.items()):
            suffix = key.removeprefix(prefix)
            if suffix != key and suffix.isdecimal():
                chinese[f"{target}_{suffix}"] = text
    park_text = {line: (op, args, body) for _, line, op, args, body in entries(story, ("07A",)) if body}
    for _, line, op, args, body in entries(story, ("07B",)):
        shared_key = f"07A_{line + 11}"
        if body and park_text.get(line + 11) == (op, args, body) and shared_key in chinese:
            chinese.setdefault(f"07B_{line}", chinese[shared_key])
    for target, source, target_end, source_end in (("11_1", "12_1", 1256, 1261), ("11_2_G", "12_1_G", 89, 89)):
        def dialogue(chapter, end):
            return [(line, op, args, body) for _, line, op, args, body in entries(story, (chapter,)) if body and line <= end]
        original, duplicate = dialogue(source, source_end), dialogue(target, target_end)
        if [row[1:] for row in original] != [row[1:] for row in duplicate]:
            raise ValueError(f"The shared dialogue in {target} differs from {source}")
        for (source_line, *_), (target_line, *_) in zip(original, duplicate):
            chinese[f"{target}_{target_line}"] = chinese[f"{source}_{source_line}"]


def dialogue_speaker(chapter, line, window, portrait_actor):
    # In the park, Sion identifies the figure wearing Arcueid's face on 05A:1493.
    if chapter == "05A" and portrait_actor == 1 and line >= 1330:
        return "？？？" if line < 1493 else "TATARI"
    if chapter.startswith("11_") and portrait_actor in (9, 10):
        return "TATARI"
    if chapter == "11_2" and portrait_actor == 1:
        return "TATARI"
    if chapter == "11_3" and portrait_actor == 1 and line < 467:
        return "朱月"
    # These scenes reuse the victim's face bank for TATARI's impersonation.
    if window == 1 and (
        chapter in ("08B_G", "09A_G", "09B_G", "14A_1", "14A_1_G", "14B_1", "14B_1_G")
        or chapter in ("12_1_G", "13A_1_G") and portrait_actor == 10
        or chapter == "08A_1" and line <= 108 and portrait_actor in (1, 10)
        or chapter == "14B_2" and line <= 177 and portrait_actor != 0
        or chapter == "08B" and line >= 650
        or chapter == "09B" and line >= 543
        or chapter == "13B_1" and line <= 203
        or chapter == "09A" and (82 <= line <= 229 or line >= 569)
        or chapter == "14A_2" and line <= 92
        or chapter.startswith("08A_") and portrait_actor == 9
        or chapter in ("13A_1", "13A_2") and portrait_actor in (1, 10)
        or chapter in ("07A", "07B", "12_1") and portrait_actor in (9, 10)
        or chapter == "12_1" and line >= 1727 or chapter == "12_2" and line <= 133
    ):
        return "TATARI"
    if window == 1 and (chapter == "10_3" and line in (258, 302, 325, 339)
                        or chapter == "15_1" and line == 68):
        return "机械翡翠"
    if portrait_actor == 3 and ((chapter == "15_1" and line >= 266) or chapter == "15_1_G"
                                or chapter == "15_2" and line <= 93 or chapter == "15_3" and line <= 107):
        return "G 秋叶"
    return SPEAKERS.get(portrait_actor, "")


def decode_image(payload):
    if not payload.startswith(b"LLIF"):
        return payload
    size, = struct.unpack_from("<I", payload, 0x40)
    cursor = 0x44
    if not size:
        size, = struct.unpack_from("<I", payload, cursor)
        cursor += 4
    output = bytearray()
    while len(output) < size:
        left = list(range(256))
        right = [0] * 256
        code = 0
        while code < 256:
            count = payload[cursor]
            cursor += 1
            if count > 127:
                code += count - 127
                count = 0
            for _ in range(count + 1):
                if code >= 256:
                    break
                left[code] = payload[cursor]
                cursor += 1
                if left[code] != code:
                    right[code] = payload[cursor]
                    cursor += 1
                code += 1
        count = int.from_bytes(payload[cursor:cursor + 2], "big")
        cursor += 2
        end = cursor + count
        if not count or end > len(payload):
            raise ValueError("Invalid compressed image block")
        while cursor < end:
            stack = [payload[cursor]]
            cursor += 1
            while stack:
                code = stack.pop()
                if code == left[code]:
                    output.append(code)
                    if len(output) > size:
                        raise ValueError("Compressed image exceeds declared size")
                else:
                    stack.extend((right[code], left[code]))
                    if len(stack) > 256:
                        raise ValueError("Cyclic compressed image dictionary")
    return bytes(output)


def packed_picture(pack, key):
    data = pack.read(pack.entries[f"{key}.EX3"])
    return Image.open(BytesIO(decode_image(data)))


def entries(pack, chapters):
    for chapter in chapters:
        name = f"{chapter}.TXT"
        raw = pack.read(pack.entries[name]).decode("cp932")
        lines = iter(enumerate(raw.splitlines(), 1))
        for line_no, line in lines:
            header = line.partition("//")[0].strip()
            if not header or header in ("\x1a", "\x00"):
                continue
            command, *fields = re.split(r"\s+", header, flags=re.ASCII)
            args = []
            for field in fields:
                value = re.match(r"[+-]?\d+", field, re.ASCII)
                if not value:
                    break
                args.append(int(value[0]))
                if value.end() != len(field):
                    break
            body = None
            if command in ("MD", "MP", "MS"):
                rows = []
                for _, line in lines:
                    row, end, _ = line.partition("\\")
                    if row or not end:
                        rows.append(row)
                    if end:
                        break
                else:
                    raise ValueError(f"{name}:{line_no}: unterminated text")
                body = "\u2028".join(rows).replace("\t", "　") or "　"
                # Present source ruby readings inline in the host text renderer.
                body = re.sub(r"<([^,<>]+),([^<>]+)>", r"\1（\2）", body)
            yield chapter, line_no, command, args, body
            if command == "ED":
                break


class LocalMedia:
    def __init__(self, folder, target):
        self.story = Pack(folder / "data02.p")
        self.bgm = [Pack(folder / "data00.p")]
        self.folder = folder
        self.target = target
        self.unavailable_music = set()
        self.music_sources = {}
        self.embedded_backgrounds = set()

    @lru_cache(maxsize=16)
    def picture(self, key, masked=False):
        image = packed_picture(self.story, key).convert("RGB")
        if masked:
            mask = packed_picture(self.story, f"{key}_M").convert("L")
            image.putalpha(mask)
        return image

    def path(self, directory, key, extension):
        path = self.target / directory / f"{key}.{extension}"
        path.parent.mkdir(parents=True, exist_ok=True)
        return path

    def background(self, index):
        key = f"BG{index:02}"
        path = self.path("backgrounds", key, "png")
        if not path.exists():
            self.background_image(index, key).save(path)
        return key

    def background_image(self, index, key):
        return self.picture(key)

    def portrait(self, bank, expression):
        key = f"face{bank:02}_{expression:02}"
        path = self.path("portraits", key, "png")
        if not path.exists():
            page, cell = divmod(expression, 12)
            image = self.picture(f"FACE{bank:02}_{page:02}", masked=True)
            width, height = image.width // 4, image.height * 86 // 256
            x, y = (cell % 4) * width, (cell // 4) * height
            image.crop((x, y, x + width, y + height)).save(path)
        return key

    def dialogue(self, index):
        image = self.picture(f"WINDOW{index:02}", masked=True)
        half = image.height // 4
        image.crop((0, 0, image.width, half)).save(self.path("ui", "dialogue", "png"))
        image.crop((0, half, image.width, half * 2)).save(self.path("ui", "dialogue_lower", "png"))

    def layer(self, index):
        key = f"CHARA{index:02}"
        path = self.path("layers", key, "png")
        if not path.exists():
            canvas = Image.new("RGBA", (640, 480))
            image = self.picture(key, masked=True)
            canvas.paste(image, (64, 0))
            canvas.save(path)
        return key

    def sound(self, index):
        key = f"S{index:02}"
        self.export_audio("sounds", key, self.story.read(self.story.entries[f"{key}.WAV"]))
        return key

    def music(self, index):
        key = f"{index:02}"
        loose = self.folder / "bgm" / f"{key}.wav"
        packed = self.find_music(index)
        if packed:
            pack, item = packed
            self.export_audio("bgm", key, lambda: pack.read(item))
            self.music_sources[key] = {"archive": pack.path.name, "entry": item.name}
            return key
        for folder in self.loose_music_folders():
            path = folder / loose.name
            if not path.is_file():
                continue
            self.export_audio("bgm", key, path.read_bytes)
            self.music_sources[key] = {"loose_file": path.relative_to(folder.parent).as_posix()}
            return key
        if index == 0:
            self.unavailable_music.add(key)
            print("Local source has no numbered BGM 00. Leaving that cue silent.", file=sys.stderr)
            return "-"
        raise ValueError(f"No numbered music for cue {key}")

    def loose_music_folders(self):
        return (self.folder / "bgm",)

    def find_music(self, index):
        for pack in self.bgm:
            for extension in ("MP3", "WAV"):
                item = pack.entries.get(f"{index:02}.{extension}")
                if item:
                    return pack, item
        return None

    def export_audio(self, folder, key, payload):
        music = folder == "bgm"
        path = self.path(folder, key, "ogg" if music else "wav")
        codec = ["-c:a", "libvorbis", "-q:a", "6"] if music else ["-c:a", "pcm_s16le"]
        if not path.exists():
            subprocess.run([get_ffmpeg_exe(), "-hide_banner", "-loglevel", "error", "-nostdin",
                            "-i", "pipe:0", *codec, str(path)],
                           input=payload() if callable(payload) else payload, check=True)


def export_gakiha_voices(profile, react_folder):
    # Re-ACT GAKIHA.DAT uses 43 for the physical attack, 44 for the beam,
    # 45/46 for the ground attacks, and 95 for the encounter with Shiki.
    # AACC's expanded moveset has extra voice events with no original cue.
    cues = {
        0: 47, 1: 48, 2: 47, 3: 48, 4: 95,
        6: 49, 7: 49, 8: 49,
        10: 40, 11: 41, 12: 42, 13: 40,
        14: 98, 15: 96, 16: 96, 17: 97,
        19: 43, 23: 43, 25: 45, 28: 46, 33: 43, 34: 44, 36: 46, 37: 44, 39: 44, 55: 45,
    }
    actor_list = "data/g_akiha_selist.txt"
    original = FilePac(GAME / "0002.p").read(actor_list)
    # Preserve shared effects and the stock parser's encoding and line endings.
    def replace_voice(match):
        slot = int(match[1])
        if slot not in cues:
            return b""
        return match[1] + b" = vn_gakiha" + str(cues[slot]).encode("ascii")

    listing, count = re.subn(rb"(?m)^([0-9]+)[ \t]*=[ \t]*GAkiha_B2AA[0-9]+[^\r\n]*",
                             replace_voice, original, flags=re.I)
    if count != 49:
        raise ValueError(f"Unexpected G-Akiha voice table ({count} slots)")
    battle = profile / "battle"
    files = {battle / actor_list: listing}
    pack = Pack(react_folder / "06.p")
    for cue in sorted(set(cues.values())):
        name = f"GAKIHA{cue}.WAV"
        files[battle / "se/battle_se" / f"vn_gakiha{cue}.wav"] = pack.read(pack.entries[name])
    for path, data in files.items():
        path.parent.mkdir(exist_ok=True, parents=True)
        path.write_bytes(data)
    return list(files)


class ReActMedia(LocalMedia):
    def __init__(self, folder, target, root):
        from pefile import PE

        super().__init__(folder, target)
        self.react_exe = root / "react_ext/mbr.exe"
        with PE(root / "MELTYB~1_MB.EXE") as old, PE(self.react_exe) as react:
            size = ROUTE_COUNT * 32
            table = react.get_data(0x780F8, size)
            if table != old.get_data(ROUTE_TABLE, size):
                raise ValueError("Re-ACT story routes differ from the supported original")
        self.route_hash = sha256(table).hexdigest()
        self.routes = list(struct.iter_unpack("<16s4I", table))
        self.route_names = [record[0].split(b"\0", 1)[0].decode("ascii") for record in self.routes]
        self.route_by_name = {}
        for name, route in zip(self.route_names, self.routes):
            self.route_by_name.setdefault(name, route)
        self.react_stages = Pack(root / "react_ext/02.p")
        self.react_folder = root / "react_ext"
        self.react_music = Pack(HERE.parent / ".build/react-original/10.p")
        # mbr loads the supplement in music archive slot 2 and data00.p in slot 4.
        self.bgm.insert(0, self.react_music)

    def background_image(self, index, key):
        image = self.picture(key)
        if background_regions(index):
            self.embedded_backgrounds.add(key)
            return localize_background(index, image, self.picture)
        return image

    def loose_music_folders(self):
        return (self.react_folder / "bgm", *super().loose_music_folders())

    def outcomes(self, chapter):
        names = self.route_names
        _, win, loss, gate, unlocked = self.route_by_name[chapter]
        expected_gate, _ = STORY_UNLOCKS.get(chapter, (0, None))
        destinations = (win, loss, unlocked) if gate else (win, loss)
        if gate != expected_gate or any(index >= len(names) for index in destinations):
            raise ValueError(f"Unsupported route condition for {chapter}")
        return tuple(names[index] for index in destinations)

    @cached_property
    def masks(self):
        return Pack(self.react_folder / "00.p")

    @cached_property
    def host_stage(self):
        return FilePac(GAME / "0000.p")

    @cached_property
    def host_music(self):
        return FilePac(GAME / "0001.p")

    def masked_background_change(self, previous, target, frames, mask_id):
        mask = packed_picture(self.masks, f"EXFADE{mask_id:02}").convert("L")
        outgoing, incoming = (self.picture(f"BG{number:02}") for number in (previous, target))
        if outgoing.size != mask.size or incoming.size != mask.size:
            raise ValueError(f"Invalid EXFADE{mask_id:02} dimensions")
        for index in range(1, frames):
            threshold = (index * 512) // frames
            alpha = mask.point([max(0, min(255, threshold - value)) for value in range(256)])
            key = f"BG{previous:02}_{target:02}_fade{mask_id:02}_{index:02}"
            Image.composite(incoming, outgoing, alpha).save(self.path("backgrounds", key, "png"))
            yield key

    def export_story_credits(self):
        # MB.EXE 0x43D160 uses the same five paired sheets for every story ED.
        assets = Pack(self.folder / "data01.p")
        for suffix, filename in (("", "staff"), ("A", "glow")):
            path = self.path("credits", filename, "png")
            if path.exists():
                continue
            strip = Image.new("RGB", (512, 80 * 60))
            for page in range(5):
                sheet = packed_picture(assets, f"TRUE_ED{page:02}{suffix}").convert("RGB")
                if sheet.size != (512, 512):
                    raise ValueError("Unexpected story credits sheet dimensions")
                for row in range(16):
                    strip.paste(sheet.crop((0, row * 32, 512, row * 32 + 32)), (0, (page * 16 + row) * 60))
            strip.save(path)
        pack = self.bgm[-1]
        track = pack.entries["96.MP3"]
        self.export_audio("bgm", "mb96", lambda: pack.read(track))
        self.music_sources["mb96"] = {"archive": pack.path.name, "entry": track.name}
        return {"frames": 6900, "speed_hundredths": 80, "music": "mb96",
                "staff_tiles": 80, "textures": "data01.p/TRUE_ED00-04 and TRUE_ED00A-04A"}

    def stage_battle(self, profile, battle):
        if battle[1] == 16:
            export_gakiha_voices(profile, self.react_folder)
        stage, cue = battle[2:]
        stage_key = f"BG{stage:02}.DAT"
        # MB2002 data01.p/BG15_0.EX3 (15_3 Shiki vs Miyako, right after Miyako kicks Kohaku
        # into the wall) matches BG00_0.EX3 with Kohaku embedded in the right wall. Re-ACT
        # kept that stage as BG00.DAT and painted a Kohaku-less VS variant (BG15_0_N.BMP)
        # into BG15.DAT, so use BG00.DAT for Story Mode stage 15.
        donor_key = "BG00.DAT" if stage == 15 else stage_key
        stage_data = self.react_stages.read(self.react_stages.entries[donor_key])
        if not stage_data.startswith(b"bgmake\0"):
            raise ValueError(f"Unexpected Re-ACT stage format in {donor_key}")
        if stage == 7:
            stage_data = fit_bg07_fog(stage_data)
        host_stage = self.host_stage
        stage_entry = f"bg/{stage_key.lower()}"
        if stage != 1 and stage_entry in host_stage.entries and stage_data == host_stage.read(stage_entry):
            stage_source = {"archive": "0000.p", "entry": stage_entry,
                            "verified_against": f"{self.react_stages.path.name}/{donor_key}"}
        else:
            background = profile / "battle" / stage_entry
            background.parent.mkdir(parents=True, exist_ok=True)
            background.write_bytes(stage_data)
            stage_source = {"archive": self.react_stages.path.name, "entry": donor_key,
                            "output": background.relative_to(profile).as_posix()}
        # These are the host's venue tracks, not the original script cue numbers.
        host_music = self.host_music
        venues = {1: (1, "Encount", 5.305), 2: (2, "Elegant Summer", 4.675),
                  4: (4, "Fearless", 19.124), 5: (5, "Noble Mind", 0.0), 6: (6, "Stillness Dark", 0.0),
                  7: (7, "for Crimson Air", 8.306),
                  8: (8, "Midnight Raider", 1.309), 9: (9, "PE-RI-CA", 0.0),
                  10: (10, "The theme of Arcueid", 5.885), 13: (13, "The end of 1000 years", 5.335)}
        if stage in venues:
            slot, title, loop = venues[stage]
            host_entry = f"bgm/bgmme{slot:02}.ogg"
            if host_entry in host_music.entries:
                return slot, stage_source, {"archive": "0001.p", "entry": host_entry,
                                            "title": title, "loop_start_seconds": loop}
        packed = self.find_music(cue)
        if not packed:
            raise ValueError(f"Missing Re-ACT story battle cue {cue}")
        music_pack, item = packed
        recording = music_pack.read(item)
        music = profile / "battle/bgm" / f"bgmme{cue:02}.ogg"
        if not music.is_file():
            music.parent.mkdir(exist_ok=True)
            subprocess.run([get_ffmpeg_exe(), "-hide_banner", "-loglevel", "error", "-nostdin",
                            "-i", "pipe:0", "-c:a", "libvorbis", "-q:a", "6", str(music)],
                           input=recording, check=True)
        return cue, stage_source, {"archive": music_pack.path.name, "entry": item.name,
                                   "source_sha256": sha256(recording).hexdigest(),
                                   "output": music.relative_to(profile).as_posix(), "loop_start_seconds": 0}

    def provenance(self, stage, music):
        return {
            "route_table_sha256": self.route_hash,
            "story_archive": self.story.path.name,
            "music_lookup_order": [archive.path.name for archive in self.bgm],
            "battle_stage": stage,
            "battle_music": music,
            "react_source_files": {path.name: file_record(path) for path in
                                   (self.react_exe, self.react_stages.path, self.react_music.path)},
        }


def write_page_turn(path):
    atlas = FilePac(GAME / "0007.p").read("story/window/window01.dds")
    original = Image.open(BytesIO(atlas)).convert("RGBA")
    strip = Image.new("RGBA", (60, 22))
    for index, left in enumerate((441, 466, 492)):
        strip.paste(original.crop((left, 489, left + 20, 511)), (index * 20, 0))
    strip.save(path)


def write_original_title(source, ui):
    archive = Pack(source / "data01.p")

    def read(name):
        return Image.open(BytesIO(decode_image(archive.read(archive.entries[name]))))

    # The title artwork occupies the first 75 rows. Later rows are menu sprites.
    bounds = (0, 0, 512, 75)
    wordmark = read("TITLE.EX3").crop(bounds).convert("RGB")
    wordmark.putalpha(read("TITLE_M.EX3").crop(bounds).convert("L"))
    wordmark.save(ui / "title_logo.png")
    read("TITLE_BG.EX3").convert("RGB").save(ui / "title_background.png")
    return {
        "archive": archive.path.name,
        "entries": {"logo": ["TITLE.EX3", "TITLE_M.EX3"], "background": "TITLE_BG.EX3"},
    }


def write_story_font(path):
    from fontTools.ttLib import TTFont
    from fontTools.varLib.instancer import instantiateVariableFont
    from font_cn import DIALOGUE_WEIGHT
    from textures import CHINESE_FACE

    with TTFont(CHINESE_FACE) as source:
        # GDI+ uses a static instance, at the same weight used for MBAACC's bitmap font.
        font = instantiateVariableFont(source, {"wght": DIALOGUE_WEIGHT})
        # GDI+ can shape leading punctuation as Latin until the first Han
        # character. Use the face's centered ellipsis in all horizontal runs.
        gsub = font["GSUB"].table
        ellipsis = font.getBestCmap()[0x2026]
        horizontal = {i for feature in gsub.FeatureList.FeatureRecord
                      if feature.FeatureTag in ("locl", "pwid", "aalt")
                      for i in feature.Feature.LookupListIndex}
        for i in horizontal:
            for subtable in gsub.LookupList.Lookup[i].SubTable:
                table = getattr(subtable, "ExtSubTable", subtable)
                getattr(table, "mapping", {}).pop(ellipsis, None)
                getattr(table, "alternates", {}).pop(ellipsis, None)
        # GDI+ sometimes draws the repeated-dash ccmp ligatures as missing glyphs.
        # Keep the same individual glyph outlines and leave unrelated substitutions intact.
        glyphs = font.getBestCmap()
        for lookup in font["GSUB"].table.LookupList.Lookup:
            for subtable in lookup.SubTable:
                subtable = getattr(subtable, "ExtSubTable", subtable)
                ligatures = getattr(subtable, "ligatures", {})
                for dash in (0x2014, 0x2015):
                    ligatures.pop(glyphs[dash], None)
        font.save(path)


class Timeline:
    def __init__(self):
        self.nodes = []
        self.cues = {}
        self.background = ""
        self.music = ""
        self.choices = {}
        self.choice_jumps = {}
        self.chapter_titles = {}

    def cue(self, kind, *arguments):
        target = arguments[0] if kind in ("visibility", "portrait", "clear", "cleartext") else ""
        if kind == "visibility":
            target = arguments[:2]
        self.cues[kind, target] = arguments

    def write(self, chapter, line, *, duration=0, window="", text="", append=False, speaker="", suffix=""):
        key = f"mb{chapter}_{line}{suffix}"
        self.nodes.append((key, duration, window, text, append,
                           self.background, self.music, self.cues, speaker))
        self.background = ""
        self.music = ""
        self.cues = {}
        return key

    def write_actor_choice(self, chapter, line, window, text, labels, actors):
        choice = self.write(chapter, line, window=window, text=text)
        self.choices[choice] = []
        for number, (label, actor) in enumerate(zip(labels, actors), 1):
            self.cue("actor", actor)
            target = self.write(chapter, line, duration=1, suffix=f"_choice{number}")
            self.choices[choice].append((target, label))
        for target, _ in self.choices[choice]:
            self.choice_jumps[target] = len(self.nodes)

    def rows(self, terminal="-"):
        rows = []
        for index, (key, duration, window, body, append, background, music, cues, speaker) in enumerate(self.nodes):
            next_index = self.choice_jumps.get(key, index + 1)
            next_key = self.nodes[next_index][0] if next_index < len(self.nodes) else terminal
            options = self.choices.get(key, ())
            if options:
                next_key = ""
            if duration:
                fields = ("scene", key, next_key, duration, background, music)
            else:
                fields = ("page", key, next_key, speaker, body, "", background, music, "")
            rows.append("\t".join(map(str, fields)))
            if index in self.chapter_titles:
                rows.append(f"chapter-title\t{key}\t{self.chapter_titles[index]}")
            if window:
                rows.append(f"window\t{key}\t{window}\t{'append' if append else 'replace'}\tdefault")
            for (kind, _), values in cues.items():
                rows.append("\t".join(map(str, (kind, key, *values))))
            for target, label in options:
                rows.append(f"choice\t{key}\t{target}\t{label}")
        return rows


def compile_timeline(media, chapters, chinese, *, opening):
    timeline = Timeline()
    react = isinstance(media, ReActMedia)
    if not opening:
        for window in WINDOWS:
            timeline.cue("clear", window)
            timeline.cue("visibility", window, "window", "hide")
            timeline.cue("visibility", window, "portrait", "hide")
        timeline.cue("layer", "-")
        timeline.background = timeline.music = "-"
    banks = {}
    actor = [None] * len(WINDOWS)
    face_visible = [False] * len(WINDOWS)
    within_quote = [False] * len(WINDOWS)
    previous_chapter = None
    last_background = None
    boundary = None
    battle_rules = []
    for chapter, line, command, args, body in entries(media.story, chapters):
        if chapter != previous_chapter:
            chapter_entry = len(timeline.nodes)
            if react and chapter == "00":
                timeline.chapter_titles[chapter_entry] = "共通 · 序章"
            actor[:] = [None] * len(WINDOWS)
            face_visible[:] = [False] * len(WINDOWS)
            within_quote[:] = [False] * len(WINDOWS)
            previous_chapter = chapter
        if chapter not in STORY_BATTLES and command in ("MS", "BI", "BT"):
            boundary = {"opcode": command, "line": line, "args": args}
            break
        if command == "GW":
            media.dialogue(args[0])
        elif command == "WI":
            if tuple(args[1:]) != TEXT_WINDOWS[args[0]]:
                raise ValueError(f"{chapter}:{line}: unexpected Re-ACT window geometry {args}")
            timeline.cue("cleartext" if react else "clear", WINDOWS[args[0]])
            timeline.cue("visibility", WINDOWS[args[0]], "window", "show")
            within_quote[args[0]] = False
        elif command == "FI":
            if tuple(args[1:]) != PORTRAIT_WINDOWS[args[0]]:
                raise ValueError(f"{chapter}:{line}: unexpected Re-ACT portrait geometry {args}")
        elif command in ("WS", "FS"):
            if chapter == "15_3" and line in (251, 543) and command == "FS" and args == [11]:
                # Both original commands address face slot 11, outside the three drawn windows.
                continue
            kind = "window" if command == "WS" else "portrait"
            timeline.cue("visibility", WINDOWS[args[0]], kind, "show" if args[1] else "hide")
            if command == "FS":
                face_visible[args[0]] = bool(args[1])
        elif command == "GF":
            banks[args[0]] = args[1]
        elif command == "FC":
            window, bank, expression = args[:3]
            timeline.cue("portrait", WINDOWS[window], media.portrait(banks[bank], expression))
            if not face_visible[window]:
                timeline.cue("visibility", WINDOWS[window], "portrait", "show")
            face_visible[window] = True
            actor[window] = banks[bank]
        elif command in ("MD", "MP"):
            key = f"{chapter}_{line}"
            window = args[0]
            speaker = ""
            if react:
                origin = body.strip()
                quoted = origin.startswith("「") or (within_quote[window] and not origin.startswith("『"))
                within_quote[window] = quoted and not origin.endswith("」")
                if quoted and (chapter, line, window) == ("02", 1697, 1):
                    # Ciel speaks before her portrait is revealed on the following exchange.
                    speaker = SPEAKERS[2]
                elif quoted and window == 2 and (chapter, line) in (("07A", 1228), ("07B", 1217)):
                    # Shiki challenges TATARI while both face slots are explicitly hidden.
                    speaker = SPEAKERS[7]
                elif quoted and face_visible[window]:
                    speaker = dialogue_speaker(chapter, line, window, actor[window])
            if key in chinese:
                parts = narrow_latin(chinese.pop(key)).strip("|").split("|")
                padding = len(body) - len(body.lstrip("\u2028")) if window == 0 and (
                    chapter in ("07A", "07B", "11_1", "11_2", "12_1", "13B_1", "14A_2")
                    or chapter == "14B_1" and line == 297
                ) else 0
                body = "\u2028".join(part.strip() for part in parts).strip() or "　"
                if padding and (command == "MD" or chapter in ("07A", "07B", "11_1", "11_2", "12_1", "13B_1")):
                    body = "\u2028" * padding + body
            elif react:
                raise ValueError(f"Missing Re-ACT translation for {key}")
            timeline.write(chapter, line, window=WINDOWS[window], text=body,
                           append=command == "MP", speaker=speaker)
        elif command == "MS":
            if not (len(args) >= 4 and args[0] == 2 and 2 <= args[1] <= 4 and
                    args[1] == len(args) - 2 and all(0 <= actor < 255 for actor in args[2:])):
                raise ValueError(f"{chapter}:{line}: unsupported choice {args}")
            prompt, *labels = narrow_latin(chinese.pop(f"{chapter}_{line}")).split("|")
            if len(labels) != args[1] or not all((prompt, *labels)):
                raise ValueError(f"{chapter}:{line}: expected a translated prompt and {args[1]} labels")
            timeline.cue("visibility", WINDOWS[args[0]], "window", "show")
            timeline.write_actor_choice(chapter, line, WINDOWS[args[0]], prompt, labels, args[2:])
        elif command == "GB":
            index = args[0]
            if react and chapter == "09B_G" and index == 1:
                # This defeat script repeats the alley from 09A_G. Continue 09B in its silhouette city.
                index = 5
            if react and index in CHAPTER:
                timeline.chapter_titles[chapter_entry] = f"{CHAPTER_LETTER[index]} · {CHAPTER[index][1]}"
            if react and (chapter, line, index) == ("11_2", 326, 40) and "BG40.EX3" not in media.story.entries:
                # Re-ACT releases the outgoing surface after capturing the fade.
                # A failed load leaves the incoming slot empty over the dark canvas.
                index = 42
            background = media.background(index)
            timeline.background = background
            if last_background is not None:
                frames = (args[1] if len(args) > 1 else 0) or 60
                mode = args[2] if len(args) > 2 else 0
                if frames < 0 and react:
                    # Re-ACT stores zero transition frames for a negative GB duration.
                    timeline.write(chapter, line, duration=1)
                elif mode == 3 and react:
                    mask = args[3] if len(args) > 3 else 0
                    for frame, key in enumerate(media.masked_background_change(last_background, args[0], frames, mask), 1):
                        timeline.background = key
                        timeline.write(chapter, line, duration=1, suffix=f"_fade{frame}")
                    timeline.background = background
                    timeline.write(chapter, line, duration=1)
                elif react and mode == 10 and frames == 1:
                    # The Re-ACT transition dispatcher has no effect handler for mode 10.
                    timeline.write(chapter, line, duration=frames)
                else:
                    timeline.cue("fade", frames, mode)
                    timeline.write(chapter, line, duration=frames)
            last_background = index
        elif command == "EF":
            if react and len(args) == 2 and args[0] in (2, 3):
                # These legacy effect IDs have neither a timer initializer nor a draw handler in Re-ACT.
                continue
            effect, mode, frames = args
            if effect == 1 and mode in range(3) and frames > 0:
                timeline.cue("shake", mode)
                timeline.write(chapter, line, duration=frames)
                continue
            if effect != 0 or mode not in range(4):
                raise ValueError(f"{chapter}:{line}: unsupported screen effect {args}")
            tint = (0xFF000000 if mode % 2 else 0) | (0xFFFFFF if mode < 2 else 0)
            timeline.cue("screen", f"{tint:08X}")
            timeline.write(chapter, line, duration=max(1, frames))
        elif command == "GC":
            layer, identifier = args
            if layer != 0:
                raise ValueError(f"{chapter}:{line}: unsupported image layer {layer}")
            timeline.cue("layer", media.layer(identifier) if identifier >= 0 else "-")
            timeline.write(chapter, line, duration=30)
        elif command == "BP":
            if timeline.music:
                raise ValueError(f"{chapter}:{line}: overlapping music commands")
            timeline.music = media.music(args[0])
            timeline.write(chapter, line, duration=1)
        elif command == "BS":
            timeline.music = "-"
            gradual = bool(args and args[0])
            if gradual:
                timeline.cue("musicfade", "stop")
            timeline.write(chapter, line, duration=90 if gradual else 1)
        elif command == "SE":
            timeline.cue("sound", media.sound(args[0]))
            timeline.write(chapter, line, duration=1)
        elif command == "NS":
            banks.clear()
        elif command == "BI" and react:
            if battle_rules or len(args) != 3 or not 0 <= args[0] <= 9 or any(flag not in (0, 1) for flag in args[1:]):
                raise ValueError(f"{chapter}:{line}: unsupported battle rules {args}")
            battle_rules = args
        elif command == "BT":
            if tuple(args) != STORY_BATTLES[chapter][0]:
                raise ValueError(f"{chapter}:{line}: unknown host battle mapping {args}")
            if timeline.cues or timeline.background or timeline.music:
                timeline.write(chapter, line, duration=1)
            boundary = {"opcode": command, "line": line, "args": args}
            if battle_rules:
                boundary["rules"] = battle_rules
            break
        elif command == "RT":
            if not react or not chapter.endswith("_G") or args != [42] or timeline.cues or timeline.background or timeline.music:
                raise ValueError(f"{chapter}:{line}: unsupported death scene exit {args}")
            boundary = {"opcode": command, "line": line, "args": args}
            break
        elif command == "ED" and react and chapter in STORY_ENDINGS and args == [STORY_ENDINGS[chapter]]:
            boundary = {"opcode": command, "line": line, "args": args}
            break
        elif command != "ED":
            raise ValueError(f"{chapter}:{line}: unsupported opcode {command}")
    if boundary is None:
        raise ValueError(f"No battle boundary for {chapters}")
    return timeline, boundary


def prepare(source, profile, react_root=None):
    root = profile / "prologue"
    media = ReActMedia(source, root, react_root) if react_root else LocalMedia(source, root)
    chinese = (dict(row.split("\t", 1) for row in
                    (DATA / "react_opening_zh.tsv").read_text(encoding="utf-8").splitlines())
               if react_root else {})
    timeline, boundary = compile_timeline(media, ("00", "01"), chinese, opening=True)
    battle = boundary["args"]
    if chinese:
        raise ValueError(f"Unused Re-ACT opening translations: {sorted(chinese)}")
    summary = {"nodes": len(timeline.nodes), "unavailable_music": sorted(media.unavailable_music),
               "story_music_sources": media.music_sources}
    if react_root:
        cue, stage, music = media.stage_battle(profile, battle)
        battle = [*battle[:3], cue]
        summary["react_story"] = media.provenance(stage, music)
    opening_rows = [f"start\t{timeline.nodes[0][0]}", *timeline.rows()]
    write_instructions(root / "story.json", opening_rows)
    shutil.move(str(root / "ui"), str(profile / "ui"))
    routes = {}
    encounters = {}
    game_over = {}
    credits = {}
    shared_credits = None
    if react_root:
        write_page_turn(profile / "ui/page_turn.png")
        write_story_font(profile / "ui/story-font.ttf")
        summary["react_story"]["title"] = write_original_title(source, profile / "ui")
        media.target = profile
        chinese = dict(row.split("\t", 1) for row in
                       (DATA / "react_result_zh.tsv").read_text(encoding="utf-8").splitlines())
        for table in ("react_ciel_zh.tsv", "react_park_zh.tsv", "react_tatari_zh.tsv", "react_akiha_zh.tsv",
                      "react_route_c_zh.tsv", "react_route_c_endings_zh.tsv", "react_route_15_zh.tsv",
                      "react_route_08a_zh.tsv", "react_route_13a_zh.tsv", "react_route_07_zh.tsv",
                      "react_route_11_zh.tsv", "react_route_12_zh.tsv"):
            chinese.update(row.split("\t", 1) for row in (DATA / table).read_text(encoding="utf-8").splitlines())
        shared_route_translations(media.story, chinese)
        installed = dict.fromkeys(outcome for chapter in STORY_BATTLES for outcome in media.outcomes(chapter))
        # The original table never selects this byte-identical death-script alias.
        installed["08A_1_G"] = None
        for chapter in installed:
            route, end = compile_timeline(media, (chapter,), chinese, opening=False)
            routes[chapter] = route
            summary["react_story"].setdefault("continuations", {})[chapter] = {
                "source": f"data02.p/{chapter}.TXT",
                "entry": route.nodes[0][0],
                "dialogues": sum(bool(node[3]) for node in route.nodes),
            }
            report = summary["react_story"]["continuations"][chapter]
            if chapter in STORY_BATTLES:
                outcomes = media.outcomes(chapter)
                source_battle = end["args"]
                cue, host_stage, host_music = media.stage_battle(profile, source_battle)
                rules = end.get("rules")
                preset = [*source_battle[:3], cue]
                if rules:
                    preset.extend((rules[0] or 2, *rules[1:]))
                encounters[chapter] = (preset, outcomes)
                report["encounter"] = {**end, "stage": host_stage, "music": host_music, "outcomes": list(outcomes)}
                if chapter in STORY_UNLOCKS:
                    gate, prerequisites = STORY_UNLOCKS[chapter]
                    report["encounter"]["unlock"] = {"gate": gate, "requires": list(prerequisites), "victory": outcomes[2]}
            elif end["opcode"] == "RT":
                game_over[chapter] = f"mb{chapter}_{end['line']}"
                report["game_over"] = {**end, "entry": game_over[chapter]}
            elif end["opcode"] == "ED":
                if shared_credits is None:
                    shared_credits = media.export_story_credits()
                credits[chapter] = {"entry": f"mb{chapter}_{end['line']}", "code": end["args"][0], **shared_credits}
                report["credits"] = credits[chapter]
            else:
                report["next_unported_instruction"] = end
        if chinese:
            raise ValueError(f"Unused Re-ACT result translations: {sorted(chinese)}")
    write_battle(profile / "story.json", battle, routes, encounters, game_over, credits)
    if react_root:
        shutil.copyfile(DATA / "react_text_overrides.json", profile / "text.json")
        summary["react_story"]["embedded_background_text"] = sorted(media.embedded_backgrounds)
        from story_audio import story_levels
        summary["react_story"]["audio_reference_lufs"] = story_levels(profile, GAME)
    summary["unavailable_music"] = sorted(media.unavailable_music)
    return summary


def write_battle(path, battle, routes, encounters, game_over, credits):
    targets = [routes[chapter].nodes[0][0] for chapter in ("02", "03")] if routes else ["chapter02", "chapter03"]
    rows = [
        ("layout", "react" if routes else "stacked"),
        ("start", "first_battle"),
        ("battle", "first_battle", *targets, "interrupted", *battle),
        ("page", "interrupted", "first_battle", "", "对局中断。确认后可重试。", "", "", "", ""),
    ]
    if routes:
        rows.insert(0, ("# Re-ACT story profile",))
        rows.append(("save-namespace", REACT_SAVE_NAMESPACE))
    else:
        rows.extend((
            ("page", "chapter02", "-", "", "胜利，进入分支 02。", "", "", "", ""),
            ("page", "chapter03", "-", "", "失败，进入分支 03。", "", "", "", ""),
        ))
    for chapter, (preset, outcomes) in encounters.items():
        _, battle_id, retry_id = STORY_BATTLES[chapter]
        win, loss, *unlocked = [routes[target].nodes[0][0] for target in outcomes]
        rows.extend((
            ("battle", battle_id, win, loss, retry_id, *preset),
            ("page", retry_id, battle_id, "", "对局中断。确认后可重试。", "", "", "", ""),
            ("window", retry_id, "lower", "replace", "default"),
            ("visibility", retry_id, "lower", "window", "show"),
            ("visibility", retry_id, "lower", "portrait", "hide"),
        ))
        if unlocked:
            first, *others = STORY_UNLOCKS[chapter][1]
            rows.append(("battle-unlock", battle_id, first, unlocked[0], *others))
    text = ["\t".join(map(str, row)) for row in rows]
    text.extend(f"gameover\t{node}" for node in game_over.values())
    for roll in credits.values():
        text.append("\t".join(str(value) for value in ("story-credits", roll["entry"], roll["frames"],
                    roll["speed_hundredths"], roll["music"])))
    for chapter, titles in ENDING_TITLES.items():
        if chapter in credits:
            text.append("\t".join(("ending-title", credits[chapter]["entry"], *titles)))
    for chapter, route in routes.items():
        terminal = STORY_BATTLES[chapter][1] if chapter in encounters else game_over.get(chapter, "-")
        if chapter in credits:
            terminal = credits[chapter]["entry"]
        text.extend(route.rows(terminal=terminal))
    write_instructions(path, text)


def write_instructions(path, rows):
    instructions = [row.split("\t") for row in rows if row and not row.startswith("#")]
    path.write_text(json.dumps({"instructions": instructions}, ensure_ascii=False, indent=1) + "\n", encoding="utf8")


def file_record(path):
    return {"bytes": path.stat().st_size, "sha256": digest(path)}


def package_files(profile):
    return {
        path.relative_to(profile).as_posix(): file_record(path)
        for path in sorted(profile.rglob("*"))
        if path.is_file() and path != profile / "manifest.json"
    }


def export_package(source, output, react_root=None):
    if output.exists():
        raise FileExistsError(f"The package destination already exists: {output}")
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix=".opening-", dir=output.parent) as temporary:
        profile = Path(temporary) / "profile"
        profile.mkdir()
        summary = prepare(source, profile, react_root)
        archives = (*SOURCE_ARCHIVES, "data01.p") if react_root else SOURCE_ARCHIVES
        manifest = {
            "schema": PACKAGE_SCHEMA,
            "chapters": ["00", "01", *summary.get("react_story", {}).get("continuations", {})],
            "entry": "prologue/story.json",
            "handoff": "first_battle",
            "result_branches": {"win": "02", "lose": "03"},
            "source_archives": {name: file_record(source / name) for name in archives},
            **summary,
            "files": package_files(profile),
        }
        (profile / "manifest.json").write_text(
            json.dumps(manifest, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
        profile.rename(output)
    return summary


def verify_package(profile):
    manifest = json.loads((profile / "manifest.json").read_text(encoding="utf-8"))
    files = manifest["files"]
    if (manifest["schema"] != PACKAGE_SCHEMA or manifest["entry"] != "prologue/story.json" or
            not {"story.json", "prologue/story.json"}.issubset(files) or files != package_files(profile)):
        raise ValueError(f"The VN package manifest does not match its files: {profile}")
    return manifest


def run_profile(profile, checker):
    if checker:
        command = [str(checker.resolve()), str(profile), "--local-opening"]
        return subprocess.run(command).returncode
    env = dict(os.environ, MBAACC_VN_PROFILE=str(profile))
    env.pop("MBAACC_EX_TEST", None)
    env.pop("MBAACC_VN_TEST", None)
    game = GAME
    return subprocess.run([str(game / "MBAA.exe")], cwd=game, env=env).returncode


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="Original directory containing data00.p and data02.p")
    parser.add_argument("--react", action="store_true", help="Use the local Re-ACT story loader and battle assets")
    parser.add_argument("--check", type=Path, help="Run an offline checker instead of starting the game")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--export", type=Path, help="Write an independent VN profile and manifest")
    mode.add_argument("--package", type=Path, help="Read an exported VN profile")
    args = parser.parse_args()
    if args.package:
        if args.source or args.react:
            parser.error("--package reads only the exported profile")
        profile = args.package.resolve()
        verify_package(profile)
        return run_profile(profile, args.check)
    source = args.source
    root = None
    if source is None or args.react:
        path = HERE.parent / ".build" / "original-path.txt"
        root = Path(path.read_text(encoding="utf-8-sig").strip())
    if source is None:
        source = root / "mb2002_iso" / "MeltyBlood"
    react_root = root if args.react else None
    source = source.resolve()
    if args.export:
        profile = args.export.resolve()
        summary = export_package(source, profile, react_root)
        print(f"Exported {summary['nodes']} story and scene nodes to {profile}", flush=True)
        return run_profile(profile, args.check) if args.check else 0
    with TemporaryDirectory(prefix="MBAACC-VN-") as directory:
        profile = Path(directory)
        summary = prepare(source, profile, react_root)
        print(f"Opening loaded from local archives: {summary['nodes']} story and scene nodes.", flush=True)
        return run_profile(profile, args.check)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (OSError, UnicodeError, ValueError, struct.error, subprocess.SubprocessError) as exc:
        sys.exit(f"Could not load the local opening: {exc}")
