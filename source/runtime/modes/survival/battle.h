#pragma once
// Survival Mode battle lifecycle: 16:9 side-panel bezel fix, CSS commit/exit, round init, and KO recovery.
#include "session.h"

inline namespace mbaacc {
// --- Side-Panel Bezel Fix & Encounter Setup ---

// Fix stock MBAA.exe 16:9 side-panel (apm_com) fade-out race & 2-texture VRAM leak:
// Exiting Battle (0x08B6B0) arms a 32-frame fade-out timer ([0x5CB5CC]=1, [0x5CB5C8]=0.0f) whose
// tick (0x08BB30) frees & nulls both [0x5BC368]/[0x5BC36C] and clears [0x5CB5C0]=0 upon reaching 1.0f.
// Stock load_apm_com (0x08B940) never cancels that timer or frees still-live textures, so any
// Screen 1 -> Screen 8 -> Screen 1 transition completing in <= 31 frames (common in Survival/VS/BossRush)
// lets 0x08BB30 free the newly loaded match bezels mid-battle and revert BOTH sides to the default logo!
void __cdecl apmBezelLoadHook() {
    *reinterpret_cast<DWORD*>(gameImage + 0x1CB5CC) = 0u;          // fadeOutArmed = 0
    *reinterpret_cast<DWORD*>(gameImage + 0x1CB5C8) = 0x3F800000u; // fadeProgress = 1.0f
    for (DWORD slotRva : {0x1BC368u, 0x1BC36Cu}) {
        auto& slot = *reinterpret_cast<void**>(gameImage + slotRva);
        if (slot) {
            i18n::freeTexture(slot);
            slot = nullptr;
        }
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kApmBezelLoadTarget)();
    if (isTagBattleActive()) {
        loadTagSideBezels();
    } else if (const auto match = online().activeMatchSetup();
               match && match->mode == netplay::bridge::Mode::Team) {
        loadTagSideBezels();
    }
}

void resetNativeRunStats(unsigned side) noexcept {
    if (!gameImage) {
        return;
    }
    const unsigned pSide = side & 1u;
    // Explicitly zero the entire per-player battle stats block (including 0x5BF014 score_hi,
    // 0x5BF030/34 score_lo, and 0x5BF050/54 maxComboHits/maxDamage which MBAA.exe never clears!)
    // and clear stale dialogue phase (0x5BF848, parity with 0x082F8C).
    std::memset(gameImage + mbaa::rva::battle::kStats + static_cast<size_t>(pSide) * 0x20C, 0,
                0x20C);
    *reinterpret_cast<DWORD*>(gameImage + kArcadeRouteOffset +
                              static_cast<size_t>(pSide) * kArcadeRouteStride + 0x1224) = 0u;
    *reinterpret_cast<DWORD*>(gameImage + kArcadeDialoguePhase) = 0u;
}

void configureSurvivalEncounter(unsigned side, const survival::OpponentSpec& opp) noexcept {
    if (!gameImage) {
        return;
    }
    const unsigned pSide = side & 1u;
    const unsigned oppSide = pSide ^ 1u;
    const uint32_t stage = resolveValidSurvivalStage(opp.stage);
    const uint32_t bgm = survival::bgmForStage(stage);

    using ResetRoute = void(__thiscall*)(void*);
    const auto resetRoute = reinterpret_cast<ResetRoute>(gameImage + kVnArcadeRouteReset);
    resetRoute(gameImage + kArcadeRouteOffset);
    resetRoute(gameImage + kArcadeRouteOffset + kArcadeRouteStride);

    const unsigned fighterOption =
        reinterpret_cast<unsigned(__cdecl*)()>(gameImage + kFighterOption)();
    const auto initFighter = [fighterOption](DWORD* fighter, DWORD isCpu, uint32_t color,
                                             uint32_t charId, unsigned slotSide,
                                             uint32_t moon) noexcept {
        std::memset(fighter, 0, sizeof(DWORD) * 11);
        // 0 = Human, 1 = CPU (verified at 0x0861F9, 0x09FE64, 0x0C3031, 0x07E2AA).
        fighter[0] = isCpu;
        fighter[1] = color;
        fighter[2] = charId;
        fighter[4] = slotSide;
        fighter[5] = moon;
        fighter[7] = 100u;
        fighter[8] = fighterOption;
    };
    initFighter(arcadeFighter(pSide), 0u, g_survival.session.playerColor,
                g_survival.session.playerChar, pSide, g_survival.session.playerMoon);
    initFighter(arcadeFighter(oppSide), 1u, opp.color, opp.charId, oppSide, opp.moon);

    // Ensure Arcade 1P/2P mode and human side are aligned before Screen 8 loads the battle.
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x10u;
    gameImage[kVnMenuInitFlag + 1] = static_cast<BYTE>(pSide);
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9C54) = pSide;

    auto* route =
        reinterpret_cast<DWORD*>(gameImage + kArcadeRouteOffset + pSide * kArcadeRouteStride);
    route[0] = 0; // current stage index (always 0 -> never OOB even at 999 wins!)
    route[1] = 1; // single-stage route per match
    // MUST keep flags (enc[6]) = 0: bit 0x400 forces Archetype: Earth -> Arcueid swap & Arcade Ending!
    const DWORD enc[9] = {opp.charId, 0xFFu, 0u, 0u, stage, bgm, 0u, 0xFFFFFFFFu, 0u};
    std::memcpy(route + 3, enc, sizeof(enc));

    // Preserve native HUD win-streak counter (0x7D7104) & player CSS identity (0x7D7110/14/18).
    route[0x1224 / 4] = g_survival.session.wins;
    route[0x1230 / 4] = g_survival.session.playerChar;
    route[0x1234 / 4] = g_survival.session.playerColor;
    route[0x1238 / 4] = g_survival.session.playerMoon;

    // Keep both active flags = 1 so 0x0E8B00 never draws "PLEASE WAIT" during Battle or CWinDemo.
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8; // native match loader
    gameImage[kVnMenuInitFlag] = 1;
    syncSurvivalAsmMirrors();
}

// --- CSS Commit & Exit Hooks ---

void __fastcall survivalCssCommitHook(void* self) {
    if (isTeamCssActive()) {
        return teamCommitCss();
    }
    if (handleTagCssCommit()) {
        return;
    }
    if (!g_survival.session.isCssActive()) {
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalCssCommitTarget)(self);
        return;
    }
    // Copy confirmed CSS (charId, moon, color) into arcadeFighter without loading *_table.txt.
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalCssCopyTarget)();
}

void __fastcall survivalCssExitHook(void* self) {
    if (isTeamCssActive()) {
        return teamExitCss();
    }
    if (handleTagCssExit()) {
        return;
    }
    if (!g_survival.session.isCssActive()) {
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalCssExitTarget)(self);
        return;
    }
    const unsigned side = g_survival.session.side & 1u;
    const auto* fighter = arcadeFighter(side);
    resetNativeRunStats(side);
    const uint32_t seed =
        static_cast<uint32_t>(GetTickCount64() ^ (GetCurrentProcessId() * 2654435761u));
    const auto opp = g_survival.session.beginRun(side, fighter[2], fighter[5], fighter[1], seed);
    configureSurvivalEncounter(side, opp);

    char msg[160];
    sprintf_s(msg, "Survival start: P%u cid=%u moon=%u color=%u vs cid=%u moon=%u stage=%u\r\n",
              side + 1, g_survival.session.playerChar, g_survival.session.playerMoon,
              g_survival.session.playerColor, opp.charId, opp.moon, opp.stage);
    logLine(msg);
}

// --- Round Init, Rules & Recovery ---

BYTE* survivalActiveFighterBody(unsigned side) noexcept {
    if (!gameImage) {
        return nullptr;
    }
    BYTE* primary =
        gameImage + kVnFirstFighterBody + static_cast<size_t>(side & 1u) * kVnFighterStride;
    BYTE* partner = *reinterpret_cast<BYTE**>(primary + 0x328);
    if (!partner) {
        return primary;
    }
    const BYTE port = primary[0x2F0];
    if (port > 1u) {
        return primary;
    }
    const DWORD activeSlot =
        mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kStats + static_cast<size_t>(port) * 0x20C);
    return (activeSlot == static_cast<DWORD>(primary[0])) ? primary : partner;
}

void writeSurvivalFighterHp(unsigned side, int hp, int redHp, bool includeCircuit,
                            int circuit) noexcept {
    if (!gameImage) {
        return;
    }
    const auto applyToSlot = [&](unsigned slotIdx) {
        BYTE* slot = gameImage + mbaa::rva::battle::kFighters +
                     static_cast<size_t>(slotIdx) * kVnFighterStride;
        if (slotIdx >= 2u && slot[0] == 0) {
            return;
        }
        BYTE* body = slot + 4;
        *reinterpret_cast<int32_t*>(body + 0xB8) = hp;
        *reinterpret_cast<int32_t*>(body + 0xBC) = redHp;
        if (includeCircuit) {
            *reinterpret_cast<int32_t*>(body + 0xDC) = circuit;
            *reinterpret_cast<int32_t*>(body + 0xE0) = 0;
            body[0xE4] = 0;
        }
    };
    applyToSlot(side & 1u);
    applyToSlot((side & 1u) + 2u);
}

void __cdecl survivalRoundInitHook() {
    if (isTeamBattleActive()) {
        resetPrebattle();
        return teamRoundInit();
    }
    onTagRoundInitBefore();
    initPrebattleRound();
    onTagRoundInitAfter();
    if (!g_survival.session.isBattleActive() || !gameImage) {
        return;
    }

    const bool firstRound = battleWord(0x1BC324) == 0u;
    const unsigned side = g_survival.session.side & 1u;
    g_survival.session.onMatchStart();
    if (firstRound) {
        g_survival.matchStartRouteFrames = arcadeRoute(side)[0x1220 / 4];
    }

    // Sync native HUD win-streak counter (0x7D7104) before BattleScene HUD reads it.
    *reinterpret_cast<DWORD*>(gameImage + kArcadeRouteOffset +
                              static_cast<size_t>(side) * kArcadeRouteStride + 0x1224) =
        g_survival.session.wins;

    // Stock Steam 0002.p data/p_arc.cpf (Archetype: Earth C/F/H) ships with hdr[0] = 100 (0x64),
    // triggering RollGuard (0x0A7940)'s Training "All Guard" 100% omni-guard sentinel at all difficulties.
    // Normalize Survival CPU's loaded CPF base guard rate to 40 (matching all 30 other playable chars).
    const unsigned oppSide = side ^ 1u;
    auto& cpuGuardRate =
        *reinterpret_cast<int32_t*>(gameImage + 0x1CBA50 + static_cast<size_t>(oppSide) * 0x2E3CC);
    if (cpuGuardRate > 40) {
        cpuGuardRate = 40;
    }

    const int maxHp = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int capHp = maxHp > 0 ? maxHp : survival::kMaxHp;
    const int hp = std::clamp(g_survival.session.carriedHp, 1, capHp);
    const int redHp = std::clamp(g_survival.session.carriedRedHp, hp, capHp);
    const int maxCircuit = survival::maxCircuitForMoon(g_survival.session.playerMoon);
    const int circuit = std::clamp(g_survival.session.carriedCircuit, 0, maxCircuit);

    writeSurvivalFighterHp(side, hp, redHp, firstRound, circuit);

    // Snap all 6 HUD HP/Red/Yellow ratios (and circuit on Round 1) so Frame 0 has zero 100%-flash.
    BYTE* hud = gameImage + 0x1CB3C0 + static_cast<size_t>(side) * 0x5C;
    const float hpRatio = static_cast<float>(hp) / static_cast<float>(capHp);
    const float redRatio = static_cast<float>(redHp) / static_cast<float>(capHp);
    *reinterpret_cast<float*>(hud + 0x04) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x08) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x10) = redRatio;
    *reinterpret_cast<float*>(hud + 0x14) = redRatio;
    *reinterpret_cast<float*>(hud + 0x1C) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x20) = hpRatio;
    if (firstRound) {
        const float circuitRatio =
            maxCircuit > 0 ? static_cast<float>(circuit) / static_cast<float>(maxCircuit) : 0.0f;
        *reinterpret_cast<int32_t*>(hud + 0x30) = 0;
        *reinterpret_cast<float*>(hud + 0x34) = circuitRatio;
        *reinterpret_cast<int32_t*>(hud + 0x3C) = circuit;
    }
}

void applySurvivalBattleRules() noexcept {
    if (!g_survival.session.isBattleActive() || !gameImage) {
        return;
    }
    // Override ONLY transient match globals (never touching persistent [0x1BB170] settings).
    *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = 1; // 1 round per match
    *reinterpret_cast<DWORD*>(gameImage + 0x1C5148) = 2; // Normal damage
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C64) = 3; // Standard 99s timer speed
    *reinterpret_cast<int32_t*>(gameImage + 0x1CA980) = g_survival.session.currentDifficulty();
}

bool handleSurvivalCpuStyle(unsigned port) noexcept {
    if (!g_survival.session.isBattleActive() || !gameImage) {
        return false;
    }
    auto* fighter = arcadeFighter(port);
    fighter[5] = g_survival.session.currentOpponent.moon;
    fighter[1] = g_survival.session.currentOpponent.color;
    return true;
}

// Native HUD "STAGE XX" index (0x07D1B8: mov esi, [eax + 0x7D5EE0], 6 bytes):
// Feeds min(wins, 98) BEFORE 0x07D1C5 so STAGE 10..99 is centered AND formatted cleanly as 1..99!
// Authentic PS2 & Steam Survival Attack/Defense Scaling (0x0CFCC4 + 0x0CFCEA):
// Routes Survival battles into native 0x30 scaling (+0.3%/win CPU ATK, -0.05/win CPU DEF out of /32)
// instead of Arcade's stage-0 handicap table ([0x5729A8]), without touching XMM0..XMM7 or any GPR!
void applySurvivalWinRecoveryFromBody(unsigned side, bool writeBackHp) noexcept {
    const BYTE* body = survivalActiveFighterBody(side);
    if (!body) {
        return;
    }
    const int endHp = *reinterpret_cast<const int32_t*>(body + 0xB8);
    const int endRedHp = *reinterpret_cast<const int32_t*>(body + 0xBC);
    const int endCircuit = *reinterpret_cast<const int32_t*>(body + 0xDC);
    const int maxHp = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int timeBonus = *reinterpret_cast<const int32_t*>(gameImage + 0x3B40D0);
    const bool timerZero = (*reinterpret_cast<const int32_t*>(gameImage + 0x1C9C58) == 0);
    const auto rec = g_survival.session.applyWinRecovery(endHp, endRedHp, maxHp, endCircuit,
                                                         timeBonus, timerZero);
    if (writeBackHp) {
        writeSurvivalFighterHp(side, rec.nextHp, rec.nextRedHp, false, 0);
    }
}

// --- KO Banner & Match Commit ---

// Native KO Win Banner Start (0x0CDAA8 -> 0x1006D0):
//   1. Corrects PERFECT BONUS & TOTAL for current Survival win count before banner & 0x0CDB2C add.
//   2. Applies exact PS2 Survival HP & RedHP recovery directly to fighter body so native lifebar visibly refills.
void __cdecl survivalWinBannerHook() {
    if (!gameImage) {
        return;
    }
    if (g_survival.session.isBattleActive()) {
        const uint32_t bannerType = *reinterpret_cast<const uint32_t*>(gameImage + 0x3B5038);
        if (bannerType == 0x10u) { // Human player won!
            auto& perfect = *reinterpret_cast<int32_t*>(gameImage + 0x3B40B8);
            if (perfect > 0) {
                const int ps2Perfect = survival::perfectBonusForWins(g_survival.session.wins);
                const int delta = ps2Perfect - perfect;
                if (delta != 0) {
                    perfect = ps2Perfect;
                    *reinterpret_cast<int32_t*>(gameImage + 0x3B40DC) += delta;
                    *reinterpret_cast<int32_t*>(gameImage + 0x3B504C) = ps2Perfect;
                    *reinterpret_cast<int32_t*>(gameImage + 0x3B5050) += delta;
                }
            }
            if (!g_survival.session.koRecoveryApplied) {
                applySurvivalWinRecoveryFromBody(g_survival.session.side & 1u, true);
            }
        }
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalWinBannerTarget)();
}

// Share presentation only. The native dispatcher has committed the
// winning side's tally at 0CDB2C before the 07AFA0 scene transition.
void enterNativeResult(SurvivalRankMode mode, uint32_t elapsedFrames, uint64_t score64) noexcept {
    g_survival.rankMode = mode;
    const unsigned side = g_survival.session.side & 1u;
    const BYTE* sideStats =
        gameImage + mbaa::rva::battle::kStats + static_cast<size_t>(side) * 0x20C;
    const uint32_t maxCombo = *reinterpret_cast<const uint32_t*>(sideStats + 0x50);
    const uint32_t maxDamage = *reinterpret_cast<const uint32_t*>(sideStats + 0x54);

    g_survival.session.enterResultDemo(elapsedFrames, score64, maxCombo, maxDamage);
    syncSurvivalAsmMirrors();
    auto& summary = g_survival.session.finalSummary;
    survival::formatUtcTimestamp(summary.timestamp);
    g_survival.resultDigits[0].set(summary.wins);
    g_survival.resultDigits[1].set(summary.maxComboHits);
    g_survival.resultDigits[2].set(summary.maxDamage);
    g_survival.resultDigits[3].set(summary.score64);
    // Keep route[0] < route[1] so CWinDemo stays in normal result path (never Arcade Clear ending).
    auto* route = reinterpret_cast<DWORD*>(gameImage + kArcadeRouteOffset +
                                           static_cast<size_t>(side) * kArcadeRouteStride);
    route[0] = 0;
    route[1] = 2;
}

bool handleSurvivalCommitFight() noexcept {
    if (!g_survival.session.isBattleActive()) {
        return false;
    }
    if (*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 5) {
        return false;
    }

    const unsigned side = g_survival.session.side & 1u;
    const unsigned winner =
        g_survival.session.battleDraw ? 0xFFu : static_cast<unsigned>(gameImage[kVnBattleWinner]);
    const DWORD curRouteFrames = arcadeRoute(side)[0x1220 / 4];
    const uint32_t elapsedFrames = (curRouteFrames > g_survival.matchStartRouteFrames)
                                       ? (curRouteFrames - g_survival.matchStartRouteFrames)
                                       : 600u;

    if (winner == side) {
        if (!g_survival.session.koRecoveryApplied) {
            applySurvivalWinRecoveryFromBody(side, false);
        } else if (const BYTE* body = survivalActiveFighterBody(side)) {
            // Capture any circuit change after KO banner while keeping recovered HP/RedHP.
            const int endCircuit = *reinterpret_cast<const int32_t*>(body + 0xDC);
            g_survival.session.carriedCircuit = std::clamp(
                endCircuit, 0, survival::maxCircuitForMoon(g_survival.session.playerMoon));
        }
        const auto nextOpp = g_survival.session.advanceAfterWin(elapsedFrames);
        configureSurvivalEncounter(side, nextOpp);
        return true;
    }

    const BYTE* stats = gameImage + mbaa::rva::battle::kStats + static_cast<size_t>(side) * 0x20C;
    const auto score =
        survival::composeNativeScore64(*reinterpret_cast<const uint32_t*>(stats + 0x14),
                                       *reinterpret_cast<const uint32_t*>(stats + 0x30),
                                       *reinterpret_cast<const uint32_t*>(stats + 0x34));
    enterNativeResult(SurvivalRankMode::Survival, elapsedFrames, score);
    return true;
}
} // namespace mbaacc
