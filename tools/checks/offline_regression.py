"""Comprehensive offline regression suite for MBAACC_CN v2.0 (trilingual AACC + MBAC Ver.B + Re-ACT).

Verifies:
  1. MBAA.exe PE integrity & every hook site stock bytes in source/runtime/hook.cpp (+ runtime_*.h)
  2. dinput8.dll PE export (DirectInput8Create), v2 active.json binding & trilingual menu atlases
  3. Active v2 AACC story/WIN integrity, trilang_tables.inc binding, PE section bounds & shadow archive parity
  4. All extra DDS textures (128-byte header, pixel size, non-blank check)
  5. All UI PNGs referenced by edition_ui.h (existence, RGBA validity)
  6. BGM isolation & loop points in bgm.txt + all extra OGGs (44100 Hz stereo OggS, non-silent)
  7. All 3 authentic OP movies (MPEG-1/2 pack start code 00 00 01 BA, >20 MB)
  8. All MBAC & Re-ACT battle, ending, table, and win scripts (BP, XH, FC, CIDs, 2-byte alignment, win wrap, voice cues)
  9. Active v2 zh/base GBK INI validation, story submenu order, OGG headers & EX boss assets
 10. Variant stage slots (68-84), bglist.ini, bg00.dat SHA-256, DAT/UI/roundcall assets, and stage hook signatures
"""
import collections
from argparse import ArgumentParser
from concurrent.futures import ThreadPoolExecutor
from functools import cache
from hashlib import sha256
import os

import pefile
import json
import re
import struct
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

from check_boss_ha6 import validate
from PIL import Image

MOD = Path(__file__).resolve().parents[2]
COVERAGE = json.loads((MOD / "coverage.json").read_bytes())
sys.path.insert(0, str(MOD / "source/patch"))
import story
import legacy_stories as legacy
import ui_labels
from arcade_stages import VARIANT_BGM_ALIASES, VARIANT_STAGES  # noqa: E402
from command_textures import open_bmp  # noqa: E402
from filepac import FilePac  # noqa: E402
from asset_io import STOCK_EXE, digest, read_json, starts_with  # noqa: E402
from build_v2_release import GAME, STAGE, active_win_names, check_stock, slot, validate_arcade_table, validate_arcades
from catalog import resolve, verify_release
from textures import opening  # noqa: E402

# Share immutable inputs only for the lifetime of this offline process.
archive_index = cache(FilePac)


def load_hook_source() -> str:
    runtime_dir = MOD / "source/runtime"
    parts = [(runtime_dir / "hook.cpp").read_text("utf-8")]
    for header in sorted(runtime_dir.glob("runtime_*.h")):
        parts.append(header.read_text("utf-8"))
    return "\n".join(parts)


HOOK_SOURCE = load_hook_source()
TEMPLATES = read_json(legacy.TEMPLATES_PATH)

ERRORS: list[str] = []


def fail(cat: str, msg: str):
    ERRORS.append(f"[{cat}] {msg}")


@cache
def host_bytes():
    return (ROOT / "MBAA.exe").read_bytes()


@cache
def host_image():
    with pefile.PE(data=host_bytes(), fast_load=True) as pe:
        return pe.get_memory_mapped_image()


@cache
def hook_declarations():
    source = HOOK_SOURCE
    values = {k: int(v, 0) for k, v in re.findall(r"constexpr DWORD (\w+) = (0x[\da-fA-F]+);", source)}
    values["SHIFTJIS_CHARSET"] = 128
    tables = dict(re.findall(r"(?:const|constexpr) (?:BYTE|DWORD) (\w+)\[\]\s*=\s*\{([^}]*)\}", source))

    @cache
    def table(name):
        if name in values:
            return (values[name],)
        body = re.sub(r"//[^\n]*", "", tables[name])
        return tuple(values[item] if item in values else int(item, 0)
                     for item in (part.strip() for part in body.split(",")) if item)

    return values, table


def check_exe_and_hooks():
    if not (ROOT / "MBAA.exe").is_file():
        fail("PE", "MBAA.exe missing")
        return
    if sha256(host_bytes()).hexdigest() != STOCK_EXE:
        fail("PE", "Unsupported MBAA.exe SHA-256")
        return
    image = host_image()
    source = HOOK_SOURCE
    values, table = hook_declarations()
    hooks = re.findall(r"memcmp\(base \+ (\w+)(?: \+ (\d+))?, (\w+),\s*sizeof\(\3\)", source)
    calls = re.findall(r"checkCalls\(base, (\w+), (\w+)\)", source)
    if len(hooks) != source.count("memcmp(base + ") or not hooks or not calls:
        fail("HOOK", "Unrecognized hook declarations")
    for site, offset, key in hooks:
        rva = values[site] + int(offset or "0")
        expected = bytes(table(key))
        if not expected or image[rva:rva + len(expected)] != expected:
            fail("HOOK", f"{site} at {hex(rva)} stock bytes mismatch")
    # Absolute operands in the stock image are rebased by the loader at runtime.
    inline = (
        ("kLiveBackBufferHook", 0x039D5B, bytes.fromhex("A1 34 4D 5B 00 89 45 B0 A1 54 4D 5B 00 89 45 B4")),
        ("kAltEnterHook", 0x03904B, bytes.fromhex("C7 05 A8 B5 5B 00 01 00 00 00")),
    )
    for name, rva, expected in inline:
        if (values.get(name) != rva or image[rva:rva + len(expected)] != expected
                or f"hooks.push_back(jump({name}, {len(expected)}, {name[1].lower()+name[2:]}));" not in source):
            fail("HOOK", f"{name} inline patch or stock bytes mismatch")
    count = 0
    for sites, target in calls:
        for rva in table(sites):
            count += 1
            if image[rva:rva+5] != b"\xe8" + struct.pack("<i", values[target] - rva - 5):
                fail("HOOK", f"{sites} at {hex(rva)} target differs from {target}")

    if not DLL.is_file():
        fail("DLL", f"{DLL} missing")
        return
    db = DLL.read_bytes()
    if DLL != MOD / "bin/dinput8.dll" and db != (MOD / "bin/dinput8.dll").read_bytes():
        fail("DLL", "Installed DLL differs from project build")
    # v2 loads active.json and embeds the three placement arrays instead of a
    # fixed v1 pack path. Check the exact shipping data, including empty slots.
    if not all(s.encode("utf-16le") in db for s in ("active.json", "releases/", "manifest.json")):
        fail("DLL", "Invalid v2 release binding")
    for lang in ("jpn", "eng", "zh"):
        atlas = MOD / ".build/work/base_ui" / lang / "base" / f"menu_atlas_{lang}"
        rows = json.loads(atlas.with_suffix(".json").read_bytes())["rows"]
        placements = b"".join(struct.pack("<7I", *r.get("placement", [0]*7)) for r in rows)
        if len(rows) != 325 or placements not in db:
            fail("DLL", f"Stale {lang} menu placements")
        with Image.open(atlas.with_suffix(".png")) as src, Image.open(
                RELEASE / lang / "base/menu_atlas_0.dds") as staged:
            if src.size != staged.size or src.convert("RGBA").tobytes() != staged.convert("RGBA").tobytes():
                fail("DLL", f"Stale {lang} menu atlas")
    with pefile.PE(data=db) as dll:
        exports = getattr(dll, "DIRECTORY_ENTRY_EXPORT", None)
        if dll.FILE_HEADER.Machine != 0x14C or not exports or not any(
                item.name == b"DirectInput8Create" for item in exports.symbols):
            fail("DLL", "Expected x86 DirectInput8Create export")
    print(f"1. PE & hook bytes: {len(hooks)} stock signatures, {count} calls + {DLL}")


def check_heat_badge():
    # Half-Moon Arc Drive samples the suffix of the MAX/HEAT badge.
    host = host_bytes()
    full, half = [struct.unpack_from("<4H", host, pos) for pos in (0x186CE8, 0x186D00)]
    if full != (0, 48, 112, 24) or half != (48, 48, 64, 24):
        fail("COMMAND", "Unexpected Arc Drive condition UVs")
        return
    raw = base_payload(archive_index(ROOT / "0003.p"), "grp/command/sys_com02.bmp", "zh")
    offset, = struct.unpack_from("<I", raw, 10)
    alpha = Image.frombytes("RGBA", (512, 256), raw[offset:], "raw", "BGRA", 0, -1).getchannel("A")
    for left, top, width, height in (full, half):
        region = alpha.crop((left, top, left + width, top + height))
        ink = region.getbbox()
        if not ink or ink[0] < 2 or ink[2] > width - 2 or ink[1] < 1 or ink[3] >= height:
            fail("COMMAND", f"Arc Drive badge clipped at x={left}, ink={ink}")
    if alpha.crop((46, 48, 50, 72)).getbbox():
        fail("COMMAND", "Half-Moon HEAT suffix contains adjacent MAX ink")


def check_shadow_packs():
    inc_path = MOD / ".build/work/base_ui/trilang_tables.inc"
    base_ui_manifest_path = MOD / ".build/work/base_ui/base_ui_manifest.json"
    if '#include "work/base_ui/trilang_tables.inc"' not in HOOK_SOURCE:
        fail("UI", 'source/runtime/hook.cpp must include "work/base_ui/trilang_tables.inc"')
    if not inc_path.is_file():
        fail("UI", f"Missing active v2 runtime table header: {inc_path}")
    else:
        inc = inc_path.read_text("utf-8")
        if base_ui_manifest_path.is_file():
            expected_sha = read_json(base_ui_manifest_path).get("header_sha256")
            if expected_sha and digest(inc_path) != expected_sha:
                fail("UI", "trilang_tables.inc SHA-256 differs from base_ui_manifest.json")
        if ui_labels.SETTINGS_VALUES.get("BORDERLESS") != "无边框全屏":
            fail("UI", "Missing borderless display mode translation")
        elif 'std::string_view(kSettingsAliases[22].original) == "BORDERLESS"' not in inc:
            fail("UI", "Missing BORDERLESS settings alias in trilang_tables.inc")

    display_pages = {0x029000, 0x039000, 0x088000, 0x089000, 0x08A000, 0x0F3000, 0x119000}
    values, table = hook_declarations()
    calls = re.findall(r"(?:installCalls|checkCalls)\(base, (\w+),", HOOK_SOURCE)
    jumps = re.findall(r"hooks\.push_back\(jump\((\w+),", HOOK_SOURCE)
    sites = {rva for name in [*calls, "kCpuArcadeModeChecks", "kStoryBaseDirRefs"] for rva in table(name)}
    sites.update(values[name] for name in re.findall(r"(?:jumpTo|memcmp)\(base \+ (\w+)", HOOK_SOURCE))
    sites.update(values[name] for name in jumps if name in values)
    with pefile.PE(data=host_bytes(), fast_load=True) as pe:
        exec_ranges = [
            (sec.VirtualAddress, sec.VirtualAddress + sec.Misc_VirtualSize)
            for sec in pe.sections
            if sec.Characteristics & 0x20000000
        ]
    outside = sorted(rva for rva in (sites | display_pages)
                     if not any(start <= rva < end for start, end in exec_ranges))
    if outside:
        fail("HOOK", f"Hook sites outside stock MBAA.exe executable sections: {[hex(r) for r in outside]}")

    pack_dir = MOD / COVERAGE["pack_directory"]
    checked = 0
    for name, meta in sorted(COVERAGE["archives"].items()):
        if not (ROOT / name).is_file():
            fail("PACK", f"Stock {name} missing")
            continue
        if CATALOG.stock_hashes.get(name) != meta["original_sha256"]:
            fail("PACK", f"Stock {name} hash mismatch with coverage.json")
        if not (pack_dir / name).is_file():
            fail("PACK", f"Localized {name} missing in {pack_dir}")
        elif digest(pack_dir / name) != meta["localized_sha256"]:
            fail("PACK", f"Localized {name} hash mismatch")
        else:
            checked += 1
    check_heat_badge()
    print(f"Runtime tables, {len(sites)} PE hook sites & shadow archives: {checked}/{len(COVERAGE['archives'])} verified")


def base_payload(stock, key, lang="zh"):
    route = resolve(CATALOG, "base", lang, key)
    if route.action == "stock":
        return stock.read(key)
    if route.action != "override":
        raise ValueError(f"Missing base resource: {lang}/{key}")
    return (RELEASE / route.rel_path).read_bytes()


def check_aacc_scripts():
    from trilang_legacy_arcades import WinFont

    stock = archive_index(ROOT / "0007.p")
    wins = set(active_win_names(stock))
    repaired_en = {"f_ciel_win.txt", "riesex_win.txt"}
    win_font = WinFont(ROOT, archive_index(ROOT / "0004.p").read("fontl_eng.fnt"))
    for lang in ("eng", "zh"):
        prefix = f"story/battle/{slot(lang)}/"
        tables = rows = segments = over = maximum = pages = odd = 0
        for key in stock.entries:
            if not key.startswith(prefix) or not key.endswith(".txt") or key.endswith("_table.txt"):
                continue
            name = key[len(prefix):]
            if name.endswith("_win.txt") and name not in wins:
                continue
            raw = base_payload(stock, key, lang)
            route = resolve(CATALOG, "base", lang, key)
            # Steam's English f_ciel WIN prefixes are malformed. The Japanese
            # table is the authority for every active WIN row and voice cue.
            reference = "story/battle/jpn/" + name if name in wins else key
            original = list(story.scan(reference, stock.read(reference)))
            units = list(story.scan(key, raw))
            if [u.key for u in units] != [u.key for u in original]:
                fail("AACC_WIN" if name in wins else "AACC_STORY", f"{lang}/{name}: changed page inventory")
            if name in wins:
                if lang == "eng":
                    if name in repaired_en:
                        if route.action != "override" or route.rel_path != f"eng/base/story/battle/{name}":
                            fail("AACC_WIN", f"eng/{name}: missing or misrouted technical WIN repair")
                        else:
                            tables += 1
                    elif route.action != "stock":
                        fail("AACC_WIN", f"eng/{name}: unexpected override on official Steam WIN table")
                else:
                    if route.action != "override" or route.rel_path != f"{lang}/base/story/battle/{name}":
                        fail("AACC_WIN", f"{lang}/{name}: missing or misrouted v2 WIN override")
                    else:
                        tables += 1
                if [u.voice.split() for u in units] != [u.voice.split() for u in original]:
                    fail("AACC_WIN", f"{lang}/{name}: changed WIN controls")
                rows += len(units)
                for unit in units:
                    body = raw[unit.begin:unit.end]
                    if lang == "eng":
                        segs = body.split(b"\x81\xa1")
                        segments += len(segs)
                        maximum = max(maximum, len(body))
                        try:
                            win_font.check_stock_bytes(unit.key, body)
                        except ValueError as exc:
                            if not over:
                                fail("AACC_WIN", f"eng/{unit.key}: {exc}")
                            over += 1
                    else:
                        for seg in body.split(b"\x81\xa1"):
                            segments += 1
                            maximum = max(maximum, len(seg))
                            if len(seg) > 100:
                                if not over:
                                    fail("AACC_WIN", f"{lang}/{unit.key}: {len(seg)} bytes exceeds 100")
                                over += 1
                continue
            if lang == "eng":
                if route.action != "stock":
                    fail("AACC_STORY", f"{key}: unexpected override on official Steam EN story")
            elif units:
                if route.rel_path != f"{lang}/base/story/battle/{name}":
                    fail("AACC_STORY", f"{key}: missing or misrouted {lang} override")
            pages += len(units)
            if lang == "zh" or name != "scrtest99.txt":
                for page in units:
                    odd += sum(len(line) % 2 for line in raw[page.begin:page.end].splitlines())
        expected_tables = len(repaired_en) if lang == "eng" else len(wins)
        if tables != expected_tables or rows != 864 or over:
            fail("AACC_WIN", f"{lang}: {tables}/{expected_tables} overrides, {rows} rows, {over} failures")
        if odd or not pages:
            fail("AACC_STORY", f"{lang}: {pages} pages, {odd} odd-byte dialogue lines")
        unit_label = "row_max" if lang == "eng" else "max"
        print(f"2. Active v2 AACC {lang}: {pages} pages, odd_md={odd}, WIN {tables}/{expected_tables} overrides, "
              f"{rows} rows, {segments} segments, {unit_label}={maximum}B, violations={over}")


def check_dds_and_ui_pngs():
    dds_files = sorted(EXTRA.rglob("*.dds"))
    for f in dds_files:
        b = f.read_bytes()
        if len(b) < 128 or b[:4] != b"DDS ":
            fail("DDS", f"{f.relative_to(EXTRA)} invalid magic/size")
            continue
        sz, h, w = struct.unpack_from("<I4xII", b, 4)
        pf_sz, fc, bpp = struct.unpack_from("<I4x4sI", b, 76)
        if sz != 124 or pf_sz != 32:
            fail("DDS", f"{f.relative_to(EXTRA)} bad header sz={sz} pf={pf_sz}")
            continue
        if fc == b"\x00\x00\x00\x00" and bpp == 32 and len(b) != 128 + w * h * 4:
            fail("DDS", f"{f.relative_to(EXTRA)} byte length mismatch {len(b)} != {128 + w * h * 4}")
            continue
        if re.match(r"^ed_chabg[45]\d_00\.dds$", f.name.lower()) and w == 640 and h == 480:
            im = Image.frombytes("RGBA", (w, h), b[128:128 + w * h * 4], "raw", "BGRA")
            bbox = im.convert("L").point(lambda x: 255 if x > 8 else 0).getbbox()
            if not bbox or not (64 <= bbox[0] < 100 and 48 <= bbox[1] < 90 and 530 < bbox[2] <= 576 and 390 < bbox[3] <= 432):
                fail("DDS", f"{f.name} appears vertically squished (bbox={bbox}, expected original 512x384 placement at (64,48))")

    ui_code = (MOD / "source/runtime/edition_ui.h").read_text("utf-8")
    refs = sorted(set(re.findall(r'\.\\\\(ui_(?:mbac|react)\\\\[a-z0-9_]+)', ui_code)))
    for rel in refs:
        p = EXTRA / (rel.replace("\\\\", "/") + ".png")
        if not p.exists():
            fail("UI_PNG", f"Missing {p.relative_to(EXTRA)}")
            continue
        with Image.open(p) as im:
            im.verify()
    print(f"3. DDS & UI PNGs: {len(dds_files)} DDS + {len(refs)} UI PNGs verified")


def check_story_resource_mappings():

    stock = archive_index(ROOT / "0007.p")

    def commands(raw, ops=None):
        events = []
        for line in raw.splitlines():
            parts = line.split(b"//", 1)[0].split()
            if parts and (re.fullmatch(rb"[A-Z]{2}", parts[0]) if ops is None else parts[0] in ops):
                events.append(tuple(parts))
        return events

    def sections(raw):
        groups = {}
        group = None
        for line in raw.splitlines():
            line = line.split(b"//", 1)[0].strip()
            if line.startswith(b"["):
                group = groups.setdefault(line, {})
            elif group is not None and b"=" in line:
                key, value = line.split(b"=", 1)
                group[key.strip()] = value.strip()
        return groups

    # Preserve the original stage-to-file and music-to-file associations.
    ini_bytes = {}
    for key, archive in (("bg/bglist.ini", "0000.p"), ("bgm/bgm.txt", "0001.p"),
                         ("charaselect.txt", "0004.p")):
        original = sections(archive_index(ROOT / archive).read(key))
        if key == "bgm/bgm.txt":
            # The port of Murder Speculation / Outside restores the unused bgmme55 cue.
            original[b"[BGM_055]"] = {b"File": b"bgmme55", b"IsLoop": b"1", b"LoopPos": b"7.765329"}
            if not (EXTRA / "bgm/bgmme55.ogg").is_file():
                fail("SCENE", "Missing restored bgmme55.ogg")
        ini_bytes[key] = base_payload(archive_index(ROOT / archive), key)
        actual = sections(ini_bytes[key])
        for section, settings in original.items():
            if actual.get(section) != settings:
                fail("SCENE", f"{key} changed stock section {section!r}")

    stock_stages = {int(n) for n in re.findall(rb"(?m)^\[Bg_(\d+)\]", ini_bytes["bg/bglist.ini"])}
    roster = {int(n) for n in re.findall(rb"(?m)^\[CharaNo_(\d+)\]", ini_bytes["charaselect.txt"])}
    row_pattern = rb"(?m)^[ \t]*(\d+),\s*(\d+),"
    stock_scripts = 0
    aacc_stage_rows = 0
    aacc_action_cues = 0
    raw_boss_slots = set()
    for name in stock.entries:
        if name.startswith("story/st_face/") and name.endswith(".dds"):
            if stock.read(name) != base_payload(stock, name):
                fail("PORTRAIT", f"Stock face overridden: {name}")
        if name.startswith("story/battle/") and name.endswith(".txt"):
            stock_scripts += 1
            if "/jpn/" not in name or name.endswith("_win.txt"):
                continue
            original = stock.read(name)
            patched = base_payload(stock, name)
            if name.endswith("_table.txt"):
                if original != patched:
                    fail("SCENE", f"{name}: native AACC route table changed")
                for actor_raw, stage_raw in re.findall(row_pattern, patched):
                    actor, stage = int(actor_raw), int(stage_raw)
                    if stage not in stock_stages:
                        fail("SCENE", f"{name}: unresolved stage {stage}")
                    if actor not in roster:
                        raw_boss_slots.add((Path(name).name, actor, stage))
                    aacc_stage_rows += 1
            else:
                original_ops = commands(original)
                if original_ops != commands(patched):
                    fail("SCENE", f"{name}: stock scene control sequence changed")
                aacc_action_cues += sum(op[0] == b"AC" for op in original_ops)
    # These two unmodified source rows use the same legacy Osiris slot. The base
    # game does not expose a separate entry for this slot in charaselect.txt.
    if raw_boss_slots != {("boss_rash_table.txt", 82, 44), ("shiki_boss_table.txt", 82, 44)}:
        fail("SCENE", f"Unexpected AACC special roster entries: {sorted(raw_boss_slots)}")

    scenes = rows = faces = 0

    def route_rows(text):
        return [tuple(map(int, m.groups())) for m in
                re.finditer(r"(?m)^[ \t]*(\d+),\s*(\d+),\s*(\d+)", text)]

    backgrounds_by_actor = {}
    for edition, scripts in TEMPLATES.items():
        for name, source in scripts.items():
            if "_WIN." in name:
                continue
            stem = Path(name).stem.lower()
            if edition == "react":
                match = re.fullmatch(r"([A-Z_&]+?)(_START|_TABLE|[0-9]{2})", stem.upper())
                if not match or match[1] not in legacy.REACT_CHARS:
                    continue
                stem = legacy.REACT_CHARS[match[1]][0] + match[2].lower()
            stem = re.sub(r"([0-9]{2})$", lambda m: f"{int(m[1])+1:02}", stem)
            path = EXTRA / "story/battle" / edition / (stem + ".txt")
            stage_table = EXTRA / "arcade_stages" / edition / path.relative_to(EXTRA)
            if stem.endswith("_table") and stage_table.is_file():
                path = stage_table
            data = path.read_bytes()
            if stem.startswith("xnechaos"):
                alias = path.with_name(path.name.replace("xnechaos", "nechaosex", 1))
                if data != alias.read_bytes():
                    fail("SCENE", f"{alias.name}: EX alias differs from {path.name}")
            if stem.endswith("_table"):
                expected = []
                for actor, bg, _ in route_rows(source):
                    mapped_bg = legacy.battle_stage(edition, actor, bg)
                    mapped_actor = 19 if edition == "react" and actor == 24 else actor
                    expected.append((mapped_actor, mapped_bg, 0))
                if expected != route_rows(data.decode("ascii")):
                    fail("SCENE", f"{path}: opponent, stage or BGM override differs from route")
                for actor, bg, _ in expected:
                    if actor not in roster or bg not in stock_stages:
                        fail("SCENE", f"{path}: unresolved actor/stage slot {actor}/{bg}")
                rows += len(expected)
                continue
            raw = source.replace("\u3000", " ").encode("cp932", "replace")
            source_events = commands(raw, {b"AF", b"FC", b"MD", b"BP", b"GB", b"SE", b"VP", b"ED"})
            is_ending = stem.endswith("_ending")
            expected = []
            slots = {}
            if edition == "react" and not name.endswith("_START.EX3"):
                # All four original route variants must select the same conversation track.
                char, stage = re.fullmatch(r"(.+?)([0-9]{2})\.EX3", name).groups()
                if char not in backgrounds_by_actor:
                    backgrounds_by_actor[char] = [
                        int(x) for x in re.findall(r"(?m)^ *\d+, *(\d+)", scripts[char+"_TABLE.EX3"])
                    ]
                backgrounds = backgrounds_by_actor[char]
                native_tracks = {71 if bg < 18 else 54 + bg for bg in backgrounds[int(stage)::10]}
                if len(native_tracks) != 1:
                    fail("SCENE", f"{name}: ambiguous donor BGM")
                expected.append((b"BP", native_tracks.pop()-11))
            voice_prefix = f"mbac_r{legacy.react_actor(match[1]):02}_".encode() if edition == "react" else None
            for op, *args in source_events:
                if op == b"ED":
                    break
                if op == b"AF":
                    slots[int(args[0])] = int(args[1])
                elif op == b"SE" and edition == "mbac":
                    expected.append((b"SE", b"mbac_"+args[0].lower()))
                elif op == b"VP" and edition == "react":
                    expected.append((b"SE", voice_prefix + args[0].lower()))
                elif op in (b"GB", b"BP"):
                    value = int(args[0])
                    if is_ending and op == b"BP":
                        value = {90: 95, 91: 97}.get(value, value)
                    if op == b"BP" and not is_ending and 71 <= value <= 74:
                        value -= 11 if edition == "react" else 7
                    expected.append((op, value))
                elif op == b"MD":
                    expected.append((b"XM", 4) if is_ending else (op, int(int(args[0]) > 1)))
                elif op == b"FC":
                    side, slot, expr = map(int, args[:3])
                    actor = slot if side == 4 else slots.get(slot, slot)
                    if ((edition == "mbac" and (actor, expr) == (25, 11))
                        or (edition == "react" and (actor, expr) == (18, 5))):
                        expected.append((b"hide", int(side > 1)))
                        continue
                    cid_map = legacy.MBAC_FACE_CID_MAP if edition == "mbac" else legacy.REACT_FACE_CID_MAP
                    actor = cid_map.get(actor, actor)
                    actor, expr = legacy.FACE_EXPR_FALLBACK.get((actor, expr), (actor, expr))
                    # EX ensemble aliases are individually checked against donor cues and art.
                    if stem.startswith("xnechaos") and not is_ending:
                        expected.append((op, int(side > 1)))
                    else:
                        expected.append((op, 4 if is_ending else int(side > 1), actor, expr))
                    faces += 1
            actual = []
            for op, *args in commands(data, {b"FC", b"FS", b"GB", b"BP", b"MD", b"XM", b"SE"}):
                if op == b"SE":
                    cue = args[0].lower()
                    expected_file = EXTRA / "se/story_se" / (cue.decode() + ".ogg")
                    if not expected_file.is_file():
                        fail("VOICE", f"{path.name}: missing {cue!r}")
                    actual.append((op, cue))
                    continue
                value = int(args[0])
                if op == b"FS":
                    if stem in ("xnechaos_start", "len_start") and value == 0:
                        actual.append((b"hide", value))
                elif op == b"FC" and not (stem.startswith("xnechaos") and not is_ending):
                    actual.append((op, *map(int, args[:3])))
                else:
                    actual.append((op, value))
            if expected != actual:
                fail("SCENE", f"{path.name}: {edition} portrait, speaker, stage or music event mismatch")
            scenes += 1
    print(f"Source mapping audit: {stock_scripts} AACC files, {aacc_stage_rows} AACC route rows, "
          f"{aacc_action_cues} native AACC action cues, {scenes} legacy scenes, {faces} portrait cues, "
          f"{rows} legacy source route rows")


def check_bgm_and_ops():
    import imageio_ffmpeg
    ffmpeg = imageio_ffmpeg.get_ffmpeg_exe()
    bgm_raw = base_payload(archive_index(ROOT / "0001.p"), "bgm/bgm.txt")
    if bgm_raw.count(b"\n") != bgm_raw.count(b"\r\n"):
        fail("BGM_TXT", "bgm/bgm.txt contains bare LF line endings (MBAA INI parser requires CRLF)")
    bgm_txt = bgm_raw.decode("cp932", "replace")
    secs = re.findall(r"\[(BGM_\d+)\]", bgm_txt)
    dups = {k: v for k, v in collections.Counter(secs).items() if v > 1}
    if dups:
        fail("BGM_TXT", f"Duplicate sections: {dups}")
    for req in ("BGM_011", "BGM_014", "BGM_015", "BGM_033", "BGM_095", "BGM_096", "BGM_097", "BGM_098", "BGM_099"):
        if req not in secs:
            fail("BGM_TXT", f"Missing [{req}]")

    tracks = {}
    loops = {}
    track_loops = {}
    stock_bgm = archive_index(ROOT / "0001.p")
    overlap = [name for name in stock_bgm.entries if name.endswith(".ogg") and (EXTRA / name).is_file()]
    if overlap:
        fail("BGM", f"Loose files shadow original AACC tracks: {overlap}")
    for track, body in re.findall(rb"(?m)^\[BGM_(\d+)\]([^\[]*)", bgm_raw):
        filename = re.search(rb"(?m)^File[ \t]*=[ \t]*([A-Za-z0-9_]+)", body)
        loop = re.search(rb"(?m)^LoopPos[ \t]*=[ \t]*(\d+(?:\.\d+)?)", body)
        if not filename or not loop:
            fail("BGM_TXT", f"Incomplete audio metadata in BGM_{track.decode()}")
            continue
        track_id = int(track)
        key = f"bgm/{filename[1].decode('ascii').lower()}.ogg"
        loop_pos = float(loop[1])
        tracks[track_id] = key
        loops[key] = loop_pos
        track_loops[track_id] = loop_pos
        alias = VARIANT_BGM_ALIASES.get(key)
        if key not in stock_bgm.entries and not (EXTRA / key).is_file():
            if not alias or not (EXTRA / alias).is_file():
                fail("BGM_TXT", f"BGM_{track.decode()} points to missing {key}")

    aacc = archive_index(ROOT / "0007.p")
    scripts = [(k, base_payload(aacc, k)) for k in aacc.entries
               if k.startswith("story/battle/jpn/") and k.endswith(".txt")]
    for edition in ("mbac", "react"):
        scripts.extend((f"{edition}/{f.name}", f.read_bytes())
                       for f in (EXTRA / "story" / "battle" / edition).glob("*.txt"))
    for series, first in (("react", 60), ("mbac", 64)):
        for index in range(4):
            key = f"bgm/{series}_talk{71 + index}.ogg"
            if tracks.get(first + index) != key:
                fail("BGM", f"{series} dialogue track {first + index} should select {key}")
    for slot, expected_key, expected_loop in (
        (68, "bgm/bgmme15.ogg", 9.6),
        (69, "bgm/bgac28.ogg", 10.194),
    ):
        if tracks.get(slot) != expected_key:
            fail("BGM_TXT", f"BGM_{slot:03} should select {expected_key}, got {tracks.get(slot)!r}")
        elif abs(track_loops.get(slot, -1.0) - expected_loop) > 1e-6:
            fail("BGM_TXT", f"BGM_{slot:03} LoopPos should be {expected_loop}, got {track_loops.get(slot)!r}")
    dialogue_tracks = collections.defaultdict(set)
    cue_count = 0
    for script, raw in scripts:
        used = []
        for cue, variant in re.findall(rb"(?m)^[ \t]*BP[ \t]+(\d+)([a-z]?)", raw):
            cue_count += 1
            track = int(cue) if not variant else 100 + int(cue) % 10 * 10 + variant[0] - ord("a")
            used.append(track)
            if track not in tracks:
                fail("BGM_SCRIPT", f"{script} references undefined BGM_{track:03}")
        if not re.search(rb"(?m)^[ \t]*(?:MD|XM)[ \t]+", raw):
            continue
        if not used:
            fail("BGM_SCRIPT", f"{script} has dialogue without its original BGM cue")
        edition = script.partition("/")[0]
        if edition in ("mbac", "react"):
            expected = {95, 97} if script.endswith("_ending.txt") else (
                {64, 65, 66, 67} if edition == "mbac" else {60, 61, 62, 63})
            if set(used) - expected:
                fail("BGM_SCRIPT", f"{script} uses a different edition's BGM: {used}")
        filename = Path(script).name
        if filename.endswith("_start.txt") or re.search(r"\d{2}(?:_\d+)?\.txt$", filename):
            dialogue_tracks[edition if edition != "story" else "aacc"].update(used)
    print("Intro and numbered dialogue track IDs:", {ed: sorted(slots) for ed, slots in dialogue_tracks.items()})

    expected_oggs = [
        EXTRA / "bgm/bgmme11.ogg",
        EXTRA / "bgm/bgmme14.ogg",
        EXTRA / "bgm/bgmme15.ogg",
        EXTRA / "bgm/bgmme33.ogg",
        EXTRA / "bgm/mbac_ed.ogg",
        EXTRA / "bgm/mbac_ed2.ogg",
        EXTRA / "bgm/react_ed.ogg",
        EXTRA / "bgm/mbac_special/bgmme98.ogg",
        EXTRA / "bgm/mbac_special/bgmme99.ogg",
        EXTRA / "bgm/react_special/bgmme98.ogg",
        EXTRA / "bgm/react_special/bgmme99.ogg",
    ]
    expected_oggs.extend(sorted((EXTRA / "bgm").glob("*_talk*.ogg")))
    expected_oggs.extend(sorted((EXTRA / "bgm").glob("react_ed[0-9][0-9].ogg")))
    special_loops = {"bgm/mbac_special/bgmme98.ogg": 2.776,
                     "bgm/mbac_special/bgmme99.ogg": 1.610}
    def _probe_ogg(path, label, require_44100, loop_limit):
        if not path.is_file():
            return f"Missing {label}"
        if not starts_with(path, b"OggS"):
            return f"{label} not OggS"
        r = subprocess.run([ffmpeg, "-hide_banner", "-nostdin", "-xerror", "-i", str(path),
                            "-af", "volumedetect", "-f", "null", "-"],
                           capture_output=True, text=True, encoding="utf-8", errors="replace")
        fmt_marker = "44100 Hz, stereo" if require_44100 else "stereo"
        if r.returncode or fmt_marker not in r.stderr:
            return f"{label} failed {'44100 Hz stereo' if require_44100 else 'stereo'} decoding"
        peak = re.search(r"max_volume: (-?[\d.]+) dB", r.stderr)
        duration = re.search(r"Duration: (\d+):(\d+):([\d.]+)", r.stderr)
        if not peak or float(peak[1]) <= -90 or not duration:
            return f"{label} is silent or has invalid duration"
        seconds = int(duration[1]) * 3600 + int(duration[2]) * 60 + float(duration[3])
        if loop_limit >= seconds:
            return f"{label} has a loop point outside the audio"
        return None

    probe_jobs = []
    for f in expected_oggs:
        key = f.relative_to(EXTRA).as_posix()
        probe_jobs.append((f, key, True, special_loops.get(key, loops.get(key, 0.0))))
    for alias_key, alias_rel in sorted(VARIANT_BGM_ALIASES.items()):
        probe_jobs.append((EXTRA / alias_rel, f"aliased BGM {alias_rel} for {alias_key}",
                           False, loops.get(alias_key, 0.0)))
    workers = min(8, os.cpu_count() or 4, max(1, len(probe_jobs)))
    with ThreadPoolExecutor(max_workers=workers) as pool:
        for err in pool.map(lambda job: _probe_ogg(*job), probe_jobs):
            if err:
                fail("OGG", err)

    # Ensure dead encrypted bgm/mbac & bgm/react dirs stay deleted
    for dead in ("mbac", "react"):
        if (EXTRA / "bgm" / dead).exists():
            fail("BGM_DIR", f"Dead directory extra/bgm/{dead} should not exist")

    ops = [ROOT / "Movie/MBAA_OP.mpeg", EXTRA / "movie/MBAC_OP.mpg", EXTRA / "movie/Muji_OP.mpg"]
    for op in ops:
        if not op.exists():
            fail("OP", f"Missing {op}")
        else:
            if not starts_with(op, b"\x00\x00\x01\xba") or op.stat().st_size < 20_000_000:
                fail("OP", f"Invalid MPEG or too small: {op} ({op.stat().st_size} bytes)")
    if (EXTRA / "movie/ReACT_OP.mpg").exists():
        fail("OP", "Fake ReACT_OP.mpg slideshow should not exist")
    print(f"4. BGM & OPs: {len(tracks)} tracks, {cue_count} story BGM cues, "
          f"{len(expected_oggs)} decoded OGGs, {len(ops)} authentic OPs verified")


def check_legacy_scripts():
    react_wins = json.loads((MOD / "source/data/react_wins.json").read_bytes())
    valid_aacc_cids = {0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,17,18,19,20,22,23,25,28,29,30,31,32,33,34,35,51}
    valid_mbac_cids = valid_aacc_cids | {26, 27}
    stock_0003 = archive_index(ROOT / "0003.p")
    stock_0005 = archive_index(ROOT / "0005.p")
    stock_0007 = archive_index(ROOT / "0007.p")
    mbac_templates = TEMPLATES["mbac"]
    valid_win_vars = set()
    for entry in stock_0003.entries:
        m = re.search(r"win_chara_(\d{2})(\d{2})\.png$", entry.lower())
        if m:
            valid_win_vars.add((int(m.group(1)), int(m.group(2))))
    for fp in (EXTRA / "grp/win_aa/win_chara").glob("win_chara_*.png"):
        m = re.match(r"win_chara_(\d{2})(\d{2})\.png$", fp.name.lower())
        if m:
            valid_win_vars.add((int(m.group(1)), int(m.group(2))))
    valid_faces = set()
    for entry in stock_0007.entries:
        m = re.match(r"^story/st_face/st_face(\d+)_(\d+)\.dds$", entry)
        if m:
            valid_faces.add((int(m.group(1)), int(m.group(2))))
    extra_face_dir = EXTRA / "story/st_face"
    if extra_face_dir.exists():
        for fp in extra_face_dir.glob("st_face*.dds"):
            m = re.match(r"^st_face(\d+)_(\d+)\.dds$", fp.name)
            if m:
                raw_dds = fp.read_bytes()
                h, w = struct.unpack_from("<II", raw_dds, 12)
                if len(raw_dds) != 128 + w * h * 4 or w != 256 or h != 256:
                    fail("ST_FACE", f"{fp.name}: unexpected DDS dimensions {w}x{h}")
                    continue
                img = Image.frombytes("RGBA", (w, h), raw_dds[128:], "raw", "BGRA")
                bbox = img.getbbox()
                if fp.name == "st_face25_11.dds":
                    if bbox is not None:
                        fail("ST_FACE", f"{fp.name}: expected blank transparent portrait slot, got bbox={bbox}")
                elif not bbox or bbox[3] < 240:
                    fail("ST_FACE", f"{fp.name}: corrupted/misaligned portrait bbox={bbox}")
                valid_faces.add((int(m.group(1)), int(m.group(2))))
    win_file_cid = {
        "common": 1,
        "sion": 0, "arc": 1, "ciel": 2, "akiha": 3, "hisui_and_kohaku": 4,
        "hisui": 5, "kohaku": 6, "shiki": 7, "miyako": 8, "warakia": 9,
        "nero": 10, "v_sion": 11, "warc": 12, "akaakiha": 13, "m_hisui": 14,
        "nanaya": 15, "satsuki": 17, "len": 18, "p_ciel": 19, "neco": 20,
        "aoko": 22, "wlen": 23, "nechaos": 25, "xnechaos": 25, "nechaosex": 25,
        "damien": 26, "g_chaos": 27, "kishima": 28,
    }
    for ed, allowed_ed_bps in [("mbac", {"95", "97"}), ("react", {"96"} | {str(n) for n in range(103,121)})]:
        d = EXTRA / "story/battle" / ed
        txts = sorted(d.glob("*.txt"))
        if ed == "mbac":
            leaked_necoex = [p.name for p in txts if p.name.lower().startswith("necoex")]
            if leaked_necoex:
                fail("MBAC", f"Decoupled Ex check: forbidden necoex files found in MBAC: {leaked_necoex}")
            for req_ex in ("nechaosex_table.txt", "nechaosex_start.txt", "nechaosex05.txt",
                           "nechaosex10.txt", "nechaosex_ending.txt", "nechaosex_win.txt"):
                if not (d / req_ex).exists():
                    fail("MBAC", f"Missing isolated NECHAOS Ex route script: {req_ex}")
        odd_md = 0
        for p in txts:
            raw = p.read_bytes()
            lines = raw.splitlines()
            up = p.name.upper()
            if up.endswith("_TABLE.TXT"):
                try:
                    validate_arcade_table(ed, p.name, raw, TEMPLATES, lambda script: (d / script).is_file())
                except ValueError as exc:
                    fail(ed.upper(), str(exc))
            elif up.endswith("_WIN.TXT"):
                if not any(l.strip() == b"END" for l in lines):
                    fail(ed.upper(), f"{p.name}: missing END")
                win_stem = p.name[:-len("_win.txt")].lower()
                win_cid = win_file_cid.get(win_stem)
                for ln_no, ln in enumerate(lines, 1):
                    s = ln.strip()
                    if not s or s == b"END" or s.startswith(b"//"):
                        continue
                    if b"\t" not in ln:
                        fail(ed.upper(), f"{p.name}:{ln_no} missing tab")
                        continue
                    pfx_s = ln.split(b"\t", 1)[0].decode("ascii", "ignore").split()
                    if pfx_s and pfx_s[0].isdigit():
                        opp_id = int(pfx_s[0])
                        if opp_id != 255 and opp_id not in (valid_mbac_cids if ed == "mbac" else valid_aacc_cids):
                            fail(ed.upper(), f"{p.name}:{ln_no} unmapped/invalid opp cid {opp_id}")
                        if len(pfx_s) >= 3 and pfx_s[2].isdigit():
                            c3_val = int(pfx_s[2])
                            if win_cid is not None and (win_cid, c3_val) not in valid_win_vars and not (EXTRA / f"ui_{ed}/win_chara_{win_cid:02}{c3_val:02}.png").exists():
                                fail(ed.upper(), f"{p.name}:{ln_no} references missing win_chara_{win_cid:02d}{c3_val:02d}")
                    body = ln.split(b"\t", 1)[1]
                    sp = body.find(b" ")
                    if sp == -1:
                        fail(ed.upper(), f"{p.name}:{ln_no} missing cue space")
                        continue
                    cue = body[:sp].decode("ascii", "ignore")
                    if len(cue) >= 32:
                        fail(ed.upper(), f"{p.name}:{ln_no} cue too long ({len(cue)} >= 32): {cue}")
                    if cue != "silent.adx":
                        stem = Path(cue).stem
                        if (not (EXTRA / "se/windemo_se" / f"{stem}.ogg").exists()
                            and f"se/windemo_se/{stem.lower()}.ogg" not in stock_0005.entries):
                            fail(ed.upper(), f"{p.name}:{ln_no} missing voice {stem}.ogg")
                    for seg in body[sp + 1:].split(b"\x81\xa1"):
                        if len(seg) > 54:
                            fail(ed.upper(), f"{p.name}:{ln_no} win segment > 54 bytes ({len(seg)})")
                        idx_b = 0
                        while idx_b < len(seg):
                            b0 = seg[idx_b]
                            if (0x81 <= b0 <= 0x9F) or (0xE0 <= b0 <= 0xFC):
                                idx_b += 2
                            else:
                                if 0x21 <= b0 <= 0x7E and b0 != ord("/"):
                                    fail(ed.upper(), f"{p.name}:{ln_no} raw halfwidth ASCII byte 0x{b0:02X} ({chr(b0)})")
                                    break
                                idx_b += 1
                if ed == "react" and win_stem != "common":
                    reference = react_wins[win_stem]
                    observed = [(x[0], x[1], x[2], x[3].decode().split(".")[0])
                                for x in legacy._parse_win_entries(raw)]
                    expressions = legacy.REACT_ARCADE_WIN_EXPRESSIONS.get(win_stem, {})
                    expected = [(opp, cond, expressions.get(i, expression), cue)
                                for i, (opp, cond, expression, cue, _) in enumerate(reference, 1)]
                    if observed != expected:
                        fail("WIN", f"{p.name}: Re-ACT win conditions, portrait or voice differ")
                    if expressions:
                        for expr in {row[2] for row in expected}:
                            backdrop = f"grp/win_aa/win_chara_red/win_charar_{win_cid:02}{expr:02}.png"
                            if (win_cid, expr) not in valid_win_vars or backdrop not in stock_0003.entries:
                                fail("WIN", f"{p.name}: missing AACC portrait or backdrop for expression {expr}")
                elif ed == "mbac":
                    source_stem = {"nechaosex": "xnechaos", "common": "arc"}.get(win_stem, win_stem)
                    original = mbac_templates[f"{source_stem.upper()}_WIN.TXT"].encode("cp932", "replace")
                    remapped = legacy.apply_mbac_arcade_win_expressions(win_stem, original)
                    expected = [(legacy.MBAC_WIN_CID_MAP.get(opp, opp), cond, expr)
                                for opp, cond, expr, *_ in legacy._parse_win_entries(remapped)]
                    if [row[:3] for row in legacy._parse_win_entries(raw)] != expected:
                        fail("WIN", f"{p.name}: AC win conditions or portrait mapping differ")
                    if remapped != original:
                        for expr in {row[2] for row in expected}:
                            foreground = f"grp/win_aa/win_chara/win_chara_{win_cid:02}{expr:02}.png"
                            backdrop = f"grp/win_aa/win_chara_red/win_charar_{win_cid:02}{expr:02}.png"
                            if foreground not in stock_0003.entries or backdrop not in stock_0003.entries:
                                fail("WIN", f"{p.name}: missing AACC portrait or backdrop for expression {expr}")
            else:
                if ed == "react" and up == "CIEL09.TXT" and b"FC 1 23 " not in raw:
                    fail("REACT", "ciel09.txt expected White Len portrait (FC 1 23)")
                if ed == "react" and up == "CIEL10.TXT" and b"FC 1 22 " not in raw:
                    fail("REACT", "ciel10.txt expected Aoko portrait (FC 1 22)")
                silhouette_faces = {(6, 6), (9, 2), (15, 1), (25, 7), (28, 1)}
                if ed == "mbac" and up == "WLEN_ENDING.TXT":
                    # The original ending uses Nanaya's silhouette.
                    # The source mapping audit still checks the full portrait sequence.
                    silhouette_faces.remove((15, 1))
                ending = up.endswith("ENDING.TXT")
                has_face = has_xm = in_md = False
                xr_count = 0
                last_speech = first_xr = -1
                bp_lines, backgrounds = [], []
                for pos, l in enumerate(lines):
                    if l.startswith(b"FC "):
                        has_face = True
                        ps = l.decode("ascii", "ignore").split()
                        if len(ps) >= 4 and ps[2].isdigit() and ps[3].isdigit():
                            face_pair = (int(ps[2]), int(ps[3]))
                            if face_pair in silhouette_faces:
                                fail(ed.upper(), f"{p.name}: calls AACC silhouette portrait FC {ps[2]} {ps[3]}")
                            elif face_pair not in valid_faces:
                                fail(ed.upper(), f"{p.name}: calls missing portrait FC {ps[2]} {ps[3]}")
                    elif ending:
                        if l.startswith(b"BP "):
                            bp_lines.append(l)
                        elif l == b"XR 75.0":
                            if not xr_count:
                                first_xr = pos
                            xr_count += 1
                        elif l.startswith((b"XM ", b"SE ")):
                            last_speech = pos
                            has_xm |= l.startswith(b"XM ")
                        elif l.startswith(b"XH "):
                            backgrounds.append(l)
                    # Check 2-byte alignment on every MD/XM dialogue text line
                    if l.startswith(b"MD ") or l.startswith(b"XM "):
                        in_md = True
                        continue
                    if in_md:
                        if not l or re.match(rb"^[A-Z]{2}(\s|$)", l):
                            in_md = False
                            continue
                        has_end = l.endswith(b"\\")
                        body = l[:-1] if has_end else l
                        if len(body) % 2 != 0:
                            odd_md += 1
                        if has_end:
                            in_md = False
                if ending:
                    bps = [l.decode("ascii", "ignore").split()[1] for l in bp_lines]
                    if not any(bp in allowed_ed_bps for bp in bps):
                        fail(ed.upper(), f"{p.name}: expected isolated BP in {sorted(allowed_ed_bps)}, got {bps}")
                    cg_only = ed == "mbac" and up in {
                        "ARC_ENDING.TXT", "MIYAKO_ENDING.TXT", "SATSUKI_ENDING.TXT", "SION_ENDING.TXT"
                    }
                    if ed == "react":
                        if xr_count != 1:
                            fail("REACT", f"{p.name}: expected AACC staff roll speed")
                        if has_face or has_xm:
                            fail("REACT", f"{p.name}: unexpected dialogue in arcade credits")
                    elif xr_count != 1 or last_speech > first_xr:
                        fail("MBAC", f"{p.name}: staff roll must follow the voiced epilogue and final CG")
                    elif has_face == cg_only:
                        fail(ed.upper(), f"{p.name}: expected {'no portrait in CG-only ending' if cg_only else 'FC'}")
                    for l in backgrounds:
                        m = re.match(r"XH (\d{2})00", l.decode("ascii", "ignore"))
                        if m and not (EXTRA / f"grp/ending/ed_bg/ed_chabg{m.group(1)}_00.dds").exists():
                            fail(ed.upper(), f"{p.name}: missing ed_chabg{m.group(1)}_00.dds")
        if odd_md:
            fail(ed.upper(), f"{odd_md} odd-byte MD/XM dialogue lines")
        print(f"5. {ed.upper()} scripts: {len(txts)} files verified (odd_md={odd_md}, isolated ED BPs={sorted(allowed_ed_bps)})")

    # Verify merged Versus win tables (AACC + MBAC/Re-ACT non-Arcade-exclusive quotes, <= 100 entries)
    vs_dir = EXTRA / "story/battle/vs"
    vs_files = sorted(vs_dir.glob("*_win.txt"))
    if len(vs_files) < 38:
        fail("VS_WIN", f"Expected >= 38 merged VS *_win.txt files, found {len(vs_files)}")
    for p in vs_files:
        raw = p.read_bytes()
        lines = raw.splitlines()
        if not any(l.strip() == b"END" for l in lines):
            fail("VS_WIN", f"{p.name}: missing END")
        entry_count = 0
        has_aacc_cue = False
        has_mbac_cue = False
        for ln_no, ln in enumerate(lines, 1):
            s = ln.strip()
            if not s or s == b"END" or s.startswith(b"//"):
                continue
            if b"\t" not in ln:
                fail("VS_WIN", f"{p.name}:{ln_no} missing tab")
                continue
            entry_count += 1
            pfx = ln.split(b"\t", 1)[0].decode("ascii", "ignore").split()
            opp_id, cond_id = int(pfx[0]), int(pfx[1])
            if opp_id != 255 and opp_id not in valid_mbac_cids:
                fail("VS_WIN", f"{p.name}:{ln_no} invalid opp cid {opp_id}")
            if opp_id != 255 and (cond_id & 3) != 0:
                fail("VS_WIN", f"{p.name}:{ln_no} Arcade-only quote (cond={cond_id}) leaked into VS")
            body = ln.split(b"\t", 1)[1]
            sp = body.find(b" ")
            if sp == -1:
                fail("VS_WIN", f"{p.name}:{ln_no} missing cue space")
                continue
            cue = body[:sp].decode("ascii", "ignore")
            if len(cue) >= 32:
                fail("VS_WIN", f"{p.name}:{ln_no} cue >= 32 chars: {cue}")
            if cue.lower().startswith("mbac_"):
                has_mbac_cue = True
                if not (EXTRA / "se/windemo_se" / f"{Path(cue).stem}.ogg").exists():
                    fail("VS_WIN", f"{p.name}:{ln_no} missing {Path(cue).stem}.ogg")
            elif cue != "silent.adx":
                has_aacc_cue = True
        if entry_count > 100:
            fail("VS_WIN", f"{p.name}: {entry_count} entries exceeds MBAA.exe 100-entry buffer")
        if p.name in ("ciel_win.txt", "arc_win.txt", "shiki_win.txt") and not (has_aacc_cue and has_mbac_cue):
            fail("VS_WIN", f"{p.name}: expected both AACC and MBAC cues in merged VS win table")
    for stem, opponent, cue in (("arc", 19, b"mbac_rw01_20.adx"),
                                ("miyako", 15, b"mbac_rw08_09.adx")):
        path = vs_dir / f"{stem}_win.txt"
        rows = legacy._parse_win_entries(path.read_bytes()) if path.is_file() else ()
        if not any(row[0] == opponent and not row[1] & 3 and row[3] == cue for row in rows):
            fail("VS_WIN", f"{path.name}: missing Re-ACT opponent-specific cue for {opponent}")
    print(f"5. VS merged win tables: {len(vs_files)} files verified (AACC + MBAC/Re-ACT, 0 Arcade-only leaks, all <= 100 entries)")


def check_tools():
    for src_file in sorted((MOD / "source/data").glob("*.json*")):
        if src_file.suffix not in (".json", ".jsonl"):
            continue
        txt = src_file.read_text("utf-8", errors="ignore")
        if "祸崇" in txt or "作崇" in txt:
            fail("LORE", f"{src_file.name} contains typo 祸崇/作崇 (should be 祸祟/作祟)")
    hk = HOOK_SOURCE
    submenu = hk.split("void __stdcall appendStorySubmenuPage(", 1)[1].split("appendSubmenuReturn(page)", 1)[0]
    order = re.findall(r"ui::display\(s->lang,ui::(\w+)Id\)", submenu)
    if order != ["STORY_MELTY", "STORY_REACT", "STORY_MBAC", "ARCADE_BOSS_RUSH",
                 "STORY_AACC", "STORY_DRAMA", "STORY_HEROINE12"]:
        fail("UI", f"Unexpected Story submenu order: {order}")
    for name, action in (("REACT", "ARCADE_REACT"), ("MBAC", "ARCADE_MBAC"), ("AACC", "ARCADE_MODE")):
        if f'addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_{name}Id), "{action}")' not in submenu:
            fail("UI", f"Wrong Story action for {name}")
    for sub in ("story_se", "windemo_se", "battle_se"):
        for ogg in (EXTRA / "se" / sub).glob("*.ogg"):
            if ogg.stat().st_size < 64 or not starts_with(ogg, b"OggS"):
                fail("VOICE_OGG", f"Invalid OGG {ogg.relative_to(EXTRA)}")
    cs_extra = EXTRA / "charaselect.txt"
    if not cs_extra.exists():
        fail("BOSS", "Missing extra/charaselect.txt")
    else:
        cs_txt = cs_extra.read_text("cp932", errors="replace")
        for needle in ("[CharaNo_026]", "File1 = DAMIEN", "[CharaNo_027]", "File1 = G_CHAOS", "GiantFlag = 1"):
            if needle not in cs_txt:
                fail("BOSS", f"extra/charaselect.txt missing {needle!r}")
    stock_0005 = archive_index(ROOT / "0005.p")
    for boss in ("damien", "g_chaos"):
        ha6 = EXTRA / f"data/{boss}.ha6"
        pat = EXTRA / f"data/{boss}.pat"
        cg = EXTRA / f"data/{boss}.cg"
        try:
            result = validate(ha6.read_bytes())
            print(f"   {ha6.name}: {result['patterns']} patterns, {result['F']} frames structurally validated")
        except (OSError, ValueError) as err:
            fail("BOSS", f"{ha6.name}: {err}")
        if not pat.exists() or struct.unpack_from("<II", pat.read_bytes(), 0) != (2, 0x01234567):
            fail("BOSS", f"Invalid or missing legacy PAni {pat.name}")
        if not cg.exists() or not starts_with(cg, b"BMP Cutter3"):
            fail("BOSS", f"Invalid or missing {cg.name}")
        for m in ("0", "1", "2", "9"):
            if not (EXTRA / f"data/{boss}_{m}.txt").exists() or not (EXTRA / f"data/{boss}_{m}_c.txt").exists():
                fail("BOSS", f"Missing {boss}_{m}.txt or {boss}_{m}_c.txt")
        se_list = EXTRA / f"data/{boss}_SeList.txt"
        if not se_list.exists():
            fail("BOSS", f"Missing {se_list.name}")
        else:
            for ln in se_list.read_text("cp932", errors="replace").splitlines():
                s = ln.split("//")[0].strip()
                if "=" in s:
                    cue = s.split("=", 1)[1].strip().lower()
                    if not (EXTRA / f"se/battle_se/{cue}.ogg").exists() and f"se/battle_se/{cue}.wav" not in stock_0005.entries:
                        fail("BOSS", f"{se_list.name}: missing battle SE {cue}")
    g_pal = EXTRA / "data/g_chaos.pal"
    if not g_pal.exists() or g_pal.stat().st_size != 4 + 64 * 1024:
        fail("BOSS", "Invalid or missing data/g_chaos.pal")
    for cid in (26, 27):
        for rel in (
            f"grp/gauge_aa/face/face{cid}_00.png",
            f"grp/gauge_aa/face/face{cid}_01.png",
            f"grp/cut/cut_{cid}00.png",
            f"grp/cut/cut_{cid}01.png",
            f"grp/win_aa/win_chara/win_chara_{cid}00.png",
            f"grp/vsdemo_aa/vs_cut/vs_cut{cid}.png",
        ):
            gp = EXTRA / rel
            if not gp.exists() or not starts_with(gp, b"\x89PNG\r\n\x1a\n"):
                fail("BOSS", f"Invalid or missing PNG {rel}")
    stock_0003 = archive_index(ROOT / "0003.p")
    stock_0004 = archive_index(ROOT / "0004.p")
    gbk_checks = [
        (f"zh/base::{name}", base_payload(stock_0004, name, "zh"), None)
        for name in sorted(stock_0004.entries)
        if name.startswith("information/jpn/") and name.endswith(".ini")
    ]
    expected_keys = {b"GAMETEXT_" + k.encode("ascii") for k in read_json(MOD / "source/data/gametext_zh.json")}
    examined = collections.Counter()
    gbk_checks.append(("zh/base::gametext.ini[Japanese]", base_payload(stock_0004, "gametext.ini", "zh"), "[Japanese]"))
    gbk_checks.append(("zh/base::grp/training/training.ini", base_payload(stock_0003, "grp/training/training.ini", "zh"), "NOCOMMENT"))
    for label, raw, mode in gbk_checks:
        section = None
        for lno, line in enumerate(raw.splitlines(), 1):
            st = line.strip()
            if mode == "[Japanese]":
                if st.startswith(b"[") and st.endswith(b"]"):
                    section = st.decode("ascii", "replace")
                    continue
                if section != mode or not st or st.startswith(b"//"):
                    continue
                key, sep, value = st.partition(b"=")
                if not sep or not value.strip():
                    fail("GBK_INI", f"{label}:L{lno} malformed or empty GameText entry")
                    continue
                examined[key.strip()] += 1
            if mode == "NOCOMMENT" and st.startswith(b"//"):
                continue
            try:
                line.decode("gbk")
            except UnicodeDecodeError as err:
                fail("GBK_INI", f"{label}:L{lno} invalid GBK: {err}")
                continue
            i = 0
            while i < len(line):
                b = line[i]
                if b >= 0x81 and i + 1 < len(line):
                    pair = line[i:i + 2]
                    # Preserve MBAA's native 0x814B control prefix before [SA:...] in netvsselectword.ini.
                    if 0x81 <= b <= 0xA0 and not (
                        label.endswith("netvsselectword.ini") and pair == b"\x81\x4b" and line[i + 2:i + 6] == b"[SA:"
                    ):
                        fail("GBK_INI", f"{label}:L{lno} stray Shift-JIS/0x81-0xA0 bytes {pair.hex()} ({pair.decode('cp932', 'replace')!r})")
                    i += 2
                elif b >= 0x80:
                    fail("GBK_INI", f"{label}:L{lno} stray high byte {b:#x}")
                    i += 1
                else:
                    i += 1
    if len(examined) != 134 or examined != collections.Counter(expected_keys):
        fail("GBK_INI", f"Expected 134 unique [Japanese] GameText keys, examined {len(examined)}, "
             f"missing {expected_keys - examined.keys()}, extra {examined.keys() - expected_keys}, "
             f"duplicates {[key for key, n in examined.items() if n > 1]}")
    print(f"6. Menu labels, {len(examined)} GameText keys, OGG headers, boss assets and runtime mappings verified")


def check_variant_stages():
    bglist_path = EXTRA / "bg/bglist.ini"
    if not bglist_path.is_file():
        fail("VARIANT_STAGE", "Missing extra/bg/bglist.ini")
        return
    bglist_raw = bglist_path.read_bytes()
    if bglist_raw.count(b"\n") != bglist_raw.count(b"\r\n"):
        fail("VARIANT_STAGE", "bg/bglist.ini contains bare LF line endings (MBAA INI parser requires CRLF)")
    seen_slots = []
    bg_sections = {}
    current_slot = None
    for line in bglist_raw.splitlines():
        body = line.split(b"//", 1)[0].strip()
        if not body:
            continue
        sec_match = re.fullmatch(rb"\[Bg_(\d+)\]", body)
        if sec_match:
            current_slot = int(sec_match[1])
            seen_slots.append(current_slot)
            bg_sections.setdefault(current_slot, {})
        elif current_slot is not None and b"=" in body:
            key, value = body.split(b"=", 1)
            bg_sections[current_slot][key.strip().decode("ascii", "replace")] = value.strip().decode("ascii", "replace")
    dup_slots = {k: v for k, v in collections.Counter(seen_slots).items() if v > 1}
    if dup_slots:
        fail("VARIANT_STAGE", f"Duplicate [Bg_NNN] sections in bg/bglist.ini: {dup_slots}")
    expected_slots = set(range(60)) | set(range(68, 85))
    actual_slots = set(seen_slots)
    if actual_slots != expected_slots:
        fail("VARIANT_STAGE",
             f"bg/bglist.ini slot set mismatch (extra={sorted(actual_slots - expected_slots)}, "
             f"missing={sorted(expected_slots - actual_slots)})")
    if "DataFile" in bg_sections.get(0, {}):
        fail("VARIANT_STAGE", "bg/bglist.ini [Bg_000] must not define DataFile")
    bg68_df = bg_sections.get(68, {}).get("DataFile")
    if bg68_df != "bg00":
        fail("VARIANT_STAGE", f"bg/bglist.ini [Bg_068] DataFile should be 'bg00', got {bg68_df!r}")
    for slot, cfg in sorted(bg_sections.items()):
        datafile = cfg.get("DataFile")
        if datafile is not None and len(datafile.encode("ascii")) >= 32:
            fail("VARIANT_STAGE", f"bg/bglist.ini [Bg_{slot:03}] DataFile length >= 32 bytes: {datafile!r}")
    for slot, (datafile, _kind, _rel, _bgm, _color) in sorted(VARIANT_STAGES.items()):
        actual_df = bg_sections.get(slot, {}).get("DataFile")
        if actual_df != datafile:
            fail("VARIANT_STAGE",
                 f"bg/bglist.ini [Bg_{slot:03}] DataFile expected {datafile!r}, "
                 f"got {actual_df!r}")
    bg58 = bg_sections.get(58, {})
    if bg58.get("DataFile") != "bg58" or bg58.get("IsGiantStage") != "1":
        fail("VARIANT_STAGE", "Boss Rush stage [Bg_058] configuration altered in bg/bglist.ini")
    for br_table in ("boss_rash_table.txt", "shiki_boss_table.txt"):
        br_path = EXTRA / "boss_rush/scripts" / br_table
        if br_path.is_file() and not re.search(rb"(?m)^[ \t]*16,[ \t]*58,", br_path.read_bytes()):
            fail("VARIANT_STAGE", f"Boss Rush table {br_table} lost expected 16,58 boss row")

    stock_0000 = archive_index(ROOT / "0000.p")
    bg00_sha = "861766c17361e500791173876dbdebdd6446beb855971e86bf2a2e15e574e928"
    if "bg/bg00.dat" not in stock_0000.entries:
        fail("VARIANT_STAGE", "Stock 0000.p missing bg/bg00.dat")
    elif sha256(stock_0000.read("bg/bg00.dat")).hexdigest() != bg00_sha:
        fail("VARIANT_STAGE", "Stock 0000.p bg/bg00.dat SHA-256 mismatch")

    for slot, (datafile, kind, rel, _bgm, _color) in sorted(VARIANT_STAGES.items()):
        if kind == "0000.p":
            if rel not in stock_0000.entries:
                fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) missing {rel} in 0000.p")
                continue
            raw = stock_0000.read(rel)
        elif kind == "arcade_stages":
            dat_path = EXTRA / "arcade_stages" / rel
            if not dat_path.is_file():
                fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) missing {dat_path.relative_to(EXTRA)}")
                continue
            raw = dat_path.read_bytes()
        else:
            dat_path = EXTRA / rel
            if not dat_path.is_file():
                fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) missing {dat_path.relative_to(EXTRA)}")
                continue
            raw = dat_path.read_bytes()
        if len(raw) < 64 or raw[:16].rstrip(b"\0") != b"bgmake":
            fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) invalid bgmake magic")
            continue
        ver, pat_off, pat_sz, cg_off, cg_sz = struct.unpack_from("<5I", raw, 16)
        if (ver != 1 or pat_off < 64 or pat_off + pat_sz > cg_off
                or cg_off + cg_sz > len(raw) or cg_off + 11 > len(raw)):
            fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) invalid bgmake v1 header")
        elif raw[cg_off:cg_off + 11] != b"BMP Cutter3":
            fail("VARIANT_STAGE", f"Slot {slot} ({datafile}) missing BMP Cutter3 CG magic at {cg_off}")
    bg28_info = EXTRA / "arcade_stages/mbac/bg/bg28info.txt"
    if not bg28_info.is_file() or b"[Data]" not in bg28_info.read_bytes():
        fail("VARIANT_STAGE", "Slot 69 (ac28) missing or invalid arcade_stages/mbac/bg/bg28info.txt")

    variant_ui_specs = (
        ("grp/bgselect/stsel_view/chr_stsel_view{:02}.dds", (256, 96)),
        ("grp/bgselect/stsel_jp/chr_stsel_jp{:02}.dds", (256, 32)),
        ("grp/bgselect/stsel_en/chr_stsel_en{:02}.dds", (256, 32)),
        ("grp/nextstage_aa/info_bg/map_infobg{:02}.dds", (256, 128)),
        ("grp/nextstage_aa/bg_name/map_bg00{:02}.dds", (512, 32)),
        ("grp/nextstage_aa/bg_name/map_bg01{:02}.dds", (256, 32)),
        ("grp/nextstage_aa/bg_name/map_bg02{:02}.png", (128, 16)),
    )
    for slot in sorted(VARIANT_STAGES):
        for fmt, expected_size in variant_ui_specs:
            rel = fmt.format(slot)
            ui_path = EXTRA / rel
            if not ui_path.is_file():
                fail("VARIANT_UI", f"Missing {rel}")
                continue
            try:
                img = opening(ui_path.read_bytes())
            except (OSError, ValueError) as err:
                fail("VARIANT_UI", f"Unreadable {rel}: {err}")
                continue
            if img.size != expected_size or not img.getbbox():
                fail("VARIANT_UI", f"Invalid {rel}: size={img.size}, expected={expected_size}, bbox={img.getbbox()}")
    view68_path = EXTRA / "grp/bgselect/stsel_view/chr_stsel_view68.dds"
    if view68_path.is_file():
        view68_raw = view68_path.read_bytes()
        for other in (14, 15):
            other_path = EXTRA / f"grp/bgselect/stsel_view/chr_stsel_view{other:02}.dds"
            if not other_path.is_file():
                fail("VARIANT_UI", f"Missing chr_stsel_view{other:02}.dds for view68 uniqueness check")
            elif view68_raw == other_path.read_bytes():
                fail("VARIANT_UI", f"chr_stsel_view68.dds bytes match chr_stsel_view{other:02}.dds")

    roundcall_slots = (11, 14, 15, 33, 57, 59, *range(68, 85))
    for slot in roundcall_slots:
        rel = f"grp/roundcall_aa/round/rd_stage/rd_st{slot:02}.bmp"
        rd_path = EXTRA / rel
        if not rd_path.is_file():
            fail("VARIANT_ROUNDCALL", f"Missing {rel}")
            continue
        raw = rd_path.read_bytes()
        try:
            _rd_img, offset = open_bmp(raw, 256, 16, "RGBA")
        except ValueError as err:
            fail("VARIANT_ROUNDCALL", f"Invalid 256x16 32-bit BGRA BMP {rel}: {err}")
            continue
        raw_alpha = raw[offset + 3:offset + 256 * 16 * 4:4]
        nonzero_alpha = sum(1 for value in raw_alpha if value > 0)
        if nonzero_alpha <= 50:
            fail("VARIANT_ROUNDCALL", f"{rel} has trivial raw alpha ({nonzero_alpha} <= 50 non-zero pixels)")

    exe_path = ROOT / "MBAA.exe"
    if exe_path.is_file():
        image = host_image()
        _, hook_rvas = hook_declarations()
        stage_hooks = (
            ("kRandomStageLimit", 0x104C0D, bytes.fromhex("42 83 FA 64 7C BD")),
            ("kStageCursorFilter", 0x0E2968, bytes.fromhex("75 1F 83 FF FF 74 3C")),
            ("kCommitStageCalls", 0x0860F8, bytes.fromhex("E8 03 37 01 00")),
        )
        for name, rva, expected in stage_hooks:
            if image[rva:rva + len(expected)] != expected:
                fail("VARIANT_HOOK", f"Stock MBAA.exe bytes mismatch for {name} at {hex(rva)}")
            if rva not in hook_rvas(name):
                fail("VARIANT_HOOK", f"source/runtime/hook.cpp missing {name} at {hex(rva)}")

    # Verify active v2 catalog resolves stage select (stsel_en/stsel_jp/stsel_view) and NextStage
    # banners across all 77 stage slots, 5 stage modes (incl. Training & VS), and all 3 locales,
    # plus trilingual g_chaos.pat separation and MBAC/Re-ACT ed_chabg98 backdrop routing.
    stock_0003 = archive_index(ROOT / "0003.p")
    for mode in ("base", "vs", "mbac", "react", "boss_rush"):
        for lang in ("jpn", "eng", "zh"):
            for slot in (*range(60), *range(68, 85)):
                for key in (f"grp/bgselect/stsel_en/chr_stsel_en{slot:02}.dds",
                            f"grp/bgselect/stsel_view/chr_stsel_view{slot:02}.dds"):
                    r = resolve(CATALOG, mode, lang, key)
                    if r.action == "stock" and key not in stock_0003.entries:
                        fail("STAGE_SELECT", f"Missing {key} in {mode}/{lang}")
                if lang != "eng":
                    jp_key = f"grp/bgselect/stsel_jp/chr_stsel_jp{slot:02}.dds"
                    r = resolve(CATALOG, mode, lang, jp_key)
                    if r.action == "stock" and jp_key not in stock_0003.entries:
                        fail("STAGE_SELECT", f"Missing {jp_key} in {mode}/{lang}")
                if slot != 0:
                    for key in (f"grp/nextstage_aa/bg_name/map_bg00{slot:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg01{slot:02}.dds",
                                f"grp/nextstage_aa/bg_name/map_bg02{slot:02}.png"):
                        r = resolve(CATALOG, mode, lang, key)
                        if r.action == "stock" and key not in stock_0003.entries:
                            fail("NEXT_STAGE", f"Missing {key} in {mode}/{lang}")
    if "common/mbac/data/g_chaos.pat" in CATALOG.by_id:
        fail("G_CHAOS", "common/mbac/data/g_chaos.pat must not exist; split per locale")
    g_chaos_digests = set()
    for lang in ("jpn", "eng", "zh"):
        r = resolve(CATALOG, "mbac", lang, "data/g_chaos.pat")
        expected_rel = f"{lang}/mbac/data/g_chaos.pat"
        if r.action != "override" or r.rel_path != expected_rel:
            fail("G_CHAOS", f"mbac/{lang} data/g_chaos.pat resolved to {r}")
        else:
            g_chaos_digests.add(CATALOG.by_id[expected_rel].sha256)
    if len(g_chaos_digests) != 3:
        fail("G_CHAOS", f"Expected 3 distinct trilingual g_chaos.pat hashes, got {len(g_chaos_digests)}")
    for mode in ("mbac", "react"):
        for lang in ("jpn", "eng", "zh"):
            for leaf in ("ed_chabg98_00.dds", "ed_chabg98a_00.dds"):
                if resolve(CATALOG, mode, lang, f"grp/ending/ed_bg/{leaf}").action != "override":
                    fail("ED_BG98", f"Missing {leaf} route in {mode}/{lang}")
    print(f"7. Variant stages: {len(VARIANT_STAGES)} slots (68-84), {len(VARIANT_STAGES) * len(variant_ui_specs)} UI assets, "
          f"{len(roundcall_slots)} roundcall banners, 3 stage hooks, 77x5x3 stage routes, and trilingual g_chaos.pat verified")


def main():
    global ROOT, CATALOG, RELEASE, EXTRA, DLL
    parser = ArgumentParser(description=__doc__)
    parser.add_argument("--staged", action="store_true", help="Test local build with stock Steam archives")
    parser.add_argument("--game", type=Path, help="Directory containing the stock MBAA.exe and archives")
    parser.add_argument("--drama-native", type=Path, help="Also run the compiled Drama stage and rendering checks")
    args = parser.parse_args()
    ROOT = args.game.resolve() if args.game else (Path.cwd() if (Path.cwd() / "MBAA.exe").is_file() else GAME)
    runtime = STAGE if args.staged else ROOT / "MBAACC_CN"
    CATALOG = verify_release(runtime, ROOT)
    check_stock(CATALOG)
    RELEASE = runtime / "releases" / CATALOG.rev
    # v1 art, loose scripts and shadow packs are authoring fixtures only.
    EXTRA = MOD / "extra"
    DLL = MOD / "bin/dinput8.dll" if args.staged else ROOT / "dinput8.dll"
    print(f"=== MBAACC_CN Full Offline Regression Suite: {RELEASE} ===")
    check_exe_and_hooks()
    check_aacc_scripts()
    validate_arcades(CATALOG, lambda rel: (RELEASE / rel).read_bytes())
    print("=== Project shadow and legacy asset diagnostics (with active AACC routes) ===")
    check_shadow_packs()
    check_dds_and_ui_pngs()
    check_story_resource_mappings()
    check_bgm_and_ops()
    check_legacy_scripts()
    check_tools()
    check_variant_stages()
    if args.drama_native and not ERRORS:
        # The native verifier maps the verified PE as an image resource. Keep its inputs local.
        with TemporaryDirectory() as work:
            host = Path(work) / "MBAA.exe"
            host.write_bytes(host_bytes())
            subprocess.run([args.drama_native.resolve(), RELEASE, MOD / ".build/drama/previews", host],
                           check=True)
    print("===============================================")
    if ERRORS:
        print(f"FAILED ({len(ERRORS)} errors):")
        for e in ERRORS[:30]:
            print("  X", e)
        sys.exit(1)
    print("ALL OFFLINE REGRESSION CHECKS PASSED (0 errors).")


if __name__ == "__main__":
    main()
