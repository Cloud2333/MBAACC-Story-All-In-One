#pragma once
// Survival battle inline-call trampolines: stage HUD index, damage-scale mode,
// and damage-scale wins count (reads g_survivalBattleFlag / g_survivalBattleWins).
#include "../../modes/survival/battle.h"

inline namespace mbaacc {
__declspec(naked) void survivalStageHudIndexHook() {
    __asm {
        cmp dword ptr [g_survivalBattleFlag], 0
        jne use_survival_stage
        mov esi, dword ptr [gameImage]
        mov esi, dword ptr [esi + eax + 3D5EE0h]
        ret
    use_survival_stage:
        mov esi, dword ptr [g_survivalBattleWins]
        cmp esi, 98
        jbe stage_ok
        mov esi, 98
    stage_ok:
        ret
    }
}

__declspec(naked) void survivalDamageScaleModeHook() {
    __asm {
        cmp dword ptr [g_survivalBattleFlag], 0
        jne use_survival_mode
        mov eax, dword ptr [gameImage]
        mov eax, dword ptr [eax + 1CA794h]
        ret
    use_survival_mode:
        mov eax, 30h
        ret
    }
}

__declspec(naked) void survivalDamageScaleWinsHook() {
    __asm {
        cmp dword ptr [g_survivalBattleFlag], 0
        jne use_survival_wins
        mov edx, dword ptr [gameImage]
        mov edx, dword ptr [edx + eax + 3D5EE0h]
        ret
    use_survival_wins:
        mov edx, dword ptr [g_survivalBattleWins]
        ret
    }
}

} // namespace mbaacc
