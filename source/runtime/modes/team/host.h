#pragma once
// TEAM BATTLE match result capture, battle disposal, WinDemo, and VS screen routing.
#include "round.h"

inline namespace mbaacc {
unsigned teamRepresentative(unsigned side) noexcept {
    if (g_team.raidMode && side == 1) {
        return 1;
    }
    const auto other = side + 2;
    return teamLiving(other) && (!teamLiving(side) || teamAt<int>(tagFighterBody(other), 0xB8) >
                                                          teamAt<int>(tagFighterBody(side), 0xB8))
               ? other
               : side;
}

void teamPublishWinner() noexcept {
    const auto& s = g_team.session;
    if (s.winnerTeam >= 2) {
        return;
    }
    gameImage[0x1C441C] = static_cast<BYTE>(s.winnerCharId);
    gameImage[0x1C5106] = static_cast<BYTE>(s.loserCharId);
}

void teamCaptureResult() noexcept {
    auto& s = g_team.session;
    const unsigned side = gameImage[kVnBattleWinner];
    s.winnerTeam = side;
    if (side >= 2) {
        return;
    }
    unsigned win = teamRepresentative(side), loss = teamRepresentative(side ^ 1);
    DWORD last = 0;
    for (unsigned i = side ^ 1; i < 4; i += 2) {
        if (g_team.raidMode && i == 3) {
            continue;
        }
        const auto& m = g_team.round.slot[i];
        if (m.koOrder <= last || teamLiving(i)) {
            continue;
        }
        last = m.koOrder;
        loss = i;
    }
    const unsigned killer = g_team.round.slot[loss].attacker;
    if (!g_team.round.timeout && last && killer < 4 && teamLiving(killer) && (killer & 1) == side) {
        win = killer;
    }
    s.winnerCharId = teamPick(win).charId;
    s.loserCharId = teamPick(loss).charId;
    g_team.winnerCpu = tagFighterBody(win)[3] != 0;
    teamPublishWinner();
}

void __cdecl teamDisposeHook() {
    // Leave 0CDD6A's RNG advancement intact. Both identities are replaced before
    // the first resource is destroyed, not by dereferencing slot 4 in WinDemo.
    if (g_teamCircuit) {
        team_outline::invalidateGeneration();
        if (gameRef(kVnCurrentScreen) == 5) {
            teamCaptureResult();
            g_team.result = true;
        }
        InterlockedExchange(&g_teamCircuit, 0);
        g_teamFrozenMask = 0;
        if (!online().ownsBattle()) {
            g_team.host.restoreRules();
        }
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamDisposeTarget)();
}

struct TeamScopedVs {
    DWORD mode = gameRef(mbaa::rva::battle::kMode);
    i18n::ScopedResolveMode route{i18n::current(), "vs"};

    TeamScopedVs() noexcept {
        gameRef(mbaa::rva::battle::kMode) = 1;
    }

    ~TeamScopedVs() {
        gameRef(mbaa::rva::battle::kMode) = mode;
    }
};

void teamWinDemoSetup(void* self) noexcept {
    if (!g_team.result) {
        team_outline::invalidateGeneration();
        teamCaptureResult();
        g_team.result = true;
        publishTeamFlags();
        if (!online().ownsBattle()) {
            g_team.host.restoreRules();
        }
    }
    auto* demo = static_cast<BYTE*>(self);
    teamPublishWinner();
    if (g_team.session.winnerTeam < 2) {
        teamAt(demo, 0x48) = g_team.session.winnerCharId;
    }
    teamAt(demo, 0x4C) = teamAt(demo, 0x5C) = 0;
    gameImage[0x1C444E] = gameImage[0x1BB6A3] = 0;
    const unsigned port = g_team.menuPort & 1u;
    gameImage[0x1C9C97] = static_cast<BYTE>(port);
    auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + port * 0x12A0);
    if (route[0] >= route[1]) {
        route[0] = 0;
        route[1] = 1;
    }
    TeamScopedVs vs;
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoSetupTarget)(self);
}

void teamWinDemoInit(void* self) noexcept {
    const auto& s = g_team.session;
    if (s.winnerTeam < 2) {
        auto& idx = teamAt(static_cast<BYTE*>(self), 0x5C);
        gameRef(0x3DC310) = g_team.winnerCpu ? 2 : s.winnerTeam;
        gameRef(0x3DC314) = s.winnerCharId;
        gameRef(0x3DC318) = soloWinExpression(s.winnerCharId, idx);
    }
    // 092D2E must see 0x200 to retain our CPU identity and expression.
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoInitTarget)(self);
}

void __fastcall teamVsPostInitHook(void* self) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTeamVsPostInitTarget);
    if (!isTeamBattleActive() || gameImage[0x1C444E]) {
        return orig(self);
    }
    TeamScopedVs vs;
    orig(self);
}
} // namespace mbaacc
