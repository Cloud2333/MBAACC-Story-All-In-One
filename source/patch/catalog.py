"""MBAACC v2 release format, reference lookup and atomic stage I/O (no Steam writes)."""
from __future__ import annotations

from dataclasses import asdict, dataclass, fields
from functools import cached_property, lru_cache
import json
import os
from pathlib import Path
import re
import shutil
import stat
from tempfile import NamedTemporaryFile, mkdtemp
from types import MappingProxyType
from typing import Mapping

from asset_io import require, sha256_bytes, sha256_file as file_hash, unique_pairs

SCHEMA, ABI = 2, 1
LEGACY_LOCALES = ("jpn", "eng", "zh", "kor", "rus")
LOCALES = (*LEGACY_LOCALES, "fra", "spa")
LOCAL_ENCODINGS = {
    "zh": ("bitmap-zh", "cp936-ui"),
    "kor": ("bitmap-kor", "cp949-ui"),
    "rus": ("bitmap-rus", "cp1251-ui"),
    "fra": ("bitmap-fra", "cp1252-ui"),
    "spa": ("bitmap-spa", "cp1252-ui"),
}
LEGACY_MODES = ("base", "vn", "react", "mbac", "boss_rush", "drama", "heroine12", "vs")
MODES = (*LEGACY_MODES, "special")
LAYERS = (*LOCALES, "common")
PACKS = tuple(f"{n:04}.p" for n in range(9))
STOCK_FILES = ("MBAA.exe", "steam_api.dll", *PACKS)

_LOCALES_SET = frozenset(LOCALES)
_MODES_SET = frozenset(MODES)
_LAYERS_SET = frozenset(LAYERS)
_PACKS_SET = frozenset(PACKS)
_CONTAINERS_SET = frozenset(("", *PACKS))
_STOCK_FILES_SET = frozenset(STOCK_FILES)
_BASE_ENCODINGS = frozenset(("ascii-control", "cp932", "bitmap-stock", "utf8", "binary"))
_ROUTE_ENTRY_FIELDS = frozenset(("action", "file_id", "rel_path"))
_DEVICE = re.compile(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\..*)?", re.ASCII)
_INVALID_PATH_CHARS = re.compile(r'[\x00-\x1f\x7f:*?"<>|]')
_HEX_RE = {
    20: re.compile(r"[0-9a-f]{20}", re.ASCII),
    64: re.compile(r"[0-9a-f]{64}", re.ASCII),
}


# --- Path Normalization & Canonical JSON ---


@lru_cache(maxsize=16384)
def _normalize_path(path: str) -> str:
    require(path.isascii(), f"non-ASCII resource path: {path!r}")
    path = path.replace("\\", "/").lower()
    while path.startswith("./"):
        path = path[2:]
    require(0 < len(path) < 260 and not path.startswith("/") and not path.endswith("/")
            and not _INVALID_PATH_CHARS.search(path),
            f"absolute or invalid path: {path!r}")
    parts = []
    for part in path.split("/"):
        if not part:
            continue
        require(not part.endswith((" ", ".")) and not _DEVICE.fullmatch(part),
                f"unsafe path component: {path!r}")
        parts.append(part)
    key = "/".join(parts)
    require(0 < len(key) < 260, f"invalid resource path length: {path!r}")
    return key


def normalize_path(path: str) -> str:
    """Normalize a host resource key. Manifest paths must already be canonical."""
    require(isinstance(path, str), f"non-ASCII resource path: {path!r}")
    return _normalize_path(path)


def canonical(value) -> bytes:
    if isinstance(value, MappingProxyType):
        value = dict(value)
    return (json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False,
                       separators=(",", ":")) + "\n").encode("utf-8")


def _hex(value, length=64):
    pattern = _HEX_RE.get(length)
    if pattern is None:
        pattern = re.compile(rf"[0-9a-f]{{{length}}}", re.ASCII)
    return isinstance(value, str) and bool(pattern.fullmatch(value))


def _keys(obj, names, where):
    expected = names if isinstance(names, (set, frozenset)) else set(names)
    require(isinstance(obj, Mapping) and obj.keys() == expected, f"invalid {where} fields")


def _header(obj, cls):
    _keys(obj, (f.name for f in fields(cls)), cls.__name__)
    require(type(obj["schema"]) is int and obj["schema"] == SCHEMA and
            type(obj["abi"]) is int and obj["abi"] == ABI and _hex(obj["rev"], 20),
            f"bad schema, ABI or revision in {cls.__name__}")


# --- Schema Records ---


@dataclass(frozen=True)
class FileRecord:
    id: str
    mode: str
    lang: str
    rel_path: str
    bytes: int
    sha256: str
    encoding: str
    font_set_id: str
    container: str
    original_entry: str
    allowed_modes: tuple[str, ...]

    def __post_init__(self):
        require(isinstance(self.allowed_modes, (tuple, list)), f"bad allowed_modes: {self.id}")
        object.__setattr__(self, "allowed_modes", tuple(self.allowed_modes))

    @classmethod
    def from_bytes(cls, data: bytes, **metadata) -> FileRecord:
        return cls(bytes=len(data), sha256=sha256_bytes(data), **metadata)

    def validate(self):
        require(all(isinstance(v, str) for v in (self.id, self.mode, self.lang, self.rel_path,
                                                 self.sha256, self.encoding, self.font_set_id,
                                                 self.container, self.original_entry)),
                f"bad file string field: {self.id!r}")
        require(self.lang in _LAYERS_SET and self.mode in _MODES_SET, f"bad file scope: {self.id}")
        require(all(isinstance(m, str) for m in self.allowed_modes)
                and self.mode in self.allowed_modes
                and _MODES_SET.issuperset(self.allowed_modes)
                and len(set(self.allowed_modes)) == len(self.allowed_modes),
                f"bad allowed_modes: {self.id}")
        prefix = f"{self.lang}/{self.mode}/"
        keys = (self.id,) if self.id == self.rel_path else (self.id, self.rel_path)
        for key in keys:
            require(normalize_path(key) == key and key.startswith(prefix), f"scope/path mismatch: {key}")
        require(not self.rel_path.endswith(".p") and
                _LAYERS_SET.isdisjoint(self.rel_path.split("/")[2:-1]),
                f"archive or nested language: {self.rel_path}")
        require(type(self.bytes) is int and self.bytes >= 0 and _hex(self.sha256),
                f"bad size or digest: {self.id}")
        require(self.container in _CONTAINERS_SET
                and (not self.container or self.original_entry), f"bad origin: {self.id}")
        if self.original_entry:
            normalize_path(self.original_entry)
        require(self.encoding in _BASE_ENCODINGS
                or self.encoding in LOCAL_ENCODINGS.get(self.lang, ()),
                f"bad encoding in {self.lang}: {self.id}")


_FILE_RECORD_FIELDS = frozenset(f.name for f in fields(FileRecord))


@dataclass(frozen=True)
class RouteEntry:
    action: str
    file_id: str = ""
    rel_path: str = ""

    @classmethod
    def override(cls, record: FileRecord) -> RouteEntry:
        return cls("override", record.id, record.rel_path)

    @classmethod
    def parse(cls, obj) -> RouteEntry:
        if isinstance(obj, cls):
            return obj
        require(isinstance(obj, Mapping), "invalid route")
        if obj.keys() == {"action"}:
            action = obj["action"]
            if action == "stock":
                return _STOCK_ROUTE if cls is RouteEntry else cls(action)
            if action == "absent":
                return _ABSENT_ROUTE if cls is RouteEntry else cls(action)
        _keys(obj, _ROUTE_ENTRY_FIELDS, "route")
        return cls(**obj)

    def validate(self, mode, layer, records):
        if self.action in ("stock", "absent"):
            require(self.file_id == self.rel_path == "", "passthrough or absent with file")
            return
        require(self.action == "override" and isinstance(self.file_id, str) and self.file_id in records,
                f"invalid action or dangling file_id: {self.file_id}")
        target = records[self.file_id]
        require(target.rel_path == self.rel_path and target.lang == layer
                and mode in target.allowed_modes, f"route scope or path mismatch: {self.file_id}")


Routes = Mapping[str, Mapping[str, Mapping[str, RouteEntry]]]
_STOCK_ROUTE = RouteEntry("stock")
_ABSENT_ROUTE = RouteEntry("absent")


def _routes(raw, records, *, building=False) -> Routes:
    require(isinstance(raw, Mapping), "invalid routes")
    result = {}
    for mode, layers in raw.items():
        require(mode in _MODES_SET and isinstance(layers, Mapping), f"invalid route mode: {mode}")
        result[mode] = {}
        for lang, items in layers.items():
            require(lang in _LAYERS_SET and isinstance(items, Mapping), f"invalid route language: {lang}")
            table = result[mode][lang] = {}
            for path, value in items.items():
                key = normalize_path(path)
                require((building or path == key) and key not in table and key not in _PACKS_SET,
                        f"noncanonical, duplicate or protected route: {path}")
                entry = RouteEntry.parse(value)
                entry.validate(mode, lang, records)
                table[key] = entry
    return result


@dataclass(frozen=True)
class Catalog:
    rev: str
    stock_hashes: Mapping[str, str]
    files: tuple[FileRecord, ...]
    routes: Routes
    locales: tuple[str, ...] = LOCALES
    modes: tuple[str, ...] = MODES
    schema: int = SCHEMA
    abi: int = ABI

    def __post_init__(self):
        routes = {mode: MappingProxyType({lang: MappingProxyType(dict(table))
                                        for lang, table in layers.items()})
                  for mode, layers in self.routes.items()}
        object.__setattr__(self, "routes", MappingProxyType(routes))
        object.__setattr__(self, "stock_hashes", MappingProxyType(dict(self.stock_hashes)))
        for key in ("files", "locales", "modes"):
            object.__setattr__(self, key, tuple(getattr(self, key)))

    @cached_property
    def by_id(self) -> Mapping[str, FileRecord]:
        return MappingProxyType({f.id: f for f in self.files})

    def to_dict(self):
        # Build plain dicts directly instead of dataclasses.asdict (which deep-copies every field).
        routes = {
            mode: {
                lang: {
                    key: {"action": route.action, "file_id": route.file_id, "rel_path": route.rel_path}
                    for key, route in table.items()
                }
                for lang, table in layers.items()
            }
            for mode, layers in self.routes.items()
        }
        files = [
            {
                "id": f.id, "mode": f.mode, "lang": f.lang, "rel_path": f.rel_path,
                "bytes": f.bytes, "sha256": f.sha256, "encoding": f.encoding,
                "font_set_id": f.font_set_id, "container": f.container,
                "original_entry": f.original_entry, "allowed_modes": list(f.allowed_modes),
            }
            for f in self.files
        ]
        return dict(rev=self.rev, stock_hashes=dict(self.stock_hashes),
                    files=files, routes=routes, locales=list(self.locales), modes=list(self.modes),
                    schema=self.schema, abi=self.abi)

    def require_same_content(self, expected: Catalog):
        """Compare the entire verified tree against an independently assembled catalog."""
        if self == expected:
            return
        require(self.stock_hashes == expected.stock_hashes, "Unexpected stock set")
        require(self.by_id.keys() == expected.by_id.keys(), "Unexpected master inventory")
        for record in self.files:
            require(record == expected.by_id[record.id], f"Master record differs: {record.id}")
        require(self.routes.keys() == expected.routes.keys(), "Master route modes differ")
        for mode in sorted(self.routes):
            self_layers, expected_layers = self.routes[mode], expected.routes[mode]
            require(self_layers.keys() == expected_layers.keys(), f"Master route layers differ: {mode}")
            for lang in sorted(self_layers):
                require(self_layers[lang] == expected_layers[lang],
                        f"Master routes differ: {mode}/{lang}")
        # The fast path already checked schema, ABI, revision and tuple order.
        raise ValueError("Unexpected master catalog")

    @classmethod
    def _build_with_body(cls, files, routes, stock_hashes, *, building=True,
                         locales=LOCALES, modes=MODES) -> tuple[Catalog, dict]:
        _keys(stock_hashes, _STOCK_FILES_SET, "stock_hashes")
        require(all(_hex(h) for h in stock_hashes.values()), "invalid stock digest")
        records = {}
        paths = set()
        for item in files:
            require(isinstance(item, FileRecord), f"invalid file record: {item!r}")
            item.validate()
            require(item.id not in records and item.rel_path not in paths,
                    f"duplicate ID or release path: {item.id}")
            records[item.id] = item
            paths.add(item.rel_path)
        checked_dirs = set()
        for path in paths:
            idx = path.rfind("/")
            while idx > 0:
                parent = path[:idx]
                if parent in checked_dirs:
                    break
                require(parent not in paths, f"file/directory collision: {path}")
                checked_dirs.add(parent)
                idx = path.rfind("/", 0, idx)
        obj = cls("", dict(stock_hashes), tuple(records[k] for k in sorted(records)),
                  _routes(routes, records, building=building), locales=locales, modes=modes)
        body = obj.to_dict()
        del body["rev"]
        rev = sha256_bytes(canonical(body))[:20]
        body["rev"] = rev
        object.__setattr__(obj, "rev", rev)
        return obj, body

    @classmethod
    def build(cls, files, routes, stock_hashes, *, building=True) -> Catalog:
        return cls._build_with_body(files, routes, stock_hashes, building=building)[0]

    @classmethod
    def from_dict(cls, obj) -> Catalog:
        _header(obj, cls)
        require(obj["locales"] in (list(LOCALES), list(LEGACY_LOCALES))
                and obj["modes"] in (list(MODES), list(LEGACY_MODES))
                and isinstance(obj["files"], list), "invalid locales, modes or files")
        files = []
        for item in obj["files"]:
            _keys(item, _FILE_RECORD_FIELDS, "file")
            require(isinstance(item["lang"], str), "expected string fields on file record")
            require(isinstance(item["allowed_modes"], list)
                    and all(isinstance(m, str) for m in item["allowed_modes"]),
                    "expected allowed_modes array")
            files.append(FileRecord(**item))
        # Historical snapshots (including the frozen Chinese baseline) retain their signed locale/mode lists.
        locales = tuple(obj["locales"])
        modes = tuple(obj["modes"])
        allowed_modes = set(modes)
        allowed_layers = {*locales, "common"}
        require(isinstance(obj["routes"], Mapping) and set(obj["routes"]) <= allowed_modes,
                "Undeclared manifest mode")
        bad_locale = False
        for f in files:
            require(allowed_modes.issuperset(f.allowed_modes), "Undeclared manifest mode")
            if f.lang not in allowed_layers:
                bad_locale = True
        require(not bad_locale
                and all(isinstance(layers, Mapping) and set(layers) <= allowed_layers
                        for layers in obj["routes"].values()),
                "Undeclared manifest locale")
        result, _ = cls._build_with_body(files, obj["routes"], obj["stock_hashes"],
                                         building=False, locales=locales, modes=modes)
        require(result.rev == obj["rev"] and tuple(files) == result.files,
                "manifest revision or file order mismatch")
        return result


@dataclass(frozen=True)
class ActivePointer:
    rev: str
    manifest: str
    manifest_sha256: str
    schema: int = SCHEMA
    abi: int = ABI

    @classmethod
    def from_dict(cls, obj) -> ActivePointer:
        _header(obj, cls)
        require(obj["manifest"] == f"releases/{obj['rev']}/manifest.json"
                and _hex(obj["manifest_sha256"]), "invalid active pointer")
        return cls(**obj)


# --- Route Resolution ---

def _allowed_modes(manifest: Catalog | Mapping, file_id: str):
    if isinstance(manifest, Catalog):
        return manifest.by_id[file_id].allowed_modes
    for f in manifest["files"]:
        if f["id"] == file_id:
            return f["allowed_modes"]
    raise KeyError(file_id)


def resolve(manifest: Catalog | dict, mode: str, lang: str, virtual_path: str) -> RouteEntry:
    """Lookup in an already validated manifest. Stock and absent are terminal."""
    key = normalize_path(virtual_path)
    if key in _PACKS_SET or key.startswith(("system/", "saves/", "mbaacc_cn/")):
        return _STOCK_ROUTE
    require(lang in _LOCALES_SET and mode in _MODES_SET, "unknown locale or mode")
    is_catalog = isinstance(manifest, Catalog)
    routes = manifest.routes if is_catalog else manifest["routes"]
    by_id = manifest.by_id if is_catalog else None
    for scope in (mode, "base") if mode != "base" else ("base",):
        scope_routes = routes.get(scope)
        if not scope_routes:
            continue
        for layer in (lang, "common"):
            table = scope_routes.get(layer)
            if table is None:
                continue
            entry = table.get(key)
            if entry is None:
                continue
            route = entry if type(entry) is RouteEntry else RouteEntry.parse(entry)
            if scope != mode and route.action == "override":
                allowed = (by_id[route.file_id].allowed_modes if by_id is not None
                           else _allowed_modes(manifest, route.file_id))
                if mode not in allowed:
                    continue
            return route
    return _STOCK_ROUTE


# --- Atomic Stage I/O & Tree Verification ---


def _parse(raw):
    obj = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_pairs)
    require(raw == canonical(obj), "noncanonical JSON")
    return obj


def _plain(path: Path):
    info = path.lstat()
    reparse = bool(getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT)
    tag = getattr(info, "st_reparse_tag", 0)
    # Reject symlinks and name-surrogate reparse points (junctions), while allowing
    # transparent Windows file tags (OneDrive cloud files, WOF CompactOS, NTFS dedup).
    require(not stat.S_ISLNK(info.st_mode) and not (reparse and (tag == 0 or bool(tag & 0x20000000))),
            f"reparse point in stage: {path}")
    return info


def _plain_dir(path: Path):
    info = _plain(path)
    require(stat.S_ISDIR(info.st_mode), f"expected directory in stage: {path}")
    return info


def _plain_file(path: Path):
    info = _plain(path)
    require(stat.S_ISREG(info.st_mode), f"expected regular file in stage: {path}")
    return info


def _verify_tree(folder: Path, manifest_bytes: bytes, catalog: Catalog):
    _plain_dir(folder)
    expected = {f.rel_path: (f.bytes, f.sha256) for f in catalog.files}
    expected["manifest.json"] = len(manifest_bytes), sha256_bytes(manifest_bytes)
    todo = [folder]
    while todo:
        for path in todo.pop().iterdir():
            info = _plain(path)
            if stat.S_ISDIR(info.st_mode):
                todo.append(path)
                continue
            rel = path.relative_to(folder).as_posix()
            require(stat.S_ISREG(info.st_mode) and rel in expected, f"unlisted file: {rel}")
            size, digest = expected.pop(rel)
            require(info.st_size == size and file_hash(path) == digest, f"file mismatch: {rel}")
    require(not expected, f"missing files: {sorted(expected)}")


def atomic_write(path: Path, data: bytes):
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = NamedTemporaryFile(dir=path.parent, delete=False)
    try:
        with tmp:
            tmp.write(data)
            tmp.flush()
            os.fsync(tmp.fileno())
        os.replace(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def _publish_catalog(stage_root: Path, catalog: Catalog, body: dict, payloads) -> Catalog:
    manifest = canonical(body)
    remaining = dict(catalog.by_id)
    items = []
    if isinstance(payloads, Mapping):
        payloads = payloads.values()
    for record, payload in payloads:
        require(isinstance(record, FileRecord), "catalog/payload records differ")
        verified = remaining.pop(record.id, None)
        require(verified is not None and verified == record, "catalog/payload records differ")
        require(isinstance(payload, (bytes, bytearray))
                and len(payload) == verified.bytes and sha256_bytes(payload) == verified.sha256,
                f"input mismatch: {verified.id}")
        items.append((verified, payload))
    require(not remaining, "catalog/payload records differ")
    active = ActivePointer(catalog.rev, f"releases/{catalog.rev}/manifest.json",
                           sha256_bytes(manifest))
    root = Path(stage_root)
    root.mkdir(parents=True, exist_ok=True)
    _plain_dir(root)
    releases = root / "releases"
    releases.mkdir(exist_ok=True)
    _plain_dir(releases)
    final = releases / catalog.rev
    if os.path.lexists(final):
        _verify_tree(final, manifest, catalog)
    else:
        temp = Path(mkdtemp(dir=releases, prefix=".stage-"))
        try:
            for record, payload in items:
                path = temp / record.rel_path
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(payload)
            (temp / "manifest.json").write_bytes(manifest)
            _verify_tree(temp, manifest, catalog)
            temp.rename(final)
        finally:
            if temp.exists():
                shutil.rmtree(temp)
    atomic_write(root / "active.json", canonical(asdict(active)))
    return catalog


def publish_validated_catalog(stage_root: Path, catalog: Catalog, payloads) -> Catalog:
    """Publish a freshly validated Catalog.build result and its exact (record, bytes) pairs."""
    # Revalidate the body and revision even for a directly constructed Catalog.
    require(isinstance(catalog, Catalog)
            and type(catalog.schema) is int and catalog.schema == SCHEMA
            and type(catalog.abi) is int and catalog.abi == ABI
            and catalog.locales == LOCALES and catalog.modes == MODES,
            "invalid catalog header")
    rebuilt, body = Catalog._build_with_body(catalog.files, catalog.routes, catalog.stock_hashes,
                                             building=False)
    require(rebuilt == catalog, "catalog snapshot changed during validation")
    return _publish_catalog(stage_root, rebuilt, body, payloads)


def verify_revision(folder: Path, manifest_sha256: str | None = None) -> Catalog:
    """Verify a named release directory, including its canonical manifest and all payloads."""
    _plain_dir(folder)
    path = folder / "manifest.json"
    _plain_file(path)
    raw = path.read_bytes()
    if manifest_sha256 is not None:
        require(sha256_bytes(raw) == manifest_sha256, "manifest SHA-256 mismatch")
    catalog = Catalog.from_dict(_parse(raw))
    require(catalog.rev == folder.name, "release directory revision mismatch")
    _verify_tree(folder, raw, catalog)
    return catalog


def _verify_active(stage_root: Path) -> Catalog:
    root = Path(stage_root)
    _plain_dir(root)
    active_path = root / "active.json"
    _plain_file(active_path)
    active = ActivePointer.from_dict(_parse(active_path.read_bytes()))
    _plain_dir(root / "releases")
    return verify_revision((root / active.manifest).parent, active.manifest_sha256)


def verify_release_tree(stage_root: Path, verified_stock: Mapping[str, str]) -> Catalog:
    """Verify staged files against pre-verified stock hashes."""
    catalog = _verify_active(stage_root)
    require(catalog.stock_hashes == verified_stock, "stock SHA-256 mismatch")
    return catalog


def verify_release(stage_root: Path, game_dir: Path) -> Catalog:
    catalog = _verify_active(stage_root)
    for name, expected in catalog.stock_hashes.items():
        require(file_hash(Path(game_dir) / name) == expected, f"stock SHA-256 mismatch: {name}")
    return catalog
