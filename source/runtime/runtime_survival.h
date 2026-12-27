#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// 100% Native PS2-Authentic Survival Mode (all 31 AACC characters x 3 Moon Styles):
//   - Native in-battle HUD (STAGE XX, 1P/2P SCORE, N WINS) & official native scoring (0x5BF014..54)
//   - Native post-win YOU WIN / LIFE+TIME+TECH+PERFECT+TOTAL tally + exact PS2 HP/RedHP recovery
//   - Authentic PS2 SURVIVAL MODE RESULT (ported SURVIVAL00.DDS over native win_aa portrait/waves/BGM98)
//   - Native Continue-skip -> GAME OVER + native P07NAM00 3-letter Name Entry -> isolated survival_records.json
//   - Native Screen 0x0B (RANKING BOARD) with rank_mode00.dds (ARCADE/SURVIVAL), rank_font00.dds Win XX,
//     Left/Right tab switching, and zero pollution of System\_AAPlayData.dat or System\_App.ini.

#include "survival/survival_records.h"
#include "survival/survival_state.h"

enum class SurvivalRankMode : unsigned {
    Arcade = 0,
    Survival = 1,
};

struct SurvivalDigits {
    char text[24]{};
    int length = 0;

    void set(uint64_t value) noexcept {
        length = sprintf_s(text, "%llu", static_cast<unsigned long long>(value));
    }
};

struct SurvivalRuntime {
    survival::Session session;
    SurvivalRankMode rankMode = SurvivalRankMode::Arcade;
    std::vector<survival::Record> rankBoard;
    SurvivalDigits resultDigits[4]{};
    SurvivalDigits rankDigits[survival::kMaxRecords]{};
    void* survival00Tex = nullptr;
    ULONGLONG textureRetryAt = 0;

    bool returnToSurvival = false;
    bool postLossRankingPending = false;
    bool nameEntryPending = false;

    uint32_t matchStartRouteFrames = 0;
} g_survival;

// Plain POD mirrors synced alongside g_survival.session so naked inline-call hooks at
// 0x07D1B8 / 0x0CFCC4 / 0x0CFCEA never call into C++ and preserve all GPRs & XMM0..XMM7.
DWORD g_survivalBattleFlag = 0u;
DWORD g_survivalBattleWins = 0u;

inline void syncSurvivalAsmMirrors() noexcept {
    g_survivalBattleFlag = g_survival.session.isBattleActive() ? 1u : 0u;
    g_survivalBattleWins = g_survival.session.wins;
}

constexpr char kSurvivalMenuPage[] = "MENU_SURVIVAL";
constexpr char kSurvivalStartAction[] = "SURVIVAL_START";
constexpr char kSurvivalRankingAction[] = "SURVIVAL_RANKING";
constexpr char kSurvivalRankModeFmt[] = "%srank_mode00";

// Verified 5-byte E8 call hooks, 3 inline-call hooks, & 1 string-operand patch in stock Steam MBAA.exe
constexpr DWORD kSurvivalCssCommitCalls[] = {0x080119};
constexpr DWORD kSurvivalCssCommitTarget = 0x0828D0;
constexpr DWORD kSurvivalCssExitCalls[] = {0x08029C};
constexpr DWORD kSurvivalCssExitTarget = 0x0830D0;
constexpr DWORD kSurvivalCssCopyTarget = 0x083070;
constexpr DWORD kSurvivalRoundInitCalls[] = {0x07A4BA};
constexpr DWORD kSurvivalRoundInitTarget = 0x07DC40;
constexpr DWORD kSurvivalCpuStyleMirrorCalls[] = {0x0861D6};
constexpr DWORD kApmBezelLoadCalls[] = {0x08B3E9};
constexpr DWORD kApmBezelLoadTarget = 0x08B940;

// Inline-call sites (stock opcode prefixes verified in checkPatch + full relocated span in validateBatch):
//   0x07D1B8 (6 B): mov esi, dword ptr [eax + 0x7D5EE0] -> feeds min(wins, 98) for centered STAGE 1..99
//   0x0CFCC4 (5 B): mov eax, dword ptr [0x5CA794]       -> routes Survival battle into native 0x30 atk/def scaling
//   0x0CFCEA (6 B): mov edx, dword ptr [eax + 0x7D5EE0] -> feeds wins to +0.3%/win CPU ATK & -0.05/win CPU DEF
constexpr DWORD kSurvivalStageHudIndexSite = 0x07D1B8;
constexpr BYTE kStockSurvivalStageHudIndexOp[] = {0x8B, 0xB0};
constexpr DWORD kSurvivalDamageScaleModeSite = 0x0CFCC4;
constexpr BYTE kStockSurvivalDamageScaleModeOp[] = {0xA1};
constexpr DWORD kSurvivalDamageScaleWinsSite = 0x0CFCEA;
constexpr BYTE kStockSurvivalDamageScaleWinsOp[] = {0x8B, 0x90};

constexpr DWORD kSurvivalWinBannerCalls[] = {0x0CDAA8};
constexpr DWORD kSurvivalWinBannerTarget = 0x1006D0;
constexpr DWORD kSurvivalWinDemoSetupCalls[] = {0x092274};
constexpr DWORD kSurvivalWinDemoSetupTarget = 0x092940;
constexpr DWORD kSurvivalWinDemoInitCalls[] = {0x092281};
constexpr DWORD kSurvivalWinDemoInitTarget = 0x092D20;
constexpr DWORD kSurvivalWinDemoRenderCalls[] = {0x0931C4};
constexpr DWORD kSurvivalWinDemoRenderTarget = 0x0DE370;
constexpr DWORD kSurvivalWinHeaderSuppressCalls[] = {0x0DEE49, 0x0DEE82, 0x0DEED1};
constexpr DWORD kSurvivalWinDemoWaitCalls[] = {0x093423};
constexpr DWORD kSurvivalWinDemoWaitTarget = 0x093630;
constexpr DWORD kSurvivalWinDemoAdvanceCalls[] = {0x0936F2};
constexpr DWORD kSurvivalWinDemoAdvanceTarget = 0x093780;
constexpr DWORD kSurvivalNameCommitCalls[] = {0x07561D};
constexpr DWORD kSurvivalNameCommitTarget = 0x0F7C20;

constexpr DWORD kSurvivalRankSceneCalls[] = {0x08B48D};
constexpr DWORD kSurvivalRankSceneTarget = 0x08FD00;
constexpr DWORD kSurvivalRankLoadCalls[] = {0x08F96A};
constexpr DWORD kSurvivalRankLoadTarget = 0x10A1B0;
constexpr DWORD kSurvivalRankRenderCalls[] = {0x08FC76};
constexpr DWORD kSurvivalRankRenderTarget = 0x10BC40;
constexpr DWORD kSurvivalRankTop1ScoreCalls[] = {0x10C377};
constexpr DWORD kSurvivalRankTop1ScoreTarget = 0x10B710;
constexpr DWORD kSurvivalRankSubScoreCalls[] = {0x10CD5B};
constexpr DWORD kSurvivalRankSubScoreTarget = 0x10BA40;

constexpr DWORD kSurvivalRankModePush = 0x10A45B;
constexpr DWORD kSurvivalRankModeOperand = 0x10A45C;
constexpr DWORD kSurvivalRankModeOrigLiteral = 0x18AF8C;
constexpr BYTE kSurvivalRankModePushOp[] = {0x68};

#pragma pack(push, 1)
struct NativeRankingEntry {
    uint64_t score;
    char name[8];
    uint32_t charId;
    uint32_t moonId;
    uint32_t colorId;
    uint32_t pad;
};
static_assert(sizeof(NativeRankingEntry) == 0x20);

struct NativeNameEntryInit {
    uint32_t rank1Based;
    uint32_t reserved;
    uint64_t score64;
    uint32_t charId;
    uint32_t moonId;
    uint32_t colorId;
    uint32_t pad;
};
static_assert(sizeof(NativeNameEntryInit) == 0x20);
#pragma pack(pop)

void releaseSurvivalTextures() noexcept {
    g_survival.textureRetryAt = 0;
    if (g_survival.survival00Tex && gameImage) {
        i18n::freeTexture(g_survival.survival00Tex);
        g_survival.survival00Tex = nullptr;
    }
}

void ensureSurvival00Texture() noexcept {
    if (g_survival.survival00Tex || !gameImage) return;
    if (GetTickCount64() < g_survival.textureRetryAt) return;
    // 0x119D30 requires two caller-cleaned stack args (chunkSize=0, sleepMs=0); i18n::nativeTexture wraps the exact ABI.
    g_survival.survival00Tex = i18n::nativeTexture(".\\grp\\win_aa\\survival00", 0, 0);
    if (!g_survival.survival00Tex) g_survival.textureRetryAt = GetTickCount64() + 1000;
}

bool isSurvivalActive() noexcept {
    return g_survival.session.isActive() || g_survival.postLossRankingPending || g_survival.nameEntryPending;
}

bool isSurvivalCssActive() noexcept {
    return g_survival.session.isCssActive();
}

bool isSurvivalBattleActive() noexcept {
    return g_survival.session.isBattleActive();
}

bool isSurvivalRankingActive() noexcept {
    return gameImage && *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) == 0x0Bu;
}

void recordSurvivalDraw() noexcept {
    if (g_survival.session.isBattleActive()) g_survival.session.battleDraw = true;
}

void setSurvivalCssSide(unsigned side) noexcept {
    if (!g_survival.session.isCssActive()) return;
    g_survival.session.side = side & 1u;
    if (gameImage) {
        *reinterpret_cast<int32_t*>(gameImage + 0x3D7110 + (side & 1u) * 0x12A0) = -1;
    }
}

void abortSurvivalSession() noexcept {
    releaseSurvivalTextures();
    if (gameImage && g_survival.session.isGameOverActive() && g_survival.nameEntryPending) {
        // Only the qualifying player's native slot was claimed by Survival.
        BYTE* slot = gameImage + 0x3B4830 + g_survival.session.side * 0x40;
        if (slot[0] != 0 && *reinterpret_cast<uint32_t*>(slot + 0x30) != 3u) {
            slot[0] = 0;
            *reinterpret_cast<uint32_t*>(slot + 0x30) = 3u;
        }
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
    }
    g_survival.session.reset();
    syncSurvivalAsmMirrors();
    g_survival.postLossRankingPending = false;
    g_survival.nameEntryPending = false;
}

void beginSurvivalCss(unsigned side) noexcept {
    abortSurvivalSession();
    g_survival.session.beginCss(side & 1u);
    syncSurvivalAsmMirrors();
    if (gameImage) {
        *reinterpret_cast<int32_t*>(gameImage + 0x3D7110 + (side & 1u) * 0x12A0) = -1;
    }
}

void onSurvivalPauseCharaSelect() noexcept {
    if (!g_survival.session.isBattleActive()) return;
    const unsigned side = g_survival.session.side & 1u;
    beginSurvivalCss(side);
}

void beginSurvivalRanking() noexcept {
    abortSurvivalSession();
    if (!gameImage) return;
    g_survival.rankMode = SurvivalRankMode::Survival;
    g_survival.returnToSurvival = true;
    // Exact Main Menu RANKING transition sequence (MBAA.exe 0x08548A..0x0854B9).
    reinterpret_cast<void (__cdecl*)()>(gameImage + 0x083F30)();
    *reinterpret_cast<uint32_t*>(gameImage + 0x3CD868) = 0x19u; // return target = Main Menu
    *reinterpret_cast<uint32_t*>(gameImage + 0x1CA9B4) = 0x0Bu; // Scene 0x0B = native Ranking
    *reinterpret_cast<uint32_t*>(gameImage + 0x3CD84C) = 1u;    // interactive scroll mode
    gameImage[0x1C9C96] = 1u;                                   // trigger native Ranking init
}

uint32_t resolveValidSurvivalStage(uint32_t preferred) noexcept {
    if (!gameImage) return preferred;
    const auto* stageTable = reinterpret_cast<void* const*>(gameImage + 0x3B6230);
    if (preferred < 100u && stageTable[preferred] != nullptr) return preferred;
    for (uint32_t fallback : survival::kStagePool) {
        if (fallback < 100u && stageTable[fallback] != nullptr) return fallback;
    }
    return 1u;
}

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
    reinterpret_cast<void (__cdecl*)()>(gameImage + kApmBezelLoadTarget)();
    if (isTagBattleActive()) loadTagSideBezels();
}

void resetNativeRunStats(unsigned side) noexcept {
    if (!gameImage) return;
    const unsigned pSide = side & 1u;
    // Explicitly zero the entire per-player battle stats block (including 0x5BF014 score_hi,
    // 0x5BF030/34 score_lo, and 0x5BF050/54 maxComboHits/maxDamage which MBAA.exe never clears!)
    // and clear stale dialogue phase (0x5BF848, parity with 0x082F8C).
    std::memset(gameImage + 0x1BF000 + static_cast<size_t>(pSide) * 0x20C, 0, 0x20C);
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7104 + static_cast<size_t>(pSide) * 0x12A0) = 0u;
    *reinterpret_cast<DWORD*>(gameImage + kArcadeDialoguePhase) = 0u;
}

void configureSurvivalEncounter(unsigned side, const survival::OpponentSpec& opp) noexcept {
    if (!gameImage) return;
    const unsigned pSide = side & 1u;
    const unsigned oppSide = pSide ^ 1u;
    const uint32_t stage = resolveValidSurvivalStage(opp.stage);
    const uint32_t bgm = survival::bgmForStage(stage);

    constexpr DWORD routeOffset = 0x3D5EE0, routeStride = 0x12A0;
    using ResetRoute = void (__thiscall*)(void*);
    const auto resetRoute = reinterpret_cast<ResetRoute>(gameImage + kVnArcadeRouteReset);
    resetRoute(gameImage + routeOffset);
    resetRoute(gameImage + routeOffset + routeStride);

    const unsigned fighterOption = reinterpret_cast<unsigned (__cdecl*)()>(gameImage + kFighterOption)();
    auto* pFighter = arcadeFighter(pSide);
    std::memset(pFighter, 0, sizeof(DWORD) * 11);
    pFighter[0] = 0u; // Human player (0 = Human, 1 = CPU) — verified at 0x0861F9, 0x09FE64, 0x0C3031, 0x07E2AA!
    pFighter[1] = g_survival.session.playerColor;
    pFighter[2] = g_survival.session.playerChar;
    pFighter[4] = pSide;
    pFighter[5] = g_survival.session.playerMoon;
    pFighter[7] = 100u;
    pFighter[8] = fighterOption;

    auto* oppFighter = arcadeFighter(oppSide);
    std::memset(oppFighter, 0, sizeof(DWORD) * 11);
    oppFighter[0] = 1u; // CPU opponent
    oppFighter[1] = opp.color;
    oppFighter[2] = opp.charId;
    oppFighter[4] = oppSide;
    oppFighter[5] = opp.moon;
    oppFighter[7] = 100u;
    oppFighter[8] = fighterOption;

    // Ensure Arcade 1P/2P mode and human side are aligned before Screen 8 loads the battle.
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x10u;
    gameImage[kVnMenuInitFlag + 1] = static_cast<BYTE>(pSide);
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9C54) = pSide;

    auto* route = reinterpret_cast<DWORD*>(gameImage + routeOffset + pSide * routeStride);
    route[0] = 0;             // current stage index (always 0 -> never OOB even at 999 wins!)
    route[1] = 1;             // single-stage route per match
    DWORD* enc = route + 3;
    enc[0] = opp.charId;
    enc[1] = 0xFFu;
    enc[2] = 0;
    enc[3] = 0;
    enc[4] = stage;
    enc[5] = bgm;
    enc[6] = 0u;              // MUST be 0: bit 0x400 forces Archetype: Earth -> Arcueid swap & Arcade Ending!
    enc[7] = 0xFFFFFFFFu;     // no pre-fight dialogue
    enc[8] = 0;

    // Preserve native HUD win-streak counter (0x7D7104) & player CSS identity (0x7D7110/14/18).
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7104 + pSide * routeStride) = g_survival.session.wins;
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7110 + pSide * routeStride) = g_survival.session.playerChar;
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7114 + pSide * routeStride) = g_survival.session.playerColor;
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7118 + pSide * routeStride) = g_survival.session.playerMoon;

    // Keep both active flags = 1 so 0x0E8B00 never draws "PLEASE WAIT" during Battle or CWinDemo.
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8; // native match loader
    gameImage[kVnMenuInitFlag] = 1;
    syncSurvivalAsmMirrors();
}

void __fastcall survivalCssCommitHook(void* self) {
    if (isTeamCssActive()) return teamCommitCss();
    if (handleTagCssCommit()) return;
    if (!g_survival.session.isCssActive()) {
        reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalCssCommitTarget)(self);
        return;
    }
    // Copy confirmed CSS (charId, moon, color) into arcadeFighter without loading *_table.txt.
    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalCssCopyTarget)();
}

void __fastcall survivalCssExitHook(void* self) {
    if (isTeamCssActive()) return teamExitCss();
    if (handleTagCssExit()) return;
    if (!g_survival.session.isCssActive()) {
        reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalCssExitTarget)(self);
        return;
    }
    const unsigned side = g_survival.session.side & 1u;
    const auto* fighter = arcadeFighter(side);
    resetNativeRunStats(side);
    const uint32_t seed = static_cast<uint32_t>(GetTickCount64() ^ (GetCurrentProcessId() * 2654435761u));
    const auto opp = g_survival.session.beginRun(side, fighter[2], fighter[5], fighter[1], seed);
    configureSurvivalEncounter(side, opp);

    char msg[160];
    sprintf_s(msg, "Survival start: P%u cid=%u moon=%u color=%u vs cid=%u moon=%u stage=%u\r\n",
              side + 1, g_survival.session.playerChar, g_survival.session.playerMoon,
              g_survival.session.playerColor, opp.charId, opp.moon, opp.stage);
    logLine(msg);
}

BYTE* survivalActiveFighterBody(unsigned side) noexcept {
    if (!gameImage) return nullptr;
    BYTE* primary = gameImage + kVnFirstFighterBody + static_cast<size_t>(side & 1u) * kVnFighterStride;
    BYTE* partner = *reinterpret_cast<BYTE**>(primary + 0x328);
    if (!partner) return primary;
    const BYTE port = primary[0x2F0];
    if (port > 1u) return primary;
    const DWORD activeSlot = *reinterpret_cast<const DWORD*>(gameImage + 0x1BF000 + static_cast<size_t>(port) * 0x20C);
    return (activeSlot == static_cast<DWORD>(primary[0])) ? primary : partner;
}

void writeSurvivalFighterHp(unsigned side, int hp, int redHp, bool includeCircuit, int circuit) noexcept {
    const auto applyToSlot = [&](unsigned slotIdx) {
        BYTE* slot = gameImage + 0x1BC370 + static_cast<size_t>(slotIdx) * kVnFighterStride;
        if (slotIdx >= 2u && slot[0] == 0) return;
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
    if (!g_survival.session.isBattleActive() || !gameImage) return;

    const unsigned side = g_survival.session.side & 1u;
    g_survival.session.onMatchStart();
    g_survival.matchStartRouteFrames = arcadeRoute(side)[0x1220 / 4];

    // Sync native HUD win-streak counter (0x7D7104) before BattleScene HUD reads it.
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7104 + static_cast<size_t>(side) * 0x12A0) = g_survival.session.wins;

    // Stock Steam 0002.p data/p_arc.cpf (Archetype: Earth C/F/H) ships with hdr[0] = 100 (0x64),
    // triggering RollGuard (0x0A7940)'s Training "All Guard" 100% omni-guard sentinel at all difficulties.
    // Normalize Survival CPU's loaded CPF base guard rate to 40 (matching all 30 other playable chars).
    const unsigned oppSide = side ^ 1u;
    auto& cpuGuardRate = *reinterpret_cast<int32_t*>(
        gameImage + 0x1CBA50 + static_cast<size_t>(oppSide) * 0x2E3CC);
    if (cpuGuardRate > 40) cpuGuardRate = 40;

    const int maxHp = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int capHp = maxHp > 0 ? maxHp : survival::kMaxHp;
    const int hp = std::clamp(g_survival.session.carriedHp, 1, capHp);
    const int redHp = std::clamp(g_survival.session.carriedRedHp, hp, capHp);
    const int maxCircuit = survival::maxCircuitForMoon(g_survival.session.playerMoon);
    const int circuit = std::clamp(g_survival.session.carriedCircuit, 0, maxCircuit);

    writeSurvivalFighterHp(side, hp, redHp, true, circuit);

    // Snap all 6 HUD HP/Red/Yellow ratios + circuit immediately so Frame 0 has zero 100%-flash.
    BYTE* hud = gameImage + 0x1CB3C0 + static_cast<size_t>(side) * 0x5C;
    const float hpRatio = static_cast<float>(hp) / static_cast<float>(capHp);
    const float redRatio = static_cast<float>(redHp) / static_cast<float>(capHp);
    const float circuitRatio = maxCircuit > 0 ? static_cast<float>(circuit) / static_cast<float>(maxCircuit) : 0.0f;
    *reinterpret_cast<float*>(hud + 0x04) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x08) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x10) = redRatio;
    *reinterpret_cast<float*>(hud + 0x14) = redRatio;
    *reinterpret_cast<float*>(hud + 0x1C) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x20) = hpRatio;
    *reinterpret_cast<int32_t*>(hud + 0x30) = 0;
    *reinterpret_cast<float*>(hud + 0x34) = circuitRatio;
    *reinterpret_cast<int32_t*>(hud + 0x3C) = circuit;
}

void applySurvivalBattleRules() noexcept {
    if (!g_survival.session.isBattleActive() || !gameImage) return;
    // Override ONLY transient match globals (never touching persistent [0x1BB170] settings).
    *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = 1; // 1 round per match
    *reinterpret_cast<DWORD*>(gameImage + 0x1C5148) = 2; // Normal damage
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C64) = 3; // Standard 99s timer speed
    *reinterpret_cast<int32_t*>(gameImage + 0x1CA980) = g_survival.session.currentDifficulty();
}

bool handleSurvivalCpuStyle(unsigned port) noexcept {
    if (!g_survival.session.isBattleActive() || !gameImage) return false;
    auto* fighter = arcadeFighter(port);
    fighter[5] = g_survival.session.currentOpponent.moon;
    fighter[1] = g_survival.session.currentOpponent.color;
    return true;
}

// Native HUD "STAGE XX" index (0x07D1B8: mov esi, [eax + 0x7D5EE0], 6 bytes):
// Feeds min(wins, 98) BEFORE 0x07D1C5 so STAGE 10..99 is centered AND formatted cleanly as 1..99!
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

// Authentic PS2 & Steam Survival Attack/Defense Scaling (0x0CFCC4 + 0x0CFCEA):
// Routes Survival battles into native 0x30 scaling (+0.3%/win CPU ATK, -0.05/win CPU DEF out of /32)
// instead of Arcade's stage-0 handicap table ([0x5729A8]), without touching XMM0..XMM7 or any GPR!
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

void applySurvivalWinRecoveryFromBody(unsigned side, bool writeBackHp) noexcept {
    const BYTE* body = survivalActiveFighterBody(side);
    if (!body) return;
    const int endHp = *reinterpret_cast<const int32_t*>(body + 0xB8);
    const int endRedHp = *reinterpret_cast<const int32_t*>(body + 0xBC);
    const int endCircuit = *reinterpret_cast<const int32_t*>(body + 0xDC);
    const int maxHp = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int timeBonus = *reinterpret_cast<const int32_t*>(gameImage + 0x3B40D0);
    const bool timerZero = (*reinterpret_cast<const int32_t*>(gameImage + 0x1C9C58) == 0);
    const auto rec = g_survival.session.applyWinRecovery(
        endHp, endRedHp, maxHp, endCircuit, timeBonus, timerZero);
    if (writeBackHp) writeSurvivalFighterHp(side, rec.nextHp, rec.nextRedHp, false, 0);
}

// Native KO Win Banner Start (0x0CDAA8 -> 0x1006D0):
//   1. Corrects PERFECT BONUS & TOTAL for current Survival win count before banner & 0x0CDB2C add.
//   2. Applies exact PS2 Survival HP & RedHP recovery directly to fighter body so native lifebar visibly refills.
void __cdecl survivalWinBannerHook() {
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
            applySurvivalWinRecoveryFromBody(g_survival.session.side & 1u, true);
        }
    }
    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalWinBannerTarget)();
}

bool handleSurvivalCommitFight() noexcept {
    if (!g_survival.session.isBattleActive()) return false;
    if (*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 5) return false;

    const unsigned side = g_survival.session.side & 1u;
    const unsigned winner = g_survival.session.battleDraw
                                ? 0xFFu
                                : static_cast<unsigned>(gameImage[kVnBattleWinner]);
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
            g_survival.session.carriedCircuit =
                std::clamp(endCircuit, 0, survival::maxCircuitForMoon(g_survival.session.playerMoon));
        }
        const auto nextOpp = g_survival.session.advanceAfterWin(elapsedFrames);
        configureSurvivalEncounter(side, nextOpp);
        return true;
    }

    // Loss or draw: snapshot exact official native score/combo/damage and let Screen 5 (CWinDemo)
    // initialize natively into our authentic PS2 SURVIVAL MODE RESULT -> NameEntry -> GAME OVER -> Ranking!
    const BYTE* sideStats = gameImage + 0x1BF000 + static_cast<size_t>(side) * 0x20C;
    const uint32_t scoreHi = *reinterpret_cast<const uint32_t*>(sideStats + 0x14);
    const uint32_t scoreLo0 = *reinterpret_cast<const uint32_t*>(sideStats + 0x30);
    const uint32_t scoreLo1 = *reinterpret_cast<const uint32_t*>(sideStats + 0x34);
    const uint32_t maxCombo = *reinterpret_cast<const uint32_t*>(sideStats + 0x50);
    const uint32_t maxDamage = *reinterpret_cast<const uint32_t*>(sideStats + 0x54);
    const uint64_t score64 = survival::composeNativeScore64(scoreHi, scoreLo0, scoreLo1);

    g_survival.session.enterResultDemo(elapsedFrames, score64, maxCombo, maxDamage);
    syncSurvivalAsmMirrors();
    auto& summary = g_survival.session.finalSummary;
    survival::formatUtcTimestamp(summary.timestamp);
    g_survival.resultDigits[0].set(summary.wins);
    g_survival.resultDigits[1].set(summary.maxComboHits);
    g_survival.resultDigits[2].set(summary.maxDamage);
    g_survival.resultDigits[3].set(summary.score64);
    // Keep route[0] < route[1] so CWinDemo stays in normal result path (never Arcade Clear ending).
    auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + static_cast<size_t>(side) * 0x12A0);
    route[0] = 0;
    route[1] = 2;
    return true;
}

// --- Native CWinDemo Hooks: Authentic PS2 SURVIVAL MODE RESULT (SLPM_551.84) ---

void __fastcall survivalWinDemoSetupHook(void* winDemo) {
    if (isTeamBattleActive()) return teamWinDemoSetup(winDemo);
    if (handleTagWinDemoSetup(winDemo)) return;
    if (g_survival.session.isResultDemoActive()) {
        // Set CWinDemo mode = 1 (Survival Result: suppresses win quote & voice in 0x0931C9).
        *reinterpret_cast<int32_t*>(static_cast<BYTE*>(winDemo) + 0x40) = 1;
        return;
    }
    reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalWinDemoSetupTarget)(winDemo);
}

void __fastcall survivalWinDemoInitHook(void* winDemo) {
    if (isTeamBattleActive()) return teamWinDemoInit(winDemo);
    if (g_survival.session.isResultDemoActive() && gameImage) {
        // Load PLAYER's own animated win_chara, win_charaR, win_name, waves, and BGMME98!
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC310) = 2u;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC314) = g_survival.session.finalSummary.characterId;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC318) = 0u;
        reinterpret_cast<void (__stdcall*)(int)>(gameImage + 0x0DD7A0)(0);
        ensureSurvival00Texture();
        return;
    }
    // Set TAG active winner identity BEFORE stock 0x092D20 calls 0x0DD7A0 to load win portraits!
    if (isTagBattleActive()) onTagWinDemoInit(static_cast<BYTE*>(winDemo));
    reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalWinDemoInitTarget)(winDemo);
}

void drawSurvivalResultNumber(void* tex, const SurvivalDigits& digits, int rightEdgeX, int topY,
                              BYTE alpha, int zOrder) noexcept {
    if (!tex || alpha == 0) return;
    const int len = digits.length;
    const DWORD argb = (static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu;

    // Each digit glyph in survival00.dds occupies a 24x24 cell at (d * 24, 192, 24, 24),
    // matching the exact 24px height & baseline of the row labels and Count/Hits/Damage units.
    for (int i = 0; i < len; ++i) {
        const int d = digits.text[len - 1 - i] - '0';
        if (d < 0 || d > 9) continue;
        const int x = rightEdgeX - 24 - i * 15;
        const int box[11] = {x, topY, 24, 24, d * 24, 192, 24, 24, static_cast<int>(argb), 0, zOrder};
        drawQuad(tex, box);
    }
}

void drawPs2SurvivalResultOverlay() noexcept {
    if (!gameImage) return;
    ensureSurvival00Texture();
    void* tex = g_survival.survival00Tex;
    if (!tex) return;

    // Align PS2's f=110/124 start with Steam MBAA.exe's win_aa timing (portrait lands ~f=60, box at f=72).
    const int f = *reinterpret_cast<const int32_t*>(gameImage + 0x3DC3FC) + 50;
    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);

    // Layer hierarchy (strictly ascending so same-Z LIFO batching in 0x06D420 never dims border lines):
    //   0x23C: native win_aa portrait/waves
    //   0x23D: semi-transparent dark backdrop band (0xCC000000)
    //   0x23E: crisp 100% white horizontal border lines (y=18, y=279, y=429)
    //   0x23F: header, native MBAACC nameplate, row labels, Count/Hits/Damage units, crimson digits
    // 1. Header "SURVIVAL MODE RESULT" (8400) & native MBAACC win_name: f > 110, 20f (+4.5 deg/frame)
    if (f > 110) {
        const float hdrSin = f >= 130 ? 1.0f : std::sin(static_cast<float>(f - 110) * 4.5f * kDegToRad);
        const int hdrX = static_cast<int>(-160.0f + 170.0f * hdrSin);
        const int hdrBox[11] = {hdrX, 17, 240, 32, 0, 224, 240, 32, static_cast<int>(0xFFFFFFFFu), 0, 0x23F};
        drawQuad(tex, hdrBox);

        // Native MBAACC win_name (0x7DC450, 256x32, right-aligned inside 256px):
        // lands at Steam MBAA.exe's exact native X=368 (368..624, 16px right margin) and Y=246 (above y=279 line).
        if (void* nameTex = *reinterpret_cast<void**>(gameImage + 0x3DC450)) {
            const int nameX = static_cast<int>(640.0f - 272.0f * hdrSin);
            const int nameBox[11] = {
                nameX, 246, 256, 32, 0, 0, 256, 32, static_cast<int>(0xFFFFFFFFu), 0, 0x23F
            };
            drawQuad(nameTex, nameBox);
        }
    }

    if (f < 124) return;

    // 2. PS2 Backdrop Band (0, 272, 640, 167, 0xCC000000) & crisp white border lines (y=279, y=429, y=18)
    const int bandBox[11] = {0, 272, 640, 167, 0, 0, 0, 0, static_cast<int>(0xCC000000u), 0, 0x23D};
    const int topLine[11] = {0, 279, 640, 2, 0, 0, 0, 0, static_cast<int>(0xFFFFFFFFu), 0, 0x23E};
    const int botLine[11] = {0, 429, 640, 2, 0, 0, 0, 0, static_cast<int>(0xFFFFFFFFu), 0, 0x23E};
    drawQuad(nullptr, bandBox);
    drawQuad(nullptr, topLine);
    drawQuad(nullptr, botLine);

    const float topHdrAlphaF = (std::min)(static_cast<float>(f - 124) * 0.05f, 1.0f);
    const BYTE topHdrAlpha = static_cast<BYTE>(topHdrAlphaF * 255.0f);
    const DWORD topHdrArgb = (static_cast<DWORD>(topHdrAlpha) << 24) | 0x00FFFFFFu;
    const int hdrRule[11] = {0, 18, 640, 2, 0, 0, 0, 0, static_cast<int>(topHdrArgb), 0, 0x23E};
    drawQuad(nullptr, hdrRule);

    // 3. Staggered 4 rows: Labels (8401..8404), Units (8406..8408), Crimson Digits (8410..8419)
    struct RowSpec {
        int labelStartF;
        int numStartF;
        int labelV;
        int labelW;
        int unitV;
        int unitW;
        int rowY;
    };
    static constexpr RowSpec rows[] = {
        {124, 129,  0,  96, 120, 48, 294},
        {129, 134, 24, 128, 144, 64, 322},
        {134, 139, 48, 112, 168, 64, 350},
        {139, 144, 72,  64,  -1,  0, 378},
    };
    static_assert(std::size(rows) == std::size(g_survival.resultDigits));

    for (size_t i = 0; i < std::size(rows); ++i) {
        const auto& r = rows[i];
        if (f >= r.labelStartF) {
            const int age = f - r.labelStartF;
            const int offX = age >= 15 ? 0 : static_cast<int>(
                640.0f * (1.0f - std::sin(static_cast<float>(age) * 6.0f * kDegToRad)));
            const int lblBox[11] = {
                250 + offX, r.rowY, r.labelW, 24, 0, r.labelV, r.labelW, 24,
                static_cast<int>(0xFFFFFFFFu), 0, 0x23F
            };
            drawQuad(tex, lblBox);
            if (r.unitV >= 0) {
                const int unitBox[11] = {
                    560 + offX, r.rowY, r.unitW, 24, 0, r.unitV, r.unitW, 24,
                    static_cast<int>(0xFFFFFFFFu), 0, 0x23F
                };
                drawQuad(tex, unitBox);
            }
        }
        if (f >= r.numStartF) {
            const float aF = (std::min)(static_cast<float>(f - r.numStartF) * 0.06f, 1.0f);
            const BYTE a = static_cast<BYTE>(aF * 255.0f);
            drawSurvivalResultNumber(tex, g_survival.resultDigits[i], 556, r.rowY, a, 0x23F);
        }
    }
}

bool __cdecl shouldSuppressWinHeaderQuad() noexcept {
    return g_survival.session.isResultDemoActive();
}

__declspec(naked) void survivalSuppressWinHeaderQuad() {
    __asm {
        push ecx
        push edx
        call shouldSuppressWinHeaderQuad
        pop edx
        pop ecx
        test al, al
        jnz skip_draw
        jmp dword ptr [gameDrawQuad]
    skip_draw:
        xor eax, eax
        ret
    }
}

void silenceSurvivalWaitOverlay() noexcept {
    *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 3u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 3u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
}

void __cdecl survivalWinDemoRenderHook() {
    if (!gameImage) return;
    if (!g_survival.session.isResultDemoActive()) {
        reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalWinDemoRenderTarget)();
        return;
    }
    // Suppress ONLY the giant "1P WIN" splash (0x7DC3C8) and Arcade quote box (0x7DC3D8);
    // keep [0x7DC3F0] intact so win_chara (0x0DE976) & win_charaR (0x0DF599) animate natively,
    // while survivalSuppressWinHeaderQuad suppresses only the 3 top-left win_player00 / Arcade win_name draws!
    auto& splashT = *reinterpret_cast<float*>(gameImage + 0x3DC3C8);
    auto& boxT = *reinterpret_cast<float*>(gameImage + 0x3DC3D8);
    const float savedSplash = splashT, savedBox = boxT;
    splashT = 0.0f;
    boxT = 0.0f;
    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalWinDemoRenderTarget)();
    splashT = savedSplash;
    boxT = savedBox;

    drawPs2SurvivalResultOverlay();
}

void __fastcall survivalWinDemoWaitHook(void* winDemo, void*, DWORD btnMask, DWORD readyFlag, DWORD forceFlag) {
    if (g_survival.session.isResultDemoActive() && gameImage) {
        // Never auto-skip SURVIVAL MODE RESULT: hold [esi+0x50] at 0 (disables the 300f timer
        // at 0x093662) and wait for an explicit player button press once all 4 rows finish
        // animating ([0x7DC3FC] >= 105, ~1.75s), polling 0x076130 directly because mode==1
        // skips CWinDemo's own button poll at 0x092622 (edi==0).
        *reinterpret_cast<int32_t*>(static_cast<BYTE*>(winDemo) + 0x50) = 0;
        const int32_t animFrame = *reinterpret_cast<const int32_t*>(gameImage + 0x3DC3FC);
        btnMask = 0u;
        readyFlag = 0u;
        forceFlag = 0u;
        if (animFrame >= 105) {
            BYTE dirEdge = 0;
            uint32_t btnP = 0, btnH = 0;
            reinterpret_cast<void (__stdcall*)(BYTE*, uint32_t*, uint32_t*, int)>(
                gameImage + 0x076130)(&dirEdge, &btnP, &btnH, 0);
            if (btnP != 0u) {
                btnMask = btnP;
                readyFlag = 1u;
            }
        }
    }
    reinterpret_cast<void (__thiscall*)(void*, DWORD, DWORD, DWORD)>(
        gameImage + kSurvivalWinDemoWaitTarget)(winDemo, btnMask, readyFlag, forceFlag);
}

survival::Record survivalRunRecord(const survival::FinalSummary& sum) {
    survival::Record rec{};
    rec.score64 = sum.score64;
    rec.characterId = sum.characterId;
    rec.moon = sum.moon;
    rec.color = sum.color;
    rec.wins = sum.wins;
    rec.maxComboHits = sum.maxComboHits;
    rec.maxDamage = sum.maxDamage;
    rec.timeFrames = sum.timeFrames;
    rec.timestamp = sum.timestamp;
    return rec;
}

void __fastcall survivalWinDemoAdvanceHook(void* winDemo) {
    if (!gameImage) return;
    if (!g_survival.session.isResultDemoActive()) {
        reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalWinDemoAdvanceTarget)(winDemo);
        return;
    }
    releaseSurvivalTextures();

    // Execute MBAA.exe's own native mode == 0x30 path inside 0x093780 (skips Continue straight to
    // State 0x0F native GAME OVER with BGM 0x53), restoring mode = 0x10 immediately afterward.
    auto& modeWord = *reinterpret_cast<DWORD*>(gameImage + 0x1CA794);
    const DWORD prevMode = modeWord;
    modeWord = 0x30u;
    reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kSurvivalWinDemoAdvanceTarget)(winDemo);
    modeWord = prevMode;

    // If this run qualifies for Survival Top-10, invoke native P07NAM00 3-letter Name Entry!
    const auto& sum = g_survival.session.finalSummary;
    uint32_t rank1 = 0;
    if (modDirectory[0] && sum.wins) {
        try {
            rank1 = survival::qualifyRank1Based(survival::recordsPath(modDirectory), survivalRunRecord(sum));
        } catch (...) {
            logLine("Survival ranking unavailable.\r\n");
        }
    }
    if (rank1 >= 1u && rank1 <= survival::kMaxRecords) {
        NativeNameEntryInit init{};
        init.rank1Based = rank1;
        init.score64 = sum.score64;
        init.charId = sum.characterId;
        init.moonId = sum.moon;
        init.colorId = sum.color;
        const unsigned side = g_survival.session.side & 1u;
        const size_t sideStride = static_cast<size_t>(side) * 0x1Cu;
        const size_t otherStride = static_cast<size_t>(side ^ 1u) * 0x1Cu;
        // Unlock native 0x4E8B00 NameEntry draw & 0x4E8660 input (including after a Draw!) while keeping CPU side quiet.
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508 + otherStride) = 1u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4510 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4514 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 2u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 2u;

        // Ensure Name Entry slot is in idle state (3) so 0x0F7760 accepts it cleanly.
        BYTE* slot = gameImage + 0x3B4830 + static_cast<size_t>(side) * 0x40;
        *reinterpret_cast<uint32_t*>(slot + 0x30) = 3u;
        reinterpret_cast<void (__fastcall*)(unsigned, const NativeNameEntryInit*)>(
            gameImage + 0x0F7760)(side, &init);
        g_survival.nameEntryPending = true;
    } else {
        // Non-qualifying run: force 0x0E8B00 into case 3 (empty) so "PLEASE WAIT" never renders over GAME OVER.
        silenceSurvivalWaitOverlay();
    }

    g_survival.postLossRankingPending = true;
    g_survival.session.phase = survival::Phase::GameOver;
    syncSurvivalAsmMirrors();
}

int __fastcall survivalNameCommitHook(unsigned side) {
    if (!gameImage) return 0;
    if (!g_survival.nameEntryPending || side != g_survival.session.side) {
        return reinterpret_cast<int (__fastcall*)(unsigned)>(gameImage + kSurvivalNameCommitTarget)(side);
    }
    char initials[16]{};
    reinterpret_cast<void (__fastcall*)(unsigned, char*)>(gameImage + 0x0F7A00)(side, initials);
    int placed = -1;
    try {
        auto rec = survivalRunRecord(g_survival.session.finalSummary);
        survival::sanitizeInitials(rec.name, initials);
        if (modDirectory[0])
            survival::insertAndSaveRecord(survival::recordsPath(modDirectory), rec, &placed);
    } catch (...) {
        placed = -1;
    }
    if (placed < 0) logLine("Survival record was not saved.\r\n");
    g_survival.nameEntryPending = false;
    // 0x07564E immediately zeroes [0x7B4508 + side*0x1C] right after this hook returns; setting
    // [0x7B450C/28] = 3 routes 0x0E8B00 into case 3 (empty) so "PLEASE WAIT" never appears over GAME OVER.
    silenceSurvivalWaitOverlay();
    // Return 1 WITHOUT calling 0x0F7C20 so stock Arcade rankings & _AAPlayData.dat stay 100% untouched.
    return 1;
}

// --- Native Screen 0x0B (RANKING BOARD) Hooks ---

void drawSurvivalRankWinBadge(int x, int y, const SurvivalDigits& digits, BYTE alpha, int zOrder, bool large) noexcept {
    if (!gameImage || alpha == 0) return;
    void* fontTex = *reinterpret_cast<void**>(gameImage + 0x3CD864); // rank_font00.dds
    if (!fontTex) return;
    const DWORD argb = (static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu;

    // Native "Win" glyph in rank_font00.dds: src=(40, 396, 38, 20), digits 0..9: src=(80+d*16, 396, 16, 20)
    const int winW = large ? 38 : 30;
    const int winH = large ? 20 : 16;
    const int digW = large ? 16 : 13;
    const int digStep = large ? 14 : 11;
    const int gap = large ? 4 : 2;

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);
    const int winBox[11] = {x, y, winW, winH, 40, 396, 38, 20, static_cast<int>(argb), 0, zOrder};
    drawQuad(fontTex, winBox);

    int curX = x + winW + gap;
    for (int i = 0; i < digits.length; ++i) {
        const int d = digits.text[i] - '0';
        if (d < 0 || d > 9) continue;
        const int dBox[11] = {curX, y, digW, winH, 80 + d * 16, 396, 16, 20, static_cast<int>(argb), 0, zOrder};
        drawQuad(fontTex, dBox);
        curX += digStep;
    }
}

void __cdecl survivalRankSceneHook() {
    if (gameImage) {
        // Post-loss transition from GameOver -> Screen 0x0B: switch straight to interactive SURVIVAL tab
        // and set return target = Main Menu (0x19).
        if (g_survival.postLossRankingPending) {
            g_survival.postLossRankingPending = false;
            g_survival.nameEntryPending = false;
            g_survival.session.reset();
            syncSurvivalAsmMirrors();
            g_survival.rankMode = SurvivalRankMode::Survival;
            g_survival.returnToSurvival = true;
            // Clear GameOver's attract-mode mute flags ([0x5BF844], [0x5B44B8]) & restore BGM/SFX volume!
            reinterpret_cast<void (__cdecl*)()>(gameImage + 0x083F30)();
            *reinterpret_cast<DWORD*>(gameImage + 0x1B44B8) = 0u;
            *reinterpret_cast<uint32_t*>(gameImage + 0x3CD84C) = 1u;
            *reinterpret_cast<uint32_t*>(gameImage + 0x3CD868) = 0x19u;
        }

        // Left/Right inside interactive Ranking Board toggles ARCADE MODE <-> SURVIVAL MODE natively!
        if (gameImage[0x1C9C96] == 0 &&
            *reinterpret_cast<const uint32_t*>(gameImage + 0x3CD84C) == 1u &&
            *reinterpret_cast<const float*>(gameImage + 0x3CD848) > 0.25f) {
            BYTE dirEdge = 0;
            uint32_t btnP = 0, btnH = 0;
            reinterpret_cast<void (__stdcall*)(BYTE*, uint32_t*, uint32_t*, int)>(
                gameImage + 0x076130)(&dirEdge, &btnP, &btnH, 0);
            if (dirEdge == 4u || dirEdge == 6u) {
                g_survival.rankMode = (g_survival.rankMode == SurvivalRankMode::Survival)
                                          ? SurvivalRankMode::Arcade
                                          : SurvivalRankMode::Survival;
                reinterpret_cast<void (__cdecl*)()>(gameImage + 0x10AB90)(); // Ranking_Cleanup
                gameImage[0x1C9C96] = 1u;                                    // reload immediately this frame!
            }
        }
    }

    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalRankSceneTarget)();

    // Suppress arcade cabinet "PRESS START BUTTON" overlay while inside interactive Ranking Board
    // (0x08F74A resets [0x7B450C]=0 on init/reload; case 3 draws nothing).
    if (gameImage && *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) == 0x0Bu &&
        *reinterpret_cast<const uint32_t*>(gameImage + 0x3CD84C) == 1u) {
        *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 3u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 3u;
    }

    // When Screen 0x0B exits, reset default Ranking tab back to Arcade for stock Main Menu -> RANKING.
    if (gameImage && *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 0x0Bu) {
        g_survival.rankMode = SurvivalRankMode::Arcade;
    }
}

void __cdecl survivalRankLoadHook() {
    if (g_survival.rankMode == SurvivalRankMode::Survival) {
        try {
            g_survival.rankBoard = modDirectory[0]
                ? survival::loadTop10Board(survival::recordsPath(modDirectory))
                : survival::defaultPs2Records();
            if (g_survival.rankBoard.empty()) g_survival.rankBoard = survival::defaultPs2Records();
        } catch (...) {
            g_survival.rankBoard.clear();
        }
        auto* dst = reinterpret_cast<NativeRankingEntry*>(gameImage + 0x3CD8D8);
        for (size_t i = 0; i < survival::kMaxRecords && i < g_survival.rankBoard.size(); ++i) {
            const auto& r = g_survival.rankBoard[i];
            g_survival.rankDigits[i].set(r.wins);
            dst[i].score = r.score64;
            std::memset(dst[i].name, 0, sizeof(dst[i].name));
            std::memcpy(dst[i].name, r.name, 4);
            dst[i].charId = r.characterId;
            dst[i].moonId = r.moon;
            dst[i].colorId = r.color;
            dst[i].pad = 0u;
        }
    }
    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalRankLoadTarget)();
}

void __cdecl survivalRankRenderHook() {
    reinterpret_cast<void (__cdecl*)()>(gameImage + kSurvivalRankRenderTarget)();
    if (!gameImage) return;
    // Draw authentic stock rank_mode00.dds (loaded into unused slot 0x7CD860, auto-freed by 0x10AB90!):
    // row 0 (v=0..16) = "ARCADE MODE", row 1 (v=16..32) = "SURVIVAL MODE".
    void* modeTex = *reinterpret_cast<void**>(gameImage + 0x3CD860);
    const float elapsed = *reinterpret_cast<const float*>(gameImage + 0x3CD848);
    if (!modeTex || elapsed <= 0.0f) return;

    const float t = (std::min)(elapsed / 0.35f, 1.0f);
    const BYTE alpha = static_cast<BYTE>(t * 255.0f);
    const DWORD argb = (static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu;
    const int srcV = (g_survival.rankMode == SurvivalRankMode::Survival) ? 16 : 0;
    const int slideX = static_cast<int>((1.0f - t) * -28.0f);

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);
    const int modeBox[11] = {48 + slideX, 66, 160, 16, 0, srcV, 160, 16, static_cast<int>(argb), 0, 0x20D};
    drawQuad(modeTex, modeBox);
}

void __stdcall afterSurvivalRankTop1Score(int baseX) noexcept {
    if (g_survival.rankMode != SurvivalRankMode::Survival || g_survival.rankBoard.empty()) return;
    const float elapsed = *reinterpret_cast<const float*>(gameImage + 0x3CD848);
    if (elapsed <= 0.0f) return;
    const BYTE alpha = static_cast<BYTE>((std::min)(elapsed / 0.4f, 1.0f) * 255.0f);
    drawSurvivalRankWinBadge(baseX + 428, 180, g_survival.rankDigits[0], alpha, 0x222, true);
}

__declspec(naked) void survivalRankTop1ScoreHook() {
    __asm {
        push ecx
        push dword ptr [esp + 12]
        push dword ptr [esp + 12]
        mov eax, gameImage
        add eax, kSurvivalRankTop1ScoreTarget
        call eax
        add esp, 8
        pop ecx
        push ecx
        call afterSurvivalRankTop1Score
        ret
    }
}

void __stdcall afterSurvivalRankSubScore(const BYTE* entryNamePtr, int baseX, int baseY,
                                         uint32_t alpha, int zOrder) noexcept {
    if (g_survival.rankMode != SurvivalRankMode::Survival || !gameImage || !entryNamePtr) return;
    const BYTE* baseName0 = gameImage + 0x3CD8E0;
    if (entryNamePtr < baseName0) return;
    const uintptr_t diff = static_cast<uintptr_t>(entryNamePtr - baseName0);
    if ((diff % 0x20u) != 0u) return;
    const size_t rowIdx = diff / 0x20u;
    if (rowIdx < 1u || rowIdx >= g_survival.rankBoard.size()) return;
    const BYTE a = alpha > 255u ? 255u : static_cast<BYTE>(alpha);
    drawSurvivalRankWinBadge(baseX + 278, baseY - 22, g_survival.rankDigits[rowIdx], a, zOrder, false);
}

__declspec(naked) void survivalRankSubScoreHook() {
    // Caller 0x50CD5B has EAX = &(entries[rowIdx].name), ECX = baseX, EDX = baseY,
    // stack = [scoreLo, scoreHi, alpha, zOrder] (caller cleans stack!).
    __asm {
        push eax                  ; +4:  entryNamePtr
        push edx                  ; +8:  baseY
        push ecx                  ; +12: baseX
        push dword ptr [esp + 28] ; +16: zOrder  (orig +16 + 12 = +28)
        push dword ptr [esp + 28] ; +20: alpha   (orig +12 + 16 = +28)
        push dword ptr [esp + 28] ; +24: scoreHi (orig +8  + 20 = +28)
        push dword ptr [esp + 28] ; +28: scoreLo (orig +4  + 24 = +28)
        mov eax, gameImage
        add eax, kSurvivalRankSubScoreTarget
        call eax
        add esp, 16               ; back to +12 ([esp+0]=baseX, [esp+4]=baseY, [esp+8]=entryNamePtr, [esp+12]=ret, [esp+16..28]=args)
        push dword ptr [esp + 28] ; zOrder  (orig +16 + 12 = +28)
        push dword ptr [esp + 28] ; alpha   (orig +12 + 16 = +28)
        push dword ptr [esp + 12] ; baseY   (+4 + 8 = +12)
        push dword ptr [esp + 12] ; baseX   (+0 + 12 = +12)
        push dword ptr [esp + 24] ; entryNamePtr (+8 + 16 = +24)
        call afterSurvivalRankSubScore
        add esp, 12
        ret
    }
}

void appendSurvivalSubmenuPage(void* pagesVec, void* menuRoot) {
    const auto s = i18n::current();
    void** pages = *reinterpret_cast<void***>(pagesVec);
    if (!pages || !s->catalog) return;
    auto* page = createSubmenu(menuRoot, pages[0], kSurvivalMenuPage);
    if (!page) return;

    addMenuAllowed(page, kSurvivalStartAction);
    addMenuAllowed(page, kSurvivalRankingAction);
    void* itemsVec = page + 0x40;
    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::SURVIVAL_STARTId), kSurvivalStartAction);
    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::SURVIVAL_RANKINGId), kSurvivalRankingAction);
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
}

void* __stdcall createSurvivalRootButton() {
    if (!i18n::current()->catalog) return nullptr;
    return createMenuPageLink(ui::display(i18n::current()->lang, ui::MENU_SURVIVALId), kSurvivalMenuPage);
}

void __stdcall pushSurvivalRootButton(void* itemsVec) {
    if (void* item = createSurvivalRootButton()) pushMenuItem(itemsVec, item);
}
