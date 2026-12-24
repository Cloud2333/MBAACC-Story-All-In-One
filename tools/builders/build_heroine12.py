"""Build isolated MBAACC_CN/extra/heroine12 asset package from scraped site, zh scripts & localized gfx."""

import argparse
import hashlib
import json
import re
import shutil
import sys
from collections import Counter
from io import BytesIO
from itertools import accumulate, pairwise
from pathlib import Path
from PIL import Image
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
sys.dont_write_bytecode = True
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import digest

BUILD = ROOT / ".build" / "tmfools2013"
SITE = BUILD / "site"
EXTRACT = BUILD / "extract"
ZH = BUILD / "zh"
LOC_GFX = BUILD / "localized_gfx"
CAL_SND = BUILD / "calibrated_sound"
DEFAULT_OUT = ROOT / "extra" / "heroine12"

CHAPTER_HASHES = [
    (1,  "97d94c94e49e864d7bc0ee5a757a54c6"),
    (2,  "360e9b6dec33dcf6a1346cf09a276423"),
    (3,  "14f0d205f5c5de9258e218841ea06b1b"),
    (4,  "9537e91ac541975f5f3617870cb899da"),
    (5,  "6ee4002a94c71e9b358caee91cf66f90"),
    (6,  "4e67bec2ca1e1f48943ea4f63a60c06b"),
    (7,  "d22524a232cb7f1170a67b15885a2d3b"),
    (8,  "5003e2e8b093e8ee5273b12ebecebe21"),
    (9,  "10c56caaa9050a725a90df4b06a05f2f"),
    (10, "c7c9df5329b111f49d2f996cc9849575"),
    (11, "fd81576e055f92adaf7f77d8e12e90e8"),
    (12, "fa3f634cf9824be32b3a345a6df22fce"),
    (13, "db63b7e51abcf05f33deaad6a6440acd"),
]

HUB_FILES = [
    "top.jpg",
    "bg_body01.jpg",
    "bg_body02.jpg",
    "bg_story.jpg",
    "bg_db63b7e51abcf05f33deaad6a6440acd.jpg",
    "img_logo02.png",
    "img_logo03.png",
    "img_title_character.png",
    "nav_story_off.png",
    "nav_story_on.png",
    "nav_challenge_off.png",
    "nav_challenge_on.png",
    "nav_character_off.png",
    "nav_character_on.png",
    "btn_back_off.png",
    "btn_back_on.png",
    "img_chara01.jpg",
    "img_chara02.jpg",
    "img_chara03.jpg",
    "img_chara04.jpg",
    "img_chara05.jpg",
    "img_chara06.jpg",
] + [f"btn_{h}_on.png" for _, h in CHAPTER_HASHES]


def load_site_chapter(h: str, raw_bytes=None) -> dict:
    b = (SITE / f"{h}.js").read_bytes() if raw_bytes is None else raw_bytes
    raw = b.decode("utf-16") if b.startswith((b"\xff\xfe", b"\xfe\xff")) else b.decode("utf-8-sig")
    m = re.search(r"_callBackInit\((.*)\)\s*;?\s*$", raw, re.S)
    if not m:
        raise ValueError(f"Failed to parse {h}.js")
    return json.loads(m.group(1))


# Left edge of a translated phrase following a scripted gesture. Repeated
# gestures can outnumber Chinese syllables, so the same cut may occur twice.
BEAT_STARTS = {
    "ch01_0022": ("不", "，我"), "ch01_0165": ("很弱",),
    "ch02_0038": ("搞错|不对", "这回|这次"), "ch02_0295": ("要不要",),
    "ch02_0408": ("明明",), "ch02_0428": ("本该",),
    "ch03_0057": ("蘑菇",), "ch03_0082": ("先看看",),
    "ch03_0122": ("　也", "　太", "　惨", "　了", "　吧"),
    "ch03_0256": ("　们", "　是", "　逃", "　不", "　掉", "　的"),
    "ch04_0053": ("明明才",), "ch04_0098": ("反正",), "ch04_0146": ("越说",),
    "ch04_0355": ("·获", "·全", "·胜", "啦", "！"),
    "ch05_0099": ("嗯？|啊？",), "ch05_0113": ("我",), "ch05_0345": ("一款",),
    "ch06_0356": ("还不快",), "ch08_0239": ("你喜欢哪种",), "ch08_0500": ("也行",),
    "ch09_0145": ("呜|唔唔",), "ch09_0268": ("嗯|对，就",), "ch12_0147": ("父",),
    "ch12_0264": ("就休想",), "ch12_0294": ("·|{究|{终", "究|是|{都", "是|我|{是", "远野家"),
    "ch12_0323": ("掌管|管！",), "ch12_0331": ("兄长大人|我哥哥",), "ch13_0058": ("重点|现在要紧",),
}


def reveal_offsets(unit: dict, translated: str) -> tuple[list[tuple[int, int]], bool]:
    """Keep in-line stage directions at the original beat without renumbering script PCs.

    Each cut is (original index to resume at, UTF-8 byte offset). Ruby groups
    stay indivisible. Prefer the corresponding explicit line break, then a
    matching punctuation boundary within that line. For a change in wording
    without either anchor, distribute the line across the original beats.
    """
    nodes = unit["nodes"]
    trailing = nodes[-1]["kind"] == "r" and not translated.endswith("\n")
    gaps = [i for i in range(1, len(nodes)) if nodes[i]["idx"] != nodes[i - 1]["idx"] + 1]
    if not gaps:
        return [], trailing
    source = ["\n" if n["kind"] == "r" else n["jp"] if n["kind"] == "text" else "" for n in nodes]
    jp = "".join(source)
    zh = translated + ("\n" if trailing else "")
    tokens = re.findall(r"\{[^{}|\n]+\|[^{}\n]*\}|.", zh, re.S)
    breaks = [0] + [i + 1 for i, t in enumerate(tokens) if t == "\n"]
    offsets = list(accumulate(map(len, tokens), initial=0))
    byte_offsets = list(accumulate((len(t.encode("utf-8")) for t in tokens), initial=0))
    source_offsets = list(accumulate(map(len, source), initial=0))
    cuts = []
    previous = 0
    markers = BEAT_STARTS.get(unit["id"], ())
    # Earlier translations used fewer beats. Keep rehearsals of those scripts valid.
    if unit["id"] == "ch03_0122" and "　也" not in zh:
        markers = ("　惨", "　了", "　吧", "！", "！")
    elif unit["id"] == "ch03_0256" and "　们" not in zh:
        markers = ("　逃", "　不", "　掉", "　的", "！", "！")
    elif unit["id"] == "ch04_0355" and "啦" not in zh:
        markers = ("·获", "·全", "·胜", "胜", "！")
    same_lines = jp.count("\n") == zh.count("\n")
    for i in gaps:
        before = jp[:source_offsets[i]]
        row = before.count("\n")
        marker = markers[len(cuts)] if len(cuts) < len(markers) else ""
        if jp.startswith("ワン", len(before)):
            marker = "汪"
        if before.endswith("\n") and same_lines:
            cut = breaks[row]
        else:
            left = before.rsplit("\n", 1)[-1] if same_lines else before
            right = jp[len(before):]
            if same_lines:
                right = right.split("\n", 1)[0]
            start = breaks[row] if same_lines else 0
            end = breaks[row + 1] - 1 if same_lines and row + 1 < len(breaks) else len(tokens)
            pos = start + (end - start) * len(left) / max(1, len(left) + len(right))
            punct = "，、。？！…」』"
            after = left.rstrip()[-1:].translate(str.maketrans("、!?", "，！？"))
            choices = tuple(marker.split("|"))
            candidates = [j for j in range(max(start, previous + 1), end)
                          if zh.startswith(choices, offsets[j], offsets[end])] if marker else []
            if 0 < len(cuts) < len(markers) and markers[len(cuts) - 1] == marker and not candidates:
                candidates = [previous]
            if not candidates and before.endswith("\n") and row < len(breaks):
                candidates = [breaks[row]]
            if not candidates:
                candidates = [j for j in range(max(start + 1, previous + 1), end)
                              if (after and after in punct and tokens[j - 1] == after and tokens[j] not in punct)
                              or (right[:1] in ("（", "　", "・") and tokens[j] == right[0].replace("・", "·"))]
            cut = min(candidates, key=lambda j: abs(j - pos)) if candidates else round(pos)
            if right and end > start and not candidates:
                cut = min(end - 1, max(start + 1, cut))
        previous = max(previous, cut)
        cuts.append((nodes[i]["idx"], byte_offsets[previous]))
    return cuts, trailing


# The VM can measure through an arbitrary gesture macro, but never through
# a macro that changes the message box (including wrappers such as uface).
BUILTINS = set("""
    backlay bgmopt button call ch clickskip cm copylay ct current deffont defstyle delay
    else elsif emb endif endignore endindent endmacro endnowait er eval fadebgm fadeinbgm
    fadeinse fadeoutbgm fadeoutse font glyph history if image jump l label layopt locate lr
    macro move nowait o2_prov_glyph p pausebgm playbgm playse position quake r resetfont
    resetstyle resumebgm return ruby s seopt stopbgm stopmove stopquake stopse stoptrans
    style text trans wait waitclick wb wc wf wl wm wq ws wt xchgbgm
""".split())


def validate_tags(num: int, script: list) -> list[str]:
    macros = {}
    body = None
    for node in script:
        tag = node["name"].lower()
        if tag == "macro":
            body = macros.setdefault(node["vars"]["name"]["val"].lower(), set())
        elif tag == "endmacro":
            body = None
        elif body is not None:
            body.add(tag)
    known = BUILTINS | macros.keys()
    unknown = [(pc, node["name"]) for pc, node in enumerate(script) if node["name"].lower() not in known]
    if unknown:
        raise ValueError(f"Chapter {num} unknown tags (PC, tag): {unknown}")
    breaks = {"p", "cm", "er", "ct", "position", "locate", "current", "call", "jump", "s"}
    callers = {}
    for name, tags in macros.items():
        for tag in tags:
            callers.setdefault(tag, set()).add(name)
    pending = list(breaks)
    while pending:
        for caller in callers.get(pending.pop(), ()):
            if caller not in breaks:
                breaks.add(caller)
                pending.append(caller)
    return sorted(breaks)


X_CASE = "case_シオン_シエル_さつき_リーズ_ヒロインＸ"


def node_vars(node: dict) -> dict:
    vars_ = node.get("vars")
    return vars_ if isinstance(vars_, dict) else {}


def repair_story(num, script, indices, edits, before):
    """Address scenes by translated PC, but queue changes against original JS indices."""
    def node(tag, **args):
        return {"name": tag, "vars": {k: {"val": v} for k, v in args.items()}}

    def expect(pc, tag, **args):
        i = indices[pc]
        src = script[i]
        vs = node_vars(src)
        if src["name"] != tag or any(vs.get(k, {}).get("val") != v
                                     for k, v in args.items()):
            raise ValueError(f"Ch{num} changed at translated PC {pc}: {src}")
        return i

    bandage = "a63d823c709026dcd735a49e29b4c882"
    if num == 2:
        i = expect(107, "image", layer="0", page="fore", storage="b3f54f3161ec85688b11b8a5063bf9ba")
        edits[i] = {"name": "image", "vars": {**script[i]["vars"], "layer": {"val": "5"}}}
        i = expect(315, "image", layer="1", page="back", damaged="1", storage="379f0b5f35b9e7372d13b43c5c2925e0")
        args = dict(script[i]["vars"])
        del args["damaged"]
        args.update(node("image", left="7", top="27", opacity="255")["vars"])
        edits[i] = {"name": "image", "vars": args}
        before[expect(316, "layopt", layer="2")] = [
            node("image", layer="7", page="back", visible="1", left="-10", top="11",
                 opacity="255", storage=bandage), node("eval", o2_exp="tf.damaged1=1")]
    elif num == 6:
        # Sion continues describing the room until the sidelong glance.
        expect(53, "chgface", storage="7baf12ce5282ee86a95c030739d294dc")
        expect(117, "cutout", layer="6")
        edits[expect(49, "backlay")] = None
        edits[expect(50, "layopt", layer="0", page="back", visible="0")] = None
        edits[expect(122, "cutout", layer="6")] = None
    elif num == 8:
        expect(412, "image", layer="4", storage="b02b9c2170cd176c1f96551dff5a03da")
        expect(418, "face", storage="fab9fb217bdb1ebf8f3650f5d0a60205")
        before[expect(416, "baloon")] = [node("layopt", layer="0", page="fore", visible="0")]
    elif num == 9:
        expect(234, "face", damaged="1", storage="50abd4f9161160ce51df827cec5407de")
        expect(235, "chance")
        before[expect(236, "text")] = [node("move", layer="6", page="fore", time="100", accel="-2",
            path="(-10,381,255)(-10,396,255)(-10,376,255)(-10,386,255)(-10,381,255)")]
    elif num == 11:
        expect(137, "uface", damaged="1", storage="7019d9487f7269328a2c52cbfe1b84e6")
        expect(141, "udokkun")
        # Match the 176px face's world pivot (95,115) on the 800x600 canvas.
        before[expect(142, "face")] = [node("move", layer="7", page="fore", time="100", accel="-2",
            afx="295", afy="196", o2_path="(-10,11,255,100)(-10,11,255,110)(-10,11,255,105)(-10,11,255,100)")]
        label = "__185165e7c2e5a7a2187f00e2b674db66__notice"
        edits[expect(315, "label", name=label + "[r]")] = node("label", name=label)

    macro = None
    for i, src in enumerate(script):
        tag = src["name"]
        orig_v = node_vars(src)
        v = dict(orig_v)
        if tag == "macro":
            macro = v["name"]["val"]
        elif tag == "endmacro":
            macro = None
        elif macro == "msgwin" and tag == "o2_prov_glyph":
            v["page"] = {"val": "hf_linebreak"}
        elif tag == "o2_prov_glyph" and v.get("line", {}).get("val") == "bt_linebreak":
            v["page"] = {"val": "bt_linebreak"}
        elif (macro, tag) in (("uface", "face"), ("uchgface", "chgface")):
            v["top"] = {"type": "var", "val": "top", "default": "27"}
        elif macro == "face" and tag in ("image", "layopt", "eval"):
            for key in ("o2_cond", "o2_exp", "layer"):
                if key in v:
                    expr = v[key]["val"].replace("'damaged'+mp.layer", "'damaged'+(mp.layer==1?1:0)")
                    expr = expr.replace("(void 0==mp.layer?6:7)", "(mp.layer==1?7:6)")
                    if key == "o2_exp":
                        expr = expr.replace("=mp.damaged", "=mp.damaged?1:0")
                    v[key] = {**v[key], "val": expr}
        elif macro == "bg" and tag in ("trans", "wt"):
            v["canskip"] = {"type": "var", "val": "canskip", "default": "1"}
        elif macro == "nextnotice" and tag == "wait" and v["time"]["val"] == "(20000-mp.wait)":
            v["time"] = {"type": "entity", "val": "(void 0!=mp.endwait?Number(mp.endwait):20000-mp.wait)"}
        elif macro == "zooming" and tag == "eval":
            v["o2_exp"] = {"val": v["o2_exp"]["val"] + "tf.zmax=void 0!=mp.zmid?Number(mp.zmid):tf.zmax;"}
        elif macro and tag == "stopmove" and "layer" in v:
            v["page"] = {"type": "var", "val": "page", "default": "fore"}
        if v != orig_v:
            edits[i] = {"name": tag, "vars": v}


def chapter_repairs(num: int, script: list, indices=None) -> tuple[dict, dict]:
    """Index repairs by original JS node so that translated cuts see all insertions."""
    edits, before = {}, {}
    if num in (2, 5, 6, 8, 9, 11):
        repair_story(num, script, indices if indices is not None else range(len(script)), edits, before)
    if num == 3:
        if [n["name"] for n in script[48:50]] != ["black", "fadeinbgm"]:
            raise ValueError("Ch03 title insertion point changed")
        before[49] = [{"name": "titlein", "vars": {}}]
    if num == 4:
        # Ch04 transitions titlein -> black -> appearheroine with no visible dialogue;
        # skip appearheroine's leading [p] so Shiki's CG plays without a black hang.
        if ([n["name"] for n in script[122:124]] != ["black", "appearheroine"]
                or script[3056]["name"] != "macro"
                or script[3056]["vars"]["name"]["val"] != "appearheroine"
                or script[3057]["name"] != "p"):
            raise ValueError("Ch04 appearheroine repair boundary changed")
        edits[123] = {"name": "appearheroine", "vars": {**node_vars(script[123]), "nopg": {"val": "1"}}}
        edits[3057] = {"name": "p", "vars": {"o2_cond": {"val": "!mp.nopg"}}}
    if num == 7:
        # Ch07 slides layer 1 + message1 off-screen before face; skip the blind off-screen [p].
        if [n["name"] for n in script[410:412]] != ["wm", "face"]:
            raise ValueError("Ch07 off-screen wait repair boundary changed")
        edits[411] = {"name": "face", "vars": {**node_vars(script[411]), "nopg": {"val": "1"}}}
    if num == 9:
        # Ch09 has explicit [p] immediately before [uface], causing a redundant double click.
        if [n["name"] for n in script[196:198]] != ["p", "uface"]:
            raise ValueError("Ch09 double-wait repair boundary changed")
        edits[197] = {"name": "uface", "vars": {**node_vars(script[197]), "nopg": {"val": "1"}}}
    if num == 10:
        # Ch10 calls [pop] (layer 0, hidden) right after [uface] (layer 1); use [upop].
        if [n["name"] for n in script[13:15]] != ["uface", "pop"]:
            raise ValueError("Ch10 upop repair boundary changed")
        edits[14] = {"name": "upop", "vars": {}}
    if num == 1:
        all_labels = {i: n["vars"]["name"]["val"] for i, n in enumerate(script) if n["name"] == "label"}
        following_label = dict(pairwise(all_labels))
        labels = [i for i, name in all_labels.items() if name.endswith("__" + X_CASE)]
        if len(labels) != 2:
            raise ValueError(f"Ch01 expected two X cases, found {labels}")
        first, second = labels
        label = script[second]["vars"]["name"]["val"]
        edits[second] = {"name": "label", "vars": {"name": {"val": label + "_return"}}}
        # Both cases must return to battle_event after victory, before the next case.
        ret, following = following_label[first] - 1, following_label[second]
        if script[ret]["name"] != "return" or script[following - 1]["name"] != "戦闘勝利":
            raise ValueError("Ch01 X victory boundary changed")
        before[following] = [script[ret]]
        for i, node in enumerate(script):
            if node["name"] != "eval":
                continue
            expr = node["vars"]["o2_exp"]["val"]
            if expr == "tf.select_list = '';":
                # The only other reset is battle_restart (including retry/replay).
                left = int(script[i - 1]["name"] == "ヒロインＸ_退場")
                expr = f"tf.h12_x_left = {left}; " + expr
            elif expr == "tf.case='*case_'+tf.select_list;":
                expr += f" if (tf.h12_x_left == 1 && tf.case == '*{X_CASE}') tf.case += '_return';"
            else:
                continue
            edits[i] = {"name": "eval", "vars": {**node["vars"], "o2_exp": {"val": expr}}}
        if len(edits) != 4:
            raise ValueError("Ch01 X route initialization or dispatch changed")
        # Satsuki calls to Sion here. Without a target the throw has no sprite.
        case = "__case_リーズ_シオン_さつき"
        starts = [i for i, name in all_labels.items() if name.endswith(case)]
        if len(starts) != 1:
            raise ValueError(f"Ch01 expected one Sion throw case, found {starts}")
        start, = starts
        throws = [i for i in range(start + 1, following_label[start])
                  if script[i]["name"] == "さつき_死体投げ"]
        if len(throws) != 1:
            raise ValueError(f"Ch01 expected one Sion throw, found {throws}")
        throw, = throws
        throw_vars = script[throw].get("vars")
        if throw_vars in ({}, []):
            edits[throw] = {"name": "さつき_死体投げ", "vars": {"死体": {"val": "シオン"}}}
        elif not (isinstance(throw_vars, dict) and (throw_vars.get("死体") or {}).get("val") == "シオン"):
            raise ValueError(f"Ch01 unexpected Sion throw vars at idx {throw}: {throw_vars!r}")
    return edits, before


KANA_RE = re.compile(r"[\u3040-\u309f\u30a0-\u30ff]")
RUBY_RE = re.compile(r"\{[^{}|\r\n]+\|[^{}\r\n]*\}")


def validate_zh_text(label: str, text: str) -> None:
    if not isinstance(text, str) or not text.strip():
        raise ValueError(f"Empty translation at {label}")
    if KANA_RE.search(text):
        raise ValueError(f"Japanese kana leakage at {label}: {text!r}")
    stripped = RUBY_RE.sub("", text)
    if "{" in stripped or "}" in stripped:
        raise ValueError(f"Malformed ruby syntax at {label}: {text!r}")


def inject_chapter_zh(num: int, data: dict, zh_map: dict, units: list) -> dict:
    """Replace original JP text/ruby/r sequences for each extracted unit with localized Chinese text."""
    script = data["script"]
    # Track exact node indices owned by each unit
    replaced_nodes = set()
    unit_by_first = {}
    for u in units:
        uid = u["id"]
        if uid not in zh_map:
            raise ValueError(f"Missing translation for {uid}")
        zh_text = zh_map[uid]
        node_indices = [nd["idx"] for nd in u["nodes"]]
        if not node_indices:
            raise ValueError(f"Empty source unit {uid}")
        validate_zh_text(f"ch{num:02d}/{uid}", zh_text)
        first = node_indices[0]
        if any(idx < 0 or idx >= len(script) for idx in node_indices):
            raise ValueError(f"Invalid translation unit {uid}")
        if any(a >= b for a, b in pairwise(node_indices)) or not replaced_nodes.isdisjoint(node_indices):
            raise ValueError(f"Overlapping translation unit {uid}")
        for nd in u["nodes"]:
            node = script[nd["idx"]]
            kind = node["name"].lower()
            if kind not in ("text", "r", "ruby") or kind != nd["kind"]:
                raise ValueError(f"Unexpected {kind} at {uid}/{nd['idx']}")
            if kind != "r" and node["vars"]["text"]["val"] != nd["jp"]:
                raise ValueError(f"Stale source at {uid}/{nd['idx']}")
            if nd["idx"] != first and "o2_cond" in node["vars"]:
                raise ValueError(f"Cannot merge conditional text at {uid}/{nd['idx']}")
        unit_by_first[first] = (zh_text, *reveal_offsets(u, zh_text))
        replaced_nodes.update(node_indices)

    missing, indices = [], []
    for i, node in enumerate(script):
        if i not in replaced_nodes:
            if node["name"].lower() in ("text", "ruby"):
                missing.append(i)
        elif i not in unit_by_first:
            continue
        indices.append(i)
    if missing:
        raise ValueError(f"Chapter {num} untranslated text/ruby nodes: {missing}")
    edits, before = chapter_repairs(num, script, indices)
    new_script = []
    text_cues = []
    pc = []
    for i, node in enumerate(script):
        if i in before:
            new_script.extend(before[i])
        node = edits.get(i, node)
        pc.append(len(new_script))
        if node is None:
            continue
        if i in unit_by_first:
            zh_text, cuts, trailing = unit_by_first[i]
            if cuts or trailing:
                text_cues.append({"pc": len(new_script), "cuts": cuts, "append_r": trailing})
            orig_vars = node_vars(node)
            new_vars = {"text": {"val": zh_text, "type": "normal"}}
            if "o2_cond" in orig_vars:
                new_vars["o2_cond"] = orig_vars["o2_cond"]
            new_script.append({"name": "text", "vars": new_vars})
        elif i in replaced_nodes:
            # Absorbed into first node of this dialogue unit
            continue
        else:
            vs = node_vars(node)
            name = node["name"]
            # The web exporter left these battle calls as unknown tag names. Keep
            # indices, guards and the original skill implementations intact.
            if num == 2 and name == "chface":
                # Ciel (layer 3) moved to (353, 212) inside the smoke cloud at
                # idx 387; keep her in place so chgface's default (7, 397) does
                # not cover Sion / Satsuki / Riesbyfe on layer 0.
                name = "chgface"
                vs = {**vs, "left": {"val": "353"}, "top": {"val": "212"}}
            elif num == 6 and name == "dokku":
                name = "dokkun"
            elif num == 1 and name == "綾香_ウィッチクラフト　damage=500" and not vs:
                name, vs = "綾香_ウィッチクラフト", {"damage": {"val": "500"}}
            elif num == 12 and name == "effect_フラッシュ" and not vs:
                name = "effect_フラッシュ白"  # the only flash macro in the effect library
            elif name == "battle_game_win" and vs == {"o2_cond": {"val": "tf.finish == false && tf.enemy.hp <= 0"}}:
                name = "戦闘勝利"  # battle_game_win is a label, not a tag
            new_script.append({"name": name, "vars": vs})

    for cue in text_cues:
        cue["cuts"] = [[pc[idx], offset] for idx, offset in cue["cuts"]]
    return {
        "chapter_id": num,
        "speech_breaks": validate_tags(num, new_script),
        "text_cues": text_cues,
        "mkf": data.get("mkf", {}),
        "imagelist": data.get("imagelist", {}),
        "soundlist": data.get("soundlist", {}),
        "script": new_script,
    }


def require_localized_images() -> list[dict]:
    # Generated independently by build_localized_gfx.py, including the hashed
    # chapter art. A missing or reverted translation must never silently pass.
    rows = json.loads((BUILD / "localized_preview" / "manifest.json").read_bytes())
    paths = {row["path"] for row in rows}
    if len(paths) != len(rows) or len(paths) < 138:
        raise ValueError("Incomplete localized graphics manifest")
    for row in sorted(rows, key=lambda r: r["path"]):
        rel = row["path"]
        expected = row.get("sha256", "").lower()
        if len(expected) != 64:
            raise ValueError(f"Missing sha256 in localized manifest for {rel}")
        path = LOC_GFX / rel
        if not path.is_file() or not path.stat().st_size:
            raise FileNotFoundError(f"Missing required localized image: {path}")
        actual = digest(path)
        if actual != expected:
            raise ValueError(f"Localized image hash mismatch for {rel}: expected {expected}, got {actual}")
        with Image.open(path) as image:
            image.verify()
    return rows


def copy_asset(rel_src: str, dst: Path, prefer_localized: bool = True) -> bool:
    """Copy asset from localized_gfx/ if available, else original site/. Returns True if localized was used."""
    loc = LOC_GFX / rel_src
    orig = SITE / rel_src
    used_loc = prefer_localized and loc.is_file() and loc.stat().st_size > 0
    src = loc if used_loc else orig
    dst.parent.mkdir(parents=True, exist_ok=True)
    shutil.copy2(src, dst)
    return used_loc


def _runtime_assets(root: Path):
    """Enumerate only assets reachable from the localized chapters and hub."""
    manifest = json.loads((root / "manifest.json").read_bytes())
    if [(row["id"], row["hash"]) for row in manifest["palaces"]] != CHAPTER_HASHES:
        raise ValueError("Heroine12 palace order or hash mismatch")
    yield root / "manifest.json", manifest
    for name in HUB_FILES:
        yield root / "hub" / name, None
    images, sounds = set(), set()
    for num, _ in CHAPTER_HASHES:
        path = root / "chapters" / f"{num:02d}.json"
        chapter = json.loads(path.read_bytes())
        if chapter["chapter_id"] != num or not chapter["script"]:
            raise ValueError(f"Invalid chapter {num}")
        yield path, chapter
        images.update(Path(v).name for v in chapter["imagelist"].values())
        sounds.update(Path(v).name + ".ogg" for v in chapter["soundlist"].values())
    counts = manifest["counts"]
    if (counts["chapters"], counts["hub_files"], counts["chapter_images"], counts["sounds"]) != (
            len(CHAPTER_HASHES), len(HUB_FILES), len(images), len(sounds)):
        raise ValueError("Heroine12 asset count mismatch")
    for name in sorted(images):
        if Path(name).suffix.lower() not in {".jpg", ".jpeg", ".png", ".gif"}:
            raise ValueError(f"Invalid chapter image {name}")
        yield root / "image" / name, None
    for name in sorted(sounds):
        yield root / "sound" / name, None


def runtime_files(root: Path):
    for path, _ in _runtime_assets(root):
        yield path


def verify_asset(path, payload, errors):
    if path.suffix == ".ogg":
        with path.open("rb") as stream:
            if path.stat().st_size < 100 or stream.read(4) != b"OggS":
                errors.append(f"Missing/invalid Ogg: {path}")
    elif path.suffix == ".json":
        if path.name == "manifest.json":
            for key in ("story", "palaces", "yokoku"):
                blob = json.dumps(payload.get(key, ""), ensure_ascii=False)
                if KANA_RE.search(blob):
                    errors.append(f"Japanese kana leakage in manifest.{key}")
        elif path.parent.name == "chapters":
            for pc, node in enumerate(payload["script"]):
                if node["name"].lower() == "text":
                    validate_zh_text(f"{path.name}:pc{pc}", node["vars"]["text"]["val"])
    else:
        with Image.open(path) as image:
            image.load()


def verify_package(out_dir: Path) -> int:
    errors = []
    count = 0
    try:
        for path, payload in _runtime_assets(out_dir):
            count += 1
            try:
                verify_asset(path, payload, errors)
            except (OSError, ValueError) as e:
                errors.append(f"Invalid asset {path}: {e}")
    except (ValueError, OSError) as e:
        print(f"ERROR: {e}")
        return 1

    loc_manifest = BUILD / "localized_preview" / "manifest.json"
    if loc_manifest.is_file():
        try:
            rows = json.loads(loc_manifest.read_bytes())
            if len(rows) < 138:
                errors.append(f"Incomplete localized manifest: {len(rows)}")
            for row in rows:
                rel = row["path"]
                expected = row.get("sha256", "").lower()
                dst = (out_dir / "hub" / Path(rel).name) if rel.startswith("img/") else (out_dir / rel)
                if not dst.is_file():
                    errors.append(f"Missing localized package image: {dst}")
                elif digest(dst) != expected:
                    errors.append(f"Localized package image hash mismatch: {rel}")
        except (OSError, ValueError) as e:
            errors.append(f"Localized manifest verification failed: {e}")

    print(f"Verify {out_dir}: {len(CHAPTER_HASHES)} chapters, {count} files -> {len(errors)} errors")
    for e in errors[:30]:
        print("  ERROR:", e)
    return 1 if errors else 0


def build_package(out_dir: Path, allow_jp_fallback: bool = False) -> int:
    # A failed rebuild must leave a working install and unrelated files intact.
    out_dir = out_dir.resolve()
    out_dir.parent.mkdir(parents=True, exist_ok=True)
    with TemporaryDirectory(prefix="heroine12-", dir=out_dir.parent) as work:
        staged = Path(work) / "package"
        rc = _build_package(staged, allow_jp_fallback)
        if rc:
            return rc
        if not out_dir.exists():
            staged.replace(out_dir)
        else:
            for src in sorted(staged.rglob("*")):
                if src.is_file():
                    dst = out_dir / src.relative_to(staged)
                    dst.parent.mkdir(parents=True, exist_ok=True)
                    src.replace(dst)
    return 0


def _build_package(out_dir: Path, allow_jp_fallback: bool) -> int:
    import soundfile as sf
    from audio_loudness import MBAACC_BGM_STEREO_LUFS, MBAACC_SE_STEREO_LUFS, calibrate_to_vorbis

    ui_path = ZH / "ui_and_hub.json"
    if not ui_path.is_file():
        print(f"ERROR: missing {ui_path}")
        return 1
    ui = json.loads(ui_path.read_text(encoding="utf-8"))
    require_localized_images()

    (out_dir / "chapters").mkdir(parents=True)

    # 1. Copy hub files (preferring localized_gfx/img/*)
    loc_hub_count = 0
    for fn in HUB_FILES:
        if copy_asset(f"img/{fn}", out_dir / "hub" / fn, prefer_localized=True):
            loc_hub_count += 1

    # 2. Build all 13 chapters & collect all referenced images and sounds
    all_imgs = set()
    all_snds = set()
    yokoku_hashes = {hashlib.md5(f"YOKOKU{i:02d}".encode()).hexdigest() for i in range(1, 13)}
    bgm_hashes = set(yokoku_hashes)
    zh_chapters = 0
    for num, h in CHAPTER_HASHES:
        data = load_site_chapter(h)
        units = json.loads((EXTRACT / f"ch{num:02d}.json").read_text(encoding="utf-8"))
        zh_file = ZH / f"ch{num:02d}.json"
        if zh_file.is_file():
            zh_map = json.loads(zh_file.read_text(encoding="utf-8"))
            zh_chapters += 1
        elif allow_jp_fallback:
            zh_map = {u["id"]: u["jp_full"] for u in units}
        else:
            raise FileNotFoundError(f"Missing Chinese translation file: {zh_file}")

        compiled = inject_chapter_zh(num, data, zh_map, units)
        dst = out_dir / "chapters" / f"{num:02d}.json"
        dst.write_text(json.dumps(compiled, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")

        for v in compiled["imagelist"].values():
            all_imgs.add(Path(v.lstrip("./")).name)
        for v in compiled["soundlist"].values():
            all_snds.add(Path(v.lstrip("./")).name)
        for node in compiled["script"]:
            tag = node["name"]
            if tag in ("playbgm", "fadeinbgm", "xchgbgm", "appearheroine"):
                field = "bgm" if tag == "appearheroine" else "storage"
                bgm_hashes.add(str((node["vars"].get(field) or {}).get("val", "")))

    # 3. Copy all chapter images (preferring localized_gfx/image/*)
    loc_img_count = 0
    for leaf in sorted(all_imgs):
        if copy_asset(f"image/{leaf}", out_dir / "image" / leaf, prefer_localized=True):
            loc_img_count += 1

    # 4. Calibrate and copy all 69 Ogg Vorbis audio files to MBAACC BGM / SE loudness.
    # Classify from chapter scripts: BGM (playbgm/fadeinbgm/xchgbgm/appearheroine.bgm) +
    # YOKOKU01..12 (mixed voice+BGM on BGM channel) -> MBAACC BGM loudness (-12.67 LUFS stereo-out);
    # SE (playse/fadeinse/appearheroine.se0) -> MBAACC SE loudness (-9.97 LUFS stereo-out).
    CAL_SND.mkdir(parents=True, exist_ok=True)
    cal_receipt_path = CAL_SND / "loudness_receipt.json"
    cal_receipt = json.loads(cal_receipt_path.read_text(encoding="utf-8")) if cal_receipt_path.is_file() else {}
    new_receipt = {}
    sound_dir = out_dir / "sound"
    sound_dir.mkdir(parents=True, exist_ok=True)
    for stem in sorted(all_snds):
        src = SITE / "sound" / f"{stem}.ogg"
        role = "yokoku" if stem in yokoku_hashes else ("bgm" if stem in bgm_hashes else "se")
        target_lufs = MBAACC_BGM_STEREO_LUFS if role in ("bgm", "yokoku") else MBAACC_SE_STEREO_LUFS
        src_sha = digest(src)
        cached = CAL_SND / f"{stem}.ogg"
        prev = cal_receipt.get(stem, {})
        if (
            prev.get("calibration_version") == 2
            and prev.get("source_sha256") == src_sha
            and prev.get("role") == role
            and prev.get("target_lufs") == target_lufs
            and cached.is_file()
            and digest(cached) == prev.get("sha256")
        ):
            new_receipt[stem] = prev
        else:
            samples, rate = sf.read(src, dtype="float32", always_2d=True)
            tmp = cached.with_suffix(".tmp")
            orig_lufs, actual_lufs, actual_peak = calibrate_to_vorbis(
                samples, rate, target_lufs, tmp, peak_limit=0.85, max_decoded_peak=0.98
            )
            tmp.replace(cached)
            new_receipt[stem] = {
                "calibration_version": 2,
                "source_sha256": src_sha,
                "sha256": digest(cached),
                "role": role,
                "target_lufs": target_lufs,
                "orig_lufs": round(orig_lufs, 2),
                "actual_lufs": round(actual_lufs, 2),
                "peak": round(actual_peak, 4),
            }
        shutil.copy2(cached, sound_dir / cached.name)
    if new_receipt != cal_receipt:
        cal_receipt_path.write_text(json.dumps(new_receipt, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")

    # 5. Write manifest.json
    manifest = {
        "version": 1,
        "title": ui["title"],
        "subtitle": ui["subtitle"],
        "top_prologue": ui.get("top_prologue", []),
        "palaces": ui["palaces"],
        "story_paragraphs": ui["story_paragraphs"],
        "emb_display_names": ui["emb_display_names"],
        "yokoku_subtitles": ui["yokoku_subtitles"],
        "counts": {
            "chapters": 13,
            "localized_chapters": zh_chapters,
            "hub_files": len(HUB_FILES),
            "localized_hub_files": loc_hub_count,
            "chapter_images": len(all_imgs),
            "localized_chapter_images": loc_img_count,
            "sounds": len(all_snds),
        },
    }
    (out_dir / "manifest.json").write_text(json.dumps(manifest, ensure_ascii=False, indent=2), encoding="utf-8")
    print(f"Built {out_dir}: {zh_chapters}/13 zh chapters, {loc_hub_count}/{len(HUB_FILES)} localized hub imgs, {loc_img_count}/{len(all_imgs)} localized chapter imgs, {len(all_snds)} sounds.")
    return verify_package(out_dir)



V2_ROOT = ROOT / ".build/work/heroine12_v2"
CONTENT = ROOT / "source/content"
LANGS = ("jpn", "eng", "zh")


def require(ok, what):
    if not ok:
        raise ValueError(str(what))


def compact(data):
    return json.dumps(data, ensure_ascii=False, separators=(",", ":")).encode()


def compile_locale(lang, num, reference, catalog, beats):
    from import_heroine12_trilang import ZH_CHAPTER_OVERRIDES, check_english_beats
    source = json.loads(reference)
    cues = {c["pc"]: c for c in source["text_cues"]}
    pcs = {str(i) for i, op in enumerate(source["script"]) if op["name"] == "text"}
    require(pcs == catalog.keys(), (lang, num, "text PCs"))
    for k, row in catalog.items():
        pc = int(k)
        cue = cues.get(pc, {"cuts": [], "append_r": False})
        text = row["text"]
        signature = (row["id"], row["append_r"], [p for p, _ in row["cuts"]])
        where = (lang, num, pc)
        if lang == "eng":
            check_english_beats(row, where)
        if row["id"] not in beats:
            beats[row["id"]] = {
                "chapter": num, "pc": pc, "append_r": row["append_r"],
                "beat_pc": [pc, *signature[2]], "reveal_offsets": {}
            }
        schedule = beats[row["id"]]
        require((schedule["chapter"], schedule["pc"]) == (num, pc), where)
        require(lang not in schedule["reveal_offsets"], where)
        schedule["reveal_offsets"][lang] = [0, *(offset for _, offset in row["cuts"])]
        require(signature[1:] == (cue["append_r"], [p for p, _ in cue["cuts"]]), where)
        require(bool(text.strip()), where)
        last = 0
        raw = text.encode()
        for resume, end in row["cuts"]:
            require(last <= end <= len(raw) and pc < resume < len(source["script"]), where)
            prefix = raw[:end].decode()
            require(prefix.count("{") == prefix.count("}"), where)
            last = end
        cue["cuts"] = row["cuts"]
        source["script"][pc]["vars"]["text"]["val"] = text
    data = compact(source)
    if lang == "zh":
        # Derive the expected bytes independently of the editable catalog.
        expected = json.loads(reference)
        require(compact(expected) == reference, f"ZH chapter {num} noncanonical v1 bytes")
        for (chapter, pc), (expected_v1_zh, reviewed_v2_zh) in ZH_CHAPTER_OVERRIDES.items():
            if chapter != num:
                continue
            op = expected["script"][pc]
            require(op["name"] == "text", (lang, num, pc, "expected v1 text"))
            old = op["vars"]["text"]["val"]
            require(old == expected_v1_zh, (lang, num, pc, "v1 ZH drift"))
            op["vars"]["text"]["val"] = reviewed_v2_zh
        require(compact(expected) == data, f"ZH chapter {num} differs from reviewed script")
    return data


ZH_CREDIT_NOKITSU = frozenset({
    "image/1730d503e06a25c252ca8928f7f7ad38.jpg",
    "image/2680bdb31daaaa81bc40ebec530b3461.jpg",
    "image/2cbe2dd6c9119fe600a750a164e245ce.jpg",
    "image/52e5287ac24a03957ad807e6effec3b7.jpg",
    "image/7f2afb6454b068eb06b6f9ee803165b5.jpg",
    "image/85e612c6e35f169900acb757b01096f9.jpg",
    "image/8682f0c321d5c0148d494e7ad355a609.jpg",
    "image/adb555683957535c344544fe8e391c44.jpg",
    "image/ae484e31db84d0c33ca46b8e257a5ce1.jpg",
    "image/c5243d2245ee9c8e57f8e8b04766119c.jpg",
    "image/c9e25c164e0db749b55a0afedde5844b.jpg",
    "image/cdf21d3d360dd9532274417dd011f382.jpg",
    "image/f55ee0d02e0db377b3e3e44a90dbf9a5.jpg",
})


def patch_zh_credit_nokitsu(rel, data):
    """Correct the frozen v1 ZH credit typo 'Nosatsu' -> 'Nokitsu' without mutating extra/."""
    if rel not in ZH_CREDIT_NOKITSU:
        return data
    from PIL import ImageDraw, ImageFilter, ImageFont
    import heroine12_en_art_scenes as sc
    idx = next(i for i, r in enumerate(sc.ROWS) if r["path"] == rel)
    bg, _ = sc.credit_background(idx)
    is_pink = rel == "image/7f2afb6454b068eb06b6f9ee803165b5.jpg"
    with Image.open(BytesIO(data)) as src:
        out = src.convert("RGBA")
    mask = Image.new("L", out.size, 0)
    ImageDraw.Draw(mask).rectangle((29, 526, 114, 549), fill=255)
    mask = mask.filter(ImageFilter.GaussianBlur(1.2))
    out = Image.composite(bg.convert("RGBA"), out, mask)
    font = ImageFont.truetype(
        r"C:\Windows\Fonts\msyh.ttc" if is_pink else r"C:\Windows\Fonts\msyhbd.ttc", 21
    )
    ox, oy = (32, 520) if is_pink else (31, 520)
    glow = Image.new("RGBA", out.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(glow)
    glow_color = (242, 68, 96, 235) if is_pink else (68, 122, 232, 225)
    for dx in range(-2, 3):
        for dy in range(-2, 3):
            if dx * dx + dy * dy <= 5:
                gd.text((ox + dx, oy + dy), "Nokitsu", fill=glow_color, font=font)
    glow = glow.filter(ImageFilter.GaussianBlur(1.8 if is_pink else 2.0))
    out = Image.alpha_composite(out, glow)
    fg = Image.new("RGBA", out.size, (0, 0, 0, 0))
    td = ImageDraw.Draw(fg)
    if is_pink:
        td.text((ox, oy), "Nokitsu", fill=(255, 255, 255, 255), font=font,
                stroke_width=1, stroke_fill=(228, 76, 102, 220))
    else:
        td.text((ox, oy), "Nokitsu", fill=(255, 255, 255, 255), font=font)
    out = Image.alpha_composite(out, fg).convert("RGB")
    buf = BytesIO()
    out.save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


ZH_EPISODE_TITLE_PATCHES = {
    "image/f532334cf955b5e4bdab0ed692f33af3.jpg": (
        109, "第 1 话", "既是原点，又是最新！", "你真能等到大显身手的那一天吗！？",
    ),
    "image/9eab79c9e2977fa051814e4f60aaa0f0.jpg": (
        65, "第 4 话", "真正的黄金女主角！", "剑技无双，暴击的恐怖！",
    ),
    "image/139be52e548518d449d21c157875940a.jpg": (
        9, "第 6 话", "空白的七年！", "危险的XXX，重启遥遥无期！",
    ),
}


def patch_zh_episode_title(rel, data):
    """Align frozen v1 ZH episode 1/4/6 title plates with reviewed hub copy without mutating extra/."""
    spec = ZH_EPISODE_TITLE_PATCHES.get(rel)
    if spec is None:
        return data
    from PIL import ImageDraw, ImageFilter, ImageFont
    import heroine12_en_art_ui as ui
    idx, title_str, line1, line2 = spec
    im = ui.stone_card(idx).convert("RGBA")
    font_path = r"C:\Windows\Fonts\NotoSerifSC-VF.ttf"

    def draw_centered(text, cy, px, weight=700, stroke_w=1):
        f = ImageFont.truetype(font_path, px)
        try:
            f.set_variation_by_axes([weight])
        except Exception:
            pass
        l, t, r, b = f.getbbox(text)
        x = (800 - (r - l)) // 2 - l
        y = cy - (b - t) // 2 - t
        glow = Image.new("RGBA", im.size, (0, 0, 0, 0))
        gd = ImageDraw.Draw(glow)
        for dx, dy in ((-2, -2), (0, -2), (2, -2), (-2, 0), (2, 0), (-2, 2), (0, 2), (2, 2), (0, 3)):
            gd.text((x + dx, y + dy), text, font=f, fill=(10, 8, 8, 235))
        glow = glow.filter(ImageFilter.GaussianBlur(2.8))
        im.alpha_composite(glow)
        fg = Image.new("RGBA", im.size, (0, 0, 0, 0))
        ImageDraw.Draw(fg).text(
            (x, y), text, font=f, fill=(255, 255, 255, 255),
            stroke_width=stroke_w, stroke_fill=(24, 20, 18, 255),
        )
        im.alpha_composite(fg)

    draw_centered(title_str, 220, 66, 800, 1)
    draw_centered(line1, 302, 36, 700, 1)
    draw_centered(line2, 356, 36, 700, 1)
    buf = BytesIO()
    im.convert("RGB").save(buf, format="JPEG", quality=95, subsampling=0)
    return buf.getvalue()


def build_v2(out, verify):
    from build_heroine12_en_gfx import build_gfx
    from import_heroine12_trilang import extract
    out = out.resolve()
    require(out.is_relative_to((ROOT / ".build/work").resolve()), "Use a .build/work staging directory")
    cache = out / "eng_gfx_cache"
    files, inputs, beats = {}, {}, {}
    def read(path):
        data = path.read_bytes()
        inputs[path.relative_to(ROOT).as_posix()] = hashlib.sha256(data).hexdigest()
        return data

    def emit(layer, rel, data):
        name = f"{layer}/heroine12/{rel}"
        dest = out / name
        require(name not in files and dest.resolve().is_relative_to(out), name)
        if not verify:
            dest.parent.mkdir(parents=True, exist_ok=True)
            dest.write_bytes(data)
        require(dest.read_bytes() == data, f"Stale file: {name}")
        files[name] = hashlib.sha256(data).hexdigest()

    plan = json.loads(read(CONTENT / "eng/heroine12/image_text_plan.json"))
    rows = {x["path"]: x for x in plan["images"]}
    require(len(rows) == 138, "localized image inventory")
    dup = plan["reconciliation"]
    require(read(SITE/"image"/dup["unreferenced_duplicate"]) == read(SITE/"image"/dup["identical_to"]),
            "site duplicate changed")
    image_names = {p.name for p in (SITE/"image").iterdir() if p.is_file()}
    assets = list(runtime_files(DEFAULT_OUT))
    referenced = {p.name for p in assets if p.parent.name == "image"}
    require(image_names == referenced | {dup["unreferenced_duplicate"]}, "site image reconciliation")
    build_gfx(out, verify)
    for p in (Path(__file__), Path(__file__).with_name("build_heroine12_en_gfx.py"),
              Path(__file__).with_name("heroine12_en_art_scenes.py"),
              Path(__file__).with_name("heroine12_en_art_ui.py"),
              Path(__file__).with_name("import_heroine12_trilang.py")):
        read(p)
    legacy = json.loads(read(DEFAULT_OUT / "manifest.json"))
    ui = {lang: json.loads(read(CONTENT/lang/"heroine12/ui_and_hub.json")) for lang in LANGS}
    jp_names = ui["jpn"]["emb_display_names"]
    for lang, doc in ui.items():
        doc.pop("image_text")
        doc["ui"] = doc.pop("player_ui")
        doc.update(locale=lang, version=2, counts=legacy["counts"])
        require(doc["ui"].keys() == ui["jpn"]["ui"].keys() and all(doc["ui"].values()), lang)
        for key in ("id", "hash", "battle", "x", "y"):
            require([r[key] for r in doc["palaces"]] == [r[key] for r in legacy["palaces"]], (lang, key))
        doc["emb_display_names"] = {jp: doc["emb_display_names"][k] for k,jp in jp_names.items()}
        emit(lang, "manifest.json", compact(doc))
    chapter_hashes = dict(CHAPTER_HASHES)
    for path in assets:
        rel = path.relative_to(DEFAULT_OUT).as_posix()
        if rel == "manifest.json":
            continue
        data = read(path)
        if rel.startswith("chapters/"):
            num = int(path.stem)
            chapter_hash = chapter_hashes[num]
            site_bytes = read(SITE / (chapter_hash + ".js"))
            # Reconstruct the source runs and repaired PCs as data, never evaluate JS.
            jp, zh = extract(num, chapter_hash, native=json.loads(data), site_bytes=site_bytes)
            for lang in LANGS:
                catalog = json.loads(read(CONTENT/lang/"heroine12"/("ch"+path.name)))
                if lang != "eng":
                    require(catalog == (jp if lang == "jpn" else zh), (num, lang, "source parity"))
                emit(lang, rel, compile_locale(lang, num, data, catalog, beats))
        elif rel.startswith("sound/"):
            emit("common", rel, data)
        else:
            original_path = SITE / ("img" if rel.startswith("hub/") else "image") / path.name
            original = read(original_path)
            with Image.open(BytesIO(original)) as image:
                for frame in range(getattr(image, "n_frames", 1)):
                    image.seek(frame)
                    image.load()
            if rel in rows:
                row = rows.pop(rel)
                require(SITE / row["original"] == original_path, rel)
                with Image.open(BytesIO(data)) as localized:
                    localized.load()
                    require(list(localized.size) == row["size"], rel)
                for payload, key in ((original, "jp_sha256"), (data, "zh_sha256")):
                    require(hashlib.sha256(payload).hexdigest() == row[key], rel)
                emit("jpn", rel, original)
                emit("zh", rel, patch_zh_episode_title(rel, patch_zh_credit_nokitsu(rel, data)))
                emit("eng", rel, (cache/rel).read_bytes())
            else:
                require(original == data, f"Neutral asset differs: {rel}")
                emit("common", rel, original)
    require(not rows and len(beats) == 2209, "unresolved assets or beats")
    for layer in ("common", *LANGS):
        root = out/layer/"heroine12"
        local = [p for p in root.rglob("*") if p.is_file()]
        require(all(p.relative_to(out).as_posix() in files for p in local), f"Extra files: {layer}")
        folders = Counter(p.parent.name for p in local)
        counts = tuple(folders[k] for k in ("image", "hub", "sound", "chapters"))
        require(counts == ((394,17,69,0) if layer=="common" else (120,18,0,13)), layer)
        print(layer, len(local), "image/hub/sound/chapters", counts)
    manifest = out/"heroine12_v2_manifest.json"
    payload = json.dumps(dict(schema=2, inputs=inputs, files=files, text_beats=beats), sort_keys=True, indent=2).encode()
    if not verify:
        manifest.write_bytes(payload)
    require(manifest.read_bytes() == payload, "v2 hash manifest mismatch")
    print(f"Verified {len(files)} files, {len(beats)} text nodes x 3")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--output", type=Path, default=DEFAULT_OUT)
    ap.add_argument("--verify-only", action="store_true")
    ap.add_argument("--allow-jp-fallback", action="store_true", help="Only for staging/engine testing before zh completes")
    ap.add_argument("--v2-output", type=Path)
    ap.add_argument("--v2-verify-only", action="store_true")
    args = ap.parse_args()
    if args.v2_output or args.v2_verify_only:
        sys.exit(build_v2(args.v2_output or V2_ROOT, args.v2_verify_only or args.verify_only))
    rc = verify_package(args.output) if args.verify_only else build_package(args.output, args.allow_jp_fallback)
    sys.exit(rc)


if __name__ == "__main__":
    main()
