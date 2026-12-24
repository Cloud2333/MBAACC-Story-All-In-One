"""Convert and localize legacy MBAC Ver.B and Re-ACT Arcade story routes into MBAACC extra scripts."""

import re
from functools import lru_cache
from itertools import count

import story
from asset_io import DATA, MOD, read_json
from react_endings import base_ending, timed_ending
from arcade_stages import battle_stage

EXTRA_DIR = MOD / "extra"
TEMPLATES_PATH = DATA / "legacy_templates.json"
MBAC_ZH_PATH = DATA / "mbac_zh.json"
REACT_ZH_PATH = DATA / "react_zh.json"

STORY_SUBMENU_LABELS = (
    ("STORY_MELTY", "月姬格斗"),
    ("STORY_REACT", "REACT街机模式"),
    ("STORY_MBAC", "AC VER.B街机模式"),
    ("STORY_AACC", "AACC街机模式"),
    ("STORY_DRAMA", "广播剧"),
    ("STORY_HEROINE12", "小巷子五月 十二宫篇"),
)

# Verified against stock MBAACC 0007.p *_table.txt & st_face:
#   0..15, 17, 18, 20 (Neco-Arc), 22 (Aoko), 23 (White Len), 28 (Kishima) are IDENTICAL across Re-ACT/MBAC/AACC.
#   AACC 16 = G-Akiha, 19 = Powered Ciel, 25 = Neco-Arc Chaos / Damien Army, 28 = Kishima.
#   MBAC tables natively use 26 = Damien Army and 27 = G-Chaos (restored in extra/data/ & charaselect.txt).
#   MBAC *_WIN.TXT additionally uses 24 = Kishima (in SHIKI_WIN / NANAYA_WIN) -> 28.
MBAC_TABLE_CID_MAP = {}
MBAC_FACE_CID_MAP = {4: 6, 26: 25, 27: 25}
MBAC_WIN_CID_MAP = {24: 28}
# In these AC tables the donor uses expression 00 for every quote. Assign
# AACC's native victory poses by source quote number (the same numbering as
# mbac_zh.json). Keep the donor expressions for tables already using variants.
MBAC_ARCADE_WIN_EXPRESSIONS = {
    "sion": {3: 1, 6: 1, 9: 1, 15: 1},
    "hisui": {5: 1, 8: 1, 12: 1, 14: 1, 16: 1},
    "kohaku": {3: 1, 4: 2, 5: 1, 6: 1, 7: 2, 8: 3, 9: 2, 10: 2, 12: 1, 14: 1, 15: 3, 16: 2},
    "shiki": {3: 3, 5: 3, 7: 2, 8: 2, 9: 1, 10: 1, 11: 1, 12: 1, 13: 3,
              14: 1, 15: 2, 16: 1, 18: 3, 19: 2},
    "miyako": {3: 1, 4: 1, 11: 1, 16: 1},
    "v_sion": {2: 2, 3: 2, 7: 2, 9: 1, 10: 2},
    "warc": {3: 1, 4: 1, 8: 1, 9: 1, 11: 1, 14: 1},
    "akaakiha": {2: 1, 4: 1, 8: 1, 10: 1, 13: 1, 16: 1, 17: 1},
    "aoko": {1: 1, 3: 1, 4: 2, 6: 2, 7: 1, 8: 1, 10: 2},
    "wlen": {4: 1, 5: 2, 6: 3, 7: 1, 8: 4, 9: 1, 10: 2, 11: 4, 12: 3,
             13: 4, 14: 2, 15: 3, 16: 3, 17: 1, 18: 4},
    # Boasts and the final jet escape use the lunging pose. For the
    # "eat fish" advice use the same expression as the matching AACC quote.
    "nechaos": {1: 1, 4: 1, 5: 1, 6: 2, 7: 2, 8: 2},
}

# Re-ACT uses 20=Neco-Arc, 22=Aoko, 23=White Len (all IDENTICAL to MBAACC), and 24=Powered Ciel -> MBAACC 19.
REACT_TABLE_CID_MAP = {24: 19}
REACT_FACE_CID_MAP = {4: 6, 24: 19}
# Re-ACT WMT quote numbers differ from AC in some tables. Keep the original
# WMT expressions in react_wins.json and apply these choices only in Arcade.
REACT_ARCADE_WIN_EXPRESSIONS = {
    "sion": {3: 1, 6: 1, 9: 1, 15: 1},
    "hisui": {5: 1, 8: 1, 12: 1, 14: 1},
    "kohaku": MBAC_ARCADE_WIN_EXPRESSIONS["kohaku"],
    "shiki": {3: 3, 5: 3, 7: 2, 8: 2, 9: 1, 10: 1, 11: 1, 12: 1, 13: 3,
              14: 1, 15: 2, 16: 1},
    "miyako": MBAC_ARCADE_WIN_EXPRESSIONS["miyako"],
    "v_sion": MBAC_ARCADE_WIN_EXPRESSIONS["v_sion"],
    "warc": {3: 1, 4: 1, 8: 1, 9: 1, 11: 1},
    "akaakiha": MBAC_ARCADE_WIN_EXPRESSIONS["akaakiha"],
    "aoko": {1: 1, 3: 1, 4: 2, 6: 2, 7: 1, 8: 1},
    "wlen": {4: 1, 5: 2, 6: 3, 7: 1, 8: 4, 9: 4},
}
# Use the host's visible Kishima pose for AC's visible second expression.
# Re-ACT 13_03 shows Akiha with her normal black hair.
# The native 15_01 silhouette is shared by AC and AACC.
FACE_EXPR_FALLBACK = {
    (6, 6): (6, 0),
    (9, 2): (9, 1),
    (13, 3): (3, 0),
    (25, 7): (25, 12),
    (28, 1): (28, 0),
}

REACT_CHARS = {
    "SION": ("sion", 0), "ARC": ("arc", 1), "CIEL": ("ciel", 2),
    "AKIHA": ("akiha", 3), "HISUI&KOHAKU": ("hisui_and_kohaku", 4),
    "HISUI": ("hisui", 5), "KOHAKU": ("kohaku", 6), "SHIKI": ("shiki", 7),
    "MIYAKO": ("miyako", 8), "WARAKIA": ("warakia", 9), "NERO": ("nero", 10),
    "V_SION": ("v_sion", 11), "WARC": ("warc", 12), "AKAAKIHA": ("akaakiha", 13),
    "M_HISUI": ("m_hisui", 14), "NANAYA": ("nanaya", 15),
    "SATSUKI": ("satsuki", 17), "LEN": ("len", 18),
}


def _convert_table(raw_text, cid_map, edition, script_rows):
    out_lines = []
    stage_idx = -1
    stages_left = 0
    for raw in raw_text.splitlines():
        s = raw.strip()
        if not s or s.startswith("//"):
            continue
        code = s.split("//", 1)[0].strip()
        if not code:
            continue
        m = re.match(r"^(\d+)\s*,\s*(\d+)\s*,(.*)$", code)
        if m and stages_left > 0:
            raw_cid = int(m.group(1))
            cid = cid_map.get(raw_cid, raw_cid)
            bg = battle_stage(edition, raw_cid, int(m.group(2)))
            script_flag = 0 if stage_idx in script_rows else -1
            # The fourth AACC column selects the KO transition. Both legacy games
            # show the winner's line before advancing, including on the final stage.
            out_lines.append(f"{cid:02d}, {bg:02d}, 0, 0, {script_flag}, 0")
            stage_idx += 1
            stages_left -= 1
        elif code.isdigit():
            val = int(code)
            if stage_idx == -1 and len(out_lines) == 0:
                # First integer is table count.
                out_lines.append(code)
            else:
                stages_left = val
                stage_idx = 0
                out_lines.append(code)
        else:
            out_lines.append(code)
    return ("\r\n".join(out_lines) + "\r\n").encode("ascii")


def _safe_face(cid, expr, face_cid_map, valid_faces):
    cid = face_cid_map.get(cid, cid)
    cid, expr = FACE_EXPR_FALLBACK.get((cid, expr), (cid, expr))
    if valid_faces is not None and (cid, expr) not in valid_faces:
        expr = 0
    return cid, expr


def react_actor(char):
    return REACT_CHARS[char][1]


@lru_cache(maxsize=32)
def _scene_tracks(table):
    # Several numbered scripts share the same set of possible route rows.
    lines = (line.partition("//")[0].strip() for line in table.splitlines())
    lines = iter(line for line in lines if line)
    tracks = {}
    for _ in range(int(next(lines))):
        for row in range(int(next(lines))):
            bg = int(next(lines).split(",")[1])
            tracks.setdefault(row, set()).add(60 if bg < 18 else bg + 43)
    return tracks


def react_scene_track(fname, tables):
    char, stage = re.fullmatch(r"(.+?)([0-9]{2})\.EX3", fname).groups()
    tracks = _scene_tracks(tables[char + "_TABLE.EX3"]).get(int(stage), set())
    if len(tracks) != 1:
        raise ValueError(f"{fname}: ambiguous pre-battle music {tracks}")
    return next(iter(tracks))


SCRIPT_OP = re.compile(r"^[A-Z]{2}(\s|$)")


def _convert_battle_or_start(fname, raw_text, zh_map, encoding, edition, valid_faces, tables=None):
    ex_key = fname.upper() if edition == "mbac" else ""
    ex_boss = {"XNECHAOS04.TXT": 26, "XNECHAOS09.TXT": 27}.get(ex_key)
    damien_right = iter(((8,99),(3,26),(6,70),(4,71),(2,72),(3,73),(9,26),(2,26)))
    cid_map = MBAC_FACE_CID_MAP if edition == "mbac" else REACT_FACE_CID_MAP
    slots = {}
    if edition == "react":
        actor = react_actor(re.split(r"_START|[0-9]{2}\.EX3", fname)[0])
    out = bytearray()
    if ex_boss == 27:
        # G-Chaos's AC intro action 225 spawns Kohaku (action 220) while
        # the giant itself is transparent. Start it before the first dialogue.
        out.extend(b"CD 27 1\r\nXA 1 225\r\nTS\r\nSW 100\r\n")
    elif ex_boss == 26:
        out.extend(b"CD 26 0\r\nTS\r\nSW 100\r\n")

    if edition == "react" and not fname.endswith("_START.EX3"):
        track = react_scene_track(fname, tables)
        out.extend(f"BP {track}\r\n".encode("ascii"))
    cur_md = None
    md_idx = 0
    buf = []
    wd_emitted = False

    def flush_md():
        nonlocal cur_md, md_idx, buf, wd_emitted
        if cur_md is None or not buf:
            cur_md = None
            buf = []
            return
        if not wd_emitted:
            out.extend(b"WD\r\n")
            wd_emitted = True
        md_idx += 1
        key = f"{fname}:MD:{md_idx}"
        zh = zh_map[key]
        box01 = 0 if cur_md <= 1 else 1
        out.extend(f"MD {box01} 1\r\n".encode("ascii"))
        out.extend(story.encode_lines(story.wrapped_lines(zh, False), encoding))
        cur_md = None
        buf = []

    skip_ops = {"GW", "FI", "WI", "WB", "WC", "WS", "VP", "NP", "BC", "TS"}
    for raw in raw_text.splitlines():
        s = raw.strip()
        if cur_md is not None:
            if not s and not buf:
                continue
            if not s or s.startswith("//") or s.startswith("#") or SCRIPT_OP.match(s):
                flush_md()
            else:
                has_end = s.endswith("\\")
                buf.append(s.rstrip("\\"))
                if has_end:
                    flush_md()
                continue
        if not s or s.startswith("//") or s.startswith("#") or s.startswith(";"):
            continue
        code = s.split("//", 1)[0].strip()
        if not code:
            continue
        parts = code.split()
        op = parts[0]
        if op == "MD":
            cur_md = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 1
            buf = []
        elif op == "AF" and len(parts) >= 3:
            slots[int(parts[1])] = int(parts[2])
        elif op == "FC" and len(parts) >= 4:
            if not wd_emitted:
                out.extend(b"WD\r\n")
                wd_emitted = True
            box01 = 0 if int(parts[1]) <= 1 else 1
            cid = slots.get(int(parts[2]), int(parts[2]))
            expr = int(parts[3])
            # The donor uses an empty expression to dismiss the newspaper seller.
            # AACC binds a nameplate to FC even when the portrait is transparent.
            if ((edition == "mbac" and (cid, expr) == (25, 11))
                or (edition == "react" and (cid, expr) == (18, 5))):
                out.extend(f"FS {box01}\r\n".encode("ascii"))
                continue
            if ex_boss == 26 and box01 == 1 and cid == 25:
                donor_expr, speaker = next(damien_right)
                if expr != donor_expr:
                    raise ValueError(f"Unexpected Damien speaker cue: {fname}: {code}")
                cid = speaker
            elif ex_key.startswith("XNECHAOS") and (cid, expr) == (25, 10):
                cid, expr = 6, 2
            elif ex_key == "XNECHAOS09.TXT" and (box01, cid, expr) == (1, 25, 7):
                cid, expr = 27, 0
            else:
                cid, expr = _safe_face(cid, expr, cid_map, valid_faces)
            out.extend(f"FC {box01} {cid:02d} {expr}\r\n".encode("ascii"))
        elif op == "FS" and len(parts) >= 3 and parts[1].isdigit() and parts[2] == "0":
            box01 = 0 if int(parts[1]) <= 1 else 1
            out.extend(f"FS {box01}\r\n".encode("ascii"))
        elif op == "MC" and len(parts) >= 2 and parts[1].isdigit():
            box01 = 0 if int(parts[1]) <= 1 else 1
            out.extend(f"MC {box01}\r\n".encode("ascii"))
        elif op == "GB" and len(parts) >= 2 and parts[1].isdigit():
            # An intro's GB names a narrative background directly.
            out.extend(f"GB {int(parts[1])}\r\n".encode("ascii"))
        elif edition == "react" and op == "VP":
            out.extend(f"SE mbac_r{actor:02}_{parts[1].lower()}\r\n".encode("ascii"))
        elif op == "SE" and len(parts) >= 2:
            if edition == "mbac":
                out.extend(f"SE mbac_{parts[1].lower()}\r\n".encode("ascii"))
        elif ex_boss and op in {"XA", "XC", "NP"}:
            # AACC retains the legacy opponent-side action, dialogue-layer
            # toggle and frame wait opcodes.
            if op == "XA" and (len(parts) != 3 or parts[1] != "1"):
                raise ValueError(f"Unexpected EX cue: {fname}: {code}")
            out.extend((code + "\r\n").encode("ascii"))
            if op == "XA" and (ex_boss, int(parts[2])) == (26, 219):
                out.extend(f"CD {ex_boss} 1\r\n".encode("ascii"))
        elif op in skip_ops:
            continue
        elif op == "ED":
            out.extend(b"ED\r\n")
            break
        elif op in {"EF", "BP", "XA", "XC", "END"}:
            if op == "BP":
                track = int(parts[1])
                if 71 <= track <= 74:
                    track -= 11 if edition == "react" else 7
                out.extend(f"BP {track}\r\n".encode("ascii"))
            elif op in {"EF", "XA", "XC"}:
                out.extend((code + "\r\n").encode("ascii"))
            else:
                out.extend(b"END\r\n")
    flush_md()
    if b"ED\r\n" not in out:
        out.extend(b"ED\r\n")
    return bytes(out)


def _convert_mbac_ending(fname, raw_text, zh_map, encoding, valid_faces):
    lines = raw_text.splitlines()
    # Use isolated [BGM_095] (mbac_ed.ogg) & [BGM_097] (mbac_ed2.ogg) so MBAC endings never touch AACC [BGM_090/091].
    mbac_ed_bp_map = {"90": "95", "91": "97"}
    first_bp = "95"
    first_xh_idx = None
    has_pre_xh_md = False
    for idx, raw in enumerate(lines):
        s = raw.strip()
        if s.startswith("BP ") and first_bp == "95":
            bp_val = s.split()[1]
            first_bp = mbac_ed_bp_map.get(bp_val, bp_val)
        if s.startswith("XH "):
            if first_xh_idx is None:
                first_xh_idx = idx
        if s.startswith("MD ") and first_xh_idx is None:
            has_pre_xh_md = True

    out = bytearray()
    out.extend(f"BP {first_bp}\r\nEF 0 1 1\r\n".encode("ascii"))
    xw_open = False
    if has_pre_xh_md:
        out.extend(b"XH 9800 1\r\nEF 0 0 60\r\nXW 1 30\r\n")
        xw_open = True

    slots = {}
    cur_md = None
    md_idx = 0
    buf = []
    cg_opened = has_pre_xh_md
    last_cg = None

    def flush_md():
        nonlocal cur_md, md_idx, buf
        if cur_md is None or not buf:
            cur_md = None
            buf = []
            return
        md_idx += 1
        zh = zh_map[f"{fname}:MD:{md_idx}"]
        out.extend(b"XM 4\r\n")
        out.extend(story.encode_lines(story.wrapped_lines(zh, True), encoding))
        cur_md = None
        buf = []

    skip_ops = {"GW", "FI", "WI", "WB", "WC", "WS", "BC", "MC", "VP"}
    for idx, raw in enumerate(lines):
        s = raw.strip()
        if cur_md is not None:
            if not s or s.startswith("//") or s.startswith("#") or SCRIPT_OP.match(s):
                flush_md()
            else:
                has_end = s.endswith("\\")
                buf.append(s.rstrip("\\"))
                if has_end:
                    flush_md()
                continue
        if not s or s.startswith("//") or s.startswith("#") or s.startswith(";"):
            continue
        code = s.split("//", 1)[0].strip()
        if not code:
            continue
        parts = code.split()
        op = parts[0]
        if op == "MD":
            cur_md = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 0
            buf = []
        elif op == "AF" and len(parts) >= 3:
            slots[int(parts[1])] = int(parts[2])
        elif op == "FC" and len(parts) >= 4:
            box, slot, expr = int(parts[1]), int(parts[2]), int(parts[3])
            cid = slot if box == 4 else slots.get(slot, slot)
            cid, expr = _safe_face(cid, expr, MBAC_FACE_CID_MAP, valid_faces)
            out.extend(f"FC 4 {cid:02d} {expr}\r\n".encode("ascii"))
        elif op == "FS" and len(parts) >= 3 and parts[2] == "0":
            out.extend(b"FS 4\r\n")
        elif op == "SE" and len(parts) >= 2:
            out.extend(f"SE mbac_{parts[1].lower()}\r\n".encode("ascii"))
        elif op == "XH" and len(parts) >= 2:
            val = int(parts[1])
            mapped = (60 + val // 100) * 100 + (val % 100)
            last_cg = mapped
            fade = parts[2] if len(parts) >= 3 else "60"
            out.extend(f"XH {mapped:04d} {fade}\r\n".encode("ascii"))
            # AACC XH occupies 60 ticks even when the AC script specifies 200.
            if int(fade) > 60:
                out.extend(f"SW {int(fade) - 61}\r\n".encode("ascii"))
            if not cg_opened:
                out.extend(b"EF 0 0 60\r\nXW 1 30\r\n")
                cg_opened = True
                xw_open = True
        elif op == "XW" and len(parts) >= 3:
            if cg_opened:
                mode_val = int(parts[1]) if parts[1].isdigit() else 1
                if mode_val == 0:
                    if xw_open:
                        out.extend(f"XW 0 {parts[2]}\r\n".encode("ascii"))
                        xw_open = False
                elif not xw_open:
                    out.extend(f"XW 1 {parts[2]}\r\n".encode("ascii"))
                    xw_open = True
        elif op == "XY" and len(parts) >= 3:
            out.extend(f"XY {parts[1]} {parts[2]}\r\n".encode("ascii"))
        elif op == "EF" and idx >= 10:
            out.extend((code + "\r\n").encode("ascii"))
        elif op == "XP" and len(parts) >= 2:
            out.extend(f"XP {parts[1]}\r\n".encode("ascii"))
        elif op == "BP" and idx > 15:
            bp_val = mbac_ed_bp_map.get(parts[1], parts[1])
            out.extend(f"BP {bp_val}\r\n".encode("ascii"))
        elif op == "XR":
            out.extend(b"FS 4\r\nXR 75.0\r\n")
            if last_cg is None:
                raise ValueError(f"{fname}: no ending CG before staff roll")
            # Keep the established credit duration while holding the final epilogue CG.
            out.extend(b"SW 4743\r\n")
        elif op == "ED":
            out.extend(b"ED\r\n")
            break
        elif op in skip_ops:
            continue
    flush_md()
    if b"ED\r\n" not in out:
        out.extend(b"FS 4\r\nED\r\n")
    return bytes(out)


def _convert_mbac_win(fname, raw_text, zh_map, encoding, windemo_dir):
    out = bytearray()
    win_idx = 0
    for raw in raw_text.splitlines():
        if "\t" not in raw:
            continue
        prefix, rest = raw.split("\t", 1)
        m = re.match(r"^\s*(\d+)\s+(\d+)\s+(\d+)\s*$", prefix)
        if not m:
            continue
        opp = MBAC_WIN_CID_MAP.get(int(m.group(1)), int(m.group(1)))
        cond, flag = int(m.group(2)), int(m.group(3))
        parts = rest.strip().split(" ", 1)
        if len(parts) != 2:
            continue
        win_idx += 1
        adx = parts[0]
        stem = adx.rsplit(".", 1)[0].lower()
        ogg_name = f"mbac_{stem}"
        low_fname = fname.lower()
        if low_fname == "damien_win.txt" and (windemo_dir / f"mbac_damien_v{win_idx:02d}.ogg").exists():
            ogg_name = f"mbac_damien_v{win_idx:02d}"
        elif low_fname == "g_chaos_win.txt" and (windemo_dir / f"mbac_g_chaos_v{win_idx:02d}.ogg").exists():
            ogg_name = f"mbac_g_chaos_v{win_idx:02d}"
        # MBAA.exe 0x4DD32A requires a '<cue>.adx ' token before text; never leave it empty.
        cue = f"{ogg_name}.adx " if (windemo_dir / f"{ogg_name}.ogg").exists() else "silent.adx "
        zh = story.to_fullwidth_dialogue(zh_map[f"{fname}:WIN:{win_idx}"])
        wrapped = story.wrap_win_quote(zh)
        joined = "■".encode("cp932").join(encoding.encode(line) for line in wrapped)
        out.extend(f"{opp:3d} {cond:2d} {flag:2d}\t{cue}".encode("ascii"))
        out.extend(joined)
        out.extend(b"\r\n")
    out.extend(b"\r\nEND\r\n")
    return bytes(out)


def apply_mbac_arcade_win_expressions(stem, data):
    if stem in ("xnechaos", "nechaosex"):
        stem = "nechaos"
    return _apply_arcade_win_expressions(data, MBAC_ARCADE_WIN_EXPRESSIONS.get(stem))


def apply_react_arcade_win_expressions(stem, data):
    return _apply_arcade_win_expressions(data, REACT_ARCADE_WIN_EXPRESSIONS.get(stem))


def _apply_arcade_win_expressions(data, expressions):
    if not expressions:
        return data

    rows = count(1)

    def replace_expression(match):
        expression = expressions.get(next(rows))
        if expression is None:
            return match[0]
        return match[1] + str(expression).encode("ascii")

    return re.sub(rb"(?m)^( *\d+ +\d+ +)(\d+)(?=\t)", replace_expression, data)


def _encode_react_win(entries, encoding):
    lines = []
    for opp, cond, expr, cue, quote in entries:
        text = story.wrap_win_quote(story.to_fullwidth_dialogue(quote))
        prefix = f"{opp:3d} {cond:2d} {expr:2d}\t{cue}.adx ".encode("ascii")
        lines.append(prefix + "■".encode("cp932").join(encoding.encode(line) for line in text))
    return b"\r\n".join([*lines, b"", b"END", b""])


def _parse_win_entries(raw_bytes):
    """Parse compiled *_win.txt bytes into (opp, cond, flag, cue_bytes, text_bytes) entries."""
    entries = []
    for raw in raw_bytes.splitlines():
        s = raw.strip()
        if not s or s == b"END" or s.startswith(b"//") or b"\t" not in raw:
            continue
        pfx, rest = raw.split(b"\t", 1)
        m = re.match(rb"^\s*(\d+)\s+(\d+)\s+(\d+)\s*$", pfx)
        if not m:
            continue
        opp, cond, flag = int(m.group(1)), int(m.group(2)), int(m.group(3))
        sp = rest.find(b" ")
        if sp != -1 and rest[:sp].lower().endswith(b".adx"):
            cue_bytes, text_bytes = rest[:sp], rest[sp + 1:]
        else:
            cue_bytes, text_bytes = b"silent.adx", rest
        entries.append((opp, cond, flag, cue_bytes, text_bytes))
    return entries


def _merge_vs_win(aacc_bytes, *legacy_tables):
    """Merge non-Arcade-exclusive win quotes from AACC + MBAC/Re-ACT for Versus mode (<= 100 entries)."""
    entries = {}
    silent_cues = (b"silent.adx", b"dammy.adx", b"null.adx")
    # AACC alternate forms that share character-specific VS win quotes (Akiha/Seifuku, Kohaku/M&K, Neco/Neco&Mech).
    vs_opp_aliases = {3: (3, 29), 6: (6, 35), 20: (20, 34)}
    for index, src in enumerate((aacc_bytes, *legacy_tables)):
        if not src:
            continue
        for opp, cond, flag, cue_bytes, text_bytes in _parse_win_entries(src):
            # Preserve Arcade-only special quotes (opp != 255 and cond & 3 != 0) strictly for Arcade mode.
            if opp != 255 and (cond & 3) != 0:
                continue
            targets = vs_opp_aliases.get(opp, (opp,)) if index else (opp,)
            for tgt in targets:
                key = (tgt, cond, flag, text_bytes)
                if key not in entries or entries[key][0].lower() in silent_cues:
                    entries[key] = [cue_bytes]
                elif tgt != 255 and cue_bytes.lower() not in silent_cues and cue_bytes not in entries[key]:
                    entries[key].append(cue_bytes)
    # A character-specific quote takes precedence over generic lines at the native limit.
    generic_room = 99 - sum(len(cues) for key, cues in entries.items() if key[0] != 255)
    if generic_room < 0:
        raise ValueError("character-specific Versus win quotes exceed the native table capacity")
    out_lines = []
    for key, cues in entries.items():
        tgt, cond, flag, text = key
        if tgt == 255:
            if not generic_room:
                continue
            generic_room -= 1
        prefix = f"{tgt:3d} {cond:2d} {flag:2d}\t".encode("ascii")
        out_lines.extend(prefix + cue + b" " + text for cue in cues)
    return b"\r\n".join(out_lines) + b"\r\n\r\nEND\r\n"


def merge_vs_tables(aacc_wins, mbac_wins, react_wins):
    mbac_wins = dict(mbac_wins)
    if "xnechaos_win.txt" in mbac_wins:
        mbac_wins["nechaosex_win.txt"] = mbac_wins["xnechaos_win.txt"]
    react_wins = dict(react_wins)
    if "p_ciel_win.txt" in react_wins:
        react_wins["f_ciel_win.txt"] = react_wins["p_ciel_win.txt"]
    names = sorted(aacc_wins.keys() | mbac_wins.keys() | react_wins.keys())
    merged = {name: _merge_vs_win(aacc_wins.get(name), mbac_wins.get(name), react_wins.get(name))
              for name in names}
    if "arc_win.txt" in merged:
        merged["common_win.txt"] = merged["arc_win.txt"]
    return merged


def build_extra_stories(encoding, valid_faces=None, aacc_win_files=None):
    """Compile localized MBAC Ver.B, Re-ACT, and merged Versus win scripts into MBAACC_CN/extra/story/battle/."""
    templates = read_json(TEMPLATES_PATH)
    mbac_zh = read_json(MBAC_ZH_PATH)
    react_zh = read_json(REACT_ZH_PATH)

    mbac_dir = EXTRA_DIR / "story" / "battle" / "mbac"
    react_dir = EXTRA_DIR / "story" / "battle" / "react"
    vs_dir = EXTRA_DIR / "story" / "battle" / "vs"
    mbac_dir.mkdir(parents=True, exist_ok=True)
    react_dir.mkdir(parents=True, exist_ok=True)
    vs_dir.mkdir(parents=True, exist_ok=True)
    windemo_dir = EXTRA_DIR / "se" / "windemo_se"

    for old_file in (*mbac_dir.glob("*.txt"), *react_dir.glob("*.txt"), *vs_dir.glob("*.txt")):
        old_file.unlink()

    written = {"mbac": 0, "react": 0, "vs": 0}
    mbac_compiled_wins = {}

    for fname, raw_text in sorted(templates["mbac"].items()):
        low = fname.lower()
        if low.endswith("_table.txt"):
            # MBAC scripts exist only at 0-indexed stage 4 (1-indexed 05) and 9 (1-indexed 10).
            srows = set() if low == "common_table.txt" else {4, 9}
            data = _convert_table(raw_text, MBAC_TABLE_CID_MAP, "mbac", srows)
            out_name = low
        elif low.endswith("_win.txt"):
            data = _convert_mbac_win(fname, raw_text, mbac_zh, encoding, windemo_dir)
            out_name = low
            mbac_compiled_wins[out_name] = data
            data = apply_mbac_arcade_win_expressions(low.removesuffix("_win.txt"), data)
        elif low.endswith("_ending.txt"):
            data = _convert_mbac_ending(fname, raw_text, mbac_zh, encoding, valid_faces)
            out_name = low
        else:
            data = _convert_battle_or_start(fname, raw_text, mbac_zh, encoding, "mbac", valid_faces)
            m_num = re.match(r"^([a-z_]+?)(\d{2})\.txt$", low)
            out_name = f"{m_num.group(1)}{int(m_num.group(2)) + 1:02d}.txt" if m_num else low
        (mbac_dir / out_name).write_bytes(data)
        written["mbac"] += 1
        if out_name.startswith("xnechaos"):
            alias = out_name.replace("xnechaos", "nechaosex", 1)
            (mbac_dir / alias).write_bytes(data)
        elif out_name == "arc_win.txt":
            (mbac_dir / "common_win.txt").write_bytes(data)

    # These four text-only revisions take precedence over the normal scripts.
    # Re-encode them with the same font map as the rest of the fresh build.
    revised = EXTRA_DIR / "arcade_revised/story/battle/react"
    for fname, raw_text in sorted(templates["react"].items()):
        m = re.match(r"^([A-Z_&]+?)(\d{2}|_START|_TABLE)\.EX3$", fname.upper())
        if not m or m.group(1) not in REACT_CHARS:
            continue
        char_raw, suffix = m.group(1), m.group(2).lower()
        char_out = REACT_CHARS[char_raw][0]
        if suffix == "_table":
            # Re-ACT scripts exist only at 0-indexed stages 3, 7, 8, 9 (1-indexed 04, 08, 09, 10).
            data = _convert_table(raw_text, REACT_TABLE_CID_MAP, "react", {3, 7, 8, 9})
            out_name = f"{char_out}_table.txt"
            if char_out == "arc":
                common_data = _convert_table(raw_text, REACT_TABLE_CID_MAP, "react", set())
                (react_dir / "common_table.txt").write_bytes(common_data)
        else:
            data = _convert_battle_or_start(fname, raw_text, react_zh, encoding, "react", valid_faces, templates["react"])
            out_name = f"{char_out}_start.txt" if suffix == "_start" else f"{char_out}{int(suffix) + 1:02d}.txt"
        (react_dir / out_name).write_bytes(data)
        if out_name in {"arc10.txt", "ciel10.txt", "sion09.txt", "sion10.txt"} and (revised / out_name).is_file():
            (revised / out_name).write_bytes(data)
        written["react"] += 1

    react_wins = read_json(DATA / "react_wins.json")
    react_compiled_wins = {}
    for name, entries in react_wins.items():
        data = _encode_react_win(entries, encoding)
        out_name = f"{name}_win.txt"
        react_compiled_wins[out_name] = data
        data = apply_react_arcade_win_expressions(name, data)
        (react_dir / out_name).write_bytes(data)
        if name == "arc":
            (react_dir / "common_win.txt").write_bytes(data)
        written["react"] += 1
    # Compile the timed overlays before the font is finalized. The standalone
    # tool's installed_encoding() belongs only to post-build updates.
    endings = read_json(DATA / "react_ending_zh.json")
    revised.mkdir(parents=True, exist_ok=True)
    for char_out, actor in REACT_CHARS.values():
        name = f"{char_out}_ending.txt"
        original = base_ending(actor)
        (react_dir / name).write_bytes(original)
        (revised / name).write_bytes(timed_ending(actor, endings[str(100 + actor)], encoding, original))
        written["react"] += 1
    (react_dir / "common_ending.txt").write_bytes(base_ending())
    written["react"] += 1

    if aacc_win_files:
        vs_wins = merge_vs_tables(aacc_win_files, mbac_compiled_wins, react_compiled_wins)
        for name, data in vs_wins.items():
            (vs_dir / name).write_bytes(data)
            written["vs"] += 1

    return written
