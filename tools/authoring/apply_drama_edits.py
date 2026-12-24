"""Validate and apply exported drama_edits.json changes to Drama CD transcripts."""

from __future__ import annotations

from argparse import ArgumentParser
import json
from pathlib import Path
import subprocess
import sys

MOD = Path(__file__).resolve().parents[2]
BUILDERS = MOD / "tools/builders"
AUTHOR = MOD / "source/drama"
DEFAULT_OUTPUT = MOD / "extra/drama"
STOCK = Path("G:/SteamLibrary/steamapps/common/MELTY BLOOD Actress Again Current Code")

sys.path.insert(0, str(MOD / "source/patch"))
sys.path.insert(0, str(BUILDERS))
from asset_io import read_json as load_json
from build_drama import stage_assets


def save_json_preserving_newlines(path: Path, data: dict) -> None:
    orig_bytes = path.read_bytes()
    newline = "\r\n" if b"\r\n" in orig_bytes else "\n"
    text = json.dumps(data, ensure_ascii=False, indent=2) + "\n"
    if newline == "\r\n":
        text = text.replace("\n", "\r\n")
    tmp = path.with_suffix(path.suffix + ".tmp")
    tmp.write_bytes(text.encode("utf-8"))
    tmp.replace(path)


def expected_chapter_keys(spec: dict) -> set[str]:
    keys: set[str] = set()
    for album in spec["albums"]:
        aid = album["id"]
        for idx in range(1, len(album["chapters"]) + 1):
            keys.add(f"{aid}/{idx:02d}")
    return keys


def format_scene(sc: dict) -> str:
    sec = sc["start_ms"] / 1000.0
    if "stage" in sc:
        return f"{sec:.3f}s stage={sc['stage']} (bg={sc['background']})"
    return f"{sec:.3f}s bg={sc['background']}"


def validate_and_plan(
    edits_data: dict,
    author_dir: Path,
    game_dir: Path,
    allow_cross_character: bool = False,
) -> tuple[dict[str, dict], list[str], list[str]]:
    """Validate edits_data thoroughly and return (planned_transcripts, logs, warnings)."""
    if not isinstance(edits_data, dict):
        raise ValueError("Edits file root must be a JSON object")
    fmt = edits_data.get("format")
    if fmt is not None and fmt != "mbaacc_drama_edits_v1":
        raise ValueError(f"Unsupported edits format: {fmt!r}")
    chapters_obj = edits_data.get("chapters")
    if not isinstance(chapters_obj, dict):
        raise ValueError("Edits file missing 'chapters' object")

    spec = load_json(author_dir / "library.json")
    speakers = spec["speakers"]
    portraits = spec["portraits"]
    backgrounds = spec["backgrounds"]
    valid_chapters = expected_chapter_keys(spec)
    native_stages = stage_assets(game_dir)

    planned: dict[str, dict] = {}
    logs: list[str] = []
    warnings: list[str] = []

    for ch_key in sorted(chapters_obj):
        if ch_key not in valid_chapters:
            raise ValueError(f"Unknown chapter ID: {ch_key!r} (valid: {sorted(valid_chapters)})")
        entry = chapters_obj[ch_key]
        if not isinstance(entry, dict):
            raise ValueError(f"{ch_key}: chapter edits entry must be an object")

        transcript_path = author_dir / "transcripts" / f"{ch_key}.json"
        if not transcript_path.is_file():
            raise FileNotFoundError(f"Transcript file not found: {transcript_path}")

        transcript = load_json(transcript_path)
        cues = transcript["cues"]
        duration_ms = transcript["duration_ms"]
        ch_changed = False

        # 1. Validate & apply portrait edits
        portrait_edits = entry.get("portraits")
        if portrait_edits is not None:
            if not isinstance(portrait_edits, list):
                raise ValueError(f"{ch_key}: 'portraits' must be a list")
            seen_indices: set[int] = set()
            for row_i, item in enumerate(portrait_edits):
                if not isinstance(item, dict):
                    raise ValueError(f"{ch_key}: portraits[{row_i}] must be an object")
                idx = item.get("index")
                if type(idx) is not int or not (0 <= idx < len(cues)):
                    raise ValueError(
                        f"{ch_key}: portraits[{row_i}] invalid cue index {idx!r} (valid 0..{len(cues) - 1})"
                    )
                if idx in seen_indices:
                    raise ValueError(f"{ch_key}: duplicate portrait edit for cue index {idx}")
                seen_indices.add(idx)

                cue = cues[idx]
                start_ms = item.get("start_ms")
                if type(start_ms) is not int or start_ms != cue["start_ms"]:
                    raise ValueError(
                        f"{ch_key} cue #{idx + 1} (index {idx}): start_ms mismatch "
                        f"(edit={start_ms!r}, transcript={cue['start_ms']!r})"
                    )

                speaker = cue["speaker"]
                if "speaker" in item and item["speaker"] != speaker:
                    raise ValueError(
                        f"{ch_key} cue #{idx + 1}: speaker mismatch "
                        f"(edit={item['speaker']!r}, transcript={speaker!r})"
                    )

                target = item.get("to")
                if target is None:
                    target = ""
                if not isinstance(target, str):
                    raise ValueError(f"{ch_key} cue #{idx + 1}: portrait 'to' must be a string or null")

                default_portrait = speakers[speaker].get("portrait", "")
                if target:
                    if target not in portraits:
                        raise ValueError(
                            f"{ch_key} cue #{idx + 1}: unknown portrait ID {target!r} (not in library.json)"
                        )
                    if not allow_cross_character and target.partition("_")[0] != default_portrait.partition("_")[0]:
                        raise ValueError(
                            f"{ch_key} cue #{idx + 1}: portrait {target!r} does not match speaker "
                            f"{speaker!r} (expected prefix {default_portrait.partition('_')[0]!r}; "
                            f"pass --allow-cross-character to override)"
                        )
                else:
                    if default_portrait:
                        warnings.append(
                            f"{ch_key} cue #{idx + 1} ({speaker}): cleared explicit 'portrait'; "
                            f"build_drama.py will fall back to speaker default ({default_portrait})"
                        )

                old_portrait = cue.get("portrait", "")
                if target != old_portrait:
                    if target:
                        cue["portrait"] = target
                    else:
                        cue.pop("portrait", None)
                    ch_changed = True
                    logs.append(
                        f"  [{ch_key}] #{idx + 1} ({speaker} @ {start_ms}ms) portrait: "
                        f"{old_portrait or '(none)'} -> {target or '(none)'}"
                    )

        # 2. Validate & apply scenes
        new_scenes_raw = entry.get("scenes")
        if new_scenes_raw is not None:
            if not isinstance(new_scenes_raw, list) or not new_scenes_raw:
                raise ValueError(f"{ch_key}: 'scenes' must be a non-empty list")
            cleaned_scenes: list[dict] = []
            prev_ms = -1
            for s_i, sc in enumerate(new_scenes_raw):
                if not isinstance(sc, dict):
                    raise ValueError(f"{ch_key}: scenes[{s_i}] must be an object")
                s_ms = sc.get("start_ms")
                if type(s_ms) is not int:
                    raise ValueError(f"{ch_key}: scenes[{s_i}] start_ms must be an int, got {s_ms!r}")
                if s_i == 0 and s_ms != 0:
                    raise ValueError(f"{ch_key}: scenes[0].start_ms must be 0, got {s_ms}")
                if not (prev_ms < s_ms < duration_ms):
                    raise ValueError(
                        f"{ch_key}: scenes[{s_i}].start_ms={s_ms} out of order or >= duration_ms ({duration_ms})"
                    )
                bg = sc.get("background")
                if not isinstance(bg, str) or bg not in backgrounds:
                    raise ValueError(
                        f"{ch_key}: scenes[{s_i}] invalid background {bg!r} (not in library.json)"
                    )
                out_sc: dict = {"start_ms": s_ms, "background": bg}
                if "stage" in sc and sc["stage"] is not None:
                    stage = sc["stage"]
                    if type(stage) is not int or stage not in native_stages:
                        raise ValueError(
                            f"{ch_key}: scenes[{s_i}] invalid native stage {stage!r} "
                            f"(not in 0000.p bg/bglist.ini)"
                        )
                    out_sc["stage"] = stage
                if "cast" in sc:
                    cast = sc["cast"]
                    if (
                        not isinstance(cast, list)
                        or any(r not in speakers for r in cast)
                        or len(set(cast)) != len(cast)
                    ):
                        raise ValueError(f"{ch_key}: scenes[{s_i}] invalid cast {cast!r}")
                    out_sc["cast"] = cast
                cleaned_scenes.append(out_sc)
                prev_ms = s_ms

            if cleaned_scenes != transcript["scenes"]:
                old_summary = ", ".join(format_scene(s) for s in transcript["scenes"])
                new_summary = ", ".join(format_scene(s) for s in cleaned_scenes)
                transcript["scenes"] = cleaned_scenes
                ch_changed = True
                logs.append(
                    f"  [{ch_key}] scenes ({len(cleaned_scenes)}):\n"
                    f"    old: {old_summary}\n"
                    f"    new: {new_summary}"
                )

        if ch_changed:
            planned[ch_key] = transcript

    return planned, logs, warnings


def main() -> None:
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("edits_json", type=Path, help="Path to exported drama_edits.json")
    parser.add_argument("--dry-run", action="store_true", help="Validate and show planned edits without modifying files")
    parser.add_argument("--no-build", action="store_true", help="Apply edits to transcripts without rebuilding extra/drama")
    parser.add_argument("--game", type=Path, default=STOCK, help="Stock MBAACC directory containing 0000.p")
    parser.add_argument("--output", type=Path, default=DEFAULT_OUTPUT, help="Drama package output directory")
    parser.add_argument("--authoring", type=Path, default=AUTHOR, help="Drama authoring directory (source/drama)")
    parser.add_argument(
        "--allow-cross-character",
        action="store_true",
        help="Allow portraits whose prefix differs from the speaker's default portrait prefix",
    )
    args = parser.parse_args()

    if not args.edits_json.is_file():
        raise FileNotFoundError(f"Edits file not found: {args.edits_json}")

    edits_data = load_json(args.edits_json)
    planned, logs, warnings = validate_and_plan(
        edits_data,
        author_dir=args.authoring,
        game_dir=args.game,
        allow_cross_character=args.allow_cross_character,
    )

    for w in warnings:
        print(f"WARNING: {w}")

    if not planned:
        print("Validation passed: 0 effective changes to apply.")
        return

    mode_label = "[DRY-RUN] " if args.dry_run else ""
    print(f"{mode_label}Validation passed: {len(planned)} chapter(s), {len(logs)} change item(s):")
    for line in logs:
        print(line)

    if args.dry_run:
        print("[DRY-RUN] No files were modified.")
        return

    for ch_key, transcript in planned.items():
        target = args.authoring / "transcripts" / f"{ch_key}.json"
        save_json_preserving_newlines(target, transcript)
        print(f"Updated {target}")

    if args.no_build:
        print("Skipped rebuild (--no-build).")
        return

    build_script = BUILDERS / "build_drama.py"
    print(f"Rebuilding {args.output} ...")
    subprocess.run(
        [sys.executable, "-X", "utf8", str(build_script), "--game", str(args.game),
         "--authoring", str(args.authoring), "--output", str(args.output)],
        check=True,
    )
    print("All edits applied, rebuilt, and verified successfully!")


if __name__ == "__main__":
    main()
