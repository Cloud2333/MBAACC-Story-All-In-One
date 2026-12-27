"""Generate the self-contained local HTML visual editor for MBAACC Drama CD chapters."""

from __future__ import annotations

from contextlib import ExitStack
import json
from pathlib import Path
import sys

sys.dont_write_bytecode = True

import numpy as np
from PIL import Image

MOD = Path(__file__).resolve().parents[2]
BUILDERS = MOD / "tools/builders"
AUTHOR = MOD / "source/drama"
ASSETS_STAGES_DIR = Path(__file__).parent / "drama_editor_assets/stages"
OUTPUT_HTML = Path(__file__).parent / "drama_editor.html"

sys.path.insert(0, str(MOD / "source/patch"))
sys.path.insert(0, str(BUILDERS))
from asset_io import default_game_dir
from filepac import FilePac
STOCK = default_game_dir()
from textures import STAGES, opening
from build_drama import stage_assets


PORTRAIT_META: dict[str, dict[str, object]] = {
    # 紫苑 (sion)
    "sion_neutral": {"label": "常规 / 平静", "blush": False},
    "sion_blush": {"label": "微红脸", "blush": True},
    "sion_thoughtful": {"label": "沉思 / 皱眉", "blush": False},
    "sion_composed": {"label": "闭眼镇定", "blush": False},
    "sion_annoyed": {"label": "闭眼不耐 / 青筋", "blush": False},
    "sion_surprised": {"label": "惊讶", "blush": False},
    "sion_shout": {"label": "暴怒大喊", "blush": False},
    "sion_tense": {"label": "严峻 / 锐利", "blush": False},
    "sion_shy": {"label": "害羞红脸", "blush": True},
    "sion_downcast": {"label": "低头失落", "blush": False},
    "sion_soft": {"label": "柔和微笑", "blush": False},
    "sion_flustered": {"label": "慌张脸红出汗", "blush": True},
    # 爱尔奎特 (arc)
    "arc_soft": {"label": "温柔微笑", "blush": False},
    "arc_neutral": {"label": "常规 / 侧视", "blush": False},
    "arc_surprised": {"label": "惊讶", "blush": False},
    "arc_pout": {"label": "张臂欢呼 / 撒娇", "blush": False},
    # 远野秋叶 (akiha)
    "akiha_neutral": {"label": "常规 / 淡笑", "blush": False},
    "akiha_stern": {"label": "严肃 / 审视", "blush": False},
    "akiha_soft": {"label": "柔和微笑", "blush": False},
    "akiha_blush": {"label": "害羞脸红", "blush": True},
    "akiha_surprised": {"label": "惊讶", "blush": False},
    "akiha_exasperated": {"label": "捂脸头疼 / 无语", "blush": False},
    "akiha_shout": {"label": "生气大喊", "blush": False},
    # 翡翠 (hisui)
    "hisui_neutral": {"label": "常规 / 平静", "blush": False},
    "hisui_reserved": {"label": "闭眼沉静", "blush": False},
    "hisui_uneasy": {"label": "闭眼不安", "blush": True},
    "hisui_gentle": {"label": "温柔淡笑", "blush": False},
    "hisui_concerned": {"label": "担忧 / 关切", "blush": False},
    "hisui_soft": {"label": "柔和微笑", "blush": False},
    "hisui_annoyed": {"label": "闭眼生气 / 青筋", "blush": False},
    "hisui_blush": {"label": "害羞微怒 / 脸红", "blush": True},
    # 琥珀 / 琥珀博士 (kohaku)
    "kohaku_neutral": {"label": "常规笑脸", "blush": False},
    "kohaku_soft": {"label": "眯眼大笑 / 竖指", "blush": False},
    "kohaku_hooded": {"label": "兜帽博士（笑）", "blush": False},
    "kohaku_troubled": {"label": "闭眼困扰", "blush": False},
    "kohaku_shocked": {"label": "大惊失色 / 惨叫", "blush": True},
    "kohaku_emphatic": {"label": "竖指强调 / 惊讶", "blush": False},
    "kohaku_ominous": {"label": "黑兜帽诡笑", "blush": False},
    # 弓冢五月 (satsuki)
    "satsuki_neutral": {"label": "常规笑脸", "blush": False},
    "satsuki_annoyed": {"label": "鼓腮不满 / 微红", "blush": True},
    "satsuki_soft": {"label": "闭眼开心笑", "blush": False},
    "satsuki_worried": {"label": "担心 / 委屈", "blush": False},
    "satsuki_uneasy": {"label": "不安 / 害羞脸红", "blush": True},
    "satsuki_surprised": {"label": "惊讶", "blush": False},
    "satsuki_furious": {"label": "红眼暴怒", "blush": False},
    "satsuki_distressed": {"label": "崩溃大哭 / 慌乱", "blush": True},
    # 猫姬 (neco)
    "neco_neutral": {"label": "常规 / 伸爪", "blush": False},
    "neco_reverse": {"label": "反向伸爪", "blush": False},
    "neco_shout": {"label": "放电大喊", "blush": False},
    "neco_toast": {"label": "推眼镜举红酒杯", "blush": False},
    "neco_cheer": {"label": "微醺脸红狂喜", "blush": True},
    # 混沌猫姬 (nechaos)
    "nechaos_neutral": {"label": "常规 / 伸爪", "blush": False},
    "nechaos_reverse": {"label": "反向伸爪", "blush": False},
    "nechaos_shout": {"label": "放电咆哮", "blush": False},
    "nechaos_annoyed": {"label": "叼烟不满", "blush": False},
    "nechaos_surprised": {"label": "叼烟惊讶", "blush": False},
    "nechaos_downcast": {"label": "低头叹气 / 吐烟", "blush": False},
    "nechaos_grin": {"label": "抱爪坏笑", "blush": False},
    # 莉兹拜斐 (ries)
    "ries_neutral": {"label": "常规 / 微笑", "blush": False},
    "ries_soft": {"label": "眯眼微笑 / 微红", "blush": True},
    "ries_serious": {"label": "严肃 / 沉稳", "blush": False},
    "ries_reflective": {"label": "闭眼沉思", "blush": False},
    "ries_thoughtful": {"label": "侧脸思考", "blush": False},
    "ries_annoyed": {"label": "皱眉不满", "blush": False},
    "ries_surprised": {"label": "惊讶 / 冒汗", "blush": True},
    "ries_shy": {"label": "害羞红脸", "blush": True},
    "ries_bashful": {"label": "害羞咧嘴笑", "blush": True},
    "ries_eyes_closed": {"label": "侧脸闭眼", "blush": False},
    "ries_doubtful": {"label": "怀疑 / 审视", "blush": False},
    "ries_confident": {"label": "正面自信", "blush": False},
    "ries_stern": {"label": "正面严厉", "blush": False},
    "ries_shout": {"label": "侧身大喊", "blush": False},
}

PORTRAIT_GROUPS: list[tuple[str, str]] = [
    ("sion", "紫苑"),
    ("satsuki", "弓冢五月"),
    ("ries", "莉兹拜斐"),
    ("akiha", "远野秋叶"),
    ("kohaku", "琥珀 / 琥珀博士"),
    ("hisui", "翡翠"),
    ("arc", "爱尔奎特"),
    ("neco", "猫姬"),
    ("nechaos", "混沌猫姬"),
]

SPEAKER_COLORS: dict[str, str] = {
    "sion": "#a78bfa",
    "satsuki": "#fbbf24",
    "ries": "#7dd3fc",
    "akiha": "#fb7185",
    "kohaku": "#f472b6",
    "amber": "#e879f9",
    "hisui": "#2dd4bf",
    "arc": "#fde047",
    "neco": "#fb923c",
    "nechaos": "#94a3b8",
    "osiris": "#38bdf8",
    "mask_voice": "#c084fc",
}

BACKGROUND_META: dict[str, dict[str, str]] = {
    "alley": {"label": "小巷子（夜）", "desc": "BG01 · 夜间小巷"},
    "alley_day": {"label": "小巷子（昼）", "desc": "BG28 · 白天小巷"},
    "city_day": {"label": "白天街道", "desc": "BG00 · 晴朗街景"},
    "sky": {"label": "晴空烈日", "desc": "BG07 · 蓝天白云"},
    "moon": {"label": "苍白满月", "desc": "BG10 · 夜空满月"},
    "pyramid": {"label": "夜间大楼 / 金字塔外景", "desc": "BG14 · 都市夜建筑"},
    "stairs": {"label": "螺旋楼梯（夜）", "desc": "BG125 · 幽暗阶梯"},
    "hall": {"label": "洋馆大厅", "desc": "BG04 · 红毯楼梯大厅"},
    "concert": {"label": "演奏厅", "desc": "BG27 · 剧场礼堂"},
    "vault": {"label": "锁链祭坛 / 密室", "desc": "BG22 · 圣堂密室"},
    "underground": {"label": "地下实验室 / 炼丹洞", "desc": "BG20 · 琥珀地下洞穴"},
    "roof": {"label": "夜间天台", "desc": "BG19 · 月夜屋顶"},
}

# Sensible static fallback background for every native MBAACC stage ID.
STAGE_FALLBACK_BG: dict[int, str] = {
    1: "pyramid",
    2: "hall",
    3: "hall",
    4: "moon",
    5: "hall",
    6: "roof",
    7: "roof",
    8: "alley",
    9: "underground",
    10: "alley",
    12: "hall",
    13: "vault",
    16: "alley",
    17: "alley",
    18: "moon",
    19: "sky",
    20: "sky",
    21: "vault",
    22: "underground",
    23: "underground",
    24: "city_day",
    25: "hall",
    26: "moon",
    27: "vault",
    28: "pyramid",
    29: "vault",
    30: "alley",
    31: "vault",
    32: "city_day",
    34: "concert",
    35: "vault",
    36: "sky",
    37: "pyramid",
    38: "pyramid",
    39: "moon",
    40: "underground",
    41: "city_day",
    42: "alley",
    43: "vault",
    44: "vault",
    45: "sky",
    46: "sky",
    47: "moon",
    48: "city_day",
    49: "underground",
    50: "vault",
    51: "underground",
    52: "pyramid",
    53: "alley",
    54: "moon",
    55: "alley",
    56: "stairs",
    57: "vault",
    58: "vault",
    59: "moon",
}


def synthesize_stage57(stage58_path: Path, dest_path: Path) -> None:
    """Create a faithful palette-graded preview for stage 57 (G的餐桌1) from stage 58 (G的餐桌2).

    Stock 0003.p omits map_infobg57.dds and chr_stsel_view57.dds. BG57 shares exact geometry
    with BG58 but uses teal sky (upper ~42%) and warm sandstone pillars/floor (lower ~58%)
    instead of BG58's crimson tint.
    """
    with Image.open(stage58_path) as im:
        rgba = np.asarray(im.convert("RGBA"), dtype=np.float32)
    h = rgba.shape[0]
    lum = np.clip(rgba[:, :, 0] / 255.0, 0.0, 1.0)
    y_norm = np.linspace(0.0, 1.0, h, dtype=np.float32)[:, None]
    sky_mask = np.clip((0.46 - y_norm) / 0.14, 0.0, 1.0)
    stone_mask = 1.0 - sky_mask

    # Measured RGB ratios from bg57.dat vs bg58.dat layers 0-2 (sky) and 3-5 (pillars/floor)
    r = lum * (sky_mask * 155.0 + stone_mask * 235.0)
    g = lum * (sky_mask * 238.0 + stone_mask * 152.0)
    b = lum * (sky_mask * 242.0 + stone_mask * 96.0)

    out = rgba.copy()
    out[:, :, 0] = np.clip(r, 0, 255)
    out[:, :, 1] = np.clip(g, 0, 255)
    out[:, :, 2] = np.clip(b, 0, 255)
    Image.fromarray(out.astype(np.uint8), "RGBA").save(dest_path)


def prepare_stage_thumbnails(native_stages: dict[int, str], game_dir: Path) -> list[dict[str, object]]:
    """Copy or extract preview PNG thumbnails for every native stage in 0000.p bg/bglist.ini."""
    ASSETS_STAGES_DIR.mkdir(parents=True, exist_ok=True)
    sorted_sids = sorted(native_stages)
    # Process stage 57 last so stage 58 is already materialized on a clean checkout.
    ordered_sids = [sid for sid in sorted_sids if sid != 57] + ([57] if 57 in native_stages else [])

    def extract_from_pack(pack: FilePac, read_entry, sid: int, dest: Path) -> bool:
        for ext in ("dds", "png"):
            entry = f"grp/nextstage_aa/info_bg/map_infobg{sid:02d}.{ext}"
            if entry in pack.entries:
                im = opening(read_entry(entry))
                bbox = im.getbbox()
                if bbox:
                    im = im.crop(bbox)
                im.thumbnail((238, 99), Image.Resampling.LANCZOS)
                im.save(dest)
                return True
        return False

    with ExitStack() as stack:
        pack3: FilePac | None = None
        read_pack3 = None
        for sid in ordered_sids:
            dest = ASSETS_STAGES_DIR / f"stage{sid}.png"
            if pack3 is None:
                pack3 = FilePac(game_dir / "0003.p")
                read_pack3 = stack.enter_context(pack3.batch_reader())
            extracted = extract_from_pack(pack3, read_pack3, sid, dest)
            if not extracted:
                if sid == 57:
                    stage58_src = ASSETS_STAGES_DIR / "stage58.png"
                    if not stage58_src.is_file() and not extract_from_pack(pack3, read_pack3, 58, stage58_src):
                        raise FileNotFoundError(f"Could not locate or extract thumbnail for stage {sid}")
                    synthesize_stage57(stage58_src, dest)
                else:
                    raise FileNotFoundError(f"Could not locate or extract thumbnail for stage {sid}")

            # Verify saved thumbnail is readable
            with Image.open(dest) as check_im:
                check_im.verify()

    return [
        {
            "id": sid,
            "name": STAGES.get(sid, f"场地 {sid}"),
            "dat": native_stages[sid],
            "default_bg": STAGE_FALLBACK_BG.get(sid, "alley"),
            "thumb": f"./drama_editor_assets/stages/stage{sid}.png",
        }
        for sid in sorted_sids
    ]


def collect_editor_data(game_dir: Path) -> dict[str, object]:
    """Read library.json, all 19 chapters, and stage metadata into one embedded JSON payload."""
    spec = json.loads((AUTHOR / "library.json").read_text(encoding="utf-8"))
    native_stages = stage_assets(game_dir)
    stages_list = prepare_stage_thumbnails(native_stages, game_dir)

    # Verify every portrait in library.json has metadata
    portraits_list: list[dict[str, object]] = []
    for pid, dds_path in spec["portraits"].items():
        prefix = pid.partition("_")[0]
        meta = PORTRAIT_META.get(pid)
        if meta is None:
            meta = {"label": pid.partition("_")[2], "blush": False}
        portraits_list.append({
            "id": pid,
            "group": prefix,
            "label": meta["label"],
            "blush": bool(meta["blush"]),
            "source": dds_path,
            "path": f"../../extra/drama/portraits/{pid}.png",
        })

    backgrounds_list: list[dict[str, object]] = []
    for bg_id, src_path in spec["backgrounds"].items():
        meta = BACKGROUND_META.get(bg_id, {"label": bg_id, "desc": src_path})
        backgrounds_list.append({
            "id": bg_id,
            "label": meta["label"],
            "desc": meta["desc"],
            "path": f"../../extra/drama/backgrounds/{bg_id}.png",
        })

    speakers_map: dict[str, dict[str, object]] = {}
    for sid, info in spec["speakers"].items():
        default_portrait = info.get("portrait", "")
        group = default_portrait.partition("_")[0] if default_portrait else ""
        speakers_map[sid] = {
            "id": sid,
            "name": info["name"],
            "portrait": default_portrait,
            "group": group,
            "color": SPEAKER_COLORS.get(sid, "#94a3b8"),
        }

    albums_out: list[dict[str, object]] = []
    chapters_out: dict[str, dict[str, object]] = {}
    total_cues = 0

    for album in spec["albums"]:
        aid = album["id"]
        ch_refs = []
        for idx, ch in enumerate(album["chapters"], 1):
            track = f"{idx:02d}"
            key = f"{aid}/{track}"
            t_path = AUTHOR / "transcripts" / aid / f"{track}.json"
            raw = json.loads(t_path.read_text(encoding="utf-8"))
            cues_compact = []
            for c_idx, cue in enumerate(raw["cues"]):
                cues_compact.append({
                    "i": c_idx,
                    "start_ms": cue["start_ms"],
                    "end_ms": cue["end_ms"],
                    "speaker": cue["speaker"],
                    "portrait": cue.get("portrait", ""),
                    "zh": cue.get("zh", ""),
                    "ja": cue.get("ja", ""),
                    "kind": cue.get("kind", ""),
                })
            total_cues += len(cues_compact)
            scenes_clean = []
            for sc in raw["scenes"]:
                item: dict[str, object] = {
                    "start_ms": sc["start_ms"],
                    "background": sc["background"],
                }
                if "stage" in sc:
                    item["stage"] = sc["stage"]
                if "cast" in sc:
                    item["cast"] = list(sc["cast"])
                scenes_clean.append(item)
            chapters_out[key] = {
                "key": key,
                "album_id": aid,
                "album_title": album["title"],
                "track": track,
                "title": ch["title"],
                "original": ch["original"],
                "description": ch["description"],
                "duration_ms": raw["duration_ms"],
                "audio": f"../../extra/drama/chapters/{aid}/{track}.ogg",
                "scenes": scenes_clean,
                "cues": cues_compact,
            }
            ch_refs.append({
                "key": key,
                "track": track,
                "title": ch["title"],
                "cue_count": len(cues_compact),
            })
        albums_out.append({
            "id": aid,
            "title": album["title"],
            "original": album["original"],
            "chapters": ch_refs,
        })

    return {
        "meta": {
            "total_chapters": len(chapters_out),
            "total_cues": total_cues,
            "total_portraits": len(portraits_list),
            "total_backgrounds": len(backgrounds_list),
            "total_stages": len(stages_list),
        },
        "portrait_groups": [{"id": gid, "name": gname} for gid, gname in PORTRAIT_GROUPS],
        "speakers": speakers_map,
        "portraits": portraits_list,
        "backgrounds": backgrounds_list,
        "stages": stages_list,
        "albums": albums_out,
        "chapters": chapters_out,
    }


def safe_embed_json(obj: object) -> str:
    """Serialize JSON safely for inline <script> inclusion."""
    text = json.dumps(obj, ensure_ascii=False, separators=(",", ":"))
    return (
        text.replace("</", "<\\/")
        .replace("\u2028", "\\u2028")
        .replace("\u2029", "\\u2029")
    )


HTML_TEMPLATE = r"""<!DOCTYPE html>
<html lang="zh-CN">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>MBAACC 广播剧可视化编辑器</title>
<style>
:root {
  --bg-0: #0a0d14;
  --bg-1: #111622;
  --bg-2: #171e2e;
  --bg-3: #1e273c;
  --bg-hover: #24304a;
  --border: #28344f;
  --border-strong: #3a4c73;
  --text-0: #f1f5f9;
  --text-1: #cbd5e1;
  --text-2: #8a9bb8;
  --text-3: #64748b;
  --accent: #748ffc;
  --accent-strong: #5c7cfa;
  --accent-bg: rgba(92, 124, 250, 0.16);
  --gold: #fbbf24;
  --gold-bg: rgba(251, 191, 36, 0.14);
  --danger: #f87171;
  --danger-bg: rgba(248, 113, 113, 0.14);
  --ok: #34d399;
  --mono: "Cascadia Mono", "Consolas", "SFMono-Regular", monospace;
  --sans: "Microsoft YaHei UI", "Microsoft YaHei", "PingFang SC", "Noto Sans SC", system-ui, sans-serif;
  --radius: 8px;
}

* { box-sizing: border-box; }
html, body {
  margin: 0;
  padding: 0;
  height: 100%;
  overflow: hidden;
  background: var(--bg-0);
  color: var(--text-0);
  font-family: var(--sans);
  font-size: 13px;
  -webkit-font-smoothing: antialiased;
}

button, input, select {
  font-family: inherit;
  font-size: inherit;
  color: inherit;
}

/* Scrollbars */
::-webkit-scrollbar { width: 8px; height: 8px; }
::-webkit-scrollbar-track { background: var(--bg-0); }
::-webkit-scrollbar-thumb { background: #2c3854; border-radius: 4px; }
::-webkit-scrollbar-thumb:hover { background: #41527a; }

.app {
  display: flex;
  flex-direction: column;
  height: 100vh;
}

/* Header */
.topbar {
  background: linear-gradient(180deg, #131928 0%, #0f1420 100%);
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
  z-index: 20;
}

.topbar-row {
  display: flex;
  align-items: center;
  gap: 8px;
  padding: 7px 14px;
  flex-wrap: wrap;
}

.topbar-row + .topbar-row {
  border-top: 1px solid rgba(40, 52, 79, 0.65);
  background: rgba(10, 13, 20, 0.45);
  padding: 6px 14px;
}

.brand {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-right: 4px;
}

.brand-mark {
  width: 26px;
  height: 26px;
  border-radius: 6px;
  background: linear-gradient(135deg, #5c7cfa 0%, #9b2c68 100%);
  display: grid;
  place-items: center;
  font-weight: 800;
  font-size: 12px;
  color: #fff;
  letter-spacing: -0.5px;
  box-shadow: 0 0 12px rgba(92, 124, 250, 0.35);
}

.brand-title {
  font-weight: 700;
  font-size: 14px;
  letter-spacing: 0.3px;
  color: var(--text-0);
  white-space: nowrap;
}

.brand-sub {
  font-size: 11px;
  color: var(--text-2);
  white-space: nowrap;
}

.chapter-nav {
  display: flex;
  align-items: center;
  gap: 4px;
}

select, .input-text {
  background: var(--bg-2);
  border: 1px solid var(--border);
  border-radius: 6px;
  padding: 5px 9px;
  color: var(--text-0);
  outline: none;
  transition: border-color 0.15s, background 0.15s;
}

select:hover, .input-text:hover { border-color: var(--border-strong); }
select:focus, .input-text:focus { border-color: var(--accent); background: var(--bg-3); }

#chapterSelect {
  min-width: 280px;
  max-width: 360px;
  font-weight: 600;
}

.btn {
  display: inline-flex;
  align-items: center;
  justify-content: center;
  gap: 5px;
  padding: 5px 10px;
  border-radius: 6px;
  border: 1px solid var(--border);
  background: var(--bg-2);
  color: var(--text-1);
  cursor: pointer;
  white-space: nowrap;
  transition: all 0.14s ease;
  user-select: none;
}

.btn:hover:not(:disabled) {
  background: var(--bg-hover);
  border-color: var(--border-strong);
  color: var(--text-0);
}

.btn:active:not(:disabled) { transform: translateY(1px); }
.btn:disabled { opacity: 0.42; cursor: not-allowed; }

.btn-icon { padding: 5px 8px; }

.btn-primary {
  background: linear-gradient(135deg, #5c7cfa 0%, #4c6ef5 100%);
  border-color: #748ffc;
  color: #fff;
  font-weight: 600;
  box-shadow: 0 2px 10px rgba(76, 110, 245, 0.35);
}
.btn-primary:hover:not(:disabled) {
  background: linear-gradient(135deg, #748ffc 0%, #5c7cfa 100%);
  border-color: #91a7ff;
  color: #fff;
}

.btn-gold {
  background: var(--gold-bg);
  border-color: rgba(251, 191, 36, 0.45);
  color: var(--gold);
}
.btn-gold:hover:not(:disabled) {
  background: rgba(251, 191, 36, 0.24);
  border-color: var(--gold);
  color: #fde68a;
}

.btn-danger {
  background: var(--danger-bg);
  border-color: rgba(248, 113, 113, 0.35);
  color: var(--danger);
}
.btn-danger:hover:not(:disabled) {
  background: rgba(248, 113, 113, 0.25);
  border-color: var(--danger);
  color: #fecaca;
}

.btn-sm { padding: 3px 8px; font-size: 12px; }

.spacer { flex: 1; }

.save-badge {
  display: inline-flex;
  align-items: center;
  gap: 6px;
  padding: 4px 10px;
  border-radius: 999px;
  background: var(--bg-2);
  border: 1px solid var(--border);
  font-size: 12px;
  color: var(--text-2);
  white-space: nowrap;
}
.save-badge.has-edits {
  background: rgba(251, 191, 36, 0.1);
  border-color: rgba(251, 191, 36, 0.38);
  color: #fde68a;
}
.save-dot {
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: var(--ok);
}
.save-badge.has-edits .save-dot {
  background: var(--gold);
  box-shadow: 0 0 8px var(--gold);
}

/* Filter bar */
.search-wrap {
  position: relative;
  display: flex;
  align-items: center;
  width: 250px;
}
.search-wrap input {
  width: 100%;
  padding-right: 26px;
}
.search-clear {
  position: absolute;
  right: 5px;
  background: none;
  border: none;
  color: var(--text-2);
  cursor: pointer;
  padding: 2px 5px;
  font-size: 14px;
  line-height: 1;
}
.search-clear:hover { color: var(--text-0); }

.pill-group {
  display: inline-flex;
  background: var(--bg-1);
  border: 1px solid var(--border);
  border-radius: 7px;
  padding: 2px;
  gap: 2px;
}

.pill-btn {
  border: none;
  background: transparent;
  color: var(--text-2);
  padding: 4px 10px;
  border-radius: 5px;
  cursor: pointer;
  font-size: 12px;
  transition: all 0.14s;
  white-space: nowrap;
}
.pill-btn:hover { color: var(--text-0); background: rgba(255,255,255,0.05); }
.pill-btn.active {
  background: var(--accent-strong);
  color: #fff;
  font-weight: 600;
}

.filter-meta {
  font-size: 12px;
  color: var(--text-2);
  display: flex;
  align-items: center;
  gap: 8px;
}

.shortcut-hint {
  font-size: 11px;
  color: var(--text-3);
  background: var(--bg-1);
  border: 1px solid rgba(40,52,79,0.6);
  border-radius: 5px;
  padding: 3px 8px;
  white-space: nowrap;
}

/* Main workspace split */
.workspace {
  display: flex;
  flex: 1;
  min-height: 0;
  overflow: hidden;
}

/* Left Timeline */
.timeline-pane {
  width: 56%;
  min-width: 440px;
  display: flex;
  flex-direction: column;
  border-right: 1px solid var(--border);
  background: var(--bg-0);
}

.chapter-banner {
  padding: 9px 14px;
  background: linear-gradient(90deg, rgba(92,124,250,0.08), rgba(15,20,32,0.2));
  border-bottom: 1px solid var(--border);
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 12px;
  flex-shrink: 0;
}
.chapter-banner-title {
  font-weight: 700;
  font-size: 14px;
  color: var(--text-0);
}
.chapter-banner-desc {
  font-size: 12px;
  color: var(--text-2);
  margin-top: 2px;
}
.chapter-banner-stats {
  font-family: var(--mono);
  font-size: 11px;
  color: var(--text-2);
  text-align: right;
  white-space: nowrap;
}

.timeline-list {
  flex: 1;
  overflow-y: auto;
  padding: 10px 12px 48px 12px;
  display: flex;
  flex-direction: column;
  gap: 7px;
}

/* Scene Divider Card */
.scene-card {
  display: flex;
  align-items: center;
  gap: 10px;
  padding: 8px 10px;
  border-radius: var(--radius);
  background: linear-gradient(135deg, #161f33 0%, #121827 100%);
  border: 1px solid #2e4066;
  border-left: 4px solid var(--accent);
  box-shadow: 0 2px 8px rgba(0, 0, 0, 0.28);
  margin-top: 4px;
}

.scene-card.modified {
  border-color: rgba(251, 191, 36, 0.45);
  border-left-color: var(--gold);
  background: linear-gradient(135deg, #221d14 0%, #151926 100%);
}

.scene-thumb-wrap {
  width: 84px;
  height: 48px;
  border-radius: 5px;
  overflow: hidden;
  border: 1px solid rgba(255,255,255,0.14);
  background: #000;
  flex-shrink: 0;
  position: relative;
}
.scene-thumb-wrap img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  object-position: left center;
  display: block;
}

.scene-info {
  flex: 1;
  min-width: 0;
}
.scene-head {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}
.scene-time {
  font-family: var(--mono);
  font-size: 11px;
  padding: 1px 6px;
  border-radius: 4px;
  background: rgba(92,124,250,0.2);
  color: #a5b4fc;
}
.scene-kind {
  font-size: 11px;
  padding: 1px 6px;
  border-radius: 4px;
  font-weight: 600;
}
.scene-kind.native {
  background: rgba(56, 189, 248, 0.16);
  color: #7dd3fc;
}
.scene-kind.static {
  background: rgba(167, 139, 250, 0.16);
  color: #c4b5fd;
}
.scene-title {
  font-weight: 700;
  font-size: 13px;
  color: var(--text-0);
}
.scene-sub {
  font-size: 11px;
  color: var(--text-2);
  margin-top: 3px;
  font-family: var(--mono);
}

.scene-actions {
  display: flex;
  align-items: center;
  gap: 5px;
  flex-shrink: 0;
}

/* Cue Card */
.cue-card {
  display: flex;
  align-items: flex-start;
  gap: 10px;
  padding: 8px 10px;
  border-radius: var(--radius);
  background: var(--bg-1);
  border: 1px solid rgba(40, 52, 79, 0.72);
  border-left: 3px solid transparent;
  cursor: pointer;
  transition: background 0.12s, border-color 0.12s, box-shadow 0.12s;
}

.cue-card:hover {
  background: var(--bg-2);
  border-color: var(--border-strong);
}

.cue-card.modified {
  border-left-color: var(--gold);
  background: linear-gradient(90deg, rgba(251,191,36,0.08) 0%, var(--bg-1) 28%);
}

.cue-card.selected {
  background: #1b2439;
  border-color: var(--accent);
  border-left: 3px solid var(--accent);
  box-shadow: 0 0 0 1px rgba(116, 143, 252, 0.35), 0 4px 14px rgba(0, 0, 0, 0.3);
}

.cue-card.selected.modified {
  border-left-color: var(--gold);
}

.cue-card.playing {
  box-shadow: 0 0 0 1px rgba(52, 211, 153, 0.65), 0 0 16px rgba(52, 211, 153, 0.18);
}

.cue-meta-col {
  width: 58px;
  flex-shrink: 0;
  display: flex;
  flex-direction: column;
  align-items: flex-end;
  gap: 2px;
  padding-top: 2px;
}
.cue-num {
  font-family: var(--mono);
  font-weight: 700;
  font-size: 12px;
  color: var(--text-1);
}
.cue-time {
  font-family: var(--mono);
  font-size: 11px;
  color: var(--text-2);
}
.cue-dur {
  font-family: var(--mono);
  font-size: 10px;
  color: var(--text-3);
}

.cue-avatar {
  width: 54px;
  height: 54px;
  border-radius: 7px;
  background: radial-gradient(circle at 50% 60%, #242f49 0%, #121723 100%);
  border: 1px solid rgba(255,255,255,0.1);
  flex-shrink: 0;
  overflow: hidden;
  display: flex;
  align-items: flex-end;
  justify-content: center;
  position: relative;
}
.cue-avatar img {
  width: 100%;
  height: 100%;
  object-fit: contain;
  object-position: center bottom;
  display: block;
}
.cue-avatar.none {
  align-items: center;
  font-size: 11px;
  color: var(--text-3);
}

.cue-body {
  flex: 1;
  min-width: 0;
}

.cue-top {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
  margin-bottom: 4px;
}

.speaker-pill {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  padding: 1px 8px;
  border-radius: 999px;
  font-size: 11px;
  font-weight: 700;
  background: rgba(255,255,255,0.07);
  border: 1px solid rgba(255,255,255,0.12);
}
.speaker-dot {
  width: 6px;
  height: 6px;
  border-radius: 50%;
}

.expr-pill {
  font-size: 11px;
  padding: 1px 7px;
  border-radius: 4px;
  background: rgba(148, 163, 184, 0.12);
  color: var(--text-1);
}

.badge-mod {
  font-size: 10px;
  font-weight: 700;
  padding: 1px 6px;
  border-radius: 4px;
  background: var(--gold-bg);
  color: var(--gold);
  border: 1px solid rgba(251, 191, 36, 0.4);
}

.badge-warn {
  font-size: 10px;
  font-weight: 600;
  padding: 1px 6px;
  border-radius: 4px;
  background: var(--danger-bg);
  color: #fca5a5;
  border: 1px solid rgba(248, 113, 113, 0.35);
}

.cue-zh {
  font-size: 13.5px;
  line-height: 1.48;
  color: var(--text-0);
  white-space: pre-wrap;
  word-break: break-word;
}
.cue-zh.empty {
  color: var(--text-3);
  font-style: italic;
}

.cue-ja {
  font-size: 11.5px;
  line-height: 1.4;
  color: var(--text-2);
  margin-top: 2px;
  white-space: pre-wrap;
  word-break: break-word;
}

.cue-actions {
  display: flex;
  flex-direction: column;
  gap: 5px;
  flex-shrink: 0;
  align-items: flex-end;
}

.empty-state {
  text-align: center;
  padding: 48px 20px;
  color: var(--text-2);
}

/* Right Inspector */
.inspector-pane {
  width: 44%;
  min-width: 390px;
  display: flex;
  flex-direction: column;
  background: var(--bg-1);
  min-height: 0;
}

/* 4:3 ED Game Preview */
.preview-section {
  padding: 10px 14px 8px;
  background: #0c101a;
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.ed-stage-wrap {
  width: 100%;
  max-width: 416px;
  aspect-ratio: 4 / 3;
  margin: 0 auto;
  position: relative;
  overflow: hidden;
  border-radius: 6px;
  border: 1px solid #354569;
  background: #000;
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.55);
  user-select: none;
}

.ed-bg {
  position: absolute;
  inset: 0;
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
}
.ed-bg.native-stage {
  object-position: left center;
}

.ed-top-tag {
  position: absolute;
  top: 7px;
  right: 8px;
  z-index: 4;
  font-size: 11px;
  padding: 2px 8px;
  border-radius: 4px;
  background: rgba(8, 12, 24, 0.76);
  border: 1px solid rgba(255, 255, 255, 0.22);
  color: #e2e8f0;
  backdrop-filter: blur(4px);
}

.ed-cue-tag {
  position: absolute;
  top: 7px;
  left: 8px;
  z-index: 4;
  font-family: var(--mono);
  font-size: 11px;
  padding: 2px 7px;
  border-radius: 4px;
  background: rgba(8, 12, 24, 0.76);
  border: 1px solid rgba(255, 255, 255, 0.18);
  color: #cbd5e1;
}

/* Authentic ED Portrait resting flush on the top white bar of the dialogue strip */
.ed-portrait {
  position: absolute;
  left: 1.5%;
  bottom: 30.5%;
  height: 49%;
  width: auto;
  max-width: 44%;
  object-fit: contain;
  object-position: center bottom;
  z-index: 2;
  filter: drop-shadow(0 2px 6px rgba(0, 0, 0, 0.65));
  pointer-events: none;
}

.ed-nameplate {
  position: absolute;
  left: 26%;
  bottom: 31.2%;
  z-index: 3;
  font-size: 15px;
  font-weight: 800;
  font-style: italic;
  letter-spacing: 1px;
  color: #ffffff;
  text-shadow:
    -1.5px -1.5px 0 #0b0f1c,
     1.5px -1.5px 0 #0b0f1c,
    -1.5px  1.5px 0 #0b0f1c,
     1.5px  1.5px 0 #0b0f1c,
     0px    2px   6px rgba(0, 0, 0, 0.9);
  pointer-events: none;
}
.ed-nameplate.no-portrait {
  left: 8%;
}

/* ED Dialogue Strip */
.ed-dialogue-box {
  position: absolute;
  left: 0;
  right: 0;
  bottom: 4.5%;
  height: 26%;
  background: rgba(7, 11, 23, 0.8);
  border-top: 2px solid #ffffff;
  border-bottom: 2px solid #ffffff;
  z-index: 3;
  padding: 9px 26px 8px 34px;
  display: flex;
  align-items: flex-start;
  overflow: hidden;
}

.ed-dialogue-text {
  font-size: 14.5px;
  line-height: 1.52;
  font-weight: 500;
  color: #ffffff;
  text-shadow: 0 1px 3px rgba(0, 0, 0, 0.95);
  white-space: pre-wrap;
  word-break: break-word;
}
.ed-dialogue-text.empty {
  color: rgba(255, 255, 255, 0.45);
  font-style: italic;
}

.ed-cursor {
  display: inline-block;
  width: 9px;
  height: 11px;
  margin-left: 5px;
  vertical-align: -1px;
  border: 1.5px solid #fff;
  background: repeating-linear-gradient(180deg, #fff 0 1.5px, transparent 1.5px 3.5px);
  animation: edBlink 1.1s steps(2, start) infinite;
}
@keyframes edBlink {
  0%, 49% { opacity: 1; }
  50%, 100% { opacity: 0.25; }
}

/* Audio Player Strip */
.audio-strip {
  display: flex;
  align-items: center;
  gap: 7px;
  padding: 7px 14px;
  background: var(--bg-2);
  border-bottom: 1px solid var(--border);
  flex-shrink: 0;
}

.audio-time {
  font-family: var(--mono);
  font-size: 11px;
  color: var(--text-1);
  min-width: 102px;
  text-align: center;
}

.audio-progress {
  flex: 1;
  height: 6px;
  background: var(--bg-0);
  border-radius: 999px;
  overflow: hidden;
  border: 1px solid var(--border);
  cursor: pointer;
  position: relative;
}
.audio-progress-fill {
  height: 100%;
  width: 0%;
  background: linear-gradient(90deg, var(--accent), #38bdf8);
  transition: width 0.06s linear;
}
.audio-progress-cue {
  position: absolute;
  top: 0;
  bottom: 0;
  background: rgba(251, 191, 36, 0.42);
  pointer-events: none;
}

.vol-wrap {
  display: flex;
  align-items: center;
  gap: 4px;
  font-size: 12px;
  color: var(--text-2);
}
.vol-wrap input[type="range"] {
  width: 68px;
  accent-color: var(--accent);
}

/* Inspector Tabs */
.tab-bar {
  display: flex;
  border-bottom: 1px solid var(--border);
  background: #101522;
  padding: 0 12px;
  gap: 4px;
  flex-shrink: 0;
}

.tab-btn {
  padding: 9px 14px;
  border: none;
  background: transparent;
  color: var(--text-2);
  font-weight: 600;
  cursor: pointer;
  border-bottom: 2px solid transparent;
  transition: all 0.14s;
}
.tab-btn:hover { color: var(--text-0); }
.tab-btn.active {
  color: #a5b4fc;
  border-bottom-color: var(--accent);
}

.tab-panel {
  flex: 1;
  min-height: 0;
  overflow-y: auto;
  padding: 11px 14px 28px;
  display: none;
}
.tab-panel.active { display: block; }

/* Portrait Picker */
.panel-toolbar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  flex-wrap: wrap;
  margin-bottom: 9px;
}

.cue-status-line {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
  font-size: 12px;
  color: var(--text-1);
}

.check-label {
  display: inline-flex;
  align-items: center;
  gap: 5px;
  font-size: 12px;
  color: var(--text-1);
  cursor: pointer;
  user-select: none;
}
.check-label input { accent-color: var(--accent); }

.notice-box {
  padding: 7px 10px;
  border-radius: 6px;
  font-size: 12px;
  margin-bottom: 9px;
  line-height: 1.45;
}
.notice-box.info {
  background: var(--accent-bg);
  border: 1px solid rgba(116, 143, 252, 0.35);
  color: #c7d2fe;
}
.notice-box.warn {
  background: var(--gold-bg);
  border: 1px solid rgba(251, 191, 36, 0.4);
  color: #fde68a;
}

.group-header {
  font-size: 12px;
  font-weight: 700;
  color: var(--text-1);
  padding: 6px 2px 4px;
  margin-top: 8px;
  border-bottom: 1px solid rgba(40, 52, 79, 0.7);
  margin-bottom: 8px;
  display: flex;
  align-items: center;
  justify-content: space-between;
}
.group-header:first-child { margin-top: 0; }

.portrait-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(112px, 1fr));
  gap: 8px;
}

.portrait-card {
  background: var(--bg-2);
  border: 1px solid var(--border);
  border-radius: 7px;
  padding: 6px;
  cursor: pointer;
  display: flex;
  flex-direction: column;
  align-items: center;
  gap: 4px;
  position: relative;
  transition: all 0.12s;
  text-align: center;
}
.portrait-card:hover {
  background: var(--bg-hover);
  border-color: var(--border-strong);
  transform: translateY(-1px);
}
.portrait-card.active {
  background: rgba(92, 124, 250, 0.18);
  border-color: var(--accent);
  box-shadow: 0 0 0 1px var(--accent);
}
.portrait-card.is-orig {
  border-color: rgba(52, 211, 153, 0.45);
}
.portrait-card.active.is-orig {
  border-color: var(--accent);
}

.portrait-img-box {
  width: 92px;
  height: 86px;
  border-radius: 5px;
  background: radial-gradient(circle at 50% 65%, #273452 0%, #111622 100%);
  display: flex;
  align-items: flex-end;
  justify-content: center;
  overflow: hidden;
}
.portrait-img-box img {
  width: 100%;
  height: 100%;
  object-fit: contain;
  object-position: center bottom;
}

.portrait-card-label {
  font-size: 12px;
  font-weight: 600;
  color: var(--text-0);
  line-height: 1.25;
}
.portrait-card-id {
  font-family: var(--mono);
  font-size: 10px;
  color: var(--text-2);
  word-break: break-all;
}

.key-badge {
  position: absolute;
  top: 5px;
  left: 5px;
  width: 18px;
  height: 18px;
  border-radius: 4px;
  background: rgba(10, 13, 20, 0.85);
  border: 1px solid rgba(255, 255, 255, 0.2);
  color: #cbd5e1;
  font-family: var(--mono);
  font-size: 10px;
  font-weight: 700;
  display: grid;
  place-items: center;
}

.orig-badge {
  position: absolute;
  top: 5px;
  right: 5px;
  padding: 1px 5px;
  border-radius: 4px;
  background: rgba(52, 211, 153, 0.22);
  border: 1px solid rgba(52, 211, 153, 0.55);
  color: #6ee7b7;
  font-size: 10px;
  font-weight: 700;
}

/* Scene Picker */
.mode-switch {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 6px;
  margin-bottom: 10px;
}

.mode-btn {
  padding: 8px 10px;
  border-radius: 7px;
  border: 1px solid var(--border);
  background: var(--bg-2);
  color: var(--text-1);
  cursor: pointer;
  text-align: left;
  transition: all 0.14s;
}
.mode-btn:hover { background: var(--bg-hover); border-color: var(--border-strong); }
.mode-btn.active {
  background: var(--accent-bg);
  border-color: var(--accent);
  color: var(--text-0);
  box-shadow: 0 0 0 1px rgba(116,143,252,0.3);
}
.mode-btn-title { font-weight: 700; font-size: 12.5px; }
.mode-btn-sub { font-size: 11px; color: var(--text-2); margin-top: 2px; }
.mode-btn.active .mode-btn-sub { color: #c7d2fe; }

.flashback-box {
  background: rgba(251, 191, 36, 0.08);
  border: 1px solid rgba(251, 191, 36, 0.35);
  border-radius: 7px;
  padding: 9px 10px;
  margin-bottom: 10px;
}
.flashback-row {
  display: flex;
  align-items: center;
  gap: 6px;
  flex-wrap: wrap;
}
.flashback-num {
  width: 68px;
  text-align: center;
  font-family: var(--mono);
  font-weight: 700;
  padding: 4px 6px;
}
.flashback-preview {
  margin-top: 6px;
  font-size: 11.5px;
  color: #fde68a;
  line-height: 1.45;
}

.subtab-bar {
  display: flex;
  align-items: center;
  justify-content: space-between;
  gap: 8px;
  margin-bottom: 9px;
  flex-wrap: wrap;
}

.stage-controls {
  display: flex;
  align-items: center;
  gap: 8px;
  margin-bottom: 9px;
  flex-wrap: wrap;
}
.stage-controls input { flex: 1; min-width: 150px; }

.bg-grid {
  display: grid;
  grid-template-columns: repeat(auto-fill, minmax(146px, 1fr));
  gap: 8px;
}

.bg-card {
  background: var(--bg-2);
  border: 1px solid var(--border);
  border-radius: 7px;
  overflow: hidden;
  cursor: pointer;
  transition: all 0.12s;
  display: flex;
  flex-direction: column;
}
.bg-card:hover {
  border-color: var(--border-strong);
  transform: translateY(-1px);
  background: var(--bg-hover);
}
.bg-card.active {
  border-color: var(--accent);
  box-shadow: 0 0 0 1px var(--accent), 0 0 14px rgba(92,124,250,0.28);
}

.bg-thumb {
  width: 100%;
  aspect-ratio: 16 / 10;
  background: #000;
  position: relative;
  overflow: hidden;
}
.bg-thumb img {
  width: 100%;
  height: 100%;
  object-fit: cover;
  display: block;
}
.bg-thumb.native img {
  object-position: left center;
}
.bg-id-tag {
  position: absolute;
  top: 5px;
  left: 5px;
  padding: 1px 6px;
  border-radius: 4px;
  background: rgba(8, 12, 24, 0.84);
  border: 1px solid rgba(255,255,255,0.2);
  color: #e2e8f0;
  font-family: var(--mono);
  font-size: 10.5px;
  font-weight: 700;
}

.bg-card-body {
  padding: 6px 8px;
}
.bg-card-title {
  font-size: 12px;
  font-weight: 700;
  color: var(--text-0);
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}
.bg-card-sub {
  font-size: 10.5px;
  color: var(--text-2);
  margin-top: 2px;
  white-space: nowrap;
  overflow: hidden;
  text-overflow: ellipsis;
}

/* Toast */
.toast-container {
  position: fixed;
  bottom: 18px;
  left: 50%;
  transform: translateX(-50%);
  z-index: 999;
  display: flex;
  flex-direction: column;
  gap: 6px;
  pointer-events: none;
}
.toast {
  padding: 9px 16px;
  border-radius: 8px;
  background: rgba(17, 22, 34, 0.96);
  border: 1px solid var(--accent);
  color: var(--text-0);
  font-size: 13px;
  font-weight: 600;
  box-shadow: 0 8px 24px rgba(0, 0, 0, 0.55);
  animation: toastIn 0.18s ease-out;
}
.toast.warn { border-color: var(--gold); color: #fde68a; }
.toast.err { border-color: var(--danger); color: #fecaca; }
@keyframes toastIn {
  from { opacity: 0; transform: translateY(8px); }
  to { opacity: 1; transform: translateY(0); }
}

@media (max-width: 1024px) {
  .workspace { flex-direction: column; overflow-y: auto; }
  .timeline-pane, .inspector-pane { width: 100%; min-width: 0; height: auto; }
  .timeline-pane { max-height: 55vh; }
}
</style>
</head>
<body>
<div class="app">
  <header class="topbar">
    <div class="topbar-row">
      <div class="brand">
        <div class="brand-mark">MB</div>
        <div>
          <div class="brand-title">MBAACC 广播剧可视化编辑器</div>
          <div class="brand-sub" id="brandSub">19 章节 · 1,626 句 · 离线免服务器</div>
        </div>
      </div>

      <div class="chapter-nav">
        <button class="btn btn-icon" id="prevChapterBtn" title="上一章节">◀</button>
        <select id="chapterSelect" title="选择广播剧章节"></select>
        <button class="btn btn-icon" id="nextChapterBtn" title="下一章节">▶</button>
      </div>

      <div class="save-badge" id="saveBadge" title="所有修改已自动保存到浏览器 localStorage">
        <span class="save-dot"></span>
        <span id="saveBadgeText">已自动暂存 0 处表情修改 / 0 处背景修改</span>
      </div>

      <div class="spacer"></div>

      <button class="btn" id="undoBtn" title="撤销本章上一步操作 (Ctrl+Z)" disabled>↶ 撤销</button>
      <button class="btn btn-danger" id="resetChapterBtn" title="重置当前章节所有修改">重置本章</button>
      <button class="btn" id="importBtn" title="导入已导出的 drama_edits.json">导入修改 JSON</button>
      <input type="file" id="importFileInput" accept=".json,application/json" style="display:none">
      <button class="btn" id="copyJsonBtn" title="复制紧凑修改 JSON 到剪贴板">复制修改 JSON</button>
      <button class="btn btn-primary" id="exportBtn" title="保存紧凑修改文件 drama_edits.json">⬇ 导出修改 (drama_edits.json)</button>
    </div>

    <div class="topbar-row">
      <select id="speakerFilter" title="按说话角色筛选">
        <option value="">全部角色</option>
      </select>

      <div class="search-wrap">
        <input type="text" id="searchInput" class="input-text" placeholder="搜索中文 / 日文 / #序号...">
        <button class="search-clear" id="searchClearBtn" title="清空搜索" style="display:none">×</button>
      </div>

      <div class="pill-group" id="quickFilterGroup">
        <button class="pill-btn active" data-filter="all">全部</button>
        <button class="pill-btn" data-filter="modified">仅看已修改</button>
        <button class="pill-btn" data-filter="scenes">仅看背景切换</button>
        <button class="pill-btn" data-filter="blush" title="筛选当前立绘为脸红 / 害羞 / 慌张类的台词">脸红/害羞/慌张</button>
      </div>

      <div class="spacer"></div>

      <div class="filter-meta">
        <span id="visibleCountText">显示 0 / 0 句</span>
        <button class="btn btn-sm" id="scrollToSelectedBtn" title="滚动到当前选中的台词">定位选中</button>
        <button class="btn btn-sm" id="clearAllDraftBtn" title="清空全部 19 章节的本地暂存修改">清空全部暂存</button>
        <span class="shortcut-hint">↑↓ 切句 · 1–9 换表情 · Space 试听 · Ctrl+Z 撤销</span>
      </div>
    </div>
  </header>

  <main class="workspace">
    <!-- Left Timeline -->
    <section class="timeline-pane">
      <div class="chapter-banner">
        <div>
          <div class="chapter-banner-title" id="chapterBannerTitle">加载中...</div>
          <div class="chapter-banner-desc" id="chapterBannerDesc"></div>
        </div>
        <div class="chapter-banner-stats" id="chapterBannerStats"></div>
      </div>
      <div class="timeline-list" id="timelineList"></div>
    </section>

    <!-- Right Sticky Inspector -->
    <aside class="inspector-pane">
      <div class="preview-section">
        <div class="ed-stage-wrap" id="edPreview">
          <img class="ed-bg" id="edBgImg" alt="场景背景">
          <div class="ed-cue-tag" id="edCueTag">#1 · 00:00.0</div>
          <div class="ed-top-tag" id="edSceneTag">场景</div>
          <img class="ed-portrait" id="edPortraitImg" alt="角色立绘" style="display:none">
          <div class="ed-nameplate" id="edNameplate"></div>
          <div class="ed-dialogue-box">
            <div class="ed-dialogue-text" id="edDialogueText"></div>
          </div>
        </div>
      </div>

      <div class="audio-strip">
        <button class="btn btn-sm btn-primary" id="playCueBtn" title="播放当前台词片段 (Space)">▶ 试听本句</button>
        <button class="btn btn-sm" id="playContBtn" title="从当前台词起连续播放整章">▶▶ 连续播放</button>
        <button class="btn btn-sm" id="stopAudioBtn" title="停止播放">■</button>
        <div class="audio-progress" id="audioProgress" title="点击跳转播放位置">
          <div class="audio-progress-cue" id="audioCueSpan"></div>
          <div class="audio-progress-fill" id="audioProgressFill"></div>
        </div>
        <div class="audio-time" id="audioTimeText">00:00.0 / 00:00.0</div>
        <div class="vol-wrap" title="音量">
          <span>🔊</span>
          <input type="range" id="volumeSlider" min="0" max="1" step="0.05" value="0.85">
        </div>
      </div>
      <audio id="dramaAudio" preload="metadata"></audio>

      <div class="tab-bar">
        <button class="tab-btn active" data-tab="portrait" id="tabBtnPortrait">表情选择 (立绘)</button>
        <button class="tab-btn" data-tab="scene" id="tabBtnScene">背景 / 场地选择</button>
      </div>

      <!-- Tab 1: Portrait Picker -->
      <div class="tab-panel active" id="tabPortrait">
        <div class="panel-toolbar">
          <div class="cue-status-line" id="portraitStatusLine"></div>
          <div style="display:flex;align-items:center;gap:6px;flex-wrap:wrap">
            <button class="btn btn-sm" id="restorePortraitBtn" style="display:none">恢复原表情</button>
            <button class="btn btn-sm btn-danger" id="clearPortraitBtn">清空立绘 (无立绘)</button>
          </div>
        </div>
        <div class="panel-toolbar" style="margin-bottom:8px">
          <label class="check-label">
            <input type="checkbox" id="showAllPortraitsChk">
            <span>显示全部 72 张立绘（跨角色 / 覆盖用）</span>
          </label>
          <input type="text" id="portraitSearchInput" class="input-text" placeholder="筛选立绘名..." style="width:155px;padding:3px 7px;display:none">
        </div>
        <div id="portraitNoticeArea"></div>
        <div id="portraitGridContainer"></div>
      </div>

      <!-- Tab 2: Scene & Background Picker -->
      <div class="tab-panel" id="tabScene">
        <div class="mode-switch">
          <button class="mode-btn active" id="modeEditSceneBtn">
            <div class="mode-btn-title">修改当前所属场景</div>
            <div class="mode-btn-sub" id="modeEditSceneSub">覆盖当前句子的场景</div>
          </button>
          <button class="mode-btn" id="modeInsertSceneBtn">
            <div class="mode-btn-title">从本句插入新背景切换</div>
            <div class="mode-btn-sub" id="modeInsertSceneSub">在当前句时间点新建切换</div>
          </button>
        </div>

        <div class="flashback-box" id="flashbackBox" style="display:none">
          <div class="flashback-row">
            <label class="check-label" style="color:#fde68a;font-weight:600">
              <input type="checkbox" id="flashbackEnableChk">
              <span>只持续到第 #</span>
            </label>
            <input type="number" id="flashbackEndInput" class="input-text flashback-num" min="1" value="1">
            <span style="color:#fde68a;font-weight:600">句后切回原背景</span>
            <button class="btn btn-sm btn-gold" id="fbOnlyThisBtn" title="仅持续本句（1 句后立即切回）">仅本句</button>
            <button class="btn btn-sm" id="fbMinusBtn">-1</button>
            <button class="btn btn-sm" id="fbPlusBtn">+1</button>
            <button class="btn btn-sm" id="fbPlus3Btn">+3</button>
          </div>
          <div class="flashback-preview" id="flashbackPreview"></div>
        </div>

        <div class="subtab-bar">
          <div class="pill-group" id="bgSubtabGroup">
            <button class="pill-btn active" data-subtab="native" id="subtabNativeBtn">MBAACC 原生场地 (55)</button>
            <button class="pill-btn" data-subtab="static" id="subtabStaticBtn">静态背景 (12)</button>
          </div>
          <div id="activeSceneMiniInfo" style="font-size:11.5px;color:var(--text-2)"></div>
        </div>

        <div id="nativeStagePane">
          <div class="stage-controls">
            <input type="text" id="stageSearchInput" class="input-text" placeholder="搜索场地编号或中文名（如 25 / 远野 / 洞窟 / 港口）...">
            <select id="fallbackBgSelect" title="原生场地的静态回退背景（build_drama 必需字段）">
              <option value="auto">回退静态图：自动推荐</option>
            </select>
          </div>
          <div class="bg-grid" id="nativeStageGrid"></div>
        </div>

        <div id="staticBgPane" style="display:none">
          <div class="notice-box info" style="margin-bottom:8px">
            选择纯静态背景将自动清除 <code>stage</code> 字段，游戏内将直接显示所选静态插图。
          </div>
          <div class="bg-grid" id="staticBgGrid"></div>
        </div>
      </div>
    </aside>
  </main>
</div>

<div class="toast-container" id="toastContainer"></div>

<script id="drama-data" type="application/json">__EMBEDDED_DATA__</script>
<script>
(function () {
  "use strict";

  const BASE = JSON.parse(document.getElementById("drama-data").textContent);
  const STORAGE_KEY = "mbaacc_drama_editor_draft_v1";
  const VOL_STORAGE_KEY = "mbaacc_drama_editor_volume_v1";

  // Lookup indices
  const PORTRAIT_MAP = Object.create(null);
  const PORTRAITS_BY_GROUP = Object.create(null);
  for (const p of BASE.portraits) {
    PORTRAIT_MAP[p.id] = p;
    if (!PORTRAITS_BY_GROUP[p.group]) PORTRAITS_BY_GROUP[p.group] = [];
    PORTRAITS_BY_GROUP[p.group].push(p);
  }
  const BG_MAP = Object.create(null);
  for (const b of BASE.backgrounds) BG_MAP[b.id] = b;
  const STAGE_MAP = Object.create(null);
  for (const s of BASE.stages) STAGE_MAP[s.id] = s;

  const CHAPTER_ORDER = [];
  for (const alb of BASE.albums) {
    for (const ch of alb.chapters) CHAPTER_ORDER.push(ch.key);
  }

  // Mutable state
  const state = {
    chapterKey: CHAPTER_ORDER[0],
    selectedCueIdx: 0,
    speakerFilter: "",
    searchText: "",
    quickFilter: "all",
    activeTab: "portrait",
    showAllPortraits: false,
    portraitSearch: "",
    sceneMode: "edit", // "edit" | "insert"
    bgSubtab: "native", // "native" | "static"
    stageSearch: "",
    fallbackBgMode: "auto",
    flashbackEnabled: false,
    flashbackEndCueNo: 1,
    visibleCueIndices: [],
    edits: { chapters: {} },
    undoStacks: {},
    audio: {
      mode: "idle", // "idle" | "segment" | "continuous"
      playingCueIdx: -1,
      segmentEndMs: 0,
      rafId: 0,
    },
  };

  // DOM refs
  const $ = (id) => document.getElementById(id);
  const els = {
    brandSub: $("brandSub"),
    chapterSelect: $("chapterSelect"),
    prevChapterBtn: $("prevChapterBtn"),
    nextChapterBtn: $("nextChapterBtn"),
    saveBadge: $("saveBadge"),
    saveBadgeText: $("saveBadgeText"),
    undoBtn: $("undoBtn"),
    resetChapterBtn: $("resetChapterBtn"),
    importBtn: $("importBtn"),
    importFileInput: $("importFileInput"),
    copyJsonBtn: $("copyJsonBtn"),
    exportBtn: $("exportBtn"),
    speakerFilter: $("speakerFilter"),
    searchInput: $("searchInput"),
    searchClearBtn: $("searchClearBtn"),
    quickFilterGroup: $("quickFilterGroup"),
    visibleCountText: $("visibleCountText"),
    scrollToSelectedBtn: $("scrollToSelectedBtn"),
    clearAllDraftBtn: $("clearAllDraftBtn"),
    chapterBannerTitle: $("chapterBannerTitle"),
    chapterBannerDesc: $("chapterBannerDesc"),
    chapterBannerStats: $("chapterBannerStats"),
    timelineList: $("timelineList"),
    edBgImg: $("edBgImg"),
    edCueTag: $("edCueTag"),
    edSceneTag: $("edSceneTag"),
    edPortraitImg: $("edPortraitImg"),
    edNameplate: $("edNameplate"),
    edDialogueText: $("edDialogueText"),
    playCueBtn: $("playCueBtn"),
    playContBtn: $("playContBtn"),
    stopAudioBtn: $("stopAudioBtn"),
    audioProgress: $("audioProgress"),
    audioCueSpan: $("audioCueSpan"),
    audioProgressFill: $("audioProgressFill"),
    audioTimeText: $("audioTimeText"),
    volumeSlider: $("volumeSlider"),
    dramaAudio: $("dramaAudio"),
    tabBtnPortrait: $("tabBtnPortrait"),
    tabBtnScene: $("tabBtnScene"),
    tabPortrait: $("tabPortrait"),
    tabScene: $("tabScene"),
    portraitStatusLine: $("portraitStatusLine"),
    restorePortraitBtn: $("restorePortraitBtn"),
    clearPortraitBtn: $("clearPortraitBtn"),
    showAllPortraitsChk: $("showAllPortraitsChk"),
    portraitSearchInput: $("portraitSearchInput"),
    portraitNoticeArea: $("portraitNoticeArea"),
    portraitGridContainer: $("portraitGridContainer"),
    modeEditSceneBtn: $("modeEditSceneBtn"),
    modeEditSceneSub: $("modeEditSceneSub"),
    modeInsertSceneBtn: $("modeInsertSceneBtn"),
    modeInsertSceneSub: $("modeInsertSceneSub"),
    flashbackBox: $("flashbackBox"),
    flashbackEnableChk: $("flashbackEnableChk"),
    flashbackEndInput: $("flashbackEndInput"),
    fbOnlyThisBtn: $("fbOnlyThisBtn"),
    fbMinusBtn: $("fbMinusBtn"),
    fbPlusBtn: $("fbPlusBtn"),
    fbPlus3Btn: $("fbPlus3Btn"),
    flashbackPreview: $("flashbackPreview"),
    bgSubtabGroup: $("bgSubtabGroup"),
    subtabNativeBtn: $("subtabNativeBtn"),
    subtabStaticBtn: $("subtabStaticBtn"),
    activeSceneMiniInfo: $("activeSceneMiniInfo"),
    nativeStagePane: $("nativeStagePane"),
    staticBgPane: $("staticBgPane"),
    stageSearchInput: $("stageSearchInput"),
    fallbackBgSelect: $("fallbackBgSelect"),
    nativeStageGrid: $("nativeStageGrid"),
    staticBgGrid: $("staticBgGrid"),
    toastContainer: $("toastContainer"),
  };

  // Helpers
  function formatMs(ms) {
    const safe = Math.max(0, Math.round(ms || 0));
    const totalSec = safe / 1000;
    const min = Math.floor(totalSec / 60);
    const sec = totalSec - min * 60;
    const secStr = sec.toFixed(1).padStart(4, "0");
    return `${String(min).padStart(2, "0")}:${secStr}`;
  }

  function cloneScenes(scenes) {
    return scenes.map((sc) => {
      const out = { start_ms: Number(sc.start_ms), background: String(sc.background) };
      if (sc.stage !== undefined && sc.stage !== null) out.stage = Number(sc.stage);
      if (Array.isArray(sc.cast)) out.cast = sc.cast.map(String);
      return out;
    });
  }

  function castsEqual(a, b) {
    const hasA = Array.isArray(a);
    const hasB = Array.isArray(b);
    if (hasA !== hasB) return false;
    if (!hasA) return true;
    if (a.length !== b.length) return false;
    for (let i = 0; i < a.length; i++) {
      if (a[i] !== b[i]) return false;
    }
    return true;
  }

  function isValidCast(cast) {
    if (cast === undefined) return true;
    if (!Array.isArray(cast)) return false;
    const seen = new Set();
    for (const role of cast) {
      if (typeof role !== "string" || !BASE.speakers[role] || seen.has(role)) return false;
      seen.add(role);
    }
    return true;
  }

  function scenesEqual(a, b) {
    if (a.length !== b.length) return false;
    for (let i = 0; i < a.length; i++) {
      if (a[i].start_ms !== b[i].start_ms) return false;
      if (a[i].background !== b[i].background) return false;
      const sa = a[i].stage === undefined ? null : a[i].stage;
      const sb = b[i].stage === undefined ? null : b[i].stage;
      if (sa !== sb) return false;
      if (!castsEqual(a[i].cast, b[i].cast)) return false;
    }
    return true;
  }

  function escapeHtml(str) {
    return String(str)
      .replace(/&/g, "&amp;")
      .replace(/</g, "&lt;")
      .replace(/>/g, "&gt;")
      .replace(/"/g, "&quot;");
  }

  function showToast(message, kind = "info") {
    const div = document.createElement("div");
    div.className = "toast" + (kind === "warn" ? " warn" : kind === "err" ? " err" : "");
    div.textContent = message;
    els.toastContainer.appendChild(div);
    setTimeout(() => {
      div.style.transition = "opacity 0.2s";
      div.style.opacity = "0";
      setTimeout(() => div.remove(), 220);
    }, 2400);
  }

  function getChapter(chKey = state.chapterKey) {
    return BASE.chapters[chKey];
  }

  function getChapterEdit(chKey = state.chapterKey) {
    return state.edits.chapters[chKey] || null;
  }

  function ensureChapterEdit(chKey = state.chapterKey) {
    if (!state.edits.chapters[chKey]) {
      state.edits.chapters[chKey] = { portraits: {}, scenes: null };
    }
    return state.edits.chapters[chKey];
  }

  function cleanupChapterEdit(chKey = state.chapterKey) {
    const ce = state.edits.chapters[chKey];
    if (!ce) return;
    const baseCh = BASE.chapters[chKey];
    if (ce.scenes && scenesEqual(ce.scenes, baseCh.scenes)) {
      ce.scenes = null;
    }
    for (const k of Object.keys(ce.portraits)) {
      const idx = Number(k);
      const orig = baseCh.cues[idx] ? baseCh.cues[idx].portrait : "";
      if (ce.portraits[k] === orig) delete ce.portraits[k];
    }
    if (Object.keys(ce.portraits).length === 0 && ce.scenes === null) {
      delete state.edits.chapters[chKey];
    }
  }

  function getEffectivePortrait(chKey, cueIdx) {
    const ce = getChapterEdit(chKey);
    if (ce && Object.prototype.hasOwnProperty.call(ce.portraits, cueIdx)) {
      return ce.portraits[cueIdx];
    }
    return BASE.chapters[chKey].cues[cueIdx].portrait || "";
  }

  function isPortraitModified(chKey, cueIdx) {
    const ce = getChapterEdit(chKey);
    return !!(ce && Object.prototype.hasOwnProperty.call(ce.portraits, cueIdx));
  }

  function getEffectiveScenes(chKey = state.chapterKey) {
    const ce = getChapterEdit(chKey);
    return ce && ce.scenes ? ce.scenes : BASE.chapters[chKey].scenes;
  }

  function isScenesModified(chKey = state.chapterKey) {
    const ce = getChapterEdit(chKey);
    return !!(ce && ce.scenes !== null);
  }

  function resolveSceneIndex(scenes, startMs) {
    let idx = 0;
    for (let i = 0; i < scenes.length; i++) {
      if (scenes[i].start_ms <= startMs) idx = i;
      else break;
    }
    return idx;
  }

  function sceneDisplayLabel(sc) {
    if (sc.stage !== undefined && sc.stage !== null && STAGE_MAP[sc.stage]) {
      return `[原生场地 #${String(sc.stage).padStart(2, "0")}] ${STAGE_MAP[sc.stage].name}`;
    }
    const bg = BG_MAP[sc.background];
    return `[静态背景] ${bg ? bg.label : sc.background}`;
  }

  function sceneThumbUrl(sc) {
    if (sc.stage !== undefined && sc.stage !== null && STAGE_MAP[sc.stage]) {
      return STAGE_MAP[sc.stage].thumb;
    }
    const bg = BG_MAP[sc.background];
    return bg ? bg.path : "";
  }

  function getSceneDiffStatus(chKey, sc) {
    const origScenes = BASE.chapters[chKey].scenes;
    const match = origScenes.find((o) => o.start_ms === sc.start_ms);
    if (!match) return "added";
    const s1 = sc.stage === undefined ? null : sc.stage;
    const s2 = match.stage === undefined ? null : match.stage;
    if (sc.background !== match.background || s1 !== s2 || !castsEqual(sc.cast, match.cast)) return "changed";
    return "same";
  }

  function countChapterStats(chKey) {
    const ce = getChapterEdit(chKey);
    if (!ce) return { portraitCount: 0, sceneChanged: 0, total: 0 };
    const portraitCount = Object.keys(ce.portraits).length;
    let sceneChanged = 0;
    if (ce.scenes) {
      const orig = BASE.chapters[chKey].scenes;
      // Count added/changed + removed
      const origMap = new Map(orig.map((s) => [s.start_ms, s]));
      const curMap = new Map(ce.scenes.map((s) => [s.start_ms, s]));
      for (const [ms, sc] of curMap) {
        const o = origMap.get(ms);
        if (!o || o.background !== sc.background || (o.stage ?? null) !== (sc.stage ?? null) || !castsEqual(o.cast, sc.cast)) {
          sceneChanged++;
        }
      }
      for (const ms of origMap.keys()) {
        if (!curMap.has(ms)) sceneChanged++;
      }
      if (sceneChanged === 0 && !scenesEqual(ce.scenes, orig)) sceneChanged = 1;
    }
    return { portraitCount, sceneChanged, total: portraitCount + sceneChanged };
  }

  function countGlobalStats() {
    let portraits = 0;
    let sceneEdits = 0;
    let sceneChapters = 0;
    let chaptersModified = 0;
    for (const chKey of CHAPTER_ORDER) {
      const st = countChapterStats(chKey);
      if (st.total > 0) {
        chaptersModified++;
        portraits += st.portraitCount;
        sceneEdits += st.sceneChanged;
        if (st.sceneChanged > 0) sceneChapters++;
      }
    }
    return { portraits, sceneEdits, sceneChapters, chaptersModified };
  }

  // Undo & Persistence
  function pushUndo(chKey = state.chapterKey) {
    if (!state.undoStacks[chKey]) state.undoStacks[chKey] = [];
    const ce = getChapterEdit(chKey);
    const snap = ce
      ? { portraits: { ...ce.portraits }, scenes: ce.scenes ? cloneScenes(ce.scenes) : null }
      : null;
    state.undoStacks[chKey].push(snap);
    if (state.undoStacks[chKey].length > 80) state.undoStacks[chKey].shift();
    updateUndoButton();
  }

  function undoChapter() {
    const stack = state.undoStacks[state.chapterKey];
    if (!stack || stack.length === 0) return;
    const snap = stack.pop();
    if (snap === null) {
      delete state.edits.chapters[state.chapterKey];
    } else {
      state.edits.chapters[state.chapterKey] = snap;
      cleanupChapterEdit(state.chapterKey);
    }
    saveDraftToStorage();
    refreshAll();
    showToast("已撤销上一步修改");
  }

  function updateUndoButton() {
    const stack = state.undoStacks[state.chapterKey];
    els.undoBtn.disabled = !stack || stack.length === 0;
  }

  function saveDraftToStorage() {
    try {
      localStorage.setItem(STORAGE_KEY, JSON.stringify(state.edits));
    } catch (err) {
      console.warn("localStorage save failed:", err);
    }
    updateSaveBadge();
    populateChapterSelect();
  }

  function loadDraftFromStorage() {
    try {
      const raw = localStorage.getItem(STORAGE_KEY);
      if (!raw) return;
      const parsed = JSON.parse(raw);
      if (parsed && typeof parsed === "object" && parsed.chapters && typeof parsed.chapters === "object") {
        // Sanitize loaded draft against current BASE
        const clean = { chapters: {} };
        for (const [chKey, ce] of Object.entries(parsed.chapters)) {
          if (!BASE.chapters[chKey] || !ce || typeof ce !== "object") continue;
          const baseCh = BASE.chapters[chKey];
          const portraits = {};
          if (ce.portraits && typeof ce.portraits === "object") {
            for (const [idxStr, pid] of Object.entries(ce.portraits)) {
              const idx = Number(idxStr);
              if (Number.isInteger(idx) && idx >= 0 && idx < baseCh.cues.length) {
                if (pid === "" || PORTRAIT_MAP[pid]) portraits[idx] = pid;
              }
            }
          }
          let scenes = null;
          if (Array.isArray(ce.scenes) && ce.scenes.length > 0 && ce.scenes[0].start_ms === 0) {
            const valid = ce.scenes.every(
              (sc) =>
                typeof sc.start_ms === "number" &&
                BG_MAP[sc.background] &&
                (sc.stage === undefined || sc.stage === null || STAGE_MAP[sc.stage]) &&
                isValidCast(sc.cast)
            );
            if (valid && !scenesEqual(ce.scenes, baseCh.scenes)) {
              scenes = cloneScenes(ce.scenes);
            }
          }
          if (Object.keys(portraits).length > 0 || scenes !== null) {
            clean.chapters[chKey] = { portraits, scenes };
          }
        }
        state.edits = clean;
      }
    } catch (err) {
      console.warn("localStorage load failed:", err);
    }
  }

  function updateSaveBadge() {
    const st = countGlobalStats();
    els.saveBadgeText.textContent = `已自动暂存 ${st.portraits} 处表情修改 / ${st.sceneEdits} 处背景修改`;
    els.saveBadge.classList.toggle("has-edits", st.portraits > 0 || st.sceneEdits > 0);
    els.saveBadge.title =
      st.chaptersModified > 0
        ? `共涉及 ${st.chaptersModified} 个章节（自动保存在 localStorage）`
        : "所有修改会自动暂存在浏览器 localStorage";
  }

  // Build compact export payload
  function buildExportPayload() {
    const chaptersPayload = {};
    let totalPortraits = 0;
    let sceneChapters = 0;
    let totalSceneChanges = 0;

    for (const chKey of CHAPTER_ORDER) {
      cleanupChapterEdit(chKey);
      const ce = getChapterEdit(chKey);
      if (!ce) continue;
      const baseCh = BASE.chapters[chKey];
      const entry = {};

      const pKeys = Object.keys(ce.portraits)
        .map(Number)
        .sort((a, b) => a - b);
      if (pKeys.length > 0) {
        entry.portraits = pKeys.map((idx) => {
          const cue = baseCh.cues[idx];
          return {
            index: idx,
            cue_no: idx + 1,
            start_ms: cue.start_ms,
            speaker: cue.speaker,
            from: cue.portrait || "",
            to: ce.portraits[idx],
          };
        });
        totalPortraits += pKeys.length;
      }

      if (ce.scenes !== null) {
        entry.scenes = cloneScenes(ce.scenes);
        sceneChapters++;
        totalSceneChanges += countChapterStats(chKey).sceneChanged;
      }

      if (entry.portraits || entry.scenes) {
        chaptersPayload[chKey] = entry;
      }
    }

    return {
      format: "mbaacc_drama_edits_v1",
      generated_at: new Date().toISOString(),
      summary: {
        chapters_modified: Object.keys(chaptersPayload).length,
        portrait_edits: totalPortraits,
        scene_chapters_modified: sceneChapters,
        scene_changes: totalSceneChanges,
      },
      chapters: chaptersPayload,
    };
  }

  async function exportEditsFile() {
    const payload = buildExportPayload();
    const jsonText = JSON.stringify(payload, null, 2) + "\n";

    if (typeof window.showSaveFilePicker === "function") {
      try {
        const handle = await window.showSaveFilePicker({
          suggestedName: "drama_edits.json",
          types: [{ description: "MBAACC 广播剧修改文件 (JSON)", accept: { "application/json": [".json"] } }],
        });
        const writable = await handle.createWritable();
        await writable.write(jsonText);
        await writable.close();
        showToast(
          payload.summary.chapters_modified > 0
            ? `已导出 drama_edits.json（${payload.summary.portrait_edits} 处表情 / ${payload.summary.scene_changes} 处背景）`
            : "当前尚无修改，已导出空 drama_edits.json",
          payload.summary.chapters_modified > 0 ? "info" : "warn"
        );
        return;
      } catch (err) {
        if (err && err.name === "AbortError") return;
        // Fallback to anchor download if file picker fails under file:///
      }
    }

    const blob = new Blob([jsonText], { type: "application/json;charset=utf-8" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = "drama_edits.json";
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 1000);
    showToast(
      payload.summary.chapters_modified > 0
        ? `已下载 drama_edits.json（${payload.summary.portrait_edits} 处表情 / ${payload.summary.scene_changes} 处背景）`
        : "当前尚无修改，已下载空 drama_edits.json",
      payload.summary.chapters_modified > 0 ? "info" : "warn"
    );
  }

  async function copyEditsJson() {
    const payload = buildExportPayload();
    const jsonText = JSON.stringify(payload, null, 2) + "\n";
    try {
      if (navigator.clipboard && navigator.clipboard.writeText) {
        await navigator.clipboard.writeText(jsonText);
      } else {
        throw new Error("clipboard api unavailable");
      }
    } catch {
      const ta = document.createElement("textarea");
      ta.value = jsonText;
      ta.style.position = "fixed";
      ta.style.opacity = "0";
      document.body.appendChild(ta);
      ta.select();
      document.execCommand("copy");
      ta.remove();
    }
    showToast(`已复制修改 JSON（${payload.summary.portrait_edits} 处表情 / ${payload.summary.scene_changes} 处背景）`);
  }

  function importEditsObject(obj) {
    if (!obj || typeof obj !== "object" || !obj.chapters || typeof obj.chapters !== "object") {
      showToast("导入失败：JSON 格式不正确（缺少 chapters 字段）", "err");
      return;
    }
    const nextEdits = { chapters: {} };
    let importedPortraits = 0;
    let importedSceneChapters = 0;
    let warnings = 0;

    for (const [chKey, entry] of Object.entries(obj.chapters)) {
      const baseCh = BASE.chapters[chKey];
      if (!baseCh || !entry || typeof entry !== "object") {
        warnings++;
        continue;
      }
      const portraits = {};
      if (Array.isArray(entry.portraits)) {
        for (const item of entry.portraits) {
          if (!item || typeof item.index !== "number") { warnings++; continue; }
          const cue = baseCh.cues[item.index];
          if (!cue) { warnings++; continue; }
          if (typeof item.start_ms === "number" && item.start_ms !== cue.start_ms) {
            warnings++;
            continue;
          }
          const target = item.to === null || item.to === undefined ? "" : String(item.to);
          if (target !== "" && !PORTRAIT_MAP[target]) { warnings++; continue; }
          if (target !== (cue.portrait || "")) {
            portraits[item.index] = target;
            importedPortraits++;
          }
        }
      }
      let scenes = null;
      if (Array.isArray(entry.scenes) && entry.scenes.length > 0) {
        const rawCastValid = entry.scenes.every((sc) => sc && typeof sc === "object" && isValidCast(sc.cast));
        const cleaned = rawCastValid ? cloneScenes(entry.scenes).sort((a, b) => a.start_ms - b.start_ms) : [];
        const valid =
          rawCastValid &&
          cleaned[0].start_ms === 0 &&
          cleaned.every(
            (sc, i) =>
              (i === 0 || sc.start_ms > cleaned[i - 1].start_ms) &&
              sc.start_ms < baseCh.duration_ms &&
              !!BG_MAP[sc.background] &&
              (sc.stage === undefined || !!STAGE_MAP[sc.stage])
          );
        if (valid) {
          if (!scenesEqual(cleaned, baseCh.scenes)) {
            scenes = cleaned;
            importedSceneChapters++;
          }
        } else {
          warnings++;
        }
      }
      if (Object.keys(portraits).length > 0 || scenes !== null) {
        nextEdits.chapters[chKey] = { portraits, scenes };
      }
    }

    state.edits = nextEdits;
    state.undoStacks = {};
    saveDraftToStorage();
    refreshAll();
    showToast(
      `已导入：${Object.keys(nextEdits.chapters).length} 章节，${importedPortraits} 处表情，${importedSceneChapters} 章节背景` +
        (warnings > 0 ? `（跳过 ${warnings} 项异常）` : ""),
      warnings > 0 ? "warn" : "info"
    );
  }

  // UI Population
  function populateChapterSelect() {
    const prevVal = state.chapterKey;
    els.chapterSelect.innerHTML = "";
    for (const album of BASE.albums) {
      const grp = document.createElement("optgroup");
      grp.label = `《${album.title}》（${album.chapters.length} 节）`;
      for (const ch of album.chapters) {
        const opt = document.createElement("option");
        opt.value = ch.key;
        const st = countChapterStats(ch.key);
        const badge = st.total > 0 ? ` [改${st.total}]` : "";
        opt.textContent = `${ch.track}. ${ch.title} (${ch.cue_count}句)${badge}`;
        grp.appendChild(opt);
      }
      els.chapterSelect.appendChild(grp);
    }
    els.chapterSelect.value = prevVal;
    const chIdx = CHAPTER_ORDER.indexOf(state.chapterKey);
    els.prevChapterBtn.disabled = chIdx <= 0;
    els.nextChapterBtn.disabled = chIdx >= CHAPTER_ORDER.length - 1;
  }

  function populateSpeakerFilter() {
    const ch = getChapter();
    const counts = Object.create(null);
    for (const c of ch.cues) {
      counts[c.speaker] = (counts[c.speaker] || 0) + 1;
    }
    const prev = state.speakerFilter;
    els.speakerFilter.innerHTML = `<option value="">全部角色 (${ch.cues.length}句)</option>`;
    for (const sid of Object.keys(counts).sort((a, b) => counts[b] - counts[a])) {
      const sp = BASE.speakers[sid];
      const opt = document.createElement("option");
      opt.value = sid;
      opt.textContent = `${sp ? sp.name : sid} (${counts[sid]}句)`;
      els.speakerFilter.appendChild(opt);
    }
    if (prev && counts[prev]) {
      els.speakerFilter.value = prev;
    } else {
      state.speakerFilter = "";
      els.speakerFilter.value = "";
    }
  }

  function populateFallbackBgSelect() {
    els.fallbackBgSelect.innerHTML = `<option value="auto">回退静态图：自动推荐</option>`;
    for (const b of BASE.backgrounds) {
      const opt = document.createElement("option");
      opt.value = b.id;
      opt.textContent = `回退静态图：${b.label} (${b.id})`;
      els.fallbackBgSelect.appendChild(opt);
    }
  }

  function renderChapterBanner() {
    const ch = getChapter();
    const scenes = getEffectiveScenes();
    const st = countChapterStats(state.chapterKey);
    els.chapterBannerTitle.textContent = `《${ch.album_title}》 ${ch.track} · ${ch.title}`;
    els.chapterBannerDesc.textContent = ch.description;
    els.chapterBannerStats.innerHTML =
      `时长 ${formatMs(ch.duration_ms)} · ${ch.cues.length} 句 · ${scenes.length} 个场景` +
      (st.total > 0 ? `<br><span style="color:var(--gold)">本章已修改：${st.portraitCount} 表情 / ${st.sceneChanged} 背景</span>` : "");
  }

  // Filtering & Timeline rendering
  function computeVisibleCues() {
    const ch = getChapter();
    const scenes = getEffectiveScenes();
    const q = state.searchText.trim().toLowerCase();
    const qNumMatch = /^#(\d+)$/.exec(q);
    const qCueNo = qNumMatch ? Number(qNumMatch[1]) : null;

    // Precompute first cue index for each scene
    const firstCueOfScene = new Set();
    const firstCueOfModScene = new Set();
    for (const sc of scenes) {
      const idx = ch.cues.findIndex((c) => c.start_ms >= sc.start_ms);
      if (idx !== -1) {
        firstCueOfScene.add(idx);
        if (getSceneDiffStatus(state.chapterKey, sc) !== "same") {
          firstCueOfModScene.add(idx);
        }
      }
    }

    const visible = [];
    for (let i = 0; i < ch.cues.length; i++) {
      const cue = ch.cues[i];
      if (state.speakerFilter && cue.speaker !== state.speakerFilter) continue;

      if (state.quickFilter === "modified") {
        if (!isPortraitModified(state.chapterKey, i) && !firstCueOfModScene.has(i)) continue;
      } else if (state.quickFilter === "scenes") {
        if (!firstCueOfScene.has(i)) continue;
      } else if (state.quickFilter === "blush") {
        const pid = getEffectivePortrait(state.chapterKey, i);
        const pmeta = PORTRAIT_MAP[pid];
        if (!pmeta || !pmeta.blush) continue;
      }

      if (q) {
        if (qCueNo !== null) {
          if (i + 1 !== qCueNo) continue;
        } else {
          const sp = BASE.speakers[cue.speaker];
          const hay = `${cue.zh} ${cue.ja} ${sp ? sp.name : ""} #${i + 1}`.toLowerCase();
          if (!hay.includes(q)) continue;
        }
      }
      visible.push(i);
    }
    state.visibleCueIndices = visible;
    return visible;
  }

  function renderTimeline() {
    const ch = getChapter();
    const scenes = getEffectiveScenes();
    const visible = computeVisibleCues();
    els.visibleCountText.textContent = `显示 ${visible.length} / ${ch.cues.length} 句`;

    // Map each scene to the first cue index with cue.start_ms >= sc.start_ms
    const scenesBeforeCue = new Map();
    const trailingScenes = [];
    for (let sIdx = 0; sIdx < scenes.length; sIdx++) {
      const sc = scenes[sIdx];
      let anchorCue = -1;
      for (let i = 0; i < ch.cues.length; i++) {
        if (ch.cues[i].start_ms >= sc.start_ms) {
          anchorCue = i;
          break;
        }
      }
      if (anchorCue === -1) {
        trailingScenes.push({ sc, sIdx });
      } else {
        if (!scenesBeforeCue.has(anchorCue)) scenesBeforeCue.set(anchorCue, []);
        scenesBeforeCue.get(anchorCue).push({ sc, sIdx, anchorCue });
      }
    }

    const frag = document.createDocumentFragment();
    const renderedSceneIndices = new Set();

    const makeSceneCard = (sc, sIdx, anchorCueIdx) => {
      const diffStatus = getSceneDiffStatus(state.chapterKey, sc);
      const card = document.createElement("div");
      card.className = "scene-card" + (diffStatus !== "same" ? " modified" : "");
      card.dataset.sceneIdx = String(sIdx);

      const isNative = sc.stage !== undefined && sc.stage !== null && !!STAGE_MAP[sc.stage];
      const titleText = isNative
        ? `#${String(sc.stage).padStart(2, "0")} ${STAGE_MAP[sc.stage].name}`
        : `${BG_MAP[sc.background] ? BG_MAP[sc.background].label : sc.background} (${sc.background})`;
      const subText = isNative
        ? `回退静态背景: ${sc.background} (${BG_MAP[sc.background] ? BG_MAP[sc.background].label : ""})`
        : `${BG_MAP[sc.background] ? BG_MAP[sc.background].desc : sc.background}`;
      const diffBadge =
        diffStatus === "added"
          ? `<span class="badge-mod">新背景点</span>`
          : diffStatus === "changed"
          ? `<span class="badge-mod">已改背景</span>`
          : "";

      card.innerHTML = `
        <div class="scene-thumb-wrap">
          <img src="${escapeHtml(sceneThumbUrl(sc))}" alt="" loading="lazy">
        </div>
        <div class="scene-info">
          <div class="scene-head">
            <span class="scene-time">${formatMs(sc.start_ms)}</span>
            <span class="scene-kind ${isNative ? "native" : "static"}">${isNative ? "MBAACC 原生场地" : "静态背景"}</span>
            <span class="scene-title">${escapeHtml(titleText)}</span>
            ${diffBadge}
          </div>
          <div class="scene-sub">${escapeHtml(subText)}</div>
        </div>
        <div class="scene-actions">
          <button class="btn btn-sm" data-action="edit-scene" data-sidx="${sIdx}" data-anchor="${anchorCueIdx}">编辑此背景</button>
          ${
            sc.start_ms > 0
              ? `<button class="btn btn-sm btn-danger" data-action="delete-scene" data-sidx="${sIdx}">删除此切换点</button>`
              : ""
          }
        </div>
      `;
      return card;
    };

    if (visible.length === 0 && !(state.quickFilter === "modified" && isScenesModified())) {
      const empty = document.createElement("div");
      empty.className = "empty-state";
      empty.textContent = "当前筛选条件下没有匹配的台词，请清空搜索或切换筛选条件。";
      frag.appendChild(empty);
    } else {
      // If filtering by "modified" and chapter has scene edits, ensure modified scenes are visible even if no cues matched
      if (state.quickFilter === "modified" && visible.length === 0) {
        scenes.forEach((sc, sIdx) => {
          if (getSceneDiffStatus(state.chapterKey, sc) !== "same") {
            const anchor = Math.max(0, ch.cues.findIndex((c) => c.start_ms >= sc.start_ms));
            frag.appendChild(makeSceneCard(sc, sIdx, anchor));
          }
        });
      }

      for (const cueIdx of visible) {
        // Show any scene divider anchored at this cue (or if unfiltered/scenes filter, also any earlier unrendered scene up to this cue)
        const cue = ch.cues[cueIdx];
        if (state.quickFilter === "all" && !state.speakerFilter && !state.searchText.trim()) {
          const anchored = scenesBeforeCue.get(cueIdx);
          if (anchored) {
            for (const item of anchored) {
              renderedSceneIndices.add(item.sIdx);
              frag.appendChild(makeSceneCard(item.sc, item.sIdx, cueIdx));
            }
          }
        } else {
          // Show the owning scene divider if we haven't shown it yet
          const ownerIdx = resolveSceneIndex(scenes, cue.start_ms);
          if (!renderedSceneIndices.has(ownerIdx)) {
            renderedSceneIndices.add(ownerIdx);
            const anchor = Math.max(0, ch.cues.findIndex((c) => c.start_ms >= scenes[ownerIdx].start_ms));
            frag.appendChild(makeSceneCard(scenes[ownerIdx], ownerIdx, anchor));
          }
        }

        const sp = BASE.speakers[cue.speaker] || { name: cue.speaker, color: "#94a3b8", group: "" };
        const effPid = getEffectivePortrait(state.chapterKey, cueIdx);
        const origPid = cue.portrait || "";
        const pMeta = PORTRAIT_MAP[effPid];
        const modified = isPortraitModified(state.chapterKey, cueIdx);
        const crossChar = effPid && sp.group !== pMeta?.group;
        const isPlaying = state.audio.mode !== "idle" && state.audio.playingCueIdx === cueIdx;

        const card = document.createElement("div");
        card.className =
          "cue-card" +
          (cueIdx === state.selectedCueIdx ? " selected" : "") +
          (modified ? " modified" : "") +
          (isPlaying ? " playing" : "");
        card.dataset.cueIdx = String(cueIdx);

        const durSec = ((cue.end_ms - cue.start_ms) / 1000).toFixed(1);
        const avatarHtml = pMeta
          ? `<div class="cue-avatar" title="点击选择并编辑立绘"><img src="${escapeHtml(pMeta.path)}" alt="" loading="lazy"></div>`
          : `<div class="cue-avatar none" title="无立绘">无立绘</div>`;

        const modBadge = modified
          ? `<span class="badge-mod" title="原立绘: ${escapeHtml(origPid || "无")} → 现立绘: ${escapeHtml(effPid || "无")}">已改表情</span>`
          : "";
        const crossBadge = crossChar
          ? `<span class="badge-warn" title="所选立绘与说话人默认角色前缀不同">跨角色</span>`
          : "";

        card.innerHTML = `
          <div class="cue-meta-col">
            <span class="cue-num">#${cueIdx + 1}</span>
            <span class="cue-time">${formatMs(cue.start_ms)}</span>
            <span class="cue-dur">${durSec}s</span>
          </div>
          ${avatarHtml}
          <div class="cue-body">
            <div class="cue-top">
              <span class="speaker-pill">
                <span class="speaker-dot" style="background:${sp.color}"></span>
                <span>${escapeHtml(sp.name)}</span>
              </span>
              <span class="expr-pill">${escapeHtml(pMeta ? pMeta.label : "无立绘")}</span>
              ${modBadge}
              ${crossBadge}
            </div>
            <div class="cue-zh ${cue.zh ? "" : "empty"}">${escapeHtml(cue.zh || "（无台词 · 语气反应）")}</div>
            ${cue.ja ? `<div class="cue-ja">${escapeHtml(cue.ja)}</div>` : ""}
          </div>
          <div class="cue-actions">
            <button class="btn btn-sm ${isPlaying ? "btn-gold" : ""}" data-action="play-cue" data-cue="${cueIdx}" title="试听本句音频">${isPlaying ? "■ 停止" : "▶ 试听"}</button>
            <button class="btn btn-sm" data-action="insert-scene" data-cue="${cueIdx}" title="从本句开始插入新背景切换">+ 在此处切背景</button>
          </div>
        `;
        frag.appendChild(card);
      }

      if (state.quickFilter === "all" && !state.speakerFilter && !state.searchText.trim()) {
        for (const item of trailingScenes) {
          frag.appendChild(makeSceneCard(item.sc, item.sIdx, Math.max(0, ch.cues.length - 1)));
        }
      }
    }

    const prevScroll = els.timelineList.scrollTop;
    els.timelineList.innerHTML = "";
    els.timelineList.appendChild(frag);
    els.timelineList.scrollTop = prevScroll;
  }

  // Right Inspector: 4:3 ED Preview
  function renderEdPreview() {
    const ch = getChapter();
    const cue = ch.cues[state.selectedCueIdx];
    if (!cue) return;

    const scenes = getEffectiveScenes();
    const scIdx = resolveSceneIndex(scenes, cue.start_ms);
    const sc = scenes[scIdx];
    const isNative = sc.stage !== undefined && sc.stage !== null && !!STAGE_MAP[sc.stage];

    els.edBgImg.src = sceneThumbUrl(sc);
    els.edBgImg.classList.toggle("native-stage", isNative);
    els.edCueTag.textContent = `#${state.selectedCueIdx + 1} · ${formatMs(cue.start_ms)}–${formatMs(cue.end_ms)}`;
    els.edSceneTag.textContent = isNative
      ? `S${String(sc.stage).padStart(2, "0")} ${STAGE_MAP[sc.stage].name}`
      : `BG: ${BG_MAP[sc.background] ? BG_MAP[sc.background].label : sc.background}`;

    const sp = BASE.speakers[cue.speaker] || { name: cue.speaker };
    const effPid = getEffectivePortrait(state.chapterKey, state.selectedCueIdx);
    const pMeta = PORTRAIT_MAP[effPid];
    if (pMeta) {
      els.edPortraitImg.src = pMeta.path;
      els.edPortraitImg.style.display = "block";
      els.edNameplate.classList.remove("no-portrait");
    } else {
      els.edPortraitImg.style.display = "none";
      els.edNameplate.classList.add("no-portrait");
    }
    els.edNameplate.textContent = sp.name;

    if (cue.zh) {
      els.edDialogueText.classList.remove("empty");
      els.edDialogueText.innerHTML = `${escapeHtml(cue.zh)}<span class="ed-cursor"></span>`;
    } else {
      els.edDialogueText.classList.add("empty");
      els.edDialogueText.textContent = "（无字幕 · 仅立绘 / 语气反应）";
    }

    // Update cue span indicator on audio bar
    if (ch.duration_ms > 0) {
      const leftPct = (cue.start_ms / ch.duration_ms) * 100;
      const widthPct = Math.max(0.6, ((cue.end_ms - cue.start_ms) / ch.duration_ms) * 100);
      els.audioCueSpan.style.left = `${leftPct}%`;
      els.audioCueSpan.style.width = `${widthPct}%`;
    }
  }

  // Tab 1: Portrait Picker
  function renderPortraitPicker() {
    const ch = getChapter();
    const cue = ch.cues[state.selectedCueIdx];
    if (!cue) return;

    const sp = BASE.speakers[cue.speaker] || { name: cue.speaker, group: "", portrait: "", color: "#94a3b8" };
    const effPid = getEffectivePortrait(state.chapterKey, state.selectedCueIdx);
    const origPid = cue.portrait || "";
    const modified = isPortraitModified(state.chapterKey, state.selectedCueIdx);
    const pMeta = PORTRAIT_MAP[effPid];

    els.portraitStatusLine.innerHTML = `
      <span style="font-family:var(--mono);font-weight:700">#${state.selectedCueIdx + 1}</span>
      <span class="speaker-pill"><span class="speaker-dot" style="background:${sp.color}"></span>${escapeHtml(sp.name)}</span>
      <span style="color:var(--text-2)">当前：</span>
      <strong style="color:${modified ? "var(--gold)" : "var(--text-0)"}">${escapeHtml(pMeta ? `${pMeta.label} (${effPid})` : "无立绘")}</strong>
    `;
    els.restorePortraitBtn.style.display = modified ? "inline-flex" : "none";
    els.showAllPortraitsChk.checked = state.showAllPortraits;
    els.portraitSearchInput.style.display = state.showAllPortraits ? "block" : "none";

    // Helpful contextual notices
    const notices = [];
    if (!sp.group && !state.showAllPortraits) {
      notices.push(
        `<div class="notice-box info"><strong>${escapeHtml(sp.name)}</strong> 在原设定中为无立绘角色。如需强行覆盖，可勾选上方“显示全部 72 张立绘”。</div>`
      );
    }
    if (effPid === "" && sp.portrait) {
      notices.push(
        `<div class="notice-box warn">注意：${escapeHtml(sp.name)} 在 library.json 中配有默认立绘（<code>${escapeHtml(sp.portrait)}</code>），清空后 <code>build_drama.py</code> 打包时会自动回退到其默认立绘。</div>`
      );
    }
    if (effPid && pMeta && sp.group !== pMeta.group) {
      notices.push(
        `<div class="notice-box warn">当前选择了跨角色立绘（<code>${escapeHtml(effPid)}</code>），标准 <code>build_drama.py</code> 校验要求立绘与角色匹配，应用时请注意。</div>`
      );
    }
    els.portraitNoticeArea.innerHTML = notices.join("");

    const frag = document.createDocumentFragment();
    const makeGrid = (items, showHotkeyNumbers) => {
      const grid = document.createElement("div");
      grid.className = "portrait-grid";
      items.forEach((p, idx) => {
        const card = document.createElement("div");
        card.className =
          "portrait-card" +
          (p.id === effPid ? " active" : "") +
          (p.id === origPid ? " is-orig" : "");
        card.dataset.portraitId = p.id;
        const hotkey = showHotkeyNumbers && idx < 9 ? `<span class="key-badge">${idx + 1}</span>` : "";
        const origBadge = p.id === origPid ? `<span class="orig-badge">原</span>` : "";
        card.innerHTML = `
          ${hotkey}
          ${origBadge}
          <div class="portrait-img-box"><img src="${escapeHtml(p.path)}" alt="" loading="lazy"></div>
          <div class="portrait-card-label">${escapeHtml(p.label)}</div>
          <div class="portrait-card-id">${escapeHtml(p.id)}</div>
        `;
        grid.appendChild(card);
      });
      return grid;
    };

    if (!state.showAllPortraits) {
      const ownList = sp.group ? PORTRAITS_BY_GROUP[sp.group] || [] : [];
      if (ownList.length > 0) {
        const hdr = document.createElement("div");
        hdr.className = "group-header";
        hdr.innerHTML = `<span>${escapeHtml(sp.name)} 专属立绘（${ownList.length} 张）</span><span style="font-weight:400;color:var(--text-2)">按键 1–${Math.min(9, ownList.length)} 速选</span>`;
        frag.appendChild(hdr);
        frag.appendChild(makeGrid(ownList, true));
      }
    } else {
      const q = state.portraitSearch.trim().toLowerCase();
      // Put current speaker's group first
      const orderedGroups = [...BASE.portrait_groups].sort((a, b) => {
        if (a.id === sp.group) return -1;
        if (b.id === sp.group) return 1;
        return 0;
      });
      for (const grp of orderedGroups) {
        const items = (PORTRAITS_BY_GROUP[grp.id] || []).filter((p) => {
          if (!q) return true;
          return `${p.label} ${p.id} ${grp.name}`.toLowerCase().includes(q);
        });
        if (items.length === 0) continue;
        const hdr = document.createElement("div");
        hdr.className = "group-header";
        hdr.innerHTML = `<span>${escapeHtml(grp.name)}（${items.length}）${grp.id === sp.group ? " · 当前角色" : ""}</span>`;
        frag.appendChild(hdr);
        frag.appendChild(makeGrid(items, grp.id === sp.group));
      }
    }

    const prevScroll = els.tabPortrait.scrollTop;
    els.portraitGridContainer.innerHTML = "";
    els.portraitGridContainer.appendChild(frag);
    els.tabPortrait.scrollTop = prevScroll;
  }

  // Tab 2: Scene & Background Picker
  function renderScenePicker() {
    const ch = getChapter();
    const cue = ch.cues[state.selectedCueIdx];
    if (!cue) return;

    const scenes = getEffectiveScenes();
    const scIdx = resolveSceneIndex(scenes, cue.start_ms);
    const sc = scenes[scIdx];
    const nextSc = scenes[scIdx + 1];

    // Compute cue range covered by current scene
    let rangeStart = 1;
    let rangeEnd = ch.cues.length;
    for (let i = 0; i < ch.cues.length; i++) {
      if (ch.cues[i].start_ms >= sc.start_ms) { rangeStart = i + 1; break; }
    }
    if (nextSc) {
      for (let i = ch.cues.length - 1; i >= 0; i--) {
        if (ch.cues[i].start_ms < nextSc.start_ms) { rangeEnd = i + 1; break; }
      }
    }

    els.modeEditSceneBtn.classList.toggle("active", state.sceneMode === "edit");
    els.modeInsertSceneBtn.classList.toggle("active", state.sceneMode === "insert");
    els.modeEditSceneSub.textContent = `编辑 ${formatMs(sc.start_ms)} 场景（覆盖 #${rangeStart}–#${rangeEnd}）`;
    els.modeInsertSceneSub.textContent =
      state.selectedCueIdx === 0
        ? `第 1 句已在开场 00:00.0，将直接修改开场背景`
        : `在 #${state.selectedCueIdx + 1} (${formatMs(cue.start_ms)}) 插入切换`;

    // Flashback helper box
    const showFb = state.sceneMode === "insert";
    els.flashbackBox.style.display = showFb ? "block" : "none";
    if (showFb) {
      const minNo = state.selectedCueIdx + 1;
      const maxNo = ch.cues.length;
      if (state.flashbackEndCueNo < minNo) state.flashbackEndCueNo = minNo;
      if (state.flashbackEndCueNo > maxNo) state.flashbackEndCueNo = maxNo;
      els.flashbackEnableChk.checked = state.flashbackEnabled;
      els.flashbackEndInput.min = String(minNo);
      els.flashbackEndInput.max = String(maxNo);
      els.flashbackEndInput.value = String(state.flashbackEndCueNo);

      if (!state.flashbackEnabled) {
        els.flashbackPreview.textContent = `未启用自动切回：新背景将从 #${minNo} 一直持续到下一个已有场景切换点或本章结尾。`;
      } else if (state.flashbackEndCueNo >= maxNo) {
        els.flashbackPreview.textContent = `已覆盖至本章最后一句 (#${maxNo})，无需插入切回点。`;
      } else {
        const retCue = ch.cues[state.flashbackEndCueNo]; // 0-based index = endCueNo = #(N+1)
        const origEndSc = scenes[resolveSceneIndex(scenes, ch.cues[state.flashbackEndCueNo - 1].start_ms)];
        els.flashbackPreview.textContent =
          `点击下方任一背景/场地，将在 #${minNo} (${formatMs(cue.start_ms)}) 切入，并在 #${state.flashbackEndCueNo + 1} (${formatMs(retCue.start_ms)}) 自动切回：${sceneDisplayLabel(origEndSc)}`;
      }
    }

    // Sub-tabs
    els.subtabNativeBtn.textContent = `MBAACC 原生场地 (${BASE.stages.length})`;
    els.subtabStaticBtn.textContent = `静态背景 (${BASE.backgrounds.length})`;
    els.subtabNativeBtn.classList.toggle("active", state.bgSubtab === "native");
    els.subtabStaticBtn.classList.toggle("active", state.bgSubtab === "static");
    els.nativeStagePane.style.display = state.bgSubtab === "native" ? "block" : "none";
    els.staticBgPane.style.display = state.bgSubtab === "static" ? "block" : "none";

    els.activeSceneMiniInfo.textContent = `当前：${sceneDisplayLabel(sc)}`;

    // Render Native Stages Grid
    if (state.bgSubtab === "native") {
      const q = state.stageSearch.trim().toLowerCase();
      const frag = document.createDocumentFragment();
      for (const st of BASE.stages) {
        if (q) {
          const hay = `${st.id} ${String(st.id).padStart(2, "0")} ${st.name} ${st.default_bg}`.toLowerCase();
          if (!hay.includes(q)) continue;
        }
        const isActive = state.sceneMode === "edit" && sc.stage === st.id;
        const card = document.createElement("div");
        card.className = "bg-card" + (isActive ? " active" : "");
        card.dataset.stageId = String(st.id);
        card.innerHTML = `
          <div class="bg-thumb native">
            <img src="${escapeHtml(st.thumb)}" alt="" loading="lazy">
            <span class="bg-id-tag">#${String(st.id).padStart(2, "0")}</span>
          </div>
          <div class="bg-card-body">
            <div class="bg-card-title" title="${escapeHtml(st.name)}">${escapeHtml(st.name)}</div>
            <div class="bg-card-sub">推荐回退: ${escapeHtml(BG_MAP[st.default_bg]?.label || st.default_bg)}</div>
          </div>
        `;
        frag.appendChild(card);
      }
      const prevScroll = els.tabScene.scrollTop;
      els.nativeStageGrid.innerHTML = "";
      els.nativeStageGrid.appendChild(frag);
      els.tabScene.scrollTop = prevScroll;
    }

    // Render Static Backgrounds Grid
    if (state.bgSubtab === "static") {
      const frag = document.createDocumentFragment();
      for (const bg of BASE.backgrounds) {
        const isActive = state.sceneMode === "edit" && sc.stage === undefined && sc.background === bg.id;
        const card = document.createElement("div");
        card.className = "bg-card" + (isActive ? " active" : "");
        card.dataset.bgId = bg.id;
        card.innerHTML = `
          <div class="bg-thumb">
            <img src="${escapeHtml(bg.path)}" alt="" loading="lazy">
            <span class="bg-id-tag">${escapeHtml(bg.id)}</span>
          </div>
          <div class="bg-card-body">
            <div class="bg-card-title">${escapeHtml(bg.label)}</div>
            <div class="bg-card-sub">${escapeHtml(bg.desc)}</div>
          </div>
        `;
        frag.appendChild(card);
      }
      const prevScroll = els.tabScene.scrollTop;
      els.staticBgGrid.innerHTML = "";
      els.staticBgGrid.appendChild(frag);
      els.tabScene.scrollTop = prevScroll;
    }
  }

  // Edit Mutations
  function setCuePortrait(cueIdx, portraitId) {
    const ch = getChapter();
    if (!ch.cues[cueIdx]) return;
    const current = getEffectivePortrait(state.chapterKey, cueIdx);
    if (current === portraitId) return;

    pushUndo();
    const ce = ensureChapterEdit();
    ce.portraits[cueIdx] = portraitId;
    cleanupChapterEdit();
    saveDraftToStorage();
    renderChapterBanner();
    renderTimeline();
    renderEdPreview();
    renderPortraitPicker();
  }

  function applySceneSelection({ background, stage }) {
    const ch = getChapter();
    const cue = ch.cues[state.selectedCueIdx];
    if (!cue) return;

    pushUndo();
    const scenes = cloneScenes(getEffectiveScenes());

    if (state.sceneMode === "edit") {
      const scIdx = resolveSceneIndex(scenes, cue.start_ms);
      const next = { start_ms: scenes[scIdx].start_ms, background };
      if (stage !== undefined && stage !== null) next.stage = stage;
      if (Array.isArray(scenes[scIdx].cast)) next.cast = [...scenes[scIdx].cast];
      scenes[scIdx] = next;

      const ce = ensureChapterEdit();
      ce.scenes = scenes;
      cleanupChapterEdit();
      saveDraftToStorage();
      refreshAll();
      showToast(`已更新 ${formatMs(next.start_ms)} 场景为：${sceneDisplayLabel(next)}`);
      return;
    }

    // Insert mode
    const insertMs = state.selectedCueIdx === 0 ? 0 : cue.start_ms;
    const newScene = { start_ms: insertMs, background };
    if (stage !== undefined && stage !== null) newScene.stage = stage;
    const existingIdx = scenes.findIndex((s) => s.start_ms === insertMs);
    const inheritedCast = existingIdx !== -1
      ? scenes[existingIdx].cast
      : (!state.flashbackEnabled ? scenes[resolveSceneIndex(scenes, insertMs)].cast : undefined);
    if (Array.isArray(inheritedCast)) newScene.cast = [...inheritedCast];

    let toastMsg = "";
    if (state.flashbackEnabled && state.flashbackEndCueNo < ch.cues.length) {
      const endCueIdx = Math.max(state.selectedCueIdx, Math.min(ch.cues.length - 1, state.flashbackEndCueNo - 1));
      const returnCue = ch.cues[endCueIdx + 1];
      const origAtEnd = scenes[resolveSceneIndex(scenes, ch.cues[endCueIdx].start_ms)];
      const returnScene = { start_ms: returnCue.start_ms, background: origAtEnd.background };
      if (origAtEnd.stage !== undefined && origAtEnd.stage !== null) returnScene.stage = origAtEnd.stage;
      if (Array.isArray(origAtEnd.cast)) returnScene.cast = [...origAtEnd.cast];

      // Remove scenes in [insertMs, returnCue.start_ms] and insert our pair cleanly
      const filtered = scenes.filter((s) => s.start_ms < insertMs || s.start_ms > returnCue.start_ms);
      filtered.push(newScene, returnScene);
      filtered.sort((a, b) => a.start_ms - b.start_ms);
      const ce = ensureChapterEdit();
      ce.scenes = filtered;
      toastMsg = `已从 #${state.selectedCueIdx + 1} 切入 ${sceneDisplayLabel(newScene)}，并在 #${endCueIdx + 2} 自动切回原背景`;
    } else {
      if (existingIdx !== -1) scenes[existingIdx] = newScene;
      else {
        scenes.push(newScene);
        scenes.sort((a, b) => a.start_ms - b.start_ms);
      }
      const ce = ensureChapterEdit();
      ce.scenes = scenes;
      toastMsg =
        insertMs === 0
          ? `已修改开场背景为：${sceneDisplayLabel(newScene)}`
          : `已在 #${state.selectedCueIdx + 1} (${formatMs(insertMs)}) 插入新背景：${sceneDisplayLabel(newScene)}`;
    }

    // Switch back to edit mode so immediate tweaking edits the newly created scene!
    state.sceneMode = "edit";
    cleanupChapterEdit();
    saveDraftToStorage();
    refreshAll();
    showToast(toastMsg);
  }

  function deleteSceneAt(sceneIdx) {
    const scenes = cloneScenes(getEffectiveScenes());
    if (sceneIdx <= 0 || sceneIdx >= scenes.length) return;
    const removed = scenes[sceneIdx];
    pushUndo();
    scenes.splice(sceneIdx, 1);
    const ce = ensureChapterEdit();
    ce.scenes = scenes;
    cleanupChapterEdit();
    saveDraftToStorage();
    refreshAll();
    showToast(`已删除 ${formatMs(removed.start_ms)} 的背景切换点`);
  }

  // Audio Controls
  function stopAudioMonitor() {
    if (state.audio.rafId) {
      cancelAnimationFrame(state.audio.rafId);
      state.audio.rafId = 0;
    }
  }

  function stopAudio(silent = false) {
    stopAudioMonitor();
    els.dramaAudio.pause();
    state.audio.mode = "idle";
    state.audio.playingCueIdx = -1;
    updateAudioButtons();
    if (!silent) renderTimeline();
  }

  function updateAudioButtons() {
    const playingSeg = state.audio.mode === "segment";
    const playingCont = state.audio.mode === "continuous";
    els.playCueBtn.textContent = playingSeg ? "⏸ 暂停本句" : "▶ 试听本句";
    els.playContBtn.textContent = playingCont ? "⏸ 暂停连续" : "▶▶ 连续播放";
    els.playContBtn.classList.toggle("btn-gold", playingCont);
  }

  function updateAudioProgressUI() {
    const ch = getChapter();
    const curMs = (els.dramaAudio.currentTime || 0) * 1000;
    const durMs = ch.duration_ms || 1;
    els.audioProgressFill.style.width = `${Math.min(100, (curMs / durMs) * 100)}%`;
    els.audioTimeText.textContent = `${formatMs(curMs)} / ${formatMs(durMs)}`;
  }

  function startAudioMonitor() {
    stopAudioMonitor();
    const tick = () => {
      const audio = els.dramaAudio;
      updateAudioProgressUI();
      if (state.audio.mode === "segment") {
        if (audio.currentTime * 1000 >= state.audio.segmentEndMs || audio.ended || audio.paused) {
          audio.pause();
          state.audio.mode = "idle";
          state.audio.playingCueIdx = -1;
          updateAudioButtons();
          renderTimeline();
          return;
        }
      } else if (state.audio.mode === "continuous") {
        if (audio.ended || audio.paused) {
          state.audio.mode = "idle";
          state.audio.playingCueIdx = -1;
          updateAudioButtons();
          renderTimeline();
          return;
        }
        const curMs = audio.currentTime * 1000;
        const cues = getChapter().cues;
        // Find active cue for current playback position
        let activeIdx = state.audio.playingCueIdx;
        for (let i = 0; i < cues.length; i++) {
          if (curMs >= cues[i].start_ms && curMs <= cues[i].end_ms) {
            activeIdx = i;
            break;
          }
        }
        if (activeIdx !== state.audio.playingCueIdx && activeIdx >= 0) {
          state.audio.playingCueIdx = activeIdx;
          selectCue(activeIdx, { scrollIntoView: true, keepAudio: true });
        }
      } else {
        return;
      }
      state.audio.rafId = requestAnimationFrame(tick);
    };
    state.audio.rafId = requestAnimationFrame(tick);
  }

  function playFromMs(startMs, mode, cueIdx, endMs = 0) {
    const audio = els.dramaAudio;
    const ch = getChapter();
    const targetSrc = ch.audio;
    if (audio.dataset.loadedKey !== state.chapterKey) {
      audio.src = targetSrc;
      audio.dataset.loadedKey = state.chapterKey;
    }

    const doSeekAndPlay = () => {
      audio.currentTime = Math.max(0, startMs / 1000);
      state.audio.mode = mode;
      state.audio.playingCueIdx = cueIdx;
      state.audio.segmentEndMs = endMs;
      const p = audio.play();
      if (p && typeof p.catch === "function") {
        p.catch((err) => {
          showToast(`音频播放失败：${err.message || err}`, "err");
          stopAudio();
        });
      }
      updateAudioButtons();
      renderTimeline();
      startAudioMonitor();
    };

    if (audio.readyState >= 1) {
      doSeekAndPlay();
    } else {
      const onLoaded = () => {
        audio.removeEventListener("loadedmetadata", onLoaded);
        doSeekAndPlay();
      };
      audio.addEventListener("loadedmetadata", onLoaded);
      audio.load();
    }
  }

  function togglePlayCueSegment(cueIdx = state.selectedCueIdx) {
    if (state.audio.mode === "segment" && state.audio.playingCueIdx === cueIdx) {
      stopAudio();
      return;
    }
    const cue = getChapter().cues[cueIdx];
    if (!cue) return;
    if (cueIdx !== state.selectedCueIdx) {
      selectCue(cueIdx, { keepAudio: true });
    }
    playFromMs(cue.start_ms, "segment", cueIdx, cue.end_ms);
  }

  function togglePlayContinuous() {
    if (state.audio.mode === "continuous") {
      stopAudio();
      return;
    }
    const cue = getChapter().cues[state.selectedCueIdx];
    if (!cue) return;
    playFromMs(cue.start_ms, "continuous", state.selectedCueIdx, 0);
  }

  // Selection & Navigation
  function selectCue(cueIdx, opts = {}) {
    const ch = getChapter();
    const clamped = Math.max(0, Math.min(ch.cues.length - 1, cueIdx));
    state.selectedCueIdx = clamped;
    state.flashbackEndCueNo = Math.min(ch.cues.length, clamped + 4);
    if (!opts.keepAudio && state.audio.mode === "segment") {
      stopAudio(true);
    }
    renderTimeline();
    renderEdPreview();
    renderPortraitPicker();
    renderScenePicker();
    if (opts.scrollIntoView) {
      scrollToSelectedCue();
    }
  }

  function scrollToSelectedCue() {
    const card = els.timelineList.querySelector(`.cue-card[data-cue-idx="${state.selectedCueIdx}"]`);
    if (card) {
      card.scrollIntoView({ behavior: "smooth", block: "center" });
    }
  }

  function setTab(tabName) {
    state.activeTab = tabName;
    els.tabBtnPortrait.classList.toggle("active", tabName === "portrait");
    els.tabBtnScene.classList.toggle("active", tabName === "scene");
    els.tabPortrait.classList.toggle("active", tabName === "portrait");
    els.tabScene.classList.toggle("active", tabName === "scene");
    if (tabName === "portrait") renderPortraitPicker();
    else renderScenePicker();
  }

  function switchChapter(chKey) {
    if (!BASE.chapters[chKey]) return;
    stopAudio(true);
    state.chapterKey = chKey;
    state.selectedCueIdx = 0;
    state.speakerFilter = "";
    state.sceneMode = "edit";
    state.flashbackEnabled = false;
    state.flashbackEndCueNo = Math.min(BASE.chapters[chKey].cues.length, 4);

    // Preload audio metadata for new chapter
    els.dramaAudio.src = BASE.chapters[chKey].audio;
    els.dramaAudio.dataset.loadedKey = chKey;
    els.audioProgressFill.style.width = "0%";
    els.audioTimeText.textContent = `00:00.0 / ${formatMs(BASE.chapters[chKey].duration_ms)}`;

    populateChapterSelect();
    populateSpeakerFilter();
    refreshAll();
    els.timelineList.scrollTop = 0;
  }

  function refreshAll() {
    updateSaveBadge();
    updateUndoButton();
    renderChapterBanner();
    renderTimeline();
    renderEdPreview();
    renderPortraitPicker();
    renderScenePicker();
  }

  // Event Wiring
  function bindEvents() {
    els.chapterSelect.addEventListener("change", (e) => switchChapter(e.target.value));
    els.prevChapterBtn.addEventListener("click", () => {
      const idx = CHAPTER_ORDER.indexOf(state.chapterKey);
      if (idx > 0) switchChapter(CHAPTER_ORDER[idx - 1]);
    });
    els.nextChapterBtn.addEventListener("click", () => {
      const idx = CHAPTER_ORDER.indexOf(state.chapterKey);
      if (idx < CHAPTER_ORDER.length - 1) switchChapter(CHAPTER_ORDER[idx + 1]);
    });

    els.undoBtn.addEventListener("click", undoChapter);
    els.resetChapterBtn.addEventListener("click", () => {
      const st = countChapterStats(state.chapterKey);
      if (st.total === 0) {
        showToast("当前章节尚无修改", "warn");
        return;
      }
      if (!confirm(`确定要重置本章的 ${st.portraitCount} 处表情修改与 ${st.sceneChanged} 处背景修改吗？`)) return;
      pushUndo();
      delete state.edits.chapters[state.chapterKey];
      saveDraftToStorage();
      refreshAll();
      showToast("已重置当前章节修改");
    });

    els.clearAllDraftBtn.addEventListener("click", () => {
      const st = countGlobalStats();
      if (st.chaptersModified === 0) {
        showToast("当前没有任何暂存修改", "warn");
        return;
      }
      if (!confirm(`确定要清空全部 ${st.chaptersModified} 个章节的暂存修改（${st.portraits} 表情 / ${st.sceneEdits} 背景）吗？此操作不可撤销。`)) return;
      state.edits = { chapters: {} };
      state.undoStacks = {};
      saveDraftToStorage();
      refreshAll();
      showToast("已清空全部本地暂存修改");
    });

    els.exportBtn.addEventListener("click", exportEditsFile);
    els.copyJsonBtn.addEventListener("click", copyEditsJson);
    els.importBtn.addEventListener("click", () => els.importFileInput.click());
    els.importFileInput.addEventListener("change", (e) => {
      const file = e.target.files && e.target.files[0];
      e.target.value = "";
      if (!file) return;
      const reader = new FileReader();
      reader.onload = () => {
        try {
          importEditsObject(JSON.parse(String(reader.result)));
        } catch (err) {
          showToast(`JSON 解析失败：${err.message}`, "err");
        }
      };
      reader.readAsText(file, "utf-8");
    });

    // Filters
    els.speakerFilter.addEventListener("change", (e) => {
      state.speakerFilter = e.target.value;
      renderTimeline();
    });
    els.searchInput.addEventListener("input", (e) => {
      state.searchText = e.target.value;
      els.searchClearBtn.style.display = state.searchText ? "block" : "none";
      renderTimeline();
    });
    els.searchClearBtn.addEventListener("click", () => {
      state.searchText = "";
      els.searchInput.value = "";
      els.searchClearBtn.style.display = "none";
      renderTimeline();
    });
    els.quickFilterGroup.addEventListener("click", (e) => {
      const btn = e.target.closest(".pill-btn");
      if (!btn) return;
      state.quickFilter = btn.dataset.filter;
      for (const b of els.quickFilterGroup.querySelectorAll(".pill-btn")) {
        b.classList.toggle("active", b === btn);
      }
      renderTimeline();
    });
    els.scrollToSelectedBtn.addEventListener("click", scrollToSelectedCue);

    // Timeline click delegation
    els.timelineList.addEventListener("click", (e) => {
      const actionBtn = e.target.closest("[data-action]");
      if (actionBtn) {
        e.stopPropagation();
        const act = actionBtn.dataset.action;
        if (act === "play-cue") {
          togglePlayCueSegment(Number(actionBtn.dataset.cue));
        } else if (act === "insert-scene") {
          const cIdx = Number(actionBtn.dataset.cue);
          state.sceneMode = "insert";
          selectCue(cIdx);
          setTab("scene");
        } else if (act === "edit-scene") {
          const anchor = Number(actionBtn.dataset.anchor);
          state.sceneMode = "edit";
          selectCue(anchor);
          setTab("scene");
        } else if (act === "delete-scene") {
          const sIdx = Number(actionBtn.dataset.sidx);
          deleteSceneAt(sIdx);
        }
        return;
      }

      const cueCard = e.target.closest(".cue-card");
      if (cueCard) {
        const cIdx = Number(cueCard.dataset.cueIdx);
        const clickedAvatar = !!e.target.closest(".cue-avatar");
        selectCue(cIdx);
        if (clickedAvatar) setTab("portrait");
      }
    });

    // Audio bar
    els.playCueBtn.addEventListener("click", () => togglePlayCueSegment(state.selectedCueIdx));
    els.playContBtn.addEventListener("click", togglePlayContinuous);
    els.stopAudioBtn.addEventListener("click", () => stopAudio());
    els.audioProgress.addEventListener("click", (e) => {
      const rect = els.audioProgress.getBoundingClientRect();
      const ratio = Math.max(0, Math.min(1, (e.clientX - rect.left) / rect.width));
      const targetMs = ratio * getChapter().duration_ms;
      playFromMs(targetMs, "continuous", state.selectedCueIdx, 0);
    });
    els.volumeSlider.addEventListener("input", (e) => {
      const vol = Number(e.target.value);
      els.dramaAudio.volume = vol;
      try { localStorage.setItem(VOL_STORAGE_KEY, String(vol)); } catch {}
    });

    // Inspector tabs
    els.tabBtnPortrait.addEventListener("click", () => setTab("portrait"));
    els.tabBtnScene.addEventListener("click", () => setTab("scene"));

    // Portrait picker controls
    els.restorePortraitBtn.addEventListener("click", () => {
      const orig = getChapter().cues[state.selectedCueIdx].portrait || "";
      setCuePortrait(state.selectedCueIdx, orig);
      showToast("已恢复本句原始表情");
    });
    els.clearPortraitBtn.addEventListener("click", () => {
      setCuePortrait(state.selectedCueIdx, "");
      showToast("已清空本句立绘");
    });
    els.showAllPortraitsChk.addEventListener("change", (e) => {
      state.showAllPortraits = e.target.checked;
      renderPortraitPicker();
    });
    els.portraitSearchInput.addEventListener("input", (e) => {
      state.portraitSearch = e.target.value;
      renderPortraitPicker();
    });
    els.portraitGridContainer.addEventListener("click", (e) => {
      const card = e.target.closest(".portrait-card");
      if (!card) return;
      setCuePortrait(state.selectedCueIdx, card.dataset.portraitId);
    });

    // Scene picker controls
    els.modeEditSceneBtn.addEventListener("click", () => {
      state.sceneMode = "edit";
      renderScenePicker();
    });
    els.modeInsertSceneBtn.addEventListener("click", () => {
      state.sceneMode = "insert";
      renderScenePicker();
    });
    els.flashbackEnableChk.addEventListener("change", (e) => {
      state.flashbackEnabled = e.target.checked;
      renderScenePicker();
    });
    els.flashbackEndInput.addEventListener("input", (e) => {
      const val = parseInt(e.target.value, 10);
      if (!Number.isNaN(val)) {
        state.flashbackEndCueNo = val;
        state.flashbackEnabled = true;
        renderScenePicker();
      }
    });
    els.fbOnlyThisBtn.addEventListener("click", () => {
      state.flashbackEnabled = true;
      state.flashbackEndCueNo = state.selectedCueIdx + 1;
      renderScenePicker();
    });
    els.fbMinusBtn.addEventListener("click", () => {
      state.flashbackEnabled = true;
      state.flashbackEndCueNo = Math.max(state.selectedCueIdx + 1, state.flashbackEndCueNo - 1);
      renderScenePicker();
    });
    els.fbPlusBtn.addEventListener("click", () => {
      state.flashbackEnabled = true;
      state.flashbackEndCueNo = Math.min(getChapter().cues.length, state.flashbackEndCueNo + 1);
      renderScenePicker();
    });
    els.fbPlus3Btn.addEventListener("click", () => {
      state.flashbackEnabled = true;
      state.flashbackEndCueNo = Math.min(getChapter().cues.length, state.flashbackEndCueNo + 3);
      renderScenePicker();
    });

    els.bgSubtabGroup.addEventListener("click", (e) => {
      const btn = e.target.closest(".pill-btn");
      if (!btn) return;
      state.bgSubtab = btn.dataset.subtab;
      renderScenePicker();
    });
    els.stageSearchInput.addEventListener("input", (e) => {
      state.stageSearch = e.target.value;
      renderScenePicker();
    });
    els.fallbackBgSelect.addEventListener("change", (e) => {
      state.fallbackBgMode = e.target.value;
      if (state.sceneMode === "edit") {
        const cue = getChapter().cues[state.selectedCueIdx];
        const scenes = getEffectiveScenes();
        const sc = cue ? scenes[resolveSceneIndex(scenes, cue.start_ms)] : null;
        if (sc && sc.stage !== undefined && sc.stage !== null && STAGE_MAP[sc.stage]) {
          const nextBg = state.fallbackBgMode === "auto" ? STAGE_MAP[sc.stage].default_bg : state.fallbackBgMode;
          if (nextBg && nextBg !== sc.background) {
            applySceneSelection({ background: nextBg, stage: sc.stage });
          }
        }
      }
    });

    els.nativeStageGrid.addEventListener("click", (e) => {
      const card = e.target.closest(".bg-card");
      if (!card) return;
      const stageId = Number(card.dataset.stageId);
      const st = STAGE_MAP[stageId];
      if (!st) return;
      const fallbackBg = state.fallbackBgMode === "auto" ? st.default_bg : state.fallbackBgMode;
      applySceneSelection({ background: fallbackBg, stage: stageId });
    });

    els.staticBgGrid.addEventListener("click", (e) => {
      const card = e.target.closest(".bg-card");
      if (!card) return;
      const bgId = card.dataset.bgId;
      if (!BG_MAP[bgId]) return;
      applySceneSelection({ background: bgId, stage: undefined });
    });

    // Global Keyboard Shortcuts
    document.addEventListener("keydown", (e) => {
      const tag = (e.target && e.target.tagName) || "";
      const typing = tag === "INPUT" || tag === "TEXTAREA" || tag === "SELECT" || (e.target && e.target.isContentEditable);

      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === "z" && !typing) {
        e.preventDefault();
        undoChapter();
        return;
      }
      if (typing) return;

      if (e.key === "ArrowDown" || e.key === "ArrowUp") {
        e.preventDefault();
        const list = state.visibleCueIndices;
        if (list.length === 0) return;
        const pos = list.indexOf(state.selectedCueIdx);
        let nextIdx;
        if (pos === -1) {
          nextIdx = e.key === "ArrowDown" ? list[0] : list[list.length - 1];
        } else {
          const nextPos = Math.max(0, Math.min(list.length - 1, pos + (e.key === "ArrowDown" ? 1 : -1)));
          nextIdx = list[nextPos];
        }
        if (nextIdx !== state.selectedCueIdx) {
          selectCue(nextIdx, { scrollIntoView: true });
        }
        return;
      }

      if (e.code === "Space") {
        e.preventDefault();
        togglePlayCueSegment(state.selectedCueIdx);
        return;
      }

      if (!e.ctrlKey && !e.metaKey && !e.altKey && /^[1-9]$/.test(e.key)) {
        const cue = getChapter().cues[state.selectedCueIdx];
        if (!cue) return;
        const sp = BASE.speakers[cue.speaker];
        const own = sp && sp.group ? PORTRAITS_BY_GROUP[sp.group] || [] : [];
        const pick = own[Number(e.key) - 1];
        if (pick) {
          e.preventDefault();
          setCuePortrait(state.selectedCueIdx, pick.id);
          showToast(`#${state.selectedCueIdx + 1} 表情 → ${pick.label}`);
        }
      }
    });
  }

  // Boot
  function init() {
    els.brandSub.textContent =
      `${BASE.meta.total_chapters} 章节 · ${BASE.meta.total_cues.toLocaleString()} 句 · ${BASE.meta.total_portraits} 立绘 · ${BASE.meta.total_stages} 原生场地`;

    try {
      const savedVol = localStorage.getItem(VOL_STORAGE_KEY);
      if (savedVol !== null) {
        const v = Math.max(0, Math.min(1, Number(savedVol)));
        els.volumeSlider.value = String(v);
        els.dramaAudio.volume = v;
      } else {
        els.dramaAudio.volume = 0.85;
      }
    } catch {
      els.dramaAudio.volume = 0.85;
    }

    loadDraftFromStorage();
    populateFallbackBgSelect();
    bindEvents();
    switchChapter(CHAPTER_ORDER[0]);
  }

  init();
})();
</script>
</body>
</html>
"""


def build_editor(game_dir: Path = STOCK, output_html: Path = OUTPUT_HTML) -> dict[str, object]:
    data = collect_editor_data(game_dir)
    embedded = safe_embed_json(data)
    html = HTML_TEMPLATE.replace("__EMBEDDED_DATA__", embedded)
    output_html.parent.mkdir(parents=True, exist_ok=True)
    tmp = output_html.with_suffix(".html.tmp")
    tmp.write_text(html, encoding="utf-8", newline="\n")
    tmp.replace(output_html)
    return data


def main() -> None:
    data = build_editor()
    meta = data["meta"]
    print(
        f"Built {OUTPUT_HTML} ({OUTPUT_HTML.stat().st_size:,} bytes): "
        f"{meta['total_chapters']} chapters, {meta['total_cues']} cues, "
        f"{meta['total_portraits']} portraits, {meta['total_backgrounds']} static BGs, "
        f"{meta['total_stages']} native stages -> {ASSETS_STAGES_DIR}"
    )


if __name__ == "__main__":
    main()
