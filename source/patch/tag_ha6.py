"""Build eleven TAG-only HA6 overrides from Steam 0002.p and MBAC.

Clear PAT 241 in hisui_0/1 so the original Hisui entrance survives the merge.
For six newcomers, reuse dash poses and hurtboxes for PAT 990 (交代登場) and
PAT 262 windup + PAT 37 back jump for a box-free PAT 991 (交代退避).
Only the new movement, air loop and sound cues are emitted with those poses.
Giants use their own movement poses and finite, silent retreat cycles.
"""
from __future__ import annotations

from collections import Counter
from contextlib import nullcontext
import struct
import sys

from asset_io import MOD, sha256_bytes

sys.dont_write_bytecode = True


# --- Strict Hantei6 Validator ---

_VAL_ARITY: dict[bytes, int] = {}
for _vn, _vtags in [
    (0, "AFF1 AFF2 ASS1 ASS2 ASVX AFD1 AFD2 AFD3 AFD4 AFD5 AFD6 AFD7 AFD8 AFD9"),
    (1, "AFDL AFAY AFFE AFJP AFJC AFPR AFHK AFLP AFCT ASCN ASCS ASAA ASMV ASF0 ASF1 ASCT ASMX ATGD ATSU ATKK ATSP ATHS ATHT ATF1 ATBT IFTP EFTP EFNO"),
    (2, "AFGP AFOF AFAL AFZM ATHE ATVV"),
    (5, "ASV0"),
]:
    for _vt in _vtags.split():
        _VAL_ARITY[_vt.encode()] = _vn
_VAL_CAPS = {b"FSNI": b"IF", b"FSNE": b"EF", b"FSNH": b"HR", b"FSNA": b"HA"}
_VAL_STREAMS = {
    b"AFST": (b"AF", b"AFED"), b"ASST": (b"AS", b"ASED"), b"ATST": (b"AT", b"ATED"),
    b"IFST": (b"IF", b"IFED"), b"EFST": (b"EF", b"EFED"),
}
_VAL_VAR = {b"IFPR": 10, b"EFPR": 12, b"ATHV": 3, b"ATGV": 3}


def validate(b: bytes) -> dict[str, int]:
    """Strict structural validation for the emitted Hantei6 subset."""
    p = 0

    def take(n: int) -> bytes:
        nonlocal p
        if p + n > len(b):
            raise ValueError(f"truncated at {p:#x}")
        value = b[p : p + n]
        p += n
        return value

    def u() -> int:
        return int.from_bytes(take(4), "little")

    def expect(condition: bool, label: str) -> None:
        if not condition:
            raise ValueError(f"{label} at {p:#x}")

    expect(take(32) == b"Hantei6DataFile".ljust(32, b"\0"), "header")
    expect(take(4) == b"_STR", "start")
    size = u()
    prior = -1
    totals: Counter[str] = Counter()
    while (tag := take(4)) != b"_END":
        expect(tag == b"PSTR", "pattern start")
        pid = u()
        expect(prior < pid < size, f"pattern {pid}")
        prior = pid
        totals["patterns"] += 1
        declared = None
        seen_patterns: Counter[bytes] = Counter()
        while (tag := take(4)) != b"PEND":
            if tag in (b"PLVL", b"PSTS", b"PFLG"):
                u()
                continue
            if tag == b"PTCN":
                value = take(u())
                expect(value.endswith(b"\0"), f"pattern {pid}: PTCN lacks NUL")
                continue
            if tag == b"PTT2":
                take(u())
                continue
            if tag == b"PDS2":
                expect(declared is None and u() == 32, "PDS2 size")
                declared = tuple(u() for _ in range(8))
                continue
            expect(tag == b"FSTR" and declared is not None, "frame start")
            seen_patterns[b"F"] += 1
            slots: dict[bytes, int] = {}
            used: dict[bytes, set[int]] = {}
            frame_as = 0

            def slot(key: bytes) -> None:
                i = u()
                expect(
                    i < slots.get(key, 0),
                    f"pattern {pid} frame {seen_patterns[b'F'] - 1}: {key.decode()} slot {i} has capacity {slots.get(key, 0)}",
                )
                indices = used.setdefault(key, set())
                expect(i not in indices, "duplicate slot")
                indices.add(i)

            while (tag := take(4)) != b"FEND":
                if tag in _VAL_CAPS:
                    k = _VAL_CAPS[tag]
                    limit = u()
                    expect(k not in slots and 0 < limit <= 255, "capacity")
                    slots[k] = limit
                    continue
                if tag in (b"HRNM", b"HRAT"):
                    slot(b"HR" if tag == b"HRNM" else b"HA")
                    for v in struct.unpack("<4i", take(16)):
                        expect(-32768 <= v <= 32767, "box coordinate")
                    seen_patterns[b"HR"] += 1
                    continue
                expect(tag in _VAL_STREAMS, f"unknown frame tag {tag!r}")
                key, end = _VAL_STREAMS[tag]
                seen_patterns[key] += 1
                frame_as += key == b"AS"
                if key in (b"IF", b"EF"):
                    slot(key)
                while (tag := take(4)) != end:
                    expect(tag.startswith(key), f"expected {key!r}, got {tag!r}")
                    if tag in _VAL_VAR:
                        n = u()
                        expect(n <= _VAL_VAR[tag], f"{tag!r} arity")
                        take(n * 4)
                    else:
                        expect(tag in _VAL_ARITY, f"unknown tag {tag!r}")
                        take(4 * _VAL_ARITY[tag])
            expect(frame_as == 1, f"pattern {pid} frame {seen_patterns[b'F'] - 1}: expected one movement record, got {frame_as}")
            for key, span in slots.items():
                expect(max(used.get(key, ()), default=-1) + 1 == span, "unmatched frame capacity")
        if declared is not None:
            actual = tuple(seen_patterns[k] for k in (b"AF", b"HR", b"EF", b"IF", b"AT", b"AFRT", b"AS", b"F"))
            expect(actual == declared, f"pattern {pid} PDS2 totals {actual} != {declared}")
        totals.update({k.decode(): v for k, v in seen_patterns.items()})
    expect(p == len(b), "trailing bytes")
    return dict(totals)

# --- Hantei6 Binary Parser & Reassembler ---

TAG_IN_PID = 990
TAG_OUT_PID = 991
_TITLE_TAG_IN = "交代登場".encode("cp932")
_TITLE_TAG_OUT = "交代退避".encode("cp932")
# Both stock overlays carry this same 30-frame, four-attack PAT 241.
_HISUI_241_SHA256 = "9a02fa989fb319c3fadf2a4bfa93acb227f72950d0a84a241fbce54e780ccb6b"

# Fixed payload sizes in 32-bit words, MBAA.exe HA6 streams (RVA 0x2FBE8..0x311E0).
_ARITY: dict[bytes, int] = {}
for _n, _tags in [
    (0, "AFF1 AFF2 ASS1 ASS2 ASVX AFD1 AFD2 AFD3 AFD4 AFD5 AFD6 AFD7 AFD8 AFD9 "
        "AFY1 AFY2 AFY3 AFY7 AFY8 AFY9 AFYX ATS1 ATS2 ATS3 ATS4 ATS5 ATS6"),
    (1, "AFDL AFAY AFAX AFAZ AFAN AFFL AFFE AFJP AFJC AFPR AFHK AFLP AFCT AFRT "
        "ASCN ASCS ASAA ASMV ASF0 ASF1 ASF2 ASF3 ASCT ASMX ASDF ASSS ASKV ASYS "
        "ATGD ATSU ATKK ATSP ATHS ATHT ATF1 ATF2 ATBT ATBG ATNG ATGN ATGS ATCA "
        "ATSN ATAT ATKZ ATUH "
        "IFTP EFTP EFNO"),
    (2, "AFGP AFOF AFAL AFZM AFTN ATHE ATVV ATGE ASVA ASVC ASCL ASSE"),
    (3, "AFRG"),
    (5, "ASV0 ASV1"),
    (7, "AST0"),
]:
    for _t in _tags.split():
        _ARITY[_t.encode()] = _n

_AFY_SHORTCUTS = {
    b"AFY7": (0, 7),
    b"AFY8": (0, 8),
    b"AFY9": (0, 9),
    b"AFYX": (0, 10),
    b"AFY1": (0, 11),
    b"AFY2": (0, 12),
    b"AFY3": (0, 13),
}

_CAPS = {b"FSNI", b"FSNE", b"FSNH", b"FSNA", b"ASSM"}
_STREAMS = {
    b"AFST": b"AFED",
    b"ASST": b"ASED",
    b"ATST": b"ATED",
    b"IFST": b"IFED",
    b"EFST": b"EFED",
}
_VAR = {b"IFPR", b"EFPR", b"ATHV", b"ATGV"}


def _u32(v: int) -> bytes:
    return struct.pack("<I", v & 0xFFFFFFFF)


def _i32(v: int) -> bytes:
    return struct.pack("<i", v)


def _word(raw: bytes, p: int) -> int:
    if p + 4 > len(raw):
        raise ValueError(f"Truncated word at {p:#x}")
    return struct.unpack_from("<I", raw, p)[0]


def _pattern_field_end(raw: bytes, p: int, tag: bytes) -> int:
    if tag in (b"PLVL", b"PSTS", b"PFLG", b"PDST"):
        end = p + 4  # Legacy PDST carries only the frame count.
    elif tag == b"PTIT":
        end = p + 32
    elif tag in (b"PTCN", b"PTT2", b"PDS2"):
        end = p + 4 + _word(raw, p)
    else:
        raise ValueError(f"Unknown pattern tag {tag!r} at {p - 4:#x}")
    if end > len(raw):
        raise ValueError(f"Truncated {tag!r} at {p - 4:#x}")
    return end


def _split_ha6(raw: bytes) -> tuple[bytes, int, list[tuple[int, bytes]]]:
    """Split a Hantei6DataFile into (header_32b, table_size, [(pid, raw_pattern_body), ...])."""
    if len(raw) < 40 or raw[:15] != b"Hantei6DataFile" or raw[32:36] != b"_STR":
        raise ValueError("Invalid Hantei6DataFile header")
    header = raw[:32]
    size = struct.unpack_from("<I", raw, 36)[0]
    p = 40
    patterns: list[tuple[int, bytes]] = []
    seen: set[int] = set()
    while p < len(raw):
        tag = raw[p:p + 4]
        p += 4
        if tag == b"_END":
            if p != len(raw):
                raise ValueError("Trailing bytes after _END")
            return header, size, patterns
        if tag != b"PSTR":
            raise ValueError(f"Expected PSTR at {p - 4:#x}, got {tag!r}")
        pid = _word(raw, p)
        if pid >= size:
            raise ValueError(f"PAT {pid} outside table of size {size}")
        if pid in seen:
            raise ValueError(f"Duplicate PAT {pid}")
        seen.add(pid)
        body_start = p + 4
        p = _walk_pattern(raw, body_start)
        patterns.append((pid, raw[body_start:p - 4]))
    raise ValueError("Missing terminal _END")


def _reassemble_ha6(header: bytes, size: int, patterns: list[tuple[int, bytes]]) -> bytes:
    patterns = sorted(patterns, key=lambda kv: kv[0])
    out = bytearray(header)
    out += b"_STR" + _u32(size)
    for pid, body in patterns:
        out += b"PSTR" + _u32(pid) + body + b"PEND"
    out += b"_END"
    return bytes(out)


_AFD_SHORTCUTS = {f"AFD{i}".encode("ascii"): i for i in range(1, 10)}


def _walk_pattern(raw: bytes, p: int, frames: list[dict] | None = None) -> int:
    """Walk to PEND, or to the end of a detached body when extracting frame metadata."""
    box_pool: list[tuple[int, int, int, int]] = []
    while p < len(raw):
        tag = raw[p:p + 4]
        p += 4
        if tag == b"PEND" and frames is None:
            return p
        if tag != b"FSTR":
            p = _pattern_field_end(raw, p, tag)
            continue

        fr = None if frames is None else {
            "sprite": 0, "group": 0, "dur": 0, "ox": 0, "oy": 0, "hurt": [],
        }
        while True:
            if p + 4 > len(raw):
                raise ValueError(f"Truncated frame at {p:#x}")
            ft = raw[p:p + 4]
            p += 4
            if ft == b"FEND":
                break
            if ft in _CAPS:
                if p + 4 > len(raw):
                    raise ValueError(f"Truncated {ft!r} at {p - 4:#x}")
                p += 4
            elif ft in (b"HRNM", b"HRAT"):
                if p + 20 > len(raw):
                    raise ValueError(f"Truncated {ft!r} at {p - 4:#x}")
                if fr is not None:
                    # Both allocate from one pool (0x31B25 / 0x31C9F).
                    box = struct.unpack_from("<4i", raw, p + 4)
                    box_pool.append(box)
                    if ft == b"HRNM":
                        fr["hurt"].append((_word(raw, p), box))
                p += 20
            elif ft in (b"HRNS", b"HRAS"):
                if p + 8 > len(raw):
                    raise ValueError(f"Truncated {ft!r} at {p - 4:#x}")
                if fr is not None and ft == b"HRNS":
                    pool_idx = _word(raw, p + 4)
                    if pool_idx >= len(box_pool):
                        raise ValueError(f"Invalid HRNS index {pool_idx} at {p - 4:#x}")
                    fr["hurt"].append((_word(raw, p), box_pool[pool_idx]))
                p += 8
            elif ft in _STREAMS:
                if ft in (b"IFST", b"EFST"):
                    if p + 4 > len(raw):
                        raise ValueError(f"Truncated {ft!r} at {p - 4:#x}")
                    p += 4
                p = _walk_stream(raw, p, _STREAMS[ft], fr)
            else:
                raise ValueError(f"Unknown frame tag {ft!r} at {p - 4:#x}")
        if frames is not None:
            frames.append(fr)
    if frames is None or p != len(raw):
        raise ValueError(f"Truncated pattern at {p:#x}")
    return p


def _walk_stream(raw: bytes, p: int, end_tag: bytes, fr: dict | None) -> int:
    while True:
        if p + 4 > len(raw):
            raise ValueError(f"Truncated stream before {end_tag!r} at {p:#x}")
        tag = raw[p:p + 4]
        p += 4
        if tag == end_tag:
            return p
        if tag in _VAR:
            end = p + 4 + 4 * _word(raw, p)
            if end > len(raw):
                raise ValueError(f"Truncated {tag!r} at {p - 4:#x}")
            p = end
            continue
        if tag not in _ARITY:
            raise ValueError(f"Unknown stream tag {tag!r} at {p - 4:#x}")
        end = p + 4 * _ARITY[tag]
        if end > len(raw):
            raise ValueError(f"Truncated {tag!r} at {p - 4:#x}")
        if fr is not None:
            if tag == b"AFGP":
                fr["group"], fr["sprite"] = struct.unpack_from("<2i", raw, p)
            elif tag == b"AFDL":
                fr["dur"] = _word(raw, p)
            elif tag in _AFD_SHORTCUTS:
                fr["dur"] = _AFD_SHORTCUTS[tag]
            elif tag == b"AFOF":
                fr["ox"], fr["oy"] = struct.unpack_from("<2i", raw, p)
            elif tag in _AFY_SHORTCUTS:
                fr["ox"], fr["oy"] = _AFY_SHORTCUTS[tag]
        p = end


def _parse_pattern_frames(body: bytes) -> list[dict]:
    frames: list[dict] = []
    _walk_pattern(body, 0, frames)
    return frames


# --- Frame & Pattern Synthesizers ---


def _build_frame(
    sprite: int,
    dur: int,
    ox: int,
    oy: int,
    *,
    group: int = 0,
    ani_type: int = 1,
    af_jp: int | None = None,
    as_st: int = 0,
    as_vx: bool = False,
    as_v0: tuple[int, int, int, int, int] | None = None,
    as_f0: int | None = None,
    as_mv: int | None = None,
    hurt: list[tuple[int, tuple[int, int, int, int]]] | None = None,
    effects: list[tuple[int, int, list[int]]] | None = None,
) -> tuple[bytes, Counter]:
    """Emit a single strictly valid FSTR..FEND block and its PDS2 counts."""
    counts = Counter()
    b = bytearray()
    b += b"FSTR"
    counts[b"F"] += 1

    # AFST (strictly standard check_boss_ha6 tags: AFGP, AFOF, AFDL, AFF1/AFF2, AFJP)
    b += b"AFST"
    b += b"AFGP" + _i32(group) + _i32(sprite)
    if ox != 0 or oy != 0:
        b += b"AFOF" + _i32(ox) + _i32(oy)
    b += b"AFDL" + _u32(dur)
    if ani_type == 1:
        b += b"AFF1"
    elif ani_type == 2:
        b += b"AFF2"
    if af_jp is not None:
        b += b"AFJP" + _i32(af_jp)
    b += b"AFED"
    counts[b"AF"] += 1

    # ASST (exactly one movement record per frame)
    b += b"ASST"
    if as_v0 is not None:
        b += b"ASV0" + struct.pack("<5i", *as_v0)
    elif as_vx:
        b += b"ASVX"
    if as_st == 1:
        b += b"ASS1"
    elif as_st == 2:
        b += b"ASS2"
    if as_mv is not None:
        b += b"ASMV" + _u32(as_mv)
    if as_f0 is not None:
        b += b"ASF0" + _u32(as_f0)
    b += b"ASED"
    counts[b"AS"] += 1

    # Hurtboxes (only on Tag-In; preserve original hurtbox slot semantics; Tag-Out has 0 boxes)
    if hurt:
        b += b"FSNH" + _u32(max(slot for slot, _ in hurt) + 1)
        for slot, box in hurt:
            b += b"HRNM" + _u32(slot) + struct.pack("<4i", *box)
            counts[b"HR"] += 1

    # Effects (SFX only: EFTP=9, EFNO=0, EFPR=[seId])
    if effects:
        b += b"FSNE" + _u32(len(effects))
        for idx, (eftp, efno, efpr) in enumerate(effects):
            b += b"EFST" + _u32(idx)
            b += b"EFTP" + _u32(eftp)
            b += b"EFNO" + _u32(efno)
            if efpr:
                b += b"EFPR" + _u32(len(efpr)) + struct.pack(f"<{len(efpr)}i", *efpr)
            b += b"EFED"
            counts[b"EF"] += 1

    b += b"FEND"
    return bytes(b), counts


def _build_pattern_body(title_sjis: bytes, built_frames: list[tuple[bytes, Counter]]) -> bytes:
    totals = Counter()
    for _, c in built_frames:
        totals.update(c)
    pds2 = struct.pack(
        "<8I",
        totals[b"AF"],
        totals[b"HR"],
        totals[b"EF"],
        totals[b"IF"],
        totals[b"AT"],
        totals[b"AFRT"],
        totals[b"AS"],
        totals[b"F"],
    )
    padded_title = title_sjis[:31].ljust(32, b"\x00")
    out = bytearray()
    out += b"PTT2" + _u32(32) + padded_title
    out += b"PDS2" + _u32(32) + pds2
    for fb, _ in built_frames:
        out += fb
    return bytes(out)


# Zero-based, half-open slices from Steam 0002.p. The dash loop closers for
# p_ciel (3), roa (6) and p_arc (11) repeat the first run pose. p_arc 12 is 201_06.
# (dash PAT, launch, run, brake, repeats, PAT 37 pre-jump indices, air end,
#  loop offset from takeoff, landing PAT or remaining PAT 37 frames)
_NEWCOMER_SPECS = {
    "p_ciel":  (60, 0, (1, 3),  (4, 6),   4, (0, 1),       11,  1, 21),
    "s_akiha": (60, 4, (5, 9),  (9, 15),  2, (0, 1, 2, 3), 16,  9, None),
    "ries":    (70, 1, (2, 11), (11, 16), 1, (0, 1, 2),    18, 13, None),
    "roa":     (46, 1, (2, 6),  (7, 12),  2, (0, 1, 2),    17, 11, None),
    # Ryougi's PAT 37 frame 2 jumps directly to frame 4 (AFF2, AFJP=4).
    "ryougi":  (60, 3, (4, 12), (12, 17), 1, (0, 1, 2, 4), 21, 13, None),
    "p_arc":   (60, 0, (1, 11), (13, 15), 1, (0, 1),       12,  3, 21),
}


def _synthesize_newcomer_patterns(name: str, pat_map: dict[int, bytes]) -> tuple[bytes, bytes]:
    (dash_pid, dash_start, (run_s, run_e), (brk_s, brk_e), run_reps,
     pre_jump, air_end, loop_rel, land_pat) = _NEWCOMER_SPECS[name]

    def source(pid: int) -> list[dict]:
        frames = _parse_pattern_frames(pat_map.get(pid, b""))
        if not frames:
            raise ValueError(f"{name}: missing or empty source PAT {pid}")
        return frames

    dash_frames = source(dash_pid)
    spark_frames = source(262)
    jump_frames = source(37)
    if not (0 <= dash_start < run_s < run_e <= brk_s < brk_e <= len(dash_frames) and run_reps > 0):
        raise ValueError(f"{name}: invalid dash slices in PAT {dash_pid} ({len(dash_frames)} frames)")
    if not pre_jump or any(i < 0 or i >= len(jump_frames) for i in pre_jump):
        raise ValueError(f"{name}: invalid PAT 37 pre-jump indices")
    air_start = pre_jump[-1] + 1
    if not (air_start < air_end <= len(jump_frames)):
        raise ValueError(f"{name}: invalid PAT 37 air slice ({len(jump_frames)} frames)")
    if not 0 < loop_rel < air_end - air_start:
        raise ValueError(f"{name}: air loop must target an airborne frame after takeoff")
    land_frames = source(land_pat) if land_pat is not None else jump_frames[air_end:]
    if not land_frames:
        raise ValueError(f"{name}: missing landing frames in PAT 37")

    # ---- PAT 990: 交代登場 (Tag-In: high-speed forward sprint + brake into combat stance) ----
    in_built: list[tuple[bytes, Counter]] = []
    in_built.append(_build_frame(
        **dash_frames[dash_start],
        as_v0=(17, 2500, 0, 0, 0), as_f0=4,
        effects=[(9, 0, [28])],
    ))
    run_slice = dash_frames[run_s:run_e]
    for _ in range(run_reps):
        for fr in run_slice:
            in_built.append(_build_frame(**fr, as_mv=1, as_f0=5))
    brk_slice = dash_frames[brk_s:brk_e]
    for idx, fr in enumerate(brk_slice):
        is_first = (idx == 0)
        is_last = (idx + 1 == len(brk_slice))
        in_built.append(_build_frame(
            **fr,
            ani_type=0 if is_last else 1,
            as_v0=(17, 512, 0, -24, 0) if is_first else None,
            as_vx=(not is_first) and (idx >= len(brk_slice) - 2),
            effects=[(9, 0, [29])] if is_first else None,
        ))
    tag_in_body = _build_pattern_body(_TITLE_TAG_IN, in_built)

    # ---- PAT 991: 交代退避 (Tag-Out: PAT 262 windup + PAT 37 Back-Jump vx=-5000, vy=-2000) ----
    out_built: list[tuple[bytes, Counter]] = []
    # Windup and pre-jump use the same stationary, box-free state.
    for fr in spark_frames + [jump_frames[i] for i in pre_jump]:
        out_built.append(_build_frame(
            fr["sprite"], fr["dur"], fr["ox"], fr["oy"], group=fr["group"],
            as_vx=True, as_f0=2,
        ))
    # The air loop must skip the one-shot takeoff velocity and sound.
    air_slice = jump_frames[air_start:air_end]
    loop_target = len(out_built) + loop_rel
    for idx, fr in enumerate(air_slice):
        is_first = (idx == 0)
        is_last = (idx + 1 == len(air_slice))
        out_built.append(_build_frame(
            fr["sprite"], fr["dur"], fr["ox"], fr["oy"], group=fr["group"],
            ani_type=2 if is_last else 1,
            af_jp=loop_target if is_last else None,
            as_st=1,
            as_v0=(17, -5000, -2000, 0, 0) if is_first else None,
            effects=[(9, 0, [40])] if is_first else None,
        ))
    # Keep the complete landing recovery, including the last standing pose.
    for idx, fr in enumerate(land_frames):
        is_last = (idx + 1 == len(land_frames))
        out_built.append(_build_frame(
            fr["sprite"], fr["dur"], fr["ox"], fr["oy"], group=fr["group"],
            ani_type=0 if is_last else 1,
            as_vx=True,
        ))
    tag_out_body = _build_pattern_body(_TITLE_TAG_OUT, out_built)
    return tag_in_body, tag_out_body


def _validate_synth_patterns(header: bytes, size: int, pats: list[tuple[int, bytes]]) -> None:
    """Validate synthesized patterns strictly through validate()."""
    validate(_reassemble_ha6(header, size, pats))


# --- Giant Boss Repair & TAG Override Builder ---


# Pin the sources used to choose the movement slices, including the repaired
# MBAC conversion. Steam 0002.p contains no g_chaos.ha6.
_GIANTS = {
    "g_akiha": ("10fcee210a23dec569590491072cb94f3e1e00979dc54d470b33cfa3b0e9095c", 10, 11),
    "g_chaos": ("6b3b973afaf96214226d21b9796937638b737e07deed9f87882775290fca4a59", 10, 11),
    "hermes":  ("2f99207e37cfb736ac093795e23cbcd88e151d3c1c8daa22853bfe5cfe703cc7", 70, 71),
}
_KO_BURST = b"EFTP" + _u32(11) + b"EFNO" + _u32(110) + b"EFPR" + _u32(4)
_BAD_SPREAD = _KO_BURST + struct.pack("<4i", -78, -144, -38, -104)
_FIXED_SPREAD = _KO_BURST + struct.pack("<4i", -78, -144, 90, 120)


def fixed_g_chaos(raw: bytes) -> bytes:
    """Accept either the original converter output or the repaired release payload."""
    if raw.count(_BAD_SPREAD) == 1 and _FIXED_SPREAD not in raw:
        raw = raw.replace(_BAD_SPREAD, _FIXED_SPREAD, 1)
    if raw.count(_FIXED_SPREAD) != 1 or _BAD_SPREAD in raw:
        raise ValueError("Expected exactly one repaired G666 KO spread")
    frames = dict(_split_ha6(raw)[2])[109].split(b"FSTR")
    if len(frames) != 4 or _FIXED_SPREAD not in frames[2]:
        raise ValueError("G666 KO spread outside PAT 109 F1")
    return raw


def _synthesize_giant_patterns(name: str, pats: dict[int, bytes]) -> tuple[bytes, bytes]:
    _, forward, backward = _GIANTS[name]
    run = _parse_pattern_frames(pats[forward])
    retreat = _parse_pattern_frames(pats[backward])
    stand = _parse_pattern_frames(pats[0])[0]
    for pose in [*run, *retreat, stand]:
        if pose["group"] != 1 or pose["sprite"] < 0 or not pose["hurt"]:
            raise ValueError(f"{name}: invalid movement pose {pose}")
        for _, (x0, y0, x1, y1) in pose["hurt"]:
            if x1 <= x0 or y1 <= y0:
                raise ValueError(f"{name}: invalid movement box {pose}")

    # Preserve only the sprite, offset and resolved HRNM/HRNS boxes. In
    # particular do not copy the native walk events or stance branches.
    entering = []
    for i, pose in enumerate(run):
        brake = i == len(run) - 1
        entering.append(_build_frame(
            **dict(pose, dur=4 if brake else max(2, 16 // (len(run) - 1))),
            as_v0=(17, 768, 0, -192, 0) if brake else (17, 2500, 0, 0, 0) if i == 0 else None,
        ))
    entering.append(_build_frame(**dict(stand, dur=3), as_vx=True, ani_type=0))

    # Unroll three short air cycles. A native backward AFJP without a
    # landing transition would strand the two giants without normal jumps.
    # Takeoff occurs once. At 150 acceleration the arc returns in ~28 ticks,
    # well before the TAG retreat timeout even if the wall test never fires.
    if name == "g_akiha":
        cycle = [retreat[i] for i in (0, 1, 0)]
    elif name == "g_chaos":
        cycle = retreat[1:4]
    else:
        cycle = retreat[2:5]
    leaving = []
    for i, pose in enumerate([retreat[0], *cycle * 3]):
        leaving.append(_build_frame(
            **dict(pose, hurt=None, dur=2 if i == 0 else 3), as_st=1,
            as_v0=(17, -5000, -2100, 0, 150) if i == 0 else None,
        ))
    for i, pose in enumerate((retreat[-2], stand)):
        leaving.append(_build_frame(**dict(pose, hurt=None, dur=3), as_vx=True, ani_type=1-i))
    return (_build_pattern_body(_TITLE_TAG_IN, entering),
            _build_pattern_body(_TITLE_TAG_OUT, leaving))


def _replace_patterns(leaf, header, size, patterns, replacements):
    # Remove occupied empty slots before adding the new bodies. The MBAC
    # table is sparse and the two Hisui overlays intentionally clear 241.
    _validate_synth_patterns(header, size, list(replacements.items()))
    keep = [(pid, body) for pid, body in patterns if pid not in replacements]
    expected = sorted(keep + list(replacements.items()))
    patched = _reassemble_ha6(header, size, expected)
    if _split_ha6(patched) != (header, size, expected):
        raise ValueError(f"PAT round-trip mismatch in {leaf}")
    return patched


def build_tag_ha6_overrides(pack_0002, g_chaos: bytes | None = None) -> dict[str, bytes]:
    """Return {leaf: bytes}. Optional G666 input lets the offline builder use staged MBAC."""
    out: dict[str, bytes] = {}
    reader_ctx = pack_0002.batch_reader() if hasattr(pack_0002, "batch_reader") else nullcontext(pack_0002.read)
    with reader_ctx as read_0002:
        # 1. Clear the 4-hitbox clobber on PAT 241 in hisui_0.ha6 & hisui_1.ha6
        for leaf in ("hisui_0.ha6", "hisui_1.ha6"):
            raw = read_0002(f"data/{leaf}")
            header, size, patterns = _split_ha6(raw)
            body_241 = next((body for pid, body in patterns if pid == 241), None)
            if not body_241 or sha256_bytes(body_241) != _HISUI_241_SHA256:
                raise ValueError(f"Expected PAT 241 clobber in stock data/{leaf}")
            out[leaf] = _replace_patterns(leaf, header, size, patterns, {241: b""})

        # 2. Synthesize PAT 990/991 for the six newcomers and three giant bosses.
        if g_chaos is None:
            g_chaos = (MOD / "extra/data/g_chaos.ha6").read_bytes()
        for name in (*_NEWCOMER_SPECS, *_GIANTS):
            leaf = f"{name}.ha6"
            is_giant = name in _GIANTS
            raw = fixed_g_chaos(g_chaos) if name == "g_chaos" else read_0002(f"data/{leaf}")
            if is_giant and sha256_bytes(raw) != _GIANTS[name][0]:
                raise ValueError(f"Unexpected giant HA6 source: {leaf}")
            header, size, patterns = _split_ha6(raw)
            pat_map = dict(patterns)
            for free_pid in (TAG_IN_PID, TAG_OUT_PID):
                if free_pid in pat_map and pat_map[free_pid]:
                    raise ValueError(f"Unexpected non-empty PAT {free_pid} in stock data/{leaf}")
            synth = _synthesize_giant_patterns if is_giant else _synthesize_newcomer_patterns
            incoming, outgoing = synth(name, pat_map)
            out[leaf] = _replace_patterns(leaf, header, size, patterns,
                                          {TAG_IN_PID: incoming, TAG_OUT_PID: outgoing})
            if name == "g_chaos" and fixed_g_chaos(out[leaf]) != out[leaf]:
                raise ValueError("TAG assembly lost the repaired G666 KO spread")

    return out
