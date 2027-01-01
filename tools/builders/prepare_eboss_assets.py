"""Build the local Eclipse / giant-boss layer without publishing a release.

Run with python -B tools/builders/prepare_eboss_assets.py. The only writes
are the payloads and manifest in .build/work/eboss_v2. The manifest uses
private eboss/<host key> aliases, resolved only by an authorized session.
TAG keeps its existing tag/data namespace. A release builder already
registering TAG should verify those bytes and register each path only once.
"""
from __future__ import annotations

import argparse
from collections import Counter
from configparser import ConfigParser
from functools import lru_cache
import json
from pathlib import Path
import re
import sys

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

from asset_io import default_game_dir, read_unique_json, relative_files, require, sha256_bytes as digest, sha256_file
from encoding_session import installed_encoding
from catalog import ActivePointer, Catalog, LOCALES, MODES, atomic_write, normalize_path, resolve
from command_textures import open_bmp, save_bmp
from filepac import FilePac
from legacy_stories import _parse_win_entries
import story
import tag_ha6
from textures import CHINESE_FACE, encoded, opening
from trilang_legacy_arcades import (CONTENT, NEW_LANGS, BitmapText, WinFont, localized_art, read_hashed_json)
import ui_textures


# --- Constants & Asset Registry ---

STEAM = default_game_dir()
STAGE = ROOT / ".build/stage/v2_release"
OUTPUT = ROOT / ".build/work/eboss_v2"
MANIFEST = "eboss_v2_manifest.json"
CSS = "grp/c_sel_aa/"
WIN = "grp/win_aa/"
COMMAND = "grp/command/"
CARDS = "grp/vsdemo_aa/vs_command/"
BOSSES = {16: ("g_akiha", (9,)), 27: ("g_chaos", (0, 1, 2, 9)), 32: ("hermes", (0, 9))}
NAMES = {16: ("G秋葉", "G-AKIHA", "G秋叶"), 27: ("黒G666", "BLACK G666", "黑G666")}
LEGACY_TAG = ("hisui_0", "hisui_1", "p_ciel", "ries", "roa", "ryougi", "s_akiha", "p_arc")


class Assets:
    def __init__(self, game, release):
        self.battle = FilePac(game / "0002.p")
        self.graphics = FilePac(game / "0003.p")
        self.scripts = FilePac(game / "0007.p")
        self.release = release
        manifest = read_unique_json(release / "manifest.json")
        self.stock_hashes = manifest["stock_hashes"]
        self.records = {r["rel_path"]: r for r in manifest["files"]}
        self.codec = installed_encoding(game)
        self.win_font = WinFont(game)
        self.input_hashes = {}
        for leaf, raw in self.codec.font_files.items():
            require(raw == self.staged("zh/base/" + leaf), f"Frozen ZH font mismatch: {leaf}")
        self.files = {}
        self.routes = set()
        self.audit = {}
        self.art_inputs = {}
        self.codecs = {lang: BitmapText(lang, self.art_inputs) for lang in NEW_LANGS}
        self.texts = {lang: read_hashed_json(CONTENT / lang / "base/eboss.json", self.art_inputs)
                      for lang in NEW_LANGS}

    def staged(self, rel):
        raw = (self.release / rel).read_bytes()
        record = self.records[rel]
        require(record["bytes"] == len(raw) and record["sha256"] == digest(raw), rel)
        self.input_hashes[rel] = record["sha256"]
        return raw

    def add(self, lang, local, data, *, encoding="binary", aliases=(), tag=False):
        prefix = "tag/" if tag else "eboss/"
        path = f"{lang}/base/{prefix}{local}"
        keys = sorted({prefix + name for name in (aliases or [local])})
        require(data and path not in self.files and path == normalize_path(path), path)
        for key in keys:
            require(key == normalize_path(key) and (lang, key) not in self.routes, key)
            self.routes.add((lang, key))
        row = dict(rel_path=path, route_keys=keys, bytes=len(data), sha256=digest(data),
                   allowed_modes=["base"] if tag else ["base", "vs"], encoding=encoding)
        self.files[path] = row, data

    def localized(self, lang, folder, leaf, raw, *, encoding="binary", victory=False):
        # Physical locale layer supplies language. Both native directories
        # may be requested, plus story/battle/vs during a result transition.
        aliases = ("jpn", "eng", "vs") if victory else ("jpn", "eng")
        self.add(lang, folder + leaf, raw, encoding=encoding,
                 aliases=[folder + slot + "/" + leaf for slot in aliases])

    def png(self, lang, local, image):
        data = encoded(image, "PNG")
        require(opening(data).tobytes() == image.tobytes(), local)
        self.add(lang, local, data)

    def verify_routes(self, game):
        """Exercise the actual v2 resolver in memory, without staging anything."""
        from release_assembler import Assembler
        assembly = Assembler(game, retain_payloads=False)
        for row, data in self.files.values():
            assembly.add(row["rel_path"], data, row["route_keys"],
                         consumers=row["allowed_modes"], encoding=row["encoding"])
        catalog = Catalog.build([r for r, _ in assembly.payloads.values()], assembly.routes, self.stock_hashes)
        checks = 0
        for row, _ in self.files.values():
            layer = row["rel_path"].split("/")[0]
            for key in row["route_keys"]:
                for lang in LOCALES if layer == "common" else (layer,):
                    for mode in MODES:
                        entry = resolve(catalog, mode, lang, key)
                        if mode in row["allowed_modes"]:
                            require(entry.rel_path == row["rel_path"], (mode, lang, key))
                        else:
                            require(entry.action == "stock", (mode, lang, key))
                        # The layer itself must never claim an ordinary unprefixed key.
                        require(resolve(catalog, mode, lang, key.split("/", 1)[1]).action == "stock", key)
                        checks += 1
        self.audit["private_route_checks"] = checks
        print(f"{checks} private route checks and {checks} unprefixed negative controls")

    def write(self):
        rows = [self.files[k][0] for k in sorted(self.files)]
        manifest = dict(schema=2, asset_count=len(rows), files=rows,
                        staged_inputs=self.input_hashes, localized_inputs=self.art_inputs, verification=self.audit)
        raw = (json.dumps(manifest, sort_keys=True, ensure_ascii=False, indent=2, allow_nan=False) + "\n").encode()
        unexpected = relative_files(OUTPUT)
        unexpected -= {*self.files, MANIFEST}
        require(not unexpected, f"Unmanaged files in {OUTPUT}: {sorted(unexpected)}")
        for record in rows:
            rel = record["rel_path"]
            atomic_write(OUTPUT / rel, self.files[rel][1])
        atomic_write(OUTPUT / MANIFEST, raw)
        print(f"{len(rows)} assets, {sum(r['bytes'] for r in rows)} bytes")
        print(f"{OUTPUT / MANIFEST}  SHA-256 {digest(raw)}")


# --- TAG & Boss Command Profiles ---

def build_tags(a):
    chaos = a.staged("common/mbac/data/g_chaos.ha6")
    require(tag_ha6.fixed_g_chaos(chaos) == chaos, "Staged G666 must already carry the KO repair")
    files = tag_ha6.build_tag_ha6_overrides(a.battle, chaos)
    require(len(files) == 11, "TAG set must include 8 legacy and 3 giant files")
    for name in LEGACY_TAG:
        leaf = name + ".ha6"
        require(files[leaf] == a.staged("common/base/tag/data/" + leaf), f"Changed legacy TAG: {leaf}")
    legacy_set = set(LEGACY_TAG)
    audit = {}
    with a.battle.batch_reader() as read_battle:
        for leaf, output in files.items():
            raw = chaos if leaf == "g_chaos.ha6" else read_battle("data/" + leaf)
            h, size, old = tag_ha6._split_ha6(raw)
            h2, size2, new = tag_ha6._split_ha6(output)
            changed = {241} if leaf in ("hisui_0.ha6", "hisui_1.ha6") else {990, 991}
            keep = {i: v for i, v in old if i not in changed}
            require((h, size) == (h2, size2) and keep == {i: v for i, v in new if i not in changed}, leaf)
            added = [(i, v) for i, v in new if i in changed]
            added_map = dict(added)
            require(added_map.keys() == changed, leaf)
            tag_ha6._validate_synth_patterns(h, size, added)
            audit[leaf] = {"unchanged_patterns": len(keep)}
            if leaf[:-4] not in legacy_set:
                inc, out = added_map[990], added_map[991]
                for body in (inc, out):
                    require(not any(k in body for k in (b"ATST", b"HRAT", b"IFST", b"EFST", b"AFJP")), leaf)
                incoming, outgoing = map(tag_ha6._parse_pattern_frames, (inc, out))
                require(len(incoming) >= 3 and all(fr["hurt"] for fr in incoming)
                        and b"ASVX" in inc.split(b"FSTR")[-1], leaf)
                require(len(outgoing) >= 4 and all(not fr["hurt"] for fr in outgoing)
                        and out.count(b"ASV0") == 1 and b"ASV0" in out.split(b"FSTR")[1]
                        and out.count(b"ASS1") == len(outgoing) - 2 and out.count(b"ASVX") == 2, leaf)
                audit[leaf].update(frames=[len(incoming), len(outgoing)],
                                   ticks=[sum(f["dur"] for f in frames) for frames in (incoming, outgoing)])
            a.add("common", "data/" + leaf, output, tag=True)
    a.audit["tag"] = audit
    print("TAG 11/11 round-trips, 8/8 stock release matches, G666 spread 1 repaired / 0 old")
    return chaos


def parse_commands(raw):
    rows = {}
    for line in raw.splitlines():
        fields = line.partition(b"//")[0].split()
        if not fields:
            continue
        if fields[0] == b"END":
            return rows
        require(len(fields) == 9 and fields[0].isdigit(), line)
        number = int(fields[0])
        require(number not in rows, line)
        rows[number] = fields
    raise ValueError("No command terminator")


DEMOS = {
    16: {200: (b"028A", 44), 201: (b"028B", 45), 202: (b"028C", 52)},
    32: {4: (b"63214B", 50), 5: (b"63214C", 52), 6: (b"63214A", 45)},
}


def sanitize(raw, demos):
    # Never delete a row. Clear every posture/cancel bit and redirect the
    # disabled row to idle, even for a direct CPU index. Keep byte offsets.
    before = parse_commands(raw)
    lines = raw.splitlines(keepends=True)
    edited = set()
    for i, line in enumerate(lines):
        fields = list(re.finditer(rb"\S+", line.partition(b"//")[0]))
        if not fields:
            continue
        if fields[0][0] == b"END":
            break
        number = int(fields[0][0])
        if number not in demos:
            continue
        require((fields[1][0], int(fields[4][0])) == demos[number], line)
        buf = bytearray(line)
        for j in (2, 3, 4):
            left, right = fields[j].span()
            buf[left:right] = b"0" * (right - left)
        lines[i] = bytes(buf)
        edited.add(number)
    output = b"".join(lines)
    after = parse_commands(output)
    require(edited == demos.keys() and list(before) == list(after) and len(raw) == len(output),
            "Demo command table changed")
    for number, fields in before.items():
        if number in demos:
            require(all(int(x) == 0 for x in after[number][2:5]), number)
        else:
            require(fields == after[number], number)
    return output


def check_project(pack, raw):
    doc = ConfigParser(inline_comment_prefixes=("//",))
    doc.read_string(raw.decode("cp932"))
    deps = []
    for section in ("DataFile", "BmpcutFile", "PAniFile"):
        for i in range(int(doc[section]["FileNum"])):
            key = "data/" + doc[section][f"File{i:02}"].lower()
            require(pack.entries[key].size > 0, key)
            if key.endswith(".ha6"):
                tag_ha6._split_ha6(pack.read(key))
            deps.append(key)
    return deps


def build_profiles(a, chaos):
    chars = a.staged("common/base/charaselect.txt").decode("cp932")
    profiles = {}
    for cid in ui_textures.SELECT_IDS:
        if cid in (30, 51, 32):
            continue
        block = re.search(rf"(?m)^\[CharaNo_{cid:03}\]([^\[]+)", chars)[1]
        fields = re.findall(r"(?m)^\s*File[12]\s*=\s*(\w+)", block)
        require(len(fields) == 2, cid)
        profiles[cid] = [s.lower() for s in fields if s != "0"]
    # Steam File2 for 034 really is NECO_P. No neco_m_0 pair exists.
    require(len(profiles) == 29 and profiles[4] == ["hisui", "kohaku"]
            and profiles[34] == ["m_hisui_m", "neco_p"]
            and profiles[35] == ["kohaku_m", "m_hisui_p"], profiles)
    stems = sorted({stem for names in profiles.values() for stem in names})
    require(len(stems) == 30, stems)
    result = {}
    with a.battle.batch() as pack:
        for stem in stems:
            project = pack.read(f"data/{stem}_0.txt")
            commands = pack.read(f"data/{stem}_0_c.txt")
            deps = check_project(pack, project)
            require(not any("_9." in dep for dep in deps) and b"END" in commands, stem)
            # ProjectName and all file references are the verified C project.
            # Only the lookup key changes. Do not consume partial native _9 files.
            a.add("common", f"data/{stem}_9.txt", project, encoding="cp932")
            a.add("common", f"data/{stem}_9_c.txt", commands, encoding="cp932")
        for stem in ("ries", "p_arc", "p_arc_d"):
            require(all(f"data/{stem}_9{s}.txt" in pack.entries for s in ("", "_c")), stem)
        hermes = pack.read("data/hermes_0.txt")
        require(check_project(pack, hermes) == ["data/hermes.ha6", "data/hermes.cg", "data/hermes.pat"], "Hermes")
        a.add("common", "data/hermes_9.txt", hermes, encoding="cp932")
        for cid, (stem, moons) in BOSSES.items():
            if cid == 27:
                raw = a.staged("common/mbac/data/g_chaos_0_c.txt")
                for moon in moons:
                    require(raw == a.staged(f"common/mbac/data/g_chaos_{moon}_c.txt"), moon)
                base = chaos
            else:
                raw = sanitize(pack.read(f"data/{stem}_{moons[0]}_c.txt"), DEMOS[cid])
                for moon in moons:
                    a.add("common", f"data/{stem}_{moon}_c.txt", raw, encoding="cp932")
                base = pack.read(f"data/{stem}.ha6")
            pats = dict(tag_ha6._split_ha6(base)[2])
            active = {k: v for k, v in parse_commands(raw).items() if int(v[2][-3:])}
            for fields in active.values():
                require(tag_ha6._parse_pattern_frames(pats[int(fields[4])]), fields)
            result[cid] = active
    counts = {cid: len(rows) for cid, rows in result.items()}
    require(counts == {16: 11, 27: 26, 32: 8}, counts)
    a.audit.update(eclipse_profiles=profiles, active_commands=counts)
    print("29 C-to-E profiles, 30 independent stems, 64 private data files, 45 active boss command rows")
    return result


# --- CSS Icons, Badges, Portraits & Nameplates ---

def unchanged_outside(before, after, boxes):
    check = after.copy()
    for box in boxes:
        check.paste(before.crop(box), box)
    require(check.tobytes() == before.tobytes(), f"Unexpected pixels outside {boxes}")


def grayscale(rgb):
    # Native CSS grey is half HSL lightness, truncated, even on the border.
    colors = np.asarray(rgb, dtype=np.uint16)[:, :, :3]
    gray = ((colors.min(2) + colors.max(2)) // 4).astype(np.uint8)
    return Image.fromarray(gray).convert("RGBA")


def icons(a):
    sheets = [opening(a.graphics.read(CSS + f"csel_icon0{i}.png")) for i in range(2)]
    require(all(s.size == (512, 512) for s in sheets), "Icon sheet size")
    mask = np.asarray(sheets[0])[:, :, 3] != 0
    require(np.array_equal(np.asarray(grayscale(sheets[0]))[mask], np.asarray(sheets[1])[mask]),
            "Stock gray conversion changed")
    raw = a.staged("common/mbac/grp/nextstage_aa/face/map_c27.dds")
    require(raw[84:88] == b"DXT2", "Expected premultiplied map sprite")
    donor = opening(raw)
    face = Image.frombytes("RGBa", donor.size, donor.tobytes()).convert("RGBA")
    tiles = {}
    for box, window, border in (
        ((295, 203, 329, 245), (118, 57, 166, 117), 1),
        ((289, 453, 335, 507), (115, 53, 169, 117), 2),
    ):
        x0, y0, x1, y1 = box
        size = x1 - x0, y1 - y0
        # Composite the hair edges against the adjacent blue placeholder,
        # with a single black keyline or two-pixel translucent white frame.
        tile = sheets[0].crop((x0 - 48, y0, x1 - 48, y1))
        tile.alpha_composite(face.crop(window).resize(size, Image.Resampling.LANCZOS))
        overlay = Image.new("RGBA", size)
        ImageDraw.Draw(overlay).rectangle((0, 0, size[0]-1, size[1]-1),
                                         outline=(0, 0, 0, 255) if border == 1 else (255, 255, 255, 136),
                                         width=border)
        tile.alpha_composite(overlay)
        require(tile.getchannel("A").getextrema() == (255, 255), box)
        tiles[box] = tile
    for i, stock in enumerate(sheets):
        image = stock.copy()
        for box, tile in tiles.items():
            require(stock.crop(box).getbbox() is None, box)
            image.paste(grayscale(tile) if i else tile, box)
        unchanged_outside(stock, image, tiles)
        a.png("common", CSS + f"csel_icon0{i}.png", image)


def badges(a):
    key = CSS + "csel_cursor00.png"
    stock = opening(a.graphics.read(key))
    orb = opening(a.graphics.read(CSS + "csel_style00.png")).crop((368, 128, 400, 160))
    # The native dark disc is 24px across in a 32px source. Its 40px
    # confirmation counterpart sits at +8,+8 within the 56px cell.
    require(stock.size == (512, 512) and stock.crop((0, 288, 56, 344)).getbbox() == (8, 8, 48, 48),
            "Cursor badge reference")
    disc = Image.new("RGBA", (56, 56))
    disc.alpha_composite(orb.resize((54, 54), Image.Resampling.LANCZOS), (1, 1))
    aura = Image.new("RGBA", (56, 56), (72, 72, 255))
    aura.putalpha(disc.getchannel("A").filter(ImageFilter.GaussianBlur(3.0)))
    rim = disc.getchannel("B").point(lambda v: min(255, v * 3))
    bright = Image.merge("RGBA", (rim.point(lambda v: v * 0.35), rim.point(lambda v: v * 0.55),
                                  rim, disc.getchannel("A")))
    aura.alpha_composite(bright)
    image = stock.copy()
    boxes = [(336, 288, 392, 344), (392, 288, 448, 344)]
    counts = []
    for box, tile in zip(boxes, (disc, aura)):
        require(stock.crop(box).getbbox() is None, box)
        image.paste(tile, box)
        counts.append(int(np.count_nonzero(np.asarray(image.crop(box))[:, :, 3])))
    require(counts[1] > counts[0] > 1000, counts)
    unchanged_outside(stock, image, boxes)
    a.audit["badge_alpha_pixels"] = counts
    a.png("common", key, image)


def red_flash(portrait):
    # Exact stock quantization: invert floor(HSL lightness), round to
    # the nearest fifth, store two red units per step. Preserve padding.
    frame = np.array(portrait)
    rgb = frame[:, :, :3].astype(np.uint16)
    light = (rgb.min(2) + rgb.max(2)) // 2
    padding = np.all(frame == (255, 255, 255, 0), axis=2)
    frame[:, :, 0] = 2 * ((255 - light + 2) // 5)
    frame[:, :, 1:3] = 0
    frame[padding] = (255, 255, 255, 0)
    return Image.fromarray(frame)


def portraits(a):
    with a.graphics.batch_reader() as read_gfx:
        for cid in (3, 25, 32):
            src = opening(read_gfx(WIN + f"win_chara/win_chara_{cid:02}00.png"))
            dst = opening(read_gfx(WIN + f"win_chara_red/win_charar_{cid:02}00.png"))
            require(red_flash(src).tobytes() == dst.tobytes(), f"WinDemo flash mismatch: {cid}")
        cat_ref = opening(read_gfx(CSS + "chara/csel_c25.png")).getbbox()
        giant_ref = opening(read_gfx(CSS + "chara/csel_c32.png")).getbbox()
    black = opening(a.staged("common/mbac/" + WIN + "win_chara/win_chara_2700.png"))
    red = red_flash(black)
    require(black.getchannel("A").tobytes() == red.getchannel("A").tobytes(), "WinDemo flash alpha")
    a.png("common", WIN + "win_chara_red/win_charar_2700.png", red)

    akiha = opening(a.staged("common/base/" + WIN + "win_chara/win_chara_1600.png"))
    cat = opening(a.staged("common/mbac/grp/vsdemo_aa/vs_cut/vs_cut27.png"))
    require(cat_ref == (153, 255, 312, 465) and giant_ref == (132, 45, 336, 481), "CSS baselines")
    large = Image.new("RGBA", (512, 512))
    # Keep the face in the shared 208..336 crop. Feather the cropped
    # crown and waist of the upper-body illustration at the canvas edges.
    bust = akiha.resize((448, 448), Image.Resampling.LANCZOS)
    y = np.arange(bust.height)
    taper = np.minimum(1.0, np.minimum(y / 11, (bust.height - y) / 30))
    alpha = np.asarray(bust.getchannel("A")) * (taper**2 * (3 - 2*taper))[:, None]
    bust.putalpha(Image.fromarray(np.rint(alpha).astype(np.uint8)))
    large.alpha_composite(bust, (-32, giant_ref[3] - bust.height))
    small = Image.new("RGBA", (512, 512))
    cat = cat.crop(cat.getbbox())
    height = cat_ref[3] - cat_ref[1]
    width = round(height * cat.width / cat.height)
    small.alpha_composite(cat.resize((width, height), Image.Resampling.LANCZOS),
                          ((cat_ref[0] + cat_ref[2] - width) // 2, cat_ref[1]))
    require(large.getbbox()[3] == giant_ref[3] and small.getbbox()[3] == cat_ref[3],
            "CSS standing baselines")
    for cid, image in ((16, large), (27, small)):
        require(image.crop((208, 0, 336, 512)).getbbox(), cid)
        a.png("common", CSS + f"chara/csel_c{cid}.png", image)
    a.audit["portrait_bounds"] = [large.getbbox(), small.getbbox()]


@lru_cache(maxsize=128)
def lettering(text, lang, width, height, edge, *, purple=False, slant=0.2, aspect=1.0):
    # Render to a tight ink box at 4x. Cap the *resulting* outline so
    # neither italics nor the antialiasing fringe crosses a native UV.
    if lang == "zh":
        font = ui_textures.face(690, False)
    else:
        font = ui_textures.fixed_font(CHINESE_FACE.with_name(
            "YuGothB.ttc" if lang == "jpn" else "arialbd.ttf"), 84)
    x0, y0, x1, y1 = font.getbbox(text)
    mask = Image.new("L", (x1-x0, y1-y0))
    ImageDraw.Draw(mask).text((-x0, -y0), text, font=font, fill=255)
    mask = mask.crop(mask.getbbox())
    pad = edge + int(purple)
    skew = round(slant * height)
    w = min(width - 2*pad - skew, round(height * mask.width / mask.height * aspect))
    mask = mask.resize((4*w, 4*height), Image.Resampling.LANCZOS)
    if skew:
        mask = mask.transform((4*(w+skew), 4*height), Image.Transform.AFFINE,
                              (1, slant, -4*skew, 0, 1, 0), Image.Resampling.BICUBIC)
    size = w + skew + 2*pad, height + 2*pad
    fill = Image.new("L", (size[0]*4, size[1]*4))
    fill.paste(mask, (4*pad, 4*pad))
    stroke = fill.filter(ImageFilter.MaxFilter(8*edge + 1))
    if purple:
        stroke = stroke.filter(ImageFilter.GaussianBlur(2.5))
    alpha = stroke.resize(size, Image.Resampling.BOX)
    gray = fill.resize(size, Image.Resampling.BOX).point(lambda v: 17 * round(v / 17))
    if purple:
        red = gray.point(lambda v: round(126 + v*129/255))
        return Image.merge("RGBA", (red, gray, Image.new("L", size, 255), alpha))
    return Image.merge("RGBA", (gray, gray, gray, alpha))


def name_box(kind, slot):
    span, height = ((16, 32), (21, 24))[kind]
    x, y = 168 * (slot // span), height * (slot % span)
    return x, y, x + 168, y + height


def nameplates(a, zh=None):
    zh = zh or ui_textures.select_images(a.graphics)
    bounds = {}
    with a.graphics.batch_reader() as read_gfx:
        for kind in (0, 1):
            for side in (0, 1):
                key = CSS + f"csel_name0{kind}_{side}.png"
                stock = opening(read_gfx(key))
                for index, lang in enumerate(LOCALES[:3]):
                    # Side 0 uses the regenerated 168px-stride ZH sheet so slots
                    # 18/29/30 stay inside [168, 336) with intact right borders;
                    # side 1 preserves the clean shipped ZH donor.
                    if lang == "zh" and not kind:
                        original = opening(zh[key]) if side == 0 else opening(a.staged("zh/base/" + key))
                    else:
                        original = stock
                    image = original.copy()
                    # Both right-aligned originals have stray alpha beyond
                    # the last occupied 168px column, including romaji at x336.
                    image.paste((0, 0, 0, 0), (336, 0, 340, 512))
                    cells = []
                    for slot, cid in ((32, 16), (33, 27)):
                        box = name_box(kind, slot)
                        label = NAMES[cid][1 if kind else index]
                        if kind:
                            glyph = lettering(label, "eng", 160, 12, 1, purple=True, slant=0, aspect=0.78)
                        else:
                            glyph = lettering(label, lang, 162, 21, 2, purple=True, aspect=0.85 if lang == "eng" else 1)
                        cell = Image.new("RGBA", (168, box[3] - box[1]))
                        x = cell.width - glyph.width - 3 if side else 3
                        cell.paste(glyph, (x, (cell.height - glyph.height + 1)//2))
                        image.paste(cell, box)
                        left, top, right, bottom = image.crop(box).getbbox()
                        require(0 < left < right < 168 and 0 < top < bottom < cell.height, (lang, key, slot))
                        cells.append([box[0]+left, box[1]+top, box[0]+right, box[1]+bottom])
                    for slot in range(32):
                        box = name_box(kind, slot)
                        require(image.crop(box).tobytes() == original.crop(box).tobytes(), (key, slot))
                    require(image.crop((336, 0, 339, 512)).getbbox() is None, (key, "column bleed"))
                    bounds[f"{lang}/{Path(key).name}"] = cells
                    a.png(lang, key, image)
    a.audit["nameplate_alpha_bounds"] = bounds


def style(a, zh=None):
    zh = zh or ui_textures.select_images(a.graphics)
    key = CSS + "csel_style00.png"
    image = opening(zh[key])
    shipped = opening(a.staged("zh/base/" + key))
    bounds = []
    clipped = 0
    for y in (368, 432):
        box = (288, y, 432, y+64)
        cell = image.crop(box)
        x0, y0, x1, y1 = cell.getbbox()
        require(0 < x0 < x1 < 144 and 0 < y0 < y1 < 64, box)
        bounds.append([288+x0, y+y0, 288+x1, y+y1])
        for line in range(4):
            top = 2 + 15*line
            require(cell.crop((0, top, 144, top+15)).getbbox(), (y, line))
        for gutter in ((286, y, 288, y+64), (432, y, 512, y+64)):
            clipped += int(np.count_nonzero(np.array(image.crop(gutter))[:, :, 3]))
    require(clipped == 0, "Clipped Eclipse description")
    # The refitted style headings, 3x2 description blocks, and Eclipse cells are the only allowed changes.
    unchanged_outside(shipped, image, [(288, 368, 512, 496), (0, 192, 286, 384),
                                       *(box for box, _ in ui_textures.SELECT_STYLE)])
    for side in (0, 1):
        generated = opening(zh[CSS + f"csel_name00_{side}.png"])
        require(generated.crop((336, 0, 512, 512)).getbbox() is None, "168px ZH stride")
    a.add("zh", key, zh[key])
    a.audit.update(eclipse_alpha_bounds=bounds, eclipse_clipped_pixels=clipped)
    print(f"ZH Eclipse: {bounds}, {clipped} clipped pixels. CSS names: 32 old rows preserved per sheet.")


# --- Victory Quotes, Command Lists & Quick Cards ---

def victories(a):
    # Stock gakiha_win has no quotes. Use G-Akiha's own lines after
    # transformation, never the normal Akiha or common Arcueid win bank.
    script = "shiki_boss_rash08.txt"
    cues = ("Boss_S2AA091", "Boss_S2AA102", "Boss_S2AA104")
    br = "■".encode("cp932")
    for lang in LOCALES:
        if lang in NEW_LANGS:
            quotes = a.texts[lang]["g_akiha_win_quotes"]
            require(set(quotes) == set(cues), lang + " G-Akiha cues")
        else:
            rel = f"{lang}/boss_rush/scripts/{script}"
            fresh = ROOT / ".build/work/boss_rush" / rel
            if fresh.is_file():
                raw = fresh.read_bytes()
                a.input_hashes[rel] = digest(raw)
            else:
                raw = a.staged(rel)
            quotes = {r.voice: raw[r.begin:r.end] for r in story.scan(script, raw) if r.voice in cues}
        if lang in ("jpn", "eng"):
            stock = a.scripts.read(f"story/battle/{lang}/{script}")
            original = {r.voice: stock[r.begin:r.end] for r in story.scan(script, stock) if r.voice in cues}
            require(quotes == original, f"G-Akiha script mismatch ({lang})")
        rows = []
        for cue in cues:
            if lang in NEW_LANGS:
                payload = a.codecs[lang].page(cue, quotes[cue], "WIN")
                rows.append(b"255  0  0\tsilent.adx " + payload)
                continue
            # Keep the original byte slices, especially FA56 for the English
            # apostrophe and the exact frozen Chinese bitmap carriers.
            lines = quotes[cue].splitlines()
            if cue == cues[0]:
                # Only the final sentence is generic. The preceding sentence
                # explicitly addresses Kohaku.
                lines = [lines[-1].rsplit(b"\x81\x40", 1)[-1] if lang == "jpn" else lines[-1]]
            if lang == "eng":
                lines = [line.removesuffix(b"\x81\x40") for line in lines]
                a.win_font.check_stock_bytes(cue, br.join(lines), allow_trailing_space=False)
            else:
                require(all(0 < len(line) <= 50 and len(line) % 2 == 0 for line in lines), cue)
            rows.append(b"255  0  0\tsilent.adx " + br.join(lines))
        result = b"\r\n".join([*rows, b"", b"END", b""])
        parsed = _parse_win_entries(result)
        require(len(parsed) == len({r[4] for r in parsed}) == 3 and
                all(r[:4] == (255, 0, 0, b"silent.adx") and r[4] for r in parsed), lang)
        for leaf in ("g_akiha_win.txt", "gakiha_win.txt"):
            a.localized(lang, "story/battle/", leaf, result, victory=True,
                        encoding="bitmap-stock" if lang in ("jpn", "eng") else "bitmap-" + lang)
    a.audit["win_source"] = dict(script=script, cues=cues, first_cue="last sentence only")


# Entries are keyed by the native command priority numbers, not guessed
# move names from the old cards. Keep low-meter C fallbacks in the same
# displayed row as the C input. Every active command is accounted for once.
# (source rows, type, native flags, Japanese, English, Chinese)
MOVES = {
    16: (
        ((7,), 0, (), "近距離ビーム", "Close Beam", "近距光束"),
        ((6,), 0, (), "遠距離ビーム", "Long-Range Beam", "远距光束"),
        ((5,), 0, (), "お怒り", "Fury", "当主之怒"),
        ((11,), 0, (), "当主ビーム", "Matriarch Beam", "当主光束"),
        ((10,), 1, ("EXEdge",), "当主ビーム", "Matriarch Beam", "当主光束"),
        ((51,), 0, (), "つかみ", "Grab", "抓取"),
        ((50,), 1, (), "つかみＥＸ", "EX Grab", "强化抓取"),
        ((103, 102, 101), 0, (), "火柱", "Flame Pillar", "火柱"),
        ((300,), 0, (), "デコピン", "Flick", "弹额头"),
    ),
    27: (
        ((30, 31), 0, (), "ロケットパンチ", "Rocket Punch", "火箭拳"),
        ((32, 33), 1, ("EXEdge",), "ロケットパンチ", "Rocket Punch", "火箭拳"),
        ((50, 51), 0, (), "ブレス", "Breath", "喷吐"),
        ((52, 53), 1, ("EXEdge",), "ブレス", "Breath", "喷吐"),
        ((60, 61), 0, (), "ドリル", "Drill", "钻击"),
        ((62, 63), 1, ("EXEdge",), "ドリル", "Drill", "钻击"),
        ((40, 41), 0, ("空中",), "横とび", "Side Leap", "横跳"),
        ((42, 43), 1, ("空中", "EXEdge"), "横とび", "Side Leap", "横跳"),
        ((5,), 0, (), "３ゲージ技", "Three-Gauge Special", "三气必杀"),
        ((69,), 0, (), "特殊技Ｂ", "Command B", "特殊技Ｂ"),
        ((70,), 0, (), "特殊技Ｃ", "Command C", "特殊技Ｃ"),
        ((71,), 0, ("空中",), "踵落とし", "Heel Drop", "踵落"),
        ((12,), 0, (), "避け", "Dodge", "回避"),
        ((90,), 0, (), "前ダッシュ", "Forward Dash", "前冲"),
        ((91,), 0, (), "後ダッシュ", "Back Dash", "后撤"),
        ((85,), 0, ("空中",), "前ダッシュ", "Forward Dash", "前冲"),
        ((86,), 0, ("空中",), "後ダッシュ", "Back Dash", "后撤"),
        ((130,), 0, (), "ショートジャンプ", "Short Jump", "短跳"),
    ),
    32: (
        ((30,), 0, (), "サマーソルト", "Somersault", "翻身踢"),
        ((31,), 1, ("150%",), "ヘキサエチル・エーテライト", "Hexaethyl Etherlite", "六乙基以太光纤"),
        ((33,), 10, ("AD",), "トライヘルメス・ブラックランド", "Tri-Hermes: Black Land", "三重赫尔墨斯·黑色大地"),
        ((10,), 0, (), "ひっかき", "Claw", "爪击"),
        ((11,), 0, (), "たたきつけ", "Slam", "下砸"),
        ((12,), 0, (), "砂攻撃", "Sand Attack", "砂击"),
        ((90,), 0, (), "前ダッシュ", "Forward Dash", "前冲"),
        ((91,), 0, (), "後ダッシュ", "Back Dash", "后撤"),
    ),
}


def display_input(commands, numbers):
    motions = []
    for number in numbers:
        value = commands[number][1].decode("ascii")
        # Zero marks a fresh direction. V denotes the down group in
        # the forward short-jump command. Pause accepts numpad notation.
        motion = value.replace("0", "").replace("V", "2")
        if motion.count("+") == 1:
            motion = motion.replace("+", "")
        if motion not in motions:
            motions.append(motion)
    if len(motions) == 1:
        return motions[0]
    prefix = motions[0][:-1]
    require(all(m[:-1] == prefix and m[-1] in "ABC" for m in motions), motions)
    return prefix + "o".join(m[-1] for m in motions)


_CMD_MOTION_RE = re.compile(r"[1-9ABCo+]+")
_CMD_LIST_PARSE_RE = re.compile(
    rb"(?m)^\[cm_(\d{3})\]\r\nName = ([^\r]+)\r\nType = (\d+)\r\n(?:CmdSub = [^\r]+\r\n)*Cmd = ([^\r]+)\r\n"
)
_MOTION_KEY_RE = re.compile(r"(\d+)([ABCo]+)")
_QUICK_ARROWS = {
    "2": (161, 0, 175, 20), "3": (175, 0, 188, 20), "6": (188, 0, 204, 20),
    "4": (161, 60, 177, 80), "1": (174, 40, 188, 60),
}
_QUICK_BUTTONS = {
    "A": (204, 219), "B": (235, 249), "C": (265, 281),
    "AoB": (204, 249), "BoC": (235, 281), "AoBoC": (204, 281),
}


def pause_list(a, cid, commands, lang):
    moves = MOVES[cid]
    require(Counter(i for row in moves for i in row[0]) == Counter(commands.keys()), cid)
    is_new_lang = lang in NEW_LANGS
    if is_new_lang:
        translated = a.texts[lang]["boss_commands"][str(cid)]["moves"]
        require(len(translated) == len(moves), (lang, cid))
        codec = a.codecs[lang]
    else:
        lang_idx = LOCALES.index(lang)
    lines = [b"[CommandList]", b""]
    for i, (numbers, kind, flags, *names) in enumerate(moves):
        if is_new_lang:
            row = translated[i]
            if isinstance(row, dict):
                # CmdSub is an engine keyword even in the native English files.
                expected_flags = ["Air" if f == "空中" else f for f in flags]
                supplied_flags = row["flags"]
                require(tuple(row["numbers"]) == numbers and row["type"] == kind and
                        supplied_flags == expected_flags, (lang, cid, i, "command control drift"))
                name = row["name"]
            else:
                name = row
            value = codec.encode(name)
            width = sum(codec.advances[c] for c in name)
            require(0 < len(value) <= 254 and codec.decode(value) == name and width <= 1024 and
                    width - codec.advances[name[-1]] + 24 <= 1024, (lang, cid, i, name))
        else:
            name = names[lang_idx]
            value = a.codec.encode(name) if lang == "zh" else name.encode("cp932")
        motion = display_input(commands, numbers)
        require(value and _CMD_MOTION_RE.fullmatch(motion), (name, motion))
        if "EXEdge" in flags:
            require(int(commands[numbers[0]][5]) == 10000, name)
        if "150%" in flags:
            require(int(commands[numbers[0]][5]) == 15000, name)
        if "空中" in flags:
            require(all(commands[n][2][-3:] == b"010" for n in numbers), name)
        lines += [b"[cm_%03d]" % i, b"Name = " + value, b"Type = %d" % kind]
        lines += [b"CmdSub = " + flag.encode("cp932") for flag in flags]
        lines += [b"Cmd = " + motion.encode("ascii"), b""]
    raw = b"\r\n".join(lines) + b"\r\n"
    parsed = _CMD_LIST_PARSE_RE.findall(raw)
    require([int(row[0]) for row in parsed] == list(range(len(moves))), cid)
    return raw


def pause_badges(a, lang):
    folder = COMMAND + "com_cname/"
    raw = (a.staged("zh/base/" + folder + "com_cname32.bmp") if lang == "zh" else
           a.graphics.read(folder + lang + "/com_cname32.bmp"))
    _, offset = open_bmp(raw, 256, 32, "RGBA")
    lang_idx = LOCALES.index(lang)
    for cid, labels in NAMES.items():
        label = labels[lang_idx]
        glyph = lettering(label, lang, 232, 23, 2, aspect=0.92 if lang == "eng" else 1.05)
        image = Image.new("RGBA", (256, 32))
        image.paste(glyph, (246 - glyph.width, (32 - glyph.height + 1)//2))
        data = save_bmp(raw, offset, image)
        decoded = open_bmp(data, 256, 32, "RGBA")[0]
        require(data[:offset] == raw[:offset] and len(data) == len(raw) and decoded.getbbox()
                and decoded.tobytes() == image.tobytes(), (lang, cid))
        a.localized(lang, folder, f"com_cname{cid}.bmp", data)


# Four 20px quick rows. Names summarize variants sharing a direction.
QUICK = {
    16: (
        ((7, 6), "近・遠距離ビーム", "Close / Long Beam", "近/远距光束"),
        ((11, 10), "当主ビーム", "Matriarch Beam", "当主光束"),
        ((51, 50), "つかみ", "Grab", "抓取"),
        ((103, 102, 101), "火柱", "Flame Pillar", "火柱"),
    ),
    27: (
        ((30, 31, 32), "ロケットパンチ", "Rocket Punch", "火箭拳"),
        ((50, 51, 52), "ブレス", "Breath", "喷吐"),
        ((60, 61, 62), "ドリル", "Drill", "钻击"),
        ((40, 41, 42), "空中横とび", "Air Side Leap", "空中横跳"),
    ),
    32: (
        ((30,), "サマーソルト", "Somersault", "翻身踢"),
        ((31,), "ヘキサエチル・エーテライト", "Hexaethyl Etherlite", "六乙基以太光纤"),
        ((33,), "トライヘルメス・ブラックランド", "Tri-Hermes: Black Land", "三重赫尔墨斯·黑色大地"),
        ((10, 11, 12), "ひっかき・打撃・砂", "Claw / Slam / Sand", "爪击、下砸、砂击"),
    ),
}


def quick_card(a, lang, cid, commands):
    # Reuse stock numpad arrow and button art. English has an extra
    # 96px in its name column. The Chinese host uses Japanese UVs.
    stock = getattr(a, "_quick_stock", None)
    if stock is None:
        stock = opening(a.graphics.read(CARDS + "jpn/vs_com00_0.png"))
        a._quick_stock = stock
    col = 254 if lang == "eng" else 158
    lang_idx = LOCALES.index(lang)
    card = Image.new("RGBA", (512, 80))
    for i, (numbers, *names) in enumerate(QUICK[cid]):
        y = 20 * i
        label = names[lang_idx]
        glyph = lettering(label, lang, col-6, 13, 2, aspect=0.90 if lang == "eng" else 1)
        card.paste(glyph, (2, y+2))
        motion, keys = _MOTION_KEY_RE.fullmatch(display_input(commands, numbers)).groups()
        pieces = [stock.crop(_QUICK_ARROWS[d]) for d in motion]
        x0, x1 = _QUICK_BUTTONS[keys]
        pieces.append(stock.crop((x0, 0, x1, 20)))
        x = col + 3
        for piece in pieces:
            card.alpha_composite(piece, (x, y))
            x += piece.width
        require(x <= col + 126, (cid, i, x))
    # A real DDS at the first lookup suffix is necessary to beat the MBAC
    # blank mask. BGRA8888 preserves native soft edges and small type.
    data = encoded(card, "DDS")
    decoded = opening(data)
    require(data.startswith(b"DDS ") and decoded.tobytes() == card.tobytes(), "DDS round-trip")
    for y in range(0, 80, 20):
        require(decoded.crop((0, y, col, y+20)).getbbox()
                and decoded.crop((col, y, col+126, y+20)).getbbox(), (lang, cid, y))
    return data


def localized_boss_art(a):
    groups = dict(eboss_css=5, eboss_badge=2, eboss_quick=8, hermes_quick=2)
    for row, data in localized_art(a.art_inputs, groups):
        lang, mode, prefix, local = row["rel_path"].split("/", 3)
        require((mode, prefix) == ("base", "eboss"), local)
        bank = a.texts[lang]
        if row["group"].endswith("quick"):
            cid = re.fullmatch(r"vs_com(\d+)_\d.dds", Path(local).name)[1]
            labels = bank["boss_commands"][cid]["quick"]
            require(row["labels"] == [s["name"] if isinstance(s, dict) else s for s in labels], local)
        elif row["group"] == "eboss_badge":
            require(row["labels"] == [bank["names"][Path(local).stem[-2:]]], local)
        elif "csel_style" in local:
            require(row["labels"] == bank["eclipse_description"], local)
        elif "csel_name00" in local:
            require(row["labels"] == [bank["names"][k] for k in ("16", "27")], local)
        require(all(k.startswith("eboss/") for k in row["route_keys"]), local)
        a.add(lang, local, data, aliases=[k.removeprefix("eboss/") for k in row["route_keys"]])


def commands_ui(a, commands):
    localized_boss_art(a)
    for lang in LOCALES:
        if lang not in NEW_LANGS:
            pause_badges(a, lang)
        for cid, (stem, moons) in BOSSES.items():
            listing = pause_list(a, cid, commands[cid], lang)
            for moon in moons:
                a.localized(lang, COMMAND + "com_txt/", f"_cl_{stem}_{moon}.txt", listing,
                            encoding="cp932" if lang in ("jpn", "eng") else "bitmap-" + lang)
            if lang in NEW_LANGS:
                continue
            card = quick_card(a, lang, cid, commands[cid])
            # Include the existing 16_0 card as well as the actual E request.
            for slot in sorted({0, *(3 if m == 9 else m for m in moons)}):
                a.localized(lang, CARDS, f"vs_com{cid:02}_{slot}.dds", card)
    a.audit["pause_rows"] = {cid: len(moves) for cid, moves in MOVES.items()}
    print("49 pause lists, 14 BGRA name BMPs, 64 DDS cards, 14 silent G-Akiha win tables")


# --- CLI Entry Point ---

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--game", type=Path, default=STEAM)
    parser.add_argument("--release", type=Path, help="An existing staged v2 release revision directory")
    args = parser.parse_args()
    if args.release is None:
        pointer = ActivePointer.from_dict(read_unique_json(STAGE / "active.json"))
        manifest = STAGE / pointer.manifest
        require(sha256_file(manifest) == pointer.manifest_sha256, "Active stage manifest mismatch")
        args.release = manifest.parent
    a = Assets(args.game, args.release)
    commands = build_profiles(a, build_tags(a))
    icons(a)
    badges(a)
    portraits(a)
    zh = ui_textures.select_images(a.graphics)
    nameplates(a, zh)
    style(a, zh)
    victories(a)
    commands_ui(a, commands)
    require(len(a.files) == 255, len(a.files))
    a.verify_routes(args.game)
    a.write()


if __name__ == "__main__":
    main()
