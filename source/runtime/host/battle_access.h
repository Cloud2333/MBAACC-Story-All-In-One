#pragma once
// Local vs. online battle-context access predicates shared by host adapters.
#include "../modes/heroine12/host.h"
#include "online_invites.h"

inline namespace mbaacc {

bool localBattleContext(bool allowOnlineCss) noexcept {
    if (customBound.load() || (!allowOnlineCss && online().ownsNativeCss())) {
        return false;
    }
    return gameImage && !battleWord(0x1CA98C) && !battleWord(0x3E9C50) &&
           battleWord(0x3E9C4C) != 1 && !g_vn.menuPaused && !g_vn.battleQueued &&
           !g_vn.battle.active() && !isHeroine12Active() && g_drama.requested < 0 &&
           g_drama.playing < 0 && !g_drama.stageLoading;
}

bool offlineBattleContext() noexcept {
    return localBattleContext(false);
}
} // namespace mbaacc
