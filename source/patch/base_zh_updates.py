"""Deterministic ZH base overrides (story, Warakia moves/APM) on top of frozen baseline."""
from __future__ import annotations

from pathlib import Path
import re
from types import MappingProxyType
from typing import Mapping

from asset_io import DATA, load_translations, read_json, read_unique_json
from build_react_ending_subtitles import installed_encoding, session_value
from catalog import require
from command_textures import build_apm_cards
from preview_text import build_preview_cards
import extra_text
from filepac import FilePac
from latin_text import DialogueLatin, narrow_latin
import story
import story_lore
import textures
import ui_textures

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
                    # The archive builder shares these two signed two-line hints with v2.
                    from trilang_base_ui import SPEC, STOCK_HINTS
                    if (key not in STOCK_HINTS["gamemenuinfo.ini"] or translation.count(r"\n") != 1
                            or translation != read_json(SPEC)["stock_hint_overrides"][key]["zh"]):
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


def _latin(codec):
    cov = codec.coverage
    latin = DialogueLatin(
        codec.font_files,
        cov["compact_latin_codes"],
        cov["latin_runs"],
        textures.CHINESE_FACE,
    )
    latin.load_word_spaces(DATA)
    return latin


def _open_pac(path: Path, packs=None) -> FilePac:
    key = Path(path).resolve()
    if packs is not None:
        if key not in packs:
            packs[key] = FilePac(key)
        return packs[key]
    return session_value(("filepac", key), lambda: FilePac(key))


def _compile_zh_story(game: Path, codec, latin, packs=None) -> dict[str, bytes]:
    scripts = _open_pac(game / "0007.p", packs)
    translations = load_translations([DATA / "story_generated.jsonl", DATA / "story_reviewed.jsonl"])
    corrections = read_unique_json(DATA / "story_corrections.json")
    translations.update({k: {"zh": v} for k, v in corrections.items()})
    story_files = story.read_scripts(scripts)
    story_units = [u for name, data in story_files.items() for u in story.scan(name, data)]
    story_lore.apply_review(story_units, translations, DATA / "story_lore_review.json")
    # These later page reviews supersede the earlier lore pass. Keep all other
    # lore decisions, including the shared dialogue and terminology rules.
    for key in ("v_sion09.txt:MD:9", "p_ciel_ending.txt:XM:3", "nero09.txt:MD:2", "ries08.txt:MD:3"):
        translations[key]["zh"] = corrections[key]
    localized = story.localize(story_files, story_units, translations, codec)
    for entry, raw in localized.items():
        if entry.endswith(".txt") and not entry.endswith("_table.txt"):
            localized[entry] = latin.script(entry, raw)
    require(not latin.new_runs, f"Unexpected new DialogueLatin runs: {latin.new_runs}")
    return localized


def build_zh_story_overrides(game: Path, *, packs=None) -> Mapping[str, bytes]:
    """Recompile all ZH MBAACC story/win scripts from source JSONs using the frozen FONT_SET."""
    game = Path(game).resolve()
    codec = installed_encoding(game)
    return _story_snapshot(game, codec, packs=packs)


def _story_snapshot(game, codec, latin=None, packs=None):
    return session_value((_compile_zh_story, game, codec),
                         lambda: MappingProxyType(_compile_zh_story(game, codec, latin or _latin(codec), packs=packs)))


def build_zh_base_overrides(game: Path, *, packs=None) -> dict[str, bytes]:
    """Return updated ZH base overrides (story scripts, training.ini, move lists & APM cards) keyed by virtual path."""
    game = Path(game).resolve()
    codec = installed_encoding(game)
    latin = _latin(codec)
    overrides = dict(_story_snapshot(game, codec, latin, packs=packs))

    graphics = _open_pac(game / "0003.p", packs)
    extra_rows = load_translations([DATA / "menu_generated.jsonl"])
    move_changes, _ = extra_text.localize(graphics, extra_rows, codec)
    for entry, raw in move_changes.items():
        overrides[entry] = latin.move_script(raw)
    require(not latin.new_runs, f"Unexpected new DialogueLatin runs in moves: {latin.new_runs}")

    training_panel = "grp/training/training.ini"
    overrides[training_panel] = lock_menu_text(
        graphics.read(training_panel),
        read_unique_json(DATA / "training_panel_zh.json"),
    )

    info = _open_pac(game / "0004.p", packs)
    game_text = read_unique_json(DATA / "gametext_zh.json")
    overrides["gametext.ini"] = lock_menu_text(
        info.read("gametext.ini"),
        {"GAMETEXT_" + key: value for key, value in game_text.items()},
        section=b"[Japanese]",
    )
    info_changes, _ = extra_text.localize(
        info, extra_rows, codec, path_filter=lambda p: p in {
            "information/jpn/training.ini", "information/jpn/steamnetworkinfo.ini",
        }
    )
    overrides.update(info_changes)

    apm = _open_pac(game / "0008.p", packs)
    preview_moves = read_json(DATA / "preview_moves.json")
    overrides.update(build_apm_cards(apm, extra_rows, preview_moves, characters={0, 9, 11, 12, 18, 28, 34}))
    overrides.update(build_preview_cards(graphics, extra_rows, preview_moves))
    menu_imgs = ui_textures.menu_images(graphics)
    for key in (
        "grp/c_sel_aa/csel_name00_0.png",
        "grp/c_sel_aa/csel_style00.png",
        "grp/nextstage_aa/bg_name/map_bg0021.dds",
        "grp/nextstage_aa/c_name/jpn/map_cn11.dds",
    ):
        overrides[key] = menu_imgs[key]
    return overrides
