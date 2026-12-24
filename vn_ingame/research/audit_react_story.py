"""Inventory the installed Re-ACT loader's legacy story sources and resource calls."""

from collections import Counter
from argparse import ArgumentParser
from hashlib import sha256
import json
from pathlib import Path
import re
import sys
from zipfile import ZipFile
from PIL import Image, ImageChops

from mb2002_catalog import BASE, ROUTE_COUNT, Pack, iso_files, route_target

sys.path.insert(0, str(BASE / "vn_ingame"))
from local_opening import DATA, HERE, ReActMedia, entries, packed_picture, shared_route_translations, verify_package
from background_text import regions as background_regions
from arcade_stages import fit_bg07_fog
from story_lore import TERMS, TATARI_SOURCE


def locate_story_resources(root, media):
    react_assets = {}
    for path in sorted(media.react_folder.glob("*.p")):
        if path == media.react_stages.path:
            react_assets[path.name] = media.react_stages
        elif path.name == "00.p":
            react_assets[path.name] = media.masks
        else:
            react_assets[path.name] = Pack(path)
    chapters = sorted(key[:-4] for key in media.story.entries if key.endswith(".TXT"))
    if len(chapters) != ROUTE_COUNT:
        raise ValueError("The Re-ACT story namespace must contain the expected 59 chapters")
    names = media.route_names
    if sorted(names) != chapters:
        raise ValueError("Source chapter files and route table differ")
    routes = {name: {"advance_or_win": route_target(win, names), "loss": route_target(loss, names),
                     "special_condition": {"id": gate, "destination": route_target(target, names)} if gate else None}
              for name, (_, win, loss, gate, target) in zip(names, media.routes)}
    host_stages = media.host_stage
    stage_sources = {}
    translations = {}
    for table in sorted(DATA.glob("react_*_zh.tsv")):
        for row in table.read_text(encoding="utf-8-sig").splitlines():
            key, text = row.split("\t", 1)
            if key in translations:
                raise ValueError(f"Duplicate translation in {table.name}: {key}")
            translations[key] = text
    shared_route_translations(media.story, translations)
    corrections = json.loads((DATA / "react_text_overrides.json").read_text(encoding="utf8"))
    overrides = {key.removeprefix("mb"): text for key, text in corrections.items()}
    if overrides.keys() - translations.keys():
        raise ValueError("Text corrections reference unknown translated lines")
    translations.update(overrides)
    terminology = []

    def story_blob(key, registered):
        registered.add(key)
        return key in media.story.entries

    result = {}
    source_endings, source_dialogue, fade_uses = {}, set(), {}
    unsupported_opcodes = Counter()
    all_expressions = set()
    for chapter in chapters:
        assets = set()
        banks = {}
        unresolved = []
        bgm_calls = []
        operations = Counter()
        branches = []
        portraits = []
        for _, line, op, args, body in entries(media.story, (chapter,)):
            operations[op] += 1
            paths = []
            key = f"{chapter}_{line}"
            if op in ("MD", "MP", "MS"):
                source_dialogue.add("mb" + key)
            elif op == "ED" and args and args[0]:
                source_endings[chapter] = ("mb" + key, args[0])
            elif chapter == "14A_2" and op == "GB" and len(args) >= 3 and args[2] == 3:
                fade_uses.setdefault(args[0], []).append(args)
            if body and key in translations:
                for source, variant, standard in TERMS:
                    if source in body and re.search(variant, translations[key]):
                        terminology.append({"line": key, "source_term": source, "preferred": standard})
                if TATARI_SOURCE.search(body) and (
                        "ＴＡＴＡＲＩ" in translations[key] or
                        ("TATARI" not in translations[key] and re.search(r"祸祟|(?<!作)祟", translations[key]))):
                    terminology.append({"line": key, "source_term": "TATARI", "preferred": "TATARI"})
            if op in ("MS", "BI", "BT", "RT", "ED"):
                row = {"line": line, "opcode": op, "args": args}
                if op == "MS":
                    row["option_text_rows"] = len(body.split("\u2028")) - 1
                if op == "BT":
                    row["uses_previous_player"] = args[0] == 255
                    stage_sources.setdefault(args[2], "BG00.DAT" if args[2] == 15 else f"BG{args[2]:02}.DAT")
                branches.append(row)
            if not re.fullmatch(r"[A-Z]{2}", op):
                unsupported_opcodes[op] += 1
            elif op == "GW":
                paths = [f"WINDOW{args[0]:02}{suffix}.EX3" for suffix in ("", "_M")]
            elif op == "GB":
                paths = [f"BG{args[0]:02}.EX3"]
            elif op == "GC" and args[1] >= 0:
                paths = [f"CHARA{args[1]:02}{suffix}.EX3" for suffix in ("", "_M")]
            elif op == "SE":
                paths = [f"S{args[0]:02}.WAV"]
            elif op == "GF":
                banks[args[0]] = args[1]
                paths = [f"FACE{args[1]:02}_00{suffix}.EX3" for suffix in ("", "_M")]
            elif op == "FC":
                slot, expression = args[1:3]
                bank = banks[slot]
                atlas, cell = divmod(expression, 12)
                paths = [f"FACE{bank:02}_{atlas:02}{suffix}.EX3" for suffix in ("", "_M")]
                portraits.append({"line": line, "window": args[0], "bank": bank, "expression": expression,
                                  "atlas": paths[0], "mask": paths[1], "cell": cell})
                all_expressions.add((bank, expression))
            elif op in ("BP", "BT"):
                cue = args[0] if op == "BP" else args[3]
                track = media.find_music(cue)
                loose = [folder / f"{cue:02}.wav" for folder in media.loose_music_folders()]
                files = [str(path) for path in loose if path.is_file()]
                bgm_calls.append({"line": line, "opcode": op, "cue": cue,
                                  "archive": track[0].path.name if track else None,
                                  "entry": track[1].name if track else None, "loose_sources": files})
                if not track and not files:
                    unresolved.append({"line": line, "cue": cue, "opcode": op})
            for key in paths:
                if not story_blob(key, assets):
                    unresolved.append({"line": line, "entry": key, "opcode": op})
        result[chapter] = {
            "script": f"{chapter}.TXT",
            "sha256": sha256(media.story.read(media.story.entries[f"{chapter}.TXT"])).hexdigest(),
            "operations": operations, "story_asset_refs": sorted(assets),
            "music_calls": bgm_calls, "unresolved": unresolved, "control_points": branches,
            "route_table": routes[chapter], "portrait_calls": portraits,
        }
    names = set(media.story.entries)
    overlap = {label: sorted(names & set(pack.entries)) for label, pack in react_assets.items()}
    rom = media.react_exe.read_bytes()
    templates = [ext for ext in ("MP3", "WAV", "OGG") if b".\\bgm\\%02d." + ext.lower().encode() in rom]
    zero = media.react_music.read(media.react_music.entries["00"])
    original_zero = media.bgm[-1].read(media.bgm[-1].entries["00"])
    audio_paths = re.compile(r"(?:^|/)00\.(mp3|wav|ogg)$", re.I)
    original_iso = root / "mb2002_iso/MELTY_BLOOD.ISO"
    react_iso = root / "react_iso/react.iso"
    zero_in_iso = {path.name: [name for name in iso_files(path) if audio_paths.search(name)]
                   for path in (original_iso, react_iso)}
    extra_zip = Path(r"G:\Downloads\Melty_Blood_Re_ACT_Win_ISO_EN.zip")
    if extra_zip.is_file():
        with ZipFile(extra_zip) as archive:
            iso_member, = (name for name in archive.namelist() if name.lower().endswith(".iso"))
            digest = sha256()
            with archive.open(iso_member) as stream:
                for block in iter(lambda: stream.read(1024 * 1024), b""):
                    digest.update(block)
        with react_iso.open("rb") as stream:
            actual = sha256()
            for block in iter(lambda: stream.read(1024 * 1024), b""):
                actual.update(block)
        if actual.hexdigest() != digest.hexdigest():
            raise ValueError("The local extracted Re-ACT disc differs from the available ZIP")
    stages = {}
    for stage, key in sorted(stage_sources.items()):
        entry = media.react_stages.entries.get(key)
        donor = media.react_stages.read(entry) if entry else None
        host_key = f"bg/{key.lower()}"
        stock = host_stages.read(host_key) if host_key in host_stages.entries else None
        extra_path = BASE / "extra" / host_key
        extra = extra_path.read_bytes() if extra_path.is_file() else None
        stages[stage] = {"react_archive": media.react_stages.path.name if entry else None,
                         "react_entry": key if entry else None,
                         "react_bgmake": bool(donor and donor.startswith(b"bgmake\0")),
                         "stock_entry": host_key if stock else None,
                         "stock_identical": donor == stock if donor and stock else None,
                         "extra_entry": host_key if extra else None,
                         "extra_identical": donor == extra if donor and extra else None}
    return {
        "route_table_sha256": media.route_hash,
        "react_archive_story_name_overlap": overlap,
        "native_bgm_filename_extensions": templates,
        "zero_named_media_in_disc_images": zero_in_iso,
        "react_10_p_00": {"sha256": sha256(zero).hexdigest(), "matches_mb_dat_container": zero == original_zero},
        "unsupported_opcode_tokens": unsupported_opcodes,
        "chapters": result, "battle_stage_sources": stages, "terminology_findings": terminology,
        "text_override_count": len(overrides), "source_portrait_expressions": len(all_expressions),
    }, source_endings, source_dialogue, fade_uses


def main():
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--profile", type=Path, default=HERE / "packages/react-story-opening")
    parser.add_argument("--output", type=Path, default=BASE / ".build/react-story-sources.json")
    args = parser.parse_args()
    root = Path((BASE / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    media = ReActMedia(root / "mb2002_iso/MeltyBlood", BASE / ".build", root)
    report, source_endings, source_dialogue, fade_uses = locate_story_resources(root, media)
    profile = args.profile
    manifest = verify_package(profile)
    credits = {}
    artwork_pack = Pack(media.folder / "data01.p")
    for suffix, filename in (("", "staff"), ("A", "glow")):
        with Image.open(profile / "credits" / f"{filename}.png") as strip:
            if strip.size != (512, 4800):
                raise ValueError("Incorrect original staff roll dimensions")
            for page in range(5):
                sheet = packed_picture(artwork_pack, f"TRUE_ED{page:02}{suffix}").convert("RGB")
                for row in range(16):
                    y = (page * 16 + row) * 60
                    if strip.crop((0, y, 512, y+32)).tobytes() != sheet.crop((0, row*32, 512, row*32+32)).tobytes():
                        raise ValueError(f"Incorrect story credits tile: {filename}/{page}/{row}")
    if manifest["story_music_sources"]["mb96"] != {"archive":"data00.p", "entry":"96.MP3"}:
        raise ValueError("Incorrect story ending music archive")
    installed_endings = {}
    for chapter, branch in manifest["react_story"]["continuations"].items():
        roll = branch.get("credits")
        if roll:
            installed_endings[chapter] = (roll["entry"], roll["code"])
            if "actors" in roll or (roll["frames"], roll["speed_hundredths"], roll["music"]) != (6900, 80, "mb96"):
                raise ValueError(f"Incorrect original story roll: {chapter}")
            credits[roll["entry"]] = ["6900", "80", "mb96"]
    if installed_endings != source_endings:
        raise ValueError("Story ending nodes or codes differ from the original chapters")
    script_credits = {}
    ending_titles = []
    packaged_dialogue = set()
    installed_portraits = 0
    embedded = set()
    fade_frames = 0
    masks = {}
    for part in (profile, profile / "prologue"):
        keys = set()
        for fields in json.loads((part / "story.json").read_text(encoding="utf8"))["instructions"]:
            if fields[0] == "portrait" and fields[3] != "-":
                keys.add(fields[3])
            if fields[0] == "story-credits":
                script_credits[fields[1]] = fields[2:]
            if fields[0] in ("credits-actor", "credits"):
                raise ValueError("Arcade credits in the main story")
            if fields[0] == "ending-title":
                ending_titles.append(fields[1])
            if fields[0] == "page" and fields[4] and fields[1].startswith("mb"):
                packaged_dialogue.add(fields[1])
        for key in sorted(keys):
            match = re.fullmatch(r"face(\d+)_(\d+)", key)
            if not match:
                raise ValueError(f"Unknown story portrait key: {key}")
            bank, expression = map(int, match.groups())
            atlas, cell = divmod(expression, 12)
            original = media.picture(f"FACE{bank:02}_{atlas:02}", masked=True)
            x, y = cell % 4 * 128, cell // 4 * 172
            with Image.open(part / "portraits" / f"{key}.png") as exported:
                if (exported.size != (128, 172) or
                        exported.convert("RGBA").tobytes() != original.crop((x, y, x + 128, y + 172)).tobytes()):
                    raise ValueError(f"Installed story portrait differs from source cell: {key}")
            installed_portraits += 1
        for path in sorted((part / "backgrounds").glob("BG*.png")):
            fade = re.fullmatch(r"BG(\d+)_(\d+)_fade(\d+)_(\d+)", path.stem)
            if fade:
                before, after, effect, frame = map(int, fade.groups())
                uses = fade_uses.get(after, ())
                if len(uses) != 1 or not 1 <= frame < uses[0][1]:
                    raise ValueError(f"Unexpected transition frame: {path}")
                if effect not in masks:
                    masks[effect] = packed_picture(media.masks, f"EXFADE{effect:02}").convert("L")
                mask = masks[effect]
                level = frame * 512 // uses[0][1]
                reveal = Image.frombytes("L", mask.size, bytes(max(0, min(255, level - value)) for value in mask.tobytes()))
                expected = Image.composite(media.picture(f"BG{after:02}"), media.picture(f"BG{before:02}"), reveal)
                with Image.open(path) as installed:
                    if installed.convert("RGB").tobytes() != expected.tobytes():
                        raise ValueError(f"Transition frame differs from source imagery: {path}")
                fade_frames += 1
                continue
            original = media.picture(path.stem)
            with Image.open(path) as installed:
                delta = ImageChops.difference(original, installed.convert("RGB"))
            allowed = background_regions(int(path.stem[2:]))
            if allowed:
                if not delta.getbbox():
                    raise ValueError(f"Installed background is missing embedded text: {path}")
                embedded.add(path.stem)
                for area in allowed:
                    delta.paste((0, 0, 0), area)
            if delta.getbbox():
                raise ValueError(f"Installed background changed outside the lettering: {path}")
    if script_credits != credits or len(credits) != 8:
        raise ValueError("Installed credits differ from the package manifest")
    original_order = [21, 23, 26, 28, 30, 32, 34, 36]
    route_names = media.route_names
    continuations = manifest["react_story"]["continuations"]
    expected_order = [continuations[route_names[index]]["credits"]["entry"] for index in original_order
                      if route_names[index] in continuations]
    if ending_titles and ending_titles != expected_order:
        raise ValueError("Ending list differs from original Re-ACT route order")
    if embedded != set(manifest["react_story"]["embedded_background_text"]):
        raise ValueError("Embedded text differs from the package manifest")
    verified_battle_stages = []
    for path in sorted((profile / "battle/bg").glob("bg*.dat")):
        stage_num = int(path.stem[2:])
        donor_key = "BG00.DAT" if stage_num == 15 else f"BG{stage_num:02}.DAT"
        expected = media.react_stages.read(media.react_stages.entries[donor_key])
        if stage_num == 7:
            expected = fit_bg07_fog(expected)
        if path.read_bytes() != expected:
            raise ValueError(f"Installed battle stage differs from {donor_key}: {path}")
        verified_battle_stages.append({"file": path.name, "donor": donor_key, "sha256": sha256(expected).hexdigest()})
    if not any(item["file"] == "bg15.dat" and item["donor"] == "BG00.DAT" for item in verified_battle_stages):
        raise ValueError("Missing Kohaku-in-wall battle stage override for 15_3 (battle/bg/bg15.dat -> BG00.DAT)")
    report["installed_opening"] = {
        "chapters": manifest["chapters"],
        "verified_portrait_files": installed_portraits,
        "embedded_background_text": sorted(embedded),
        "verified_masked_fade_frames": fade_frames,
        "verified_credits": sorted(credits),
        "ending_list": ending_titles,
        "dialogue_coverage": {
            "source": len(source_dialogue),
            "installed": len(packaged_dialogue & source_dialogue),
            "missing": sorted(source_dialogue - packaged_dialogue),
        },
        "partial_chapter_boundaries": {
            chapter: item["next_unported_instruction"]
            for chapter, item in manifest.get("react_story", {}).get("continuations", {}).items()
            if "next_unported_instruction" in item
        },
    }
    args.output.write_text(json.dumps(report, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    print(f"Audited {len(report['chapters'])} source chapters, {installed_portraits} installed portraits, "
          f"and {len(embedded)} backgrounds with embedded lettering")
    for chapter, values in report["chapters"].items():
        for row in values["unresolved"]:
            print(chapter, row)


if __name__ == "__main__":
    main()
