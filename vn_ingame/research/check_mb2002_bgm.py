"""Compare the local MB 2002 soundtrack formats and MBAACC's native BGM slots."""

import argparse
from collections import Counter
from configparser import ConfigParser
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import sys
from zipfile import ZipFile

import soundfile as sf

from mb2002_catalog import BASE, Pack, iso_files
from unpack_mb2002 import inspect_mp3

sys.path.insert(0, str(BASE / "source/patch"))
from filepac import FilePac


def inspect(data, expected):
    info = sf.info(BytesIO(data))
    if (info.format, info.subtype) != expected:
        raise ValueError(f"Expected {expected}, got {info.format}/{info.subtype}")
    return {"container": info.format, "codec": info.subtype, "rate": info.samplerate,
            "channels": info.channels, "frames": info.frames,
            "seconds": round(info.duration, 6), "sha256": sha256(data).hexdigest()}


def bgm_slots(data):
    config = ConfigParser(interpolation=None, strict=False)
    text = "\n".join(line.partition(b"//")[0].decode("ascii") for line in data.splitlines())
    config.read_string(text[text.index("["):])
    return {int(match[1]): {"entry": f"bgm/{row['File'].lower()}.ogg",
                            "loop": row.getint("IsLoop"), "loop_start_seconds": row.getfloat("LoopPos")}
            for name, row in config.items() if (match := re.fullmatch(r"BGM_(\d+)", name))}


def report(source, zip_path, exports):
    original = Pack(source / "mb2002_iso/MeltyBlood/data00.p")
    tracks, other = {}, {}
    for name, entry in original.entries.items():
        data = original.read(entry)
        if match := re.fullmatch(r"(\d+)\.MP3", name):
            metadata = inspect_mp3(data)
            if metadata["unparsed_tail_bytes"]:
                raise ValueError(f"Unparsed MPEG-1 Layer III bytes in {name}")
            if (exports / "data00" / name).read_bytes() != data:
                raise ValueError(f"Exported {name} differs from MB source")
            tracks[int(match[1])] = {"entry": name, "sha256": sha256(data).hexdigest(), **metadata}
        else:
            result = json.loads((exports / "data00" / name / "sections.json").read_text(encoding="utf-8"))
            other[name] = {"kind": "native_dat", "sha256": sha256(data).hexdigest(),
                           "sections": sorted(result["sections"])}

    def loose_audio(names):
        return sorted(name for name in names if re.search(r"\.(?:mp3|wav|ogg)$|(?:^|/)bgm\.txt$", name, re.I))

    disc_audio = loose_audio(iso_files(source / "mb2002_iso/MELTY_BLOOD.ISO"))
    with ZipFile(zip_path) as archive:
        zip_audio = loose_audio(archive.namelist())
    exe = (source / "MELTYB~1_MB.EXE").read_bytes()
    native_requests = {extension: b".\\bgm\\%02d." + extension.encode() in exe
                       for extension in ("mp3", "wav", "ogg")}

    host = FilePac(BASE.parent / "0001.p")
    stock = bgm_slots(host.read("bgm/bgm.txt"))
    installed = bgm_slots((BASE / "extra/bgm/bgm.txt").read_bytes())
    host_tracks = {name: inspect(host.read(name), ("OGG", "VORBIS"))
                   for name in host.entries if name.startswith("bgm/") and name.endswith(".ogg")}

    routes = json.loads((exports / "routes.json").read_text(encoding="utf-8"))
    uses = {"BP": Counter(), "BT": Counter()}
    unresolved = []
    opening = set()
    for chapter in routes["chapters"]:
        for event in chapter["events"]:
            op = event["opcode"]
            if op not in uses or "bgm_id" not in event:
                continue
            track = event["bgm_id"]
            uses[op][track] += 1
            if track not in tracks:
                unresolved.append({"chapter": chapter["chapter"], "line": event["line"],
                                   "opcode": op, "id": track})
            if chapter["chapter"] in ("00", "01"):
                opening.add(track)
    comparison = {}
    for track in sorted(opening):
        row = stock.get(track)
        comparison[track] = {"mb_source": tracks.get(track), "aacc_same_number_stock": row,
                             "aacc_same_number_installed": installed.get(track),
                             "aacc_stock_audio": host_tracks.get(row["entry"]) if row else None}
    return {"mb2002": {"tracks": tracks, "non_audio_entries": other, "native_path_templates": native_requests,
                       "disc_loose_audio": disc_audio, "zip_loose_audio": zip_audio,
                       "script_uses": uses, "unresolved_script_cues": unresolved},
            "mbaacc_0001": host_tracks, "opening_number_comparison": comparison}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--zip", type=Path, required=True)
    parser.add_argument("--exports", type=Path, default=BASE / ".build/mb2002-decoded")
    args = parser.parse_args()
    source = Path((BASE / ".build/original-path.txt").read_text(encoding="utf-8-sig").strip())
    result = report(source, args.zip, args.exports)
    target = args.exports / "bgm-check.json"
    target.write_text(json.dumps(result, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")
    mb = result["mb2002"]
    print(f"{len(mb['tracks'])} MB MP3 tracks; {len(result['mbaacc_0001'])} MBAACC OGG Vorbis entries; "
          f"{len(mb['unresolved_script_cues'])} unresolved MB BGM cues")


if __name__ == "__main__":
    main()
