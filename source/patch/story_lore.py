"""Apply Japanese-source dialogue reviews and terminology corrections."""

from collections import defaultdict
import json
import re

import story


TERMS = (
    ("ワラキアの夜", r"瓦拉齐亚的夜(?:晚)?", "瓦拉齐亚之夜"),
    ("オシリスの砂", r"[奥欧]西里斯(?:的沙[粒子尘]?|之沙)", "奥西里斯之砂"),
    ("ズェピア", r"泽皮亚", "茨比亚"),
    ("分割思考", r"分割思维", "分割思考"),
    ("統一言語", r"统合语言", "统一语言"),
    ("アトラス院", r"阿特拉斯学院", "阿特拉斯院"),
    ("バレルレプリカ", r"巴雷尔复制品", "模造黑枪"),
    ("路地裏同盟", r"(?:后巷|小巷)同盟", "小巷子同盟"),
)
_COMPILED_TERMS = tuple((ja, re.compile(pat), std) for ja, pat, std in TERMS)
TATARI_SOURCE = re.compile(r"タタリ|ＴＡＴＡＲＩ|TATARI", re.I)
TATARI_TRANSLATION = re.compile(r" *(?:祸祟|(?<!作)祟|ＴＡＴＡＲＩ|TATARI) *", re.I)
SHARED_LINES = {
    "侵入個体を統一言語に変換した後、最終記述を開始。\n"
    "歴史を崩壊域までショートカット、その結末を\n記録する。":
        "将入侵个体转为统一语言后，启动最终记述。跳过历史进程，直抵崩坏域，记录其结局。",
    "私は冥界の鳥。\n死に絶えるオシリスの砂。\n霊長を救う、最後のアトラスである。":
        "我是冥界之鸟，是走向灭绝的奥西里斯之砂，是拯救灵长的最后一位阿特拉斯。",
}


def apply_review(units, translations, review_file):
    pages = defaultdict(list)
    by_key = {}
    for unit in units:
        group, _ = unit.key.rsplit(":", 1)
        pages[group].append(unit)
        by_key[unit.key] = unit

    reviewed = set()
    for group, lines in json.loads(review_file.read_text(encoding="utf-8")).items():
        if isinstance(lines, str):
            group_units, lines = [by_key[group]], [lines]
        else:
            group_units = pages[group]
        if not group_units or len(group_units) != len(lines):
            raise ValueError(f"wrong dialogue page count in {group}")
        for unit, zh in zip(group_units, lines):
            translations[unit.key] = {"zh": zh, "source_hash": unit.source_hash}
            reviewed.add(unit.key)

    terminology_updates = 0
    for unit in units:
        if unit.key not in translations:
            continue
        if unit.source in SHARED_LINES:
            translations[unit.key] = {"zh": SHARED_LINES[unit.source], "source_hash": unit.source_hash}
            reviewed.add(unit.key)
            continue
        row = translations[unit.key]
        zh = row["zh"]
        if TATARI_SOURCE.search(story.clean_japanese(unit.source)):
            zh = TATARI_TRANSLATION.sub("ＴＡＴＡＲＩ", zh)
        if unit.key not in reviewed:
            for japanese, pattern, standard in _COMPILED_TERMS:
                if japanese in unit.source:
                    zh = pattern.sub(standard, zh)
        if zh != row["zh"]:
            row["zh"] = zh
            terminology_updates += 1
    return len(reviewed), terminology_updates
