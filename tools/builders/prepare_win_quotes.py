"""Build or verify the isolated SPECIAL MODE Win Quote Player metadata. Run with python -B."""
from __future__ import annotations

import argparse
import json
import os
from pathlib import Path
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / ".build/work/win_quotes_v2"
STAGE_ROOT = ROOT / ".build/stage/v2_release"
CATALOG = "common/special/win_quotes_catalog.json"
MANIFEST = "win_quotes_v2_manifest.json"
CONTRACT = "integration_contract.json"
AUDIT = "source_audit.json"

sys.path[:0] = [str(ROOT / "source/patch"), str(ROOT / "vn_ingame/research")]
from asset_io import default_game_dir, read_unique_json, relative_files, require, sha256_bytes
from catalog import atomic_write
from special import scenarios, win_quotes


def default_release(root: Path = STAGE_ROOT) -> Path:
    return scenarios.default_release(root)


STAGE = default_release()


def encode(obj):
    return (json.dumps(obj, ensure_ascii=False, sort_keys=True, indent=2, allow_nan=False) + "\n").encode("utf8")


def payload(game, release, aa):
    catalog, contract, audit = win_quotes.build(game, release, aa)
    body = encode(catalog)
    require(len(body) <= 16 * 1024 * 1024, "Special catalog exceeds runtime limit")
    manifest = encode(dict(schema=1, mode="special", files={
        CATALOG: dict(sha256=sha256_bytes(body), size=len(body))}))
    evidence = encode(audit)
    contract.update(
        schema=1, manifest=MANIFEST, manifest_sha256=sha256_bytes(manifest),
        audit=AUDIT, audit_sha256=sha256_bytes(evidence),
        catalogs=[CATALOG], file_count=1, total_bytes=len(body),
        wave_2=[
            "Run python -B tools/builders/prepare_win_quotes.py and repeat with --verify-only after "
            "preparing the frozen fonts, Boss Rush, legacy arcades, base eboss and SPECIAL MODE gallery.",
            "Read .build/work/win_quotes_v2/win_quotes_v2_manifest.json as a separate special layer. "
            "Check manifest_sha256 and each files[rel_path].sha256 and size. Reject duplicate paths.",
            "Merge only common/special/win_quotes_catalog.json into the master release as common language, "
            "special mode, UTF-8 JSON. Keep all three work-only receipts outside the release.",
            "Allow lookup of the checked common voice and portrait references from the special player. "
            "Keep the original media file IDs, modes and archive paths. Never copy or remap the media.",
            "Read editions by id, characters by key and quotes by id. Bind labels, names, opponent_names, "
            "condition_labels and texts to the selected language only. Keep raw flag, opponent_cid and "
            "line_index. Empty voice_source means stop audio and display the silent line.",
        ])
    return {CATALOG: body, AUDIT: evidence, MANIFEST: manifest, CONTRACT: encode(contract)}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=default_game_dir())
    parser.add_argument("--release", type=Path, default=STAGE)
    parser.add_argument("--mbaa", type=Path, default=ROOT.parent / "AA_PS2_SLPM-55184/mepRofs")
    parser.add_argument("--verify-only", action="store_true", help="Recompute all checks in memory and compare bytes")
    args = parser.parse_args()
    release = Path(os.path.abspath(args.release))
    files = payload(args.game, release, args.mbaa)
    if not args.verify_only:
        for name, raw in files.items():
            atomic_write(OUTPUT / name, raw)
    actual = relative_files(OUTPUT, "common")
    require(actual == {CATALOG}, f"Unexpected release inventory {actual}")
    for name, raw in files.items():
        if args.verify_only and name == CONTRACT:
            existing = read_unique_json(OUTPUT / name)
            expected = json.loads(raw)
            scenarios.verify_contract_revision(existing, expected, release.name, name)
        else:
            require((OUTPUT / name).read_bytes() == raw, f"WIN verification mismatch in {name}")
    contract = json.loads(files[CONTRACT])
    stats = contract["inventory"]
    print(json.dumps(dict(verified=True, quotes=stats["quotes"], text_values=stats["text_values"],
                          media=contract["media"]["verified_unique_uris"],
                          catalog_sha256=sha256_bytes(files[CATALOG]),
                          manifest_sha256=contract["manifest_sha256"]), indent=2))


if __name__ == "__main__":
    main()
