"""Special Mode gallery, from intact illustrations rather than texture pages."""
from __future__ import annotations

from collections import Counter, defaultdict
from functools import lru_cache
from io import BytesIO
from pathlib import Path
import re
import struct

import numpy as np
from PIL import Image

from unpack_mb2002 import decode_llif
from asset_io import sha256_bytes
from catalog import atomic_write
from .pc_battle import collect as pc_battle_art
from .ps2_media import agi, arx, stitch
from .scenarios import CAST, IDS, localized


# --- Localized Titles & Exclusion Rules ---

TITLES = {
    "hisui_cutin": localized("翡翠 カットイン", "Hisui cut-in", "翡翠招式插图", "히스이 컷인", "Вставка Хисуи",
                             "Insert d'Hisui", "Viñeta de Hisui"),
    "kohaku_cutin": localized("琥珀 カットイン", "Kohaku cut-in", "琥珀招式插图", "코하쿠 컷인", "Вставка Кохаку",
                              "Insert de Kohaku", "Viñeta de Kohaku"),
    "portrait": localized("ポートレート", "Portrait", "角色立绘", "초상화", "Портрет", "Portrait", "Retrato"),
    "vs": localized("対戦", "Versus", "对战", "대전", "Поединок", "Duel", "Duelo"),
    "win": localized("勝利", "Victory", "胜利", "승리", "Победа", "Victoire", "Victoria"),
    "cutin": localized("カットイン", "Cut-in", "招式插图", "컷인", "Вставка", "Insert de combat", "Viñeta de ataque"),
    "story_face": localized("表情", "Expression", "剧情表情", "표정", "Эмоции", "Expression", "Expresión"),
    "ending": localized("エンディング", "Ending", "结局", "엔딩", "Финал", "Fin", "Final"),
    "special": localized("スペシャル", "Special", "特典", "특전", "Бонус", "Bonus", "Especial"),
    "wallpaper": localized("壁紙", "Wallpaper", "壁纸", "배경 화면", "Обои", "Fond d'écran", "Fondo de pantalla"),
    "background": localized("背景", "Background", "背景", "배경", "Фон", "Décor", "Fondo"),
    "mansion": localized("遠野邸（損壊）", "Damaged Tohno Mansion", "破损的远野邸",
                         "파손된 토오노 저택", "Разрушенный особняк Тоно",
                         "Manoir des Tohno (endommagé)", "Mansión de los Tohno (dañada)"),
    "front_cutin": localized("カットイン（正面）", "Front-facing cut-in", "正面招式插图",
                             "정면 컷인", "Вставка анфас",
                             "Insert de combat (de face)", "Viñeta de ataque (frontal)"),
    "wide_cutin": localized("カットイン（広角）", "Wide cut-in", "广角招式插图",
                            "와이드 컷인", "Вставка общим планом",
                            "Insert de combat (plan large)", "Viñeta de ataque (plano general)"),
    "bust": localized("半身像", "Half-length portrait", "半身像", "반신상", "Поясной портрет",
                      "Portrait à mi-corps", "Retrato de medio cuerpo"),
    "creature": localized("生き物のスケッチ", "Creature sketch", "小动物手绘", "동물 스케치", "Набросок зверька",
                          "Croquis de créature", "Boceto de criatura"),
    "cat_ears": localized("猫耳琥珀", "Cat-eared Kohaku", "猫耳琥珀", "고양이 귀 코하쿠", "Кохаку с кошачьими ушками",
                          "Kohaku aux oreilles de chat", "Kohaku con orejas de gato"),
}


# Match the final URI as well as filtering the collectors below. Historical
# editions can resolve to the same staged or native file under different IDs.
UI_EXCLUSIONS = {
    r"/art/(?:mb2002|react)/[^/]+_face\.png$": "PC gauge strips with player names",
    r"/art/mbac/o?face\d+\.png$": "MBAC FACE and OFACE nameplates",
    r"/art/mbaa/facechara\d+_face\d+\.png$": "PS2 gauge face, name and moon slot",
    r"[:/]grp/gauge_aa/face/": "Life gauge faces for both sides, including bosses",
    r"[:/]grp/nextstage_aa/(?:face/map_c|chara_s/map_cs)": "Opponent icons and map silhouettes",
    r"[:/]grp/ranking_aa/rank_chara/rank_ch01": "Ranking eye strips (rank_ch00 is clean art)",
    r"[:/]grp/replay/rep_cha/": "Replay cards with VS and player names",
    r"(?i)[/:_](?:staff|credits?|end_?roll)": "Staff rolls, credits, logo layers and masks",
    r"/cg/mb2002/(?:gameover|(?:gag|normal|true)_ed|(?:nor|true)_ed\d+)\.png$":
        "Continue prompt, ending text and credit slides",
    r"/(?:cg/mb2002|vn/(?:prologue/)?backgrounds)/bg(?:33|34|39|5[4-8]|7[7-9]|[89]\d|119|12[0-3])\.png$":
        "Location captions, chapter cards, route grid and text-only titles",
    r"/cg/mbac/special_neco": "Unlock notices with START instructions",
    r"/cg/mbac/special_scg(?:0\d\d|1[0-8]\d)\.png$": "Character name frames and text-only logo",
    r"/cg/mbaa/(?:mbaa_aou|mbaaps2cm)\.png$": "Release advertisements",
    r"/vn/portraits/face": "Original framed VN cells. Use the illustration inside the frame",
}


# Exact exceptions are intentionally narrow. For example AC ED_0101 is
# a second colour composition, while ED_0102 is its sepia effect.
EFFECT_EXCLUSIONS = {
    r"(?:/win_chara_red/|win_chara[rb]_)": "Red and blue victory overlays",
    r"(?:/vs_flash/|vs_fl\d+)": "VS flash and negative passes",
    r"^stock:0003\.p:grp/vsdemo_aa/vs_cut/vs_cut16\.png$": "G-Akiha fog silhouette",
    r"/mbac/grp/cut/cut_270[01]\.png$": "Dark copies of the 26 cut-ins",
    r"/st_face(?:06_06|09_02|15_01|25_07|28_01|99_0[12])\.": "Shadowed dialogue layers",
    r"/mb2002/face10_00_0[3-7]\.png$": "Static-distorted expression passes",
    r"/mbac/(?:grp/ending/ed_bg/ed_chabg(?:61_02|(?!61)\d\d_01)|ed_(?:0102|(?!01)\d\d01))\.":
        "Sepia duplicates of Act Cadenza endings",
    r"/(?:cg/mb2002|vn/(?:prologue/)?backgrounds)/bg(?:08|09|17|21|23|25|44|46|48|49|50|52)\.":
        "Flash, blood, tint and fade passes",
    r"/cg/(?:mb2002|react)/title(?:_bg|tex\d*)\.png$": "Tinted title backgrounds",
}


_COMPILED_EXCLUSIONS = tuple(
    (re.compile(pattern), reason)
    for rules in (UI_EXCLUSIONS, EFFECT_EXCLUSIONS)
    for pattern, reason in rules.items()
)


def excluded_reason(source):
    for pattern, reason in _COMPILED_EXCLUSIONS:
        if pattern.search(source):
            return reason


def check_artwork(row):
    if reason := excluded_reason(row["source"]):
        raise ValueError(f"{reason}: {row['source']}")


# --- Image Decoders & Expression Extraction ---

def open_image(raw):
    # DXT2/4 use DXT3/5 blocks with premultiplied RGB. Only adapt the copy
    # passed to Pillow. The catalogue still points to the original DDS.
    if len(raw) >= 128 and raw[:4] == b"DDS ":
        if raw[84:88] in (b"DXT2", b"DXT4"):
            block = b"DXT3" if raw[84:88] == b"DXT2" else b"DXT5"
            with Image.open(BytesIO(raw[:84] + block + raw[88:])) as decoded:
                return Image.frombytes("RGBa", decoded.size, decoded.tobytes()).convert("RGBA")
        # The Steam and staged uncompressed A8R8G8B8 DDSs are BGRA scanlines.
        if struct.unpack_from("<8I", raw, 76) == (
                32, 65, 0, 32, 0xff0000, 0xff00, 0xff, 0xff000000):
            h, w = struct.unpack_from("<II", raw, 12)
            return Image.frombytes("RGBA", (w, h), raw[128:], "raw", "BGRA")
    with Image.open(BytesIO(raw)) as decoded:
        return decoded.convert("RGBA")


def join_horizontal(left, right):
    if left.height != right.height:
        raise ValueError("Split sprite height mismatch")
    output = Image.new("RGBA", (left.width + right.width, left.height))
    output.paste(left, (0, 0))
    output.paste(right, (left.width, 0))
    return output


def face_cells(atlas):
    """4 by 3 cells. The final 172-pixel row extends 4 px past the texture."""
    if atlas.size != (512, 512):
        raise ValueError(f"Unknown face sheet: {atlas.size}")
    for index in range(12):
        x, y = index % 4 * 128, index // 4 * 172
        cell = atlas.crop((x, y, x + 128, y + 172))
        # Empty slots still contain semi-transparent grey frames.
        core = np.asarray(cell)[16:150, 16:112]
        if core[:, :, 3].max() >= 240 and np.ptp(core[:, :, :3], axis=(0, 1)).max() > 20:
            # The highlight rules at y=11..12 and 160..161 cross the
            # artwork. Keep only the interior and undo the translucent
            # black backing (alpha 94, quantized up to 96 on PS2).
            rgba = np.array(cell.crop((8, 13, 120, 160)))
            alpha = rgba[:, :, 3].astype(np.int32)
            foreground = np.where(alpha <= 96, 0, ((alpha - 94) * 255 + 80) // 161)
            colors = rgba[:, :, :3].astype(np.int32) * alpha[:, :, None]
            rgba[:, :, :3] = np.minimum(255, colors // np.maximum(1, foreground[:, :, None]))
            rgba[:, :, 3] = foreground
            rgba[foreground == 0] = 0
            yield index, Image.fromarray(rgba)


def actor(name):
    return IDS.get(name.lower().replace("&", "_and_"))


# --- Gallery Deduplication Registry ---

_KEY_SANITIZE_RE = re.compile(r"[^a-z0-9_]")


class Gallery:
    """Map decoded artwork to one physical source, preferring native/release files."""
    def __init__(self, ctx):
        self.ctx = ctx
        self.exact = {}
        self.samples = defaultdict(list)
        self.historical = defaultdict(list)
        self.cgs = []
        self.by_actor = defaultdict(list)
        self.shown = set()
        self.emitted = set()
        self.counts = Counter()
        self.skipped = []

    def index(self, image, source=None, *, _digest=None):
        # Transparent colour outside the silhouette must not prevent sharing.
        if _digest is None:
            data = image.convert("RGBa")
            _digest = (data.size, sha256_bytes(data.tobytes()))
        if _digest in self.exact:
            return self.exact[_digest]
        if source is not None:
            self.exact[_digest] = source
        return source

    @staticmethod
    def _small_premul(premul):
        return np.asarray(premul.resize((64, 64), Image.Resampling.BOX), dtype=np.int16)

    def remember(self, image, source, group):
        premul = image.convert("RGBa")
        digest = (premul.size, sha256_bytes(premul.tobytes()))
        self.index(image, source, _digest=digest)
        self.samples[group].append((self._small_premul(premul), source))

    def resolve(self, image, edition, key, group):
        if image.mode != "RGBA":
            image = image.convert("RGBA")
        premul = image.convert("RGBa")
        digest = (premul.size, sha256_bytes(premul.tobytes()))
        src = self.index(image, _digest=digest)
        if src:
            return src
        # Compare against native or already published equivalents before writing.
        sample = self._small_premul(premul)
        for ref, src in self.samples[group]:
            diff = np.abs(sample - ref)
            if diff.mean() <= 1.6 and np.count_nonzero(diff > 24) <= 10:
                self.index(image, src, _digest=digest)
                return src
        # MBAC often uses a palette-quantized version of the same Re-ACT
        # bitmap. Require matching canvas, silhouette and local detail so a
        # palette swap or a different expression stays independently selectable.
        history = self.historical[group, image.size]
        # Small frameless expressions need exact matching. Downsampling
        # can hide the palette and eye detail of the original edition.
        if group[1] != "story_face":
            for other, ref, src in history:
                if other == edition:
                    continue
                diff = np.abs(sample - ref)
                if diff.mean() <= .75 and np.count_nonzero(diff > 16) <= 8 and diff.max() <= 36:
                    return self.index(image, src, _digest=digest)
        folder = "art" if group[0] is not None else "cg"
        rel = f"common/special/{folder}/{edition}/{key}.png"
        source = "release:" + rel
        if source in self.emitted:
            raise ValueError(f"Duplicate gallery asset path: {rel}")
        self.emitted.add(source)
        dest = self.ctx.output / rel
        if image.getextrema()[3] == (255, 255):
            image = image.convert("RGB")
        buf = BytesIO()
        image.save(buf, format="PNG", compress_level=6)
        atomic_write(dest, buf.getvalue())
        history.append((edition, sample, source))
        return self.index(image, source, _digest=digest)

    def add(self, edition, name, category, image, cid=None, *, src="", cg=False, label=None):
        key = _KEY_SANITIZE_RE.sub("_", name.lower().replace("&", "_and_"))
        uid = f"{edition}_{key}"
        folder = "cg" if cg else "art"
        # Reject derived passes before any matching or PNG publication.
        if excluded_reason(src or f"release:common/special/{folder}/{edition}/{key}.png"):
            self.skipped.append(src or uid)
            return
        rgb_extrema = image.getextrema()[:3] if image.mode in ("RGB", "RGBA") else image.convert("RGB").getextrema()
        if not image.getbbox() or rgb_extrema in (((0, 0),) * 3, ((255, 255),) * 3):
            self.skipped.append(src or uid)
            return
        group = (None if cg else cid, category)
        if src:
            self.remember(image, src, group)
        else:
            src = self.resolve(image, edition, key, group)
        if (edition, cid, src) in self.shown:
            return
        self.shown.add((edition, cid, src))
        if cid not in CAST and not cg:
            raise ValueError(f"Unknown cast for {uid}: {cid}")
        title = TITLES[label or category]
        self.counts[edition, cid, category, label] += 1
        num = self.counts[edition, cid, category, label]
        names = CAST[cid]["names"] if cid in CAST else {}
        titles = {lang: (names[lang] + " · " if names and cg else "") + f"{s} {num:02}"
                  for lang, s in title.items()}
        row = dict(id=uid, edition=edition, source=src, titles=titles)
        if cg:
            self.cgs.append(row)
        if cid in CAST:
            self.by_actor[cid].append(dict(row, category=category, mask_source=""))

    def faces(self, edition, name, atlas, cid):
        for index, cell in face_cells(atlas):
            self.add(edition, f"{name}_{index:02}", "story_face", cell, cid)


# --- Edition Collectors ---

ART = re.compile(r"(?:grp/(?:c_sel_aa/chara/csel_c|win_aa/win_chara/win_chara_|"
                 r"vsdemo_aa/vs_cut/vs_cut|cut/cut_)|story/st_face/st_face)"
                 r"(\d\d)(?:_?\d\d)?[ab]?\.(?:png|dds|bmp)$")
_CATEGORY_BY_PREFIX = {"csel": "portrait", "win": "win", "vs": "vs", "cut": "cutin", "st": "story_face"}
_PC_CATEGORY = {"SEL": "portrait", "WIN": "win", "CUT": "cutin"}
_IMAGE_EXTS = frozenset({".png", ".dds", ".bmp"})
_ED_BG_RE = re.compile(r"grp/ending/ed_bg/ed_chabg(\d\d)[a-z]?_\d\d\.(?:dds|png|bmp)")
_REACT_ED_RE = re.compile(r"ed_chabg\d\d_00")
_MBAC_DAT_RE = re.compile(r"DAT/DAT_\w+\.ARX")
_MBAC_CUT_RE = re.compile(r"CUT_(.+?)\d\d_\d\.AGI")
_MBAC_ED_RE = re.compile(r"ED_(\d\d)\d\d")
_MBAC_SPECIAL_RE = re.compile(r"SPECIAL_(?:KABE(\d+)|SCG([12]99))A")
_MBAC_SEL_WIN_RE = re.compile(r"(SEL|WIN)_(.+?)(?:\d+)?")
_MBAC_SPR_CUT_RE = re.compile(r"CUT_(.+?)\d\d_\d")
_MBAC_FACE_RE = re.compile(r"AC_FACE(\d\d)_\d\d")
_AA_WIN_RE = re.compile(r"WIN_CHARA_(\d\d)\d\d(?:_0)?")
_AA_VS_RE = re.compile(r"VS_CUT(\d\d)B?")
_AA_CUT_RE = re.compile(r"CUT_(\d\d)\d\d_0")
_AA_ARX_RE = re.compile(r"(BEST|WIN|VS|FACE)CHARA\d+")
_AA_ED_RE = re.compile(r"ED_(\d\d)\d\dA")
_AA_CSEL_RE = re.compile(r"CSEL_C(\d\d)")
_AA_FACE_RE = re.compile(r"ST_FACE(\d\d)_\d\d")
_PC_ART_RE = re.compile(r"(SEL|WIN|CUT)_(.+?)(?:_?\d+)?(?:_\d)?")
_PC_TAIL_DIGIT_RE = re.compile(r"_\d$")
_MB2_EX_ED_RE = re.compile(r"(?:NOR_ED\d+|TRUE_ED\d+A?)\.EX3")
_MB2_BG_RE = re.compile(r"BG(\d+)\.EX3")
_MB2_FACE_RE = re.compile(r"FACE(\d\d)_\d\d\.EX3")
_MB2_CHARA_RE = re.compile(r"CHARA\d\d\.EX3")
_MB2_SKIP_BGS = frozenset((33, 34, 39, 41, 42, 43, 54, 55, 56, 57, 58))
_REACT_STAFF_RE = re.compile(r"ED_STAFF\d+(?:_M)?\.EX3")
_REACT_ENDING_RE = re.compile(r"ED_(.+?)(?:\d\d)?\.EX3")
_REACT_OPBG_RE = re.compile(r"OPBG\d\d_0\.EX3")
_REACT_FACE_RE = re.compile(r"AC_FACE(\d\d)_\d\d\.EX3")
_RANK_RE = re.compile(r"grp/ranking_aa/rank_chara/rank_ch00(\d\d)\.png")


def stock_and_staged(g):
    ctx = g.ctx
    for archive in ("0003.p", "0007.p"):
        pack = ctx.stock[archive]
        with pack.batch_reader() as get:
            for name in sorted(pack.entries):
                ref = f"stock:{archive}:{name}"
                key = Path(name).stem
                if name.startswith("grp/ending/ed_staff"):
                    g.skipped.append(ref)
                    continue
                if match := _ED_BG_RE.fullmatch(name):
                    g.add("mbaacc", key, "ending", open_image(get(name)), int(match[1]), src=ref, cg=True)
                    continue
                m = ART.fullmatch(name)
                if not m:
                    continue
                cid = int(m[1])
                image = open_image(get(name))
                if cid not in CAST:
                    if image.getbbox():
                        g.add("mbaacc", key, "special", image, src=ref, cg=True)
                    else:
                        g.skipped.append(ref)
                    continue
                category = _CATEGORY_BY_PREFIX[key.split("_")[0]]
                g.add("mbaacc", key, category, image, cid, src=ref)
    common = ctx.release / "common"
    for mode in ("base/eboss", "mbac", "react", "boss_rush"):
        root = common / mode
        for path in sorted(root.rglob("*")):
            suffix = path.suffix.lower()
            if suffix not in _IMAGE_EXTS or (suffix == ".dds" and path.with_suffix(".png").is_file()):
                continue
            ref = "release:" + path.relative_to(ctx.release).as_posix()
            name = path.relative_to(root).as_posix()
            if name.startswith("grp/ending/ed_bg/"):
                image = open_image(path.read_bytes())
                g.remember(image, ref, (None, "ending"))
                # Re-ACT's staged 640x480 canvases preserve the original 512x384
                # bitmap exactly, centred at (64,48). Ignore only the black matte.
                if mode == "react" and _REACT_ED_RE.fullmatch(path.stem):
                    g.index(image.crop((64, 48, 576, 432)), ref)
            elif match := ART.fullmatch(name):
                cid = int(match[1])
                category = _CATEGORY_BY_PREFIX[path.stem.split("_")[0]]
                if cid in (16, 26, 27):
                    g.add("mbac" if cid != 16 else "mbaa", "extra_" + path.stem,
                          category, open_image(path.read_bytes()), cid, src=ref)
                else:
                    g.remember(open_image(path.read_bytes()), ref, (cid, category))
    for rel in ("vn", "vn/prologue"):
        for sub in ("backgrounds", "layers"):
            for path in sorted((common / rel / sub).glob("*.png")):
                g.index(open_image(path.read_bytes()), "release:" + path.relative_to(ctx.release).as_posix())


def mbac(g):
    files = g.ctx.ac
    for path, extent in sorted(files.items()):
        if _MBAC_DAT_RE.fullmatch(path):
            for key, raw in arx(extent.read()).items():
                if m := _MBAC_CUT_RE.fullmatch(key):
                    g.add("mbac", key[:-4], "cutin", agi(raw), actor(m[1]))
            continue
        if not path.startswith("SPR/") or not path.endswith(".AGI"):
            continue
        name = path[4:-4]
        if m := _MBAC_ED_RE.fullmatch(name):
            # The exclusion list distinguishes ED_0101 from the sepia variants.
            image = agi(extent.read()).crop((0, 0, 512, 384))
            g.add("mbac", name, "ending", image, int(m[1]), cg=True)
        elif m := _MBAC_SPECIAL_RE.fullmatch(name):
            # KABE wallpapers plus the Sion storyboard (SCG199) and White Len (SCG299) bonus CGs.
            right = files[path[:-5] + "B.AGI"].read()
            image = stitch(extent.read(), right, height=448)
            cid = int(m[1]) if m[1] else {"199": 0, "299": 23}[m[2]]
            g.add("mbac", name[:-1], "special", image, cid if cid in CAST else None,
                  cg=True, label="wallpaper" if m[1] else None)
        elif m := _MBAC_SEL_WIN_RE.fullmatch(name):
            cid = actor(m[2])
            if cid is not None:
                # SEL's full resolution AGI already has 8-bit palette alpha. The
                # _M / _M2 pages are 4-bit silhouettes, the latter is clipped.
                g.add("mbac", name, "portrait" if m[1] == "SEL" else "win", agi(extent.read()), cid)
        elif m := _MBAC_SPR_CUT_RE.fullmatch(name):
            g.add("mbac", "spr_" + name, "cutin", agi(extent.read()), actor(m[1]))
        elif m := _MBAC_FACE_RE.fullmatch(name):
            g.faces("mbac", name, agi(extent.read()), int(m[1]))


def aa_archive(g, file):
    entries = arx(file.read_bytes())
    for name, raw in entries.items():
        if not name.endswith(".AGI"):
            continue
        stem = name[:-4]
        key = file.stem + "_" + stem
        if m := _AA_WIN_RE.fullmatch(stem):
            image = agi(raw)
            if stem.endswith("_0"):
                image = join_horizontal(image, agi(entries[stem[:-1] + "1.AGI"]))
            g.add("mbaa", key, "win", image, int(m[1]))
        elif m := _AA_VS_RE.fullmatch(stem):
            if int(m[1]) in CAST:
                g.add("mbaa", key, "vs", agi(raw), int(m[1]))
        elif m := _AA_CUT_RE.fullmatch(stem):
            pieces = [agi(entries[f"{stem[:-1]}{i}.AGI"]) for i in range(4)]
            if any(p.size != (256, 256) for p in pieces):
                raise ValueError(f"Unknown cut-in layout: {file}/{name}")
            image = Image.new("RGBA", (512, 512))
            for i, p in enumerate(pieces):
                image.paste(p, (256 * (i % 2), 256 * (i // 2)))
            g.add("mbaa", key[:-2], "cutin", image, int(m[1]))


def mbaa(g):
    spr = g.ctx.aa / "SPR"
    for file in sorted(spr.iterdir()):
        stem = file.stem
        if file.suffix == ".ARX" and _AA_ARX_RE.fullmatch(stem):
            aa_archive(g, file)
        if file.suffix != ".AGI":
            continue
        if m := _AA_ED_RE.fullmatch(stem):
            right = (spr / (stem[:-1] + "B.AGI")).read_bytes()
            g.add("mbaa", stem[:-1], "ending", stitch(file.read_bytes(), right, height=480), int(m[1]), cg=True)
        elif stem == "IV_BOSSG00":
            right = (spr / "IV_BOSSG01.AGI").read_bytes()
            g.add("mbaa", stem[:-2], "special", stitch(file.read_bytes(), right, height=480), 16, cg=True)
        elif m := _AA_CSEL_RE.fullmatch(stem):
            g.add("mbaa", stem, "portrait", agi(file.read_bytes()), int(m[1]))
        elif m := _AA_FACE_RE.fullmatch(stem):
            cid = int(m[1])
            g.add("mbaa", stem, "story_face", agi(file.read_bytes()), cid, cg=cid not in CAST)


def legacy_image(pack, stem):
    raw = decode_llif(pack.read(pack.entries[stem + ".EX3"]))
    with Image.open(BytesIO(raw)) as img:
        return img.convert("RGB")


def masked(image, mask):
    """These bitmap pairs store RGB against black. Undo premultiplication once."""
    if image.size != mask.size:
        raise ValueError(f"Colour/mask size mismatch: {image.size} vs {mask.size}")
    rgba = np.asarray(image.convert("RGBA")).copy()
    alpha = np.asarray(mask.convert("L"))
    edge = (alpha > 0) & (alpha < 255)
    if edge.any():
        colors = rgba[edge, :3].astype(np.uint16)
        weights = alpha[edge, None].astype(np.uint16)
        # A few PC pages have straight colours under feathered alpha.
        if (colors.max(axis=1) <= weights[:, 0] + 2).mean() > .97:
            rgba[edge, :3] = np.minimum((colors * 255 + weights // 2) // weights, 255)
    rgba[:, :, 3] = alpha
    rgba[alpha == 0, :3] = 0
    return Image.fromarray(rgba)


def pc_art(g, edition, pack):
    @lru_cache(maxsize=8)
    def mask(name):
        return legacy_image(pack, name).convert("L")

    for file in sorted(pack.entries):
        stem = file[:-4]
        if not file.endswith(".EX3") or stem.endswith(("_M", "_S")) or "_NAME" in stem:
            continue
        if stem == "SEL_W_LEN_0":  # misnamed white silhouette of SEL_W_LEN
            continue
        if m := _PC_ART_RE.fullmatch(stem):
            cid = actor(m[2])
            if cid is None:
                continue
            category = _PC_CATEGORY[m[1]]
            alpha = stem + "_M"
            if stem == "SEL_W_LEN":
                alpha = stem + "_0"
            elif alpha + ".EX3" not in pack.entries:
                alpha = _PC_TAIL_DIGIT_RE.sub("_0", stem) + "_M"
        else:
            continue
        image = masked(legacy_image(pack, stem), mask(alpha))
        g.add(edition, stem, category, image, cid)


def original(g):
    pack = g.ctx.mb1
    pc_art(g, "mb2002", pack)
    g.skipped.extend("mb2002_" + key[:-4].lower() for key in sorted(pack.entries)
                     if _MB2_EX_ED_RE.fullmatch(key))
    pack = g.ctx.mb2
    for file in sorted(pack.entries):
        stem = file[:-4]
        if m := _MB2_BG_RE.fullmatch(file):
            # Only the uncaptioned background plates. BG77..99 includes
            # chapter titles and the route diagram; 119..123 are logos.
            num = int(m[1])
            if num == 125:
                g.add("mb2002", stem, "special", legacy_image(pack, stem), cg=True, label="mansion")
            elif num < 60 and num not in _MB2_SKIP_BGS:
                g.add("mb2002", stem, "special", legacy_image(pack, stem), cg=True, label="background")
        elif m := _MB2_FACE_RE.fullmatch(file):
            image = legacy_image(pack, stem)
            image.putalpha(legacy_image(pack, stem + "_M").convert("L"))
            # DATA02's VN face banks 09/10 are Nero and Wallachia, reversed
            # from the fighting-game slot order used by Re-ACT and Steam.
            bank = int(m[1])
            g.faces("mb2002", stem, image, {9: 10, 10: 9}.get(bank, bank))
        elif _MB2_CHARA_RE.fullmatch(file):
            image = legacy_image(pack, stem)
            image.putalpha(legacy_image(pack, stem + "_M").convert("L"))
            canvas = Image.new("RGBA", (640, 480))
            canvas.paste(image, (64, 0))
            g.add("mb2002", stem, "portrait", canvas, 0)


def react(g):
    pack = g.ctx.react["00"]
    pc_art(g, "react", pack)
    for file in sorted(pack.entries):
        stem = file[:-4]
        if _REACT_STAFF_RE.fullmatch(file):
            g.skipped.append("react_" + stem.lower())
        elif m := _REACT_ENDING_RE.fullmatch(file):
            cid = actor(m[1])
            if cid is not None:
                image = legacy_image(pack, stem).crop((0, 0, 512, 384))
                g.add("react", stem, "ending", image, cid, cg=True)
        elif _REACT_OPBG_RE.fullmatch(file):
            left, right = legacy_image(pack, stem), legacy_image(pack, stem[:-1] + "1")
            if stem == "OPBG05_0":
                right = right.crop((0, 0, 128, 512))
            g.add("react", stem[:-2], "special", join_horizontal(left, right), cg=True, label="background")
    # 01.p holds character battle data. The four colourways of the arcade
    # expression sheets are in 03.p, sharing the same per-character alpha.
    pack = g.ctx.react["03"]
    @lru_cache(maxsize=8)
    def face_alpha(name):
        return legacy_image(pack, name)
    for file in sorted(pack.entries):
        if m := _REACT_FACE_RE.fullmatch(file):
            stem = file[:-4]
            g.faces("react", stem, masked(legacy_image(pack, stem), face_alpha(stem[:-2] + "M")), int(m[1]))


def supplemental_art(g):
    """Append references after matching historical art so earlier choices stay stable."""
    ctx = g.ctx
    pack = ctx.stock["0003.p"]
    # rank_ch00 contains 512x512 transparent figures. The similarly named
    # rank_ch01 files are thin ranking bars. No map, replay or gauge sprites.
    with pack.batch_reader() as get:
        for name in sorted(pack.entries):
            if m := _RANK_RE.fullmatch(name):
                image = open_image(get(name))
                if image.size != (512, 512):
                    raise ValueError(f"Unexpected ranking portrait layout: {name}")
                g.add("mbaacc", Path(name).stem, "portrait", image, int(m[1]), src="stock:0003.p:" + name)

    rel = "common/base/grp/win_aa/win_chara/win_chara_1600.png"
    g.add("mbaacc", Path(rel).stem, "win", open_image((ctx.release / rel).read_bytes()),
          16, src="release:" + rel)

    # FACECHARA04.ARX ends at 0401. Its VQ variant also ships the two
    # individual maid cut-ins. Reuse their native full-size counterparts.
    vq = arx((ctx.aa / "SPR/FACECHARA04VQ.ARX").read_bytes())
    for stem, label in (("CUT_0402", "hisui_cutin"), ("CUT_0403", "kohaku_cutin")):
        if any(not vq[f"{stem}_{i}.ENV"].startswith(b"CVQ ") for i in range(4)):
            raise ValueError(f"Invalid VQ cut-in: {stem}")
        name = "grp/cut/" + stem.lower() + ".png"
        image = open_image(pack.read(name))
        palette = np.frombuffer(vq[stem + ".PAL"], np.uint8).reshape(256, 4)[:, :3].astype(np.int16)
        rgb = np.asarray(image).reshape(-1, 4)[::367]
        colors = rgb[rgb[:, 3] > 0, :3]
        distances = np.abs(colors[:, None, :] - palette).mean(axis=2).min(axis=1)
        if not len(colors) or np.quantile(distances, .95) > 5:
            raise ValueError(f"VQ palette mismatch: {stem}")
        g.add("mbaa", "facechara04vq_" + stem, "cutin", image, 4,
              src="stock:0003.p:" + name, label=label)


def build(ctx):
    gallery = Gallery(ctx)
    for collect in (stock_and_staged, original, react, mbac, mbaa, supplemental_art, pc_battle_art):
        collect(gallery)
        print(f"  {collect.__name__}: {len(gallery.shown)} gallery records so far", flush=True)
    ctx.excluded_images = gallery.skipped
    return dict(schema=1, ending_cgs=gallery.cgs,
                characters=[dict(**c, items=gallery.by_actor[cid]) for cid, c in CAST.items()])
