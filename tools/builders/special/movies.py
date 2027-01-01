"""One entry per distinct opening edit. Keep the original PC MPEGs in place."""
import json
from pathlib import Path
import re
import subprocess

from .ps2_media import executable, probe, transcode_sfd
from .scenarios import localized


_SEQ_HEADER_RE = re.compile(b"\x00\x00\x01\xb3")
_EXPECTED_FRAMES = {"mbac_ps2_op.mpg": 1050, "mbaa_op.mpg": 1951}
_MEDIA_EXTS = frozenset({".MPG", ".MPEG", ".AVI", ".SFD", ".WMV"})


def verify_generated_video(path: Path):
    # Demux before scanning. Sequence headers may straddle PES boundaries.
    video = subprocess.check_output([executable("ffmpeg"), "-nostdin", "-v", "error", "-xerror",
                                     "-i", str(path), "-map", "0:v:0", "-c:v", "copy",
                                     "-f", "mpeg1video", "-"])
    found = False
    for match in _SEQ_HEADER_RE.finditer(video):
        found = True
        if match.end() + 3 >= len(video) or video[match.end() + 3] & 15 != 5:
            raise ValueError(f"DirectShow requires a 30 fps MPEG-1 sequence for this opening: {path}")
    if not found:
        raise ValueError(f"DirectShow requires a 30 fps MPEG-1 sequence for this opening: {path}")
    if video.count(b"\x00\x00\x01\x00") != _EXPECTED_FRAMES[path.name] or not video.endswith(b"\x00\x00\x01\xb7"):
        raise ValueError(f"Incomplete MPEG-1 opening: {path}")


def verify(path: Path, *, generated=False):
    info = probe(path)
    v = next((s for s in info["streams"] if s["codec_type"] == "video"), None)
    a = next((s for s in info["streams"] if s["codec_type"] == "audio"), None)
    if v is None or a is None:
        raise ValueError(f"Incompatible movie stream: {path}")
    if (info["format"]["format_name"] != "mpeg" or float(info["format"]["duration"]) < 30
            or (v["codec_name"], v["width"], v["height"], v["pix_fmt"],
                v["avg_frame_rate"], v["sample_aspect_ratio"])
            != ("mpeg1video", 640, 480, "yuv420p", "30/1", "1:1")
            or (a["codec_name"], a["sample_rate"], a["channels"]) != ("mp2", "44100", 2)
            or generated and (v["bit_rate"], a["bit_rate"]) != ("8000000", "192000")):
        raise ValueError(f"Incompatible movie stream: {path}")
    if generated:
        verify_generated_video(path)
    ffmpeg_bin = executable("ffmpeg")
    if path.name == "mbac_op.mpg":
        # The original Ver.B mux has a single trailing byte after 1,340 complete MP2
        # packets. Inspect that boundary explicitly. A bad frame anywhere else fails.
        ffprobe_bin = executable("ffprobe")
        raw = subprocess.check_output([ffprobe_bin, "-v", "error", "-show_packets",
                                       "-show_entries", "packet=size", "-select_streams", "a",
                                       "-of", "json", str(path)])
        sizes = [int(p["size"]) for p in json.loads(raw)["packets"]]
        if sizes and sizes[-1] == 1:
            if len(sizes) != 1341 or not set(sizes[:-1]) <= {626, 627}:
                raise ValueError("Unexpected Ver.B audio packet layout")
            counts = subprocess.check_output([ffprobe_bin, "-v", "error", "-count_frames",
                                               "-show_entries", "stream=codec_name,nb_read_frames",
                                               "-of", "json", str(path)])
            if {s["codec_name"]: int(s["nb_read_frames"]) for s in json.loads(counts)["streams"]} != {
                    "mpeg1video": 1050, "mp2": 1340}:
                raise ValueError("Incomplete Ver.B movie")
            subprocess.run([ffmpeg_bin, "-nostdin", "-v", "error", "-xerror",
                            "-i", str(path), "-an", "-f", "null", "-"], check=True)
            return "1 trailing byte after 1340 valid MP2 packets; 1050 video frames decoded"
    subprocess.run([ffmpeg_bin, "-nostdin", "-v", "error", "-xerror",
                    "-i", str(path), "-f", "null", "-"], check=True)


def build(ctx):
    original = "common/base/movie/muji_op.mpg"
    if ctx.mb["MELTYB~1/MBOP.MPG"].read() != (ctx.release / original).read_bytes():
        raise ValueError("Staged MB opening does not match MBOP.MPG")
    # Re-ACT loads the installed 2002 MBOP.MPG. The OPBG sprites aren't a separate movie.
    react = ctx.react["04"]
    if b"VLP .\\mbop.mpg" not in react.read(react.entries["SCROP.TXT"]):
        raise ValueError("Re-ACT opening reference changed")
    for pack in ctx.react.values():
        if any(Path(name).suffix.upper() in _MEDIA_EXTS for name in pack.entries):
            raise ValueError(f"Review additional Re-ACT opening in {pack.path}")
    movies = []

    def add(key, edition, title, rel="", stock=""):
        movies.append(dict(id=key, edition=edition, rel_path=rel, stock_path=stock,
                           titles=localized(title)))

    add("mb2002_op", "mb2002", "MELTY BLOOD", rel=original)
    # The white moon and Ver.B end card are absent from the first AC edit.
    for key, title, source in [
        ("mbac_ps2_op", "Act Cadenza (PS2)", ctx.ac["P00OPE00.SFD"].read()),
        ("mbaa_op", "Actress Again (PS2)", (ctx.aa / "P00OPE01.SFD").read_bytes()),
    ]:
        rel = f"common/base/movie/{key}.mpg"
        transcode_sfd(source, ctx.output / rel)
        add(key, key.split("_")[0], title, rel=rel)
        if key == "mbac_ps2_op":
            add("mbac_op", "mbac", "Act Cadenza Ver.B", rel="common/base/movie/mbac_op.mpg")
    add("mbaacc_op", "mbaacc", "Actress Again Current Code", stock="Movie/MBAA_OP.mpeg")
    return dict(schema=1, movies=movies)
