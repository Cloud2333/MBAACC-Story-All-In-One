#pragma once
// TEAM BATTLE round initialization, KO tracking, forced corpse freezing,
// Raid Boss HP reserve, and fighter draw / outline capture integration.
#include "../tag/host.h"
#include "../survival/session.h"
#include "input.h"
#include "visuals.h"

inline namespace mbaacc {
// --- Round & Body Initialization ---

void teamClearLinks() noexcept {
    for (unsigned i = 0; i != 4; ++i) {
        if (*tagFighterSlot(i)) {
            teamAt<BYTE*>(tagFighterBody(i), 0x328) = nullptr;
        }
    }
}

void teamPrepareBodies(bool initialized) noexcept {
    bool complete = true;
    for (unsigned i = 0; i != 4; ++i) {
        if (g_team.raidMode && i == 3) {
            if (*tagFighterSlot(3)) {
                complete = false;
            } else {
                // Native 0B9EB0 exchange-sorts all 4 slot pointers by signed body+0x160.
                // Pin inactive slot 3 below all live priorities so active order cannot diverge.
                teamAt<int16_t>(tagFighterBody(3), 0x160) = INT16_MIN;
            }
            continue;
        }
        auto* f = tagFighterBody(i);
        if (!*tagFighterSlot(i)) {
            complete = false;
            continue;
        }
        const auto& p = teamPick(i);
        if (f[0] != i || f[1] != p.charId || f[0x2F0] != (i & 1)) {
            complete = false;
        }
        f[3] = g_team.session.baseControls[i].cpu;
        teamAt<WORD>(f, 8) = static_cast<WORD>(p.moon);
        teamAt<BYTE*>(f, 0x328) = nullptr;
        if (!initialized) {
            continue;
        }
        teamAt(f, 0xB8) = teamAt(f, 0xBC) = g_team.hpMax;
        teamAt<float>(f, 0xC0) = tagMoonGuardMax(p.moon);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080)(f);
        if (p.charId == 51 && f[3]) {
            auto& guard = gameRef(0x1CBA50 + i * 0x2E3CC);
            if (guard == 100) {
                guard = 40;
            }
        }
    }
    if (initialized && complete && g_team.raidMode) {
        g_team.round.bossReserveHp =
            (g_team.session.activeBattleConfig.suddenDeath || gameRef(0x1C9C78))
                ? 0
                : static_cast<int32_t>(g_team.hpMax);
    }
    if (!complete && initialized) {
        if (online().ownsBattle()) {
            return online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
        }
        logLine("TEAM invalid physical slot layout, leaving battle\r\n");
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
    }
}

void teamInitMatch() noexcept {
    if (!g_teamCircuit) {
        g_team.result = false;
        publishTeamFlags();
    }
    applyTeamBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagInitMatchTarget)();
    teamPrepareBodies(false);
}

void teamRoundInit() noexcept {
    resetTeamRound();
    applyTeamBattleRules();
    teamPrepareBodies(false);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRoundInitTarget)();
    applyTeamBattleRules();
    teamPrepareBodies(true);
}

void __fastcall teamInitMoon(BYTE* f) noexcept {
    const unsigned i = teamSlotOf(f); // 073522 restores the physical ID later
    if (i >= 4) {
        return;
    }
    const auto moon = g_teamCircuit ? teamPick(i).moon : tagSlotMoon(i);
    teamAt<WORD>(f, 8) = static_cast<WORD>(moon);
}

int __fastcall teamHeatTimerHook(int arg) {
    if (!g_teamCircuit) {
        return reinterpret_cast<int(__fastcall*)(int)>(gameImage + kTeamHeatTimerTarget)(arg);
    }
    if (gameImage[0x1C513F]) {
        return 0;
    }
    for (unsigned i = 0; i < 4; ++i) {
        auto* f = tagFighterBody(i);
        if (teamLiving(i) && teamAt<int>(f, 0xB8) > 0 && (f[0xE4] == 1 || f[0xE4] == 3)) {
            return 1;
        }
    }
    return 0;
}

// --- KO Tracking, Revival & Corpse Freezing ---

// KO events are physical indices, never pointers retained across destruction.
void __fastcall teamRememberKo(BYTE* victim, BYTE* source) noexcept {
    const unsigned i = teamSlotOf(victim);
    if (i == 4 || !victim[0x1B2]) {
        return;
    }
    auto& m = g_team.round.slot[i];
    if (m.koOrder) {
        return;
    }
    const auto start = reinterpret_cast<uintptr_t>(gameImage + 0x2E28F4);
    const auto ptr = reinterpret_cast<uintptr_t>(source);
    if (ptr >= start && ptr < start + 1000 * 0x33C && (ptr - start) % 0x33C == 0 && source[-4] &&
        source[5] >= 0xF0) {
        source = teamAt<BYTE*>(source, 0x2C8);
    }
    const unsigned a = teamSlotOf(source);
    m.attacker = a < 4 && ((a ^ i) & 1) ? a : 4;
    m.koOrder = ++g_team.round.koSerial;
}

void __fastcall teamRevive(BYTE* f) noexcept {
    const unsigned i = teamSlotOf(f);
    if (i == 4) {
        return;
    }
    auto& m = g_team.round.slot[i];
    if (m.frozen) {
        f[0x174] = f[0x175] = 0;
        teamAt<WORD>(f, 0x181) = 0;
        gameImage[0x1BEFFC + i] = m.camera;
        g_teamFrozenMask &= ~(1u << i);
    }
    m = {};
    auto& s = g_team.session;
    if (s.roundTookOver[i & 1] && !s.baseControls[i].cpu) {
        // Resurrection returns the original human to their original body.
        for (unsigned slot : {i, i ^ 2u}) {
            s.roundControls[slot] = s.baseControls[slot];
            tagFighterBody(slot)[3] = s.baseControls[slot].cpu;
            clearTeamInput(slot);
        }
        s.roundTookOver[i & 1] = false;
        s.takeoverBannerTicks[i & 1] = 0;
        publishTeamControls();
    }
}

bool teamFrozen(const BYTE* f) noexcept {
    if (!g_teamFrozenMask) {
        return false;
    }
    const auto i = teamSlotOf(f);
    return i < 4 && g_team.round.slot[i].frozen && f[0x1B2];
}

uint32_t teamHeldMask(uint32_t candidateMask) noexcept {
    if (!candidateMask) {
        return 0;
    }
    uint32_t held = 0;
    for (unsigned i = 0; i < 4; ++i) {
        auto* f = tagFighterBody(i);
        const BYTE* const grab = teamAt<BYTE*>(f, 0x2C0);
        if ((candidateMask & (1u << i)) && (f[0x172] || grab || f[0x2C4])) {
            held |= 1u << i;
        }
        if (*tagFighterSlot(i) && grab) {
            const unsigned victim = teamSlotOf(grab);
            if (victim < 4 && (candidateMask & (1u << victim))) {
                held |= 1u << victim;
            }
        }
        if (held == candidateMask) {
            return held;
        }
    }
    BYTE* const largeEnd = gameImage + 0x3ACB50;
    for (BYTE* slot = gameImage + 0x2E28F0; slot < largeEnd; slot += 0x33C) {
        if (!*slot) {
            continue;
        }
        const BYTE* const grab = teamAt<BYTE*>(slot + 4, 0x2C0);
        if (!grab) {
            continue;
        }
        const unsigned victim = teamSlotOf(grab);
        if (victim < 4 && (candidateMask & (1u << victim))) {
            held |= 1u << victim;
            if (held == candidateMask) {
                break;
            }
        }
    }
    return held;
}

void teamExcludeCorpse(unsigned i) noexcept {
    auto* f = tagFighterBody(i);
    f[0x174] = f[0x175] = 1;
    f[0x176] = f[0x1A1] = f[0x1D] = 0;
    teamAt<WORD>(f, 0x181) = 0xC8C8;
    gameImage[0x1BEFFC + i] = 0;
    if (gameImage[0x1BEF6B] == i) {
        gameImage[0x1BEF6B] = 0xFF;
    }
}

void teamRefreshCorpses() noexcept {
    if (!g_teamFrozenMask) {
        return;
    }
    for (unsigned i = 0; i < 4; ++i) {
        if ((g_teamFrozenMask & (1u << i)) && g_team.round.slot[i].frozen &&
            tagFighterBody(i)[0x1B2]) {
            teamExcludeCorpse(i);
        }
    }
}

// --- Raid Boss Reserve & Round-End Hooks ---

void __fastcall teamAbsorbRaidDamage(BYTE* f) noexcept {
    auto& r = g_team.round;
    if (!g_teamCircuit || !g_team.raidMode || r.ended || r.bossReserveHp <= 0 ||
        g_team.session.activeBattleConfig.suddenDeath || gameRef(0x1C9C78) ||
        !*tagFighterSlot(1) || f != tagFighterBody(1) || f[0x1B2]) {
        return;
    }
    const int32_t maxHp = static_cast<int32_t>(g_team.hpMax);
    const int32_t rawHp = teamAt<int32_t>(f, 0xB8);
    if (maxHp <= 0 || rawHp >= maxHp) {
        return;
    }
    const int64_t missing = int64_t(maxHp) - int64_t(rawHp);
    const int64_t take = (std::min)(missing, int64_t(r.bossReserveHp));
    r.bossReserveHp -= static_cast<int32_t>(take);
    const int32_t nextHp = static_cast<int32_t>(int64_t(rawHp) + take);
    teamAt<int32_t>(f, 0xB8) = nextHp;
    if (nextHp > 0 && teamAt<int32_t>(f, 0xBC) < nextHp) {
        teamAt<int32_t>(f, 0xBC) = nextHp;
    }
}

void teamReplenishRaidBoss() noexcept {
    if (g_teamCircuit && g_team.raidMode && *tagFighterSlot(1)) {
        teamAbsorbRaidDamage(tagFighterBody(1));
    }
}

unsigned __fastcall teamWinSlotHook(unsigned side, unsigned index) noexcept {
    if (g_teamCircuit && g_team.raidMode && side == 1) {
        index = 0;
    }
    return reinterpret_cast<unsigned(__fastcall*)(unsigned, unsigned)>(
        gameImage + kTeamWinSlotTarget)(side, index);
}

int __fastcall teamPerfectHook(unsigned side) noexcept {
    if (g_teamCircuit && g_team.raidMode && side == 1) {
        if (!*tagFighterSlot(1)) {
            return 0;
        }
        auto* boss = tagFighterBody(1);
        const int32_t maxHp = static_cast<int32_t>(gameRef(0x1C5108));
        if (boss[0x1B2] || teamAt<int32_t>(boss, 0xB8) < maxHp) {
            return 0;
        }
        const bool sudden = g_team.session.activeBattleConfig.suddenDeath || gameRef(0x1C9C78);
        return sudden || g_team.round.bossReserveHp >= maxHp ? 1 : 0;
    }
    return reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kTeamPerfectTarget)(side);
}

void teamAfterRoundCheck(int result) noexcept {
    auto& r = g_team.round;
    if (result) {
        r.ended = true;
    }
    if (result == 0x63) {
        r.timeout = true;
    }
    if (g_teamFrozenMask) {
        for (unsigned i = 0; i < 4; ++i) {
            if (!(g_teamFrozenMask & (1u << i))) {
                continue;
            }
            auto* f = tagFighterBody(i);
            if (r.slot[i].frozen && f[0x1B2]) {
                teamExcludeCorpse(i);
            }
            if (r.ended && *tagFighterSlot(i)) {
                // Native 0CC430 waits for every active KO slot to set bit 0x10 or info[0x11].
                // A forced-frozen corpse has its script skipped, so release the barrier now.
                f[0x1B1] |= 0x10u;
            }
        }
    }
    if (r.ended || g_team.session.activeBattleConfig.suddenDeath || gameImage[0x1C441F] ||
        gameImage[0x1CA79A] || gameImage[0x1C513F] || gameRef(0x1C9C60)) {
        return;
    }
    uint32_t settleMask = 0;
    for (unsigned i = 0; i < 4; ++i) {
        auto* f = tagFighterBody(i);
        auto& m = r.slot[i];
        if (!*tagFighterSlot(i)) {
            continue;
        }
        if (!f[0x1B2]) {
            if (m.koOrder || m.age || m.frozen) {
                teamRevive(f);
            }
            continue;
        }
        if (m.frozen || !teamLiving(i ^ 2)) {
            continue;
        }
        if (teamAt<int>(f, 0x1A8) > 0) {
            m.stable = m.age = 0;
            continue;
        }
        settleMask |= 1u << i;
    }
    if (!settleMask) {
        return;
    }
    const uint32_t heldMask = teamHeldMask(settleMask);
    for (unsigned i = 0; i < 4; ++i) {
        if (!(settleMask & (1u << i))) {
            continue;
        }
        auto* f = tagFighterBody(i);
        auto& m = r.slot[i];
        if (heldMask & (1u << i)) {
            m.stable = m.age = 0;
            continue;
        }
        ++m.age;
        BYTE* anim = teamAt<BYTE*>(f, 0x31C);
        BYTE* info = anim ? teamAt<BYTE*>(anim, 0x38) : nullptr;
        const bool settled = soloKoSettled(f, m.age, info);
        const int x = teamAt<int>(f, 0x104), y = teamAt<int>(f, 0x108);
        const DWORD action = teamAt(f, 0x0C);
        if (settled && y >= 0 && m.x == x && m.y == y && m.action == action) {
            ++m.stable;
        } else {
            m.stable = 0;
        }
        m.x = x;
        m.y = y;
        m.action = action;
        // Never snap a held victim or a bouncing fighter out of the air.
        if (m.stable < tag::kForcedKoSettleBeat && (m.age < tag::kForcedKoMaxWaitFrames || y < 0)) {
            continue;
        }
        m.camera = gameImage[0x1BEFFC + i];
        m.frozen = true;
        g_teamFrozenMask |= 1u << i;
        teamExcludeCorpse(i);
        for (unsigned j = 0; j != 4; ++j) {
            auto& target = teamAt<BYTE*>(tagFighterBody(j), 0x2BC);
            if (target == f) {
                target = nullptr;
            }
        }
    }
}

void __cdecl teamPushboxHook() {
    if (g_teamCircuit) {
        teamRefreshCorpses();
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamPushboxTarget)();
}

void __cdecl teamCameraHook() {
    if (g_teamCircuit) {
        teamRefreshCorpses();
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamCameraTarget)();
}

void __fastcall teamScriptHook(BYTE* f, int pass) {
    if (g_teamCircuit && teamFrozen(f)) {
        return;
    }
    reinterpret_cast<void(__fastcall*)(BYTE*, int)>(gameImage + kTeamScriptTarget)(f, pass);
}

BYTE* __fastcall teamTargetHook(BYTE* source, int* distance) {
    if (g_teamCircuit && teamFrozen(teamAt<BYTE*>(source, 0x2BC))) {
        teamAt<BYTE*>(source, 0x2BC) = nullptr;
    }
    return reinterpret_cast<BYTE*(__fastcall*)(BYTE*, int*)>(gameImage +
                                                             kTeamTargetTarget)(source, distance);
}

BYTE* __fastcall teamCommandTargetHook(BYTE* source) {
    auto* f =
        reinterpret_cast<BYTE*(__thiscall*)(BYTE*)>(gameImage + kTeamCommandTargetTarget)(source);
    if (!g_teamCircuit || !teamFrozen(f) || teamAt<BYTE*>(source, 0x2C0) == f) {
        return f;
    }
    int distance = 0;
    return reinterpret_cast<BYTE*(__fastcall*)(BYTE*, int*)>(gameImage + 0x0BA4A0)(source,
                                                                                   &distance);
}

// --- Fighter Draw & Outline Capture ---

bool teamOutlineBattleGate(uint32_t match, uint32_t tick) noexcept {
    return g_teamCircuit && !g_team.result && !deviceLost && g_team.device &&
           isTeamBattleActive() && g_team.matchId == match && g_team.round.tick == tick;
}

void teamDrawFighters() noexcept {
    uint32_t origVis[4];
    auto* visibility = reinterpret_cast<uint32_t*>(gameImage + 0x3CDD90);
    std::memcpy(origVis, visibility, sizeof origVis);
    const DWORD frozenMask = g_teamFrozenMask;
    const bool captureOutline = g_teamOutlineEnabled && !netplay::rollback::StepScope::silent();
    DWORD deadMask = frozenMask;
    if (frozenMask || captureOutline) {
        for (unsigned i = 0; i < 4; ++i) {
            const DWORD bit = 1u << i;
            if (frozenMask & bit) {
                visibility[i] = 1;
            } else if (captureOutline) {
                const auto& m = g_team.round.slot[i];
                if (m.koOrder != 0 || m.frozen || !teamLiving(i)) {
                    deadMask |= bit;
                }
            }
        }
    }
    const auto& s = g_team.session;
    {
        ScopedGiantBossLayering giantLayers(visibility);
        if (captureOutline) {
            team_outline::beginFightersCapture(
                gameImage, g_team.matchId, g_team.round.tick, s.config.playerMarkers,
                s.activeBattleConfig.matchup, s.takeoverBannerTicks.data(), deadMask, origVis);
        }
        i18n::host<void(__cdecl*)()>(kTagDrawFightersTarget)();
        if (captureOutline) {
            team_outline::endFightersCapture();
        }
    }
    if (frozenMask) {
        for (unsigned i = 0; i < 4; ++i) {
            if (frozenMask & (1u << i)) {
                visibility[i] = origVis[i];
            }
        }
    }
}

uint8_t teamTimeOver() noexcept {
    int32_t hp[4]{};
    bool ko[4]{};
    g_team.round.timeout = true;
    for (unsigned i = 0; i != 4; ++i) {
        hp[i] = *tagFighterSlot(i) ? teamAt<int>(tagFighterBody(i), 0xB8) : 0;
        ko[i] = !teamLiving(i);
    }
    if (g_team.raidMode) {
        const bool bossAlive = teamLiving(1);
        hp[3] = bossAlive ? g_team.round.bossReserveHp : 0;
        ko[3] = !bossAlive || g_team.round.bossReserveHp <= 0;
    }
    return team::computeTeamTimeOverWinner(hp, ko, g_team.session.activeBattleConfig.suddenDeath);
}
} // namespace mbaacc
