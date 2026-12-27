"""MBAACC v2 release format, reference lookup and atomic stage I/O (no Steam writes)."""
from __future__ import annotations

from dataclasses import asdict, dataclass, fields, replace
from functools import cached_property
from hashlib import sha256
import json
import os
from pathlib import Path
import re
import shutil
import stat
from tempfile import NamedTemporaryFile, mkdtemp
from types import MappingProxyType
from typing import Iterable, Mapping

from asset_io import require, sha256_file as file_hash, unique_pairs

SCHEMA, ABI = 2, 1
LOCALES = ("jpn", "eng", "zh", "kor", "rus")
LOCAL_ENCODINGS = {
    "zh": ("bitmap-zh", "cp936-ui"),
    "kor": ("bitmap-kor", "cp949-ui"),
    "rus": ("bitmap-rus", "cp1251-ui"),
}
MODES = ("base", "vn", "react", "mbac", "boss_rush", "drama", "heroine12", "vs")
LAYERS = (*LOCALES, "common")
PACKS = tuple(f"{n:04}.p" for n in range(9))
STOCK_FILES = ("MBAA.exe", "steam_api.dll", *PACKS)
_DEVICE = re.compile(r"(?:con|prn|aux|nul|com[1-9]|lpt[1-9])(?:\..*)?", re.ASCII)


def normalize_path(path: str) -> str:
    """Normalize a host resource key. Manifest paths must already be canonical."""
    require(isinstance(path, str) and path.isascii(), f"non-ASCII resource path: {path!r}")
    path = path.replace("\\", "/").lower()
    while path.startswith("./"):
        path = path[2:]
    require(0 < len(path) < 260 and not path.startswith("/") and not path.endswith("/")
            and not re.search(r'[\x00-\x1f\x7f:*?"<>|]', path),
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


def canonical(value) -> bytes:
    if isinstance(value, MappingProxyType):
        value = dict(value)
    return (json.dumps(value, ensure_ascii=False, sort_keys=True, allow_nan=False,
                       separators=(",", ":")) + "\n").encode("utf-8")


def _hex(value, length=64):
    return isinstance(value, str) and re.fullmatch(f"[0-9a-f]{{{length}}}", value)


def _keys(obj, names, where):
    require(isinstance(obj, Mapping) and obj.keys() == set(names), f"invalid {where} fields")


def _header(obj, cls):
    _keys(obj, (f.name for f in fields(cls)), cls.__name__)
    require(type(obj["schema"]) is int and obj["schema"] == SCHEMA and
            type(obj["abi"]) is int and obj["abi"] == ABI and _hex(obj["rev"], 20),
            f"bad schema, ABI or revision in {cls.__name__}")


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
        return cls(bytes=len(data), sha256=sha256(data).hexdigest(), **metadata)

    def validate(self):
        require(self.lang in LAYERS and self.mode in MODES, f"bad file scope: {self.id}")
        require(isinstance(self.allowed_modes, (tuple, list)) and self.mode in self.allowed_modes
                and all(m in MODES for m in self.allowed_modes)
                and len(set(self.allowed_modes)) == len(self.allowed_modes),
                f"bad allowed_modes: {self.id}")
        prefix = f"{self.lang}/{self.mode}/"
        keys = (self.id,) if self.id == self.rel_path else (self.id, self.rel_path)
        for key in keys:
            require(normalize_path(key) == key and key.startswith(prefix), f"scope/path mismatch: {key}")
        require(not self.rel_path.endswith(".p") and
                not set(self.rel_path.split("/")[2:-1]).intersection(LAYERS),
                f"archive or nested language: {self.rel_path}")
        require(type(self.bytes) is int and self.bytes >= 0 and _hex(self.sha256),
                f"bad size or digest: {self.id}")
        require(self.container in ("", *PACKS) and isinstance(self.original_entry, str)
                and (not self.container or self.original_entry), f"bad origin: {self.id}")
        if self.original_entry:
            normalize_path(self.original_entry)
        require(isinstance(self.font_set_id, str) and
                (self.encoding in ("ascii-control", "cp932", "bitmap-stock", "utf8", "binary")
                 or self.encoding in LOCAL_ENCODINGS.get(self.lang, ())),
                f"bad encoding in {self.lang}: {self.id}")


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
        require(isinstance(obj, dict), "invalid route")
        if obj.keys() == {"action"} and obj["action"] in ("stock", "absent"):
            return cls(obj["action"])
        _keys(obj, ("action", "file_id", "rel_path"), "route")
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


def _routes(raw, records, *, building=False) -> Routes:
    require(isinstance(raw, Mapping), "invalid routes")
    result = {}
    for mode, layers in raw.items():
        require(mode in MODES and isinstance(layers, Mapping), f"invalid route mode: {mode}")
        result[mode] = {}
        for lang, items in layers.items():
            require(lang in LAYERS and isinstance(items, Mapping), f"invalid route language: {lang}")
            table = result[mode][lang] = {}
            for path, value in items.items():
                key = normalize_path(path)
                require((building or path == key) and key not in table and key not in PACKS,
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
        # dataclasses.asdict cannot deepcopy mapping proxies.
        routes = {mode: {lang: {key: asdict(route) for key, route in table.items()}
                         for lang, table in layers.items()} for mode, layers in self.routes.items()}
        return dict(rev=self.rev, stock_hashes=dict(self.stock_hashes),
                    files=[dict(asdict(f), allowed_modes=list(f.allowed_modes)) for f in self.files],
                    routes=routes, locales=list(self.locales), modes=list(self.modes),
                    schema=self.schema, abi=self.abi)

    def require_same_content(self, expected: Catalog):
        """Compare the entire verified tree against an independently assembled catalog."""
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
        require(self == expected, "Unexpected master catalog")

    def revision(self) -> str:
        # The schema and DLL ABI are part of the canonical body, exactly once.
        body = self.to_dict()
        del body["rev"]
        return sha256(canonical(body)).hexdigest()[:20]

    @classmethod
    def _build_with_body(cls, files, routes, stock_hashes, *, building=True) -> tuple[Catalog, dict]:
        _keys(stock_hashes, STOCK_FILES, "stock_hashes")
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
        for path in paths:
            require(not any(p.as_posix() in paths for p in Path(path).parents),
                    f"file/directory collision: {path}")
        obj = cls("", dict(stock_hashes), tuple(records[k] for k in sorted(records)),
                  _routes(routes, records, building=building))
        body = obj.to_dict()
        del body["rev"]
        rev = sha256(canonical(body)).hexdigest()[:20]
        body["rev"] = rev
        return replace(obj, rev=rev), body

    @classmethod
    def build(cls, files, routes, stock_hashes, *, building=True) -> Catalog:
        return cls._build_with_body(files, routes, stock_hashes, building=building)[0]

    @classmethod
    def from_dict(cls, obj) -> Catalog:
        _header(obj, cls)
        require(obj["locales"] == list(LOCALES) and obj["modes"] == list(MODES)
                and isinstance(obj["files"], list), "invalid locales, modes or files")
        files = []
        for item in obj["files"]:
            _keys(item, (f.name for f in fields(FileRecord)), "file")
            require(isinstance(item["allowed_modes"], list), "expected allowed_modes array")
            files.append(FileRecord(**{**item, "allowed_modes": tuple(item["allowed_modes"])}))
        result = cls.build(files, obj["routes"], obj["stock_hashes"], building=False)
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


_DICT_ALLOWED_CACHE: tuple[tuple[object, int, dict[str, frozenset[str]]], ...] = ()


def _allowed_modes(manifest: Catalog | Mapping, file_id: str):
    if isinstance(manifest, Catalog):
        return manifest.by_id[file_id].allowed_modes
    global _DICT_ALLOWED_CACHE
    files = manifest["files"]
    n = len(files)
    for cached_files, cached_len, index in _DICT_ALLOWED_CACHE:
        if cached_files is files and cached_len == n:
            if file_id in index:
                return index[file_id]
            break
    index = {f["id"]: frozenset(f["allowed_modes"]) for f in files}
    _DICT_ALLOWED_CACHE = ((files, n, index), *[entry for entry in _DICT_ALLOWED_CACHE
                                                if entry[0] is not files][:3])
    return index[file_id]


def resolve(manifest: Catalog | dict, mode: str, lang: str, virtual_path: str) -> RouteEntry:
    """Lookup in an already validated manifest. Stock and absent are terminal."""
    key = normalize_path(virtual_path)
    if key in PACKS or key.startswith(("system/", "saves/", "mbaacc_cn/")):
        return RouteEntry("stock")
    require(lang in LOCALES and mode in MODES, "unknown locale or mode")
    routes = manifest.routes if isinstance(manifest, Catalog) else manifest["routes"]
    for scope in (mode, "base") if mode != "base" else ("base",):
        for layer in (lang, "common"):
            entry = routes.get(scope, {}).get(layer, {}).get(key)
            if entry is None:
                continue
            route = RouteEntry.parse(entry)
            if scope != mode and route.action == "override":
                if mode not in _allowed_modes(manifest, route.file_id):
                    continue
            return route
    return RouteEntry("stock")


def _parse(raw):
    obj = json.loads(raw.decode("utf-8"), object_pairs_hook=unique_pairs)
    require(raw == canonical(obj), "noncanonical JSON")
    return obj


def _plain(path: Path):
    info = path.lstat()
    require(not stat.S_ISLNK(info.st_mode) and
            not getattr(info, "st_file_attributes", 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT,
            f"reparse point in stage: {path}")
    return info


def _verify_tree(folder: Path, manifest_bytes: bytes, catalog: Catalog):
    _plain(folder)
    expected = {f.rel_path: (f.bytes, f.sha256) for f in catalog.files}
    expected["manifest.json"] = len(manifest_bytes), sha256(manifest_bytes).hexdigest()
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
        verified = remaining.pop(record.id, None)
        require(verified is not None and verified == record, "catalog/payload records differ")
        require(len(payload) == verified.bytes and sha256(payload).hexdigest() == verified.sha256,
                f"input mismatch: {verified.id}")
        items.append((verified, payload))
    require(not remaining, "catalog/payload records differ")
    active = ActivePointer(catalog.rev, f"releases/{catalog.rev}/manifest.json",
                           sha256(manifest).hexdigest())
    root = Path(stage_root)
    root.mkdir(parents=True, exist_ok=True)
    _plain(root)
    releases = root / "releases"
    releases.mkdir(exist_ok=True)
    _plain(releases)
    final = releases / catalog.rev
    if final.exists():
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


def write_release(stage_root: Path, files: Iterable[tuple[FileRecord, bytes]], routes,
                  stock_hashes) -> Catalog:
    """Publish immutable content first and replace active.json last. Reuse only intact releases."""
    items = list(files)
    catalog, body = Catalog._build_with_body((record for record, _ in items), routes, stock_hashes)
    return _publish_catalog(stage_root, catalog, body, items)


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
    _plain(folder)
    path = folder / "manifest.json"
    _plain(path)
    raw = path.read_bytes()
    if manifest_sha256 is not None:
        require(sha256(raw).hexdigest() == manifest_sha256, "manifest SHA-256 mismatch")
    catalog = Catalog.from_dict(_parse(raw))
    require(catalog.rev == folder.name, "release directory revision mismatch")
    _verify_tree(folder, raw, catalog)
    return catalog


def _verify_active(stage_root: Path) -> Catalog:
    root = Path(stage_root)
    _plain(root)
    _plain(root / "active.json")
    active = ActivePointer.from_dict(_parse((root / "active.json").read_bytes()))
    _plain(root / "releases")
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
