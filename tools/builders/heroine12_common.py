"""Heroine12 chapter data, native script reconstruction and reviewed beat anchors."""
from collections import defaultdict
from difflib import SequenceMatcher
from itertools import accumulate, groupby, pairwise
import json
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "source/patch"))
from asset_io import require


# --- Paths & Chapter Inventory ---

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


# --- Beat Reveal Offset Alignment ---

_TOKEN_RE = re.compile(r"\{[^{}|\n]+\|[^{}\n]*\}|.", re.S)
_PUNCT_TRANS = str.maketrans("、!?", "，！？")
_PUNCT_CHARS = frozenset("，、。？！…」』")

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
    tokens = _TOKEN_RE.findall(zh)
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
            after = left.rstrip()[-1:].translate(_PUNCT_TRANS)
            choices = tuple(marker.split("|"))
            candidates = [j for j in range(max(start, previous + 1), end)
                          if zh.startswith(choices, offsets[j], offsets[end])] if marker else []
            if 0 < len(cuts) < len(markers) and markers[len(cuts) - 1] == marker and not candidates:
                candidates = [previous]
            if not candidates and before.endswith("\n") and row < len(breaks):
                candidates = [breaks[row]]
            if not candidates:
                after_ok = bool(after and after in _PUNCT_CHARS)
                right_target = right[0].replace("・", "·") if right[:1] in ("（", "　", "・") else None
                if after_ok or right_target is not None:
                    candidates = [j for j in range(max(start + 1, previous + 1), end)
                                  if (after_ok and tokens[j - 1] == after and tokens[j] not in _PUNCT_CHARS)
                                  or (right_target is not None and tokens[j] == right_target)]
            cut = min(candidates, key=lambda j: abs(j - pos)) if candidates else round(pos)
            if right and end > start and not candidates:
                cut = min(end - 1, max(start + 1, cut))
        previous = max(previous, cut)
        cuts.append((nodes[i]["idx"], byte_offsets[previous]))
    return cuts, trailing


# --- Tag Validation & Script Repairs ---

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
        if tag == "macro":
            macro = orig_v["name"]["val"]
            continue
        if tag == "endmacro":
            macro = None
            continue
        v = None
        if macro == "msgwin" and tag == "o2_prov_glyph":
            v = dict(orig_v)
            v["page"] = {"val": "hf_linebreak"}
        elif tag == "o2_prov_glyph" and orig_v.get("line", {}).get("val") == "bt_linebreak":
            v = dict(orig_v)
            v["page"] = {"val": "bt_linebreak"}
        elif (macro, tag) in (("uface", "face"), ("uchgface", "chgface")):
            v = dict(orig_v)
            v["top"] = {"type": "var", "val": "top", "default": "27"}
        elif macro == "face" and tag in ("image", "layopt", "eval"):
            for key in ("o2_cond", "o2_exp", "layer"):
                if key in orig_v:
                    orig_expr = orig_v[key]["val"]
                    expr = orig_expr.replace("'damaged'+mp.layer", "'damaged'+(mp.layer==1?1:0)")
                    expr = expr.replace("(void 0==mp.layer?6:7)", "(mp.layer==1?7:6)")
                    if key == "o2_exp":
                        expr = expr.replace("=mp.damaged", "=mp.damaged?1:0")
                    if expr != orig_expr:
                        if v is None:
                            v = dict(orig_v)
                        v[key] = {**orig_v[key], "val": expr}
        elif macro == "bg" and tag in ("trans", "wt"):
            v = dict(orig_v)
            v["canskip"] = {"type": "var", "val": "canskip", "default": "1"}
        elif macro == "nextnotice" and tag == "wait" and orig_v["time"]["val"] == "(20000-mp.wait)":
            v = dict(orig_v)
            v["time"] = {"type": "entity", "val": "(void 0!=mp.endwait?Number(mp.endwait):20000-mp.wait)"}
        elif macro == "zooming" and tag == "eval":
            v = dict(orig_v)
            v["o2_exp"] = {"val": orig_v["o2_exp"]["val"] + "tf.zmax=void 0!=mp.zmid?Number(mp.zmid):tf.zmax;"}
        elif macro and tag == "stopmove" and "layer" in orig_v:
            v = dict(orig_v)
            v["page"] = {"type": "var", "val": "page", "default": "fore"}
        if v is not None and v != orig_v:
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


# --- Chapter Chinese Injection & Extraction ---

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
    script_len = len(script)
    # Track exact node indices owned by each unit
    replaced_nodes = set()
    unit_by_first = {}
    for u in units:
        uid = u["id"]
        if uid not in zh_map:
            raise ValueError(f"Missing translation for {uid}")
        zh_text = zh_map[uid]
        u_nodes = u["nodes"]
        if not u_nodes:
            raise ValueError(f"Empty source unit {uid}")
        validate_zh_text(f"ch{num:02d}/{uid}", zh_text)
        first = u_nodes[0]["idx"]
        prev_idx = -1
        for nd in u_nodes:
            idx = nd["idx"]
            if idx < 0 or idx >= script_len:
                raise ValueError(f"Invalid translation unit {uid}")
            if idx <= prev_idx or idx in replaced_nodes:
                raise ValueError(f"Overlapping translation unit {uid}")
            prev_idx = idx
            node = script[idx]
            kind = node["name"].lower()
            if kind not in ("text", "r", "ruby") or kind != nd["kind"]:
                raise ValueError(f"Unexpected {kind} at {uid}/{idx}")
            if kind != "r" and node["vars"]["text"]["val"] != nd["jp"]:
                raise ValueError(f"Stale source at {uid}/{idx}")
            if idx != first and "o2_cond" in node["vars"]:
                raise ValueError(f"Cannot merge conditional text at {uid}/{idx}")
        unit_by_first[first] = (zh_text, *reveal_offsets(u, zh_text))
        replaced_nodes.update(nd["idx"] for nd in u_nodes)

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


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def runs(script):
    # A leading standalone [r] is still a VM instruction. Two battle
    # macros instead attach a final [r] to the preceding message.
    for is_text, items in groupby(enumerate(script), lambda pair: pair[1]["name"].lower() in ("text", "ruby", "r")):
        if not is_text:
            continue
        chunk = list(items)
        if chunk[0][1]["name"] == "r" and (len(chunk) > 1 or script[chunk[0][0]-1]["name"] == "l"):
            chunk.pop(0)
        if chunk:
            yield [{"idx": i, "kind": x["name"].lower(), "jp": "" if x["name"].lower() == "r" else x["vars"]["text"]["val"]}
                   for i, x in chunk]


def render(nodes):
    out = ruby = ""
    for node in nodes:
        if node["kind"] == "ruby":
            require(not ruby, "stacked ruby")
            ruby = node["jp"]
        elif node["kind"] == "r":
            out += "\n"
        else:
            t = node["jp"]
            out += ("{" + t[0] + "|" + ruby + "}" + t[1:]) if ruby else t
            ruby = ""
    require(not ruby, "unbound ruby")
    return out


# Reviewed v2 dialogue only. Keys are (chapter, native PC), values are
# (exact frozen v1 text, replacement). All original ZH cue offsets still apply.
ZH_CHAPTER_OVERRIDES = {
    (1, 46): (
        "这儿　就是那个女人的家　对吧！！",
        "这里　就是那个女人的　House吧！！"),
    (1, 55): (
        "写作「{玄人|专业人士}门」，读作「Proto门」。\n可是……就这片死气沉沉的废墟，\n也好意思叫「宫殿」？",
        "「玄人」就是{专业人士|Pro no hiTO}，取头尾拼成\n「Proto门」，对吧。可是……\n就这片死气沉沉的废墟，也好意思叫「宫殿」？"),
    (1, 64): (
        "随手一画，MIB立马上门！\n捏着嗓子笑一声，法务部立刻找上你！\n哦，太可怕了！！",
        "随手一画，MIB立马上门！\n捏着嗓子笑一声，法务部就判你出局！\n哦，Terrible！！"),
    (1, 73): (
        "……不对，那位是个水管工。\n虽说他救过王国，救过南国，\n到头来连银河都给救了。",
        "……不对，那位明明只是个水管工，\n却救过王国，救过南国，\n到头来连银河都救了。"),
    (1, 80): (
        "喂——！刚才是谁在这儿说个没完，\n非得把美国和京都那两家\n全得罪光了才甘心啊——！",
        "喂——！刚才谁在那儿说个没完！\n非得让美国和京都那两家的法务部\n一起找上门才甘心吗——！"),
    (1, 104): (
        "……怎么说呢，真不起眼啊……\n我个人倒是又Love又Live的，\n可她这黄金女主角也太缺含金量了吧！！",
        "……怎么说呢，真不起眼啊……\n我个人倒是很想看她来场Love Live！\n可她这黄金女主角也太缺含金量了吧！！"),
    (1, 145): (
        "我不吭声，你们还说上瘾了！？\n小心我学那只老鼠告你们哦！\n不，还是直接咒死你们来得快！！",
        "我不吭声，你们还说上瘾了！？\n小心我祭出老鼠家的法务部告你们哦！\n不，还是直接咒死你们来得快！！"),
    (1, 161): (
        "你也是TM的女主角，\n应该早就看出问题在哪了吧？",
        "你既然也是TM女主角之一，\n应该也明白现状是不对的吧？"),
    (1, 268): (
        "这个就送给你们吧。\n毕竟按RPG的规矩，打完一仗，\n总该触发个「获得道具」的事件嘛。",
        "这个就送给你们吧。\n按RPG的规矩，打完一仗，\n总得立个「获得道具」的Flag嘛。"),
    (1, 526): ("四周只剩「暂停」的回声。", "「暂停」的呼声在四周徒劳地回荡。"),
    (1, 609): (
        "绫香　挨这一下够死好几回了。",
        "绫香　惨遭过量击杀！"),
    (1, 953): (
        "希耶尔　被勾起了惨痛的回忆！",
        "希耶尔的　心理阴影发作了！"),
    (1, 955): (
        "绫香「活该，哈哈哈！」",
        "绫香「活该哈哈哈哈哈」"),
    (1, 1082): (
        "希耶尔　孩子气的决胜术式（Finality）！",
        "希耶尔　毫无风度的决胜术式（Finality）！"),
    (1, 1087): ("绫香「你就没点人情味吗——（泪）！」", "绫香「你们就这么无情，连滴眼泪都没有吗——（泪）！」"),
    (1, 1169): (
        "女主角X潇洒地离去了！",
        "女主角X　耍完酷就走了！"),
    (1, 2133): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (1, 2479): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (2, 57): (
        "（就算骨子里冷酷得像个恶魔，\n　也能把所有女孩都变成灰姑娘……\n　这才是偶像大师的风范啊！）",
        "（哪怕骨子里冷酷得像个恶魔，\n　也能把所有女孩都捧成「灰姑娘女孩」……\n　这才是「偶像大师」啊！）"),
    (2, 93): (
        "……也就是年长又可靠的大姐姐属性。\n这么一来，魅力翻一倍，再翻一倍。\n嘿嘿嘿！按这个公式算……",
        "……也就是年长又可靠的大姐姐属性。\n这么一来，魅力翻一倍，再翻一倍。\n哞嘻嘻！按这个公式算……"),
    (2, 136): (
        "眼镜力和我不相上下……不，等等，\n眼镜系数超过300……列为处决对象！\n请瞄准了再扣扳机！",
        "眼镜力和我不相上下……不，等等，\n眼镜系数超过300，执行对象！\n请慎重瞄准，扣下扳机！"),
    (2, 152): (
        "怎么能这样……！切题倒是切题，\n可这一身重甲裹得严严实实，\n露肤度Zero，谁爱看啊！",
        "怎么能这样……！切题倒是切题，\n可这一身重甲裹得严严实实，\n露肤/Zero，谁爱看啊！"),
    (2, 184): ("巨型什么来着——！！", "Great……什么来着——！！"),
    (3, 127): ("咦？这就唱完了吧……", "咦？不是已经唱完了吗……"),
    (3, 196): (
        "那是自然！CCC刚刚发售，\n余如今可是如日中天！\n某个过气的蓝色家里蹲岂是余的对手！！",
        "那是自然！CCC刚刚发售，余如今可是如日中天！\n某个过气的蓝色尼特岂是余的对手！！"),
    (3, 338): (
        "红Saber　死抓着麦克风不放！\n全员受到伤害！五月一行　全灭了。",
        "红Saber　死抓着麦克风不放！\n全员受到伤害！五月　全灭了。"),
    (3, 405): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 559): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 787): (
        "希耶尔「皇帝唱不了歌，就只剩招人烦了」",
        "希耶尔「不会唱歌的皇帝，只是个烦人角色罢了」"),
    (3, 1274): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 1504): (
        "红Saber　唱得更来劲了！",
        "红Saber的　兴奋度上升了！"),
    (3, 1555): ("女主角X「你说谁是蓝色家里蹲！！", "女主角X「你说谁是蓝色尼特！！"),
    (3, 2544): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (3, 2891): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (4, 11): (
        "嗯，一切顺利！\n一开始还挺害怕的，\n现在倒是越来越像出来郊游了呢！",
        "嗯，顺利顺利。一开始还挺害怕的，\n现在倒是越来越像出来郊游了呢！"),
    (4, 274): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 300): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 326): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 350): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 388): ("式　看得见死线。", "式　看得见死之线。"),
    (4, 306): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (4, 362): (
        "希耶尔「终结技！？」",
        "希耶尔「Fatality！终结技！？」"),
    (4, 1360): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (4, 1706): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (5, 16): (
        "那叫「一点余地都没有」。\n《空之境界》可真好啊，\n又不用搞什么多女主角制。",
        "那叫「一点余地都没有」。\n《空境》可真好啊，\n又不用搞什么多女主角制。"),
    (5, 43): (
        "就是《Zero》里那位Saber小姐吧！\n我总觉得，如果是Saber小姐，\n她一定能懂我的！",
        "就是《Zero》里那位Saber小姐吧！\n我总觉得，唯独和Saber小姐，\n我一定能互相理解！"),
    (5, 72): (
        "哇，今天也傻可爱啊哈哈哈！\n啊，可不是说你可爱得要命，\n是说你傻得太可爱啦——！",
        "哇，今天也可爱得要死啊哈哈哈！\n啊，不是说可爱得要死，\n是说蠢得要死，所以才可爱啦——！"),
    (5, 75): (
        "咻——！尽管掏空我们的钱包，\n让自己富起来吧——！\n啊，不过胸前就请继续一贫如洗。",
        "咻——！尽管掏空我们的钱包，\n让自己富得流油吧——！\n啊，唯独胸围请继续保持赤贫。"),
    (5, 120): (
        "「不可能——！」「你是何方神圣——！？」\n还有「求求你饶我一命啊啊啊！」",
        "多来点「不可能——！」「你是何方神圣——！？」\n还有「求求你饶我一命啊啊啊！」之类的，"),
    (6, 33): (
        "好耶，我开动啦！\n我就知道，还是紫苑最好啦！\n好——爸爸我今天要放开肚子吃喽！",
        "好耶，我开动啦！所以说我最喜欢紫苑啦——！\n好——爸爸我今天要放开肚子吃喽！"),
    (6, 169): (
        "我说，会胖哦。普通饭菜也就罢了，\n刚才那么多血，就算按吸血鬼的标准算，\n也差不多超标了哦。",
        "我说，会胖哦。普通饭菜倒也罢了，\n可你是吸血鬼，刚才那么多血，\n差一点就彻底超标了哦。"),
    (6, 290): (
        "没什么，她说的好些事我们都没跟上……\n真要说点什么，就送她这么一句吧——\n「新刊一拖再拖，别以为书迷会等一辈子。」",
        "没什么，她说的好些事我们都没跟上……\n非要说的话，那就是——\n「莫道长久等，书迷与新刊。」"),
    (7, 86): (
        "我在《月姬格斗》里见过她无数次了，\n可这身打扮还是头一回见——\n苍崎青子小姐，女高中生版！",
        "我在《月姬格斗》里见过她无数次了，\n可这位还是头一回见——\n苍崎青子小姐，女高中生版！"),
    (7, 181): (
        "啊，我懂了，这是彩排！\n什么嘛，这就说得通了。\n来，这回咱们正式开演吧！",
        "啊，我懂了，这是彩排！\n什么嘛，原来如此，原来如此。\n来，这回咱们正式开演吧！"),
    (7, 350): ("X一行　全灭了。", "五月一行　全灭了。"),
    (7, 1708): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (7, 2054): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (8, 34): (
        "不至于吧，她应该还是人。\n不过，黄金女主角有强化蘑菇，\n还有1UP蘑菇……",
        "不至于吧，她应该还是人。\n还是人归还是人，黄金女主角可有强化蘑菇，\n还有1UP蘑菇……"),
    (8, 263): (
        "嗨嗨，大家好呀——乖眼镜娘的守护天使，\n眼镜使徒大姐姐来喽——☆\n坏坏的裸眼都在哪儿呀——？",
        "嗨嗨，大家好呀——乖眼镜娘的守护天使，\n眼镜使徒大姐姐来喽——☆\n坏坏的{裸眼|RAGAN}都在哪儿呀——？"),
    (8, 352): ("我再也不要泡黑泥啦——！咕噜咕噜。", "我再也不要泡黑泥啦——！咕噜咕噜咕噜。"),
    (8, 365): (
        "那可太好了！\n这下地球的能源问题，\n还有卫宫家的恩格尔系数问题都解决了！",
        "那可太好了！这下地球的能源问题，\n还有卫宫家那个「饿格尔系数」问题，\n都解决了！"),
    (8, 442): (
        "好啦，其他人也顺道一起上路吧？\n真对不住呀，可裸眼必须死。\n来，念首辞世俳句吧。",
        "好啦，其他人也顺道一起上路吧？\n真对不住呀。裸眼者，死！\n来，咏出你的辞世俳句吧！"),
    (9, 109): (
        "你们要找的黄金女主角，\n是甜食系啦、肉食系啦、森系女孩啦，\n那一类的吗？",
        "你们要找的黄金女主角，是那种\n追潮流的「甜品妹」啦、肉食系啦、\n森系女孩啦，诸如此类的吗？"),
    (9, 125): (
        "打住！准备好挨揍了{没|妹}！？\n照原作推断，第九宫应该是安全区，\n可难保不会有人从远处{狙击|甘德}你！",
        "打住！我这边可已经准备好揍人了，听见{没|妹}！？\n照原作推断，第九宫应该是安全区，\n可难保不会有人从远处{狙击|甘德}你！"),
    (9, 204): (
        "嗯哼——！\n好像找到感觉了！\n接下来要砰砰砰连发喽——！",
        "嗯哼——！好像找到感觉了！\n接下来要PON PON地连发喽——！"),
    (9, 221): (
        "再这样下去，恐怕连整个愚人节企划\n都得让她改得面目全非。\n事已至此，总得抵抗一下才行。",
        "再这样下去，整个{愚人节|April Fool}企划\n怕是都要被她大笔一挥，彻底{改写|Rewrite}了。\n事已至此，总得抵抗一下才行。"),
    (10, 115): (
        "而我就是最极端的例子。\n格斗游戏里演反派，动画里没我的线，\n到了《CCC》更是闹成那样！",
        "我就是最惨的活样板！\n格斗游戏里演反派，动画里压根没我的线，\n到了《CCC》更是……你们也看见了！"),
    (10, 134): (
        "别看我这样，我可是黄金女主角哦！？\n动一根手指就能把你撂倒！\n啊，嗯，现在是字面意思。",
        "别看我这样，我可是黄金女主角哦！？\n动一根手指就能把你撂倒！\n啊，嗯，现在是真的，物理意义上。"),
    (10, 161): (
        "什……这是……！？\n变成吸血鬼……不，还远不止如此……！？",
        "什……这是……！？吸血鬼化……\n不，连吸血鬼化都算不上了吗……！？"),
    (10, 174): (
        "她不只是我的同伴。\n我的世界很小，很少有人愿意依靠我。\n她是我为数不多的挚友。",
        "她不只是同伴。我的人生圈子很小，\n她是那寥寥几个愿意依靠我的人之一，\n是我的挚友。"),
    (10, 182): (
        "好啊，我就陪你玩玩，奥西里斯。\n这么个小不点儿机械人偶，\n看我把它捣成土豆泥！",
        "好啊，我就陪你玩玩，奥西里斯！\n这么个小不点儿机械人偶，\n看我像煮土豆一样把它捏扁！"),
    (10, 219): (
        "　　　　既然要搬出巨型机器人，\n　　　　起码得有精神感应高达那么大吧！」",
        "　　　　既然要搬出巨型机器人，\n　　　　起码也得有精神感应G那么大吧！」"),
    (10, 224): (
        "　　　　　……拟似灵子引擎，三台并联融合。\n　　　　　赫尔墨斯，以千年为单位记录时间」",
        "　　　　　……疑似灵子引擎，三台并联融合。\n　　　　　赫尔墨斯，开始以千年为单位记录时间」"),
    (10, 339): (
        "　　　　居然引爆简并炉来攻击我，\n　　　　你当我是宇宙怪兽吗——！？（泪）」",
        "　　　　居然引爆缩退炉来攻击我，\n　　　　你当我是宇宙怪兽吗——！？（泪）」"),
    (10, 348): (
        "奥西里斯「……一切尽在计算之中。\n　　　　　我这样的女主角，迟早有这一天……\n　　　　　这样……就……好了……」",
        "奥西里斯「……正如……计算所示。\n　　　　　我是注定迎来这种未来的女主角……\n　　　　　这样……就好……了……」"),
    (10, 1332): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (10, 1678): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (11, 76): (
        "说白了，小说才出了第一卷，\n正经戏还好说，\n哪来得及连搞笑的路子也定下来呀——！",
        "说白了，小说才出了一卷啊！\n正经戏还好说，连我该负责玩什么梗\n都还没定下来呢——！"),
    (12, 65): (
        "…………\n很抱歉，请先在这里等候。\n外籍人士另有安排。",
        "…………\n很抱歉，请先在这里等候。\n外籍人士走的是单独招聘通道。"),
    (12, 82): (
        "不管怎么说，来面试还让家长陪同，\n未免有些不合规矩。\n很抱歉，家长就由我们「没收」了。",
        "不管怎么说，面试还让家长陪同，未免有失常识。\n很抱歉，家长就由我们「没收」——\n送下去！"),
    (12, 170): (
        "我以远野家家主远野秋叶的名义宣布，\n没得到我亲口认可的人，\n一律休想见我哥哥！！",
        "我以远野家家主远野秋叶的名义宣布，\n未经我亲口认可之人，想见我哥哥？\n绝不允许！！"),
    (12, 308): (
        "五月「啊，那个，那就……远野同学……\n　　　不……请、请把哥哥交给我吧！！」",
        "五月「啊，那个，那就……远野同学……\n　　　不……请、请把你哥哥交给我吧！！」"),
    (12, 1298): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (12, 1644): ("女主角X的　挥砍！", "女主角X的　下劈！"),
    (13, 15): (
        "不对，不是这样的。\n我要砸了那个把整个业界弄得一团糟的圣杯，\n救出莫名其妙被扔进去当燃料的远野同学，",
        "不对，不是这样的。\n我要砸了那个造就如今业界的圣杯，\n救出莫名其妙被投进去当燃料的远野同学，"),
    (13, 73): (
        "　除了那位月之女王（自称），\n　还能有谁呀，远坂同学——（笑））",
        "　怎么看都是那位月之女王（自称），\n　远坂同学吧——（笑））"),
    (13, 91): (
        "我将这个心愿献给圣杯，\n化身为世间唯一的圣像。",
        "我把那份心愿投入圣杯当作燃料，\n化身为世间唯一的圣像。"),
    (13, 126): (
        "好了，就说到这里。\n回来吧，《月姬格斗》里的我。",
        "好了，就说到这里。\n该回归我体内了，《月姬格斗》里的我。"),
    (13, 152): (
        "这、这是什么离谱的结论啊——！\n为什么大家一当上神，\n就只知道走极端了啊——！？",
        "这、这是什么离谱的结论啊——！\n为什么大家一当上神，\n就只剩下非此即彼的想法了啊——！？"),
    (13, 307): (
        "不能忘记那些形象一落千丈的正牌女主角，\n也不能忘记那些愿意陪我们\n一起胡闹的创作者们。",
        "不能忘记那些股价一路狂跌的正牌女主角，\n也不能忘记那些愿意陪我们\n一起胡闹的创作者们。"),
    (13, 392): (
        "五月神「……到此为止了。\n　　　　想让配角当上第一女主角，\n　　　　这个愿望打从一开始就是错的」",
        "五月神「……到此为止了。\n　　　　你想让次要女主角成为第一女主角，\n　　　　这个愿望打从一开始就是错的」"),
    (13, 413): (
        "五月神「就在这里消失吧。\n　　　　一切痛苦都将不复存在」",
        "五月神「就在这里消失吧。\n　　　　一切痛苦，都已经不存在了」"),
    (13, 464): (
        "五月「呜啊啊啊啊——！\n　　　高涨吧，我的软萌力！」",
        "五月「呜啊啊啊啊——！\n　　　燃烧吧，我的软萌力！」"),
    (13, 1471): ("紫苑的　西格玛演算器！", "紫苑的　西格玛升跃！"),
    (13, 1817): ("女主角X的　挥砍！", "女主角X的　下劈！"),
}
_ZH_OVERRIDES_BY_CHAPTER = defaultdict(list)
for (_ch, _pc), _pair in ZH_CHAPTER_OVERRIDES.items():
    _ZH_OVERRIDES_BY_CHAPTER[_ch].append((_pc, *_pair))


def extract(num, h, *, native=None, site_bytes=None):
    data = load_site_chapter(h, site_bytes)
    if native is None:
        native = read(DEFAULT_OUT / f"chapters/{num:02}.json")
    cues = {c["pc"]: c for c in native["text_cues"]}
    chunks = iter(runs(data["script"]))
    units, translations, ja, zh = [], {}, {}, {}
    for pc, op in enumerate(native["script"]):
        if op["name"] != "text":
            continue
        cue = cues.get(pc, {"cuts": [], "append_r": False})
        cn = op["vars"]["text"]["val"]
        nodes = next(chunks)
        uid = f"ch{num:02}_{nodes[0]['idx']:04}"
        jp, cuts = render(nodes), []
        byte_count = len(jp.encode()) if cue["cuts"] else 0
        for resume, _ in cue["cuts"]:
            cuts.append([resume, byte_count])
            more = next(chunks)
            require(more[0]["idx"] > nodes[-1]["idx"] + 1, uid)
            nodes.extend(more)
            continuation = render(more)
            byte_count += len(continuation.encode())
            jp += continuation
        if cue["append_r"]:
            require(jp.endswith("\n"), uid + " expected trailing [r]")
            jp = jp[:-1]
        meta = {"id": uid, "append_r": cue["append_r"]}
        ja[str(pc)] = dict(meta, text=jp, cuts=cuts)
        zh[str(pc)] = dict(meta, text=cn, cuts=cue["cuts"])
        units.append({"id": uid, "nodes": nodes})
        translations[uid] = cn
    require(next(chunks, None) is None, f"ch{num} unconsumed runs")
    rebuilt = inject_chapter_zh(num, data, translations, units)
    a, c = ([x["name"] for x in q["script"]] for q in (rebuilt, native))
    changes = SequenceMatcher(None,a,c,autojunk=False).get_opcodes() if a != c else [("equal",0,len(a),0,len(c))]
    mapping = {}
    for op, i, j, k, l in changes:
        if op == "equal":
            for idx in range(i,j):
                mapping[idx] = k+idx-i
        else:
            require("text" not in a[i:j]+c[k:l], f"ch{num} text edit")
    for i, x in enumerate(rebuilt["script"]):
        if x["name"] == "text":
            require(x==native["script"][mapping[i]], f"ch{num} text {i}")
    for q in rebuilt["text_cues"]:
        pc = mapping[q["pc"]]
        cuts = [[mapping[r],v] for r,v in q["cuts"]]
        # The shipped ch11 resumes after the added portrait shake.
        if num == 11 and pc == 140 and cuts == [[142, 97]]:
            require(native["script"][142]["name"] == "move", "ch11 shake")
            cuts[0][0] += 1
        require(cues[pc]==dict(q,pc=pc,cuts=cuts), f"ch{num} cue {pc} {cuts} {cues[pc]}")
    # Complete the native script and cue checks above before applying v2 edits.
    for pc, expected_v1_zh, reviewed_v2_zh in _ZH_OVERRIDES_BY_CHAPTER.get(num, ()):
        row = zh[str(pc)]
        cn = row["text"]
        require(cn == expected_v1_zh, f"ch{num} PC {pc} v1 ZH drift")
        row["text"] = reviewed_v2_zh
        check_cuts(row, row["id"])
    return ja, zh


# --- Reviewed English Beat Anchors & Cut Checks ---

# Reviewed English phrase starts at the original scripted gestures.
# Empty suffixes are the two battle attacks ending with a deferred [r].
EN_RESUME = {'ch01_0022': ['No... ', '... I '],
 'ch01_0101': ['Oh, ho'],
 'ch01_0165': ['weak?'],
 'ch01_0274': ['We can'],
 'ch01_0426': ["I can'"],
 'ch01_0525': ['Mainly'],
 'ch01_0541': ["We'll "],
 'ch01_2831': [''],
 'ch01_2853': [''],
 'ch02_0012': ['Two di'],
 'ch02_0038': ['Wrong ', 'Pro wr'],
 'ch02_0183': ['Moo-ho'],
 'ch02_0199': ['AAAAAH'],
 'ch02_0295': ['Care f'],
 'ch02_0408': ['She co'],
 'ch02_0428': ['A sudd'],
 'ch02_0515': ['Enjoyi'],
 'ch02_0588': ['Surely'],
 'ch03_0034': ['Makide'],
 'ch03_0057': ['Nasu?!'],
 'ch03_0082': ['Before'],
 'ch03_0122': [' is so', ' so ha', ' hard ', ' to be', ' bear!'],
 'ch03_0256': [' S C A', ' C A P', ' A P E', ' P E!!', ' E!!', '!!'],
 'ch03_0345': ['I see ', '(Thud.'],
 'ch03_3288': [''],
 'ch03_3310': [''],
 'ch04_0022': ['it wou'],
 'ch04_0053': ['And no'],
 'ch04_0064': ['Hey, e'],
 'ch04_0098': ['It doe'],
 'ch04_0146': ['it jus'],
 'ch04_0355': ['-PLETE', ' VIC-T', '-TO-RY', '-RY!', '!'],
 'ch04_1917': [''],
 'ch04_1939': [''],
 'ch05_0099': ['Excuse'],
 'ch05_0113': ['{me|yo'],
 'ch05_0345': ['A boss'],
 'ch05_0577': ["you'll"],
 'ch06_0015': ['Munch,'],
 'ch06_0356': ['Reveal'],
 'ch07_0010': ['Munch,'],
 'ch07_0127': ['Single'],
 'ch07_0134': ['Oh, ri', 'Wait, '],
 'ch07_0209': ['You on'],
 'ch07_0291': ['All ri'],
 'ch07_0367': ['AA, BB'],
 'ch07_0697': ['Gamali'],
 'ch07_0889': ['Gamali'],
 'ch07_0947': ['Gamali'],
 'ch07_2346': [''],
 'ch07_2368': [''],
 'ch08_0062': ['She wo'],
 'ch08_0133': ['Mmm-hm'],
 'ch08_0201': ['Thud! '],
 'ch08_0239': ['which ', 'Now ch'],
 'ch08_0272': ['Still,'],
 'ch08_0287': ["I'm co"],
 'ch08_0431': ['Wait! '],
 'ch08_0500': ['That w'],
 'ch08_0714': ['But if'],
 'ch08_0786': ['Well t'],
 'ch09_0070': ["That's"],
 'ch09_0123': ["I'm be"],
 'ch09_0145': ['mmmph!'],
 'ch09_0182': ['Someho'],
 'ch09_0268': ['yep!'],
 'ch09_0309': ['(Bows.', 'From h'],
 'ch09_0336': ['—Gwaaa'],
 'ch10_0087': ['Munch,'],
 'ch10_0100': ['Bring '],
 'ch10_0236': ['Oh—yea'],
 'ch10_0532': ['Giant '],
 'ch10_1923': [''],
 'ch10_1945': [''],
 'ch11_0059': ['Woof!'],
 'ch11_0083': ['...Woo'],
 'ch11_0112': ['Endles'],
 'ch11_0125': ['right '],
 'ch11_0132': ['still '],
 'ch11_0145': ['woof!'],
 'ch11_0170': ['woof!'],
 'ch11_0252': ['woof!'],
 'ch11_0332': ['I must'],
 'ch11_0339': ['Woof!'],
 'ch11_0345': ['woof.'],
 'ch11_0381': ['...Woo'],
 'ch11_0528': ['Yes, I'],
 'ch11_0544': ["Let's "],
 'ch12_0021': ['why di'],
 'ch12_0071': ['...Wai'],
 'ch12_0085': ['Please'],
 'ch12_0124': ['I am t'],
 'ch12_0147': ['father'],
 'ch12_0236': ['I shal'],
 'ch12_0243': ['...Um,'],
 'ch12_0264': ['you wo'],
 'ch12_0294': ['{t|.}{', '{i|.}{', '{ll|.}', 'the To'],
 'ch12_0323': ['to con'],
 'ch12_0331': ['Absolu'],
 'ch12_0374': ['(Thud.'],
 'ch12_1901': [''],
 'ch12_1923': [''],
 'ch13_0058': ["that's"],
 'ch13_0242': ['We did'],
 'ch13_0335': ['The ha'],
 'ch13_0834': ['The bu'],
 'ch13_2216': [''],
 'ch13_2238': ['']}


def check_cuts(x, where, raw=None):
    if raw is None:
        raw = x["text"].encode()
    last = 0
    for resume, end in x["cuts"]:
        require(type(resume) is int and type(end) is int and last<=end<=len(raw), where+" cut range")
        prefix = raw[:end].decode()
        require(prefix.count("{")==prefix.count("}"), where+" cut inside ruby")
        last = end


_AMBIGUOUS_EN_BEATS = {"ch01_0274": (0, 15), "ch03_0256": (3, 62), "ch10_0532": (0, 45)}


def check_english_beats(row, where):
    raw = row["text"].encode()
    starts = [raw[offset:].decode().replace("\n", " ")[:6] for _, offset in row["cuts"]]
    uid = row["id"]
    require(starts == EN_RESUME.get(uid, []), f"{where} English beat anchor")
    # These six-character starts occur twice in the same utterance.
    if uid in _AMBIGUOUS_EN_BEATS:
        i, expected = _AMBIGUOUS_EN_BEATS[uid]
        require(row["cuts"][i][1] == expected, f"{where} ambiguous English beat anchor")
