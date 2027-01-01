"""Render and verify the 138 Heroine12 plates for Korean, Russian, French and Spanish.

python -B tools/builders/i18n_art/art_heroine12_5lang.py
Use --verify-only to compare a fresh render with every delivered byte.
The external image_text_plan.json replaces the entire locale, by path.
"""
import argparse
from collections import Counter
from importlib.util import module_from_spec, spec_from_file_location
import json
from pathlib import Path
import re
import sys
from tempfile import TemporaryDirectory
import unicodedata

sys.dont_write_bytecode = True

import cv2
import numpy as np
from PIL import Image, ImageChops, ImageDraw

HERE = Path(__file__).resolve().parent
BUILDERS = HERE.parent
ROOT = BUILDERS.parents[1]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import relative_files, sha256_bytes, sha256_file
OUTPUT = ROOT / ".build/work/i18n_5lang_art/heroine12"
CONTENT = ROOT / "source/content"
LOCALES = ("kor", "rus", "fra", "spa")

if __package__:
    from .. import build_heroine12_en_gfx as contract
    from .h12_5lang_ui import Layout, UI
    from .h12_5lang_scenes import Scenes
else:
    sys.path.insert(0, str(BUILDERS))
    import build_heroine12_en_gfx as contract
    from h12_5lang_ui import Layout, UI
    from h12_5lang_scenes import Scenes

ROWS = contract.ROWS
SCENE = contract.scenes
UI_ART = contract.ui
ROW_PATHS = frozenset(r["path"] for r in ROWS)
UI_ORDER_SET = frozenset(UI_ART.ORDER)
FIGHTER_SET = frozenset(UI_ART.FIGHTERS)
VARIABLE_ALPHA_SET = FIGHTER_SET | {41, 69, 112, 129, 130}
_CJK_RE = re.compile(r"[\u3041-\u3096\u30a1-\u30fa\u3400-\u9fff]")
_LOCAL_SCRIPT_RE = {
    "kor": re.compile(r"[가-힣]"),
    "rus": re.compile(r"[А-Яа-яЁё]"),
    "fra": re.compile(r"[A-Za-zÀ-ÿŒœŸ]"),
    "spa": re.compile(r"[A-Za-zÀ-ÿŒœŸ]"),
}


# --- Plan resolution & verification ---


def template(which):
    """Private module and caches per locale. Never modify the imported verifier."""
    mod = "heroine12_en_art_" + which
    name = f"{__package__.rpartition('.')[0]}.{mod}" if __package__ else mod
    spec = spec_from_file_location(name, BUILDERS / (mod + ".py"))
    instance = module_from_spec(spec)
    spec.loader.exec_module(instance)
    return instance


def load_json(path):
    return json.loads(path.read_text("utf-8-sig"))


def resolve_plan(lang):
    path = CONTENT / lang / "heroine12/image_text_plan.json"
    data = load_json(path)
    images = data.get("images", data) if isinstance(data, dict) else data
    if isinstance(images, dict):
        images = [dict(v, path=k) if isinstance(v,dict) else {"path":k,lang:v}
                  for k,v in images.items()]
    if len(images) != 138:
        raise ValueError(f"Incomplete {lang} plan, expected 138 entries, got {len(images)}")
    keyed = {row["path"]:row for row in images}
    if set(keyed) != ROW_PATHS:
        raise ValueError(f"{lang} plan paths differ from the validated catalog")
    values = {}
    result = []
    catalog = None
    for i,ref in enumerate(ROWS):
        row = keyed[ref["path"]]
        for k in ("size","original","jp_sha256","zh_sha256"):
            if k in row and row[k] != ref[k]:
                raise ValueError((lang,i,"Mismatched metadata",k))
        v = row.get(lang,row.get("text",row.get("translation")))
        # Accept the same relative catalog references as the source JP plan.
        # Resolve only the matching key in this locale's adjacent catalog.
        if isinstance(v,str) and "ui_and_hub.json#/image_text/" in v:
            key = v.rsplit("/",1)[-1]
            if key != ref["jpn"].rsplit("/",1)[-1]:
                raise ValueError((lang,i,"Mismatched localized catalog reference"))
            if catalog is None:
                catalog = load_json(path.with_name("ui_and_hub.json"))["image_text"]
            v = catalog[key]
        if isinstance(v,list):
            v = "\n".join(v)
        if not isinstance(v,str) or not v.strip() or v.startswith("../"):
            raise ValueError((lang,i,"Missing localized inscription"))
        text = unicodedata.normalize("NFC",v.replace("\r\n","\n").strip())
        if ((text==ref["eng"] and not (lang=="fra" and text=="Interviews"))
                or "\ufffd" in text or _CJK_RE.search(text)):
            raise ValueError((lang,i,"Untranslated or invalid copy",text))
        values[i] = text
        result.append(text)
    origin = path.relative_to(ROOT).as_posix()
    digest = sha256_bytes(json.dumps(result,ensure_ascii=False).encode())
    return values, dict(source=origin, text_sha256=digest, count=len(result))


def inspect(path, i):
    """Apply the production verifier verbatim, then require exact alpha geometry."""
    contract.check_art(path,i)
    ref = SCENE.reference_path(i)
    with Image.open(ref) as jp, Image.open(path) as im:
        im.load()
        result = {"size":list(im.size),"format":im.format,"mode":im.mode,"frames":getattr(im,"n_frames",1)}
        if im.mode=="RGBA":
            a,b = jp.getchannel("A"),im.getchannel("A")
            if (a.getextrema(),a.getbbox()) != (b.getextrema(),b.getbbox()):
                raise ValueError((i,"Alpha bounds",a.getextrema(),b.getextrema(),a.getbbox(),b.getbbox()))
            same = a.tobytes()==b.tobytes()
            if not same and i not in VARIABLE_ALPHA_SET:
                raise ValueError((i,"Fixed alpha channel changed"))
            result.update(alpha_bbox=list(b.getbbox()),alpha_identical=same)
            if i in FIGHTER_SET:
                if (b.getpixel((108,63)) or b.crop((0,80,50,106)).getbbox()
                        or im.crop((0,0,215,8)).tobytes()!=jp.crop((0,0,215,8)).tobytes()):
                    raise ValueError((i,"Frame or fighter backdrop changed"))
            diff = ImageChops.difference(jp.convert("RGBa"), im.convert("RGBa"))
        else:
            diff = ImageChops.difference(jp,im)
        peak = np.asarray(diff).max(axis=2)
        changed = int(np.count_nonzero(peak>16))
        if changed==0:
            raise ValueError((i,"No visible localized pixels"))
        result.update(peak_delta=int(peak.max()),pixels_over_16=changed)
    return result


# --- Review sheets & locale render ---


def review(root, lang):
    group = [(98,109,1),(44,39,31),(19,111,15),(63,68,79),(96,47,51)]
    headings = {
        "kor": ["표지와 에피소드","도전자","다음 회 예고와 피날레","만화","제작진과 게임 오버"],
        "rus": ["Название и серии","Соперницы","Анонсы и финал","Манга","Титры и конец игры"],
        "fra": ["Titre et épisodes","Rivales","Aperçus et final","Manga","Crédits et Game Over"],
        "spa": ["Título y episodios","Rivales","Avances y final","Manga","Créditos y Game Over"],
    }[lang]
    face = "malgunbd" if lang=="kor" else "segoeuib"
    title = {"kor": "한국어", "rus": "Русский", "fra": "Français", "spa": "Español"}[lang]
    board = Image.new("RGB",(1504,2722),"#171627")

    def put(i,x,y,w,h):
        with Image.open(root/lang/ROWS[i]["path"]) as im:
            thumb = im.convert("RGBA")
        thumb.thumbnail((w,h),Image.Resampling.LANCZOS)
        board.paste(thumb,(x+(w-thumb.width)//2,y+(h-thumb.height)//2),thumb)

    draw = ImageDraw.Draw(board)
    put(130,16,14,291,132)
    draw.text((350,19),title,font=SCENE.font(face,48),fill="#ffedbe")
    draw.text((352,95),"HEROINE12     /     120 IMAGE     /     18 HUB",
              font=SCENE.font("seguisb",20),fill="#c9c4d8")
    for n,i in enumerate((132,134,136)):
        put(i,1038+150*n,10,140,140)
    put(137,16,166,380,430)
    put(123,412,166,836,215)
    put(124,412,381,836,215)
    put(20,1264,166,224,106)
    put(89,1264,272,224,106)
    put(113,1264,378,224,218)
    for k,ids in enumerate(group):
        top = 608+k*420
        draw.text((16,top+8),headings[k],font=SCENE.font(face,25),fill="#ffdf99")
        draw.line((383,top+29,1487,top+29),fill="#64516a")
        for col,i in enumerate(ids):
            put(i,16+496*col,top+54,480,360)
    board.save(root/f"review_h12_{lang}.png",compress_level=4)
    board = Image.new("RGB",(6*310,23*258),"#181725")
    draw = ImageDraw.Draw(board)
    for i,row in enumerate(ROWS):
        x,y = i%6*310,i//6*258
        draw.rectangle((x+3,y+3,x+306,y+253),fill="#28273b")
        draw.text((x+9,y+3),f"{i:03}   {row['path'].split('/')[0]}   {row['size'][0]} × {row['size'][1]}",
                  font=SCENE.font("seguisb",13),fill="#ddc48e")
        put(i,x+5,y+24,300,226)
    board.save(root/f"review_h12_all_{lang}.png",compress_level=4)


def render(root,lang,copy):
    l = Layout(lang,copy,template("ui"),template("scenes"))
    ui = UI(l)
    scenes = Scenes(l,ui)
    records = []
    local_script = _LOCAL_SCRIPT_RE[lang]
    for i in UI_ART.ORDER+SCENE.SCENES:
        l.begin(i)
        rel = ROWS[i]["path"]
        path = root/lang/rel
        path.parent.mkdir(parents=True,exist_ok=True)
        is_ui = i in UI_ORDER_SET
        try:
            out = (ui if is_ui else scenes).render(i)
            has_local_script = False
            for run in l.runs:
                if not has_local_script and local_script.search(run["text"]):
                    has_local_script = True
                x,y,X,Y = run["box"]
                if not (0<=x<X<=out.width and 0<=y<Y<=out.height):
                    raise ValueError(("Out-of-bounds lettering",run))
            if not has_local_script:
                raise ValueError("No localized lettering emitted")
            quality = 99 if is_ui else (100 if i in (2,117) else 98)
            out.save(path,quality=quality,subsampling=0)
            info = inspect(path,i)
        except Exception as e:
            raise ValueError(f"{lang} row {i} {rel}") from e
        records.append(dict(index=i,locale=lang,path=rel,file=f"{lang}/{rel}",
                            sha256=sha256_file(path),
                            jp_sha256=ROWS[i]["jp_sha256"],text=copy[i],
                            lettering=l.runs,**info))
        if len(records) in (64,138):
            print(f"{lang}  {len(records)}/138 readbacks passed",flush=True)
    review(root,lang)
    return sorted(records,key=lambda row:row["index"])


# --- Workspace build & CLI ---


def build(verify=False, out=OUTPUT):
    out = Path(out).resolve()
    cv2.setNumThreads(1)
    paths = contract.check_catalog()
    if Counter(p.split("/")[0] for p in paths)!={"image":120,"hub":18}:
        raise ValueError("Unexpected image/hub partition")
    expected = {f"{lang}/{p}" for lang in LOCALES for p in paths}
    published = relative_files(out, *LOCALES)
    if published - expected:
        raise ValueError(f"Extra files in localization folders {published - expected}")
    if verify and published != expected:
        raise ValueError("Incomplete published artwork")
    if not verify:
        out.mkdir(parents=True, exist_ok=True)
    plans = {lang: resolve_plan(lang) for lang in LOCALES}
    with TemporaryDirectory(dir=None if verify else out, prefix=".render-") as folder:
        stage = Path(folder)
        images = []
        for lang,(copy,origin) in plans.items():
            print(lang,origin["source"],flush=True)
            images += render(stage,lang,copy)
        if relative_files(stage, *LOCALES) != expected or len(images)!=138*len(LOCALES):
            raise ValueError("Incorrect render set")
        by_idx = {}
        min_peak_delta = min_pixels_over_16 = None
        alpha_bounds_checked = png_count = jpeg_count = identical_alpha = lettering_runs = 0
        for row in images:
            by_idx.setdefault(row["index"], set()).add(row["sha256"])
            pd = row["peak_delta"]
            po = row["pixels_over_16"]
            if min_peak_delta is None or pd < min_peak_delta:
                min_peak_delta = pd
            if min_pixels_over_16 is None or po < min_pixels_over_16:
                min_pixels_over_16 = po
            if "alpha_bbox" in row:
                alpha_bounds_checked += 1
            fmt = row["format"]
            if fmt == "PNG":
                png_count += 1
            elif fmt == "JPEG":
                jpeg_count += 1
            if row.get("alpha_identical", False):
                identical_alpha += 1
            lettering_runs += len(row["lettering"])
        if any(len(shas) != len(LOCALES) for shas in by_idx.values()):
            raise ValueError("A localized pair has identical artwork")
        summary = dict(verified=len(images),locales={k:{"image":120,"hub":18} for k in LOCALES},
                       min_peak_delta=min_peak_delta,
                       pixels_over_16_min=min_pixels_over_16,
                       alpha_bounds_checked=alpha_bounds_checked,
                       png=png_count,
                       jpeg=jpeg_count,
                       identical_alpha=identical_alpha,
                       lettering_runs=lettering_runs)
        sheets = {p.name:sha256_file(p) for p in sorted(stage.glob("review_h12*.png"))}
        if len(sheets)!=2*len(LOCALES):
            raise ValueError(f"Expected {2*len(LOCALES)} review sheets")
        manifest = dict(summary=summary,plans={k:v[1] for k,v in plans.items()},
                        review=sheets,images=images)
        (stage/"manifest.json").write_bytes((json.dumps(manifest,ensure_ascii=False,indent=2)+"\n").encode())
        # Validate the entire set before publishing. Every replacement is on the same volume.
        for name in [*sorted(expected),*sheets,"manifest.json"]:
            source,dest = stage/name,out/name
            data = source.read_bytes()
            if not verify:
                dest.parent.mkdir(parents=True,exist_ok=True)
                source.replace(dest)
            if not dest.is_file() or dest.read_bytes()!=data:
                raise ValueError(f"Stale or corrupt published file {name}")
    print("Verified",json.dumps(summary),flush=True)
    return manifest


if __name__=="__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--verify-only",action="store_true")
    parser.add_argument("--output",type=Path,default=OUTPUT)
    args = parser.parse_args()
    build(args.verify_only,args.output)
