"""Read-only, bounded views of the local discs and PS2 sprite / A/V formats."""
from __future__ import annotations

from dataclasses import dataclass
from functools import lru_cache
from io import BytesIO
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess

import numpy as np
from PIL import Image


class DiscMember:
    """Read an ISO member with the legacy Pack reader, without extracting it."""
    def __init__(self, name, extent):
        self.name = name
        self.data = extent.read()
        self.st_size = len(self.data)

    def stat(self):
        return self

    def open(self, mode):
        if mode != "rb":
            raise ValueError(mode)
        return BytesIO(self.data)


@dataclass(frozen=True)
class Extent:
    path: Path
    offset: int
    size: int

    def read(self, offset=0, size=None):
        if size is None:
            size = self.size - offset
        if offset < 0 or size < 0 or offset + size > self.size:
            raise ValueError(f"Extent outside {self.path}: {offset}+{size}")
        with self.path.open("rb") as stream:
            stream.seek(self.offset + offset)
            data = stream.read(size)
        if len(data) != size:
            raise EOFError(self.path)
        return data


def iso9660(image: Path | Extent) -> dict[str, Extent]:
    """ISO 9660 primary tree. Offsets are relative to this volume, including in a CVM."""
    if isinstance(image, Path):
        image = Extent(image, 0, image.stat().st_size)
    sector = 2048
    pvd = image.read(16 * sector, sector)
    if pvd[:7] != b"\x01CD001\x01":
        raise ValueError(f"Missing ISO9660 primary volume in {image}")
    entries, visited = {}, set()

    def extent(record):
        lba, length = struct.unpack_from("<I4xI", record, 2)
        pos = lba * sector
        if pos + length > image.size:
            raise ValueError(f"Invalid ISO record at {pos}+{length}")
        return Extent(image.path, image.offset + pos, length)

    def walk(folder, prefix):
        if folder in visited:
            raise ValueError(f"Circular ISO directory: {prefix}")
        visited.add(folder)
        data = folder.read()
        pos = 0
        while pos < len(data):
            length = data[pos]
            if not length:
                pos = (1 + pos // sector) * sector
                continue
            record = data[pos:pos + length]
            pos += length
            if len(record) < 34 or 33 + record[32] > len(record):
                raise ValueError(f"Invalid directory entry in {prefix}")
            name = record[33:33 + record[32]]
            if name in (b"\x00", b"\x01"):
                continue
            key = prefix + name.decode("cp932", errors="backslashreplace").split(";")[0].upper()
            if key in entries or record[25] & 128:
                raise ValueError(f"Duplicate or multi-extent entry: {key}")
            if record[25] & 2:
                walk(extent(record), key + "/")
            else:
                entries[key] = extent(record)

    walk(extent(pvd[156:]), "")
    return entries


def cvm_files(disc: Path):
    container = iso9660(disc)["MEPROFS.CVM"]
    return iso9660(Extent(disc, container.offset + 0x1800, container.size - 0x1800))


def arx(raw: bytes) -> dict[str, bytes]:
    if len(raw) < 40:
        raise ValueError("Invalid ARX directory")
    count, payload = struct.unpack_from("<II", raw, 32)
    if not count or not 40 + count * 40 <= payload <= len(raw):
        raise ValueError("Invalid ARX directory")
    files = {}
    for i in range(count):
        name, size, offset = struct.unpack_from("<32sII", raw, 40 + i * 40)
        key = name.split(b"\0")[0].decode("ascii").upper()
        if not key or key in files or not size or payload + offset + size > len(raw):
            raise ValueError(f"Invalid ARX entry: {key}")
        files[key] = raw[payload + offset:payload + offset + size]
    return files


_CLUT256_INDICES = np.arange(256)
_CLUT256_ORDER = (_CLUT256_INDICES & 0xe7) | ((_CLUT256_INDICES & 8) << 1) | ((_CLUT256_INDICES & 16) >> 1)


@lru_cache(maxsize=4)
def executable(name):
    found = os.environ.get(f"MBAACC_{name.upper()}_EXE") or shutil.which(name)
    if found and Path(found).is_file():
        return str(found)
    if name == "ffmpeg":
        try:
            import imageio_ffmpeg
            return imageio_ffmpeg.get_ffmpeg_exe()
        except Exception:
            pass
    raise FileNotFoundError(f"Put {name} on PATH")


def ffmpeg(data: bytes, *options: str) -> bytes:
    command = [executable("ffmpeg"), "-nostdin", "-loglevel", "error", "-threads", "1",
               "-i", "pipe:0", *options]
    result = subprocess.run(command, input=data, capture_output=True)
    if result.returncode:
        raise ValueError(result.stderr.decode(errors="replace"))
    return result.stdout


def probe(source: bytes | Path):
    stdin = isinstance(source, bytes)
    command = [executable("ffprobe"), "-v", "error", "-show_format", "-show_streams",
               "-of", "json", "pipe:0" if stdin else str(source)]
    return json.loads(subprocess.run(command, input=source if stdin else None,
                                     stdout=subprocess.PIPE, check=True).stdout)


def agi(raw: bytes) -> Image.Image:
    """PSMT8 indices are linear on disc. Only the 256-entry GS CLUT swaps bits 3/4.
    PSMT4 holds two pixels per byte, low nibble first, in natural CLUT order.
    """
    if len(raw) < 48:
        raise ValueError("Truncated AGI header")
    width, height, start = struct.unpack_from("<HHI", raw, 24)
    mode = raw[16]
    if mode not in (4, 8) or not width or not height or width * height > 4096**2 or (width * height * 4) % mode:
        raise ValueError(f"Unsupported AGI: {mode}, {width} x {height}")
    colors = 256 if mode == 4 else 16
    if start != 48 + width * height * 4 // mode or len(raw) != start + colors * 4:
        raise ValueError(f"AGI bounds mismatch: {len(raw)} ({width} x {height})")
    clut = np.frombuffer(raw, np.uint8, offset=start).reshape(colors, 4).copy()
    pixels = np.frombuffer(raw, np.uint8, count=start - 48, offset=48)
    if colors == 256:
        clut = clut[_CLUT256_ORDER]
    else:
        pixels = np.column_stack((pixels & 15, pixels >> 4))
    clut[:, 3] = np.minimum((clut[:, 3].astype(np.uint16) * 255 + 64) // 128, 255)
    return Image.fromarray(clut[pixels.reshape(height, width)])


def adx(data: bytes):
    """Trim decoder padding to the sample count declared in the CRI ADX header."""
    if len(data) < 16:
        raise ValueError("Invalid ADX header")
    rate, count = struct.unpack_from(">II", data, 8)
    channels = data[7]
    if data[:2] != b"\x80\x00" or channels not in (1, 2) or not 8000 <= rate <= 96000:
        raise ValueError("Invalid ADX header")
    pcm = ffmpeg(data, "-f", "f32le", "-")
    samples = np.frombuffer(pcm, "<f4").reshape(-1, channels)
    if not count or not count <= len(samples) < count + 32:
        raise ValueError(f"Unexpected ADX sample count: {count} vs {len(samples)}")
    return samples[:count], rate


def stitch(left: bytes, right: bytes, *, height: int) -> Image.Image:
    """AA endings use 512+128. Gallery plates have a centred 320+320 visible area."""
    a, b = agi(left), agi(right)
    if a.size != (512, 512) or b.size not in {(128, 512), (512, 512)} or height not in (448, 480):
        raise ValueError(f"Unknown split image layout {a.size} + {b.size} at {height}")
    if b.width == 128:
        if height != 480:
            raise ValueError("AA ending must be 480 lines")
        a = a.crop((0, 0, 512, height))
        b = b.crop((0, 0, 128, height))
    else:
        top = (512 - height) // 2
        a = a.crop((192, top, 512, top + height))
        b = b.crop((0, top, 320, top + height))
    for half in (a, b):
        if half.convert("L").getextrema()[1] < 8:
            raise ValueError("Empty half of PS2 plate")
    result = Image.new("RGBA", (640, height))
    result.paste(a, (0, 0))
    result.paste(b, (a.width, 0))
    return result


def transcode_sfd(raw: bytes, path: Path):
    """Keep one 30 Hz picture per Sofdec frame, including the last reference frame."""
    info = probe(raw)
    if ({s["codec_name"] for s in info["streams"]} != {"mpeg2video", "adpcm_adx"}
            or next(s for s in info["streams"] if s["codec_type"] == "video")["avg_frame_rate"] != "30/1"):
        raise ValueError("Expected a 30 fps PS2 MPEG2/ADX movie")
    # Sofdec PTS can repeat. Reconstruct them from display order. Steam MPEG-1
    # uses frame_rate_code 5 (30 fps) despite ffprobe's r_frame_rate of 60/1.
    # Code 8 causes severe block corruption in the x86 quartz video decoder.
    data = ffmpeg(raw, "-xerror", "-map", "0:v:0", "-map", "0:a:0", "-map_metadata", "-1",
                  "-vf", "scale=640:480:flags=lanczos,setsar=1,settb=1/30,setpts=N", "-r", "30",
                  "-c:v", "mpeg1video", "-pix_fmt", "yuv420p", "-threads:v", "1",
                  "-b:v", "8000k", "-maxrate", "8000k", "-minrate", "8000k", "-bufsize", "1835008",
                  "-c:a", "mp2", "-ar", "44100", "-ac", "2", "-b:a", "192k",
                  "-f", "mpeg", "-")
    # FFmpeg leaves out sequence_end_code. Without it DirectShow drops a
    # picture at EOF. Use only existing zero stuffing in the final video PES,
    # preserving every packet length and timestamp, then close the system stream.
    pos = data.rfind(b"\x00\x00\x01\xe0")
    if pos < 0:
        raise ValueError("Missing MPEG-1 video packet")
    end = pos + 6 + int.from_bytes(data[pos + 4:pos + 6], "big")
    if end < pos + 16 or data[end - 8:end] != bytes(8) or data[end:end + 4] != b"\x00\x00\x01\xbe":
        raise ValueError("Unexpected MPEG-1 video padding")
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_suffix(path.suffix + ".tmp")
    try:
        tmp.write_bytes(data[:end - 4] + b"\x00\x00\x01\xb7" + data[end:] + b"\x00\x00\x01\xb9")
        tmp.replace(path)
    except Exception:
        tmp.unlink(missing_ok=True)
        raise
