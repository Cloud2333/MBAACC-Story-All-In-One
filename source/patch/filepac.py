"""Read the Steam MBAACC FilePacHeaderA archives without modifying them."""

import argparse
from collections import Counter
from contextlib import contextmanager
from dataclasses import dataclass
from pathlib import Path, PurePosixPath
import struct


def xor_region(data, seed, step):
    n = len(data)
    if not n:
        return b""
    step = step & 0xff or 1
    s0, s1, s2, s3 = seed.to_bytes(4, "little")
    # Keystream repeats strictly every 256 4-byte blocks (1024 bytes).
    blocks = min((n + 3) // 4, 256)
    period = bytearray(blocks * 4)
    for i in range(blocks):
        inc = (i * step) & 0xff
        off = i * 4
        period[off] = (s0 + inc) & 0xff
        period[off + 1] = (s1 + inc) & 0xff
        period[off + 2] = (s2 + inc) & 0xff
        period[off + 3] = (s3 + inc) & 0xff
    if n <= len(period):
        mask = bytes(period[:n])
    else:
        reps, rem = divmod(n, len(period))
        mask = bytes(period) * reps + bytes(period[:rem])
    return (int.from_bytes(data, "little") ^ int.from_bytes(mask, "little")).to_bytes(n, "little")


def unpack_name(raw, seed, size):
    return xor_region(raw, seed, size).split(b"\0", 1)[0].decode("cp932")


def crypt_payload(data, seed, step, window):
    lead = xor_region(data[:window], seed, step)
    if len(data) >= 2 * window:
        # Steam applies the same keystream independently at each end.
        return lead + data[window:-window] + xor_region(data[-window:], seed, step)
    return lead + data[window:]


@dataclass(frozen=True)
class Entry:
    path: str
    offset: int
    size: int


class FilePac:
    def __init__(self, path):
        self.path = Path(path)
        self.entries = {}
        with self.path.open("rb") as stream:
            header = stream.read(52)
            if len(header) != 52 or header[:16] != b"FilePacHeaderA\0\0":
                raise ValueError(f"{path}: unexpected signature")
            version, self.seed, self.body, body_size, folders, files = struct.unpack_from(
                "<6I", header, 16
            )
            _, self.step, self.window = struct.unpack_from("<3I", header, 40)
            if (version != 1 or self.body != 52 + 268 * folders + 44 * files
                    or self.body + body_size != self.path.stat().st_size or not self.window):
                raise ValueError(f"{path}: inconsistent header")

            self.header = header
            folder_raw = stream.read(268 * folders)
            file_raw = stream.read(44 * files)
            if len(folder_raw) != 268 * folders or len(file_raw) != 44 * files:
                raise ValueError(f"{path}: truncated directory tables")

            self.folder_table = []
            directories = []
            for pos in range(0, len(folder_raw), 268):
                index = folder_raw[pos:pos + 268]
                self.folder_table.append(index)
                _, start, size = struct.unpack_from("<3I", index)
                name = unpack_name(index[12:], self.seed, size).replace("\\", "/")
                directories.append((start, size, name))

            self.file_table = []
            file_table = []
            for pos in range(0, len(file_raw), 44):
                index = file_raw[pos:pos + 44]
                self.file_table.append(index)
                offset, _, size = struct.unpack_from("<3I", index)
                if offset + size > body_size:
                    raise ValueError(f"{path}: entry exceeds archive")
                file_table.append((offset, size, unpack_name(index[12:], self.seed, size)))

            populated = [(start, name) for start, size, name in directories if size]
            ranges = [(0, ".")] if not populated else populated
            ranges.append((files, ""))
            for (start, folder), (stop, _) in zip(ranges, ranges[1:]):
                for offset, size, name in file_table[start:stop]:
                    entry_path = (PurePosixPath(folder) / name).as_posix()
                    key = entry_path.lower()
                    if key in self.entries:
                        raise ValueError(f"{path}: duplicate {entry_path}")
                    self.entries[key] = Entry(entry_path, self.body + offset, size)
            if len(self.entries) != files:
                raise ValueError(f"{path}: directory assignment dropped entries")

    def read(self, name):
        entry = self.entries[name.replace("\\", "/").lower()]
        with self.path.open("rb") as stream:
            return self._read_entry(stream, entry)

    def _read_entry(self, stream, entry):
        stream.seek(entry.offset)
        data = stream.read(entry.size)
        if len(data) != entry.size:
            raise ValueError(f"short read: {self.path} {entry.path}")
        return crypt_payload(data, self.seed, self.step, self.window)

    @contextmanager
    def batch_reader(self):
        """Yield a sequential reader with a private handle for this batch."""
        with self.path.open("rb") as stream:
            def read(name):
                return self._read_entry(stream, self.entries[name.replace("\\", "/").lower()])
            yield read

    def replace(self, output, changes):
        output = Path(output)
        if output.resolve() == self.path.resolve():
            raise ValueError("write the localized archive to a separate path")
        if missing := changes.keys() - self.entries.keys():
            raise KeyError(sorted(missing))
        entries = list(self.entries.items())
        offsets = [0]
        for name, entry in entries:
            offsets.append(offsets[-1] + (len(changes[name]) if name in changes else entry.size))

        header = bytearray(self.header)
        struct.pack_into("<I", header, 28, offsets[-1])
        folders = list(self.folder_table)
        populated = [(i, start, size) for i, raw in enumerate(folders)
                     for _, start, size in [struct.unpack_from("<3I", raw)] if size]
        for row, (index, start, size) in enumerate(populated):
            stop = populated[row + 1][1] if row + 1 < len(populated) else len(entries)
            name = xor_region(folders[index][12:], self.seed, size)
            new_size = offsets[stop] - offsets[start]
            folders[index] = (struct.pack("<3I", offsets[start], start, new_size)
                              + xor_region(name, self.seed, new_size))

        temp = output.with_suffix(output.suffix + ".tmp")
        try:
            with self.path.open("rb") as source, temp.open("wb") as dest:
                dest.write(header)
                dest.writelines(folders)
                for index, (_, entry) in enumerate(entries):
                    raw = self.file_table[index]
                    flags = struct.unpack_from("<I", raw, 4)[0]
                    size = offsets[index + 1] - offsets[index]
                    name_field = xor_region(raw[12:], self.seed, entry.size)
                    dest.write(struct.pack("<3I", offsets[index], flags, size))
                    dest.write(xor_region(name_field, self.seed, size))
                for name, entry in entries:
                    if name in changes:
                        dest.write(crypt_payload(changes[name], self.seed, self.step, self.window))
                    else:
                        source.seek(entry.offset)
                        remaining = entry.size
                        while remaining:
                            block = source.read(min(remaining, 1 << 20))
                            if not block:
                                raise OSError(f"{self.path}: truncated {name}")
                            dest.write(block)
                            remaining -= len(block)
            if not changes and temp.stat().st_size != self.path.stat().st_size:
                raise ValueError("round-trip archive size differs")
            temp.replace(output)
        except BaseException:
            temp.unlink(missing_ok=True)
            raise


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("archives", nargs="+", type=Path)
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--extract", metavar="PATH")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    if args.extract and (len(args.archives) != 1 or not args.out):
        parser.error("--extract requires one archive and --out")

    for path in args.archives:
        pack = FilePac(path)
        if args.extract:
            args.out.write_bytes(pack.read(args.extract))
            continue
        extensions = Counter(PurePosixPath(name).suffix for name in pack.entries)
        print(path.name, len(pack.entries), dict(extensions.most_common()))
        if args.list:
            for entry in pack.entries.values():
                print(f"{entry.offset:10} {entry.size:10} {entry.path}")


if __name__ == "__main__":
    main()
