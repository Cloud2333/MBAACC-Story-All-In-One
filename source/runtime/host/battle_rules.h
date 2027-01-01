#pragma once
// Authorization gates for expanded local/online rosters, boss modes, and G666 assets.
#include "../modes/boss_rush/host.h"

inline namespace mbaacc {
bool expandedVsReplay() noexcept {
    if (!gameImage || g_localBossOwner != LocalBossOwner::Replay ||
        battleWord(mbaa::rva::battle::kRecording) != 2 ||
        battleWord(mbaa::rva::battle::kMode) != 1 || battleWord(0x3E9BC8) >= 99) {
        return false;
    }
    bool expanded = false;
    for (unsigned side = 0; side < 2; ++side) {
        const DWORD* header = reinterpret_cast<const DWORD*>(gameImage + 0x3E9BDC) + side * 4;
        const auto* f = arcadeFighter(side);
        const DWORD cid = header[1];
        const DWORD moon = header[2];
        const DWORD color = header[3];
        const bool giant = tag::isGiantBossChar(cid);
        if (header[0] > 1 || !tag::isAllowedMoonForChar(cid, moon) ||
            color >= tag::kColorCount || (giant && color) ||
            f[2] != cid || f[5] != moon || f[1] != color) {
            return false;
        }
        expanded |= giant || moon == tag::kEclipseRawMoon;
    }
    return expanded;
}

bool authorizedLocalBattle(bool css) noexcept {
    if (customBound.load()) {
        if (css) {
            return false;
        }
        uint64_t generation{};
        const auto setup = online().activeMatchSetup(&generation);
        return setup && onlineRoster(*setup, generation);
    }
    if (!offlineBattleContext() || g_storyEdition != 0 || isSurvivalActive() ||
        gameImage[0x1C444E] != 0) {
        return false;
    }
    const DWORD mode = battleWord(mbaa::rva::battle::kMode);
    const DWORD recording = battleWord(mbaa::rva::battle::kRecording);
    if (recording == 2) {
        if (css) {
            return false;
        }
        if (isTeamReplayOwned()) {
            return isTeamReplayPlayback() && (mode == team::kTeamBattleMode || mode == 1);
        }
        if (g_tag.replay.browserOwned || g_tag.replay.playbackOwned) {
            return g_tag.replay.playbackOwned && (mode == 0x101 || mode == 1);
        }
        return expandedVsReplay();
    }
    if (isTeamReplayOwned() || g_tag.replay.browserOwned || g_tag.replay.playbackOwned) {
        return false;
    }
    // A WinDemo reselect can rebuild the grid before the session changes phase.
    if (isTagActive()) {
        const bool battle = isTagBattleActive();
        return recording == 1 && (mode == 0x101 || (mode == 1 && battle)) && (css || battle);
    }
    if (isTeamActive()) {
        const bool vsRoute = g_team.vsRoute.load(std::memory_order_acquire);
        return recording == 1 && (mode == team::kTeamBattleMode || (mode == 1 && vsRoute)) &&
               ((css && isTeamCssActive()) || isTeamBattleActive() || vsRoute);
    }
    switch (g_localBossOwner.load()) {
    case LocalBossOwner::Player:
        return mode == 1 && recording == 1;
    case LocalBossOwner::Cpu:
        return mode == 0x11 && recording == 1;
    case LocalBossOwner::CpuPair:
        return mode == 0x12 && recording == 1 && !battleWord(0x1BF840);
    case LocalBossOwner::Training:
        return mode == 0x1010 && !recording;
    default:
        return false;
    }
}

bool isAuthorizedBossCssMode() noexcept {
    if (online().ownsNativeCss() || expansion::cssOwned()) {
        return true;
    }
    return gameImage && battleWord(kVnCurrentScreen) == 20 && authorizedLocalBattle(true);
}

bool isAuthorizedBossPlayMode() noexcept {
    if (special::scenario::world()) {
        return true;
    }
    if (giant_attack::active()) {
        return giant_attack::bossAssets();
    }
    if (!gameImage) {
        return false;
    }
    const DWORD screen = battleWord(kVnCurrentScreen);
    return (screen == 1 || screen == 8 || screen == 5) && authorizedLocalBattle(false);
}

bool isAuthorizedBossAssetRoute() noexcept {
    // Online CSS resolves only grp/c_sel_aa through the private skin route.
    return !online().ownsNativeCss() && (isAuthorizedBossCssMode() || isAuthorizedBossPlayMode());
}

bool isG666Asset(std::string_view key) noexcept {
    // These are the only MBAC dependencies outside the private selection bank.
    if (key.empty()) {
        return false;
    }
    const auto prefix = [key](std::string_view s) noexcept {
        return key.size() >= s.size() && key.compare(0, s.size(), s) == 0;
    };
    const char first = key[0];
    if (first == 'd') {
        return prefix("data/g_chaos.") || prefix("data/g_chaos_");
    }
    if (first == 's') {
        if (prefix("se/battle_se/mbac_g_chaos") || prefix("se/windemo_se/mbac_g_chaos_v")) {
            return true;
        }
    } else if (first != 'g') {
        return false;
    }
    static constexpr std::string_view kG666ExactAssets[] = {
        "grp/c_sel_aa/palette/color_c27.png",
        "grp/cut/cut_2700.dds",
        "grp/cut/cut_2700.png",
        "grp/cut/cut_2701.dds",
        "grp/cut/cut_2701.png",
        "grp/cut/cut_2702.dds",
        "grp/cut/cut_2703.dds",
        "grp/cut/cut_2704.dds",
        "grp/gauge_aa/face/face27_00.png",
        "grp/gauge_aa/face/face27_01.png",
        "grp/vsdemo_aa/vs_color/vs_chcolor27.png",
        "grp/vsdemo_aa/vs_cut/vs_cut27.dds",
        "grp/vsdemo_aa/vs_cut/vs_cut27.png",
        "grp/vsdemo_aa/vs_flash/vs_fl27.dds",
        "grp/vsdemo_aa/vs_flash/vs_fl27.png",
        "grp/vsdemo_aa/vs_name00/vs_name00_27.png",
        "grp/vsdemo_aa/vs_name01/vs_name01_27.png",
        "grp/vsdemo_aa/vs_prf/vs_prf1p_27.png",
        "grp/vsdemo_aa/vs_prf/vs_prf2p_27.png",
        "grp/win_aa/win_chara/win_chara_2700.dds",
        "grp/win_aa/win_chara/win_chara_2700.png",
        "grp/win_aa/win_chara_red/win_charar_2700.dds",
        "grp/win_aa/win_chara_red/win_charar_2700.png",
        "grp/win_aa/win_name/win_name27.dds",
        "grp/win_aa/win_name/win_name27.png",
        "se/windemo_se/mbac_nechaos_v08.ogg",
        "story/st_face/st_face27_00.dds",
    };
    constexpr auto validTable = [](const std::string_view* a, size_t n) noexcept {
        for (size_t i = 0; i < n; ++i) {
            if (a[i].empty() || (a[i][0] != 'g' && a[i][0] != 's')) {
                return false;
            }
            if (i && !(a[i - 1] < a[i])) {
                return false;
            }
        }
        return true;
    };
    static_assert(validTable(kG666ExactAssets, std::size(kG666ExactAssets)));
    return std::binary_search(std::begin(kG666ExactAssets), std::end(kG666ExactAssets), key);
}
} // namespace mbaacc
