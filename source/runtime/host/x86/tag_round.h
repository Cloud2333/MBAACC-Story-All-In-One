#pragma once
// TAG round-state trampolines: Heat/Blood Heat heal (kTagHeatHealCalls) and
// gauge ratio clamp to 1.0f (kTagGaugeRatioCalls).
#include "../../modes/tag/round.h"

inline namespace mbaacc {
__declspec(naked) void tagHeatHealHook() {
    __asm {
        push ecx
        call tagHeatHealImpl
        pop ecx
        ret
    }
}

__declspec(naked) void tagGaugeRatioHook() {
    __asm {
        mov eax, gameImage
        add eax, kTagGaugeRatioTarget
        call eax
        cmp dword ptr [g_tagBattleFlag], 0
        je ratio_done
        minss xmm0, dword ptr [kTagOneFloat]
    ratio_done:
        ret
    }
}

} // namespace mbaacc
