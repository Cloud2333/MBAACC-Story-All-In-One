#pragma once
// Runtime state, host-memory accessors, config/rule persistence, and session teardown for 2v2 TAG BATTLE.
#include "../session.h"
#include "sites.h"

inline namespace mbaacc {
// Strictly isolated AACC-native 2v2 TAG BATTLE (Mode 0x101) module:
//   - Top-level MENU_TAG submenu with native OptionValueRow widgets & live P1/P2 keybind capture
//   - In-place 2-step native AACC Character Select (28 solo chars; 004/034/035 removed from CSS grid)
//   - Native AACC CSS bottom order markers (csel_icon00 + gauge03 red/blue 1/2 + top-right csel_style00 Moon)
//   - Native .HA6 Tag-In/Tag-Out + synthesized PAT 990/991 for 6 AA/AACC newcomers
//   - Sudden Death ON/OFF with forced partner tag-in on KO (SD=OFF) & combined-HP Time Over
//   - AACC four-Moon shared-reserve circuit engine, bench +1 HP/f regen, summon/throw cleanup, CPU AI
//   - 100% preserved stock Battle UI + compact top-stacked Partner Mini-HP Bar & live 4-slot 16:9 bezels
// Zero pollution when !isTagActive(): every hook early-outs directly to stock host code.

void tagNameHudReleaseAll() noexcept;
void drawTagCssTeamNameOverlay(const BYTE* css) noexcept;
void drawTagBattleTeamName(uint32_t side, uint32_t first, uint32_t second, int dx) noexcept;
bool beginTagBattleHud() noexcept;
void drawTagPartnerVitals(const BYTE* body, unsigned side, int dx, int cap, bool ready) noexcept;

// ---------------------------------------------------------------------------
// Runtime State & POD ASM Mirrors
// ---------------------------------------------------------------------------

struct TagRuntimeState {
    enum MenuRow : size_t {
        RowMatchup = 0,
        RowTimerSpeed = 1,
        RowWinCount = 2,
        RowDifficulty = 3,
        RowDamageLevel = 4,
        RowSuddenDeath = 5,
        RowP1Key = 6,
        RowP2Key = 7,
        RowCount = 8,
    };

    tag::TagSession session;
    bool configLoaded = false;

    struct TagReplayState {
        // The native browser may validate entries on a worker while the UI closes.
        std::atomic<bool> browserOwned{false};
        std::atomic<uint64_t> cacheGeneration{0};
        bool playbackOwned = false;
        bool hasLoadedMeta = false;
        bool seekPending = false;
        int32_t roundStartReserve[tag::kTagReplayMaxReserveRounds][2]{};
        bool roundStartRecorded[tag::kTagReplayMaxReserveRounds]{};
        tag::TagReplayFooter activeMeta{};
        tag::TagReplayReserves recordedReserves{};
        tag::TagReplayReserves activeReserves{};
        tag::TagConfig playbackConfig{};
        std::mutex cacheMutex;
        std::unordered_map<std::string, tag::TagReplayFooter> browserMetaCache;
        std::string lookupKey;

        void clearPlayback() noexcept {
            playbackOwned = false;
            hasLoadedMeta = false;
            seekPending = false;
            activeReserves = {};
            std::memset(roundStartReserve, 0, sizeof(roundStartReserve));
            std::memset(roundStartRecorded, 0, sizeof(roundStartRecorded));
        }
    } replay;

    // Live MENU_TAG OptionValueRow pointers (valid only while Main Menu exists; cleared on leave).
    void* menuPage = nullptr;
    void* menuRows[RowCount]{};
    uint32_t lastRowIdx[RowCount]{};
    tag::TagBinding lastSyncedBind[2]{};

    // Live keybind capture inside MENU_TAG (-1 = inactive, 0 = P1, 1 = P2).
    int capturingPort = -1;
    bool captureWaitRelease = false;

    // Per-side active-fighter battle input trackers (virtual 'F' channel & staggered chord suppression).
    uint8_t prevVirtualF[2] = {0, 0};
    uint8_t suppressMask[2] = {0, 0};
    uint8_t prevUnsuppressedHeld[2] = {0, 0};

    // Isolated 4-slot 16:9 side-panel bezels. Portraits live in g_tagNameHud.
    void* bezels[4] = {nullptr, nullptr, nullptr, nullptr};

    // Saved host VS/Options rules (timerSpeed, winCount, cpuDifficulty, damageLevel).
    bool hostRulesSaved = false;
    DWORD savedHostRules[4] = {2, 2, 2, 2};

    void clearMenuPointers() noexcept {
        menuPage = nullptr;
        std::fill(std::begin(menuRows), std::end(menuRows), nullptr);
        capturingPort = -1;
        captureWaitRelease = false;
    }

    void resetBattleInput() noexcept {
        prevVirtualF[0] = prevVirtualF[1] = 0;
        suppressMask[0] = suppressMask[1] = 0;
        prevUnsuppressedHeld[0] = prevUnsuppressedHeld[1] = 0;
    }
} g_tag;

// Plain POD mirrors for zero-overhead ASM guards (synced on every phase transition).
DWORD g_tagBattleFlag = 0;
DWORD g_tagPauseStartAllow = 0;
DWORD g_tagPauseStartAbove = 0;
DWORD g_tagPauseStartNext = 0;

inline void syncTagPodFlags() noexcept {
    g_tagBattleFlag = g_tag.session.isBattleActive() ? 1u : 0u;
}

// ---------------------------------------------------------------------------
// Menu Action Constants & Stock Localization Tokens
// ---------------------------------------------------------------------------

constexpr char kTagMenuPage[] = "MENU_TAG";
constexpr char kTagStartAction[] = "TAG_START";

inline const char* tagMatchupHintKey(uint32_t idx) noexcept {
    static constexpr const char* kKeys[3] = {"TAG_MATCHUP_0", "TAG_MATCHUP_1", "TAG_MATCHUP_2"};
    return kKeys[idx < 3u ? idx : 0u];
}

constexpr char kTagTimerSpeedAction[] = "TAG_TIMER_SPEED";
constexpr char kTagWinCountAction[] = "TAG_WIN_COUNT";
constexpr char kTagDifficultyAction[] = "TAG_DIFFICULTY";
constexpr char kTagDamageLevelAction[] = "TAG_DAMAGE_LEVEL";
constexpr char kTagSuddenDeathAction[] = "TAG_SUDDEN_DEATH";
constexpr char kTagP1KeyAction[] = "TAG_P1_KEY";
constexpr char kTagP2KeyAction[] = "TAG_P2_KEY";

// Existing trilingual token literals for stock Options values (OFF=196, ON=197, FN1=218, FN2=219, QA=221).
constexpr char kTagTokOff[] = "\x1f"
                              "196";
constexpr char kTagTokOn[] = "\x1f"
                             "197";
constexpr char kTagTokFn1[] = "\x1f"
                              "218";
constexpr char kTagTokFn2[] = "\x1f"
                              "219";
constexpr char kTagTokQa[] = "\x1f"
                             "221";

// ---------------------------------------------------------------------------
// Public Isolation Queries & Host Struct Accessors
// ---------------------------------------------------------------------------

bool isTagActive() noexcept {
    return g_tag.session.isActive();
}

bool isTagCssActive() noexcept {
    return g_tag.session.isCssActive();
}

bool isTagBattleActive() noexcept {
    return g_tag.session.isBattleActive();
}

bool isTagReplayBrowserOwned() noexcept {
    return g_tag.replay.browserOwned.load(std::memory_order_acquire);
}

bool isTagReplayOwned() noexcept {
    return g_tag.replay.browserOwned.load(std::memory_order_acquire) ||
           g_tag.replay.playbackOwned;
}

inline BYTE* tagFighterSlot(uint32_t slot) noexcept {
    return gameImage + mbaa::rva::battle::kFighters + (slot & 3u) * 0xAFC;
}

inline BYTE* tagFighterBody(uint32_t slot) noexcept {
    return tagFighterSlot(slot) + 4;
}

inline bool isTagFighterBody(const BYTE* body) noexcept {
    return isTagBattleActive() && gameImage && body && body[0] < 4u &&
           body == tagFighterBody(body[0]);
}

inline DWORD* tagTeamInfo(uint32_t team) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + mbaa::rva::battle::kStats + (team & 1u) * 0x20C);
}

inline DWORD* tagCssCursor(uint32_t side) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4420 + side * 0x24);
}

inline DWORD* tagSlotCfg(uint32_t slot) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4370 + slot * 0x2C);
}

inline const tag::FighterPick& tagSlotPick(uint32_t slot) noexcept {
    return g_tag.session.picks[slot & 1u][(slot & 2u) >> 1];
}

inline uint32_t tagSlotMoon(uint32_t slot) noexcept {
    return tagSlotPick(slot).moon;
}

inline uint32_t tagSlotChar(uint32_t slot) noexcept {
    return tagSlotPick(slot).charId;
}

inline uint32_t tagSlotColor(uint32_t slot) noexcept {
    return tagSlotPick(slot).color;
}

inline uint32_t tagBodyMoon(const BYTE* body) noexcept {
    return i18n::readUnaligned<uint16_t>(body + 0x08);
}

inline float tagMoonGuardMax(uint32_t moon) noexcept {
    if (tag::moonDisplayIndex(moon) >= tag::kDisplayMoonCount) {
        return 0.f;
    }
    return *reinterpret_cast<const float*>(gameImage + 0x3D4E00 + moon * 0xA4 + 0x8C);
}

// ---------------------------------------------------------------------------
// Config, Battle Rules & Session Teardown
// ---------------------------------------------------------------------------

inline constexpr DWORD kTagHostRuleRvas[4] = {0x1C9C64, 0x1BEF6C, 0x1CA980, 0x1C5148};

void ensureTagConfigLoaded() noexcept {
    if (g_tag.configLoaded) {
        return;
    }
    g_tag.configLoaded = true;
    if (modDirectory[0]) {
        g_tag.session.config = tag::loadConfig(modDirectory);
    }
}

void saveTagConfigNow() noexcept {
    if (modDirectory[0]) {
        tag::saveConfig(modDirectory, g_tag.session.config);
    }
}

void saveHostBattleRules() noexcept {
    if (!gameImage || g_tag.hostRulesSaved) {
        return;
    }
    for (size_t i = 0; i < 4; ++i) {
        g_tag.savedHostRules[i] = mbaa::load<DWORD>(gameImage, kTagHostRuleRvas[i]);
    }
    g_tag.hostRulesSaved = true;
}

void restoreHostBattleRules() noexcept {
    if (!gameImage || !g_tag.hostRulesSaved) {
        return;
    }
    for (size_t i = 0; i < 4; ++i) {
        mbaa::ref<DWORD>(gameImage, kTagHostRuleRvas[i]) = g_tag.savedHostRules[i];
    }
    g_tag.hostRulesSaved = false;
}

inline const tag::TagConfig& activeTagConfig() noexcept {
    return g_tag.replay.playbackOwned ? g_tag.replay.playbackConfig : g_tag.session.config;
}

inline const tag::TagBinding& activeTagBinding(uint32_t side) noexcept {
    return (side == 0u) ? activeTagConfig().p1Bind : activeTagConfig().p2Bind;
}

inline void syncTagSuddenDeathFlag() noexcept {
    mbaa::ref<DWORD>(gameImage, 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
}

inline bool isTagSuddenDeathEnabled() noexcept {
    return (mbaa::load<DWORD>(gameImage, 0x1C9C78) & 1u) != 0u;
}

inline bool activeTagSideIsCpu(uint32_t side) noexcept {
    if (online().ownsBattle() && side < 2) {
        const auto& setup = online().battle().setup();
        const auto slot = tagTeamInfo(side)[0];
        return setup.mode == netplay::bridge::Mode::Tag && slot < 4 &&
               (setup.tagCpuMask & (1u << (side * 2 + slot / 2))) != 0;
    }
    return g_tag.replay.playbackOwned ? g_tag.replay.activeMeta.slots[side & 1u].isCpu != 0u
                                      : g_tag.session.sideIsCpu(side);
}

void applyTagBattleRules() noexcept {
    if (online().ownsBattle()) {
        return customApplyRules();
    }
    if (!gameImage || !isTagBattleActive()) {
        return;
    }
    if (mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kMode) != 0x101u) {
        return;
    }
    const auto& cfg = activeTagConfig();
    const DWORD values[4] = {cfg.timerSpeed, cfg.winCount, cfg.cpuDifficulty, cfg.damageLevel};
    for (size_t i = 0; i < 4; ++i) {
        mbaa::ref<DWORD>(gameImage, kTagHostRuleRvas[i]) = values[i];
    }
}

void releaseTagBezels() noexcept {
    for (void*& b : g_tag.bezels) {
        if (b) {
            if (gameImage) {
                i18n::freeTexture(b);
            }
            b = nullptr;
        }
    }
}

void abortTagSession() noexcept {
    resetPrebattle();
    const bool wasActive = g_tag.session.isActive();
    g_tag.session.resetAll();
    g_tag.replay.recordedReserves = {};
    g_tag.resetBattleInput();
    syncTagPodFlags();
    releaseTagBezels();
    tagNameHudReleaseAll();
    if (online().ownsBattle()) {
        return; // only the private bridge restores PE state
    }
    restoreHostBattleRules();
    if (!wasActive || !gameImage) {
        return;
    }

    // Restore host globals and release TAG-owned slots/textures cleanly.
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kStockMaxHp;
    mbaa::ref<DWORD>(gameImage, 0x1C9C78) = 0u;
    const auto freePortrait = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x07D5D0);
    for (uint32_t t = 0; t < 2u; ++t) {
        freePortrait(t + 2u);
        auto* cfg = reinterpret_cast<int32_t*>(tagSlotCfg(t + 2u));
        std::memset(cfg, 0, sizeof(DWORD) * 11);
        cfg[0] = 1;
        cfg[1] = -1;
        cfg[2] = -1;
        DWORD* team = tagTeamInfo(t);
        team[0] = t;
        team[1] = 0u;
        team[2] = 0u;
        team[3] = 0u;
    }
}

// ---------------------------------------------------------------------------
// Shared TEAM Naked-Thunk POD Mirrors
// ---------------------------------------------------------------------------

// Shared hook contracts. Only TEAM publishes these POD mirrors to naked thunks.
alignas(4) volatile LONG g_teamCircuit = 0, g_teamCss = 0, g_teamPlayback = 0;
DWORD g_teamFrozenMask = 0, g_teamOriginalInput = 0;
BYTE* g_teamDirections[4]{};
int8_t g_teamSlotPort[4]{-1, -1, -1, -1};
} // namespace mbaacc
