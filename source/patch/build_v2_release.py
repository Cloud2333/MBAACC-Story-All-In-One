"""Assemble the signed trilingual stages. Never install into the Steam directory."""
from __future__ import annotations

import argparse
from collections import Counter, defaultdict
from hashlib import sha256
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import struct
import sys

sys.dont_write_bytecode = True
from arcade_stages import VARIANT_BGM_ALIASES, VARIANT_STAGES
from catalog import (ActivePointer, Catalog, FileRecord, LAYERS, LOCALES, MODES, RouteEntry, STOCK_FILES,
                     _parse, _plain, _verify_tree, atomic_write, canonical, file_hash, normalize_path,
                     publish_validated_catalog, require, resolve, verify_release)

ROOT = Path(__file__).resolve().parents[2]
GAME = Path(r"G:\SteamLibrary\steamapps\common\MELTY BLOOD Actress Again Current Code")
WORK = ROOT / ".build/work"
STAGE = ROOT / ".build/stage/v2_release"
BASELINE = STAGE.parent / "v2_zh_baseline"
GENERATED = ROOT / ".build/generated"
# SHA-256 of canonical Appendix C stock_hashes, independent of the selected manifest.
STOCK_PIN = "c0dda5ceabbf165b697b5d50be3c2e6601672c7e3f92008da4e72a7aa22cb542"
BASELINE_REV = "d399c5c43919e02187a9"
FONT_SET = "28a1dd8be4d32e99a0be"
FONTEX00_SHA256 = "0e05410e2d945db4fd93506289fe0acc25cd638b0bcc37892fa7efe2f5b1c819"
EN_BASE_WIN_SET_SHA256 = "1b00aff8fb966d109700b268dae1be194e59c2a39cf7867a3e98df7d22dc579c"
ARCHIVED_WIN_SET_SHA256 = "1b00aff8fb966d109700b268dae1be194e59c2a39cf7867a3e98df7d22dc579c"
# Standalone proof for the approved master when the matching build inputs
# are absent. Bind every record and route to the exact set of six stage pins.
STANDALONE_SHA256 = "320799823530302aacddbbb0c19c9993977971065ec64d911403be40e158f8c9"
FONTS = ("font.fnt", "fontl.fnt", "fonts.fnt")
FIGHTS = ("base", "mbac", "react", "boss_rush", "vs", "vn")
STAGES = ("base", "mbac", "react", "boss_rush", "vs")
ARCADES = ("base", "mbac", "react", "boss_rush")
# Approved Sakurako Megabayashi + 石杖火铊 ZH art + refactored code/loops + Wiki audit receipts.
HEROINE12_MANIFEST = "82fc76fd3a02427eb3a939404f1bab721f522181ee4b4f9e88127c32859d3006"
SAKURA = {
    "064136ce7044f39324904da11dda1176": "4d5d55e9e34f870572596336a3db40e8f2c760d54775fff62f00a99e1ee24048",
    "fc23a9fc71dc85bdf9ccfad0bf755f48": "db8b3d80758336639ddfa2c1ac3628fd8fcb64f32200ad9ba392fde5a72e9c84",
}
BASE_UI_MANIFEST = "e2b018dc09a267012b1abef1627f536fa77e05b083316764dce63c0a9bf986d1"
VN_MANIFEST = "d76348f735f2d09a679d1bede08f15f3b1857ac70cfd35b6ab6f19442e823a3f"
LEGACY_ARCADES_MANIFEST = "12a98f1b2e4c53c05a7da2f530cd2b209a1248aae7d3216541c5cde091f3e5eb"
DRAMA_MANIFEST = "44448a1492a386bf4f635b439076c646b55c072d3eb90d70604b93bbcddfbf48"
BOSS_RUSH_MANIFEST = "25a370c5154a141d0e55898a13f3ff2f519e9b7cf4039d9fb98d61a4d6dff7e7"
STAGE_PINS = {
    "base_ui": BASE_UI_MANIFEST,
    "vn_v2": VN_MANIFEST,
    "legacy_arcades_v2": LEGACY_ARCADES_MANIFEST,
    "boss_rush": BOSS_RUSH_MANIFEST,
    "drama_v2": DRAMA_MANIFEST,
    "heroine12_v2": HEROINE12_MANIFEST,
}
INPUTS = {
    "base_ui": (9, {"base"}),
    "vn_v2": (457, {"vn"}),
    "legacy_arcades_v2": (1098, {"mbac", "react", "vs"}),
    "boss_rush": (498, {"boss_rush"}),
    "drama_v2": (241, {"drama"}),
    "heroine12_v2": (936, {"heroine12"}),
}
NON_RUNTIME = {"review_credits_ui.png", "review_eng_extra_art.png", "review_jpn_extra_art.png",
               "art_audit.json", "boss_rush_menu.json", "review_nameplates.png",
               "common/boss_rush/audio-audit.json"}


def read(path):
    return json.loads(path.read_bytes())


def require_files(*paths):
    missing = [str(p) for p in paths if not p.is_file() or p.stat().st_size == 0]
    require(not missing, "Missing or empty input files: " + ", ".join(missing))


def checked(path, expected):
    raw = path.read_bytes()
    require(sha256(raw).hexdigest() == expected, f"Input SHA-256 mismatch: {path}")
    return raw


def slot(lang):
    return "eng" if lang == "eng" else "jpn"


def active_win_names(pack):
    prefix = "story/battle/eng/"
    names = {p[len(prefix):] for p in pack.entries if p.startswith(prefix) and p.endswith("_win.txt")}
    names -= {"gakiha_win.txt", "g_chaos_win.txt"}  # empty / unused Steam tables
    require(len(names) == 36, f"Active EN WIN count: {len(names)}")
    return sorted(names)


def system_keys(lang):
    return [f"information/{slot(lang)}/{name}.ini" for name in ("optioninfo", "system_info")]


def atlas(png, size):
    """One uncompressed BGRA8 DDS page. Verify every RGBA byte on readback."""
    from PIL import Image
    image = Image.open(BytesIO(png)).convert("RGBA")
    require(list(image.size) == size, "Wrong atlas dimensions")
    out = BytesIO()
    image.save(out, format="DDS")
    require(Image.open(out).convert("RGBA").tobytes() == image.tobytes(), "DDS pixel mismatch")
    return out.getvalue()


def art_key(lang, key):
    folder, name = key.rsplit("/", 1)
    if folder == "grp/bgselect":
        tag = "en" if lang == "eng" else "jp"
        return f"{folder}/stsel_{tag}/" + name.replace("stsel", "stsel_" + tag)
    if folder in ("story/st_name", "grp/nextstage_aa/c_name"):
        return f"{folder}/{slot(lang)}/{name}"
    return key


def info_keys(data, lang):
    raw = data.decode("cp936" if lang == "zh" else "cp932")
    keys = re.findall(r"(?m)^[ \t]*([A-Za-z0-9_]+)[ \t]*=", raw.split("[Information]", 1)[1])
    require(len(keys) == len(set(keys)) == 47, f"Menu keys: {lang}")
    return set(keys)


def open_pac(path: Path, packs=None):
    from filepac import FilePac
    key = Path(path).resolve()
    if packs is not None:
        if key not in packs:
            packs[key] = FilePac(key)
        return packs[key]
    return FilePac(key)


def verify_release_tree(stage_root: Path, verified_stock) -> Catalog:
    """Verify active.json, manifest.json, and every staged file against pre-verified stock hashes."""
    root = Path(stage_root)
    _plain(root)
    _plain(root / "active.json")
    active = ActivePointer.from_dict(_parse((root / "active.json").read_bytes()))
    path = root / active.manifest
    for component in (root / "releases", path.parent, path):
        _plain(component)
    raw = path.read_bytes()
    require(sha256(raw).hexdigest() == active.manifest_sha256, "manifest SHA-256 mismatch")
    catalog = Catalog.from_dict(_parse(raw))
    require(catalog.rev == active.rev, "active revision mismatch")
    _verify_tree(path.parent, raw, catalog)
    require(dict(catalog.stock_hashes) == dict(verified_stock), "stock SHA-256 mismatch")
    return catalog


def prune_old_revs(stage_root: Path, active_rev: str, game: Path = GAME) -> list[str]:
    """Remove superseded 20-hex revision directories in stage_root/releases, preserving active_rev."""
    root = Path(stage_root).resolve()
    require(not root.is_relative_to(Path(game).resolve()), "Refusing to prune inside Steam")
    _plain(root)
    active = ActivePointer.from_dict(read(root / "active.json"))
    require(active.rev == active_rev, "Active revision mismatch before pruning")
    releases = root / "releases"
    _plain(releases)
    removed = []
    for child in sorted(releases.iterdir()):
        if child.name == active_rev or not re.fullmatch(r"[0-9a-f]{20}", child.name):
            continue
        _plain(child)
        if child.is_dir():
            shutil.rmtree(child)
            removed.append(child.name)
    return removed


class Assembler:
    def __init__(self, game, *, retain_payloads=True, packs=None, verified_stock=None):
        self.retain_payloads = retain_payloads
        self.game = game
        self._packs = {} if packs is None else packs
        self._verified_stock = verified_stock
        self.payloads = {}
        self.routes = {m: {l: {} for l in LAYERS} for m in MODES}
        self.sources = {}
        self.p0 = {}
        self.ledger = []
        self.receipts = {}
        self.voice_users = defaultdict(set)
        self.variants = {source: f"bg/{stem}.dat" for stem, kind, source, *_ in VARIANT_STAGES.values()
                         if kind == "arcade_stages"}
        self.variants["mbac/bg/bg28info.txt"] = "bg/ac28info.txt"
        self.variants.update({v.removeprefix("arcade_stages/"): k for k, v in VARIANT_BGM_ALIASES.items()})

    def _pac(self, path: Path):
        return open_pac(path, self._packs)

    def add(self, rel, data, keys, *, consumers=None, encoding="binary", container="", entry=""):
        rel = normalize_path(rel)
        lang, mode, _ = rel.split("/", 2)
        require(rel not in self.payloads, f"Physical collision: {rel}")
        # An explicit (mode, key) pair grants just that alias to a second mode.
        pairs = {(mode, k) if isinstance(k, str) else k for k in keys}
        require(pairs, f"No route: {rel}")
        scopes = set(consumers or (mode,)) | {m for m, _ in pairs}
        record = FileRecord.from_bytes(
            data, id=rel, rel_path=rel, mode=mode, lang=lang, encoding=encoding,
            font_set_id=FONT_SET if encoding == "bitmap-zh" else "",
            container=container, original_entry=entry, allowed_modes=tuple(m for m in MODES if m in scopes))
        record.validate()
        self.payloads[rel] = record, data if self.retain_payloads else None
        for scope, key in sorted(pairs):
            table = self.routes[scope][lang]
            key = normalize_path(key)
            require(key not in table, f"Route collision: {scope}/{lang}/{key} -> {rel}")
            table[key] = RouteEntry.override(record)
        return rel

    def baseline(self):
        from base_zh_updates import build_zh_base_overrides
        base = (verify_release_tree(BASELINE, self._verified_stock)
                if self._verified_stock is not None else verify_release(BASELINE, self.game))
        require(base.rev == BASELINE_REV and len(base.files) == 835, "Unapproved P0")
        check_stock(base)
        self.stock = base.stock_hashes
        self.origins = {}
        zh_updates = build_zh_base_overrides(self.game, packs=self._packs)
        missing = {key for key in zh_updates if key.startswith("story/battle/")} - base.routes["base"]["zh"].keys()
        require(not missing, f"Unrouted ZH translations: {sorted(missing)}")
        for key, route in base.routes["base"]["zh"].items():
            f = base.by_id[route.file_id]
            rel = "zh/base/" + key.replace("/jpn/", "/")
            if key == system_keys("zh")[0]:
                rel = "zh/base/information/system_info.ini"
            self.p0[key] = dict(sha256=f.sha256, rel_path=rel, decision="preserved")
            self.origins[key] = dict(container=f.container, entry=f.original_entry)
            # Recompiled, consolidated help and updated extra stage titles take precedence.
            if key == "information/jpn/gamemenuinfo.ini" or key in {
                    "grp/nextstage_aa/bg_name/map_bg0055.dds", "grp/nextstage_aa/bg_name/map_bg0058.dds"}:
                self.p0[key]["decision"] = "superseded"
                continue
            scopes = ("base",) if key.startswith("story/battle/") else (
                ARCADES if key.startswith("story/st_name/") else
                STAGES if key.startswith(("grp/bgselect/", "grp/nextstage_aa/")) else
                FIGHTS if key.startswith(("grp/command/", "apm_com/", "grp/vsdemo_aa/")) else MODES)
            data = checked(BASELINE / "releases" / base.rev / f.rel_path, f.sha256)
            if key in zh_updates and zh_updates[key] != data:
                data = zh_updates[key]
                self.p0[key]["decision"] = "updated"
            aliases = system_keys("zh") if key == system_keys("zh")[0] else [key]
            self.add(rel, data, aliases, consumers=scopes, encoding=f.encoding, **self.origins[key])
        # The Steam host asks for OptionInfo. system_info is a v2 alias for that
        # exact table, not a fourth menu layer or a second translated copy.
        info = self._pac(self.game / "0004.p")
        for lang in ("jpn", "eng"):
            native, alias = system_keys(lang)
            raw = info.read(native)
            self.add(f"{lang}/base/information/system_info.ini", raw, [native, alias],
                     consumers=MODES, encoding="cp932", container="0004.p", entry=native)

    def stages(self):
        for name, (count, modes) in INPUTS.items():
            path = WORK / name / (name + "_manifest.json")
            pin = STAGE_PINS[name]
            manifest = json.loads(checked(path, pin))
            if name == "base_ui":
                self.ui = manifest
                checked(path.parent / "trilang_tables.inc", manifest["header_sha256"])
                files = {f"{lang}/base/{k}": v for lang, spec in manifest["locales"].items()
                         for k, v in spec["files"].items()}
            else:
                files = manifest["files"]
            require(len(files) == count, f"{name} input count")
            layer_files = {p.relative_to(path.parent).as_posix() for lang in LAYERS
                           for p in (path.parent / lang).rglob("*") if p.is_file()}
            require(layer_files == {k for k in files if k.split("/")[0] in LAYERS},
                    f"Untracked/missing stage files: {name}")
            excluded = []
            for key, meta in files.items():
                expected = meta if isinstance(meta, str) else meta["sha256"]
                data = checked(path.parent / key, expected)
                if key in NON_RUNTIME or (name == "base_ui" and key.endswith(".json")):
                    excluded.append(key)
                    continue
                rel = normalize_path(key)
                lang, mode, local = rel.split("/", 2)
                require(mode in modes, rel)
                if mode == "base":
                    if local.endswith(".png"):
                        require(local == f"menu_atlas_{lang}.png", rel)
                        self.add(f"{lang}/base/menu_atlas_0.dds",
                                 atlas(data, manifest["locales"][lang]["size"]), [f"grp/menu_atlas_{lang}.dds"])
                    else:
                        require(local == "information/gamemenuinfo.ini", rel)
                        host = f"information/{slot(lang)}/gamemenuinfo.ini"
                        self.add(rel, data, [host], consumers=MODES,
                                 encoding="cp936-ui" if lang == "zh" else "cp932",
                                 container="0004.p", entry=host)
                elif mode in ("vn", "drama", "heroine12"):
                    # Players open two physical roots. Drama timings and captions have
                    # identical filenames, so keep the common timing key unambiguous.
                    keys = [f"{mode}/{local}"]
                    if mode == "vn" and local.startswith("battle/"):
                        keys.append(local[7:])
                    if mode == "drama" and lang == "common" and local.endswith(".json"):
                        keys = [rel]
                    self.add(rel, data, keys, encoding="utf8" if local.endswith(".json") else
                             "cp932" if local.endswith(".txt") else "binary")
                elif mode == "vs" or local.startswith(("scripts/", "routes/")):
                    self.script(lang, mode, rel, data)
                elif mode == "mbac":
                    if local == "data/g_chaos.pat":
                        self.add(rel, data, ["data/g_chaos.pat"])
                        continue
                    require(local.startswith("art/"), rel)
                    logical = local[4:]
                    host = art_key(lang, logical)
                    if lang == "eng" and logical.startswith("grp/bgselect/"):
                        # MBAA.exe 0x0E2DD5 & 0x0E3054 require stsel_en != NULL in ALL languages
                        # (both Training and VS), so publish the 24 extended stsel_en plates in common/base/.
                        self.add("common/base/" + host, data, [(m, host) for m in STAGES], consumers=STAGES)
                        continue
                    keys = [host]
                    if logical.startswith(("grp/bgselect/", "grp/nextstage_aa/bg_name/")):
                        keys += [(m, host) for m in STAGES]
                    self.add(rel, data, keys)
                else:
                    require(mode == "boss_rush", rel)
                    host = art_key(lang, local)
                    self.add(rel, data, [host], encoding="cp932" if local.endswith(".txt") else "binary")
            self.receipts[name] = dict(manifest_sha256=pin, verified=count, excluded=sorted(excluded),
                                       runtime=count-len(excluded))
            if name == "legacy_arcades_v2":
                self.stock_repairs(manifest)

    def script(self, lang, mode, rel, data):
        leaf = rel.rsplit("/", 1)[1]
        native = ("jpn", "eng") if lang == "common" else (slot(lang),)
        keys = [f"story/battle/{s}/{leaf}" for s in (mode, *native)]
        if lang == "common":
            encoding = "ascii-control" if data.isascii() else "cp932"
        else:
            encoding = "bitmap-zh" if lang == "zh" else "bitmap-stock"
            for cue in re.findall(rb"(?im)^SE[ \t]+(mbac_\S+)", data):
                self.voice_users["se/story_se/" + cue.decode().lower() + ".ogg"].add(mode)
            if leaf.endswith("_win.txt"):
                for cue in re.findall(rb"(?im)^ *\d+ +\d+ +\d+\s+(mbac_\S+)", data):
                    self.voice_users["se/windemo_se/" + cue.decode().lower().removesuffix(".adx") + ".ogg"].add(mode)
        self.add(rel, data, keys, encoding=encoding)

    def stock_repairs(self, manifest):
        # Apply ONLY the two genuine stock Steam EN technical repairs (f_ciel syntax + riesex:WIN:36).
        from trilang_legacy_arcades import repair
        require(manifest["vs"]["rows"] == 1474, "Canonical VS row count")
        rules = "source/data/boss_rush_fixes.json"
        fixes = json.loads(checked(ROOT / rules, manifest["inputs"][rules]))["wins"]
        pack = self._pac(self.game / "0007.p")
        needed = ("f_ciel_win.txt", "riesex_win.txt", "ries_win.txt")
        jp, en = [{n: pack.read(f"story/battle/{lang}/{n}") for n in needed} for lang in ("jpn", "eng")]
        repair(jp, en, fixes)
        for n in ("f_ciel_win.txt", "riesex_win.txt"):
            key = f"story/battle/eng/{n}"
            self.add("eng/base/story/battle/" + n, en[n], [key], encoding="bitmap-stock",
                     container="0007.p", entry=key)

    def extras(self):
        migration = GENERATED / "migration_ledger.json"
        require(file_hash(migration) == "e5d2da883bf62cef80957abc878fc86e20ff3cc492b2211c9baa6709d6d1088e",
                "Unreviewed migration ledger")
        rows = {r["oldPath"]: r for r in read(migration)["files"] if r["oldPath"].startswith("extra/")}
        disk = {p.relative_to(ROOT).as_posix() for p in (ROOT / "extra").rglob("*") if p.is_file()}
        require(len(rows) == 5654 and disk == rows.keys(), "Unexpected v1 inventory")
        blank = self.ui["vs_command"]
        keys = {src.removeprefix("extra/") for pair in blank["pairs"] for src in pair["sources"]
                if not src.startswith("extra/arcade_revised/")}
        self.blank = self.add(blank["pairs"][0]["target"],
                              checked(ROOT / blank["canonical_source"], blank["pairs"][0]["sha256"]),
                              keys, consumers=FIGHTS)
        # The dual-root players receive the complete signed layers. Index by
        # their relative names to account for renamed, split and superseded inputs.
        mapped = defaultdict(list)
        for path in self.payloads:
            _, mode, local = path.split("/", 2)
            mapped[mode, local].append(path)
        title_donors = {r["source"]: r["output"] for r in
                        read(WORK / "legacy_arcades_v2/art_audit.json")["donors"]}
        from PIL import Image
        for old, row in sorted(rows.items()):
            data = checked(ROOT / old, row["sha256"])
            key = normalize_path(old[6:])
            decision = "retain"
            if "/vs_command/" in key:
                with Image.open(BytesIO(data)) as image:
                    require(sha256(image.convert("RGBA").tobytes()).hexdigest() == blank["decoded_rgba_sha256"], old)
                targets, decision = [self.blank], "transparent-mask"
            elif key in title_donors:
                donor = title_donors[key]
                if key.startswith("grp/bgselect/stsel_en/"):
                    targets, decision = ["common/base/" + key], "localized-art"
                else:
                    targets, decision = mapped["mbac", donor.split("/", 2)[2]], "localized-art"
            elif key == "data/g_chaos.pat":
                targets, decision = mapped["mbac", "data/g_chaos.pat"], "localized-art"
            elif key == "boss_rush/audio-audit.json":
                targets, decision = [], "authoring-only"
            elif key.startswith(("ui_mbac/", "ui_react/")) and key.split("/")[1].startswith(
                    ("win_chara_", "ed_staff", "staffroll")):
                # Retain native MBAACC win portraits and native MBAACC ED staff roll in MBAC & Re-ACT.
                targets, decision = [], "stock-mbaacc-retained"
            elif key == "drama/manifest.json":
                targets, decision = ["manifest.json"], "regenerated-index"
            elif key == "boss_rush/grp/fontex00.dds":
                targets, decision = ["zh/base/grp/fontex00.dds"], "unified-font"
            elif "/information/" in key:
                targets, decision = mapped["base", "information/gamemenuinfo.ini"], "merged-menu"
            elif key.startswith(("drama/", "heroine12/", "boss_rush/")):
                mode, local = key.split("/", 1)
                local = local.replace("/jpn/", "/").replace("/eng/", "/")
                if local.endswith("_table.txt"):
                    local = local.replace("scripts/", "routes/")
                targets, decision = mapped[mode, local], "signed-stage"
            elif "story/battle/" in key:
                mode, name = key.split("story/battle/")[1].split("/")
                folder = "routes/" if name.endswith("_table.txt") else "" if mode == "vs" else "scripts/"
                targets, decision = mapped[mode, folder + name], "signed-script"
            elif row["decision"] == "superseded":
                source = row["effectivePath"]
                require(source.startswith("extra/audio_aacc/") and source in self.sources, old)
                targets, decision = self.sources[source], "calibrated-audio"
            elif key.startswith(("grp/roundcall_aa/ko/ko_name/ko_name16.", "grp/win_aa/win_name/win_name16.")):
                target = "common/boss_rush/" + key
                require(self.payloads[target][0].sha256 == row["sha256"], old)
                targets, decision = [target], "signed-boss-duplicate"
            else:
                targets = [self.extra(key, row, data)]
                if key.startswith("audio_aacc/"):
                    decision = "calibrated-source"
                elif key.startswith(("arcade_revised/", "arcade_stages/")):
                    decision = "edition-override"
            require(targets or decision in ("authoring-only", "stock-mbaacc-retained"), f"No migration target: {old}")
            require(all(t == "manifest.json" or t in self.payloads for t in targets), old)
            self.sources[old] = targets
            self.ledger.append(dict(oldPath=old, sha256=row["sha256"], consumer=row["consumer"],
                                    decision=decision, newPaths=sorted(targets)))
        for path, users in self.voice_users.items():
            for mode in users:
                require(path in self.routes[mode]["common"], f"Unresolved cue: {mode}/{path}")

    def extra(self, key, row, data):
        key = key.removeprefix("audio_aacc/")
        lang, mode, local = "common", "base", key
        aliases = []
        consumers = ()
        origin = {}
        if key.startswith("arcade_stages/"):
            path = key.split("/", 1)[1]
            mode, local = path.split("/", 1)
            if path in self.variants:
                aliases.extend((m, self.variants[path]) for m in ("base", "vs"))
        elif key.startswith("arcade_revised/grp/"):
            mode, local = "mbac", key.split("/", 1)[1]
        elif key.startswith(("ui_mbac/", "ui_react/")):
            folder, name = key.split("/")
            mode = folder[3:]
            require(not name.startswith(("win_chara_", "ed_staff", "staffroll")), f"Retired legacy UI: {key}")
        elif key.startswith("se/"):
            mode = row["mode"]
            aliases.extend((m, key) for m in self.voice_users[key])
        elif key.startswith(("bgm/mbac_", "bgm/react_", "bgm/bgm_mbac.", "bgm/bgm_react.")):
            mode = row["mode"]
            if "_special/" in key:
                local = "bgm/" + key.rsplit("/", 1)[1]
        elif key.startswith(("data/", "story/st_face/")):
            mode = "mbac"
        elif key.startswith("grp/ending/ed_bg/"):
            page = int(key.split("ed_chabg")[1][:2])
            mode = "react" if page < 60 or page == 98 else "mbac"
            if page == 98:
                consumers = ("mbac", "react")
                aliases.append(("mbac", local))
        elif key.startswith("grp/nextstage_aa/p_name/map_pn00"):
            lang, consumers = "zh", ARCADES
        elif key.startswith("grp/nextstage_aa/bg_name/map_bg00"):
            lang, consumers = "zh", STAGES
            origin = self.origins.get(key, {})
        elif key.startswith(("grp/nextstage_aa/bg_name/map_bg01", "grp/nextstage_aa/bg_name/map_bg02")):
            # These are the Roman secondary and abbreviated titles, separate
            # surfaces from the JP/ZH primary (00) title on the same map.
            consumers = STAGES
        elif key.startswith(("grp/bgselect/stsel_view/", "grp/nextstage_aa/info_bg/",
                             "grp/roundcall_aa/round/rd_stage/", "bg/", "bgm/")):
            consumers = STAGES
        elif key.startswith(("grp/win_aa/win_chara/win_chara_16", "grp/win_aa/win_chara_red/win_charar_16")):
            consumers = ("base", "vn", "boss_rush", "vs")
        elif key.startswith("grp/"):
            mode = "mbac"
        elif key == "charaselect.txt":
            consumers = FIGHTS
        else:
            require(key.startswith("movie/") and key.endswith(".mpg"), f"Unclassified v1 file: {key}")
        return self.add(f"{lang}/{mode}/{local}", data, [local, *aliases], consumers=consumers,
                        encoding=row["encoding"], **origin)

    def assemble(self):
        """Replay all pinned inputs without publishing or writing a receipt."""
        self.baseline()
        self.stages()
        self.extras()
        for key, evidence in self.p0.items():
            r = self.routes["base"]["zh"][key]
            require(r.rel_path == evidence["rel_path"], key)
            evidence["published_sha256"] = self.payloads[r.rel_path][0].sha256
        return Catalog.build((r for r, _ in self.payloads.values()), self.routes, self.stock)

    def build(self, output):
        require(not output.is_relative_to(self.game), "Refusing to build in Steam")
        candidate = self.assemble()
        validate(candidate, lambda path: self.payloads[path][1], self.game, packs=self._packs)
        print(f"Publishing {len(candidate.files)} files, rev={candidate.rev}", flush=True)
        result = publish_validated_catalog(output, candidate, self.payloads.values())
        self.payloads.clear()
        require(result.rev == candidate.rev, "Published revision mismatch")
        return result


def check_stock(catalog):
    require(sha256(canonical(catalog.stock_hashes)).hexdigest() == STOCK_PIN, "Unsupported Steam build")


def valid_bitmap_fnt(raw: bytes) -> bool:
    """Mirror native i18n::validBitmap (source/runtime/i18n/resources.h:11)."""
    table_words = 0x7EFF
    bitmap_offset = 8 + 2 * table_words
    if len(raw) < bitmap_offset:
        return False
    count, width, height, group, shades = struct.unpack_from("<3H2B", raw)
    if not (count and width and height) or (group, shades) not in {(2, 4), (8, 0)}:
        return False
    pixels = width * height
    if pixels % group or bitmap_offset + (pixels // group) * count != len(raw):
        return False
    table = struct.unpack_from(f"<{table_words}H", raw, 8)
    return all(gid == 0xFFFF or gid < count for gid in table)


def valid_font_dds(raw):
    """FontEx00 must be the approved 1024x4096 uncompressed 32-bit ARGB8888 DDS."""
    if len(raw) != 128 + 1024 * 4096 * 4 or raw[:4] != b"DDS ":
        return False
    size, _flags, height, width, pitch, depth, mips = struct.unpack_from("<7I", raw, 4)
    pf_size, pf_flags, fourcc, bits, rm, gm, bm, am = struct.unpack_from("<II4s5I", raw, 76)
    return (size == 124 and pf_size == 32 and width == 1024 and height == 4096
            and pitch == 4096 and depth <= 1 and mips == 0
            and pf_flags == 0x41 and fourcc == bytes(4) and bits == 32
            and (rm, gm, bm, am) == (0x00FF0000, 0x0000FF00, 0x000000FF, 0xFF000000)
            and sha256(raw).hexdigest() == FONTEX00_SHA256)


def validate_eng_scripts(catalog, payload, game, *, archived=False, packs=None):
    """Official Steam AACC English stays stock except the two technical WIN repairs."""
    from trilang_legacy_arcades import WinFont, repair
    import story

    pack = open_pac(game / "0007.p", packs)
    fixes = json.loads(checked(ROOT / "source/data/boss_rush_fixes.json",
                               "de67ff4853e9e04e14a2a65f66e43fe225a317dbc54f71c06da7a5f4bd315851"))["wins"]
    repaired = ("f_ciel_win.txt", "riesex_win.txt")
    needed = (*repaired, "ries_win.txt")
    jp, en = [{n: pack.read(f"story/battle/{lang}/{n}") for n in needed} for lang in ("jpn", "eng")]
    repair(jp, en, fixes)
    win_font = WinFont(game, open_pac(game / "0004.p", packs).read("fontl_eng.fnt"))
    expected = {"story/battle/eng/" + n for n in repaired}
    routes = {k for k in catalog.routes["base"]["eng"] if k.startswith("story/battle/")}
    require(routes == expected, f"EN base script inventory mismatch: {sorted(routes ^ expected)}")
    paths = {"eng/base/story/battle/" + n for n in repaired}
    actual = {p for p in catalog.by_id if p.startswith("eng/base/story/battle/")}
    require(paths == actual, f"EN base payload inventory mismatch: {sorted(paths ^ actual)}")
    for entry in pack.entries:
        if entry.startswith("story/battle/eng/") and entry.endswith(".txt") and entry not in expected:
            require(resolve(catalog, "base", "eng", entry).action == "stock",
                    f"Unexpected EN base stock override: {entry}")
    win_digests = {}
    for leaf in repaired:
        key = "story/battle/eng/" + leaf
        rel = "eng/base/story/battle/" + leaf
        route = resolve(catalog, "base", "eng", key)
        require(route.action == "override" and route.rel_path == rel and route.file_id == rel,
                f"Incorrect EN base route: {key}")
        record = catalog.by_id[route.file_id]
        require(record.lang == "eng" and record.mode == "base" and record.rel_path == rel
                and record.allowed_modes == ("base",) and record.encoding == "bitmap-stock"
                and record.container == "0007.p" and record.original_entry == key,
                f"Incorrect EN base record: {key}")
        raw = payload(rel)
        require(raw == en[leaf], f"EN base repair mismatch: {rel}")
        require(b"\xee\xfb" not in raw and b"\xee\xfc" not in raw, f"Unmapped CP932 quote in {rel}")
        rows = list(story.scan(leaf, raw))
        non_comment = [ln for ln in raw.splitlines()
                       if ln.strip() and ln.strip() != b"END" and not ln.lstrip().startswith(b"//")]
        require(len(non_comment) == len(rows) and rows,
                f"Malformed EN WIN table {rel}: {len(non_comment)} lines vs {len(rows)} rows")
        jp_rows = list(story.scan(leaf, jp[leaf]))
        require(len(rows) == len(jp_rows), f"EN WIN row count mismatch in {rel}")
        if leaf == "f_ciel_win.txt":
            require(len(rows) == 18 and all(len(r.voice.split()) == 3 for r in rows)
                    and raw.count(b"\xfa\x56") == 16, f"Malformed f_ciel_win.txt: {len(rows)}")
        for row in rows:
            win_font.check_stock_bytes(row.key, raw[row.begin:row.end])
        win_digests[rel] = sha256(raw).hexdigest()
    win_pin = ARCHIVED_WIN_SET_SHA256 if archived else EN_BASE_WIN_SET_SHA256
    require(sha256(canonical(win_digests)).hexdigest() == win_pin,
            "EN base WIN 2-table canonical digest mismatch")


def validate_arcade_table(mode, name, raw, templates, has_script):
    """Check all groups against donor opponents and stage slots, including aliases."""
    from arcade_stages import battle_stage
    stem = name.removesuffix("_table.txt")
    count = 6 if (mode, stem) == ("mbac", "common") else 4
    scripted = {5, 10} if mode == "mbac" else {4, 8, 9, 10}
    if stem == "common":
        scripted = set()
    if mode == "mbac":
        donor = stem.replace("nechaosex", "xnechaos").upper() + "_TABLE.TXT"
    else:
        donor = ("arc" if stem == "common" else stem).replace("_and_", "&").upper() + "_TABLE.EX3"
    require(donor in templates[mode], f"Missing donor for {mode}/{name}")
    rows = re.findall(r"(?m)^[ \t]*(\d+),\s*(\d+),", templates[mode][donor])
    require(len(rows) == count * 10, f"Donor route count: {mode}/{name}")
    lines = [s.strip() for s in raw.splitlines() if s.strip()]
    require(len(lines) == count * 11 + 2 and lines[0] == str(count).encode() and lines[-1] == b"ED",
            f"Expected {count} route groups and ED: {mode}/{name}")
    for group in range(count):
        start = 1 + group * 11
        label = f"{mode}/{name} group {group + 1}"
        require(lines[start] == b"10", f"{label}: expected 10 stages")
        for stage in range(1, 11):
            line = lines[start + stage]
            require(re.fullmatch(rb"\d+, *\d+, *0, *0, *(?:-1|0), *0", line),
                    f"{label} stage {stage}: invalid columns {line!r}")
            actor, bg = map(int, rows[group * 10 + stage - 1])
            expected = (19 if mode == "react" and actor == 24 else actor,
                        battle_stage(mode, actor, bg), 0, 0, 0 if stage in scripted else -1, 0)
            require(tuple(map(int, line.split(b","))) == expected,
                    f"{label} stage {stage}: expected {expected}, got {line!r}")
            if stage in scripted:
                script = f"{stem}{stage:02}.txt"
                require(has_script(script), f"{label}: missing {script}")


def validate_arcades(catalog, payload):
    templates = read(ROOT / "source/data/legacy_templates.json")
    for mode, count in (("mbac", 26), ("react", 19)):
        tables = [p for p in catalog.by_id if p.startswith(f"common/{mode}/routes/")]
        require(len(tables) == count, f"{mode} route inventory")
        for path in tables:
            name = path.rsplit("/", 1)[1]
            require(name.endswith("_table.txt"), path)
            for alias in (mode, "jpn", "eng"):
                key = f"story/battle/{alias}/{name}"
                route = catalog.routes[mode]["common"].get(key)
                require(route and route.rel_path == path, key)
            validate_arcade_table(mode, name, payload(path), templates,
                                  lambda script: all(f"{lang}/{mode}/scripts/{script}" in catalog.by_id
                                                     for lang in LOCALES))


def validate_chapter(raw, lang, number):
    chapter = json.loads(raw)
    label = f"{lang}/heroine12/chapters/{number:02}.json"
    fields = {"script": list, "speech_breaks": list, "text_cues": list,
              "mkf": dict, "imagelist": dict, "soundlist": dict}
    require(isinstance(chapter, dict) and type(chapter.get("chapter_id")) is int
            and chapter["chapter_id"] == number
            and all(isinstance(chapter.get(k), t) and chapter[k] for k, t in fields.items()), label)
    require(all(isinstance(op, dict) and isinstance(op.get("name"), str) and op["name"].strip()
                and isinstance(op.get("vars"), dict) for op in chapter["script"]), label)


def validate(catalog, payload, game=GAME, *, archived=False, packs=None):
    """Master invariants shared by the staged, installed and ZIP readback paths."""
    packs = {} if packs is None else packs
    check_stock(catalog)
    records = catalog.by_id
    reached = set()
    for mode in MODES:
        for layer in LAYERS:
            for key, route in catalog.routes[mode][layer].items():
                require(route.action == "override" and not key.startswith(("extra/", "packs/", "loose/")), key)
                for lang in LOCALES if layer == "common" else (layer,):
                    require(resolve(catalog, mode, lang, key) == route, f"Shadowed: {mode}/{lang}/{key}")
                reached.add(route.file_id)
    require(reached == records.keys(), "Unreachable manifest record")
    forbidden_parts = {"extra", "packs", "loose", "saves", "logs", "review", "backup", "tmp", "source"}
    retired_ui = ("common/mbac/ui_mbac/win_chara_", "common/react/ui_react/win_chara_",
                  "common/mbac/ui_mbac/ed_staff", "common/react/ui_react/ed_staff",
                  "common/mbac/ui_mbac/staffroll", "common/react/ui_react/staffroll")
    bucket_counts = Counter()
    script_files = defaultdict(list)
    mbac_plates = defaultdict(list)
    for r in catalog.files:
        rel = r.rel_path
        require(r.id == rel and not set(rel.split("/")) & forbidden_parts, r.id)
        require(not rel.endswith((".p", ".obj", ".exe", ".dll", ".log", ".bak", ".tmp", ".py")), r.id)
        require(not rel.startswith(retired_ui), f"Retired legacy UI file leaked: {rel}")
        if r.encoding == "bitmap-zh":
            require(r.lang == "zh" and r.font_set_id == FONT_SET, r.id)
        bucket_counts[(r.lang, r.mode)] += 1
        if r.lang in LOCALES:
            if r.mode == "vs":
                script_files[(r.lang, "vs")].append(rel)
            elif r.mode in ("mbac", "react", "boss_rush") and rel.startswith(f"{r.lang}/{r.mode}/scripts/"):
                script_files[(r.lang, r.mode)].append(rel)
            elif r.mode == "mbac" and rel.startswith(f"{r.lang}/mbac/art/"):
                mbac_plates[r.lang].append(rel)
    keys = []
    for lang in LOCALES:
        info = resolve(catalog, "base", lang, f"information/{slot(lang)}/gamemenuinfo.ini")
        require(info.action == "override" and records[info.file_id].lang == lang,
                f"Wrong gamemenuinfo.ini locale: {lang}")
        keys.append(info_keys(payload(info.rel_path), lang))
        for alias in system_keys(lang):
            opts = resolve(catalog, "base", lang, alias)
            require(opts.rel_path == f"{lang}/base/information/system_info.ini" and
                    b"SELECT_LANGUAGE" in payload(opts.rel_path), alias)
        for name in FONTS:
            f = resolve(catalog, "base", lang, name)
            if lang == "zh":
                require(f.rel_path == "zh/base/" + name and records[f.file_id].encoding == "bitmap-zh", name)
            else:
                require(f.action == "stock", f"Font leak: {lang}")
        if lang == "zh":
            font_hashes = {}
            for name in FONTS:
                fnt_raw = payload("zh/base/" + name)
                require(valid_bitmap_fnt(fnt_raw), f"Invalid ZH bitmap font: {name}")
                font_hashes[name] = sha256(fnt_raw).hexdigest()
            require(sha256(canonical(font_hashes)).hexdigest()[:20] == FONT_SET, "ZH FONT_SET mismatch")
            fx = resolve(catalog, "base", "zh", "grp/fontex00.dds")
            require(fx.action == "override" and fx.rel_path == "zh/base/grp/fontex00.dds"
                    and records[fx.file_id].lang == "zh" and valid_font_dds(payload(fx.rel_path)),
                    "Missing or invalid ZH FontEx00 DDS")
        for name in LOCALES:
            route = resolve(catalog, "base", lang, f"grp/menu_atlas_{name}.dds")
            require(route.rel_path == (f"{lang}/base/menu_atlas_0.dds" if name == lang else ""), "Atlas leak")
        for mode, expected in (("vs", 42), ("mbac", 128), ("react", 131), ("boss_rush", 56)):
            files = script_files[(lang, mode)]
            require(len(files) == expected, f"Incomplete {lang}/{mode}")
            for p in files:
                require(resolve(catalog, mode, lang, f"story/battle/{slot(lang)}/{Path(p).name}").rel_path == p, p)
            if mode == "vs":
                rows = sum(len(re.findall(rb"(?m)^[ \t]*\d+[ \t]+\d+[ \t]+\d+[ \t]+", payload(p))) for p in files)
                require(rows == 1474, f"VS rows: {rows} ({lang})")
        for mode, count in (("vn", 56), ("drama", 37), ("heroine12", 152)):
            require(bucket_counts[(lang, mode)] == count, f"{lang}/{mode}")
        plates = mbac_plates[lang]
        require(len(plates) == (56 if lang == "jpn" else 32), f"Plate set: {lang}")
        for p in plates:
            key = art_key(lang, p.split("/art/")[1])
            require(resolve(catalog, "mbac", lang, key).rel_path == p, key)
        for key in ("vn/story.json", "vn/credits/staff.png", "heroine12/manifest.json", "drama/library.json",
                    *(f"heroine12/chapters/{i:02}.json" for i in range(1, 14))):
            require(f"{lang}/{key}" in records, key)
        for i in range(1, 14):
            validate_chapter(payload(f"{lang}/heroine12/chapters/{i:02}.json"), lang, i)
        for album, count in (("pyramid", 10), ("ladies", 9), ("radio", 2)):
            for i in range(1, count + 1):
                stem = f"drama/chapters/{album}/{i:02}"
                require(all(k in records for k in (f"{lang}/{stem}.json", f"common/{stem}.json",
                        f"common/{stem}.ogg")) and (album != "radio" or f"common/{stem}.mp4" in records), stem)
    require(keys[0] == keys[1] == keys[2], "Inconsistent menu keys")
    for mode, count in (("vn", 288), ("drama", 130), ("heroine12", 480)):
        require(bucket_counts[("common", mode)] == count, mode)
    stock_info = open_pac(game / "0004.p", packs)
    require(payload("eng/base/information/system_info.ini") == stock_info.read("information/eng/optioninfo.ini"),
            "eng/base/information/system_info.ini must match stock Steam optioninfo.ini")
    for ini_name in ("pauseinfo.ini", "training.ini", "steamnetworkinfo.ini",
                     "netvsselectword.ini", "netvskillinfoword.ini"):
        require(f"eng/base/information/{ini_name}" not in records
                and resolve(catalog, "base", "eng", f"information/eng/{ini_name}").action == "stock",
                f"Unexpected EN base INI override: {ini_name}")
    eng_moves = [rel for rel in records if rel.startswith("eng/base/grp/command/com_txt/")]
    require(not eng_moves, f"Unexpected EN base move overrides: {len(eng_moves)} files")
    validate_arcades(catalog, payload)
    validate_eng_scripts(catalog, payload, game, archived=archived, packs=packs)
    for name, digest in SAKURA.items():
        require(records[f"eng/heroine12/image/{name}.jpg"].sha256 == digest, name)
    for mode in ("mbac", "react"):
        for key in catalog.routes[mode]["common"]:
            if key in ("grp/win_aa/win_chara/win_chara_2600.png", "grp/win_aa/win_chara/win_chara_2700.png"):
                continue  # MBAC-exclusive non-stock bosses (no stock MBAACC win portrait exists)
            require(not key.startswith(("grp/win_aa/win_chara/", "grp/ending/ed_staff", "grp/ending/staffroll")),
                    f"Legacy win portrait or ED leaked into {mode}: {key}")
    require(records["eng/boss_rush/grp/nextstage_aa/c_name/map_cn16.dds"].sha256 ==
            "d1ac8105f19a3f3c4664cf3e3fb12ab676c186bae6930ba042acee6b83b31b2a", "G AKIHA")
    # Verify trilingual Black G666 PAni separation (no shared Chinese leak in common/mbac/).
    require("common/mbac/data/g_chaos.pat" not in records, "Shared g_chaos.pat leak")
    expected_g_chaos = {
        "jpn": "60e04d05da1ad65083975b7632563f33cc22881327e538701ac5e71e4517f795",
        "eng": "5f6b288f25876d02a0a5ce85653983c60869a8986d117d48f44484b11aaa5023",
        "zh": "073d52a392281af19ac1fcc49613a76bd7c373712d7a95f8633fed53cb2fe77b",
    }
    for lang, digest_expected in expected_g_chaos.items():
        route = resolve(catalog, "mbac", lang, "data/g_chaos.pat")
        rel = f"{lang}/mbac/data/g_chaos.pat"
        require(route.action == "override" and route.rel_path == rel
                and records[rel].sha256 == digest_expected, ("g_chaos.pat route/hash", lang))
    # Verify opening ending black backdrop resolves in BOTH Re-ACT and MBAC (XH 9800 1).
    for mode in ("mbac", "react"):
        for lang in LOCALES:
            for leaf in ("ed_chabg98_00.dds", "ed_chabg98a_00.dds"):
                require(resolve(catalog, mode, lang, f"grp/ending/ed_bg/{leaf}").action == "override",
                        f"Missing {leaf} in {mode}/{lang}")
    # Verify all 77 stage slots resolve stage-select and NextStage plates across all 5 modes & 3 locales.
    stock_gfx = open_pac(game / "0003.p", packs)
    stage_slots = (*range(60), *range(68, 85))
    for mode in STAGES:
        for lang in LOCALES:
            for s in stage_slots:
                for key in (f"grp/bgselect/stsel_en/chr_stsel_en{s:02}.dds",
                            f"grp/bgselect/stsel_view/chr_stsel_view{s:02}.dds"):
                    r = resolve(catalog, mode, lang, key)
                    require(r.action == "override" or key in stock_gfx.entries,
                            f"Missing {key} in {mode}/{lang}")
                if lang != "eng":
                    jp_key = f"grp/bgselect/stsel_jp/chr_stsel_jp{s:02}.dds"
                    r = resolve(catalog, mode, lang, jp_key)
                    require(r.action == "override" or jp_key in stock_gfx.entries,
                            f"Missing {jp_key} in {mode}/{lang}")
                if s != 0:
                    for key in (f"grp/nextstage_aa/bg_name/map_bg00{s:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg01{s:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg02{s:02}.png",
                                f"grp/nextstage_aa/info_bg/map_infobg{s:02}.dds"):
                        r = resolve(catalog, mode, lang, key)
                        require(r.action == "override" or key in stock_gfx.entries,
                                f"Missing {key} in {mode}/{lang}")


def verify_master(root, game):
    from build_react_ending_subtitles import encoding_session
    result = verify_release(root, game)
    folder = root / "releases" / result.rev
    manifests = {WORK / name / (name + "_manifest.json"): pin for name, pin in STAGE_PINS.items()}
    available = all(p.is_file() and file_hash(p) == pin for p, pin in manifests.items())
    packs = {}
    with encoding_session():
        validate(result, lambda rel: (folder / rel).read_bytes(), game, archived=not available, packs=packs)
        if available:
            expected = Assembler(game, retain_payloads=False, packs=packs,
                                 verified_stock=result.stock_hashes).assemble()
            result.require_same_content(expected)
        else:
            # A developer may have started editing the next release in .build/work.
            # Only the exact previously approved catalog is eligible for this path.
            proof = dict(stages=STAGE_PINS, manifest=sha256(canonical(result.to_dict())).hexdigest())
            require(sha256(canonical(proof)).hexdigest() == STANDALONE_SHA256,
                    "Unapproved standalone master or unavailable pinned stage manifests")
    return result


def summary(catalog, root):
    counts = defaultdict(lambda: [0, 0])
    total_bytes = 0
    for r in catalog.files:
        bucket = counts[(r.mode, r.lang)]
        bucket[0] += 1
        bucket[1] += r.bytes
        total_bytes += r.bytes
    groups = {}
    for mode in MODES:
        groups[mode] = {}
        for layer in ("common", *LOCALES):
            file_count, byte_count = counts[(mode, layer)]
            groups[mode][layer] = dict(files=file_count, bytes=byte_count,
                                       routes=len(catalog.routes[mode][layer]))
    return dict(rev=catalog.rev, manifest_sha256=file_hash(root / "releases" / catalog.rev / "manifest.json"),
                files=len(catalog.files), bytes=total_bytes, layers=groups,
                routes=sum(x["routes"] for g in groups.values() for x in g.values()),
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
    parser.add_argument("--v2", action="store_true", help="Compatibility flag. v2 is the default.")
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
    from build_react_ending_subtitles import encoding_session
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
        with encoding_session():
            assembler = Assembler(game)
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
