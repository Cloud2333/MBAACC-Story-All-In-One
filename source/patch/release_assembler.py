"""Assemble, publish and independently replay a pinned release."""
from __future__ import annotations

from collections import defaultdict
from io import BytesIO
import json
from pathlib import Path
import re
import shutil
import stat
import sys

from arcade_stages import VARIANT_BGM_ALIASES, VARIANT_STAGES
from asset_io import relative_files, require_file_set, sha256_bytes
from catalog import (
    LAYERS, MODES, ActivePointer, Catalog, FileRecord, RouteEntry, _parse, _plain,
    canonical, file_hash, normalize_path, publish_validated_catalog, require, verify_release,
    verify_release_tree, verify_revision,
)
from encoding_session import encoding_session
from filepac import PackPool
from release_inputs import (
    ARCADES, BASELINE, BASELINE_REV, CSS_MODES, FIGHTS, FONT_SETS, GAKIHA_MODES,
    GAKIHA_SHARED_KEYS, GAME, GENERATED, INPUTS, NEW_LANGS, NON_RUNTIME, ROOT, SPECIAL_OPENINGS,
    STAGES, STAGE_PINS, STANDALONE_SHA256, SURVIVAL00_SHA256, WORK, art_key, checked,
    css_bgm_table, localized_ini_files, localized_move_lists, read, script_encoding,
    signed_stage_titles, slot, stage_manifest, stock_win_scripts, system_keys, ui_encoding,
)
from release_validation import check_stock, validate
from prepare_css_bgm import make_css_bgms

_REV_RE = re.compile(r"[0-9a-f]{20}", re.ASCII)
_SE_CUE_RE = re.compile(rb"(?im)^SE[ \t]+(mbac_\S+)")
_WIN_CUE_RE = re.compile(rb"(?im)^ *\d+ +\d+ +\d+\s+(mbac_\S+)")
_BASE_STORY_RE = re.compile(r"story/battle/[^/]+\.txt")
_EXCLUDED_FONT_UI_CATEGORIES = frozenset(("atlas", "placements", "encoding", "review", "select_names_alt"))
_SCHEMA2_STAGES = frozenset(("eboss_v2", "prebattle_v2", "system_voices_v2", "seasonal_menu_v2"))
_GAKIHA_SHARED_KEYS = frozenset(GAKIHA_SHARED_KEYS)
_RETIRED_UI_NAMES = ("win_chara_", "ed_staff", "staffroll")


# --- Revision Pruning ---


def prune_old_revs(stage_root: Path, active_rev: str, game: Path = GAME) -> list[str]:
    """Remove superseded 20-hex revision directories in stage_root/releases, preserving active_rev."""
    raw_root = Path(stage_root)
    require(stat.S_ISDIR(_plain(raw_root).st_mode), f"stage root is not a directory: {raw_root}")
    root = raw_root.resolve()
    require(not root.is_relative_to(Path(game).resolve()), "Refusing to prune inside Steam")
    pointer = root / "active.json"
    require(stat.S_ISREG(_plain(pointer).st_mode), f"active pointer is not a regular file: {pointer}")
    active_bytes = pointer.read_bytes()
    active = ActivePointer.from_dict(_parse(active_bytes))
    require(active.rev == active_rev, "Active revision mismatch before pruning")
    releases = root / "releases"
    require(stat.S_ISDIR(_plain(releases).st_mode), f"releases path is not a directory: {releases}")
    removed = []
    for child in sorted(releases.iterdir()):
        if child.name == active_rev or not _REV_RE.fullmatch(child.name):
            continue
        try:
            verify_revision(child)
        except (OSError, ValueError, RecursionError) as exc:
            print(f"Skipping unverified release {child}: {exc}", file=sys.stderr)
            continue
        require(pointer.read_bytes() == active_bytes, "Active revision changed during pruning")
        shutil.rmtree(child)
        removed.append(child.name)
    return removed


# --- Release Assembler ---


class Assembler:
    def __init__(self, game, *, retain_payloads=True, packs=None, verified_stock=None):
        self.retain_payloads = retain_payloads
        self.game = Path(game).resolve()
        self._packs = PackPool.coerce(packs)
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
        return self._packs.open(path)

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
            font_set_id=FONT_SETS.get(encoding, ""),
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
        zh_option_key = system_keys("zh")[0]
        superseded_keys = frozenset((
            "information/jpn/gamemenuinfo.ini",
            zh_option_key,
            "grp/nextstage_aa/bg_name/map_bg0055.dds",
            "grp/nextstage_aa/bg_name/map_bg0058.dds",
        ))
        for key, route in base.routes["base"]["zh"].items():
            f = base.by_id[route.file_id]
            rel = "zh/base/information/system_info.ini" if key == zh_option_key else "zh/base/" + key.replace("/jpn/", "/")
            self.p0[key] = dict(sha256=f.sha256, rel_path=rel, decision="preserved")
            self.origins[key] = dict(container=f.container, entry=f.original_entry)
            # Recompiled, consolidated help and updated extra stage titles take precedence.
            if key in superseded_keys:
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
            self.add(rel, data, [key], consumers=scopes, encoding=f.encoding, **self.origins[key])
        survival00 = checked(ROOT / "source/content/common/base/survival00.dds", SURVIVAL00_SHA256)
        self.add("common/base/grp/win_aa/survival00.dds", survival00,
                 ["grp/win_aa/survival00.dds"], consumers=("base",))
        # Authentic PS2 Actress Again blue CSS background assets, strictly isolated to AA Boss Rush.
        boss_css_dir = ROOT / "source/content/common/boss_rush/grp/c_sel_aa"
        boss_css_pins = {
            "csel_bg00.png": "0c58907c6948a1fd77dca406eae14a1013226abe7fdaf7537c7d89c3d82d3cc2",
            "csel_bg01.png": "2ffee164e9bffc3d6d32026f39383e1a1acecd4c8375d7008d1c655779027104",
            "csel_chain00.png": "e6bfb1b9e159a470fab9b508fb251965fec555da153ccc1fdc1f5aae161af69f",
            "csel_chain01.png": "739674acca1e40332258ed6b31fad8101df5d62642abe962b0fd6b2d1cec418c",
            "csel_disk00.png": "786d6c5cebc25d7844e670b7aac4f33985cd6bccdaf91478e82ac0e5a600a42d",
            "csel_disk01.png": "7f58a3f37235430045692057b6635b49939b50fb35109cec141839b24329cbd1",
            "csel_ef00.png": "28d1a9ee006339e12a985513221bf2023a633f9f706caf80415f8beb6c2cb57c",
            "csel_eg00.png": "7eed87b20d137563e8fa715d5e8e8559097db8c3d02fe280c54ed81e4ce246b7",
        }
        for leaf, expected in sorted(boss_css_pins.items()):
            raw = checked(boss_css_dir / leaf, expected)
            self.add(f"common/boss_rush/grp/c_sel_aa/{leaf}", raw,
                     [f"grp/c_sel_aa/{leaf}"], consumers=("boss_rush",), encoding="binary")

    def localized_base(self):
        from trilang_legacy_arcades import BitmapText, localized_art

        path = stage_manifest("base_fonts_ui")
        manifest = json.loads(checked(path, STAGE_PINS["base_fonts_ui"]))
        files = manifest["files"]
        require(len(files) == 262 * len(NEW_LANGS), "Core font and UI inventory")
        excluded = []
        for key, meta in files.items():
            data = checked(path.parent / key, meta["sha256"])
            require(len(data) == meta["bytes"], key)
            # base_ui owns the final atlas. Keep the stock Roman companion
            # under the primary CSS name, as specified by the art manifest.
            if meta["category"] in _EXCLUDED_FONT_UI_CATEGORIES:
                excluded.append(key)
                continue
            lang, mode, host = key.split("/", 2)
            require(lang in NEW_LANGS and mode == "base", key)
            if lang == "kor" and host in ("grp/nextstage_aa/bg_name/map_bg0055.dds",
                                            "grp/nextstage_aa/bg_name/map_bg0058.dds"):
                # The signed MBAC stage plates already own these two routes.
                require(host in self.routes["base"][lang], key)
                excluded.append(key)
                continue
            scopes = (ARCADES if host.startswith("story/st_name/") else
                      STAGES if host.startswith(("grp/bgselect/", "grp/nextstage_aa/")) else
                      FIGHTS if host.startswith("grp/command/") else MODES)
            rel = key.replace(f"/{slot(lang)}/", "/")
            encoding = script_encoding(lang) if host.endswith(".fnt") else "binary"
            self.add(rel, data, [host], consumers=scopes, encoding=encoding)
        self.receipts["base_fonts_ui"] = dict(manifest_sha256=STAGE_PINS["base_fonts_ui"],
                                              verified=len(files), excluded=sorted(excluded),
                                              runtime=len(files)-len(excluded))

        info, graphics = self._pac(self.game / "0004.p"), self._pac(self.game / "0003.p")
        for lang in NEW_LANGS:
            def source(name):
                key = f"source/content/{lang}/base/{name}.json"
                return json.loads(checked(ROOT / key, manifest["inputs"][key]))

            for keys, raw, pack in localized_ini_files(info, graphics, lang, source("menu")):
                local = keys[-1].replace(f"/{slot(lang)}/", "/")
                self.add(f"{lang}/base/{local}", raw, keys, consumers=MODES, encoding=ui_encoding(lang),
                         container=pack, entry=keys[0])
            codec = BitmapText(lang, {})
            for host, raw in localized_move_lists(graphics, codec, source("moves")["com_moves"]):
                local = host.replace(f"/{slot(lang)}/", "/")
                self.add(f"{lang}/base/{local}", raw, [host], consumers=FIGHTS,
                         encoding=script_encoding(lang), container="0003.p", entry=host)

        # Group counts are per locale. Private and arcade assets have their own manifests.
        name = "apm_vs_eboss_legacy"
        cards = json.loads(checked(stage_manifest(name), STAGE_PINS[name]))
        groups = {"apm_com": 186, "vs_command": 95}
        for row, data in localized_art({}, groups):
            lang, _, host = row["rel_path"].split("/", 2)
            require(row["route_keys"] == [host] and f"/{slot(lang)}/" in host, host)
            self.add(row["rel_path"].replace(f"/{slot(lang)}/", "/"), data, [host], consumers=FIGHTS)
        excluded_cards = []
        for row in cards["files"]:
            if row["group"] not in groups:
                key = row["rel_path"]
                require(self.payloads[key][0].sha256 == row["sha256"], f"Unmatched private/arcade art: {key}")
                excluded_cards.append(key)
        self.receipts[name] = dict(manifest_sha256=STAGE_PINS[name], verified=len(cards["files"]),
                                   excluded=sorted(excluded_cards),
                                   runtime=len(cards["files"]) - len(excluded_cards))

    def stages(self):
        titles = signed_stage_titles()
        for name, (count, modes) in INPUTS.items():
            path = stage_manifest(name)
            pin = STAGE_PINS[name]
            manifest = json.loads(checked(path, pin))
            is_schema2 = name in _SCHEMA2_STAGES
            if name == "base_ui":
                self.ui = manifest
                files = {f"{lang}/base/{k}": v for lang, spec in manifest["locales"].items()
                         for k, v in spec["files"].items()}
            elif is_schema2:
                require(manifest["schema"] == 2 and manifest["asset_count"] == len(manifest["files"]) == count,
                        f"Invalid {name} inventory")
                files = {row["rel_path"]: row for row in manifest["files"]}
                require(len(files) == count, f"Duplicate rel_path in {name}")
            else:
                files = manifest["files"]
            require(len(files) == count, f"{name} input count")
            if name == "legacy_arcades_v2":
                shared = {key.removeprefix("common/base/") for key in files if key.startswith("common/base/")}
                require(shared == titles, f"Signed stage title inventory: {sorted(shared ^ titles)}")
            require_file_set(
                path.parent, {k for k in files if k.partition("/")[0] in LAYERS},
                f"Untracked/missing stage files: {name}", *LAYERS,
            )
            excluded = []
            for key, meta in files.items():
                expected = meta if isinstance(meta, str) else meta["sha256"]
                data = checked(path.parent / key, expected)
                if key in NON_RUNTIME or (name == "base_ui" and key.endswith((".json", ".png"))):
                    excluded.append(key)
                    continue
                rel = normalize_path(key)
                lang, mode, local = rel.split("/", 2)
                require(mode in modes, rel)
                if is_schema2:
                    require(len(data) == meta["bytes"], f"Wrong asset size: {rel}")
                    if name == "prebattle_v2":
                        require(key == rel and rel.startswith("common/base/prebattle/")
                                and meta["route_keys"] == [local] and meta["allowed_modes"] == list(CSS_MODES),
                                f"Invalid private prebattle route or scope: {rel}")
                        # Disallowed inheritance alone would fall through to stock. Make these misses terminal.
                        for scope in MODES:
                            if scope not in meta["allowed_modes"]:
                                table = self.routes[scope][lang]
                                require(local not in table, f"Route collision: {scope}/{lang}/{local}")
                                table[local] = RouteEntry("absent")
                    # G666 is a repaired MBAC conversion, absent from Steam's battle pack.
                    origin = {}
                    if local.startswith("tag/data/") and local != "tag/data/g_chaos.ha6":
                        origin = dict(container="0002.p", entry=local.removeprefix("tag/"))
                    self.add(rel, data, meta["route_keys"], consumers=meta["allowed_modes"],
                             encoding=meta["encoding"], **origin)
                elif name == "special_mode_v2" and mode == "base":
                    require(rel == key and rel in SPECIAL_OPENINGS and len(data) == meta["size"], rel)
                    self.add(rel, data, [local], consumers=("base",))
                elif mode == "special":
                    require(rel == key and lang == "common" and len(data) == meta["size"]
                            and (rel == "common/special/win_quotes_catalog.json") == (name == "win_quotes_v2"), rel)
                    self.add(rel, data, ["special/" + local], encoding="utf8" if rel.endswith(".json") else "binary")
                elif name == "base_ui":
                    if local.endswith(".dds"):
                        require(local == f"menu_atlas_{lang}.dds", rel)
                        self.add(f"{lang}/base/menu_atlas_0.dds", data, [f"grp/{local}"])
                    else:
                        if local == "information/optioninfo.ini":
                            # OptionInfo is the native key. Both names resolve to one signed payload.
                            keys = system_keys(lang)
                            rel = f"{lang}/base/information/system_info.ini"
                        else:
                            require(local == "information/gamemenuinfo.ini", rel)
                            keys = [f"information/{slot(lang)}/gamemenuinfo.ini"]
                        self.add(rel, data, keys, consumers=MODES, encoding=ui_encoding(lang),
                                 container="0004.p", entry=keys[0])
                elif mode == "base" and lang == "common":
                    require(name == "legacy_arcades_v2" and local in titles, rel)
                    self.add(rel, data, [local], consumers=STAGES)
                elif mode == "base":
                    require(lang in NEW_LANGS and _BASE_STORY_RE.fullmatch(local), rel)
                    host = f"story/battle/{slot(lang)}/{Path(local).name}"
                    self.add(rel, data, [host], encoding=script_encoding(lang), container="0007.p", entry=host)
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
                    if lang in ("jpn", "eng") and logical.startswith("grp/nextstage_aa/bg_name/map_bg00"):
                        # Identical upper plates in both native slots. Russian supplies the
                        # lower 01 bank and needs the same 512x32 companion on extended stages.
                        if lang == "eng":
                            require(meta == files["jpn/" + rel[4:]], f"Different shared plate: {key}")
                            excluded.append(key)
                        else:
                            self.add("common/base/" + host, data, [host], consumers=STAGES)
                        continue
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
                    shared_boss_ko = lang == "common" and local.startswith("grp/roundcall_aa/ko/ko_name/ko_name")
                    shared_gakiha = lang == "common" and local in _GAKIHA_SHARED_KEYS
                    if shared_boss_ko:
                        # MBAA.exe 0x00500010 preloads ko_name00..99 ONCE at startup (mode == "base").
                        # Publish all 7 Boss Rush/G-Akiha ko_name BMPs across all fight modes so startup
                        # preload populates 0x007B4EA0[id] cleanly (avoiding solid white Winner bars).
                        self.add(rel, data, [(m, host) for m in FIGHTS], consumers=FIGHTS, encoding="binary")
                    elif shared_gakiha:
                        # G-Akiha (cid=16) appears in both VN Story and Boss Rush; match win_chara_1600 scoping.
                        self.add(rel, data, [(m, host) for m in GAKIHA_MODES], consumers=GAKIHA_MODES,
                                 encoding="binary")
                    else:
                        self.add(rel, data, [host], encoding="cp932" if local.endswith(".txt") else "binary")
            self.receipts[name] = dict(manifest_sha256=pin, verified=count, excluded=sorted(excluded),
                                       runtime=count-len(excluded))
            if name == "legacy_arcades_v2":
                self.stock_repairs(manifest)
        self.localized_base()

    def script(self, lang, mode, rel, data):
        leaf = rel.rsplit("/", 1)[1]
        native = ("jpn", "eng") if lang == "common" else (slot(lang),)
        keys = [f"story/battle/{s}/{leaf}" for s in (mode, *native)]
        if lang == "common":
            encoding = "ascii-control" if data.isascii() else "cp932"
        else:
            encoding = script_encoding(lang)
            for cue in _SE_CUE_RE.findall(data):
                self.voice_users["se/story_se/" + cue.decode().lower() + ".ogg"].add(mode)
            if leaf.endswith("_win.txt"):
                for cue in _WIN_CUE_RE.findall(data):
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
        jp, en = stock_win_scripts(pack, needed)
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
        disk = relative_files(ROOT, "extra")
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
        titles = signed_stage_titles()
        from PIL import Image
        for old, row in sorted(rows.items()):
            data = checked(ROOT / old, row["sha256"])
            key = normalize_path(old[6:])
            decision = "retain"
            if "/vs_command/" in key:
                with Image.open(BytesIO(data)) as image:
                    require(sha256_bytes(image.convert("RGBA").tobytes()) == blank["decoded_rgba_sha256"], old)
                targets, decision = [self.blank], "transparent-mask"
            elif key in titles:
                # The v1 source above still has to match the frozen ledger.
                # The signed legacy stage already owns the single runtime route.
                titles.remove(key)
                targets, decision = ["common/base/" + key], "signed-stage"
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
                    _RETIRED_UI_NAMES):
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
        require(not titles, f"Unaccounted stage title donors: {sorted(titles)}")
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
            require(not name.startswith(_RETIRED_UI_NAMES), f"Retired legacy UI: {key}")
        elif key.startswith("se/"):
            mode = row["mode"]
            aliases.extend((m, key) for m in self.voice_users[key])
        elif key.startswith(("bgm/mbac_", "bgm/react_", "bgm/bgm_mbac.", "bgm/bgm_react.")):
            mode = row["mode"]
            if "_special/" in key:
                local = "bgm/" + key.rsplit("/", 1)[1]
        elif key == "bgm/bgm.txt":
            # Keep the existing shared table visible to all of its stage consumers.
            data = css_bgm_table(data)
            consumers = STAGES
        elif key.startswith(("data/", "story/st_face/")):
            mode = "mbac"
            if key == "data/g_chaos.ha6":
                # Repair the Hantei4->Hantei6 converter bug on PAT 109 F1 (EFTP=11 EFNO=110) where
                # (128, 224) was erroneously subtracted from the random spread (90, 120) -> (-38, -104),
                # collapsing all 10 Black G666 KO fire bursts onto one pixel.
                from tag_ha6 import _BAD_SPREAD, fixed_g_chaos
                require(data.count(_BAD_SPREAD) == 1,
                        "Expected exact PAT 109 EFTP=11 spread signature in g_chaos.ha6")
                data = fixed_g_chaos(data)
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
            consumers = GAKIHA_MODES
        elif key.startswith("grp/"):
            mode = "mbac"
        elif key == "charaselect.txt":
            consumers = FIGHTS
        else:
            require(key.startswith("movie/") and key.endswith(".mpg"), f"Unclassified v1 file: {key}")
        return self.add(f"{lang}/{mode}/{local}", data, [local, *aliases], consumers=consumers,
                        encoding=row["encoding"], **origin)

    def apply_art_overrides(self):
        """Apply optional user-authored localized art overrides from source/content/art_overrides."""
        override_root = ROOT / "source/content/art_overrides"
        if not override_root.is_dir():
            return
        for path in sorted(override_root.rglob("*")):
            if not path.is_file():
                continue
            rel_parts = path.relative_to(override_root).parts
            if any(part.startswith(".") for part in rel_parts):
                continue
            rel = normalize_path("/".join(rel_parts))
            if rel not in self.payloads:
                continue
            old_rec, _ = self.payloads[rel]
            data = path.read_bytes()
            new_rec = FileRecord.from_bytes(
                data, id=old_rec.id, rel_path=old_rec.rel_path, mode=old_rec.mode, lang=old_rec.lang,
                encoding=old_rec.encoding, font_set_id=old_rec.font_set_id,
                container=old_rec.container, original_entry=old_rec.original_entry,
                allowed_modes=old_rec.allowed_modes)
            new_rec.validate()
            self.payloads[rel] = new_rec, data if self.retain_payloads else None

    def assemble(self, *, fallback_release_dir=None):
        """Replay all pinned inputs without publishing or writing a receipt."""
        self.baseline()
        self.stages()
        self.extras()
        stock_bgm = self._pac(self.game / "0001.p")
        for rel, key, data in make_css_bgms(stock_bgm, fallback_release_dir=fallback_release_dir):
            self.add(rel, data, [key], consumers=CSS_MODES)
        self.apply_art_overrides()
        for key, evidence in self.p0.items():
            r = self.routes["base"]["zh"][key]
            require(r.rel_path == evidence["rel_path"], key)
            evidence["published_sha256"] = self.payloads[r.rel_path][0].sha256
        return Catalog.build((r for r, _ in self.payloads.values()), self.routes, self.stock)

    def build(self, output):
        output = Path(output).resolve()
        require(not output.is_relative_to(self.game), "Refusing to build in Steam")
        active = output / "active.json"
        previous = output / "releases" / ActivePointer.from_dict(read(active)).rev if active.is_file() else None
        candidate = self.assemble(fallback_release_dir=previous)
        validate(candidate, lambda path: self.payloads[path][1], self.game, packs=self._packs)
        print(f"Publishing {len(candidate.files)} files, rev={candidate.rev}", flush=True)
        result = publish_validated_catalog(output, candidate, self.payloads.values())
        self.payloads.clear()
        require(result.rev == candidate.rev, "Published revision mismatch")
        return result


# --- Standalone Master Verification ---


def verify_master(root, game):
    result = verify_release(root, game)
    folder = root / "releases" / result.rev
    manifests = {stage_manifest(name): pin for name, pin in STAGE_PINS.items()}
    available = all(p.is_file() and file_hash(p) == pin for p, pin in manifests.items())
    packs = PackPool()
    with encoding_session(packs):
        validate(result, lambda rel: (folder / rel).read_bytes(), game, archived=not available, packs=packs)
        if available:
            expected = Assembler(game, retain_payloads=False, packs=packs,
                                 verified_stock=result.stock_hashes).assemble(fallback_release_dir=folder)
            result.require_same_content(expected)
        else:
            # A developer may have started editing the next release in .build/work.
            # Only the exact previously approved catalog is eligible for this path.
            proof = dict(stages=STAGE_PINS, manifest=sha256_bytes(canonical(result.to_dict())))
            require(sha256_bytes(canonical(proof)) == STANDALONE_SHA256,
                    "Unapproved standalone master or unavailable pinned stage manifests")
    return result
