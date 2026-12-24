"""Project paths and file readers shared by builders and offline checks."""
import json
from pathlib import Path
from hashlib import sha256


SOURCE = Path(__file__).resolve().parents[1]
DATA = SOURCE / "data"
MOD = SOURCE.parent
STOCK_EXE = "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46"


def read_json(path):
    return json.loads(path.read_text(encoding="utf-8"))


def require(condition, message):
    if not condition:
        raise ValueError(message)


def unique_pairs(pairs):
    result = {}
    for key, value in pairs:
        require(key not in result, f"Duplicate key {key}")
        result[key] = value
    return result


def read_unique_json(path, encoding="utf-8", *, hashes=None):
    raw = path.read_bytes()
    if hashes is not None:
        hashes[path] = sha256_bytes(raw)
    try:
        return json.loads(raw.decode(encoding), object_pairs_hook=unique_pairs)
    except ValueError as exc:
        raise ValueError(f"{path}: {exc}") from exc


def sha256_bytes(raw):
    return sha256(raw).hexdigest()


def sha256_file(path):
    result = sha256()
    with path.open("rb") as stream:
        while block := stream.read(1024 * 1024):
            result.update(block)
    return result.hexdigest()


digest = sha256_file


def starts_with(path, signature):
    with path.open("rb") as stream:
        return stream.read(len(signature)) == signature


def load_translations(paths):
    entries = {}
    for file in paths:
        for line in file.read_text(encoding="utf-8").splitlines():
            row = json.loads(line)
            if "zh" in row:
                entries[row["key"]] = row
    return entries
