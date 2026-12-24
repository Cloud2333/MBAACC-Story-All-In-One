"""Check local visual-novel media through the first battle without exporting asset payloads."""
import argparse
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import subprocess
import sys

from imageio_ffmpeg import get_ffmpeg_exe
import numpy as np
from PIL import Image
from scipy.signal import correlate

from mb2002_catalog import BASE, Pack, audit, simulate_results
from mb2002_presentation import audit_scripts


def decode_audio(payload):
    output = subprocess.run(
        [get_ffmpeg_exe(), "-v", "error", "-xerror", "-i", "pipe:0",
         "-ar", "8000", "-ac", "1", "-f", "f32le", "pipe:1"],
        input=payload, capture_output=True, check=True,
    ).stdout
    samples = np.frombuffer(output, dtype="<f4")
    if not len(samples) or not np.any(samples):
        raise ValueError("Empty or silent audio")
    return samples


def check(source, game):
    sys.path[:0] = [str(source.parent), str(BASE / "source/patch")]
    from port_edition_ui import decode_llif
    from filepac import FilePac

    source_packs = source / "mb2002_iso" / "MeltyBlood"
    music, shared, stories, fighters = (Pack(source_packs / f"data0{i}.p") for i in range(4))
    story_audit = audit_scripts(stories)
    originals = audit(source)["chapters"]
    chapters = originals[:2]
    assert [row["chapter"] for row in chapters] == ["00", "01"]
    battle, = (event for event in chapters[1]["events"] if event["opcode"] == "BT")
    assert battle["args"] == [7, 0, 1, 3]
    assert [chapters[1][key]["chapter"] for key in ("success_or_advance", "failure_or_alternate")] == ["02", "03"]
    assert {"SHIKI.WMT", "SION.WMT"} <= fighters.entries.keys()

    checks = {}
    portrait_masks = {}

    def asset(pack, name, kind):
        key = f"{pack.path.name}/{name}"
        if key in checks:
            return key
        blob = pack.read(pack.entries[name])
        info = {"size": len(blob), "sha256": sha256(blob).hexdigest()}
        if kind == "image":
            with Image.open(BytesIO(decode_llif(blob))) as picture:
                picture.load()
                info["width"], info["height"] = picture.size
                if name.startswith("FACE") and name.endswith("_M.EX3"):
                    portrait_masks[key] = picture.convert("L")
        elif kind == "audio":
            samples = decode_audio(blob)
            info["seconds"] = len(samples) / 8000
        checks[key] = info
        return key

    def image_pair(pack, color_name, mask_name):
        color, mask = (asset(pack, name, "image") for name in (color_name, mask_name))
        if any(checks[color][key] != checks[mask][key] for key in ("width", "height")):
            raise ValueError(f"Image and mask dimensions differ: {color}, {mask}")
        return [color, mask]

    for row in chapters:
        presentation = story_audit["chapters"][row["script_entry"]]
        events = sorted([*presentation, *row.pop("events")], key=lambda event: event["line"])
        for event in events:
            op = event.get("op", event.get("opcode"))
            args = event.get("args", [])
            if op == "GW":
                index = args[0]
                event["assets"] = image_pair(stories, f"WINDOW{index:02}.EX3", f"WINDOW{index:02}_M.EX3")
            elif op == "GB":
                event["assets"] = [asset(stories, event["resource"], "image")]
                if len(args) > 2 and args[2] == 3:
                    event["assets"].append(asset(shared, f"EXFADE{args[3]:02}.EX3", "image"))
            elif op == "FC":
                event["assets"] = image_pair(stories, event["sheet"], event["mask"])
                mask = portrait_masks[event["assets"][1]]
                # The native renderer multiplies the 64 x 86 source cell by
                # 1/256 to obtain UVs. Convert those UVs to archive pixels.
                cell_width = 64 * mask.width // 256
                cell_height = 86 * mask.height // 256
                left = cell_width * event["tile_column"]
                top = cell_height * event["tile_row"]
                right, bottom = min(left + cell_width, mask.width), min(top + cell_height, mask.height)
                rect = (left, top, right, bottom)
                visible = mask.crop(rect).getbbox() if left < right and top < bottom else None
                if visible is None:
                    raise ValueError(f"{row['script_entry']}:{event['line']}: empty portrait cell {rect}")
                event.update(portrait_pixel_rect=rect, portrait_mask_bounds=visible)
            elif op == "GF":
                stem = f"FACE{args[1]:02}_00"
                event["assets"] = image_pair(stories, f"{stem}.EX3", f"{stem}_M.EX3")
            elif op == "GC":
                layer, index = args
                event["layer"] = layer
                event["action"] = "clear" if index < 0 else "show"
                if index >= 0:
                    stem = f"CHARA{index:02}"
                    event["assets"] = image_pair(stories, f"{stem}.EX3", f"{stem}_M.EX3")
            elif op in ("BP", "BT") and event["bgm_mp3_entry"]:
                event["assets"] = [asset(music, event["bgm_mp3_entry"], "audio")]
            elif op == "BP":
                event["archive_status"] = "no numbered MP3"
            elif op == "SE":
                event["assets"] = [asset(stories, event["sound_entry"], "audio")]
            if op == "BT":
                event["assets"] += [asset(shared, event["stage_info_entry"], "text"),
                                    asset(shared, "BG01_0.EX3", "image")]
        row["events"] = events

    actors = FilePac(game / "0004.p").read("charaselect.txt").replace(b"\r", b"")
    assert b"[CharaNo_000]\n\tName = SION" in actors
    assert b"[CharaNo_007]\n\tName = SHIKI" in actors
    assert "bg/bg01.dat" in FilePac(game / "0000.p").entries
    host_music = FilePac(game / "0001.p")
    source_music = decode_audio(music.read(music.entries["03.MP3"]))
    host_track = host_music.read("bgm/bgmme03.ogg")
    assert host_track.startswith(b"OggS")
    host_samples = decode_audio(host_track)
    expected = source_music[:32 * 8000]
    observed = host_samples[:len(expected)]
    score = float(np.max(np.abs(correlate(expected, observed, method="fft"))) /
                  (np.linalg.norm(expected) * np.linalg.norm(observed)))
    settings = host_music.read("bgm/bgm.txt").split(b"[BGM_003]")[1].split(b"[BGM_", 1)[0]
    assert b"IsLoop = 1" in settings and b"LoopPos = 12.725" in settings

    return {
        "chapters": chapters, "decoded_assets": checks,
        "original_x86_route_cases": simulate_results(source, chapters),
        "aacc_preset": {"player": 7, "opponent": 0, "stage": 1, "music": 3,
                        "music_loop_start_seconds": 12.725, "music_entry": "bgm/bgmme03.ogg",
                        "source_music_seconds": len(source_music) / 8000,
                        "host_music_seconds": len(host_samples) / 8000,
                        "diagnostic_prefix_correlation": round(score, 4),
                        "same_recording_confirmed": False},
    }


def main():
    sys.path.insert(0, str(BASE / "source/patch"))
    from build_v2_release import GAME as DEFAULT_GAME
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path)
    parser.add_argument("--game", type=Path, default=DEFAULT_GAME)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    source = args.source or Path((BASE / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    report = check(source, args.game)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(f"{len(report['decoded_assets'])} assets, {report['original_x86_route_cases']} native routes")


if __name__ == "__main__":
    main()
