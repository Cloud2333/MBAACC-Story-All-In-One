"""Read the 72-byte PKFileInfo records used by the AC PC donors."""
from __future__ import annotations

from dataclasses import dataclass
import struct

from asset_io import require
from mb2002_catalog import COUNT_AND_SIZE_MASK

_HEADER = 24
_RECORD = struct.Struct("<63sxII")


@dataclass(frozen=True)
class Record:
    leaf: bytes
    offset: int
    size: int

    def payload(self, raw: bytes) -> bytes:
        data = raw[self.offset:self.offset + self.size]
        require(len(data) == self.size, f"Short AC payload: {self.leaf!r}")
        head = bytes(
            value ^ ((self.leaf[j % len(self.leaf)] + j + 3) & 255)
            for j, value in enumerate(data[:0x7B9])
        )
        return head + data[0x7B9:]


class AcPack:
    """Validate the directory once. Donor-specific names, counts and formats stay with callers."""

    def __init__(self, raw: bytes):
        require(len(raw) >= _HEADER and raw.startswith(b"PKFileInfo"), "Invalid AC header")
        self.raw = raw
        self.count = struct.unpack_from("<I", raw, 20)[0] ^ COUNT_AND_SIZE_MASK
        self.body = _HEADER + _RECORD.size * self.count
        require(self.body <= len(raw), "Truncated AC directory")

    def record(self, index: int) -> Record:
        require(0 <= index < self.count, f"Invalid AC entry index: {index}")
        name, offset, size = _RECORD.unpack_from(self.raw, _HEADER + index * _RECORD.size)
        leaf = bytes(v ^ ((0x4E + 3 * index * j) & 255) for j, v in enumerate(name))
        leaf = leaf.split(b"\0", 1)[0]
        size ^= COUNT_AND_SIZE_MASK
        require(leaf and self.body <= offset and offset + size <= len(self.raw),
                f"Invalid AC entry: {index}")
        return Record(leaf, offset, size)
