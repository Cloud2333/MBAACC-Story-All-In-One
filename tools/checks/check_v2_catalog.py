"""Automated verification suite for the v2 per-entry overlay catalog and P0 baseline."""
from __future__ import annotations

import argparse
from contextlib import ExitStack
from hashlib import sha256
import json
from pathlib import Path
import shutil
import sys
from tempfile import TemporaryDirectory

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / "source/patch"), str(ROOT / "tools/builders")]

from catalog import (
    PACKS,
    Catalog,
    FileRecord,
    RouteEntry,
    normalize_path,
    require,
    publish_validated_catalog,
    resolve,
    verify_release,
    write_release,
)
from filepac import FilePac
from migrate_content import BASELINE, GAME, LEDGER, LEGACY, STAGE, STOCK, extract


def assert_raises(fn, *args, **kwargs):
    try:
        fn(*args, **kwargs)
    except ValueError:
        return
    raise AssertionError(f"Expected ValueError from {fn.__name__}({args!r}, {kwargs!r})")


def verify(game: Path) -> None:
    require(BASELINE.is_file() and LEDGER.is_file(), "Missing P0 baseline or migration ledger")
    baseline = json.loads(BASELINE.read_bytes())
    ledger = json.loads(LEDGER.read_bytes())
    require(baseline["stock_hashes"] == STOCK, "P0 baseline stock hash drift")
    require(len(baseline["changed_entries"]) == 835, "Expected 835 changed entries in P0 baseline")
    require(len(ledger["files"]) == 6404, "Expected 6404 ledger entries")

    # 1. Verify staged v2 baseline release + all 11 stock hashes
    catalog = verify_release(STAGE, game)
    require(len(catalog.files) == 835, f"Expected 835 staged files, got {len(catalog.files)}")
    release_root = STAGE / "releases" / catalog.rev

    # 2. Verify byte-for-byte equivalence against legacy shadow .p archives & zero JP/EN leakage
    shadows = {c: FilePac(ROOT / LEGACY / c) for c in ("0003.p", "0004.p", "0007.p", "0008.p")}
    with ExitStack() as stack:
        readers = {c: stack.enter_context(p.batch_reader()) for c, p in shadows.items()}
        for row in baseline["changed_entries"]:
            key = row["virtual_path"]
            container = row["container"]
            expected_bytes = readers[container](key)
            require(sha256(expected_bytes).hexdigest() == row["zh_sha256"], f"Shadow mismatch: {key}")

            res_zh = resolve(catalog, "base", "zh", key)
            require(res_zh.action == "override", f"ZH did not override: {key}")
            staged_bytes = (release_root / res_zh.rel_path).read_bytes()
            require(staged_bytes == expected_bytes, f"ZH staged byte mismatch: {key}")

            for other in ("jpn", "eng"):
                res_other = resolve(catalog, "base", other, key)
                require(res_other.action == "stock", f"{other} leaked ZH override on {key}")

    # 3. Protected paths always resolve to stock
    for protected in (*PACKS, "./0003.p", "System/_App.ini", "Saves/slot0.json", "MBAACC_CN/active.json"):
        for lang in ("jpn", "eng", "zh"):
            require(resolve(catalog, "base", lang, protected).action == "stock",
                    f"Protected path intercepted: {protected} ({lang})")

    # 4. Path safety & normalization negative tests
    for bad in ("../secret.txt", r"foo\..\..\bar", r"\\server\share\a.txt",
                "file.txt:ads", "/abs/path", "dir/", "", "中文/path.txt", "con.txt", "a/nul"):
        assert_raises(normalize_path, bad)

    # 5. Determinism across fresh rebuild + negative tamper/unlisted/absent tests
    payloads, routes, _ = extract(game)
    with TemporaryDirectory(prefix="v2_catalog_check_") as tmp:
        tmp_root = Path(tmp)
        rebuilt = write_release(tmp_root / "det", payloads, routes, STOCK)
        require(rebuilt.rev == catalog.rev, f"Non-deterministic rev: {rebuilt.rev} != {catalog.rev}")
        require(publish_validated_catalog(tmp_root / "det", rebuilt, payloads) == rebuilt,
                "Prebuilt catalog publication changed the release")
        assert_raises(publish_validated_catalog, tmp_root / "det", rebuilt, payloads[:-1])
        record, data = payloads[0]
        assert_raises(publish_validated_catalog, tmp_root / "det", rebuilt,
                      [(record, data + b"\x00"), *payloads[1:]])
        require(
            (tmp_root / "det/releases" / rebuilt.rev / "manifest.json").read_bytes()
            == (release_root / "manifest.json").read_bytes(),
            "Non-deterministic manifest bytes",
        )

        # Negative test A: tamper a staged file
        tamper_a = tmp_root / "tamper_file"
        shutil.copytree(STAGE, tamper_a)
        first_file = tamper_a / "releases" / catalog.rev / catalog.files[0].rel_path
        first_file.write_bytes(first_file.read_bytes() + b"\x00")
        assert_raises(verify_release, tamper_a, game)

        # Negative test B: tamper active.json manifest_sha256
        tamper_b = tmp_root / "tamper_active"
        shutil.copytree(STAGE, tamper_b)
        act_path = tamper_b / "active.json"
        act_obj = json.loads(act_path.read_bytes())
        act_obj["manifest_sha256"] = "0" * 64
        act_path.write_bytes(json.dumps(act_obj, sort_keys=True, separators=(",", ":")).encode() + b"\n")
        assert_raises(verify_release, tamper_b, game)

        # Negative test C: unlisted stray file inside releases/<rev>/
        tamper_c = tmp_root / "unlisted"
        shutil.copytree(STAGE, tamper_c)
        (tamper_c / "releases" / catalog.rev / "stray.tmp").write_bytes(b"stray")
        assert_raises(verify_release, tamper_c, game)

    # 6. Verify terminal "absent" & precedence order (mode,lang) > (mode,common) > (base,lang) > (base,common) > stock
    rec_base_common = FileRecord.from_bytes(
        b"bc", id="common/base/x.bin", mode="base", lang="common",
        rel_path="common/base/x.bin", encoding="binary", font_set_id="",
        container="", original_entry="", allowed_modes=("base", "boss_rush"),
    )
    rec_mode_common = FileRecord.from_bytes(
        b"mc", id="common/boss_rush/x.bin", mode="boss_rush", lang="common",
        rel_path="common/boss_rush/x.bin", encoding="binary", font_set_id="",
        container="", original_entry="", allowed_modes=("boss_rush",),
    )
    mini = Catalog.build(
        [rec_base_common, rec_mode_common],
        {
            "base": {"common": {"grp/x.dds": RouteEntry.override(rec_base_common)}},
            "boss_rush": {
                "common": {"grp/x.dds": RouteEntry.override(rec_mode_common)},
                "jpn": {"grp/x.dds": RouteEntry("absent")},
            },
        },
        STOCK,
    )
    require(resolve(mini, "boss_rush", "jpn", "grp/x.dds").action == "absent", "absent must terminate lookup")
    require(resolve(mini, "boss_rush", "eng", "grp/x.dds").file_id == rec_mode_common.id, "mode common precedence failed")
    require(resolve(mini, "base", "jpn", "grp/x.dds").file_id == rec_base_common.id, "base common precedence failed")

    print(
        f"PASS check_v2_catalog: rev={catalog.rev}, 835/835 ZH byte-exact, "
        f"0 JP/EN leaks, 11/11 stock verified, determinism + all negative tests PASSED."
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dir", type=Path, default=GAME)
    verify(parser.parse_args().game_dir)
