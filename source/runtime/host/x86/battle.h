#pragma once
// Boss Rush / Survival damage-scaling mode trampoline (kSurvivalDamageScaleModeSite):
// returns mode 0 when Boss Rush bypass is active, otherwise chains to Survival.
#include "survival_battle.h"
#include "resume.h"
#include "../../modes/boss_rush/host.h"

inline namespace mbaacc {
__declspec(naked) void localDamageScaleMode() {
    __asm {
        cmp dword ptr [g_survivalBattleFlag], 0
        jne original
        mov eax, dword ptr [rushBypass]
        cmp byte ptr [eax], 0
        je original
        xor eax, eax
        ret
    original:
        jmp survivalDamageScaleModeHook
    }
}

} // namespace mbaacc
