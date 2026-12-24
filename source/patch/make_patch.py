"""v2 entry point. Keep the original private builder available for archival work."""

import sys

sys.dont_write_bytecode = True


def main():
    from build_v2_release import main as assemble
    assemble()


if __name__ == "__main__" and "--legacy" not in sys.argv[1:]:
    main()
    raise SystemExit(0)

import argparse
from hashlib import sha256
import json
from pathlib import Path
import re
import struct
from tempfile import TemporaryDirectory

from asset_io import DATA, MOD, STOCK_EXE, digest, load_translations, read_json
from drama_menu import RADIO_EPISODES, drama_catalog, drama_menu_items
from filepac import FilePac
import prepare_stage_titles
from font_cn import BitmapFont, ChineseEncoding
from latin_text import DialogueLatin, narrow_latin, verify_carriers
from build_v2_release import GAME, require_files
from command_textures import BADGES, SMALL_CONDITIONS, build_apm_cards, build_command_conditions, command_fonts
import extra_text
from preview_text import build_preview_cards
import legacy_stories
import story
import story_lore
import textures
import ui_textures
from ui_labels import BINDING_ACTIONS, GBK_STRINGS, LABELS, SETTINGS_VALUES, TRAINING_VALUES


BOSS_RUSH_MENU_LABEL = ("ARCADE_BOSS_RUSH", "AA头目连战模式")
MENU_LINE = re.compile(rb"^([ \t]*[^=/\r\n]+?[ \t]*=[ \t]*)(.*)$")
PLACEHOLDER = re.compile(rb"%(?:[0-9.\-+]*[diufgs]|%)|\\@[A-Z]+@<[^>]*>")


def lock_menu_text(raw, values, section=None, extra_keys=()):
    consumed = set()
    lines = []
    enabled = section is None
    for line in raw.splitlines(keepends=True):
        body = line.rstrip(b"\r\n")
        eol = line[len(body):]
        if body.startswith(b"[") and section is not None:
            enabled = body == section
        parsed = MENU_LINE.match(body) if enabled else None
        if parsed:
            key = parsed[1].split(b"=", 1)[0].strip().decode("ascii", "replace")
            if key in values:
                translation = narrow_latin(values[key])
                new = translation.encode("gbk")
                if PLACEHOLDER.findall(parsed[2]) != PLACEHOLDER.findall(new):
                    raise ValueError(f"control tokens changed in {key}")
                if section is None and parsed[2].decode("cp932").count(r"\n") != translation.count(r"\n"):
                    raise ValueError(f"menu line breaks changed in {key}")
                consumed.add(key)
                line = parsed[1] + new + eol
            elif key == "Name" and section is None:
                line = parsed[1] + textures.MENU_FACE_NAME.encode("ascii") + eol
        lines.append(line)
    for key in extra_keys:
        if key in values and key not in consumed:
            lines.append(f"{key} = {narrow_latin(values[key])}\r\n".encode("gbk"))
            consumed.add(key)
    if consumed != values.keys():
        raise ValueError(f"missing menu keys {sorted(values.keys() - consumed)}")
    return b"".join(lines)


def build_menu_atlas(graphics, drama_labels):
    labels = dict.fromkeys(chinese for _, chinese in LABELS.values())
    for _, chinese in legacy_stories.STORY_SUBMENU_LABELS:
        labels.setdefault(chinese, None)
    labels.update(dict.fromkeys((*SETTINGS_VALUES.values(), *BINDING_ACTIONS.values(), *TRAINING_VALUES.values())))
    labels.setdefault(BOSS_RUSH_MENU_LABEL[1], None)
    labels.update(dict.fromkeys(drama_labels.values()))
    return textures.menu_label_atlas(
        ui_textures.classic_name_tags(graphics.read(textures.MENU_ATLAS)), labels)


def make_header(archives, exe, sprites, revision, albums, drama_labels):
    labels = []
    pages = {
        0x028000, 0x029000, 0x039000, 0x06E000, 0x06F000, 0x073000, 0x074000, 0x07A000, 0x07B000,
        0x07E000, 0x082000, 0x084000, 0x085000, 0x086000, 0x088000, 0x089000, 0x08A000, 0x08B000,
        0x090000, 0x094000, 0x09F000, 0x0A2000, 0x0A4000, 0x0A7000, 0x0A8000, 0x0B8000, 0x0CB000,
        0x0CD000, 0x0DA000, 0x0DD000, 0x0DF000, 0x0E0000, 0x0E2000, 0x0E5000, 0x0E6000,
        0x0EF000, 0x0F3000, 0x0F6000, 0x0FA000, 0x102000, 0x103000, 0x104000, 0x108000,
        0x10F000, 0x110000, 0x114000, 0x115000, 0x116000, 0x117000, 0x119000, 0x11F000,
        0x16B000,
    }
    sprite_ids = {label: index for index, label in enumerate(sprites)}
    pages.update((0x183000, 0x186000, 0x188000, 0x189000))  # Settings and training draw slots
    for address, (before, chinese) in LABELS.items():
        rva = address - 0x400000
        offset = rva - 0x1000 + 0x400
        if struct.unpack_from("<I", exe, offset)[0] != before:
            raise ValueError(f"unexpected menu operand at {address:#x}")
        token = bytes((0x1F,)) + f"{sprite_ids[chinese]:03}".encode("ascii")
        encoded = "".join(fr"\x{b:02x}" for b in token)
        labels.append(f'    {{0x{rva:06X}, 0x{before:08X}, "{encoded}"}},')
        pages.add(rva & ~0xFFF)
    for address, (before, chinese) in GBK_STRINGS.items():
        rva = address - 0x400000
        offset = rva - 0x1000 + 0x400
        if struct.unpack_from("<I", exe, offset)[0] != before:
            raise ValueError(f"unexpected GBK string operand at {address:#x}")
        raw_gbk = narrow_latin(chinese).encode("gbk")
        encoded = "".join(fr"\x{b:02x}" for b in raw_gbk)
        labels.append(f'    {{0x{rva:06X}, 0x{before:08X}, "{encoded}"}},')
        pages.add(rva & ~0xFFF)
    extra_tokens = []
    for key, chinese in (*legacy_stories.STORY_SUBMENU_LABELS, BOSS_RUSH_MENU_LABEL, *drama_labels.items()):
        token = bytes((0x1F,)) + f"{sprite_ids[chinese]:03}".encode("ascii")
        encoded = "".join(fr"\x{b:02x}" for b in token)
        extra_tokens.append((key, encoded))
    drama_albums = ["constexpr drama::Album kDramaAlbums[] = {"]
    drama_chapters = ["constexpr drama::Chapter kDramaChapters[] = {"]
    first = 0
    for disc, album in enumerate(albums):
        album_id = album["id"]
        page = "DRAMA_" + album_id.upper()
        count = len(album["chapters"])
        drama_albums.append(f'    {{k{page}Token, "{page}", {first}, {count}}},')
        for number in range(1, count + 1):
            action = f"{page}_{number:02}"
            path_value = json.dumps(f"{album_id}/{number:02}")
            drama_chapters.append(f'    {{k{action}Token, "{action}", L{path_value}, {disc}}},')
        first += count
    for i in range(1, len(RADIO_EPISODES) + 1):
        action = f"DRAMA_RADIO_{i:02}"
        drama_chapters.append(f'    {{k{action}Token, "{action}", L"radio/{i:02}", {len(albums)}, true}},')
    drama_albums.append("};")
    drama_albums.append(f'constexpr drama::Album kRadioAlbum = {{kDRAMA_RADIOToken, "DRAMA_RADIO", {first}, {len(RADIO_EPISODES)}}};')
    drama_chapters.append("};")
    alias_tables = []
    for name, table in (("SettingsValues", SETTINGS_VALUES), ("BindingActions", BINDING_ACTIONS),
                        ("TrainingValues", TRAINING_VALUES)):
        alias_tables.append(f"constexpr MenuTextAlias k{name}[] = {{")
        for key, value in sorted(table.items()):
            alias_tables.append(f'    {{"{key}", "\\x1f" "{sprite_ids[value]:03}"}},')
        alias_tables.append("};")
    lines = [
        "// Generated from the supported stock MBAA.exe and localized archive sizes.",
        "constexpr DWORD kTimeStamp = 0x586E1804;",
        "constexpr DWORD kImageSize = 0xF3E000;",
        "constexpr DWORD kEntryPoint = 0x130982;",
        f"constexpr DWORD kExeSize = {len(exe)};",
        f'constexpr wchar_t kPackDirectory[] = L"packs\\\\{revision}\\\\";',
        "constexpr Archive kArchives[] = {",
        *(f'    {{L"{name}", {stock}, {patched}}},' for name, stock, patched in archives),
        "};",
        "constexpr Label kLabels[] = {",
        *labels,
        "};",
        *(f'constexpr char k{key}Token[] = "{encoded}";' for key, encoded in extra_tokens),
        *drama_albums,
        *drama_chapters,
        f"constexpr int kMenuLineHeight = {textures.MENU_LINE_HEIGHT};",
        f"constexpr int kMenuTextureScale = {textures.MENU_TEXTURE_SCALE};",
        "constexpr LabelSprite kLabelSprites[] = {",
        *(f"    {{{x}, {y}, {width}}}," for x, y, width in sprites.values()),
        "};",
        *alias_tables,
        "constexpr PatchSection kSections[] = {",
        *(f"    {{0x{page:06X}, 0x1000}}," for page in sorted(pages)),
        "};",
    ]
    path = MOD / ".build" / "runtime_patch.inc"
    path.parent.mkdir(exist_ok=True)
    path.write_text("\n".join(lines) + "\n", encoding="ascii")


def legacy_main():
    p = argparse.ArgumentParser(allow_abbrev=False)
    p.add_argument("--legacy", action="store_true", required=True,
                   help="Explicitly opt into the old private shadow archive workflow")
    p.add_argument("--game", type=Path, default=GAME,
                   help="Steam game directory containing MBAA.exe and the stock archives")
    p.add_argument("--draft", type=Path, default=DATA / "story_generated.jsonl")
    p.add_argument("--extra", type=Path, default=DATA / "menu_generated.jsonl")
    p.add_argument("--latin-from-installed", action="store_true", help="Reletter the current installed translations")
    args = p.parse_args()
    game = args.game.resolve()
    require_files(game / "MBAA.exe", *(game / f"{n:04}.p" for n in (3, 4, 7, 8)),
                  args.draft, args.extra, MOD / "coverage.json")
    installed_coverage = read_json(MOD / "coverage.json")
    verify_carriers(installed_coverage["compact_latin_codes"], installed_coverage["latin_runs"])
    exe = (game / "MBAA.exe").read_bytes()
    if sha256(exe).hexdigest() != STOCK_EXE:
        raise ValueError("this project targets the Steam MBAA.exe with the verified stock SHA-256")
    out = MOD / "packs"
    graphics = FilePac(game / "0003.p")
    texts = FilePac(game / "0004.p")
    scripts = FilePac(game / "0007.p")
    apm = FilePac(game / "0008.p")
    installed = {}
    if args.latin_from_installed:
        installed = {name: FilePac(MOD / installed_coverage["pack_directory"] / name)
                     for name in installed_coverage["archives"]}
    names = ["font.fnt", "fontl.fnt", "fonts.fnt"]
    font = ChineseEncoding([BitmapFont(texts.read(name)) for name in names])
    dictionaries = read_json(DATA / "menu_zh.json")
    albums = drama_catalog()
    drama_labels, drama_hints = drama_menu_items(albums)
    dictionaries["gamemenuinfo.ini"].update(drama_hints)
    text_changes = {f"information/jpn/{filename}": lock_menu_text(
        texts.read(f"information/jpn/{filename}"), values,
        extra_keys=("MENU_STORY", "ARCADE_MBAC", "ARCADE_REACT", "VISUAL_NOVEL", "MENU_DRAMA", "HEROINE12", *drama_hints) if filename == "gamemenuinfo.ini" else (),
    ) for filename, values in dictionaries.items()}
    game_text = read_json(DATA / "gametext_zh.json")
    text_changes["gametext.ini"] = lock_menu_text(texts.read("gametext.ini"), {
        "GAMETEXT_" + key: value for key, value in game_text.items()
    }, section=b"[Japanese]")
    translations = load_translations([args.draft, DATA / "story_reviewed.jsonl"])
    if args.draft.exists():
        corrections = read_json(DATA / "story_corrections.json")
        translations.update({key: {"zh": value} for key, value in corrections.items()})
    story_files = story.read_scripts(scripts)
    story_units = [unit for name, data in story_files.items() for unit in story.scan(name, data)]
    lore_reviewed, lore_term_updates = story_lore.apply_review(
        story_units, translations, DATA / "story_lore_review.json")
    script_changes = ({entry: installed["0007.p"].read(entry) for entry in story_files}
                      if installed else story.localize(story_files, story_units, translations, font))
    names_changes = ui_textures.story_names(scripts)
    story_count = len(script_changes)
    script_changes.update(names_changes)
    menu_changes = ui_textures.menu_images(graphics)
    menu_changes[textures.MENU_ATLAS], sprites = build_menu_atlas(graphics, drama_labels)
    menu_texture_count = len(menu_changes)
    extra_rows = load_translations([args.extra])
    move_changes, move_names = extra_text.localize(graphics, extra_rows, font)
    if installed:
        move_changes = {entry: installed["0003.p"].read(entry) for entry in move_changes}
    preview_moves = read_json(DATA / "preview_moves.json")
    preview_changes = build_preview_cards(graphics, extra_rows, preview_moves)
    fonts = command_fonts()
    apm_changes = build_apm_cards(apm, extra_rows, preview_moves, fonts=fonts)
    condition_changes = build_command_conditions(graphics, fonts=fonts)
    training_panel = "grp/training/training.ini"
    training_values = read_json(DATA / "training_panel_zh.json")
    menu_changes[training_panel] = lock_menu_text(graphics.read(training_panel), training_values)
    more_text, extra_descriptions = extra_text.localize(texts, extra_rows, font)
    menu_changes.update(move_changes)
    menu_changes.update(preview_changes)
    menu_changes.update(condition_changes)
    text_changes.update(more_text)
    valid_faces, aacc_win_files = set(), {}
    if not installed:
        face = re.compile(r"st_face(\d+)_(\d+)\.dds$")
        for entry in scripts.entries:
            if entry.startswith("story/st_face/") and (match := face.fullmatch(entry, len("story/st_face/"))):
                valid_faces.add(tuple(map(int, match.groups())))
        for fp in (legacy_stories.EXTRA_DIR / "story/st_face").glob("st_face*.dds"):
            if match := face.fullmatch(fp.name):
                valid_faces.add(tuple(map(int, match.groups())))
        aacc_win_files = {entry.rsplit("/", 1)[-1]: script_changes.get(entry, raw)
                          for entry, raw in story_files.items() if entry.endswith("_win.txt")}
    archives = []
    hashes = {}
    out.mkdir(exist_ok=True)
    with TemporaryDirectory(prefix="pending-", dir=out) as temporary:
        staging = Path(temporary) / "release"
        staging.mkdir()
        if installed:
            legacy_counts = {edition: installed_coverage[f"{edition}_scripts"] for edition in ("mbac", "react")}
            fixed_fonts = {name: installed["0004.p"].read(name) for name in names}
        else:
            legacy_counts = legacy_stories.build_extra_stories(font, valid_faces, aacc_win_files)
            fixed_fonts = font.build(names, textures.CHINESE_FACE)
        latin = DialogueLatin(fixed_fonts, installed_coverage["compact_latin_codes"],
                              installed_coverage["latin_runs"], textures.CHINESE_FACE, rebuild=not installed)
        latin.load_word_spaces(DATA)

        loose_hashes = {}
        for entry, raw in script_changes.items():
            if entry.endswith(".txt") and not entry.endswith("_table.txt"):
                script_changes[entry] = latin.script(entry, raw)
        for entry, raw in move_changes.items():
            menu_changes[entry] = latin.move_script(raw)
        extra = legacy_stories.EXTRA_DIR
        all_loose_scripts = {}
        for folder in (extra, extra / "arcade_revised"):
            for path in (folder / "story/battle").glob("*/*.txt"):
                relative = path.relative_to(folder)
                if relative.parts[2] in ("mbac", "react", "vs"):
                    all_loose_scripts[relative] = path
        boss_rush = extra / "boss_rush/scripts"
        for path in boss_rush.glob("*.txt"):
            if not path.name.endswith("_table.txt"):
                all_loose_scripts[Path("story/battle/boss_rush") / path.name] = path
        for relative, source in sorted(all_loose_scripts.items()):
            if installed:
                packed = MOD / installed_coverage["pack_directory"] / "loose" / relative
                if packed.is_file():
                    source = packed
            raw = latin.script(relative.name, source.read_bytes())
            target = staging / "loose" / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(raw)
            loose_hashes[relative.as_posix()] = sha256(raw).hexdigest()
        verify_carriers(latin.cell_codes(), {text: codes.hex() for text, codes in latin.runs.items()})
        text_changes.update(latin.fonts_with_latin())
        for file, changes in ((graphics, menu_changes), (texts, text_changes),
                              (scripts, script_changes), (apm, apm_changes)):
            target = staging / file.path.name
            installed.get(file.path.name, file).replace(target, changes)
            checked = FilePac(target)
            if file.entries.keys() != checked.entries.keys() or any(
                checked.read(entry) != data for entry, data in changes.items()
            ):
                raise ValueError(f"localized archive validation failed for {target}")
            archives.append((target.name, file.path.stat().st_size, target.stat().st_size))
            hashes[target.name] = {"original_sha256": digest(file.path),
                                   "localized_sha256": digest(target)}

        by_name = sorted(hashes.items())
        digest_inputs = [info["localized_sha256"] for _, info in by_name]
        digest_inputs.extend(f"{name}:{value}" for name, value in loose_hashes.items())
        revision = sha256("\n".join(digest_inputs).encode()).hexdigest()[:20]
        published = out / revision
        if not published.exists():
            staging.rename(published)
        else:
            for name, info in by_name:
                if digest(published / name) != info["localized_sha256"]:
                    raise ValueError(f"published pack differs: {published / name}")
            for name, expected in loose_hashes.items():
                if digest(published / "loose" / name) != expected:
                    raise ValueError(f"published script differs: {name}")

    make_header(archives, exe, sprites, revision, albums, drama_labels)
    loose_names = ui_textures.ex_story_names(scripts)
    loose_names.update(ui_textures.nextstage_player_names(graphics))
    loose_names.update(ui_textures.ex_nextstage_names(graphics))
    loose_names["grp/win_aa/win_name/win_name27.dds"] = ui_textures.ex_win_name(graphics)
    loose_names["grp/win_aa/win_name/win_name16.dds"] = ui_textures.ex_win_name(graphics, "G AKIHA")
    loose_names["grp/roundcall_aa/ko/ko_name/ko_name16.bmp"] = ui_textures.gakiha_ko_name(graphics)
    for key, data in loose_names.items():
        target = legacy_stories.EXTRA_DIR / key
        target.parent.mkdir(parents=True, exist_ok=True)
        target.write_bytes(data)
    compact_codes = latin.cell_codes()
    result = {"menu_labels": len(LABELS), "settings_values": len(SETTINGS_VALUES),
              "binding_actions": len(BINDING_ACTIONS), "menu_descriptions": sum(map(len, dictionaries.values())),
              "game_messages": len(game_text),
              "story_translations": len(translations), "story_scripts": story_count,
              "mbac_scripts": legacy_counts["mbac"], "react_scripts": legacy_counts["react"],
              "story_nameplates": len(names_changes), "menu_textures": menu_texture_count, "move_names": move_names,
              "pre_fight_move_cards": len(preview_changes),
              "apm_move_cards": len(apm_changes),
              "command_condition_labels": sum(len(labels) for _, _, labels in (*SMALL_CONDITIONS, *BADGES)),
              "training_panel_texts": len(training_values),
              "extra_descriptions": extra_descriptions,
              "japanese_story_units": len(story_units), "added_glyphs": len(font.custom),
              "lore_reviewed_pages": lore_reviewed, "lore_term_updates": lore_term_updates,
              "pack_directory": f"packs/{revision}", "archives": hashes,
              "compact_latin_cells": len(compact_codes), "loose_story_scripts": len(loose_hashes)}
    if installed:
        result["added_glyphs"] = installed_coverage["added_glyphs"]
        result["story_scripts"] = installed_coverage["story_scripts"]
    result["compact_latin_codes"] = compact_codes
    result["latin_runs"] = {text: codes.hex() for text, codes in latin.runs.items()}
    (MOD / "coverage.json").write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n",
                                       encoding="utf-8")
    if (extra / "arcade_stages").is_dir():
        prepare_stage_titles.build(game, extra, only_variants=True, stock=graphics, pack_dir=published)
    print(json.dumps(result, ensure_ascii=False, indent=2))


if __name__ == "__main__":
    legacy_main()
