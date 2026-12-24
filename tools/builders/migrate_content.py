"""Freeze the legacy installation inputs and build only the ZH base equivalence fixture."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))
from catalog import (FileRecord, RouteEntry, atomic_write, canonical, file_hash,
                     normalize_path, require, resolve, verify_release, write_release)
from filepac import FilePac

GAME = Path(r"G:\SteamLibrary\steamapps\common\MELTY BLOOD Actress Again Current Code")
GENERATED = ROOT / ".build/generated"
STAGE = ROOT / ".build/stage/v2_zh_baseline"
BASELINE = GENERATED / "p0_baseline.json"
LEDGER = GENERATED / "migration_ledger.json"
LEGACY = "packs/8eed505cef594c3d1c01"
VN = "vn_ingame/packages/react-story-opening"
ORDER = tuple(f"{n:04}.p" for n in (8, 3, 5, 2, 7, 0, 4, 6, 1))
CHANGES = {"0003.p": 371, "0004.p": 14, "0007.p": 264, "0008.p": 186}
LOOSE = {"mbac": (154, 37), "react": (150, 36), "vs": (42, 12), "boss_rush": (56, 9)}
# Section 3.3 and Appendix C are external anchors. Never learn a new baseline from drift.
STOCK = {
    "MBAA.exe": "11270cf2da851054aa6c1bff309d50b042429abd936dca5df833bcd1de5e6c46",
    "steam_api.dll": "0bdba265a140a963464b4fad889d7a8dede05aba8c914ab2e83026255b6a2f41",
    "0000.p": "bc21a9c96ba23a37798f8a542183899dc400cd49cd9088c15bece65ed6cb5ade",
    "0001.p": "40076ce24ae9dacb4543f61419c54cdb77432d9da2b596c7e91fa6c40c4948fd",
    "0002.p": "ed53798ffa17485f952d274286e05238bc749bbf82d51ec9a2614c49d5d0d113",
    "0003.p": "848fc09e2a5839f2a37256e025ade49161c564b59b0f5e013d6e841623fcb31e",
    "0004.p": "39b3df9df78689b638642f10e9981a12624079869fc89a463a6549ae41b972ce",
    "0005.p": "54fa007cdffff36503bbf593e243197095f36e78e608d646b7f03a8b679c1868",
    "0006.p": "92f5cb97c629055348c4a0d99812581e7d47ff7b76e08761ab7a8e621d78dee0",
    "0007.p": "f37f47a23deaf29146397b4c27002c2fded5b1a57786d475f41aa3f13cd09d5c",
    "0008.p": "a311012b47e22ab9e13bdd44ca3fb830a7a3b4f8659855f2e68337732fed2a2b",
}
SHADOW = {
    "0003.p": "d2225b002b1fc829beb6ce2fe6251e6798127afcc7bdb1363598e70969984eff",
    "0004.p": "e09607d91e129cf72b61585621e72302b74cf20726fb77d49992afb765d6c6a1",
    "0007.p": "e8877dda71b16f28b19312f48c4919d8b2c9e6cbcb526b9b8a6af5804aa3037e",
    "0008.p": "457936fee83d57a9ada427c33a9fca1c84c1920c26d93573f0790e2755456898",
}


def inventory():
    """Use actual on-disk spelling in the ledger. Fail closed on unreviewed inputs."""
    files = {}
    seen = set()
    for folder, expected in (("packs", 406), ("extra", 5654), ("vn_ingame/packages", 344)):
        before = len(files)
        for path in sorted((ROOT / folder).rglob("*")):
            if not path.is_file():
                continue
            old = path.relative_to(ROOT).as_posix()
            key = normalize_path(old)
            require(key not in seen, f"legacy path collision: {old}")
            seen.add(key)
            files[old] = file_hash(path)
        require(len(files) - before == expected, f"P0 inventory drift: {folder}")
    return files


def stock_index(game):
    packs, winners, duplicates = {}, {}, defaultdict(list)
    for container in ORDER:
        pack = packs[container] = FilePac(game / container)
        for key, entry in pack.entries.items():
            require(key == normalize_path(entry.path), f"stock key mismatch: {entry.path}")
            if key in winners:
                duplicates[key].append(container)
            else:
                winners[key] = container
    return packs, winners, [
        dict(virtual_path=key, stock_pack=winners[key], stock_entry=packs[winners[key]].entries[key].path,
             lower_priority=losers) for key, losers in sorted(duplicates.items())
    ]


def extract(game):
    packs, winners, duplicates = stock_index(game)
    changed = []
    for container, expected in CHANGES.items():
        stock, shadow = packs[container], FilePac(ROOT / LEGACY / container)
        require(stock.entries.keys() == shadow.entries.keys(), f"key set changed: {container}")
        before = len(changed)
        with stock.batch_reader() as left, shadow.batch_reader() as right:
            for key in sorted(stock.entries):
                original = left(key)
                translated = right(key)
                if original == translated:
                    continue
                require(winners[key] == container, f"shadowed change: {container}/{key}")
                changed.append((dict(container=container, virtual_path=key, stock_pack=winners[key],
                                     stock_entry=stock.entries[key].path, original_entry=shadow.entries[key].path,
                                     stock_bytes=len(original), stock_sha256=sha256(original).hexdigest(),
                                     zh_bytes=len(translated), zh_sha256=sha256(translated).hexdigest()), translated))
        require(len(changed) - before == expected, f"changed count drift: {container}")
    fonts = {row["virtual_path"]: row["zh_sha256"] for row, _ in changed
             if row["virtual_path"].endswith(".fnt")}
    require(set(fonts) == {"font.fnt", "fontl.fnt", "fonts.fnt"}, "incomplete font set")
    font_id = sha256(canonical(fonts)).hexdigest()[:20]
    files, routes, rows = [], {}, []
    for row, data in changed:
        key, container = row["virtual_path"], row["container"]
        # The Japanese slot is a virtual alias. Keep it out of physical paths.
        rel = key.replace("/jpn/", "/")
        if key in fonts:
            rel = "fonts/" + rel
        encoding = ("bitmap-zh" if key.endswith((".txt", ".fnt")) else
                    "cp936-ui" if key.endswith(".ini") else "binary")
        item = FileRecord.from_bytes(
            data, id=f"zh/base/{container[:4]}/{key}", mode="base", lang="zh",
            rel_path="zh/base/" + rel, encoding=encoding,
            font_set_id=font_id if encoding == "bitmap-zh" else "",
            container=container, original_entry=row["original_entry"], allowed_modes=("base",))
        require(key not in routes, f"duplicate changed path: {key}")
        routes[key] = RouteEntry.override(item)
        files.append((item, data))
        rows.append(dict(row, logicalId=item.id, newPath=item.rel_path, encoding=encoding,
                         font_set_id=item.font_set_id))
    return files, {"base": {"zh": routes}}, dict(
        registration_order=ORDER, stock_entries={c: len(p.entries) for c, p in packs.items()},
        stock_duplicates=duplicates, changed_counts=Counter(r["container"] for r in rows),
        changed_entries=rows, font_set_id=font_id)


def loose_comparisons(files):
    rows, counts = [], {}
    prefix = f"{LEGACY}/loose/"
    for mode, expected in LOOSE.items():
        start = len(rows)
        for old, digest in files.items():
            if not old.startswith(f"{prefix}story/battle/{mode}/"):
                continue
            path = old[len(prefix):]
            extra = "extra/" + path if mode != "boss_rush" else "extra/boss_rush/scripts/" + Path(path).name
            # Compare to direct extra as specified, then separately record stage
            # tables (checked before loose) and revised scripts (after loose).
            stage, revised = "extra/arcade_stages/mbac/" + path, "extra/arcade_revised/" + path
            effective = stage if stage in files else old
            row = dict(mode=mode, virtual_path=path, loose_path=old, loose_sha256=digest,
                       extra_path=extra, extra_sha256=files[extra], different=digest != files[extra],
                       effective_path=effective, effective_sha256=files[effective])
            require(files[effective] == digest, f"stage table differs from loose: {path}")
            if revised in files:
                row.update(revised_path=revised, revised_sha256=files[revised])
            rows.append(row)
        total, diff = len(rows) - start, sum(r["different"] for r in rows[start:])
        require((total, diff) == expected, f"loose comparison drift: {mode} {total}/{diff}")
        counts[mode] = dict(total=total, different=diff)
    boss_only = sorted(set(k for k in files if k.startswith("extra/boss_rush/scripts/"))
                       - {r["extra_path"] for r in rows})
    require([Path(k).name for k in boss_only] == ["boss_rash_table.txt", "shiki_boss_table.txt"],
            "unexpected Boss-only scripts")
    return dict(loose_entries=rows, loose_counts=counts, boss_extra_only={k: files[k] for k in boss_only})


def verify_equivalence(stage, catalog, files):
    root = stage / "releases" / catalog.rev
    require(len(catalog.files) == len(files) == 835, "incorrect release count")
    for record, data in files:
        key = record.original_entry
        result = resolve(catalog, "base", "zh", key)
        require(result == RouteEntry.override(record) and (root / result.rel_path).read_bytes() == data,
                f"ZH readback mismatch: {key}")
        for lang in ("jpn", "eng"):
            require(resolve(catalog, "base", lang, key).action == "stock", f"{lang} leak: {key}")


def classify(old, digest, files, scripts, font_id):
    """Plan destinations, never copy loose assets. Review candidates are not language approvals."""
    def row(mode, consumer, layer, encoding, decision, rel, why, **details):
        rel = normalize_path(rel)
        return dict(oldPath=old, sha256=digest, mode=mode, consumer=consumer, language=layer,
                    encoding=encoding, logicalId=f"{mode}/{rel}", decision=decision,
                    newPath=f"{layer}/{mode}/{rel}", why=why, **details)

    if old in scripts:
        pair = scripts[old]
        mode = pair["mode"]
        name = Path(old).name
        control = name.endswith("_table.txt")
        effective = pair["effective_path"]
        if old == effective:
            decision, why = "recompile", "Effective legacy bytes. Preserve command order, cues and line breaks."
        elif digest == pair["effective_sha256"]:
            decision, why = "duplicate", "Identical to the effective table or loose script."
        else:
            decision, why = "superseded", "Loose script takes precedence. Retain this source for reconciliation."
        return row(mode, "battle routes" if control else "victory" if name.endswith("_win.txt") else "story",
                   "common" if control else "zh", "ascii-control" if control else "bitmap-zh:" + font_id,
                   decision, ("routes/" if control else "scripts/") + name, why, effectivePath=effective)
    if old.startswith(LEGACY + "/"):
        name = Path(old).name
        require(name in SHADOW, f"unclassified pack: {old}")
        return row("base", "FilePac", "zh", "binary", "extract-delta", name[:4],
                   "Logical group only. See changed_entries for each output. Never publish this archive.",
                   entries=CHANGES[name])
    vn = old.startswith(VN + "/")
    require(vn or old.startswith("extra/"), f"unclassified input: {old}")
    rel = normalize_path(old[len(VN) + 1:] if vn else old[len("extra/"):])
    mode = "vn" if vn else "base"
    calibrated = rel.startswith("audio_aacc/")
    rel = rel.removeprefix("audio_aacc/")
    if rel.startswith(("heroine12/", "drama/", "boss_rush/")):
        mode, rel = rel.split("/", 1)
    elif rel.startswith(("ui_mbac/", "ui_react/")):
        mode, leaf = rel[3:].split("/", 1)
        rel = "ui/" + leaf
    elif rel.startswith("arcade_stages/"):
        _, mode, rel = rel.split("/", 2)
    elif rel.startswith("arcade_revised/"):
        mode, rel = "mbac", rel.removeprefix("arcade_revised/")
    elif rel.startswith(("story/st_", "data/", "se/", "bgm/mbac", "bgm/bgm_mbac", "movie/mbac")):
        mode = "react" if rel.startswith(("se/story_se/mbac_r", "se/windemo_se/mbac_rw")) else "mbac"
    elif rel.startswith(("bgm/react", "bgm/bgm_react")):
        mode = "react"
    elif rel.startswith("movie/muji"):
        mode = "vn"
    elif rel.startswith("grp/ending/ed_bg/ed_chabg"):
        page = int(rel.split("ed_chabg")[1][:2])
        mode = "react" if 40 <= page <= 59 else "mbac" if 60 <= page <= 88 else "base"

    name = Path(rel).name
    suffix = Path(rel).suffix
    if rel.startswith("scripts/") and name.endswith("_table.txt"):
        return row(mode, "battle routes", "common", "cp932", "retain-control", "routes/" + name,
                   "Boss-only table in extra. Preserve control fields and Japanese comments.")
    if rel.startswith("information/"):
        return row(mode, "menu", "zh", "cp936-ui", "split-fields", "information/" + name,
                   "Chinese hints in both native slots. Extract additions and merge into one base menu per locale.")
    if suffix in (".ogg", ".wav"):
        consumer = "victory and VS audio" if rel.startswith("se/windemo_se/") else "audio"
        alternate = "extra/audio_aacc/" + rel
        if not calibrated and mode in ("base", "mbac", "react") and alternate in files:
            return row(mode, consumer, "common", "binary", "superseded", rel,
                       "Calibrated recording takes priority for this slot.", effectivePath=alternate)
        return row(mode, consumer, "common", "binary", "retain", rel,
                   "Calibrated recording." if calibrated else "Audio is independent of subtitle selection.")
    if suffix in (".mpg", ".mp4"):
        return row(mode, "movie", "common", "binary", "review-video", rel,
                   "Check embedded lettering, source timing and locale overlays before sharing.")
    if suffix == ".json":
        if name in ("audio-audit.json", "audio-levels.json") or (name == "manifest.json" and mode != "heroine12"):
            return row(mode, "build metadata", "common", "utf8", "regenerate", rel,
                       "Keep input provenance. Regenerate indices and audits outside playable payloads as appropriate.")
        return row(mode, "player text", "zh", "utf8", "split-fields", rel,
                   "Keep localized fields by stable ID. Move control flow, clocks and asset references to common.")
    if suffix in (".txt", ".ini"):
        raw = (ROOT / old).read_bytes()
        encoding = ("ascii-control" if raw.isascii() else
                    "utf8" if rel == "bgm/bgm.txt" else "cp932")
        raw.decode("ascii" if encoding == "ascii-control" else encoding)
        return row(mode, "control data", "common", encoding, "retain-control" if raw.isascii() else "split-fields",
                   rel, "Preserve IDs, loop points and commands. Isolate any display fields before sharing.")
    if suffix in (".cpf", ".wmt", ".ha6", ".cg", ".pat", ".pal", ".dat"):
        return row(mode, "battle data", "common", "binary", "review-data", rel,
                   "Check embedded strings and textures before sharing." if suffix != ".wmt" else
                   "Empty Hermes WMT is not a victory translation source.")
    if suffix == ".ttf":
        return row(mode, "dialogue font", "zh", "binary", "review-license", rel,
                   "Verify glyph coverage and redistribution terms before packaging.")
    require(suffix in (".dds", ".png", ".bmp", ".jpg", ".gif"), f"unclassified asset: {old}")
    if mode == "heroine12":
        original = ROOT / ".build/tmfools2013/site" / ("img" if rel.startswith("hub/") else "image") / Path(old).name
        source_hash = file_hash(original)
        if source_hash != digest:
            return row(mode, "player artwork", "zh", "binary", "localized-art", rel,
                       "Changed from site source. Keep separate from original art.", sourceSha256=source_hash)
        return row(mode, "player artwork", "common", "binary", "review-image", rel,
                   "Identical to site source. Verify text and all GIF frames before sharing.", sourceSha256=source_hash)
    if "/vs_command/" in rel:
        slot = rel.split("/")[-2]
        return row(mode, "pre-fight command", slot, "binary", "review-blank", rel.replace(f"/{slot}/", "/"),
                   "Transparent candidate in this native slot. Preserve masking until character mapping is approved.")
    layer = "common"
    if "/jpn/" in rel or "/stsel_jp/" in rel or name.startswith(("map_bg00", "map_pn00")):
        layer = "zh"
    elif "/eng/" in rel or "/stsel_en/" in rel or name.startswith(("map_bg01", "map_bg02")):
        layer = "eng"
    elif mode == "drama" and rel.startswith(("nameplates/", "ui/ed_font")):
        layer = "zh"
    elif mode == "vn" and rel.startswith(("credits/", "ui/title_logo")):
        layer = "zh"
    rel = rel.replace("/jpn/", "/").replace("/eng/", "/")
    if "arcade_revised/" in old:
        why = "MBAC revised presentation takes precedence over the general version."
    elif layer == "zh":
        why = "Legacy Chinese art including native JP-slot replacements. Never route to Japanese."
    elif layer == "eng":
        why = "English presentation slot. Verify lettering before reuse."
    else:
        why = "Candidate only. Check text, palette and alpha before authorizing shared art."
    return row(mode, "presentation", layer, "binary", "review-image", rel, why)


def make_ledger(files, baseline):
    scripts = {}
    for item in baseline["loose_entries"]:
        for field in ("loose_path", "extra_path", "effective_path", "revised_path"):
            if field in item:
                scripts[item[field]] = item
    rows = [classify(old, digest, files, scripts, baseline["font_set_id"]) for old, digest in sorted(files.items())]
    require(sum(r["decision"] == "localized-art" for r in rows) == 138, "Heroine12 art drift")
    targets = defaultdict(list)
    for r in rows:
        targets[r["newPath"]].append(r)
    for path, group in targets.items():
        if len(group) == 1:
            continue
        # Record parallel sources explicitly. A candidate target is not permission to overwrite.
        require(all("effectivePath" in r or r["decision"] in ("recompile", "retain", "split-fields")
                    for r in group), f"unresolved candidate collision: {path}")
    return dict(legacy_revision=Path(LEGACY).name, counts=Counter(r["oldPath"].split("/")[0] for r in rows),
                by_decision=Counter(r["decision"] for r in rows), files=rows)


def run(game):
    coverage = json.loads((ROOT / "coverage.json").read_bytes())
    require(coverage["pack_directory"] == LEGACY and coverage["archives"].keys() == SHADOW.keys(),
            "coverage selects a different revision")
    print("Hashing stock and legacy inputs...", flush=True)
    stock = {name: file_hash(game / name) for name in STOCK}
    require(stock == STOCK, f"stock drift: {[n for n in STOCK if stock[n] != STOCK[n]]}")
    files = inventory()
    shadows = {name: files[f"{LEGACY}/{name}"] for name in SHADOW}
    require(shadows == SHADOW, "legacy pack drift")
    for name, digest in shadows.items():
        require(coverage["archives"][name] == {"original_sha256": stock[name], "localized_sha256": digest},
                f"coverage hash mismatch: {name}")
    print("Comparing all FilePac plaintext and legacy scripts...", flush=True)
    payloads, routes, baseline = extract(game)
    baseline.update(legacy_pack_directory=LEGACY, stock_hashes=stock, legacy_hashes=shadows,
                    stock_bytes={name: (game / name).stat().st_size for name in STOCK},
                    legacy_bytes={name: (ROOT / LEGACY / name).stat().st_size for name in SHADOW},
                    **loose_comparisons(files))
    ledger = make_ledger(files, baseline)
    baseline["ledger_sha256"] = sha256(canonical(ledger)).hexdigest()
    frozen = canonical(baseline)
    if BASELINE.exists():
        require(BASELINE.read_bytes() == frozen, "P0 freeze differs. Existing baseline preserved.")
    print("Writing and verifying the isolated ZH base stage...", flush=True)
    catalog = write_release(STAGE, payloads, routes, stock)
    checked = verify_release(STAGE, game)
    require(checked == catalog, "catalog readback mismatch")
    verify_equivalence(STAGE, checked, payloads)
    atomic_write(LEDGER, canonical(ledger))
    if not BASELINE.exists():
        atomic_write(BASELINE, frozen)
    print(f"stock={len(stock)} shadow={len(shadows)} entries={len(payloads)} ledger={len(ledger['files'])}")
    print("changed", dict(baseline["changed_counts"]), "loose", baseline["loose_counts"])
    print("rev", catalog.rev, "manifest_sha256", file_hash(STAGE / "releases" / catalog.rev / "manifest.json"))
    print("p0_sha256", file_hash(BASELINE), "ledger_sha256", file_hash(LEDGER))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game-dir", type=Path, default=GAME, help="read-only stock input directory")
    run(parser.parse_args().game_dir)
