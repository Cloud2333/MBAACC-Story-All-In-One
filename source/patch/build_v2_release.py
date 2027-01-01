"""Assemble the signed seven-language stages. Never install into the Steam directory."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
from arcade_stages import VARIANT_BGM_ALIASES, VARIANT_STAGES
from asset_io import default_game_dir
from catalog import (
    LAYERS, LOCAL_ENCODINGS, LOCALES, MODES, STOCK_FILES, ActivePointer, Catalog, FileRecord,
    RouteEntry, _parse as _parse, _plain as _plain, atomic_write, canonical, file_hash,
    normalize_path, publish_validated_catalog, require, resolve, verify_release,
    verify_release_tree, verify_revision,
)

# These imports preserve the original Python API, including the build.cmd link helpers.
from encoding_session import encoding_session
from filepac import PackPool, open_pac
from release_inputs import (
    ARCADES, BASELINE, BASELINE_REV, BASE_UI_MANIFEST, BGM_PREFIX_SHA256, BOSS_RUSH_MANIFEST,
    CSS_MODES, DRAMA_MANIFEST, EBOSS_MANIFEST, EN_BASE_WIN_SET_SHA256, FIGHTS, FONTEX00_SHA256,
    FONTS, FONT_BANKS, FONT_DDS, FONT_SET, FONT_SETS, FONT_SET_FRA, FONT_SET_KOR, FONT_SET_RUS,
    FONT_SET_SPA, FONT_SET_ZH,
    GAME, GENERATED, HEROINE12_MANIFEST, INPUTS, LEGACY_ARCADES_MANIFEST, MENU_COUNT, NEW_LANGS,
    NON_RUNTIME, PREBATTLE_MANIFEST, PREBATTLE_VN_OGG, ROOT, SAKURA, SPECIAL_OPENINGS, STAGE,
    STAGES, STAGE_PINS, STANDALONE_SHA256, STOCK_PIN, SURVIVAL00_SHA256, TAG_LEAVES, UI_CODECS,
    VN_MANIFEST, VOICE_INVENTORY_SHA256, WORK, art_key, check_menu_rows, checked, css_bgm_table,
    info_keys, localized_ini_files, localized_move_lists, read, require_files, script_encoding,
    signed_stage_titles, slot, stage_manifest, system_keys, ui_encoding, validate_menu_tables,
)
from release_validation import (
    check_base_route, check_stock, shared_stage_override, valid_bitmap_fnt,
    valid_extended_bitmap_fnt, valid_font_dds, validate, validate_arcade_table, validate_arcades,
    validate_chapter, validate_css_bgm, validate_eboss, validate_eng_scripts, validate_expansion,
    validate_fonts, validate_players, validate_prebattle, validate_script_text,
    validate_stage_select, validate_vorbis,
)
from release_assembler import Assembler, prune_old_revs, verify_master
from prepare_css_bgm import BGM_ENTRIES, BGM_SECTIONS, make_css_bgms


__all__ = (
    "ARCADES", "ActivePointer", "Assembler", "BASELINE", "BASELINE_REV", "BASE_UI_MANIFEST",
    "BGM_ENTRIES", "BGM_PREFIX_SHA256", "BGM_SECTIONS", "BOSS_RUSH_MANIFEST",
    "CSS_MODES", "Catalog", "DRAMA_MANIFEST", "EBOSS_MANIFEST",
    "EN_BASE_WIN_SET_SHA256", "FIGHTS", "FONTEX00_SHA256", "FONTS", "FONT_BANKS", "FONT_DDS",
    "FONT_SET", "FONT_SETS", "FONT_SET_FRA", "FONT_SET_KOR", "FONT_SET_RUS", "FONT_SET_SPA",
    "FONT_SET_ZH", "FileRecord", "GAME",
    "GENERATED", "HEROINE12_MANIFEST", "INPUTS", "LAYERS", "LEGACY_ARCADES_MANIFEST", "LOCALES",
    "LOCAL_ENCODINGS", "MENU_COUNT", "MODES", "NEW_LANGS", "NON_RUNTIME", "PREBATTLE_MANIFEST",
    "PREBATTLE_VN_OGG", "ROOT", "RouteEntry", "SAKURA", "SPECIAL_OPENINGS", "STAGE",
    "STAGES", "STAGE_PINS", "STANDALONE_SHA256", "STOCK_FILES", "STOCK_PIN", "SURVIVAL00_SHA256",
    "TAG_LEAVES", "UI_CODECS", "VARIANT_BGM_ALIASES", "VARIANT_STAGES", "VN_MANIFEST",
    "VOICE_INVENTORY_SHA256", "WORK", "art_key", "atomic_write", "canonical",
    "check_base_route", "check_menu_rows", "check_stock", "checked", "css_bgm_table",
    "default_game_dir", "file_hash", "info_keys", "localized_ini_files",
    "localized_move_lists", "main", "make_css_bgms", "normalize_path", "open_pac", "parse_args",
    "prepare_compile", "prune_old_revs", "publish_validated_catalog", "read", "record_link",
    "require", "require_files", "resolve", "script_encoding", "shared_stage_override",
    "signed_stage_titles", "slot", "stage_manifest", "summary",
    "system_keys", "ui_encoding", "valid_bitmap_fnt", "valid_extended_bitmap_fnt",
    "valid_font_dds", "validate", "validate_arcade_table", "validate_arcades", "validate_chapter",
    "validate_css_bgm", "validate_eboss", "validate_eng_scripts", "validate_expansion",
    "validate_fonts", "validate_menu_tables", "validate_players", "validate_prebattle",
    "validate_script_text", "validate_stage_select", "validate_vorbis", "verify_master",
    "verify_release", "verify_release_tree", "verify_revision",
)


def summary(catalog, root):
    counts = defaultdict(lambda: [0, 0])
    total_bytes = 0
    for r in catalog.files:
        bucket = counts[(r.mode, r.lang)]
        bucket[0] += 1
        bucket[1] += r.bytes
        total_bytes += r.bytes
    groups = {}
    total_routes = 0
    for mode in MODES:
        groups[mode] = {}
        for layer in ("common", *LOCALES):
            file_count, byte_count = counts[(mode, layer)]
            route_count = len(catalog.routes[mode][layer])
            groups[mode][layer] = dict(files=file_count, bytes=byte_count, routes=route_count)
            total_routes += route_count
    return dict(rev=catalog.rev, manifest_sha256=file_hash(root / "releases" / catalog.rev / "manifest.json"),
                files=len(catalog.files), bytes=total_bytes, layers=groups,
                routes=total_routes,
                stock_hashes=dict(catalog.stock_hashes))


def record_link(root, dll):
    active = ActivePointer.from_dict(read(root / "active.json"))
    require(file_hash(root / active.manifest) == active.manifest_sha256, "Manifest changed during link")
    receipt = dict(rev=active.rev, manifest_sha256=active.manifest_sha256, dll_sha256=file_hash(dll))
    atomic_write(root / "build_receipt.json", canonical(receipt))


def parse_args(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, allow_abbrev=False)
    parser.add_argument("--game", "--game-dir", type=Path, default=GAME)
    parser.add_argument("--output", type=Path, default=STAGE)
    parser.add_argument("--verify-only", action="store_true", help="Read-only catalog and stock verification")
    parser.add_argument("--prune-old-revs", action="store_true",
                        help="Remove superseded revision directories in <output>/releases after publishing")
    parser.add_argument("--audit", type=Path, help="Write the input and migration ledger outside the release")
    return parser.parse_args(argv)


def prepare_compile(argv=None):
    """Return 42 to skip DLL compilation (--help / --verify-only), 0 to compile, or non-zero on error."""
    import contextlib
    import io
    try:
        with contextlib.redirect_stdout(io.StringIO()), contextlib.redirect_stderr(io.StringIO()):
            args = parse_args(argv)
    except SystemExit as exc:
        return 42 if exc.code in (0, None) else (exc.code if isinstance(exc.code, int) else 1)
    if args.verify_only:
        return 42
    (args.output / "build_receipt.json").unlink(missing_ok=True)
    return 0


def main(argv=None):
    args = parse_args(argv)
    root, game = args.output.resolve(), args.game.resolve()
    require_files(*(game / name for name in STOCK_FILES))
    require(not (args.verify_only and args.prune_old_revs), "--prune-old-revs cannot be combined with --verify-only")
    if args.audit:
        audit = args.audit.resolve()
        require(not args.verify_only and not audit.is_relative_to(root) and not audit.is_relative_to(game)
                and audit.suffix == ".json", "Invalid audit destination")
    if args.verify_only:
        result = verify_master(root, game)
    else:
        packs = PackPool()
        with encoding_session(packs):
            assembler = Assembler(game, packs=packs)
            built = assembler.build(root)
        # Re-read active.json, manifest.json, and every staged file on disk without
        # re-running a second full Assembler.assemble() or re-hashing stock archives.
        result = verify_release_tree(root, built.stock_hashes)
        result.require_same_content(built)
        if args.prune_old_revs:
            pruned = prune_old_revs(root, result.rev, game)
            if pruned:
                print(f"Pruned {len(pruned)} superseded release(s) from {root / 'releases'}", flush=True)
    stats = summary(result, root)
    if args.audit:
        stats.update(inputs=assembler.receipts, baseline=assembler.p0, extra=assembler.ledger,
                     decisions=Counter(r["decision"] for r in assembler.ledger))
        atomic_write(audit, (json.dumps(stats, indent=2, ensure_ascii=False) + "\n").encode())
    print(f"PASS rev={result.rev} manifest_sha256={stats['manifest_sha256']} "
          f"files={stats['files']} bytes={stats['bytes']} routes={stats['routes']} stock=11/11")


if __name__ == "__main__":
    main()
