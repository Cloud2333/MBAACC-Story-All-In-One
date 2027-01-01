#pragma once
// Survival Mode runtime state, native hook site constants, packed host layouts, and lifecycle API.
#include "../session.h"
#include "records.h"
#include "../giant_attack/records.h"

namespace giant_attack {
void drawResultTitle(void* atlas, int x) noexcept;
void drawRankTitle(int x, DWORD argb) noexcept;
}

inline namespace mbaacc {
// 100% Native PS2-Authentic Survival Mode (all 31 AACC characters x 3 Moon Styles):
//   - Native in-battle HUD (STAGE XX, 1P/2P SCORE, N WINS) & official native scoring (0x5BF014..54)
//   - Native post-win YOU WIN / LIFE+TIME+TECH+PERFECT+TOTAL tally + exact PS2 HP/RedHP recovery
//   - Authentic PS2 SURVIVAL MODE RESULT (ported SURVIVAL00.DDS over native win_aa portrait/waves/BGM98)
//   - Native Continue-skip -> GAME OVER + native P07NAM00 3-letter Name Entry -> isolated survival_records.json
//   - Native Screen 0x0B (RANKING BOARD) with ARCADE/SURVIVAL/GIANT ATTACK 666, rank_font00.dds Win XX,
//     Left/Right tab switching, and zero pollution of System\_AAPlayData.dat or System\_App.ini.

// --- Runtime State & ASM Mirrors ---

enum class SurvivalRankMode : unsigned {
    Arcade = 0,
    Survival = 1,
    GiantAttack = 2,
};

constexpr SurvivalRankMode nextRankMode(SurvivalRankMode mode, BYTE direction) noexcept {
    constexpr unsigned count = static_cast<unsigned>(SurvivalRankMode::GiantAttack) + 1;
    const auto delta = direction == 4u ? count - 1 : 1u;
    return static_cast<SurvivalRankMode>((static_cast<unsigned>(mode) + delta) % count);
}

struct SurvivalDigits {
    char text[24]{};
    int length = 0;

    void set(uint64_t value) noexcept {
        const int n = sprintf_s(text, "%llu", static_cast<unsigned long long>(value));
        length = n > 0 ? n : 0;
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

// --- Native Hook Sites & Struct Layouts ---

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
static_assert(sizeof(NativeRankingEntry) == 0x20 && offsetof(NativeRankingEntry, name) == 8 &&
              offsetof(NativeRankingEntry, charId) == 0x10);

struct NativeNameEntryInit {
    uint32_t rank1Based;
    uint32_t reserved;
    uint64_t score64;
    uint32_t charId;
    uint32_t moonId;
    uint32_t colorId;
    uint32_t pad;
};
static_assert(sizeof(NativeNameEntryInit) == 0x20 && offsetof(NativeNameEntryInit, score64) == 8 &&
              offsetof(NativeNameEntryInit, charId) == 0x10);
#pragma pack(pop)

// --- Texture & Session Lifecycle ---

void releaseSurvivalTextures() noexcept {
    g_survival.textureRetryAt = 0;
    if (g_survival.survival00Tex && gameImage) {
        i18n::freeTexture(g_survival.survival00Tex);
        g_survival.survival00Tex = nullptr;
    }
}

void ensureSurvival00Texture() noexcept {
    if (g_survival.survival00Tex || !gameImage) {
        return;
    }
    if (GetTickCount64() < g_survival.textureRetryAt) {
        return;
    }
    // 0x119D30 requires two caller-cleaned stack args (chunkSize=0, sleepMs=0); i18n::nativeTexture wraps the exact ABI.
    g_survival.survival00Tex = i18n::nativeTexture(".\\grp\\win_aa\\survival00", 0, 0);
    if (!g_survival.survival00Tex) {
        g_survival.textureRetryAt = GetTickCount64() + 1000;
    }
}

bool isSurvivalActive() noexcept {
    return g_survival.session.isActive() || g_survival.postLossRankingPending ||
           g_survival.nameEntryPending;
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
    if (g_survival.session.isBattleActive()) {
        g_survival.session.battleDraw = true;
    }
}

void setSurvivalCssSide(unsigned side) noexcept {
    if (!g_survival.session.isCssActive()) {
        return;
    }
    g_survival.session.side = side & 1u;
    if (gameImage) {
        *reinterpret_cast<int32_t*>(gameImage + 0x3D7110 + (side & 1u) * 0x12A0) = -1;
    }
}

void abortSurvivalSession() noexcept {
    releaseSurvivalTextures();
    if (gameImage && g_survival.session.isGameOverActive() && g_survival.nameEntryPending) {
        // Only the qualifying player's native slot was claimed by Survival.
        BYTE* slot = gameImage + 0x3B4830 + (g_survival.session.side & 1u) * 0x40;
        if (slot[0] != 0 && *reinterpret_cast<uint32_t*>(slot + 0x30) != 3u) {
            slot[0] = 0;
            *reinterpret_cast<uint32_t*>(slot + 0x30) = 3u;
        }
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
    }
    g_survival.session.reset();
    g_survival.rankMode = SurvivalRankMode::Arcade;
    g_survival.rankBoard.clear();
    syncSurvivalAsmMirrors();
    g_survival.returnToSurvival = false;
    g_survival.postLossRankingPending = false;
    g_survival.nameEntryPending = false;
    g_survival.matchStartRouteFrames = 0;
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
    if (!g_survival.session.isBattleActive()) {
        return;
    }
    const unsigned side = g_survival.session.side & 1u;
    beginSurvivalCss(side);
}

void beginNativeRanking(SurvivalRankMode mode) noexcept {
    abortSurvivalSession();
    if (!gameImage) {
        return;
    }
    g_survival.rankMode = mode;
    g_survival.returnToSurvival = mode == SurvivalRankMode::Survival;
    // Exact Main Menu RANKING transition sequence (MBAA.exe 0x08548A..0x0854B9).
    reinterpret_cast<void(__cdecl*)()>(gameImage + 0x083F30)();
    *reinterpret_cast<uint32_t*>(gameImage + 0x3CD868) = 0x19u;       // return target = Main Menu
    mbaa::ref<uint32_t>(gameImage, mbaa::rva::menu::kScreen) = 0x0Bu; // Scene 0x0B = native Ranking
    *reinterpret_cast<uint32_t*>(gameImage + 0x3CD84C) = 1u;          // interactive scroll mode
    gameImage[0x1C9C96] = 1u;                                         // trigger native Ranking init
}

void beginSurvivalRanking() noexcept {
    beginNativeRanking(SurvivalRankMode::Survival);
}

uint32_t resolveValidSurvivalStage(uint32_t preferred) noexcept {
    if (!gameImage) {
        return preferred;
    }
    const auto* stageTable = reinterpret_cast<void* const*>(gameImage + 0x3B6230);
    if (preferred < 100u && stageTable[preferred] != nullptr) {
        return preferred;
    }
    for (uint32_t fallback : survival::kStagePool) {
        if (fallback < 100u && stageTable[fallback] != nullptr) {
            return fallback;
        }
    }
    return 1u;
}
} // namespace mbaacc
