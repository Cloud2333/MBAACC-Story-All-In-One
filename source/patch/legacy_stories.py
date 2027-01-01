"""Convert and localize legacy MBAC Ver.B and Re-ACT Arcade story routes into MBAACC extra scripts."""

from functools import lru_cache
from itertools import count
import re

from arcade_stages import battle_stage
from asset_io import DATA
import story

TEMPLATES_PATH = DATA / "legacy_templates.json"
_TABLE_ROW_RE = re.compile(r"^(\d+)\s*,\s*(\d+)\s*,(.*)$")
_REACT_SCENE_RE = re.compile(r"(.+?)([0-9]{2})\.EX3")
_REACT_STEM_RE = re.compile(r"_START|[0-9]{2}\.EX3")
_WIN_PREFIX_RE = re.compile(r"^\s*(\d+)\s+(\d+)\s+(\d+)\s*$")
_WIN_EXPR_RE = re.compile(rb"(?m)^( *\d+ +\d+ +)(\d+)(?=\t)")
_WIN_PREFIX_BYTES_RE = re.compile(rb"^\s*(\d+)\s+(\d+)\s+(\d+)\s*$")
_WIN_BREAK = "■".encode("cp932")


# --- Character ID & Expression Tables ---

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
    "sion": {15: 1},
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
    "sion": {15: 1},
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


# --- Route Table & Face Helpers ---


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
        m = _TABLE_ROW_RE.match(code)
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
    char, stage = _REACT_SCENE_RE.fullmatch(fname).groups()
    tracks = _scene_tracks(tables[char + "_TABLE.EX3"]).get(int(stage), set())
    if len(tracks) != 1:
        raise ValueError(f"{fname}: ambiguous pre-battle music {tracks}")
    return next(iter(tracks))


# --- Battle, Intro & Ending Script Converters ---

SCRIPT_OP = re.compile(r"^[A-Z]{2}(\s|$)")


def _script_command(line, in_message, buf, flush_md):
    """Consume dialogue through its terminator, or return the next script command."""
    if in_message:
        if line and not line.startswith(("//", "#")) and not SCRIPT_OP.match(line):
            buf.append(line.rstrip("\\"))
            if line.endswith("\\"):
                flush_md()
            return None
        flush_md()
    if not line or line.startswith(("//", "#", ";")):
        return None
    code = line.split("//", 1)[0].strip()
    return code, code.split()


def _convert_battle_or_start(fname, raw_text, zh_map, encoding, edition, valid_faces, tables=None):
    ex_key = fname.upper() if edition == "mbac" else ""
    ex_boss = {"XNECHAOS04.TXT": 26, "XNECHAOS09.TXT": 27}.get(ex_key)
    damien_right = iter(((8,99),(3,26),(6,70),(4,71),(2,72),(3,73),(9,26),(2,26)))
    cid_map = MBAC_FACE_CID_MAP if edition == "mbac" else REACT_FACE_CID_MAP
    slots = {}
    if edition == "react":
        actor = react_actor(_REACT_STEM_RE.split(fname)[0])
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

    ed_emitted = False
    for raw in raw_text.splitlines():
        s = raw.strip()
        if cur_md is not None and not s and not buf:
            continue
        command = _script_command(s, cur_md is not None, buf, flush_md)
        if command is None:
            continue
        code, parts = command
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
        elif edition == "react" and op == "VP" and len(parts) >= 2:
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
        elif op == "ED":
            out.extend(b"ED\r\n")
            ed_emitted = True
            break
        elif op in {"EF", "BP", "XA", "XC", "END"}:
            if op == "BP" and len(parts) >= 2:
                track = int(parts[1])
                if 71 <= track <= 74:
                    track -= 11 if edition == "react" else 7
                out.extend(f"BP {track}\r\n".encode("ascii"))
            elif op in {"EF", "XA", "XC"}:
                out.extend((code + "\r\n").encode("ascii"))
            elif op == "END":
                out.extend(b"END\r\n")
    flush_md()
    if not ed_emitted:
        out.extend(b"ED\r\n")
    return bytes(out)


def _convert_mbac_ending(fname, raw_text, zh_map, encoding, valid_faces):
    lines = raw_text.splitlines()
    # Use isolated [BGM_095] (mbac_ed.ogg) & [BGM_097] (mbac_ed2.ogg) so MBAC endings never touch AACC [BGM_090/091].
    mbac_ed_bp_map = {"90": "95", "91": "97"}
    first_bp = None
    first_xh_idx = None
    has_pre_xh_md = False
    for idx, raw in enumerate(lines):
        s = raw.strip()
        if s.startswith("BP ") and first_bp is None:
            bp_parts = s.split()
            if len(bp_parts) >= 2:
                bp_val = bp_parts[1]
                first_bp = mbac_ed_bp_map.get(bp_val, bp_val)
        if s.startswith("XH "):
            if first_xh_idx is None:
                first_xh_idx = idx
        if s.startswith("MD ") and first_xh_idx is None:
            has_pre_xh_md = True
        if first_bp is not None and first_xh_idx is not None:
            break
    first_bp = first_bp or "95"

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

    ed_emitted = False
    for idx, raw in enumerate(lines):
        s = raw.strip()
        command = _script_command(s, cur_md is not None, buf, flush_md)
        if command is None:
            continue
        code, parts = command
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
        elif op == "BP" and idx > 15 and len(parts) >= 2:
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
            ed_emitted = True
            break
    flush_md()
    if not ed_emitted:
        out.extend(b"FS 4\r\nED\r\n")
    return bytes(out)


# --- Win Quote Converters & Parser ---


def _convert_mbac_win(fname, raw_text, zh_map, encoding, windemo_dir):
    out = bytearray()
    win_idx = 0
    low_fname = fname.lower()
    for raw in raw_text.splitlines():
        if "\t" not in raw:
            continue
        prefix, rest = raw.split("\t", 1)
        m = _WIN_PREFIX_RE.match(prefix)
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
        if low_fname == "damien_win.txt" and (windemo_dir / f"mbac_damien_v{win_idx:02d}.ogg").exists():
            ogg_name = f"mbac_damien_v{win_idx:02d}"
        elif low_fname == "g_chaos_win.txt" and (windemo_dir / f"mbac_g_chaos_v{win_idx:02d}.ogg").exists():
            ogg_name = f"mbac_g_chaos_v{win_idx:02d}"
        # MBAA.exe 0x4DD32A requires a '<cue>.adx ' token before text; never leave it empty.
        cue = f"{ogg_name}.adx " if (windemo_dir / f"{ogg_name}.ogg").exists() else "silent.adx "
        zh = story.to_fullwidth_dialogue(zh_map[f"{fname}:WIN:{win_idx}"])
        wrapped = story.wrap_win_quote(zh)
        joined = _WIN_BREAK.join(encoding.encode(line) for line in wrapped)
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

    return _WIN_EXPR_RE.sub(replace_expression, data)


def _encode_react_win(entries, encoding):
    lines = []
    for opp, cond, expr, cue, quote in entries:
        text = story.wrap_win_quote(story.to_fullwidth_dialogue(quote))
        prefix = f"{opp:3d} {cond:2d} {expr:2d}\t{cue}.adx ".encode("ascii")
        lines.append(prefix + _WIN_BREAK.join(encoding.encode(line) for line in text))
    return b"\r\n".join([*lines, b"", b"END", b""])


def _parse_win_entries(raw_bytes):
    """Parse compiled *_win.txt bytes into (opp, cond, flag, cue_bytes, text_bytes) entries."""
    entries = []
    for raw in raw_bytes.splitlines():
        s = raw.strip()
        if not s or s == b"END" or s.startswith(b"//") or b"\t" not in raw:
            continue
        pfx, rest = raw.split(b"\t", 1)
        m = _WIN_PREFIX_BYTES_RE.match(pfx)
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
