#pragma once
// Arcade and Boss Rush mode predicates derived from native battle flags.
#include "../modes/vn/host.h"

inline namespace mbaacc {
bool isArcadeMode() {
    if (!gameImage || g_vn.menuPaused || g_vn.battle.active() || giant_attack::active() ||
        isSurvivalActive() || isTagActive() || isTeamActive()) {
        return false;
    }
    const DWORD mode = mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kMode);
    if (mode == 0x10) {
        return true;
    }
    // Arcade Mode with Story=OFF in Options sets mode=1 (0x5CA794), but keeps 0x5C444E==0xFF
    // and 0x7E9B94==0, whereas VS_PLAYER sets 0x7E9B94==1.
    return mode == 1 && gameImage[0x1C444E] == 0xFF &&
           mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kRecording) == 0;
}

bool inBossRush() {
    return !special::active() && g_storyEdition == boss_rush::edition && isArcadeMode();
}
} // namespace mbaacc
