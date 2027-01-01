#pragma once
// TEAM BATTLE Character Select (CSS), 4-slot commitment, and per-slot CPF loading.
#include "../drama/host.h"
#include "menu.h"
#include "../tag/css.h"

inline namespace mbaacc {
// One cache per side for simultaneous choices. When the other team is CPU-only,
// the native 081FD0 handoff reuses cache zero, with its own physical owner.
bool teamSerialCss() noexcept {
    return g_team.session.baseControls[1].cpu;
}

void teamBeginCssPhase() noexcept {
    releaseTeamRounds();
    gameRef(0x3E9C40) = 0;
    g_team.host.restoreRules();
    g_team.result = g_team.committed = false;
    g_team.session.beginCss(g_team.menuPort);
    g_team.session.activeBattleConfig = g_team.session.config;
    resetTeamRound();
    gameRef(mbaa::rva::battle::kMode) = team::kTeamBattleMode;
    gameRef(mbaa::rva::battle::kRecording) = 1;
    gameRef(0x3E9B90) = 0;
    g_team.waitRelease[0] = g_team.waitRelease[1] = true;
    publishTeamFlags();
}

void beginTeamFromMenu(unsigned port, bool replay) noexcept {
    if (g_vn.menuPaused || g_vn.battle.active() || g_vn.battleQueued || isHeroine12Active() ||
        g_drama.requested >= 0 || g_drama.playing >= 0 || gameRef(0x3E9C50) == 1) {
        return;
    }
    tickTeamMenu(isTeamMenuPageActive());
    abortSurvivalSession();
    abortTagReplayAll(false);
    abortTeamSession(false);
    setStoryEdition(0);
    vsSelected = false;
    g_team.returnToMenu = false;
    g_team.menuPort = port & 1;
    g_team.host.save();
    std::fill_n(g_team.assigned, 4, 0);
    std::fill_n(g_team.xUsers, 16, -1);
    if (replay) {
        g_team.session.phase = team::TeamPhase::ReplayBrowser;
        g_team.session.replayOwned = true;
        g_team.replayOwned = true;
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x0840E0)(g_team.menuPort);
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        return;
    }
    const auto matchup = static_cast<team::TeamMatchup>(g_team.session.config.matchup);
    if (matchup == team::TeamMatchup::CpuVsCpu) {
        reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage + 0x084020)(g_team.menuPort, 0);
    } else if (matchup == team::TeamMatchup::OnePvsCpu || matchup == team::TeamMatchup::CoopVsCpu) {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083FC0)(g_team.menuPort);
    } else {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083F60)(g_team.menuPort);
    }
    teamBeginCssPhase();
    gameRef(kVnCurrentScreen) = 20;
    gameImage[kVnMenuInitFlag] = 1;
}

void configureTeamCss(bool stageCancel) noexcept {
    auto& s = g_team.session;
    if (!stageCancel) {
        teamBeginCssPhase();
    } else {
        team_outline::invalidateGeneration();
    }
    g_team.committed = false;
    const bool serial = teamSerialCss();
    const bool keepSide0 = stageCancel && serial && s.cssStep[0] == 2 &&
                           s.picks[0][0].isReady() && s.picks[0][1].isReady();
    for (unsigned t = 0; t != 2; ++t) {
        DWORD* cur = tagCssCursor(t);
        DWORD* cfg = tagSlotCfg(t);
        const bool keep = keepSide0 && !t;
        cfg[0] = s.baseControls[t].cpu;
        cfg[4] = t;
        cfg[6] = keep;
        cfg[7] = 100;
        cur[1] = keep ? 5 : 0;
        cur[2] = !serial ? t : (!t || keepSide0 ? 0 : MAXDWORD);
        cur[3] = keepSide0 && t ? 0 : MAXDWORD;
        gameRef(0x3B44B0 + 4 * t) = !serial || !t;
        if (stageCancel && !keep && s.cssStep[t] == 2) {
            s.cancelCssPick(t);
        }
        resetTagMoonWheel(t, !stageCancel);
        repairTagCssCursor(t);
        g_team.waitRelease[t] = true;
    }
}

const BYTE* __fastcall teamCssRepeat(unsigned cache) noexcept {
    static constexpr BYTE neutral[0x2C]{};
    const auto* input = gameRef<BYTE*>(mbaa::rva::input::kManager);
    if (!input || cache > 1) {
        return neutral + 0x22;
    }
    const auto& s = g_team.session;
    const unsigned side = teamSerialCss() && s.cssStep[0] == 2 ? 1 : cache;
    if ((teamSerialCss() && cache) || s.cssOwnerPort[side] > 3) {
        return neutral + 0x22;
    }
    const BYTE* rec = input + 0x518 + s.cssOwnerPort[side] * 0x2C;
    if (g_team.waitRelease[side]) {
        if ((rec[1] | rec[2]) & 3) {
            return neutral + 0x22;
        }
        g_team.waitRelease[side] = false;
    }
    return rec + 0x22;
}

int teamGridUpdate(void* css, DWORD side, DWORD pad, DWORD a3, DWORD a4, DWORD a5,
                   DWORD a6) noexcept {
    const auto orig =
        reinterpret_cast<int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)>(
            gameImage + kTagCssGridUpdateTarget);
    if (side > 1 || pad > 1 || !prepareSoloGridInput(side, a3)) {
        return 1;
    }
    auto& s = g_team.session;
    auto* cur = tagCssCursor(side);
    const auto prev = cur[3];
    const bool partner = s.cssStep[side] == 1;
    if (partner) {
        cur[3] = MAXDWORD;
    }
    const int ret = orig(css, side, pad, a3, a4, a5, a6);
    if (ret) {
        checkSoloGridRoll(side, a3, a5, a6);
    }
    if (partner) {
        cur[3] = prev;
        if (!ret) {
            const auto main = s.picks[side][0];
            s.cancelCssPick(side);
            restoreSoloMainCursor(side, main.charId, main.moon, main.color, a3, a5, a6);
            g_team.waitRelease[side] = true;
            return 1;
        }
    } else if (prev < 2 && cur[2] == MAXDWORD) {
        if (s.cssStep[prev] == 2) {
            s.cancelCssPick(prev);
        }
        resetTagMoonWheel(prev, false);
        repairTagCssCursor(prev);
        memset(static_cast<BYTE*>(css) + 0x18 + pad * 16, 0, 12);
        g_team.waitRelease[prev] = true;
    }
    return ret;
}

void teamCssLock(DWORD side, DWORD pad) noexcept {
    auto& s = g_team.session;
    if (side > 1 || s.cssStep[side] >= 2) {
        return;
    }
    auto* cur = tagCssCursor(side);
    const auto pick = soloCssLockPick(side);
    if (!pick.isReady() || !s.lockCssPick(side, pick.charId, pick.moon, pick.color)) {
        tagSlotCfg(side)[6] = cur[1] = cur[6] = cur[7] = 0;
        resetTagMoonWheel(side, true);
        repairTagCssCursor(side);
        return;
    }
    if (s.cssStep[side] == 1) {
        tagSlotCfg(side)[6] = cur[1] = cur[7] = 0;
        cur[6] = team::defaultMoonForChar(pick.charId);
        resetTagMoonWheel(side, true);
        reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
        g_team.waitRelease[side] = true;
        return;
    }
    reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage + kTagCssState4LockTarget)(side,
                                                                                          pad);
    if (teamSerialCss() && !side) {
        g_team.waitRelease[1] = true;
        // Do not deliver the last confirm twice when both cursors share one cache.
        if (pad < 2) {
            memset(gameImage + mbaa::rva::css::kSelector + 0x18 + pad * 16, 0, 12);
        }
    }
}

void teamCssUnlock(DWORD side) noexcept {
    auto& s = g_team.session;
    if (side < 2 && s.cssStep[side] == 2 && !tagCssCursor(side)[1]) {
        s.cancelCssPick(side);
        resetTagMoonWheel(side, false);
        repairTagCssCursor(side);
        g_team.waitRelease[side] = true;
    }
}

void teamDescriptor(unsigned i, DWORD* out) noexcept {
    if (g_team.raidMode && i == 3) {
        out[0] = 1;
        out[1] = 0;
        out[2] = 0xFFFFFFFFu;
        out[3] = 0;
        out[4] = 1;
        out[5] = 0;
        out[7] = 100;
        return;
    }
    const auto& p = teamPick(i);
    out[0] = g_team.session.baseControls[i].cpu;
    out[1] = p.color;
    out[2] = p.charId;
    out[3] = 0;
    out[4] = i & 1;
    out[5] = p.moon;
    out[7] = 100;
}

void writeTeamSlots() noexcept {
    const DWORD option = reinterpret_cast<DWORD(__cdecl*)()>(gameImage + kFighterOption)();
    for (unsigned i = 0; i < 4; ++i) {
        DWORD* cfg = tagSlotCfg(i);
        teamDescriptor(i, cfg);
        cfg[6] = 1;
        cfg[8] = option;
        cfg[9] = cfg[10] = 0;
    }
    for (unsigned t = 0; t != 2; ++t) {
        auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + t * 0x12A0);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnArcadeRouteReset)(route);
        resetNativeRunStats(t);
        route[1] = 1;
        route[0x1230 / 4] = teamPick(t).charId;
        route[0x1234 / 4] = teamPick(t).color;
        route[0x1238 / 4] = teamPick(t).moon;
    }
    gameImage[0x1C444E] = gameImage[0x1BB6A3] = 0;
    gameImage[0x1C9C97] = static_cast<BYTE>(g_team.menuPort);
    gameRef(mbaa::rva::battle::kMode) = team::kTeamBattleMode;
    gameRef(mbaa::rva::battle::kRecording) = isTeamReplayPlayback() ? 2 : 1;
    gameRef(0x3E9B90) = 0;
}

void startTeamMatch() noexcept {
    g_team.result = false;
    ++g_team.matchId;
    auto& s = g_team.session;
    s.beginBattle();
    g_team.hpMax = team::kTeamMaxHp;
    if (isTeamReplayPlayback()) {
        g_team.hpMax = g_team.loaded.hpMax;
        for (unsigned i = 0; i < 4; ++i) {
            const auto& p = g_team.loaded.slots[i];
            s.baseControls[i] = {p.cpu != 0, p.humanPort};
        }
    }
    resetTeamRound();
    writeTeamSlots();
    applyTeamBattleRules();
    publishTeamFlags();
}

void teamCommitCss() noexcept {
    // commitPicksToSlots validates all four picks and resolves palettes via
    // team::resolveFourWayTeamColors.
    team::TeamPick slots[4]{};
    g_team.committed = g_team.session.commitPicksToSlots(slots);
    if (g_team.committed) {
        writeTeamSlots();
    }
}

void teamExitCss() noexcept {
    if (!g_team.committed) {
        teamCommitCss();
    }
    if (!g_team.committed || !g_team.session.isReadyToCommit()) {
        configureTeamCss(false);
        return;
    }
    startTeamMatch();
    gameRef(kVnCurrentScreen) = 8;
    gameImage[kVnMenuInitFlag] = 1;
}

void teamLoadCpf(DWORD slot) noexcept {
    const auto orig = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + kTagLoadCpfTarget);
    if (slot >= 4) {
        return orig(slot);
    }
    auto* f = tagFighterBody(slot);
    const auto& p = teamPick(slot);
    teamAt<WORD>(f, 8) = static_cast<WORD>(p.moon);

    struct CharaTable {
        DWORD indirect;
        BYTE* records;
        DWORD stride, count;
    };

    auto* table = gameRef<CharaTable*>(0x1C5144);
    BYTE* second = nullptr;
    if (p.charId == 51 && table && table->records && p.charId < table->count) {
        auto* rec = table->indirect ? reinterpret_cast<BYTE**>(table->records)[p.charId]
                                    : table->records + p.charId * table->stride;
        if (rec) {
            second = rec + 0x54;
        }
    }
    const BYTE saved = second ? *second : 0;
    if (second) {
        *second = '0'; // prevent File2 from replacing a partner's independent CPF
    }
    orig(slot);
    if (second) {
        *second = saved;
    }
}
} // namespace mbaacc
