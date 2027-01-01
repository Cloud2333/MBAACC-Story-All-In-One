#pragma once
// Locale-switch readiness checks and D3D9 device-loss retirement across runtime modes.
#include "online_invites.h"
#include "../modes/heroine12/host.h"
#include "../modes/arcade/edition_ui.h"
#include "../i18n/lifecycle.h"

namespace training {
void onDeviceLost() noexcept;
}

inline namespace mbaacc {
void releaseCss() noexcept {
    auto& t = edition_ui::g_cssTex;
    for (auto tex : {t.mbacBg00, t.mbacBg01, t.mbacBg02, t.mbacBg03, t.mbacBg04, t.mbacSel00,
                     t.reactTitleBg}) {
        if (tex) {
            i18n::freeTexture(tex);
        }
    }
    t = {};
}

bool modesAllowSwitch() noexcept {
    using i18n::localeFailure;
    if (g_vn.menuPaused) {
        return localeFailure("begin.vnMenuPaused");
    }
    if (g_vn.battle.active()) {
        return localeFailure("begin.vnBattle");
    }
    if (g_vn.battleQueued) {
        return localeFailure("begin.vnBattleQueued");
    }
    if (isHeroine12Active()) {
        return localeFailure("begin.heroine12");
    }
    if (g_drama.requested >= 0) {
        return localeFailure("begin.dramaRequested");
    }
    if (g_drama.playing >= 0) {
        return localeFailure("begin.dramaPlaying");
    }
    if (g_drama.stageLoading) {
        return localeFailure("begin.dramaLoading");
    }
    if (isSurvivalActive() || isSurvivalRankingActive()) {
        return localeFailure("begin.survival");
    }
    if (isTagActive() || isTagReplayOwned()) {
        return localeFailure("begin.tag");
    }
    if (isTeamActive() || isTeamReplayOwned()) {
        return localeFailure("begin.team");
    }
    if (online().active()) {
        return localeFailure("begin.online");
    }
    return true;
}

bool exclusiveMenuActive() noexcept {
    return special::active() || giant_attack::active();
}

void retireModeDevices() noexcept {
    mbaa::releaseOwners(
        [] {
            online().onD3dBeforeReset();
        },
        seasonal_menu::releaseTextures, special::lost, teamDeviceLost, releaseMenuSprites,
        training::onDeviceLost);
}

void recoverModeDevices() noexcept {
    online().onD3dAfterReset();
}
} // namespace mbaacc
