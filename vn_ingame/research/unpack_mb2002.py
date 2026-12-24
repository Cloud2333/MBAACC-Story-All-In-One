"""Decode local MB 2002 archives into a standalone analysis directory."""

import argparse
from collections import Counter
from functools import lru_cache
from hashlib import sha256
from io import BytesIO
import json
from math import lcm
from pathlib import Path
import struct
from tempfile import TemporaryDirectory
import zipfile

import numpy as np
from pefile import PE
from PIL import Image

from mb2002_catalog import BASE, ENTRY_BYTES, Pack, audit, digest


DAT_HEADER = 0x444
DAT_MAGIC = bytes.fromhex("94f5914f92b791440000000000000000")
DAT_KEYS = (0x46C660, 0x46C638, 0x46C680, 0x46C6D4)


def checksum(data):
    return sha256(data).hexdigest()


def write_json(path, value):
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def mix(data, key):
    if not data:
        return data
    period = lcm(len(key), 256)
    cycle = bytes((key[i % len(key)] + i) & 255 for i in range(period))
    repeats, tail = divmod(len(data), period)
    mask = cycle * repeats + cycle[:tail]
    return np.bitwise_xor(np.frombuffer(data, dtype="u1"), np.frombuffer(mask, dtype="u1")).tobytes()


def original_keys(executable):
    with PE(executable) as exe:
        base = exe.OPTIONAL_HEADER.ImageBase
        keys = tuple(exe.get_data(address - base, 64).split(b"\0", 1)[0] for address in DAT_KEYS)
    if not all(keys):
        raise ValueError("Missing native inner format keys")
    return keys


def words(data, offset, count):
    return struct.unpack_from(f"<{count}I", data, offset)


def decode_llif(data):
    if not data.startswith(b"LLIF"):
        raise ValueError("EX3 LLIF signature mismatch")
    size, = words(data, 0x40, 1)
    cursor = 0x44
    if not size:
        size, = words(data, cursor, 1)
        cursor += 4
    output = bytearray()
    while len(output) < size:
        left = list(range(256))
        right = [0] * 256
        index = 0
        while index < 256:
            count = data[cursor]
            cursor += 1
            if count > 127:
                index += count - 127
                count = 0
            for _ in range(count + 1):
                if index >= 256:
                    break
                left[index] = data[cursor]
                cursor += 1
                if left[index] != index:
                    right[index] = data[cursor]
                    cursor += 1
                index += 1
        length, = struct.unpack_from(">H", data, cursor)
        cursor += 2
        end = cursor + length
        if not length or end > len(data):
            raise ValueError("LLIF compressed block outside entry")
        active = set()

        @lru_cache(maxsize=256)
        def expand(symbol):
            if left[symbol] == symbol:
                return bytes((symbol,))
            if symbol in active:
                raise ValueError("LLIF dictionary cycle")
            active.add(symbol)
            value = expand(left[symbol]) + expand(right[symbol])
            active.remove(symbol)
            if len(value) > size:
                raise ValueError("LLIF expansion exceeds declared size")
            return value

        encoded = data[cursor:end]
        symbols = {symbol: expand(symbol) for symbol in set(encoded)}
        output.extend(b"".join(map(symbols.__getitem__, encoded)))
        if len(output) > size:
            raise ValueError("LLIF output exceeds declared size")
        cursor = end
    return bytes(output)


def dat_tables(section, ordinal):
    if not section:
        return {}
    if ordinal == 1:
        record_offsets = words(section, 0x18, 1000)
        table_base, = words(section, 0x8CB8, 1)
        texture_offsets = words(section, table_base + 0x1C, 50)
        if any(value and value >= len(section) for value in record_offsets):
            raise ValueError("DAT first graphics section record offset outside data")
        if any(value and table_base + value >= len(section) for value in texture_offsets):
            raise ValueError("DAT texture offset outside data")
        texture_sizes = words(section, table_base + 0xD64, 50)
        return {
            "record_offsets": {index: value for index, value in enumerate(record_offsets) if value},
            "texture_table_offset": table_base,
            "textures": [{"slot": index, "offset": table_base + value, "side": texture_sizes[index]}
                         for index, value in enumerate(texture_offsets) if value],
        }
    records = words(section, 0x14, 3000)
    items = []
    for index, offset in enumerate(records):
        if offset == 0xFFFFFFFF:
            continue
        first, count = struct.unpack_from("<IH", section, offset + 0x2C)
        tile_start = 0x4F02 + first * 14
        tile_end = tile_start + 14 * count
        if offset + 0x34 > len(section) or tile_end > len(section):
            raise ValueError("DAT second graphics section table outside data")
        tiles = list(struct.iter_unpack("<7h", section[tile_start:tile_end]))
        items.append({"slot": index, "offset": offset, "first_tile": first, "tiles_s16": tiles})
    return {"format_byte": section[0x10], "sprite_records": items}


def unpack_dat(data, destination, keys):
    header_key, logic_key, graphics_key, _ = keys
    header = mix(data[:DAT_HEADER], header_key)
    if not header.startswith(DAT_MAGIC):
        raise ValueError("DAT inner header does not match the original loader")
    first_offset, first_size, second_offset, second_size = words(header, 0x14, 4)
    logic_end = first_offset or second_offset
    section_end = second_offset + second_size
    if not (DAT_HEADER <= logic_end <= len(data) and
            first_offset == logic_end and second_offset == first_offset + first_size and
            section_end + 0x4000 == len(data)):
        raise ValueError("DAT inner section boundaries do not cover payload")
    parts = (
        ("header.bin", 0, DAT_HEADER, header_key),
        ("motion.bin", DAT_HEADER, logic_end, logic_key),
        ("graphics_1.bin", first_offset, second_offset, graphics_key),
        ("graphics_2.bin", second_offset, section_end, graphics_key),
        ("unknown_tail.bin", section_end, len(data), None),
    )
    destination.mkdir()
    sections = {}
    tables = {}
    for filename, start, end, key in parts:
        original = data[start:end]
        if not original:
            continue
        decoded = header if not start else mix(original, key) if key else original
        if key and mix(decoded, key) != original:
            raise ValueError(f"{filename}: DAT segment round trip mismatch")
        (destination / filename).write_bytes(decoded)
        sections[filename] = {"offset": start, "bytes": end - start, "sha256": checksum(decoded)}
        if filename.startswith("graphics"):
            try:
                tables[filename] = dat_tables(decoded, 1 if filename == "graphics_1.bin" else 2)
            except (ValueError, struct.error) as exc:
                tables[filename] = {"status": "unresolved", "reason": str(exc)}
    offsets = words(header, 0x44, 256)
    metadata = {
        "signature_cp932": header[:8].decode("cp932"),
        "header_words": words(header, 0x10, 13),
        "motion_offset_candidates": {slot: offset for slot, offset in enumerate(offsets)
                                     if DAT_HEADER <= offset < logic_end},
        "sections": sections,
        "graphics_tables": tables,
        "unknown_tail_bytes": len(data) - section_end,
        "section_round_trip": True,
    }
    write_json(destination / "sections.json", metadata)
    return {"format": "native_dat", "sections": sections,
            "unresolved_graphics_tables": [name for name, value in tables.items() if value.get("status")]}


def inspect_wave(data):
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE" or words(data, 4, 1)[0] + 8 > len(data):
        raise ValueError("Invalid RIFF/WAVE extent")
    limit = words(data, 4, 1)[0] + 8
    pos, chunks = 12, {}
    while pos < limit:
        tag, size = struct.unpack_from("<4sI", data, pos)
        end = pos + 8 + size
        if end > limit:
            trailer = data[pos:limit]
            if b"data" in chunks and trailer.startswith(b'\r\nCut Silence by Kun\'s "PCM-MeX'):
                break
            raise ValueError("WAVE chunk outside RIFF")
        chunks[tag] = (pos + 8, size)
        pos = end + (size & 1)
    fmt, _ = chunks[b"fmt "]
    kind, channels, rate, byte_rate, block, bits = struct.unpack_from("<HHIIHH", data, fmt)
    size = chunks[b"data"][1]
    if not block or size % block:
        raise ValueError("WAVE data does not contain whole blocks")
    return {"format": "wave", "format_code": kind, "channels": channels, "rate_hz": rate,
            "bits": bits, "data_bytes": size, "trailer_bytes": limit - pos,
            "seconds": size / byte_rate if byte_rate else None}


def inspect_mp3(data):
    end = len(data)
    position = 0
    frames = samples = 0
    rate = None
    short_info_frame = False
    while position + 4 <= end:
        if data[position:position + 3] == b"TAG" and end - position == 128:
            position = end
            break
        header = int.from_bytes(data[position:position + 4], "big")
        version, layer = (header >> 19) & 3, (header >> 17) & 3
        if header >> 21 != 0x7FF or version != 3 or layer != 1:
            break
        rate_index, bitrate_index = (header >> 10) & 3, (header >> 12) & 15
        if rate_index == 3 or not 0 < bitrate_index < 15:
            break
        frame_rate = (44100, 48000, 32000)[rate_index]
        if rate is not None and rate != frame_rate:
            raise ValueError("MP3 sample rate changed")
        rate = frame_rate
        bitrate = (0, 32, 40, 48, 56, 64, 80, 96, 112, 128, 160, 192, 224, 256, 320)[bitrate_index]
        size = 144000 * bitrate // rate + ((header >> 9) & 1)
        if (position == 0 and b"Info" in data[4:64] and
                data[size - 1:size + 1] in (b"\xff\xfa", b"\xff\xfb") and data[size] != 0xFF):
            size -= 1
            short_info_frame = True
        if position + size > end:
            break
        position += size
        frames += 1
        samples += 1152
    if not frames:
        raise ValueError("No MPEG-1 Layer III frames")
    tail = end - position
    return {"format": "mp3_mpeg1_layer3", "frames": frames, "rate_hz": rate,
            "seconds": samples / rate, "short_info_frame": short_info_frame,
            "unparsed_tail_bytes": tail, "status": "partial" if tail else "parsed"}


def inspect_fixed(data, name, destination, charsel_key):
    extension = Path(name).suffix.lower()
    count, = words(data, 0, 1)
    if name == "CHARSEL.CT":
        if len(data) != 4 + count * 136:
            raise ValueError("Invalid CHARSEL record count")
        decoded = mix(data[4:], charsel_key)
        destination.write_bytes(data[:4] + decoded)
        return {"format": "charsel_ct", "record_count": count, "record_bytes": 136,
                "embedded_cipher_decoded": True}
    if extension == ".wmt":
        complete, tail = divmod(len(data) - 4, 156)
        records = [{"index": index, "offset": 4 + 156 * index,
                    "selector_words": words(data, 4 + 156 * index, 2)}
                   for index in range(complete)]
        return {"format": "wmt", "declared_records": count, "record_bytes": 156,
                "complete_records": complete, "partial_tail_bytes": tail,
                "records": records, "status": "partial" if complete != count or tail else "parsed"}
    if extension == ".cpf":
        if len(data) != 0x2F36C:
            raise ValueError("CPF size differs from native slot stride")
        groups = []
        for group in range(100):
            steps = []
            for index in range(43):
                offset = 0xBC + (group * 43 + index) * 44
                record = data[offset:offset + 44]
                if any(record):
                    duration, variation = struct.unpack_from("<hh", record, 2)
                    steps.append({"index": index, "offset": offset, "duration": duration,
                                  "duration_variation": variation, "flags": words(record, 0x18, 1)[0],
                                  "record_hex": record.hex()})
            if steps:
                groups.append({"group": group, "steps": steps})
        sidecar = destination.with_name(destination.name + ".json")
        write_json(sidecar, {"group_count": 100, "steps_per_group": 43, "step_bytes": 44,
                             "unknown_tail_offset": 0xBC + 100 * 43 * 44, "groups": groups})
        return {"format": "cpf", "native_slot_bytes": len(data), "first_u32": count,
                "table_index": sidecar.name, "status": "partial"}
    if extension in (".ct", ".ct2"):
        full = len(data) >= 0x1190
        observed, tail = divmod(max(0, min(len(data), 0x1134) - 4), 44)
        return {"format": extension[1:], "declared_records": count, "record_bytes": 44,
                "observed_slots": observed, "remaining_table_bytes": tail,
                "native_tail_offset": 0x1134 if full else None,
                "status": "parsed" if full and count <= observed else "partial"}
    if extension == ".fnt":
        count, width, height, packing, shades = struct.unpack_from("<3H2B", data)
        bitmap_offset = 8 + 2 * 0x7EFF
        stride, remainder = divmod(width * height, packing)
        if remainder or len(data) != bitmap_offset + count * stride:
            raise ValueError("FNT extent does not match glyph count")
        table = struct.unpack_from("<32511H", data, 8)
        if any(index != 0xFFFF and index >= count for index in table):
            raise ValueError("FNT invalid glyph index")
        return {"format": "fnt", "glyphs": count, "width": width, "height": height,
                "packing": packing, "shades": shades, "bitmap_offset": bitmap_offset, "glyph_bytes": stride}
    raise ValueError("Unrecognized fixed table")


def decode_entry(name, data, target, keys):
    extension = Path(name).suffix.lower()
    destination = target / name
    if extension == ".dat" or not extension:
        metadata = unpack_dat(data, destination, keys)
        metadata["output"] = name
        return metadata
    if extension == ".ex3":
        decoded = decode_llif(data)
        if decoded.startswith(b"BM"):
            with Image.open(BytesIO(decoded)) as image:
                image.load()
                metadata = {"format": "llif_bmp", "embedded_filename": data[4:0x40].split(b"\0", 1)[0].decode("cp932"),
                            "width": image.width, "height": image.height, "mode": image.mode}
            destination = destination.with_suffix(".bmp")
        else:
            metadata = {"format": "llif_other", "signature": decoded[:8].hex(), "status": "partial"}
            destination = destination.with_suffix(".bin")
        destination.write_bytes(decoded)
    else:
        destination.write_bytes(data)
        if extension == ".wav":
            metadata = inspect_wave(data)
        elif extension == ".mp3":
            metadata = inspect_mp3(data)
        elif extension == ".txt":
            text = data.decode("cp932", "strict")
            metadata = {"format": "cp932_text", "lines": len(text.splitlines())}
        else:
            metadata = inspect_fixed(data, name, destination, keys[-1])
    metadata["output"] = destination.name
    metadata["output_sha256"] = checksum(destination.read_bytes())
    return metadata


def check_zip(path, inputs):
    fingerprints = {}
    with zipfile.ZipFile(path) as archive:
        for source in inputs:
            name = "MB.EXE" if source["file"].lower().endswith(".exe") else source["file"]
            member, = (item for item in archive.infolist() if item.filename.split("/")[-1].upper() == name.upper())
            result = sha256()
            with archive.open(member) as stream:
                for block in iter(lambda: stream.read(1 << 20), b""):
                    result.update(block)
            if member.file_size != source["bytes"] or result.hexdigest() != source["sha256"]:
                raise ValueError(f"ZIP does not match the verified ISO input: {member.filename}")
            fingerprints[name] = {"member": member.filename, "sha256": result.hexdigest()}
    return fingerprints


def export_original(root, output, other_zip):
    if output.exists():
        raise FileExistsError(output)
    native = audit(root)
    alternate = check_zip(other_zip, native["inputs"]) if other_zip else None
    keys = original_keys(root / "MELTYB~1_MB.EXE")
    source = root / "mb2002_iso" / "MeltyBlood"
    output.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(dir=output.parent, prefix=".mb2002-") as temporary:
        temp = Path(temporary) / "original"
        temp.mkdir()
        inventory = []
        for item in native["packs"]:
            pack = Pack(source / item["pack"])
            folder = temp / pack.path.stem
            folder.mkdir()
            files = []
            for index, entry in enumerate(pack.entries.values()):
                if Path(entry.name).name != entry.name or ":" in entry.name:
                    raise ValueError(f"Non-leaf archive entry: {entry.name}")
                data = pack.read(entry)
                if len(data) != entry.size:
                    raise ValueError(f"Archive entry shortened: {entry.name}")
                row = {**vars(entry), "index": index, "record_offset": 8 + ENTRY_BYTES * index,
                       "payload_sha256": checksum(data)}
                try:
                    row.update(decode_entry(entry.name, data, folder, keys))
                except (OSError, ValueError, KeyError, IndexError, struct.error) as exc:
                    raw = folder / (entry.name + ".raw")
                    raw.write_bytes(data)
                    row.update(status="decode_error", reason=str(exc), output=raw.name)
                row.setdefault("status", "partial" if row.get("unresolved_graphics_tables") else "parsed")
                files.append(row)
            counts = dict(Counter(row["status"] for row in files))
            index_path = folder / "index.json"
            write_json(index_path, {"archive": item["pack"], "payload_xor": not item["raw_payload"],
                                    "status_counts": counts, "files": files})
            inventory.append({"archive": item["pack"], "entries": len(files), "status_counts": counts,
                              "index": f"{folder.name}/index.json"})
            print(item["pack"], len(files), counts, flush=True)
        write_json(temp / "routes.json", {key: native[key] for key in ("chapters", "numbered_mp3", "stage_info")})
        write_json(temp / "manifest.json", {"inputs": native["inputs"], "secondary_zip": alternate,
                                           "archives": inventory})
        for item in native["inputs"]:
            path = root / item["file"] if item["file"].lower().endswith(".exe") else source / item["file"]
            if digest(path, 0, item["bytes"]) != item["sha256"]:
                raise ValueError(f"Input changed during analysis: {path}")
        temp.rename(output)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source-root", type=Path)
    parser.add_argument("--zip", type=Path, dest="other_zip")
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()
    root = args.source_root or Path((BASE / ".build" / "original-path.txt").read_text(encoding="utf-8-sig").strip())
    export_original(root, args.out.resolve(), args.other_zip)


if __name__ == "__main__":
    main()
