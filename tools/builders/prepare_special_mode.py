"""Build or verify the isolated SPECIAL MODE layer. Run with python -B."""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass, field
from io import BytesIO
import json
import os
from pathlib import Path
import re
import sys

import numpy as np
from PIL import Image
import soundfile as sf

ROOT = Path(__file__).resolve().parents[2]
BUILD = ROOT / ".build"
OUTPUT = BUILD / "work/special_mode_v2"
STAGE_ROOT = BUILD / "stage/v2_release"
MANIFEST = "special_mode_v2_manifest.json"
CONTRACT = "integration_contract.json"
PREFIX = "common/special/"
GENERATED_MOVIES = {"common/base/movie/mbac_ps2_op.mpg", "common/base/movie/mbaa_op.mpg"}
sys.path[:0] = [str(ROOT / "source/patch"), str(ROOT / "vn_ingame/research")]
from asset_io import (
    default_game_dir, read_unique_json, relative_files, require, sha256_bytes, sha256_file,
)
from catalog import atomic_write
from filepac import FilePac
from mb2002_catalog import Pack
from special import gallery, movies, music, ps2_media, scenarios


def default_release(root: Path = STAGE_ROOT) -> Path:
    return scenarios.default_release(root)


STAGE = default_release()


@dataclass
class Sources:
    game: Path
    release: Path
    aa: Path
    root: Path = ROOT
    output: Path = OUTPUT
    excluded_images: list = field(default_factory=list)

    def __post_init__(self):
        self.stock = {name: FilePac(self.game / name) for name in ("0001.p", "0003.p", "0007.p")}

    def load_donors(self):
        donors = BUILD / "donors"
        self.mb = ps2_media.iso9660(donors / "mb2002_win.iso")
        self.ac = ps2_media.cvm_files(donors / "mbac_ps2.iso")
        self.mb1 = Pack(donors / "mb2002_data01.p")
        self.mb2 = Pack(BUILD / "mb2002_iso/MeltyBlood/data02.p")
        for i, pack in enumerate((self.mb1, self.mb2), 1):
            original = self.mb[f"MELTYB~1/DATA0{i}.P"]
            require(sha256_bytes(original.read()) == sha256_file(pack.path), pack.path.name)
        self.react = {p.stem: Pack(p) for p in sorted((BUILD / "react_iso/extracted").glob("*.p"))}


def write_json(path, value):
    data = (json.dumps(value, indent=2, ensure_ascii=False, sort_keys=True, allow_nan=False) + "\n").encode("utf-8")
    atomic_write(path, data)


def build(ctx):
    ctx.load_donors()
    bindings = {}
    catalogues = {"scenario_catalog": scenarios.build(ctx, bindings),
                  "scenario_bindings": dict(schema=1, by_script=bindings)}
    # Only the main thread owns image registration and publication order.
    with ThreadPoolExecutor(max_workers=2) as pool:
        audio = pool.submit(music.build, ctx)
        openings = pool.submit(movies.build, ctx)
        catalogues["gallery_catalog"] = gallery.build(ctx)
        catalogues["movie_catalog"] = openings.result()
        catalogues["music_catalog"] = audio.result()
    legacy = ctx.output / PREFIX / "movie"
    if legacy.is_dir():
        for rel in GENERATED_MOVIES:
            (legacy / Path(rel).name).unlink(missing_ok=True)
        legacy.rmdir()
    for key, value in catalogues.items():
        write_json(ctx.output / PREFIX / (key + ".json"), value)


_LANG_SET = frozenset(scenarios.LANGS)
_ED_RE = re.compile(rb"(?m)^[ \t]*ED\b")
_MASK_SUFFIX_RE = re.compile(r"_m2?\.")
_FACE_PNG_RE = re.compile(PREFIX + r"art/(?:mb2002/face|(?:react|mbac)/ac_face)\d+_\d+_\d+\.png")


def valid_labels(labels):
    return labels.keys() == _LANG_SET and all(isinstance(v, str) and v.strip() for v in labels.values())


def inventory(ctx, tables):
    stats = {}
    sources = set()
    assets = {PREFIX + key + ".json" for key in tables}
    notes = []
    for key, value in tables.items():
        require(value["schema"] == 1, key)

    def register(row):
        require(valid_labels(row["titles"]), row["id"])
        src = row["source"]
        require(src.startswith(("release:common/", "stock:")), src)
        sources.add(src)
        if src.startswith("release:" + PREFIX):
            assets.add(src[8:])

    movie_list = tables["movie_catalog"]["movies"]
    stats["movies"] = len(movie_list)
    seen_movies = set()
    for m in movie_list:
        mid = m["id"]
        require(mid not in seen_movies, "Duplicate movie id")
        seen_movies.add(mid)
        stock, rel = m["stock_path"], m["rel_path"]
        require(bool(rel) != bool(stock) and valid_labels(m["titles"]), mid)
        generated = rel in GENERATED_MOVIES
        if generated:
            assets.add(rel)
        path = ctx.game / stock if stock else (ctx.output if generated else ctx.release) / rel
        note = movies.verify(path, generated=generated)
        if note:
            notes.append({"rel_path": rel, "detail": note})

    native, _ = music.native_tracks(ctx.stock["0001.p"])
    tracks = {}
    for edition in tables["music_catalog"]["editions"]:
        require(valid_labels(edition["labels"]), edition["id"])
        records = edition["tracks"]
        tracks[edition["id"]] = len(records)
        seen_tracks = set()
        for row in records:
            tid = row["id"]
            require(tid not in seen_tracks, edition["id"])
            seen_tracks.add(tid)
            register(row)
            key = Path(row["source"]).stem.removeprefix("bgmme")
            require(row["bgm_id"] == (native[key] if row["source"].startswith("stock:") else -1), tid)
    stats.update(tracks=sum(tracks.values()), tracks_by_edition=tracks)

    art = tables["gallery_catalog"]
    require({c["cid"] for c in art["characters"]} == set(scenarios.CAST), "Incomplete gallery roster")
    categories, editions = Counter(), Counter()
    by_edition = {}
    for actor in art["characters"]:
        items = actor["items"]
        require(valid_labels(actor["names"]) and items, actor["key"])
        seen_items = set()
        for row in items:
            rid = row["id"]
            require(rid not in seen_items, f"Duplicate artwork id for {actor['key']}")
            seen_items.add(rid)
            register(row)
            gallery.check_artwork(row)
            categories[row["category"]] += 1
            editions[row["edition"]] += 1
            by_edition.setdefault(row["edition"], Counter())[row["category"]] += 1
            mask = row["mask_source"]
            if mask:
                require(mask.startswith(("release:common/", "stock:")), mask)
                sources.add(mask)
                if mask.startswith("release:" + PREFIX):
                    assets.add(mask[8:])
    cgs = art["ending_cgs"]
    seen_cgs = set()
    cg_editions = Counter()
    for row in cgs:
        cid = row["id"]
        require(cid not in seen_cgs, "Duplicate CG id")
        seen_cgs.add(cid)
        register(row)
        gallery.check_artwork(row)
        cg_editions[row["edition"]] += 1
    stats.update(ending_cgs=len(cgs), ending_cgs_by_edition=cg_editions,
                 characters=len(art["characters"]), character_items=sum(categories.values()),
                 character_items_by_category=categories, character_items_by_edition=editions,
                 character_categories_by_edition=by_edition)

    expected = {}
    require(scenarios.build(ctx, expected) == tables["scenario_catalog"], "Scenario source changed")
    require(expected == tables["scenario_bindings"]["by_script"], "Script binding mismatch")
    scenes = Counter()
    with ctx.stock["0007.p"].batch_reader() as read_0007:
        for path in expected:
            mode, script = path.split("/")
            scenes[mode] += 1
            folder = "story/battle" if mode == "base" else "scripts"
            for lang in scenarios.LANGS:
                if mode == "base" and lang in ("jpn", "eng"):
                    raw = read_0007(f"story/battle/{lang}/{script}")
                else:
                    raw = (ctx.release / lang / mode / folder / script).read_bytes()
                require(_ED_RE.search(raw), f"Missing ED: {path}/{lang}")
    stats.update(scenes=sum(scenes.values()), scenes_by_mode=scenes,
                 scene_hosts=Counter(v["host"] for v in expected.values()))
    stats["distinct_sources"] = Counter("stock" if s.startswith("stock:") else
                                        "extracted" if s.startswith("release:" + PREFIX) else "staged"
                                        for s in sources)
    return assets, sources, stats, notes


def verify_source(ctx, source):
    if source.startswith("stock:"):
        _, pack, name = source.split(":")
        data = ctx.stock[pack].read(name)
    else:
        require(source.startswith("release:"), source)
        name = source.removeprefix("release:")
        parent = ctx.output if name.startswith(PREFIX) else ctx.release
        rel = Path(name)
        require(not rel.anchor and ".." not in rel.parts, source)
        data = (parent / rel).read_bytes()
    require(bool(data) and not _MASK_SUFFIX_RE.search(name.lower()), source)
    if name.endswith(".ogg"):
        with sf.SoundFile(BytesIO(data)) as sound:
            require(sound.format == "OGG" and sound.subtype == "VORBIS" and len(sound) > 0, name)
            if name.startswith(PREFIX):
                frames = 0
                for chunk in sound.blocks(65536, dtype="float32"):
                    require(np.isfinite(chunk).all(), name)
                    frames += len(chunk)
                require(frames == len(sound), name)
    else:
        if name.startswith(PREFIX):
            with Image.open(BytesIO(data)) as png:
                require(png.format == "PNG" and png.mode in {"RGB", "RGBA"}, name)
                png.verify()
        image = gallery.open_image(data)
        require(image.getbbox() and min(image.size) >= 24, name)
        if name.startswith(PREFIX + "cg/mbac/special_") or name.startswith(PREFIX + "cg/mbaa/ed_"):
            require(image.size in {(640, 448), (640, 480)}, name)
        if _FACE_PNG_RE.fullmatch(name):
            require(image.size == (112, 147), name)
        if name.startswith(PREFIX + "art/mbaa/facechara") and "_cut_" in name:
            require(image.size == (512, 512), name)
    codec = None
    if data.startswith(b"DDS "):
        codec = data[84:88].decode("ascii").rstrip("\0") or "uncompressed"
    return sha256_bytes(data), codec


def verify(ctx, *, check_existing):
    keys = ("movie_catalog", "music_catalog", "gallery_catalog", "scenario_catalog", "scenario_bindings")
    tables = {key: read_unique_json(ctx.output / PREFIX / (key + ".json")) for key in keys}
    assets, sources, stats, notes = inventory(ctx, tables)
    require(GENERATED_MOVIES <= assets and not (ctx.output / PREFIX / "movie").exists(),
            "Generated openings must be in common/base/movie")
    actual = relative_files(ctx.output, "common")
    require(actual == assets, f"Missing or unreferenced assets: {sorted(actual ^ assets)[:10]}")
    with ThreadPoolExecutor(max_workers=4) as pool:
        ordered = sorted(sources)
        results = list(pool.map(lambda s: verify_source(ctx, s), ordered))
    checked = {src: digest for src, (digest, _) in zip(ordered, results)}
    stats["dds_formats"] = Counter(codec for _, codec in results if codec)
    stats["dds_formats"].setdefault("DXT2", 0)
    existing = {h for src, h in checked.items() if not src.startswith("release:" + PREFIX)}
    files = {}
    for name in sorted(assets):
        path = ctx.output / name
        digest = checked.get("release:" + name) or sha256_file(path)
        require(digest not in existing, f"Duplicate payload: {name}")
        existing.add(digest)
        files[name] = dict(sha256=digest, size=path.stat().st_size)
    manifest = dict(schema=1, mode="special", files=files)
    existing_contract = None
    if check_existing:
        require(read_unique_json(ctx.output / MANIFEST) == manifest, "Manifest mismatch")
        existing_contract = read_unique_json(ctx.output / CONTRACT)
        require(isinstance(existing_contract, dict) and "excluded_images" in existing_contract,
                "Invalid integration contract")
        ctx.excluded_images = existing_contract["excluded_images"]
    else:
        write_json(ctx.output / MANIFEST, manifest)
    file_types = Counter()
    bytes_by_type = Counter()
    media_bytes = 0
    total_bytes = 0
    for k, v in files.items():
        ext = Path(k).suffix
        size = v["size"]
        file_types[ext] += 1
        bytes_by_type[ext] += size
        total_bytes += size
        if ext != ".json":
            media_bytes += size
    stats["file_types"] = file_types
    stats["bytes_by_type"] = dict(bytes_by_type)
    stats["media_bytes"] = media_bytes
    contract = dict(schema=1, manifest=MANIFEST, manifest_sha256=sha256_file(ctx.output / MANIFEST),
                    file_count=len(files), total_bytes=total_bytes,
                    inventory=stats, excluded_images=ctx.excluded_images, movie_notes=notes,
                    gallery_ui_exclusions=gallery.UI_EXCLUSIONS,
                    gallery_effect_exclusions=gallery.EFFECT_EXCLUSIONS,
                    gallery_decode_requirements={
                        "runtime_header": "source/runtime/special/gallery/decode.h",
                        "DXT2": dict(fourcc="0x32545844", block_layout="DXT3", premultiplied=True,
                                     distinct_sources=stats["dds_formats"]["DXT2"]),
                    },
                    music_label_fallbacks=[f"mb2002_{n}" for n in range(81, 92)] +
                                          ["react_70", "mbaacc_59"],
                    catalogs=[PREFIX + k + ".json" for k in keys], staged_revision=ctx.release.name)
    if check_existing:
        scenarios.verify_contract_revision(existing_contract, contract, ctx.release.name, "Integration contract")
    else:
        write_json(ctx.output / CONTRACT, contract)
    print(json.dumps(contract, ensure_ascii=False, indent=2))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=default_game_dir())
    parser.add_argument("--release", type=Path, default=STAGE)
    parser.add_argument("--mbaa", type=Path, default=ROOT.parent / "AA_PS2_SLPM-55184/mepRofs")
    parser.add_argument("--verify-only", action="store_true", help="Read back the existing payload and all references")
    args = parser.parse_args()
    ctx = Sources(args.game, Path(os.path.abspath(args.release)), args.mbaa)
    if not args.verify_only:
        build(ctx)
    print("Verifying catalogs, donor references and emitted media", flush=True)
    verify(ctx, check_existing=args.verify_only)


if __name__ == "__main__":
    main()
