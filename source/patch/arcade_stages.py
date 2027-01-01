"""Translate legacy arcade route stage numbers to AACC background slots."""

import struct

# At mbacPC.exe 0x4038AB the first DWORD of the 8-byte record at 0x491050
# supplies the BGnn.DAT number. The route and the AC next-stage UI use
# the record index. AACC's BgList uses the DAT number for these slots.
MBAC_STAGE_FILES = (
    0, 13, 1, 6, 7, 2, 3, 5, 25, 9, 24, 255, 27, 21, 255, 16, 17,
    10, 8, 19, 18, 20, 26, 22, 23, 31, 28, 29, 30, 255, 255, 255, 32, 33,
)

# mbacPC.exe 0x41DAA8 reads this table when a route row specifies zero.
MBAC_DEFAULT_STAGES = {
    0: 2, 1: 18, 2: 13, 3: 5, 4: 7, 5: 8, 6: 9, 7: 21, 8: 10, 9: 4,
    10: 17, 11: 3, 12: 1, 13: 6, 14: 23, 15: 16, 16: 0, 17: 12, 18: 15,
    19: 0, 20: 24, 21: 0, 22: 20, 23: 19, 24: 22, 25: 25, 26: 25, 27: 25, 28: 22,
}


def battle_stage(edition, actor, stage):
    if edition == "react":
        # mbr.exe 0x401144 passes the selected stage to the filename formatter.
        return stage
    if edition != "mbac":
        raise ValueError(f"Unsupported edition {edition!r}")
    logical_stage = stage or MBAC_DEFAULT_STAGES[actor]
    if not 0 <= logical_stage < len(MBAC_STAGE_FILES):
        raise ValueError(f"Unsupported AC route stage {logical_stage} for actor {actor}")
    physical_stage = MBAC_STAGE_FILES[logical_stage]
    if physical_stage in (0, 255):
        raise ValueError(f"Unsupported AC route stage {logical_stage} for actor {actor}")
    return physical_stage


def fit_bg07_fog(data):
    # The two Re-ACT animations are centered on the editor canvas (320, 240).
    # MBAACC adds that X offset to the stage anchor during PAT rendering.
    result = bytearray(data)
    pat = struct.unpack_from("<I", data, 20)[0]
    for layer, first in ((3, 0), (4, 20)):
        track = struct.unpack_from("<I", data, 84 + 4 * layer)[0]
        if struct.unpack_from("<I", data, track)[0] != 20:
            raise ValueError("Unexpected BG07 fog animation")
        for n in range(20):
            pattern = struct.unpack_from("<h", data, track + 60 + 132 * n)[0]
            if pattern != first + n:
                raise ValueError("Unexpected BG07 fog frame")
            part = pat + struct.unpack_from("<I", data, pat + 40 + 4 * pattern)[0]
            if struct.unpack_from("<2i", data, part + 36) != (320, 240) or struct.unpack_from("<2i", data, part + 52) != (7500, 7500):
                raise ValueError("Unexpected BG07 fog placement")
            struct.pack_into("<i", result, part + 36, 0)
            struct.pack_into("<i", result, part + 52, 10000)
    return bytes(result)


# Standalone training/VS stage-select slots (68-84):
# (datafile, source_kind, source_rel, bgm_slot, color_val)
# source_kind is "0000.p", "extra", or "arcade_stages".
VARIANT_STAGES = {
    68: ("bg00", "0000.p", "bg/bg00.dat", 68, 0.1),
    69: ("ac28", "arcade_stages", "mbac/bg/bg28.dat", 69, 0.3),
    70: ("ac02", "arcade_stages", "mbac/bg/bg02.dat", 2, None),
    71: ("ac03", "arcade_stages", "mbac/bg/bg03.dat", 3, 0.5),
    72: ("ac05", "arcade_stages", "mbac/bg/bg05.dat", 5, 0.3),
    73: ("ac09", "arcade_stages", "mbac/bg/bg09.dat", 9, 0.1),
    74: ("ac16", "arcade_stages", "mbac/bg/bg16.dat", 16, -0.05),
    75: ("ac17", "arcade_stages", "mbac/bg/bg17.dat", 17, 0.1),
    76: ("ac26", "arcade_stages", "mbac/bg/bg26.dat", 26, None),
    77: ("re01", "arcade_stages", "react/bg/bg01.dat", 1, None),
    78: ("re07", "arcade_stages", "react/bg/bg07.dat", 7, None),
    79: ("re12", "arcade_stages", "react/bg/bg12.dat", 12, -0.05),
    80: ("re16", "arcade_stages", "react/bg/bg16.dat", 16, -0.05),
    81: ("re18", "arcade_stages", "react/bg/bg18.dat", 18, 0.1),
    82: ("bg11_s", "extra", "bg/bg11_s.dat", 11, 0.1),
    83: ("bg15_s", "extra", "bg/bg15_s.dat", 15, 0.1),
    84: ("bg33_s", "extra", "bg/bg33_s.dat", 33, 0.1),
}
VARIANT_BGM_ALIASES = {
    "bgm/bgac28.ogg": "arcade_stages/mbac/bgm/bgmme28.ogg",
}
