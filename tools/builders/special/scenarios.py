"""Shared cast/edition names and script-backed Scenario Play nodes."""
from collections import defaultdict
import json
from pathlib import Path
import re

LANGS = ("jpn", "eng", "zh", "kor", "rus", "fra", "spa")


def default_release(root: Path) -> Path:
    active = root / "active.json"
    if active.is_file():
        data = json.loads(active.read_text(encoding="utf-8"))
        rev = data.get("rev") if isinstance(data, dict) else None
        if (isinstance(rev, str) and rev and rev not in (".", "..")
                and not any(sep in rev for sep in ("/", "\\", ":"))):
            return root / "releases" / rev
    return root


def verify_contract_revision(existing, expected, release_name: str, label: str) -> None:
    if not isinstance(existing, dict):
        raise ValueError(f"Invalid {label}")
    rev = existing.get("staged_revision")
    if not isinstance(rev, str) or not rev:
        raise ValueError(f"Invalid staged_revision in {label}")
    if {**existing, "staged_revision": release_name} != expected:
        raise ValueError(f"{label} mismatch")


def localized(*values):
    if len(values) == 1:
        values *= len(LANGS)
    return dict(zip(LANGS, values, strict=True))


EDITIONS = {
    "mb2002": localized("MELTY BLOOD (2002)"),
    "react": localized("MELTY BLOOD Re-ACT"),
    "mbac": localized("Act Cadenza"),
    "mbaa": localized("Actress Again"),
    "mbaacc": localized("Actress Again Current Code"),
    "boss_rush": localized("ボスラッシュ", "Boss Rush", "首领挑战", "보스 러시", "Босс-раш", "Boss Rush", "Boss Rush"),
}

# Stable file keys match charaselect.txt, including the restored giant bosses.
_CAST = """\
0 sion シオン|Sion|紫苑|시온|Сион|Sion|Sion
1 arc アルクェイド|Arcueid|爱尔奎特|알퀘이드|Арквейд|Arcueid|Arcueid
2 ciel シエル|Ciel|希耶尔|시엘|Сиэль|Ciel|Ciel
3 akiha 遠野秋葉|Tohno Akiha|远野秋叶|토오노 아키하|Тоно Акиха|Tohno Akiha|Tohno Akiha
4 hisui_and_kohaku 翡翠＆琥珀|Hisui & Kohaku|翡翠与琥珀|히스이 & 코하쿠|Хисуи и Кохаку|Hisui et Kohaku|Hisui y Kohaku
5 hisui 翡翠|Hisui|翡翠|히스이|Хисуи|Hisui|Hisui
6 kohaku 琥珀|Kohaku|琥珀|코하쿠|Кохаку|Kohaku|Kohaku
7 shiki 遠野志貴|Tohno Shiki|远野志贵|토오노 시키|Тоно Сики|Tohno Shiki|Tohno Shiki
8 miyako 有間都古|Arima Miyako|有间都古|아리마 미야코|Арима Мияко|Arima Miyako|Arima Miyako
9 warakia ワラキアの夜|Night of Wallachia|瓦拉齐亚之夜|왈라키아의 밤|Ночь Валахии|Nuit de Valachie|Noche de Valaquia
10 nero ネロ・カオス|Nrvnqsr Chaos|尼禄·卡奥斯|네로 카오스|Неро Хаос|Nrvnqsr Chaos|Nrvnqsr Chaos
11 v_sion 吸血鬼シオン|Sion TATARI|吸血鬼紫苑|흡혈귀 시온|Вампир Сион|Sion vampire|Sion vampira
12 warc 暴走アルクェイド|Red Arcueid|暴走爱尔奎特|폭주 알퀘이드|Красная Арквейд|Arcueid rouge|Arcueid roja
13 akaakiha 赤主秋葉|Akiha Vermilion|赤主秋叶|적주 아키하|Алая Акиха|Akiha vermillon|Akiha bermellón
14 m_hisui メカヒスイ|Mech-Hisui|机械翡翠|메카히스이|Меха-Хисуи|Mech-Hisui|Mech-Hisui
15 nanaya 七夜志貴|Nanaya Shiki|七夜志贵|나나야 시키|Наная Сики|Nanaya Shiki|Nanaya Shiki
16 g_akiha G秋葉|G-Akiha|巨型秋叶|G 아키하|G-Акиха|G-Akiha|G-Akiha
17 satsuki 弓塚さつき|Yumizuka Satsuki|弓冢五月|유미즈카 사츠키|Юмидзука Сацуки|Yumizuka Satsuki|Yumizuka Satsuki
18 len レン|Len|莲|렌|Лен|Len|Len
19 p_ciel 完全武装シエル|Powered Ciel|完全武装希耶尔|완전무장 시엘|Вооружённая Сиэль|Ciel en armes|Ciel armada
20 neco ネコアルク|Neco-Arc|猫姬|네코알크|Неко-Арк|Neco-Arc|Neco-Arc
22 aoko 蒼崎青子|Aozaki Aoko|苍崎青子|아오자키 아오코|Аодзаки Аоко|Aozaki Aoko|Aozaki Aoko
23 wlen 白レン|White Len|白莲|화이트 렌|Белая Лен|Len blanche|Len blanca
25 nechaos ネコアルク・カオス|Neco-Arc Chaos|混沌猫姬|네코알크 카오스|Неко-Арк Хаос|Neco-Arc Chaos|Neco-Arc Chaos
26 damien ダミアン軍団|Damien Army|达米安军团|다미안 군단|Армия Дамиана|Armée de Damien|Ejército de Damien
27 g_chaos ネコカオス・ブラックG666|Black G666|混沌猫姬·黑G666|블랙 G666|Чёрный G666|G666 noir|G666 negro
28 kishima 軋間紅摩|Kishima Kouma|轧间红摩|키시마 코우마|Кисима Коума|Kishima Kouma|Kishima Kouma
29 s_akiha 制服秋葉|Tohno Akiha (Uniform)|远野秋叶（制服）|토오노 아키하(교복)|Тоно Акиха (форма)|Tohno Akiha (uniforme)|Tohno Akiha (uniforme)
30 ries リーズバイフェ|Riesbyfe|莉兹拜斐|리즈바이페|Ризбайфе|Riesbyfe|Riesbyfe
31 roa ロア|Roa|罗亚|로아|Роа|Roa|Roa
32 hermes オシリスの砂|Dust of Osiris|奥西里斯之砂|오시리스의 모래|Прах Осириса|Poussière d'Osiris|Polvo de Osiris
33 ryougi 両儀式|Ryougi Shiki|两仪式|료우기 시키|Рёги Сики|Ryougi Shiki|Ryougi Shiki
34 mech_and_neco ネコ＆メカ|Neco & Mech|猫姬与机械翡翠|네코 & 메카|Неко и Меха|Neco et Mech|Neco y Mech
35 mech_and_kohaku 琥珀＆メカ|Kohaku & Mech|琥珀与机械翡翠|코하쿠 & 메카|Кохаку и Меха|Kohaku et Mech|Kohaku y Mech
51 p_arc 姫アルク|Archetype: Earth|真祖爱尔奎特|아키타입: 어스|Архетип: Земля|Archétype : Terre|Arquetipo: Tierra
"""
CAST = {int(cid): dict(cid=int(cid), key=key, names=localized(*names.split("|")))
        for cid, key, names in (line.split(" ", 2) for line in _CAST.splitlines())}
IDS = {c["key"]: cid for cid, c in CAST.items()}
IDS.update(nechaosex=25, necoex=20, riesex=30, shiki_boss=7, gakiha=16, hiskoh=4,
           f_ciel=19, neko=20, w_len=23, hisui_kohaku=4)
KINDS = {
    "start": localized("プロローグ", "Prologue", "序幕", "프롤로그", "Пролог", "Prologue", "Prólogo"),
    "battle": localized("第{}戦", "Battle {}", "第{}战", "제{}전", "Бой {}", "Combat {}", "Combate {}"),
    "ending": localized("エピローグ", "Epilogue", "尾声", "에필로그", "Эпилог", "Épilogue", "Epílogo"),
}


def routes(raw):
    """Column five selects a numbered dialogue variant. -1 means no script."""
    lines = iter(line for row in raw.splitlines() if (line := row.split(b"//", 1)[0].strip()))
    events = {}
    for _ in range(int(next(lines))):
        for stage in range(1, int(next(lines)) + 1):
            row = list(map(int, next(lines).split(b",")))
            enemy, _, _, _, variant, _ = row
            if variant >= 0:
                # Backgrounds may differ between tables. Keep the first applicable row.
                first = events.setdefault((stage, variant), row)
                if first[0] != enemy:
                    raise ValueError(f"Ambiguous opponent for stage {stage}, variant {variant}")
    if list(lines) != [b"ED"]:
        raise ValueError(f"Malformed or ambiguous scenario route: {events}")
    return [(stage, variant, row) for (stage, variant), row in sorted(events.items())]


_DIALOGUE_RE = re.compile(rb"(?:MD|XM)\s")
_PHASE_BY_KIND = {"start": 255, "ending": 1, "battle": 0}


def has_dialogue(raw):
    pending = False
    for row in raw.splitlines():
        line = row.split(b"//", 1)[0].strip()
        if not line:
            continue
        if pending and line != b"ED":
            return True
        pending = bool(_DIALOGUE_RE.match(line))
    return False


def node(stem, kind, stage=0, opponent=-1, suffix=""):
    labels = {}
    for lang in LANGS:
        title = KINDS[kind][lang].format(stage)
        if opponent >= 0:
            # Boss Rush tables reference distinct enemy slots with the same display name.
            title += " · " + CAST[opponent - 50 if opponent > 51 else opponent]["names"][lang]
        labels[lang] = title + suffix
    return dict(id=stem, script=stem + ".txt", kind=kind, stage_num=stage,
                opponent_cid=opponent, labels=labels)


def scan_edition(ctx, mode, bindings=None):
    if mode == "base":
        pack = ctx.stock["0007.p"]
        with pack.batch_reader() as get:
            scripts = {Path(k).stem: get(k) for k in pack.entries
                       if k.startswith("story/battle/jpn/") and k.endswith(".txt")}
        tables = {k[:-6]: v for k, v in scripts.items() if k.endswith("_table")}
    else:
        tables = {p.stem[:-6]: p.read_bytes()
                  for p in sorted((ctx.release / "common" / mode / "routes").glob("*_table.txt"))}
        scripts = {p.stem: p.read_bytes()
                   for p in sorted((ctx.release / "jpn" / mode / "scripts").glob("*.txt"))}
    actors = defaultdict(list)
    def append(cid, scene, route=None):
        actors[cid].append(scene)
        if bindings is None:
            return
        phase = _PHASE_BY_KIND[scene["kind"]]
        if scene["id"] == "p_arc09a":
            phase = 10
        bindings[mode + "/" + scene["script"]] = dict(
            actor=cid, phase=phase, host="world" if phase == 0 else "screen9", route=route)

    for key, table in sorted(tables.items()):
        # common has no character story. ries_all reuses the numbered Ries scripts.
        if key in {"common", "ries_all", "b_arc"} or mode == "base" and key in {"shiki_boss", "boss_rash"}:
            continue
        if key == "xnechaos":
            if tables["nechaosex"] != table or any(scripts["nechaosex" + n[len(key):]] != raw
                                                  for n, raw in scripts.items()
                                                  if n.startswith(key) and not n.endswith("_win")):
                raise ValueError("MBAC EX aliases diverged")
            continue
        events = routes(table)
        if key == "boss_rash":
            for i, cid in enumerate((20, 25, 33)):
                script = f"boss_rash_start{i:02}"
                if has_dialogue(scripts[script]):
                    append(cid, node(script, "start"))
            continue
        prefix = " EX" if key.endswith("ex") else ""
        candidates = [node(key + "_start", "start", suffix=prefix)]
        by_name = {}
        for stage, variant, row in events:
            enemy = row[0]
            name = "shiki_boss_rash" if key == "shiki_boss" else key
            name += f"{stage:02}" + (f"_{variant}" if variant else "")
            by_name[name] = row
            candidates.append(node(name, "battle", stage, enemy, prefix))
            if name + "a" in scripts:
                by_name[name + "a"] = row
                candidates.append(node(name + "a", "battle", stage, enemy, prefix + " II"))
        candidates.append(node(key + ("_end" if key == "shiki_boss" else "_ending"),
                               "ending", suffix=prefix))
        for scene in candidates:
            stem = scene["id"]
            if stem not in scripts and scene["kind"] == "battle":
                raise ValueError(f"Missing scripted battle {mode}/{stem}")
            if has_dialogue(scripts.get(stem, b"")):
                append(IDS[key], scene, by_name.get(stem))
    if not actors:
        raise ValueError(f"No scenes for {mode}")
    return [dict(**CAST[cid], scenes=scenes) for cid, scenes in sorted(actors.items())]


def build(ctx, bindings=None):
    editions = []
    for mode, edition in (("react", 2), ("mbac", 1), ("boss_rush", 3), ("base", 0)):
        key = "mbaacc" if mode == "base" else mode
        editions.append(dict(id=key, mode=mode, story_edition=edition, labels=EDITIONS[key],
                             characters=scan_edition(ctx, mode, bindings)))
    return dict(schema=1, editions=editions)
