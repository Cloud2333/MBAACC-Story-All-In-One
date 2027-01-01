"""Read the Steam MBAACC FilePacHeaderA archives without modifying them."""

import argparse
from collections import Counter
from collections.abc import Callable
from contextlib import contextmanager
from dataclasses import dataclass
from functools import lru_cache
import os
from pathlib import Path, PurePosixPath
import struct


@lru_cache(maxsize=1024)
def _keystream_period(seed, step):
    s0, s1, s2, s3 = seed.to_bytes(4, "little")
    # Keystream repeats strictly every 256 4-byte blocks (1024 bytes).
    period = bytearray(1024)
    for i in range(256):
        inc = (i * step) & 0xff
        off = i * 4
        period[off] = (s0 + inc) & 0xff
        period[off + 1] = (s1 + inc) & 0xff
        period[off + 2] = (s2 + inc) & 0xff
        period[off + 3] = (s3 + inc) & 0xff
    return bytes(period)


def xor_region(data, seed, step):
    n = len(data)
    if not n:
        return b""
    period = _keystream_period(seed, step & 0xff or 1)
    if n <= 1024:
        mask = period[:n]
    else:
        reps, rem = divmod(n, 1024)
        mask = period * reps + period[:rem]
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


@dataclass(frozen=True)
class _Batch:
    """Entry metadata and a reader borrowing a handle for the enclosing with block."""
    entries: dict[str, Entry]
    read: Callable[[str], bytes]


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
                    or self.body + body_size != os.fstat(stream.fileno()).st_size or not self.window):
                raise ValueError(f"{path}: inconsistent header")

            folder_raw = stream.read(268 * folders)
            file_raw = stream.read(44 * files)
            if len(folder_raw) != 268 * folders or len(file_raw) != 44 * files:
                raise ValueError(f"{path}: truncated directory tables")

            populated = []
            for pos in range(0, len(folder_raw), 268):
                _, start, size = struct.unpack_from("<3I", folder_raw, pos)
                if not size:
                    continue
                name = unpack_name(folder_raw[pos + 12:pos + 268], self.seed, size).replace("\\", "/")
                populated.append((start, name))

            file_table = []
            for pos in range(0, len(file_raw), 44):
                offset, _, size = struct.unpack_from("<3I", file_raw, pos)
                if offset + size > body_size:
                    raise ValueError(f"{path}: entry exceeds archive")
                file_table.append((offset, size, unpack_name(file_raw[pos + 12:pos + 44], self.seed, size)))

            ranges = populated if populated else [(0, ".")]
            ranges.append((files, ""))
            if ranges[0][0] != 0 or any(start > stop for (start, _), (stop, _) in zip(ranges, ranges[1:])):
                raise ValueError(f"{path}: non-monotonic directory ranges")
            for (start, folder), (stop, _) in zip(ranges, ranges[1:]):
                folder_path = PurePosixPath(folder)
                for offset, size, name in file_table[start:stop]:
                    entry_path = (folder_path / name).as_posix()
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

    @contextmanager
    def batch(self):
        """Pass one private reader through helpers that also inspect the index."""
        with self.batch_reader() as read:
            yield _Batch(self.entries, read)


class PackPool:
    """One build's archive indexes. Open streams belong to individual batch readers."""

    def __init__(self, packs=None):
        self._packs = {} if packs is None else packs

    @classmethod
    def coerce(cls, packs=None):
        # Older Python callers pass a mutable path-to-FilePac dictionary.
        return packs if isinstance(packs, cls) else cls(packs)

    def open(self, path: Path) -> FilePac:
        key = Path(path).resolve()
        if key not in self._packs:
            self._packs[key] = FilePac(key)
        return self._packs[key]


def open_pac(path: Path, packs=None):
    """Without a supplied pool an ordinary caller always gets a fresh index."""
    return PackPool.coerce(packs).open(path)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("archives", nargs="+", type=Path)
    parser.add_argument("--list", action="store_true")
    parser.add_argument("--extract", metavar="PATH")
    parser.add_argument("--out", type=Path)
    args = parser.parse_args()
    if args.extract and (len(args.archives) != 1 or not args.out):
        parser.error("--extract requires one archive and --out")
    if args.extract and args.out.exists() and any(args.out.samefile(path) for path in args.archives):
        parser.error("--out must differ from every input archive")

    for path in args.archives:
        pack = FilePac(path)
        if args.extract:
            args.out.parent.mkdir(parents=True, exist_ok=True)
            args.out.write_bytes(pack.read(args.extract))
            continue
        extensions = Counter(PurePosixPath(name).suffix for name in pack.entries)
        print(path.name, len(pack.entries), dict(extensions.most_common()))
        if args.list:
            for entry in pack.entries.values():
                print(f"{entry.offset:10} {entry.size:10} {entry.path}")


if __name__ == "__main__":
    main()
