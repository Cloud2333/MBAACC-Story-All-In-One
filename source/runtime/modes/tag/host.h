#pragma once
// TAG BATTLE host-level hooks: Command List active-slot redirection, WinDemo portrait/quote safety,
// and Pause/CSS transition teardown.
#include "../survival/session.h"
#include "hud.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Command List & WinDemo Hooks
// ---------------------------------------------------------------------------

int __fastcall tagCmdListOpenHook(DWORD port) {
    if (g_teamCircuit) {
        return teamCommandList(port);
    }
    const auto orig = reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + kTagCmdListOpenTarget);
    if (!isTagBattleActive()) {
        return orig(port);
    }
    DWORD savedCid[2], savedMoon[2];
    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* cfg = tagSlotCfg(t);
        savedCid[t] = cfg[2];
        savedMoon[t] = cfg[5];
        const uint32_t activeSlot = tagTeamInfo(t)[0] & 3u;
        cfg[2] = tagSlotChar(activeSlot);
        cfg[5] = tagSlotMoon(activeSlot);
    }
    const int ret = orig(port);
    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* cfg = tagSlotCfg(t);
        cfg[2] = savedCid[t];
        cfg[5] = savedMoon[t];
    }
    return ret;
}

// Route ALL TAG WinDemo Setup calls (normal win + draw) through Mode 1 so stock 0x092940 bypasses
// 0x0DB2A0 (NULL deref after 0x06F0E0 frees all 4 slots!) and loads the active winner's VS dialogue cleanly!
bool handleTagWinDemoSetup(void* winDemo) noexcept {
    if (!isTagBattleActive()) {
        return false;
    }
    auto& modeWord = mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode);
    // 0x0CDDF8 indexes the defeated main even when their partner finished the match.
    const BYTE winner = gameImage[0x1BB6A1];
    if (winner < 2u) {
        const uint32_t winSlot = tagTeamInfo(winner)[0] & 3u;
        const uint32_t loseSlot = tagTeamInfo(winner ^ 1u)[0] & 3u;
        gameImage[0x1C441C] = static_cast<BYTE>(tagSlotChar(winSlot));
        gameImage[0x1C5106] = static_cast<BYTE>(tagSlotChar(loseSlot));
    }
    BYTE* demo = static_cast<BYTE*>(winDemo);
    auto& quoteIdx = *reinterpret_cast<DWORD*>(demo + 0x5C);
    if (*reinterpret_cast<const DWORD*>(demo + 0x4C) && quoteIdx >= 100u) {
        quoteIdx = 0u;
    }

    const DWORD savedMode = modeWord;
    modeWord = 1u;
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoSetupTarget)(winDemo);
    modeWord = savedMode;
    return true;
}

// The result quote can belong to a different teammate. Only request
// st_face variants present in the local character bank for the actual winner.
inline WORD soloWinExpression(uint32_t cid, DWORD& quote) noexcept {
    const auto count = (std::min)(i18n::readUnaligned<DWORD>(gameImage + 0x3DC490), 100ul);
    if (quote >= count) {
        quote = 0;
    }
    if (!count || cid == 27u) {
        return 0;
    }
    const WORD expr = i18n::readUnaligned<WORD>(gameImage + 0x3DC498 + quote * 0x226);
    return (cid == 16u && expr > 0u) || (cid == 32u && expr > 1u) ? 0 : expr;
}

// Called BEFORE stock 0x092D20 so 0x0DD7A0 loads the currently controlled winning fighter's portrait/expression!
void onTagWinDemoInit(BYTE* winDemo) noexcept {
    const BYTE winner = gameImage[0x1BB6A1];
    if (winner >= 2u) {
        return;
    }
    auto& quoteIdx = *reinterpret_cast<DWORD*>(winDemo + 0x5C);
    const uint32_t cid = tagSlotChar(tagTeamInfo(winner)[0] & 3u);
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC310) = activeTagSideIsCpu(winner) ? 2u : winner;
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC314) = cid;
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC318) = soloWinExpression(cid, quoteIdx);
}

// ---------------------------------------------------------------------------
// Pause & CSS Entry Transitions
// ---------------------------------------------------------------------------

void onTagPauseCharaSelect() noexcept {
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) {
        return;
    }
    g_tag.session.phase = tag::Phase::Css;
    g_tag.resetBattleInput();
    syncTagPodFlags();
    restoreHostBattleRules();
    releaseTagBezels();
    tagNameHudReleaseAll();
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kStockMaxHp;
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x101u;
    syncTagSuddenDeathFlag();
}

void onTagCssEnter() noexcept {
    if (!isTagActive()) {
        return;
    }
    if (isTagBattleActive()) {
        onTagPauseCharaSelect();
    }
    configureTagCssCursors(false);
}
} // namespace mbaacc
