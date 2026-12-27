#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// Strictly isolated AACC-native 2v2 TAG BATTLE (Mode 0x101) module:
//   - Top-level MENU_TAG submenu with native OptionValueRow widgets & live P1/P2 keybind capture
//   - In-place 2-step native AACC Character Select (28 solo chars; 004/034/035 removed from CSS grid)
//   - Native AACC CSS bottom order markers (csel_icon00 + gauge03 red/blue 1/2 + top-right csel_style00 Moon)
//   - Native .HA6 Tag-In/Tag-Out + synthesized PAT 990/991 for 6 AA/AACC newcomers
//   - Sudden Death ON/OFF with forced partner tag-in on KO (SD=OFF) & combined-HP Time Over
//   - AACC four-Moon shared-reserve circuit engine, bench +1 HP/f regen, summon/throw cleanup, CPU AI
//   - 100% preserved stock Battle UI + compact top-stacked Partner Mini-HP Bar & live 4-slot 16:9 bezels
// Zero pollution when !isTagActive(): every hook early-outs directly to stock host code.

// runtime_team.h follows this header in the same namespace and owns the
// separate TAG HUD cache. No D3D wrapper is borrowed from a TEAM session.
void tagNameHudReleaseAll() noexcept;
void drawTagCssTeamNameOverlay(const BYTE* css) noexcept;
void drawTagVsTeamNameOverlay() noexcept;
void drawTagBattleTeamName(uint32_t side, uint32_t first, uint32_t second, int dx) noexcept;
bool beginTagBattleHud() noexcept;
void drawTagPartnerVitals(const BYTE* body, unsigned side, int dx, int cap, bool ready) noexcept;
DWORD nextRandom();

struct TagRuntimeState {
    tag::TagSession session;
    bool configLoaded = false;

    struct TagReplayState {
        // The native browser may validate entries on a worker while the UI closes.
        std::atomic<bool> browserOwned{false};
        bool playbackOwned = false;
        bool hasLoadedMeta = false;
        tag::TagReplayFooter activeMeta{};
        tag::TagConfig playbackConfig{};
        std::mutex cacheMutex;
        std::unordered_map<std::string, tag::TagReplayFooter> browserMetaCache;
    } replay;

    // Live MENU_TAG OptionValueRow pointers (valid only while Main Menu exists; cleared on leave).
    void* menuPage = nullptr;
    void* rowMatchup = nullptr;
    void* rowTimerSpeed = nullptr;
    void* rowWinCount = nullptr;
    void* rowDifficulty = nullptr;
    void* rowDamageLevel = nullptr;
    void* rowSuddenDeath = nullptr;
    void* rowP1Key = nullptr;
    void* rowP2Key = nullptr;
    uint32_t lastRowIdx[8] = {0, 0, 0, 0, 0, 0, 0, 0};

    // Live keybind capture inside MENU_TAG (-1 = inactive, 0 = P1, 1 = P2).
    int capturingPort = -1;
    bool captureWaitRelease = false;

    // Per-side active-fighter battle input trackers (virtual 'F' channel & staggered chord suppression).
    uint8_t prevVirtualF[2] = {0, 0};
    uint8_t suppressMask[2] = {0, 0};
    uint8_t prevUnsuppressedHeld[2] = {0, 0};

    // Isolated 4-slot 16:9 side-panel bezels. Portraits live in g_tagNameHud.
    void* bezels[4] = {nullptr, nullptr, nullptr, nullptr};

    // Saved host VS/Options rules (restored cleanly when exiting TAG Battle).
    bool hostRulesSaved = false;
    DWORD savedTimerSpeed = 2;
    DWORD savedWinCount = 2;
    DWORD savedCpuDiff = 2;
    DWORD savedDamageLevel = 2;

    void clearMenuPointers() noexcept {
        menuPage = nullptr;
        rowMatchup = nullptr;
        rowTimerSpeed = nullptr;
        rowWinCount = nullptr;
        rowDifficulty = nullptr;
        rowDamageLevel = nullptr;
        rowSuddenDeath = nullptr;
        rowP1Key = nullptr;
        rowP2Key = nullptr;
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
constexpr char kTagTokOff[] = "\x1f" "196";
constexpr char kTagTokOn[]  = "\x1f" "197";
constexpr char kTagTokFn1[] = "\x1f" "218";
constexpr char kTagTokFn2[] = "\x1f" "219";
constexpr char kTagTokQa[]  = "\x1f" "221";

// ============================================================================
// Verified Stock Steam MBAA.exe Hook Declarations
// ============================================================================

// TAG replay recording, browser, playback and exit transitions.
constexpr DWORD kTagReplayRuleSyncCalls[] = {0x09F7EA};
constexpr DWORD kTagReplayRuleSyncTarget = 0x099790;
constexpr DWORD kTagReplaySaveDirCalls[] = {0x0DC1B8};
constexpr DWORD kTagReplaySaveDirTarget = 0x003D90;
constexpr DWORD kTagReplaySaveFileCalls[] = {0x0DC2E5};
constexpr DWORD kTagReplaySaveFileTarget = 0x09DFA0;
constexpr DWORD kTagReplayBrowserRootCalls[] = {0x0904A4};
constexpr DWORD kTagReplayBrowserRootTarget = 0x003F50;
constexpr DWORD kTagReplayValidateCalls[] = {0x0960FF};
constexpr DWORD kTagReplayValidateTarget = 0x09DB10;
constexpr DWORD kTagReplayLoadFileCalls[] = {0x090547};
constexpr DWORD kTagReplayLoadFileTarget = 0x09DCA0;
constexpr DWORD kTagReplayInitPlaybackCalls[] = {0x090552, 0x0943AC};
constexpr DWORD kTagReplayInitPlaybackTarget = 0x0998B0;
constexpr DWORD kTagReplayRowPortraitsCalls[] = {0x098B1F};
constexpr DWORD kTagReplayRowPortraitsTarget = 0x098540;
constexpr DWORD kTagReplayMatchupCalls[] = {0x097FF4};
constexpr DWORD kTagReplayMatchupTarget = 0x0EEFE0;
constexpr DWORD kTagReplayReturnToMenuCalls[] = {0x0904EE, 0x0A2F83};
constexpr DWORD kTagReplayReturnToBrowserCalls[] = {0x0943E7};
constexpr DWORD kTagReplayReturnToBrowserTarget = 0x08B740;
constexpr DWORD kTagReplayExhaustionCalls[] = {0x07ADBC};
constexpr DWORD kTagReplayExhaustionTarget = 0x07AE00;

// Screen 8 loader & 4-slot initialization
constexpr DWORD kTagLoadPartnerSlotCalls[] = {0x0A0184};
constexpr DWORD kTagLoadPartnerSlotTarget = 0x0A0230;
constexpr DWORD kTagLoadCpfCalls[] = {0x09FE99};
constexpr DWORD kTagLoadCpfTarget = 0x0A7400;
constexpr DWORD kTagInitMatchCalls[] = {0x091B39};
constexpr DWORD kTagInitMatchTarget = 0x0737F0;

// In-place 2-step AACC CSS hooks
constexpr DWORD kTagCssStageCancelCalls[] = {0x080007};
constexpr DWORD kTagCssStageCancelTarget = 0x0E6800;
constexpr DWORD kTagCssGridUpdateCalls[] = {0x08051D};
constexpr DWORD kTagCssGridUpdateTarget = 0x080FF0;
constexpr DWORD kTagCssState4LockCalls[] = {0x0807FC};
constexpr DWORD kTagCssState4LockTarget = 0x081FD0;
constexpr DWORD kTagCssState5UnlockCalls[] = {0x08080A};
constexpr DWORD kTagCssState5UnlockTarget = 0x082070;
constexpr DWORD kTagCssDrawSceneCalls[] = {0x07F048};
constexpr DWORD kTagCssDrawSceneTarget = 0x0825E0;

// Battle input, Tag detection, CPU AI
constexpr DWORD kTagBattleInputCalls[] = {0x0C5715};
constexpr DWORD kTagBattleInputTarget = 0x0C2F10;
constexpr DWORD kTagDetectCalls[] = {0x0BC424};
constexpr DWORD kTagDetectTarget = 0x0BAAB0;
constexpr DWORD kTagAiTagTypeCalls[] = {0x0A9704};
constexpr DWORD kTagAiTagTypeTarget = 0x06F280;
constexpr DWORD kTagAiTrySwitchCalls[] = {0x0A9794};
constexpr DWORD kTagTrySwitchTarget = 0x0BA850;

// Tag swap, retreat wall, bench tick, four-Moon heat/charge/ratio, P_ARC KO, Round End & Time Over
constexpr DWORD kTagSwapCalls[] = {0x07A818};
constexpr DWORD kTagSwapTarget = 0x0BD570;
constexpr DWORD kTagInactiveCalls[] = {0x0C5C3C};
constexpr DWORD kTagInactiveTarget = 0x0BD2C0;
constexpr DWORD kTagRetreatWallCalls[] = {0x0BD3A0};
constexpr DWORD kTagRetreatWallTarget = 0x0A2700;
constexpr DWORD kTagHeatHealCalls[] = {0x0B76D4, 0x0B76E8, 0x0B77E2, 0x0B77F6};
constexpr DWORD kTagHeatHealTarget = 0x0B7530;
constexpr DWORD kTagFullMoonChargeCalls[] = {0x0B8F5D};
constexpr DWORD kTagFullMoonChargeTarget = 0x0BEBE0;
constexpr DWORD kTagPrincessKoCalls[] = {0x0B3C2A, 0x0CB0A0, 0x0CC17F};
constexpr DWORD kTagPrincessKoTarget = 0x0CAFD0;
constexpr DWORD kTagCheckRoundEndCalls[] = {0x0CCDC5};
constexpr DWORD kTagCheckRoundEndTarget = 0x0CBFD0;
constexpr DWORD kTagTimeOverCalls[] = {0x0CCE5B};
constexpr DWORD kTagTimeOverTarget = 0x0CC3B0;
constexpr DWORD kTagGaugeRatioCalls[] = {0x0AC4CA, 0x0AC557, 0x0B7071, 0x0B73E6, 0x0BF5C2};
constexpr DWORD kTagGaugeRatioTarget = 0x0B70B0;

// Preserved stock Battle HUD + Partner Mini-HP Bar, Benched Render Filter, 4-slot 16:9 Bezels, Command List
constexpr DWORD kTagDrawBattleGaugesCalls[] = {0x07BBE8};
constexpr DWORD kTagDrawBattleGaugesTarget = 0x07C3A0;
constexpr DWORD kTagDrawFightersCalls[] = {0x07AA50};
constexpr DWORD kTagDrawFightersTarget = 0x0C6570;
constexpr DWORD kGiantBossSpriteDispatchCalls[] = {0x0713F2};
constexpr DWORD kGiantBossSpriteDispatchTarget = 0x02F3E0;
constexpr DWORD kTagBezelDrawCalls[] = {0x08AC04};
constexpr DWORD kTagBezelDrawTarget = 0x08AC80;
constexpr DWORD kTagCmdListOpenCalls[] = {0x0A4057, 0x0D7F74};
constexpr DWORD kTagCmdListOpenTarget = 0x0D1C80;

// 4 verified InlineCall / Jump sites for Pause, Draw Game, and Half-Moon Last Arc safety
constexpr DWORD kTagPauseStartSite = 0x0A2AEB;
constexpr BYTE kStockTagPauseStart[] = {0x83, 0xF8, 0x12, 0x77, 0x11};
constexpr DWORD kTagPauseCharaSelSite = 0x0A35C6;
constexpr BYTE kStockTagPauseCharaSelOp[] = {0xA1};
constexpr DWORD kTagDrawGameSite = 0x07B15C;
constexpr BYTE kStockTagDrawGameOp[] = {0x83, 0x3D};
constexpr DWORD kTagLastArcSite = 0x0BF3EE;
constexpr BYTE kStockTagLastArc[] = {0x80, 0xBF, 0xE4, 0x00, 0x00, 0x00, 0x03};

// ============================================================================
// Public Isolation Queries, Host Struct Accessors & Config Helpers
// ============================================================================

bool isTagActive() noexcept { return g_tag.session.isActive(); }
bool isTagCssActive() noexcept { return g_tag.session.isCssActive(); }
bool isTagBattleActive() noexcept { return g_tag.session.isBattleActive(); }
bool isTagReplayBrowserOwned() noexcept { return g_tag.replay.browserOwned.load(std::memory_order_acquire); }

inline BYTE* tagFighterSlot(uint32_t slot) noexcept {
    return gameImage + 0x1BC370 + (slot & 3u) * 0xAFC;
}

inline BYTE* tagFighterBody(uint32_t slot) noexcept {
    return tagFighterSlot(slot) + 4;
}

inline bool isTagFighterBody(const BYTE* body) noexcept {
    return isTagBattleActive() && body && body == tagFighterBody(body[0]);
}

inline DWORD* tagTeamInfo(uint32_t team) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + 0x1BF000 + (team & 1u) * 0x20C);
}

inline DWORD* tagCssCursor(uint32_t side) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4420 + side * 0x24);
}

inline DWORD* tagSlotCfg(uint32_t slot) noexcept {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4370 + slot * 0x2C);
}

inline uint32_t tagSlotMoon(uint32_t slot) noexcept {
    return g_tag.session.picks[slot & 1u][slot >= 2u ? 1u : 0u].moon;
}

inline uint32_t tagSlotChar(uint32_t slot) noexcept {
    return g_tag.session.picks[slot & 1u][slot >= 2u ? 1u : 0u].charId;
}

inline uint32_t tagSlotColor(uint32_t slot) noexcept {
    return g_tag.session.picks[slot & 1u][slot >= 2u ? 1u : 0u].color;
}

inline uint32_t tagBodyMoon(const BYTE* body) noexcept {
    return i18n::readUnaligned<uint16_t>(body + 0x08);
}

inline float tagMoonGuardMax(uint32_t moon) noexcept {
    if (tag::moonDisplayIndex(moon) >= tag::kDisplayMoonCount) return 0.f;
    return *reinterpret_cast<const float*>(gameImage + 0x3D4E00 + moon * 0xA4 + 0x8C);
}

void ensureTagConfigLoaded() noexcept {
    if (g_tag.configLoaded) return;
    g_tag.configLoaded = true;
    if (modDirectory[0]) g_tag.session.config = tag::loadConfig(modDirectory);
}

void saveTagConfigNow() noexcept {
    if (modDirectory[0]) tag::saveConfig(modDirectory, g_tag.session.config);
}

void saveHostBattleRules() noexcept {
    if (!gameImage || g_tag.hostRulesSaved) return;
    g_tag.savedTimerSpeed  = *reinterpret_cast<const DWORD*>(gameImage + 0x1C9C64);
    g_tag.savedWinCount    = *reinterpret_cast<const DWORD*>(gameImage + 0x1BEF6C);
    g_tag.savedCpuDiff     = *reinterpret_cast<const DWORD*>(gameImage + 0x1CA980);
    g_tag.savedDamageLevel = *reinterpret_cast<const DWORD*>(gameImage + 0x1C5148);
    g_tag.hostRulesSaved = true;
}

void restoreHostBattleRules() noexcept {
    if (!gameImage || !g_tag.hostRulesSaved) return;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C64) = g_tag.savedTimerSpeed;
    *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = g_tag.savedWinCount;
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA980) = g_tag.savedCpuDiff;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C5148) = g_tag.savedDamageLevel;
    g_tag.hostRulesSaved = false;
}

inline const tag::TagConfig& activeTagConfig() noexcept {
    return g_tag.replay.playbackOwned ? g_tag.replay.playbackConfig : g_tag.session.config;
}

inline bool activeTagSideIsCpu(uint32_t side) noexcept {
    return g_tag.replay.playbackOwned ? g_tag.replay.activeMeta.slots[side & 1u].isCpu != 0u
                                      : g_tag.session.sideIsCpu(side);
}

void applyTagBattleRules() noexcept {
    if (!gameImage || !isTagBattleActive()) return;
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x1CA794) != 0x101u) return;
    const auto& cfg = activeTagConfig();
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C64) = cfg.timerSpeed;
    *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = cfg.winCount;
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA980) = cfg.cpuDifficulty;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C5148) = cfg.damageLevel;
}

void releaseTagBezels() noexcept {
    for (void*& b : g_tag.bezels) {
        if (b) {
            if (gameImage) i18n::freeTexture(b);
            b = nullptr;
        }
    }
}

void abortTagSession() noexcept {
    resetPrebattle();
    const bool wasActive = g_tag.session.isActive();
    g_tag.session.resetAll();
    g_tag.resetBattleInput();
    syncTagPodFlags();
    restoreHostBattleRules();
    releaseTagBezels();
    tagNameHudReleaseAll();
    if (!wasActive) return;

    // Restore host globals and release TAG-owned slots/textures cleanly.
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kStockMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = 0u;
    const auto freePortrait = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x07D5D0);
    freePortrait(2u);
    freePortrait(3u);
    for (uint32_t s = 2u; s < 4u; ++s) {
        auto* cfg = reinterpret_cast<int32_t*>(tagSlotCfg(s));
        std::memset(cfg, 0, sizeof(DWORD) * 11);
        cfg[0] = 1;
        cfg[1] = -1;
        cfg[2] = -1;
    }
    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* team = tagTeamInfo(t);
        team[0] = t;
        team[1] = 0u;
        team[2] = 0u;
        team[3] = 0u;
    }
}

// ============================================================================
// Native TAG replay lifecycle. resetAll() leaves the user's menu configuration intact.
// ============================================================================

void clearTagReplayCache() noexcept {
    std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
    g_tag.replay.browserMetaCache.clear();
}

void endTagReplayPlaybackToBrowser() noexcept {
    g_tag.replay.playbackOwned = false;
    g_tag.replay.hasLoadedMeta = false;
    abortTagSession(); // Restores HP, rules, slots, team state, input and bezels.
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 1u; // Native browser mode.
    g_tag.replay.browserOwned = true;
}

void abortTagReplayAll(bool returnToMenu) noexcept {
    g_tag.replay.browserOwned = false;
    g_tag.replay.playbackOwned = false;
    g_tag.replay.hasLoadedMeta = false;
    clearTagReplayCache();
    abortTagSession();
    g_tag.session.returnToTagMenu = returnToMenu;
}

void beginTagReplayBrowser(uint32_t side) noexcept {
    abortSurvivalSession();
    abortTagReplayAll(false);
    g_tag.replay.browserOwned = true;
    tag::ensureTagReplayDirectory();
    reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x0840E0)(side);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}

void writeTagReplayHeaderRules() noexcept {
    const auto& cfg = activeTagConfig();
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BCC) = cfg.cpuDifficulty;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD0) = cfg.damageLevel;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD4) = cfg.winCount;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD8) = cfg.timerSpeed;
}

void __cdecl tagReplayRuleSyncHook() {
    if (isTeamBattleActive()) return teamReplaySync();
    preparePrebattleLoad();
    const auto orig = reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayRuleSyncTarget);
    if (!isTagBattleActive()) return orig();
    if (g_tag.replay.playbackOwned) {
        orig();
        applyTagBattleRules();
        *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
        return;
    }
    applyTagBattleRules();
    // Stock skips the header copy when 0x7E9B90 is set.
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x3E9B94) == 1u) writeTagReplayHeaderRules();
    orig();
}

void* __fastcall tagReplaySaveDirHook(void* self, void*, const char* src) {
    if (isTeamBattleActive()) return teamSaveDir(self);
    const auto orig = reinterpret_cast<void*(__thiscall*)(void*, const char*)>(gameImage + kTagReplaySaveDirTarget);
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) return orig(self, src);
    tag::ensureTagReplayDirectory();
    return orig(self, tag::kTagReplayDirRelSlash);
}

int __fastcall tagReplaySaveFileHook(void* self, void*, const char* path) {
    if (isTeamBattleActive()) return teamSaveFile(self, path);
    const auto orig = reinterpret_cast<int(__thiscall*)(void*, const char*)>(gameImage + kTagReplaySaveFileTarget);
    if (!isTagActive() && !g_tag.replay.playbackOwned && g_prebattle.hasLastMatchRecord &&
        g_prebattle.lastMatchRecord.modeKind == static_cast<uint8_t>(IntroMode::VsLocal)) {
        const ReplayFileStamp before(path);
        const int saved = orig(self, path);
        if (saved) savePrebattleReplay(path, before, IntroMode::VsLocal);
        return saved;
    }
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) return orig(self, path);
    const DWORD stage = *reinterpret_cast<const DWORD*>(gameImage + 0x3B6228);
    if (stage >= 99u) return 0;
    writeTagReplayHeaderRules();
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BC8) = stage;
    const ReplayFileStamp before(path);
    const int saved = orig(self, path); // Stock can report success even if CreateFileA failed.
    // Verify native actually wrote/updated the file before appending or touching pre-existing files.
    const ReplayFileStamp nativeFile(saved ? path : nullptr);
    if (!saved || !nativeFile.valid || !before.changed(nativeFile.info)) return 0;
    const auto footer = tag::makeTagReplayFooter(g_tag.session, stage);
    if (!tag::appendTagReplayFooter(path, footer)) {
        DeleteFileA(path);
        return 0;
    }
    savePrebattleReplay(path, before, IntroMode::TagLocal);
    return 1;
}

void* __fastcall tagReplayBrowserRootHook(void* self, void*, const char* src, DWORD len) {
    if (isTeamReplayOwned()) return teamBrowserRoot(self);
    const auto orig = reinterpret_cast<void*(__thiscall*)(void*, const char*, DWORD)>(
        gameImage + kTagReplayBrowserRootTarget);
    if (!g_tag.replay.browserOwned) return orig(self, src, len);
    if (g_tag.replay.playbackOwned) endTagReplayPlaybackToBrowser();
    tag::ensureTagReplayDirectory();
    clearTagReplayCache();
    return orig(self, tag::kTagReplayDirRel, sizeof(tag::kTagReplayDirRel) - 1);
}

// Both footer readers check the version, CRC and version-specific roster.
// Apply runtime bounds to legacy files too, before publishing any slot.
template<class Footer>
bool validSoloReplaySlots(const Footer& meta) noexcept {
    return meta.stageId < 99u && tag::validCommittedSoloSlots(meta.slots);
}

bool readTagReplay(const char* path, tag::TagReplayFooter& meta) noexcept {
    return tag::readTagReplayFooter(path, meta) && validSoloReplaySlots(meta);
}

int __stdcall tagReplayValidateHook(const char* path, DWORD unused) {
    if (isTeamReplayOwned()) return teamValidateReplay(path, unused);
    const auto orig = reinterpret_cast<int(__stdcall*)(const char*, DWORD)>(gameImage + kTagReplayValidateTarget);
    const int stock = orig(path, unused);
    if (!g_tag.replay.browserOwned) return stock;
    tag::TagReplayFooter meta{};
    if (stock != 1 || !readTagReplay(path, meta)) return -1;
    try {
        const auto key = tag::normalizeReplayPathKey(path);
        std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
        if (key.empty() || !g_tag.replay.browserOwned) return -1;
        g_tag.replay.browserMetaCache[key] = meta;
    } catch (...) {
        return -1;
    }
    return 1;
}

int __fastcall tagReplayLoadFileHook(void* self, void*, const char* path) {
    resetPrebattle();
    if (isTeamReplayOwned()) return teamLoadReplay(self, path);
    const auto orig = reinterpret_cast<int(__thiscall*)(void*, const char*)>(gameImage + kTagReplayLoadFileTarget);
    if (!g_tag.replay.browserOwned && g_localBossOwner == LocalBossOwner::Replay) {
        // The native reader also uses FILE_SHARE_READ. Keep the same file
        // pinned from the first read through the sidecar's payload check.
        const prebattle::detail::ReplayInput pin(path);
        const int loaded = orig(self, path);
        if (loaded && pin.size()) loadPrebattleReplay(path, nullptr);
        return loaded;
    }
    if (!g_tag.replay.browserOwned) return orig(self, path);
    g_tag.replay.hasLoadedMeta = false;
    const prebattle::detail::ReplayInput pin(path);
    tag::TagReplayFooter meta{};
    if (!readTagReplay(path, meta) || !orig(self, path)) return 0;
    const auto* first = *reinterpret_cast<const BYTE* const*>(gameImage + 0x3E9BFC);
    const auto* last = *reinterpret_cast<const BYTE* const*>(gameImage + 0x3E9C00);
    if (!first || last <= first || i18n::readUnaligned<DWORD>(gameImage + 0x3E9BC8) != meta.stageId) return 0;
    g_tag.replay.activeMeta = meta;
    g_tag.replay.hasLoadedMeta = true;
    if (pin.size()) loadPrebattleReplay(path, &meta);
    return 1;
}

void __cdecl tagReplayInitPlaybackHook() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayInitPlaybackTarget)();
    if (isTeamReplayOwned()) return teamInitPlayback();
    auto& replay = g_tag.replay;
    if ((!replay.browserOwned && !replay.playbackOwned) || !replay.hasLoadedMeta) {
        commitPrebattlePlayback();
        return;
    }

    const auto& meta = replay.activeMeta;
    saveHostBattleRules();
    replay.playbackOwned = true;
    replay.playbackConfig = tag::tagConfigFromFooter(meta);
    g_tag.session.humanSide = meta.humanSide;
    g_tag.session.beginBattle();
    g_tag.resetBattleInput();
    for (uint32_t slot = 0; slot < 4; ++slot) {
        const auto& fighter = meta.slots[slot];
        const uint32_t side = slot & 1u;
        g_tag.session.picks[side][slot / 2] = {fighter.charId, fighter.moon, fighter.color, 0u, true};
        DWORD* cfg = tagSlotCfg(slot);
        cfg[0] = fighter.isCpu;
        cfg[1] = fighter.color;
        cfg[2] = fighter.charId;
        cfg[3] = 0u;
        cfg[4] = side;
        cfg[5] = fighter.moon;
        cfg[6] = 1u;
        cfg[7] = 100u;
        if (slot >= 2u) cfg[8] = tagSlotCfg(side)[8];
        cfg[9] = cfg[10] = 0u;
    }

    // Stock 0x099800 reloads stage from the header. 0x0998B0 also sets mode 1,
    // so restore TAG mode before invoking the mode-guarded battle rule writer.
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BC8) = meta.stageId;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B6228) = meta.stageId;
    gameImage[0x1CB64A] = static_cast<BYTE>(meta.stageId);
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x101u;
    syncTagPodFlags();
    applyTagBattleRules();
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B94) = 2u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B90) = 0u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;

    commitPrebattlePlayback();
    char msg[160];
    sprintf_s(msg, "TAG REPLAY playback: P1=(%u/M%u + %u/M%u) vs P2=(%u/M%u + %u/M%u) SD=%d\r\n",
              tagSlotChar(0), tagSlotMoon(0), tagSlotChar(2), tagSlotMoon(2),
              tagSlotChar(1), tagSlotMoon(1), tagSlotChar(3), tagSlotMoon(3),
              activeTagConfig().suddenDeath ? 1 : 0);
    logLine(msg);
}

void __cdecl tagReplayReturnToMenuHook() {
    resetPrebattle();
    if (isTeamActive()) abortTeamSession(true);
    if (g_tag.replay.browserOwned || g_tag.replay.playbackOwned || isTagBattleActive())
        abortTagReplayAll(true);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
}

void __cdecl tagReplayReturnToBrowserHook() {
    resetPrebattle();
    if (isTeamReplayOwned()) teamReturnToBrowser();
    if (g_tag.replay.playbackOwned) endTagReplayPlaybackToBrowser();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}

int __fastcall tagReplayExhaustionHook(void* ctrl, void*) {
    const int ret = reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagReplayExhaustionTarget)(ctrl);
    if (ret == 2 && isTeamReplayPlayback()) teamReplayExhausted();
    if (ret == 2 && g_tag.replay.playbackOwned) {
        endTagReplayPlaybackToBrowser();
        *reinterpret_cast<DWORD*>(gameImage + 0x1CB610) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3E9B94) = 2u;
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
    }
    return ret;
}

// ============================================================================
// DirectInput Key / Gamepad Name Formatting for MENU_TAG Custom Keybind UI
// ============================================================================

const char* tagDikDisplayName(uint32_t dik, char buf[24]) noexcept {
    switch (dik) {
        case 0x02: return "1"; case 0x03: return "2"; case 0x04: return "3"; case 0x05: return "4";
        case 0x06: return "5"; case 0x07: return "6"; case 0x08: return "7"; case 0x09: return "8";
        case 0x0A: return "9"; case 0x0B: return "0"; case 0x0C: return "-"; case 0x0D: return "=";
        case 0x0E: return "BKSP"; case 0x0F: return "TAB";
        case 0x10: return "Q"; case 0x11: return "W"; case 0x12: return "E"; case 0x13: return "R";
        case 0x14: return "T"; case 0x15: return "Y"; case 0x16: return "U"; case 0x17: return "I";
        case 0x18: return "O"; case 0x19: return "P"; case 0x1A: return "["; case 0x1B: return "]";
        case 0x1D: return "L-CTRL";
        case 0x1E: return "A"; case 0x1F: return "S"; case 0x20: return "D"; case 0x21: return "F";
        case 0x22: return "G"; case 0x23: return "H"; case 0x24: return "J"; case 0x25: return "K";
        case 0x26: return "L"; case 0x27: return ";"; case 0x28: return "'"; case 0x29: return "`";
        case 0x2A: return "L-SHIFT"; case 0x2B: return "\\";
        case 0x2C: return "Z"; case 0x2D: return "X"; case 0x2E: return "C"; case 0x2F: return "V";
        case 0x30: return "B"; case 0x31: return "N"; case 0x32: return "M"; case 0x33: return ",";
        case 0x34: return "."; case 0x35: return "/"; case 0x36: return "R-SHIFT";
        case 0x37: return "NUM*"; case 0x38: return "L-ALT"; case 0x39: return "SPACE";
        case 0x3B: return "F1"; case 0x3C: return "F2"; case 0x3D: return "F3"; case 0x3E: return "F4";
        case 0x3F: return "F5"; case 0x40: return "F6"; case 0x41: return "F7"; case 0x42: return "F8";
        case 0x43: return "F9"; case 0x44: return "F10";
        case 0x47: return "NUM7"; case 0x48: return "NUM8"; case 0x49: return "NUM9"; case 0x4A: return "NUM-";
        case 0x4B: return "NUM4"; case 0x4C: return "NUM5"; case 0x4D: return "NUM6"; case 0x4E: return "NUM+";
        case 0x4F: return "NUM1"; case 0x50: return "NUM2"; case 0x51: return "NUM3";
        case 0x52: return "NUM0"; case 0x53: return "NUM.";
        case 0x9D: return "R-CTRL"; case 0xB5: return "NUM/"; case 0xB8: return "R-ALT";
        case 0xC7: return "HOME"; case 0xC9: return "PGUP"; case 0xCF: return "END";
        case 0xD1: return "PGDN"; case 0xD2: return "INS"; case 0xD3: return "DEL";
        default:
            sprintf_s(buf, 24, "KEY %02X", dik & 0xFFu);
            return buf;
    }
}

// DBGFNT02 indexes bytes, so non-ASCII words need a sprite even in Japanese.
// Keep only an English fallback and the variable button number in a live row.
// The shared draw/measure resolver chooses the word from the current snapshot.
const char* tagCustomBindLabel(const tag::TagBinding& b, char buf[24]) noexcept {
    if (b.kind == tag::TagBindKind::CustomKey) return tagDikDisplayName(b.dikCode, buf);
    if (b.kind == tag::TagBindKind::CustomPad) {
        sprintf_s(buf, 24, "\x1e" "PAD B%d", b.padButton + 1);
        return buf;
    }
    return "\x1e" "CUSTOM";
}

const char* tagBindWord(AppLang lang, bool pad) noexcept {
    static constexpr const char* words[][2] = {
        {"カスタム", "パッド"}, {"CUSTOM", "PAD"}, {"自定义", "手柄"},
        {"사용자 지정", "패드"}, {"СВОЯ", "ГЕЙМПАД"}
    };
    static_assert(std::size(words) == std::size(i18n::locales));
    return words[int(lang)][int(pad)]; // UTF-8, rasterized with the locale's GDI face
}

// ============================================================================
// 1. MENU_TAG Native OptionValueRow Submenu Construction & Live Key Capture
// ============================================================================

void* createTagOptionRow(const char* label, const char* action, uint32_t initialIdx, DWORD valueOffsetX = 0x160) {
    void* row = mbaaNew(0x64);
    if (!row) return nullptr;
    reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
        gameImage + 0x035100)(row, label, action, 0);
    auto* bytes = static_cast<BYTE*>(row);
    const DWORD zero = 0, one = 1;
    const DWORD vt = reinterpret_cast<DWORD>(gameImage + 0x1835B4);
    memcpy(bytes + 0x58, &zero, 4);
    memcpy(bytes + 0x5C, &zero, 4);
    memcpy(bytes + 0x60, &zero, 4);
    memcpy(bytes + 0x0C, &one, 4);
    memcpy(bytes + 0x04, &one, 4);
    memcpy(bytes + 0x50, &initialIdx, 4);
    memcpy(bytes + 0x54, &valueOffsetX, 4);
    memcpy(bytes + 0x00, &vt, 4);
    return row;
}

void appendTagOptionChoice(void* row, const char* display, const char* key, int intVal) {
    if (!row) return;
    void* val = mbaaNew(0x34);
    if (!val) return;
    reinterpret_cast<void*(__thiscall*)(void*, const char*, const char*, int)>(
        gameImage + 0x034DB0)(val, display, key, intVal);
    reinterpret_cast<void(__thiscall*)(void*, void*)>(gameImage + 0x034FA0)(row, val);
}

void setTagOptionChoiceDisplay(void* row, int idx, const char* display) {
    if (!row) return;
    reinterpret_cast<void(__thiscall*)(void*, int, const char*)>(gameImage + 0x034FE0)(row, idx, display);
}

void populateTagKeyRow(void* row, const tag::TagBinding& bind) {
    appendTagOptionChoice(row, "B+C",      "BC",  0);
    appendTagOptionChoice(row, "C+D",      "CD",  1);
    appendTagOptionChoice(row, "D+E",      "DE",  2);
    appendTagOptionChoice(row, "22D",      "22D", 3);
    appendTagOptionChoice(row, kTagTokQa,  "QA",  4);
    appendTagOptionChoice(row, kTagTokFn1, "FN1", 5);
    appendTagOptionChoice(row, kTagTokFn2, "FN2", 6);
    char customBuf[24]{};
    appendTagOptionChoice(row, tagCustomBindLabel(bind, customBuf), "CUSTOM", 7);
}

void appendTagSubmenuPage(void* pagesVec, void* menuRoot) {
    const auto s = i18n::current();
    void** pages = *reinterpret_cast<void***>(pagesVec);

    ensureTagConfigLoaded();
    g_tag.clearMenuPointers();

    // 1. Insert TAG BATTLE into MENU_ROOT at Row 3 (STORY -> SURVIVAL -> VERSUS -> TAG BATTLE -> TRAINING).
    void* rootItemsVec = static_cast<BYTE*>(pages[0]) + 0x40;
    auto* page = createSubmenu(menuRoot, pages[0], kTagMenuPage);
    if (!page) return;
    if (void* link = createMenuPageLink(ui::display(s->lang, ui::MENU_TAGId), kTagMenuPage)) {
        pushMenuItem(rootItemsVec, link);
        auto** first = *reinterpret_cast<void***>(static_cast<BYTE*>(rootItemsVec) + 0x00);
        auto** last  = *reinterpret_cast<void***>(static_cast<BYTE*>(rootItemsVec) + 0x04);
        if ((last - first) > 4) std::rotate(first + 3, last - 1, last);
    }

    // 2. Build MENU_TAG submenu page using native OptionValueRow widgets.
    g_tag.menuPage = page;
    addMenuAllowed(page, kTagStartAction);
    void* itemsVec = page + 0x40;

    const auto& cfg = g_tag.session.config;
    // Keep matchup hint in info_top only (avoid info_bottom's +30px double-line gap at 0x11EC52).
    void* rMatch = createTagOptionRow(ui::display(s->lang, ui::TAG_MATCHUPId),
                                      tagMatchupHintKey(static_cast<uint32_t>(cfg.matchup)),
                                      static_cast<uint32_t>(cfg.matchup));
    appendTagOptionChoice(rMatch, ui::display(s->lang, ui::TAG_MATCHUP_CPUId), "M0", 0);
    appendTagOptionChoice(rMatch, ui::display(s->lang, ui::TAG_MATCHUP_2PId),  "M1", 1);
    appendTagOptionChoice(rMatch, ui::display(s->lang, ui::TAG_MATCHUP_CVCId), "M2", 2);
    pushMenuItem(itemsVec, rMatch);
    g_tag.rowMatchup = rMatch;
    g_tag.lastRowIdx[0] = static_cast<uint32_t>(cfg.matchup);

    // Native Options match rules (using stock trilingual tokens: 051 TIMER, 050 WIN COUNT(VS), 038 DIFFICULTY, 044 DAMAGE).
    void* rTime = createTagOptionRow(ui::display(s->lang, 51), kTagTimerSpeedAction, cfg.timerSpeed);
    appendTagOptionChoice(rTime, ui::display(s->lang, 52),  "INF",     0);
    appendTagOptionChoice(rTime, ui::display(s->lang, 207), "SLOW",    1);
    appendTagOptionChoice(rTime, ui::display(s->lang, 179), "NORMAL",  2);
    appendTagOptionChoice(rTime, ui::display(s->lang, 170), "FAST",    3);
    appendTagOptionChoice(rTime, ui::display(s->lang, 171), "FASTEST", 4);
    pushMenuItem(itemsVec, rTime);
    g_tag.rowTimerSpeed = rTime;
    g_tag.lastRowIdx[4] = cfg.timerSpeed;

    const uint32_t winIdx = cfg.winCount - 1u;
    void* rWin = createTagOptionRow(ui::display(s->lang, 50), kTagWinCountAction, winIdx);
    appendTagOptionChoice(rWin, "1", "1", 1);
    appendTagOptionChoice(rWin, "2", "2", 2);
    appendTagOptionChoice(rWin, "3", "3", 3);
    pushMenuItem(itemsVec, rWin);
    g_tag.rowWinCount = rWin;
    g_tag.lastRowIdx[5] = winIdx;

    void* rDiff = createTagOptionRow(ui::display(s->lang, 38), kTagDifficultyAction, cfg.cpuDifficulty);
    appendTagOptionChoice(rDiff, ui::display(s->lang, 39), "D0", 0);
    appendTagOptionChoice(rDiff, ui::display(s->lang, 40), "D1", 1);
    appendTagOptionChoice(rDiff, ui::display(s->lang, 41), "D2", 2);
    appendTagOptionChoice(rDiff, ui::display(s->lang, 42), "D3", 3);
    appendTagOptionChoice(rDiff, ui::display(s->lang, 43), "D4", 4);
    pushMenuItem(itemsVec, rDiff);
    g_tag.rowDifficulty = rDiff;
    g_tag.lastRowIdx[6] = cfg.cpuDifficulty;

    void* rDmg = createTagOptionRow(ui::display(s->lang, 44), kTagDamageLevelAction, cfg.damageLevel);
    appendTagOptionChoice(rDmg, ui::display(s->lang, 45),  "G0", 0);
    appendTagOptionChoice(rDmg, ui::display(s->lang, 46),  "G1", 1);
    appendTagOptionChoice(rDmg, ui::display(s->lang, 179), "G2", 2);
    appendTagOptionChoice(rDmg, ui::display(s->lang, 47),  "G3", 3);
    appendTagOptionChoice(rDmg, ui::display(s->lang, 48),  "G4", 4);
    pushMenuItem(itemsVec, rDmg);
    g_tag.rowDamageLevel = rDmg;
    g_tag.lastRowIdx[7] = cfg.damageLevel;

    const uint32_t sdIdx = cfg.suddenDeath ? 1u : 0u;
    void* rSd = createTagOptionRow(ui::display(s->lang, ui::TAG_SUDDEN_DEATHId), kTagSuddenDeathAction, sdIdx);
    appendTagOptionChoice(rSd, kTagTokOff, "OFF", 0);
    appendTagOptionChoice(rSd, kTagTokOn,  "ON",  1);
    pushMenuItem(itemsVec, rSd);
    g_tag.rowSuddenDeath = rSd;
    g_tag.lastRowIdx[1] = sdIdx;

    const uint32_t p1Idx = cfg.p1Bind.menuOptionIndex();
    void* rP1 = createTagOptionRow(ui::display(s->lang, ui::TAG_P1_KEYId), kTagP1KeyAction, p1Idx);
    populateTagKeyRow(rP1, cfg.p1Bind);
    pushMenuItem(itemsVec, rP1);
    g_tag.rowP1Key = rP1;
    g_tag.lastRowIdx[2] = p1Idx;

    const uint32_t p2Idx = cfg.p2Bind.menuOptionIndex();
    void* rP2 = createTagOptionRow(ui::display(s->lang, ui::TAG_P2_KEYId), kTagP2KeyAction, p2Idx);
    populateTagKeyRow(rP2, cfg.p2Bind);
    pushMenuItem(itemsVec, rP2);
    g_tag.rowP2Key = rP2;
    g_tag.lastRowIdx[3] = p2Idx;

    if (void* sep = mbaaNew(0x50)) {
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(sep, "", "", 0);
        auto* sepBytes = static_cast<BYTE*>(sep);
        const DWORD zero = 0, two = 2;
        const DWORD sepVt = reinterpret_cast<DWORD>(gameImage + 0x184820);
        memcpy(sepBytes + 0x0C, &zero, 4);
        memcpy(sepBytes + 0x04, &two, 4);
        memcpy(sepBytes, &sepVt, 4);
        pushMenuItem(itemsVec, sep);
    }

    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::TAG_STARTId), kTagStartAction);
    addMenuAllowed(page, "VS_REPLAY");
    addStorySubmenuItem(itemsVec, ui::display(s->lang, 35), "VS_REPLAY");
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
}

inline BYTE* tagActiveMenuManager() noexcept {
    if (!g_tag.menuPage) return nullptr;
    auto* mgr = *reinterpret_cast<BYTE* const*>(storyCtxGlobalAddr);
    if (!mgr) return nullptr;
    const uint32_t idx = *reinterpret_cast<const uint32_t*>(mgr + 0x04);
    void** first = *reinterpret_cast<void***>(mgr + 0x0C);
    void** last  = *reinterpret_cast<void***>(mgr + 0x10);
    if (!first || !last || first >= last || idx >= static_cast<size_t>(last - first) ||
        first[idx] != g_tag.menuPage) return nullptr;
    return mgr;
}

bool isTagMenuPageActive() noexcept {
    return g_tag.menuPage != nullptr && tagActiveMenuManager() != nullptr;
}

inline void* tagCurrentMenuRow() noexcept {
    const auto* pageBytes = static_cast<const BYTE*>(g_tag.menuPage);
    if (!pageBytes) return nullptr;
    const int cur = *reinterpret_cast<const int*>(pageBytes + 0x38);
    void* const* itemsFirst = *reinterpret_cast<void* const* const*>(pageBytes + 0x40);
    void* const* itemsLast  = *reinterpret_cast<void* const* const*>(pageBytes + 0x44);
    if (!itemsFirst || !itemsLast || itemsFirst >= itemsLast || cur < 0 ||
        static_cast<size_t>(cur) >= static_cast<size_t>(itemsLast - itemsFirst)) return nullptr;
    return itemsFirst[cur];
}

inline bool isKeyDisallowedForTagCapture(uint32_t dik) noexcept {
    return dik == 0x1C || dik == 0x9C || dik == 0xDB || dik == 0xDC || dik == 0xB7 || dik == 0xC5;
}

// Called inside tickMenuWithVn BEFORE stock MainMenu tick: handles active live key/pad capture cleanly.
bool tickTagMenuCapturePre() noexcept {
    if (g_tag.capturingPort < 0) return false;
    BYTE* mgr = tagActiveMenuManager();
    if (!mgr || *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 25u) {
        g_tag.capturingPort = -1;
        return false;
    }

    if (BYTE* input = *reinterpret_cast<BYTE**>(gameImage + 0x1CA9B8)) {
        if (*reinterpret_cast<const void* const*>(gameImage + 0x3D4DF4)) {
            reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnMenuPoll)(input);
            reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnMenuMap)(input);
        }
    }

    const BYTE* dikBuf = gameImage + 0x1BB6F0;
    const BYTE* joyArr = gameImage + 0x1BB800;
    const int port = g_tag.capturingPort;
    void* row = (port == 0) ? g_tag.rowP1Key : g_tag.rowP2Key;
    if (!row || row != tagCurrentMenuRow()) {
        g_tag.capturingPort = -1;
        return false;
    }
    tag::TagBinding& bind = (port == 0) ? g_tag.session.config.p1Bind : g_tag.session.config.p2Bind;

    if (dikBuf[0x01] & 0x80u) {
        // ESC always cancels capture (even while waiting for release) and restores previous binding cleanly.
        char buf[24]{};
        setTagOptionChoiceDisplay(row, 7, tagCustomBindLabel(bind, buf));
        *reinterpret_cast<uint32_t*>(static_cast<BYTE*>(row) + 0x50) = bind.menuOptionIndex();
        g_tag.lastRowIdx[2 + port] = bind.menuOptionIndex();
        g_tag.capturingPort = -1;
        g_tag.captureWaitRelease = false;
    } else if (g_tag.captureWaitRelease) {
        bool anyHeld = false;
        for (int k = 1; k < 256 && !anyHeld; ++k) anyHeld = (dikBuf[k] & 0x80u) != 0;
        for (int j = 0; j < 16 && !anyHeld; ++j)
            anyHeld = *reinterpret_cast<const uint32_t*>(joyArr + j * 0x38 + 0x24) != 0u;
        if (!anyHeld) g_tag.captureWaitRelease = false;
    } else {
        bool captured = false;
        for (uint32_t k = 2; k < 256; ++k) {
            if (!isKeyDisallowedForTagCapture(k) && (dikBuf[k] & 0x80u)) {
                bind = {tag::TagBindKind::CustomKey, k, -1};
                captured = true;
                break;
            }
        }
        for (int j = 0; j < 16 && !captured; ++j) {
            const uint32_t cur = *reinterpret_cast<const uint32_t*>(joyArr + j * 0x38 + 0x24);
            if (!cur) continue;
            for (int b = 0; b < 32; ++b) {
                if (cur & (1u << b)) {
                    bind = {tag::TagBindKind::CustomPad, 0u, b};
                    captured = true;
                    break;
                }
            }
        }
        if (captured) {
            char buf[24]{};
            setTagOptionChoiceDisplay(row, 7, tagCustomBindLabel(bind, buf));
            *reinterpret_cast<uint32_t*>(static_cast<BYTE*>(row) + 0x50) = 7u;
            g_tag.lastRowIdx[2 + port] = 7u;
            saveTagConfigNow();
            g_tag.capturingPort = -1;
            gameImage[0x3D4847] = 1;
        }
    }

    // Verified at 0x4858B5: vt[5] (+0x14) is MainMenuManager::UpdateAndDraw(void).
    void** vt = *reinterpret_cast<void***>(mgr);
    reinterpret_cast<void(__thiscall*)(void*)>(vt[5])(mgr);
    return true;
}

// Called inside tickMenuWithVn AFTER stock MainMenu tick: sync OptionValueRow changes & Confirm-to-capture.
void tickTagMenuSyncPost() noexcept {
    if (g_tag.capturingPort >= 0 || !tagActiveMenuManager()) return;

    // 1. Check native P1-priority Confirm press on P1 Key or P2 Key row (resolved by pointer).
    void* curRow = tagCurrentMenuRow();
    if (!curRow) return;
    const int keyPort = (curRow == g_tag.rowP1Key) ? 0 : ((curRow == g_tag.rowP2Key) ? 1 : -1);
    if (keyPort >= 0) {
        if (const BYTE* input = *reinterpret_cast<const BYTE* const*>(gameImage + 0x1CA9B8)) {
            const auto readButtons = reinterpret_cast<void(__thiscall*)(const BYTE*, DWORD*, DWORD*)>(
                gameImage + 0x076890);
            const BYTE* p1Port = input + 0x518;
            DWORD edges = 0, held = 0;
            readButtons(p1Port, &edges, &held);
            if (!edges && !held && !((p1Port[0x22] & 0x80u) && (p1Port[0x22] & 0x0Fu))) {
                readButtons(input + 0x544, &edges, &held);
            }
            if ((edges & 3u) == 1u) {
                void* row = (keyPort == 0) ? g_tag.rowP1Key : g_tag.rowP2Key;
                setTagOptionChoiceDisplay(row, 7, ui::display(i18n::current()->lang, ui::TAG_PRESS_KEYId));
                *reinterpret_cast<uint32_t*>(static_cast<BYTE*>(row) + 0x50) = 7u;
                g_tag.lastRowIdx[2 + keyPort] = 7u;
                g_tag.capturingPort = keyPort;
                g_tag.captureWaitRelease = true;
                gameImage[0x3D4847] = 1;
                return;
            }
        }
    }

    // 2. Sync Left/Right OptionValueRow changes and persist to tag_config.json.
    auto readRow = [](void* row) noexcept -> uint32_t {
        return *reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(row) + 0x50);
    };
    bool changed = false;

    const uint32_t matchIdx = readRow(g_tag.rowMatchup);
    if (matchIdx != g_tag.lastRowIdx[0]) {
        g_tag.lastRowIdx[0] = matchIdx;
        g_tag.session.config.matchup = static_cast<tag::Matchup>(matchIdx);
        const char* key = tagMatchupHintKey(matchIdx);
        reinterpret_cast<void(__thiscall*)(void*, const char*, size_t)>(gameImage + 0x003F50)(
            static_cast<BYTE*>(g_tag.rowMatchup) + 0x38, key, strlen(key));
        changed = true;
    }
    const uint32_t sdIdx = readRow(g_tag.rowSuddenDeath);
    if (sdIdx != g_tag.lastRowIdx[1]) {
        g_tag.lastRowIdx[1] = sdIdx;
        g_tag.session.config.suddenDeath = (sdIdx != 0u);
        changed = true;
    }
    const uint32_t timeIdx = readRow(g_tag.rowTimerSpeed);
    if (timeIdx != g_tag.lastRowIdx[4]) {
        g_tag.lastRowIdx[4] = timeIdx;
        g_tag.session.config.timerSpeed = timeIdx;
        changed = true;
    }
    const uint32_t winIdx = readRow(g_tag.rowWinCount);
    if (winIdx != g_tag.lastRowIdx[5]) {
        g_tag.lastRowIdx[5] = winIdx;
        g_tag.session.config.winCount = winIdx + 1u;
        changed = true;
    }
    const uint32_t diffIdx = readRow(g_tag.rowDifficulty);
    if (diffIdx != g_tag.lastRowIdx[6]) {
        g_tag.lastRowIdx[6] = diffIdx;
        g_tag.session.config.cpuDifficulty = diffIdx;
        changed = true;
    }
    const uint32_t dmgIdx = readRow(g_tag.rowDamageLevel);
    if (dmgIdx != g_tag.lastRowIdx[7]) {
        g_tag.lastRowIdx[7] = dmgIdx;
        g_tag.session.config.damageLevel = dmgIdx;
        changed = true;
    }
    for (int port = 0; port < 2; ++port) {
        void* row = (port == 0) ? g_tag.rowP1Key : g_tag.rowP2Key;
        const uint32_t idx = readRow(row);
        if (idx == g_tag.lastRowIdx[2 + port]) continue;
        g_tag.lastRowIdx[2 + port] = idx;
        tag::TagBinding& bind = (port == 0) ? g_tag.session.config.p1Bind : g_tag.session.config.p2Bind;
        if (idx < tag::kPresetBindCount) {
            bind = {static_cast<tag::TagBindKind>(idx), 0u, -1};
            changed = true;
        }
        // Choice 7 (CUSTOM) does not trap on Left/Right browse; pressing Confirm starts live capture.
    }

    if (changed) {
        gameImage[0x3D4848] = 1;
        saveTagConfigNow();
    }
}

void beginTagBattleCss(uint32_t side) noexcept {
    ensureTagConfigLoaded();
    abortSurvivalSession();
    abortTagReplayAll(false);
    g_tag.session.beginCss(side);
    g_tag.session.returnToTagMenu = false;
    g_tag.resetBattleInput();
    syncTagPodFlags();

    const auto matchup = activeTagConfig().matchup;
    if (matchup == tag::Matchup::P1VsP2) {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083F60)(side); // VS_PLAYER (ret 4)
    } else if (matchup == tag::Matchup::CpuVsCpu) {
        reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage + 0x084020)(side, 0u); // VS_CvC (ret 8)
    } else {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083FC0)(side); // VS_CPU (ret 4)
    }

    // Keep native recording enabled. Only the TAG save hooks redirect the output.
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B94) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x101u;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 20u;
    gameImage[kVnMenuInitFlag] = 1u;
}

// ============================================================================
// 2. In-Place 2-Step Native AACC TAG Character Select (Screen 0x14)
// ============================================================================

struct TagCssCell {
    int32_t index;     // +00
    int32_t delay;     // +04
    int32_t charId;    // +08 (-1 = empty/removed)
    int32_t x;         // +0C
    int32_t y;         // +10
    float animation;   // +14
};
static_assert(sizeof(TagCssCell) == 24, "TagCssCell stride must be 24 bytes");

inline TagCssCell* tagCssCells() noexcept {
    return *reinterpret_cast<TagCssCell**>(gameImage + 0x3D8CA4);
}

inline int32_t tagFindCssGridCell(uint32_t charId) noexcept {
    const auto* cells = tagCssCells();
    // VS reselect also uses this lookup and its grid includes native duos.
    if (cells && charId < 100u) {
        for (int i = 0; i < 63; ++i)
            if (cells[i].charId == static_cast<int32_t>(charId)) return i;
    }
    return -1;
}

inline void resetTagMoonWheel(uint32_t side, bool fullReset) noexcept {
    BYTE* base = *reinterpret_cast<BYTE**>(gameImage + 0x3D8C80);
    if (!base) return;
    BYTE* wheel = base + side * 0x38;
    if (fullReset) {
        std::memset(wheel, 0, 0x30); // preserve +30/+34 screen anchors
    } else {
        *reinterpret_cast<DWORD*>(wheel + 0x04) = 0u; // clear confirmed Moon badge phase (1000/1001)
    }
}

// The host passes a copy of the cursor index to 080FF0. Empty rows and
// columns have no stopping cell in the stock 081740/081780 movement loops.
inline bool repairTagCssCursor(uint32_t side) noexcept {
    const auto* cells = tagCssCells();
    if (!cells || side >= 2u) return false;
    DWORD* cur = tagCssCursor(side);
    const DWORD cid = cur[5];
    const int cell = cur[4] < 63u ? cells[cur[4]].charId : -1;
    if (cell == 99) {
        // Random can keep the result while the Moon/color selector is open.
        if (!tag::isRandomEligibleChar(cid)) cur[5] = 99u;
        if (cur[6] >= tag::kMoonCount) cur[6] = 0;
        if (cur[7] >= tag::kColorCount) cur[7] = 0;
        return true;
    }
    if (!tag::isTagPlayableChar(cid) || static_cast<DWORD>(cell) != cid) {
        int index = cid == 99u || tag::isTagPlayableChar(cid) ? tagFindCssGridCell(cid) : -1;
        if (index < 0) index = tagFindCssGridCell(side ? 11u : 0u);
        if (index < 0) {
            for (int i = 0; i < 63; ++i) {
                if (tag::isTagPlayableChar(cells[i].charId)) { index = i; break; }
            }
        }
        if (index < 0) return false;
        cur[4] = static_cast<DWORD>(index);
        cur[5] = static_cast<DWORD>(cells[index].charId);
        if (cur[5] != cid) {
            cur[6] = tag::defaultMoonForChar(cur[5]);
            cur[7] = 0u;
            resetTagMoonWheel(side, true);
        }
    }
    if (cur[5] == 99u) {
        if (cur[6] >= tag::kMoonCount) cur[6] = 0;
    } else if (!tag::isAllowedMoonForChar(cur[5], cur[6])) {
        cur[6] = tag::defaultMoonForChar(cur[5]);
    }
    if (tag::isGiantBossChar(cur[5]) || cur[7] >= tag::kColorCount) cur[7] = 0u;
    return true;
}

bool prepareSoloGridInput(DWORD side, DWORD indexPtr) noexcept {
    if (!indexPtr || !repairTagCssCursor(side)) return false;
    *reinterpret_cast<DWORD*>(indexPtr) = tagCssCursor(side)[4];
    return true;
}

void checkSoloGridRoll(DWORD side, DWORD indexPtr, DWORD cidPtr, DWORD confirmedPtr) noexcept {
    // 081892 resolves Random once, then 082230 writes these locals back.
    // Keep ordinary results intact. Never carry a boss/E choice across a roll.
    if (!*reinterpret_cast<const DWORD*>(confirmedPtr)) return;
    const DWORD index = *reinterpret_cast<const DWORD*>(indexPtr);
    const auto* cells = tagCssCells();
    if (!cells || index >= 63u || cells[index].charId != 99) return;
    auto& cid = *reinterpret_cast<DWORD*>(cidPtr);
    if (!tag::isRandomEligibleChar(cid))
        cid = tag::kSoloRandomRoster[nextRandom() % tag::kSoloRandomRoster.size()];
    auto* cur = tagCssCursor(side);
    if (cur[6] >= tag::kMoonCount) cur[6] = nextRandom() % tag::kMoonCount;
}

tag::FighterPick soloCssLockPick(DWORD side) noexcept {
    const auto* cells = tagCssCells();
    auto* cur = tagCssCursor(side);
    if (!cells || cur[4] >= 63u || !tag::isTagPlayableChar(cur[5])) return {};
    const int cell = cells[cur[4]].charId;
    if (cell == 99) {
        if (!tag::isRandomEligibleChar(cur[5])) return {};
        if (cur[6] >= tag::kMoonCount) cur[6] = nextRandom() % tag::kMoonCount;
    } else if (static_cast<DWORD>(cell) != cur[5]) {
        return {};
    }
    if (tag::isGiantBossChar(cur[5])) cur[7] = 0u;
    return {cur[5], cur[6], cur[7], static_cast<uint32_t>(tagFindCssGridCell(cur[5])), true};
}

void restoreSoloMainCursor(DWORD side, uint32_t cid, uint32_t moon, uint32_t color,
                           DWORD indexPtr, DWORD cidPtr, DWORD confirmedPtr) noexcept {
    auto* cur = tagCssCursor(side);
    cur[4] = static_cast<DWORD>(tagFindCssGridCell(cid));
    cur[5] = cid;
    cur[6] = moon;
    cur[7] = color;
    repairTagCssCursor(side);
    *reinterpret_cast<DWORD*>(indexPtr) = cur[4];
    *reinterpret_cast<DWORD*>(cidPtr) = cur[5];
    *reinterpret_cast<DWORD*>(confirmedPtr) = 0;
    // 0E44A9 resets Moon and color when the portrait changes.
    if (auto* art = *reinterpret_cast<BYTE**>(gameImage + 0x3B433C)) {
        auto& cached = *reinterpret_cast<DWORD*>(art + side * 0x1DC + 0x16C);
        if (cached != cur[5]) cached = MAXDWORD;
        else reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
    }
    resetTagMoonWheel(side, false);
}

void configureTagCssCursors(bool preserveMains) noexcept {
    const auto matchup = activeTagConfig().matchup;
    const uint32_t hSide = g_tag.session.humanSide & 1u;

    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x101u;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;

    for (uint32_t s = 0; s < 2u; ++s) {
        DWORD* cur = tagCssCursor(s);
        DWORD* cfg = tagSlotCfg(s);
        cfg[0] = activeTagSideIsCpu(s) ? 1u : 0u;
        cfg[4] = s;
        cfg[6] = 0u;
        cfg[7] = 100u;
        cur[1] = 0u;
        cur[2] = (matchup == tag::Matchup::P1VsP2) ? s : ((s == hSide) ? hSide : 0xFFFFFFFFu);
        cur[3] = 0xFFFFFFFFu;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B44B0 + s * 4) =
            (matchup == tag::Matchup::P1VsP2 || s == hSide) ? 1u : 0u;
    }

    if (!preserveMains) {
        g_tag.session.cssStep[0] = g_tag.session.cssStep[1] = 0u;
        g_tag.session.picks[0][0] = g_tag.session.picks[0][1] = {};
        g_tag.session.picks[1][0] = g_tag.session.picks[1][1] = {};
    } else {
        // Stage Select B-cancel: native 0x0E6800(1) already preserved CID/Moon/Color & cells.
        for (uint32_t s = 0; s < 2u; ++s) {
            g_tag.session.cssStep[s] = g_tag.session.picks[s][0].valid ? 1u : 0u;
            g_tag.session.picks[s][1].valid = false;
            resetTagMoonWheel(s, false);
        }
        if (matchup != tag::Matchup::P1VsP2) {
            const uint32_t opp = hSide ^ 1u;
            g_tag.session.picks[hSide][1].valid = true;
            g_tag.session.cssStep[hSide] = 2u;
            tagCssCursor(hSide)[1] = 5u;
            tagSlotCfg(hSide)[6] = 1u;
            tagCssCursor(opp)[2] = hSide;
            tagCssCursor(opp)[3] = hSide;
        }
    }

    for (uint32_t s = 0; s < 2u; ++s) repairTagCssCursor(s);
}

void __fastcall tagCssStageCancelHook(int preserveFlag) {
    reinterpret_cast<void(__fastcall*)(int)>(gameImage + kTagCssStageCancelTarget)(preserveFlag);
    if (isTeamCssActive()) return configureTeamCss(true);
    if (isTagCssActive()) configureTagCssCursors(true);
}

int __fastcall tagCssGridUpdateHook(void* css, void*, DWORD side, DWORD pad, DWORD a3, DWORD a4, DWORD a5, DWORD a6) {
    if (isTeamCssActive()) return teamGridUpdate(css, side, pad, a3, a4, a5, a6);
    const auto orig = reinterpret_cast<int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)>(
        gameImage + kTagCssGridUpdateTarget);
    if (!isTagCssActive()) return orig(css, side, pad, a3, a4, a5, a6);
    if (side >= 2 || pad >= 2 || !prepareSoloGridInput(side, a3)) return 1;

    DWORD* cur = tagCssCursor(side);
    const DWORD savedPrev = cur[3];
    const bool onPartnerStep = (g_tag.session.cssStep[side] == 1u);
    if (onPartnerStep) cur[3] = 0xFFFFFFFFu;

    const int ret = orig(css, side, pad, a3, a4, a5, a6);
    if (ret) checkSoloGridRoll(side, a3, a5, a6);
    if (onPartnerStep) {
        cur[3] = savedPrev;
        if (ret == 0) {
            // B-cancel on 2nd Grid -> restore 1st fighter cleanly without letting 0x082230 or 0x0E44A9 clobber it!
            g_tag.session.cssStep[side] = 0u;
            auto& m = g_tag.session.picks[side][0];
            m.valid = false;
            restoreSoloMainCursor(side, m.charId, m.moon, m.color, a3, a5, a6);
            return 1;
        }
    } else if (savedPrev < 2u && cur[2] == 0xFFFFFFFFu) {
        // Native 0x481920 handed control back to human side: drop it to 2nd Grid & consume pad dir + btn edge!
        g_tag.session.cssStep[savedPrev] = 1u;
        g_tag.session.picks[savedPrev][1].valid = false;
        resetTagMoonWheel(savedPrev, false);
        repairTagCssCursor(savedPrev);
        auto* padIn = static_cast<BYTE*>(css) + pad * 0x10;
        padIn[0x18] = 0u;
        *reinterpret_cast<DWORD*>(padIn + 0x1C) = 0u;
    }
    return ret;
}

void __stdcall tagCssState4LockHook(DWORD side, DWORD a2) {
    if (isTeamCssActive()) return teamCssLock(side, a2);
    const auto orig = reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage + kTagCssState4LockTarget);
    if (!isTagCssActive()) {
        orig(side, a2);
        return;
    }

    if (side >= 2u || g_tag.session.cssStep[side] >= 2u) return;
    DWORD* cur = tagCssCursor(side);
    const auto pick = soloCssLockPick(side);
    if (!pick.isReady()) {
        // Reject stale Random rolls or invalid cursors without entering native lock/handoff.
        tagSlotCfg(side)[6] = 0u;
        cur[1] = cur[6] = cur[7] = 0u;
        resetTagMoonWheel(side, true);
        repairTagCssCursor(side);
        return;
    }

    if (g_tag.session.cssStep[side] == 0u) {
        // Step 1 (1st fighter) confirmed -> save 1st and cleanly reset Moon/Color/MoonWheel for 2nd fighter!
        g_tag.session.picks[side][0] = pick;
        g_tag.session.cssStep[side] = 1u;
        tagSlotCfg(side)[6] = 0u;
        cur[1] = cur[7] = 0u;
        cur[6] = tag::defaultMoonForChar(pick.charId);
        resetTagMoonWheel(side, true);
        reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
        return;
    }

    // Step 2 (2nd fighter) confirmed -> save 2nd and invoke native State 4 Lock + CPU handoff!
    g_tag.session.picks[side][1] = pick;
    g_tag.session.cssStep[side] = 2u;
    orig(side, a2);
}

void __fastcall tagCssState5UnlockHook(void* css, void*, DWORD side, DWORD a2) {
    reinterpret_cast<void(__thiscall*)(void*, DWORD, DWORD)>(gameImage + kTagCssState5UnlockTarget)(css, side, a2);
    if (isTeamCssActive()) return teamCssUnlock(side);
    if (isTagCssActive() && side < 2u && tagCssCursor(side)[1] == 0u) {
        g_tag.session.cssStep[side] = 1u;
        g_tag.session.picks[side][1].valid = false;
        resetTagMoonWheel(side, false);
        repairTagCssCursor(side);
    }
}

// Shared drawing helpers. Note: host 0x1CB62E = filter (1=Point, 2=Linear), 0x1CB62F = blend (1=Alpha, 2=Additive).
// Both helpers use the enclosing pass's sprite state.
void tagDrawGauge01Text(int x, int y, std::string_view text, int glyphW, int glyphH, int stride,
                        DWORD argb, int zLayer, bool rightAlign = false) noexcept {
    if (text.empty()) return;
    void* fontTex = *reinterpret_cast<void* const*>(gameImage + 0x1BC334);
    if (!fontTex) return;
    const int len = static_cast<int>(text.size());
    int drawX = rightAlign ? (x - ((len - 1) * stride + glyphW)) : x;
    for (int i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 0x20u && c <= 0x7Eu) {
            const int idx = static_cast<int>(c - 0x20u);
            const int box[11] = {
                drawX, y, glyphW, glyphH,
                (idx & 31) * 16, ((idx >> 5) + 1) * 16, 16, 16,
                static_cast<int>(argb), 0, zLayer
            };
            drawQuad(fontTex, box);
        }
        drawX += stride;
    }
}

inline void tagUiQuad(void* tex, int x, int y, int w, int h,
                      int u, int v, int uw, int vh, DWORD argb, int zLayer) noexcept {
    if (!tex || w <= 0 || h <= 0) return;
    const int box[11] = {x, y, w, h, u, v, uw, vh, static_cast<int>(argb), 0, zLayer};
    drawQuad(tex, box);
}

inline void tagSolidRect(int x, int y, int w, int h, DWORD argb, int zLayer) noexcept {
    if (w <= 0 || h <= 0 || !(argb >> 24)) return;
    const int box[11] = {x, y, w, h, 0, 0, w, h, static_cast<int>(argb), 0, zLayer};
    drawQuad(nullptr, box);
}

// Browser entries contain the host's x86 MSVC string at +0x20. Never cast it to
// the DLL's std::string or retain host pointers after releasing the cache lock.
bool tagReplayEntryMeta(const BYTE* entry, tag::TagReplayFooter& meta) noexcept {
    if (!g_tag.replay.browserOwned || !entry) return false;
    const BYTE* str = entry + 0x20;
    const char* path = *reinterpret_cast<const DWORD*>(str + 0x14) >= 16u
        ? *reinterpret_cast<const char* const*>(str) : reinterpret_cast<const char*>(str);
    const auto key = tag::normalizeReplayPathKey(path);
    std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
    const auto it = g_tag.replay.browserMetaCache.find(key);
    if (it == g_tag.replay.browserMetaCache.end()) return false;
    meta = it->second;
    return true;
}

// 095A4C/098C00 resize the vector at +9C/+A0 to 100 records of 0x14.
// 09646D empties it on teardown. Check the live span before the unchecked
// stock 098540 writes its request bits, including the two main portraits.
BYTE* soloReplayPortraitRecord(BYTE* filer, uint32_t cid) noexcept {
    if (!filer || cid >= 100u) return nullptr;
    const auto begin = i18n::readUnaligned<uintptr_t>(filer + 0x9C);
    const auto end = i18n::readUnaligned<uintptr_t>(filer + 0xA0);
    if (!begin || end < begin || (end - begin) / 0x14u <= cid) return nullptr;
    return reinterpret_cast<BYTE*>(begin + cid * 0x14u);
}

void drawSoloReplayPartners(BYTE* filer, int y, uint32_t first, uint32_t second) noexcept {
    auto* recP1 = soloReplayPortraitRecord(filer, first);
    auto* recP2 = soloReplayPortraitRecord(filer, second);
    if (!recP1 || !recP2) return;
    *reinterpret_cast<DWORD*>(recP1) |= 1u;
    *reinterpret_cast<DWORD*>(recP2) |= 2u;
    void* texP1 = *reinterpret_cast<void**>(recP1 + 0x0C);
    void* texP2 = *reinterpret_cast<void**>(recP2 + 0x10);
    // Missing rip_cha art is legal. tagUiQuad skips only the absent half.
    // Match stock 0x098540 diagonal-slash compositing: draw P2 (left-alpha diagonal)
    // first at baseX + trunc(w * 0.45f), then P1 (opaque left strip) second at baseX.
    // Fits strictly inside [564, 607) between stock main pair [504, 562) and scrollbar [607, 625).
    constexpr int kBaseX = 564;
    constexpr int kW = 30;
    constexpr int kH = 12;
    constexpr int kOverlap = 13; // trunc(30 * 0.45f) matching host 0x0985D9 (-0.45f)
    const int depth = *reinterpret_cast<const int*>(filer + 8);
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagUiQuad(texP2, kBaseX + kOverlap, y + 2, kW, kH, 0, 0, 40, 16, 0xFFFFFFFFu, depth);
    tagUiQuad(texP1, kBaseX,            y + 2, kW, kH, 0, 0, 40, 16, 0xFFFFFFFFu, depth);
}

void __fastcall tagReplayRowPortraitsImpl(BYTE* filer, void*, BYTE* entry, int y, int p1, int p2, float scale) {
    const bool teamOwned = isTeamReplayOwned();
    if ((teamOwned || g_tag.replay.browserOwned) &&
        (!soloReplayPortraitRecord(filer, p1) || !soloReplayPortraitRecord(filer, p2))) return;
    reinterpret_cast<void(__thiscall*)(BYTE*, int, int, int, int, float)>(
        gameImage + kTagReplayRowPortraitsTarget)(filer, 0, y, p1, p2, scale);
    if (teamOwned) return teamReplayPortraits(filer, entry, y);
    tag::TagReplayFooter meta{};
    if (tagReplayEntryMeta(entry, meta)) drawSoloReplayPartners(filer, y, meta.slots[2].charId, meta.slots[3].charId);
}

__declspec(naked) void tagReplayRowPortraitsHook() {
    __asm {
        mov [esp + 4], esi  // unused first stack argument
        jmp tagReplayRowPortraitsImpl
    }
}

void __fastcall tagReplaySetMatchup(const BYTE* entry, const char** text) noexcept {
    if (isTeamReplayOwned()) return teamReplayMatchup(entry, text);
    tag::TagReplayFooter meta{};
    if (!tagReplayEntryMeta(entry, meta)) return;
    try {
        static thread_local char line[160];
        const auto matchup = tag::buildTagReplayMatchupLine(meta);
        const size_t n = (std::min)(sizeof(line) - 1, matchup.size());
        memcpy(line, matchup.data(), n);
        line[n] = '\0';
        *text = line;
    } catch (...) {
        // Leave the native matchup untouched on allocation failure.
    }
}

__declspec(naked) void tagReplayMatchupHook() {
    // EDI is the selected entry. __fastcall preserves EBX/ESI/EDI. Pass a
    // pointer to argument 3 (ESP+0x0C before saving ECX) and tail-call stock.
    __asm {
        push ecx
        lea edx, [esp + 10h]
        mov ecx, edi
        call tagReplaySetMatchup
        pop ecx
        mov eax, gameImage
        add eax, kTagReplayMatchupTarget
        jmp eax
    }
}

// Native charId -> csel_icon00 tile index table at MBAA.exe RVA 0x1897E8 (verified at 0x0E5982 & 0x0E5B26).
inline int tagFindCssTileIndex(uint32_t charId) noexcept {
    if (charId == 99u) return 29;
    if (charId == 27u) return 36;
    // 0E5978 accepts IDs through 100. Keep this lookup within the solo ID range.
    if (!gameImage || charId >= 64u) return -1;
    return reinterpret_cast<const int32_t*>(gameImage + 0x1897E8)[charId];
}

// 100% Native AACC CSS Bottom Order Display:
//   - Zero custom templates/boxes/bars: uses csel_icon00 framed portraits directly
//   - Native gauge03 red/blue 1/2 order digits (fallback csel_Part00) at bottom-left
//   - Native csel_style00 blue-outlined C/F/H/E Moon icon (fallback csel_Cursor00) at top-right of every portrait
//   - Fixed horizontal row, hidden during Moon Wheel & Stage Select
void drawTagCssNativeOrder() noexcept {
    if (!isTagCssActive()) return;

    const auto ptr = [](DWORD rva) noexcept -> void* {
        return *reinterpret_cast<void* const*>(gameImage + rva);
    };
    const auto f32 = [](const BYTE* p) noexcept {
        return *reinterpret_cast<const float*>(p);
    };

    void* icons  = ptr(0x3D8CC0); // csel_icon00.png (framed portraits v>=256)
    void* digits = ptr(0x1BC33C); // gauge03.png (1P red 1/2 v=32, 2P blue 1/2 v=80)
    void* parts  = ptr(0x1B5A60); // csel_Part00.png (white 1/2 fallback v=96)
    void* style  = ptr(0x3D8C8C); // csel_style00.png (blue-outlined C/F/H/E u=272+moon*32, v=128)
    void* cursor = ptr(0x1B5A58); // csel_Cursor00.png (Moon fallback)

    const auto* wheel = static_cast<const BYTE*>(ptr(0x3D8C80));
    const auto* cells = tagCssCells();
    if (!icons || !wheel || !cells) return;
    if (!*reinterpret_cast<const DWORD*>(gameImage + 0x3D8CB0)) return;
    if (f32(gameImage + 0x41E954) < 1.0f) return; // Stage Select transition curtain

    for (unsigned s = 0; s < 2u; ++s) {
        if (f32(wheel + s * 0x38 + 0x18) > 0.0f) return; // hide while either Moon Wheel animates
    }

    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    for (unsigned s = 0; s < 2u; ++s) {
        const DWORD* cur = tagCssCursor(s);
        const unsigned step = g_tag.session.cssStep[s];

        for (unsigned r = 0; r < 2u; ++r) {
            const auto& pick = g_tag.session.picks[s][r];
            const bool locked = (step > r);
            const bool active = (step == r) && (cur[2] != 0xFFFFFFFFu);
            if (!locked && !active) continue;

            // Use the live cell so Random shows '?' even after a previous roll.
            if (active && cur[1] == 0u && cur[4] >= 63u) continue;
            const uint32_t cid = locked
                ? pick.charId
                : (cur[1] == 0u ? static_cast<uint32_t>(cells[cur[4]].charId) : cur[5]);
            if (!tag::isTagPlayableChar(cid) && !(active && cid == 99u)) continue;

            const int t = tagFindCssTileIndex(cid);
            if (t < 0 || t > 36) continue;
            const int x = s ? (364 - static_cast<int>(r) * 40) : (240 + static_cast<int>(r) * 40);
            const int y = 407;
            const int w = 36;
            const int h = 42;

            // Native framed portrait icon (exact 46x54 crop trimming transparent padding)
            tagUiQuad(icons, x, y, w, h, (t % 10) * 48 + 1, (t / 10) * 64 + 261, 46, 54,
                      locked ? 0xFFFFFFFFu : 0xCCFFFFFFu, 0x1C4);

            // Native 1 / 2 order marker (1P Red / 2P Blue) at bottom-left corner
            const int d = 14;
            const int du = 16 * (static_cast<int>(r) + 1);
            if (digits) {
                tagUiQuad(digits, x - 4, y + h - d + 1, d, d, du, s ? 80 : 32, 16, 16, 0xFFFFFFFFu, 0x1C5);
            } else if (parts) {
                tagUiQuad(parts, x - 4, y + h - d + 1, d, d, du, 96, 16, 16, 0xFFFFFFFFu, 0x1C5);
            }

            // Native Moon Style icon anchored at TOP-RIGHT corner of portrait (both 1P & 2P!)
            if (!locked && cur[1] < 1u) continue;
            const uint32_t moon = tag::moonDisplayIndex(locked ? pick.moon : cur[6]);
            if (moon >= tag::kDisplayMoonCount) continue;
            const int m = 16;
            const int mx = x + w - m + 4;
            const int my = y - 3;
            if (style) {
                tagUiQuad(style, mx, my, m, m, 272 + static_cast<int>(moon) * 32, 128, 32, 32, 0xFFFFFFFFu, 0x1C6);
            } else if (cursor && moon < tag::kMoonCount) {
                static constexpr int kMoonU[3] = {112, 0, 224};
                tagUiQuad(cursor, mx, my, m, m, kMoonU[moon], 288, 56, 56, 0xFFFFFFFFu, 0x1C6);
            } else {
                tagUiQuad(ptr(0x1BC348), mx, my, m, m, static_cast<int>(moon) * 48, 0, 48, 48,
                          0xFFFFFFFFu, 0x1C6);
            }
        }
    }
}

void __fastcall tagCssDrawSceneHook(void* css, void*) {
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagCssDrawSceneTarget)(css);
    if (isTeamCssActive()) return teamCssDraw(static_cast<const BYTE*>(css));
    if (!isTagCssActive()) return;
    drawTagCssNativeOrder();
    // Only the order cards yield to the wheel. A locked side retains its name.
    drawTagCssTeamNameOverlay(static_cast<const BYTE*>(css));
}

bool handleTagCssCommit() noexcept {
    if (!isTagCssActive()) return false;

    // Consume incomplete TAG commits: returning false would run the stock two-player commit.
    if (!g_tag.session.readyToCommit()) return true;
    tag::FighterPick flat[4] = {
        g_tag.session.picks[0][0], // Slot 0: P1 Main
        g_tag.session.picks[1][0], // Slot 1: P2 Main
        g_tag.session.picks[0][1], // Slot 2: P1 Partner
        g_tag.session.picks[1][1], // Slot 3: P2 Partner
    };
    tag::resolveFourWayColors(flat);
    if (!tag::validCommittedSoloSlots(flat)) return true;
    g_tag.session.picks[0][0] = flat[0];
    g_tag.session.picks[1][0] = flat[1];
    g_tag.session.picks[0][1] = flat[2];
    g_tag.session.picks[1][1] = flat[3];

    const unsigned fighterOption = reinterpret_cast<unsigned(__cdecl*)()>(gameImage + kFighterOption)();
    for (uint32_t s = 0; s < 4u; ++s) {
        const uint32_t side = s & 1u;
        DWORD* cfg = tagSlotCfg(s);
        std::memset(cfg, 0, sizeof(DWORD) * 11);
        cfg[0] = activeTagSideIsCpu(side) ? 1u : 0u;
        cfg[1] = flat[s].color;
        cfg[2] = flat[s].charId;
        cfg[4] = side;
        cfg[5] = flat[s].moon;
        cfg[6] = 1u;
        cfg[7] = 100u;
        cfg[8] = fighterOption;
    }

    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x101u;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B94) = 1u;
    for (unsigned side = 0; side < 2u; ++side) {
        auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + side * 0x12A0);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnArcadeRouteReset)(route);
        resetNativeRunStats(side);
        route[1] = 1u; // prevents WinDemo 0x004929B0 from branching to Arcade Ending
        route[0x1230 / 4] = flat[side].charId;
        route[0x1234 / 4] = flat[side].color;
        route[0x1238 / 4] = flat[side].moon;
    }
    return true;
}

bool handleTagCssExit() noexcept {
    if (!isTagCssActive()) return false;
    if (!g_tag.session.readyToCommit()) {
        configureTagCssCursors(false);
        return true;
    }
    saveHostBattleRules();
    g_tag.session.beginBattle();
    g_tag.resetBattleInput();
    syncTagPodFlags();
    applyTagBattleRules();

    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8u;
    gameImage[kVnMenuInitFlag] = 1u;

    char msg[240];
    sprintf_s(msg, "TAG BATTLE launch: P1=(%u/M%u + %u/M%u) vs P2=(%u/M%u + %u/M%u) SD=%d T=%u W=%u D=%u DMG=%u\r\n",
              g_tag.session.picks[0][0].charId, g_tag.session.picks[0][0].moon,
              g_tag.session.picks[0][1].charId, g_tag.session.picks[0][1].moon,
              g_tag.session.picks[1][0].charId, g_tag.session.picks[1][0].moon,
              g_tag.session.picks[1][1].charId, g_tag.session.picks[1][1].moon,
              activeTagConfig().suddenDeath ? 1 : 0,
              activeTagConfig().timerSpeed, activeTagConfig().winCount,
              activeTagConfig().cpuDifficulty, activeTagConfig().damageLevel);
    logLine(msg);
    return true;
}

// ============================================================================
// 3. Screen 8 4-Slot Loader, cmdData+0x28/+0x2C Init & Round Init
// ============================================================================

void __fastcall tagLoadPartnerSlotHook(void* loader, void*, DWORD side, DWORD* outDesc) {
    if (isTeamBattleActive() && side < 2) return teamDescriptor(side + 2, outDesc);
    if (!isTagBattleActive() || side >= 2u) {
        reinterpret_cast<void(__thiscall*)(void*, DWORD, DWORD*)>(
            gameImage + kTagLoadPartnerSlotTarget)(loader, side, outDesc);
        prebattleDescriptor(loader, side, outDesc);
        return;
    }
    // 0x0A015B..0x0A0163 already zeroed outDesc; populate partner slot 2/3 with File1 solo (sub_idx=0).
    const auto& partner = g_tag.session.picks[side][1];
    outDesc[0] = activeTagSideIsCpu(side) ? 1u : 0u;
    outDesc[1] = partner.color;
    outDesc[2] = partner.charId;
    outDesc[4] = side;
    outDesc[5] = partner.moon;
    outDesc[7] = 100u;
    prebattleDescriptor(loader, side, outDesc);
}

void __fastcall tagLoadCpfHook(DWORD slot) {
    prebattleCpf(slot);
    if (isTeamBattleActive()) return teamLoadCpf(slot);
    const auto orig = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + kTagLoadCpfTarget);
    if (!isTagBattleActive() || slot >= 4u) {
        orig(slot);
        return;
    }

    BYTE* slotPtr = tagFighterSlot(slot);
    BYTE* body = slotPtr + 4;
    const uint32_t cid = body[1];

    // 1. Restore true per-slot Moon Style before LoadCpf reads fighter[slot].moon (0x4A7429).
    *reinterpret_cast<int16_t*>(body + 0x08) = static_cast<int16_t>(tagSlotMoon(slot));

    // 2. Initialize uninitialized cmdData+0x28 (TagInPat) & cmdData+0x2C (TagOutPat).
    if (BYTE* cmdData = *reinterpret_cast<BYTE**>(slotPtr + 0x33C)) {
        const auto pats = tag::tagPatternsForChar(cid);
        *reinterpret_cast<DWORD*>(cmdData + 0x28) = pats.tagIn;
        *reinterpret_cast<DWORD*>(cmdData + 0x2C) = pats.tagOut;
    }

    // 3. Bypass File2 check inside LoadCpf (0x4A7464) for 051 Archetype: Earth so slots 2/3 load p_arc.cpf!
    BYTE* file2Byte = nullptr;
    BYTE savedFile2 = 0;
    struct CharaTableHdr { DWORD indirect; BYTE* records; DWORD stride; DWORD count; };
    if (const auto* tbl = *reinterpret_cast<const CharaTableHdr* const*>(gameImage + 0x1C5144)) {
        if (cid == 51u && tbl->records && cid < tbl->count) {
            BYTE* rec = tbl->indirect ? reinterpret_cast<BYTE* const*>(tbl->records)[cid]
                                      : (tbl->records + cid * tbl->stride);
            if (rec && rec[0x54] != '0') {
                file2Byte = rec + 0x54;
                savedFile2 = *file2Byte;
                *file2Byte = '0';
            }
        }
    }

    orig(slot);
    if (file2Byte) *file2Byte = savedFile2;
}

void __cdecl tagInitMatchHook() {
    if (isTeamBattleActive()) return teamInitMatch();
    applyTagBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagInitMatchTarget)();
}

void snapTagHudSlot(uint32_t team) noexcept {
    const uint32_t activeSlot = tagTeamInfo(team)[0] & 3u;
    const BYTE* body = tagFighterBody(activeSlot);
    const int rawMax = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int capHp = rawMax > 0 ? rawMax : tag::kTagMaxHp;
    const float hpRatio  = std::clamp(static_cast<float>(*reinterpret_cast<const int32_t*>(body + 0xB8)) / capHp, 0.0f, 1.0f);
    const float redRatio = std::clamp(static_cast<float>(*reinterpret_cast<const int32_t*>(body + 0xBC)) / capHp, 0.0f, 1.0f);
    BYTE* hud = gameImage + 0x1CB3C0 + team * 0x5C;
    *reinterpret_cast<float*>(hud + 0x04) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x08) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x10) = redRatio;
    *reinterpret_cast<float*>(hud + 0x14) = redRatio;
    *reinterpret_cast<float*>(hud + 0x1C) = hpRatio;
    *reinterpret_cast<float*>(hud + 0x20) = hpRatio;
    *reinterpret_cast<DWORD*>(hud + 0x48) = tagSlotColor(activeSlot);
}

void onTagRoundInitBefore() noexcept {
    if (!isTagBattleActive()) return;
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
    applyTagBattleRules();
}

inline void tagParkOffscreen(BYTE* body) noexcept;

void onTagRoundInitAfter() noexcept {
    if (!isTagBattleActive()) return;
    const auto clearReverseBeat = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080);
    for (uint32_t s = 0; s < 4u; ++s) {
        BYTE* slotPtr = tagFighterSlot(s);
        if (!slotPtr[0]) continue;
        BYTE* body = slotPtr + 4;
        const uint32_t moon = tagSlotMoon(s);
        // Restore true per-slot Moon Style (overwritten by 0x47346A & 0x4735DA) and Guard Max.
        *reinterpret_cast<int16_t*>(body + 0x08) = static_cast<int16_t>(moon);
        *reinterpret_cast<float*>(body + 0xC0) = tagMoonGuardMax(moon);
        clearReverseBeat(body);
        // Round init assigns stage coordinates even to reserves (0x07DF6D).
        if (s != (tagTeamInfo(s & 1u)[0] & 3u) && !body[0x1B2]) tagParkOffscreen(body);
        // Normalize 051 Archetype: Earth's 100% Training All-Guard sentinel on CPU slots only.
        if (tagSlotChar(s) == 51u && activeTagSideIsCpu(s & 1u)) {
            auto& cpuGuardRate = *reinterpret_cast<int32_t*>(
                gameImage + 0x1CBA50 + static_cast<size_t>(s) * 0x2E3CC);
            if (cpuGuardRate == 100) cpuGuardRate = 40;
        }
    }
    const bool carryRound = *reinterpret_cast<const DWORD*>(gameImage + 0x1BC324) != 0u;
    if (!carryRound) {
        g_tag.session.resetMeters();
    } else {
        for (uint32_t t = 0; t < 2u; ++t) {
            const uint32_t activeSlot = tagTeamInfo(t)[0] & 3u;
            BYTE* activeBody = tagFighterBody(activeSlot);
            const int32_t savedReserve = g_tag.session.meter[t].sharedReserve;
            g_tag.session.meter[t].resetForRound(activeSlot);
            g_tag.session.meter[t].lastCircuitState = activeBody[0xE4];
            if (savedReserve > 0) {
                if (tagBodyMoon(activeBody) == 2u) {
                    g_tag.session.meter[t].sharedReserve = savedReserve;
                } else {
                    auto& circuit = *reinterpret_cast<int32_t*>(activeBody + 0xDC);
                    circuit = (std::min)(circuit + savedReserve, tag::kTeamCircuitMax);
                }
            }
        }
    }
    g_tag.resetBattleInput();
    snapTagHudSlot(0u);
    snapTagHudSlot(1u);
}

// ============================================================================
// 4. Custom P1/P2 Tag Input (Virtual 'F' Channel) & 13-Point Validation
// ============================================================================

void __stdcall processTagBattleInput(DWORD port, DWORD* ioButtons, DWORD* outReleased) noexcept {
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x3E9B94) == 2u) return; // replay playback uses recorded F

    const BYTE* body = reinterpret_cast<const BYTE*>(ioButtons) - 0x2E8;
    const uint32_t side = body[0x2F0] & 1u;
    if (body != tagFighterBody(tagTeamInfo(side)[0] & 3u)) return; // track active fighter only

    const auto& bind = (side == 0u) ? activeTagConfig().p1Bind : activeTagConfig().p2Bind;
    if (bind.kind == tag::TagBindKind::Preset22D) return;

    const uint8_t physHeld = static_cast<uint8_t>((*ioButtons >> 12) & 0x1Fu); // A,B,C,D,E
    const bool hadSuppress = g_tag.suppressMask[side] != 0u;
    g_tag.suppressMask[side] &= physHeld;

    bool tagHeld = false;
    bool chordBind = false;
    const BYTE* inputMgr = *reinterpret_cast<const BYTE* const*>(gameImage + 0x1CA9B8);
    const uint32_t p = port & 1u;

    switch (bind.kind) {
        case tag::TagBindKind::PresetBC:
            chordBind = true;
            // Require A unpressed so A+B+C (Heat / Blood Heat) is never hijacked by B+C tag.
            if ((physHeld & 0x07u) == 0x06u) { tagHeld = true; g_tag.suppressMask[side] |= 0x06u; }
            break;
        case tag::TagBindKind::PresetCD:
            chordBind = true;
            if ((physHeld & 0x0Cu) == 0x0Cu) { tagHeld = true; g_tag.suppressMask[side] |= 0x0Cu; }
            break;
        case tag::TagBindKind::PresetDE:
            chordBind = true;
            if ((physHeld & 0x18u) == 0x18u) { tagHeld = true; g_tag.suppressMask[side] |= 0x18u; }
            break;
        case tag::TagBindKind::PresetQA:
            chordBind = true;
            if ((physHeld & 0x10u) != 0u)    { tagHeld = true; g_tag.suppressMask[side] |= 0x10u; }
            break;
        case tag::TagBindKind::PresetFN1:
            tagHeld = inputMgr && (inputMgr[0x518 + p * 0x2C + 4] & 1u) != 0u;
            break;
        case tag::TagBindKind::PresetFN2:
            tagHeld = inputMgr && (inputMgr[0x518 + p * 0x2C + 5] & 1u) != 0u;
            break;
        case tag::TagBindKind::CustomKey:
            tagHeld = (gameImage[0x1BB6F0 + bind.dikCode] & 0x80u) != 0u;
            break;
        case tag::TagBindKind::CustomPad: {
            const uint32_t mask = 1u << static_cast<uint32_t>(bind.padButton);
            const BYTE* joyArr = gameImage + 0x1BB800;
            const int joySlot = *reinterpret_cast<const int32_t*>(gameImage + 0x3D5490 + p * 0x164);
            if (joySlot >= 1 && joySlot <= 16) {
                tagHeld = (*reinterpret_cast<const uint32_t*>(joyArr + (joySlot - 1) * 0x38 + 0x24) & mask) != 0u;
            } else if (activeTagConfig().matchup != tag::Matchup::P1VsP2) {
                for (int j = 0; j < 16; ++j) {
                    if (*reinterpret_cast<const uint32_t*>(joyArr + j * 0x38 + 0x24) & mask) {
                        tagHeld = true;
                        break;
                    }
                }
            }
            break;
        }
        default:
            break;
    }

    if (chordBind || hadSuppress) {
        const uint8_t effHeld = physHeld & static_cast<uint8_t>(~g_tag.suppressMask[side]);
        const uint8_t effPressed = effHeld & static_cast<uint8_t>(~g_tag.prevUnsuppressedHeld[side]);
        const uint8_t effReleased = g_tag.prevUnsuppressedHeld[side] & static_cast<uint8_t>(~effHeld);
        g_tag.prevUnsuppressedHeld[side] = effHeld;

        *ioButtons = (*ioButtons & ~0x0003F03Fu)
                   | (static_cast<DWORD>(effHeld) << 12)
                   | static_cast<DWORD>(effPressed);
        *outReleased = (*outReleased & ~0x3Fu) | static_cast<DWORD>(effReleased);
    } else {
        // Non-chord binds leave A..E completely untouched; only clear virtual 'F' before re-injecting.
        g_tag.prevUnsuppressedHeld[side] = physHeld;
        *ioButtons &= ~0x00020020u;
        *outReleased &= ~0x00000020u;
    }

    // Inject virtual 6th button channel 'F' (0x20000 held / 0x20 pressed / 0x20 released).
    if (tagHeld) {
        *ioButtons |= 0x00020000u | (g_tag.prevVirtualF[side] ? 0u : 0x00000020u);
    } else if (g_tag.prevVirtualF[side]) {
        *outReleased |= 0x00000020u;
    }
    g_tag.prevVirtualF[side] = tagHeld ? 1u : 0u;
}

__declspec(naked) void tagBattleInputHook() {
    // 0x4C2F10: ecx=port, edx=&dir, stack=[ioButtons, outReleased, facing, flipDir], caller cleans 0x10.
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        je tag_input_path
        jmp teamHumanInput
    tag_input_path:
        push ecx                       ; save port (+4)
        push dword ptr [esp + 20]      ; flipDir
        push dword ptr [esp + 20]      ; facing
        push dword ptr [esp + 20]      ; outReleased
        push dword ptr [esp + 20]      ; ioButtons
        mov eax, gameImage
        add eax, kTagBattleInputTarget
        call eax
        add esp, 16
        pop ecx                        ; restore port
        cmp dword ptr [g_tagBattleFlag], 0
        je done_input
        push eax
        push dword ptr [esp + 12]      ; outReleased
        push dword ptr [esp + 12]      ; ioButtons
        push ecx                       ; port
        call processTagBattleInput
        pop eax
    done_input:
        ret
    }
}

// Reject stale links before dereferencing host pointers during slot load/teardown.
inline bool tagFighterReady(const BYTE* body) noexcept {
    const BYTE* slotPtr = *reinterpret_cast<BYTE* const*>(body + 0x324);
    return slotPtr == body - 4 && slotPtr[0] && *reinterpret_cast<void* const*>(body + 0x31C) &&
           *reinterpret_cast<void* const*>(slotPtr + 0x33C);
}

inline bool tagPairReady(const BYTE* body, const BYTE* partner) noexcept {
    return body && body == tagFighterBody(body[0]) && partner == tagFighterBody(body[0] ^ 2u) &&
           *reinterpret_cast<BYTE* const*>(body + 0x328) == partner &&
           *reinterpret_cast<BYTE* const*>(partner + 0x328) == body &&
           tagFighterReady(body) && tagFighterReady(partner);
}

inline bool tagInThrow(const BYTE* body) noexcept {
    // +2CC alone can survive a normal release (0x0B3A40).
    return body[0x172] != 0u || *reinterpret_cast<void* const*>(body + 0x2C0) != nullptr;
}

inline bool tagThrowBlocksSwap(uint32_t side, const BYTE* active, const BYTE* partner) noexcept {
    return tagInThrow(active) || tagInThrow(partner) || tagInThrow(tagFighterBody(tagTeamInfo(side ^ 1u)[0]));
}

inline bool tagSwapPending(DWORD state) noexcept {
    return state == 0xC8u || state == 0xFEu || state == 0xFFu || state == 0x100u;
}

bool canFighterExecuteTagNow(BYTE* body, BYTE** outFrameInfo = nullptr) noexcept {
    if (!body) return false;
    // 1. Active fight phase only (blocks Pre-Round Intro / Battle Init 6-frame pre-run / Round End)
    if (gameImage[0x1CA79A] != 0u) return false;
    // 2. No Superflash / Arc Drive freeze
    if (gameImage[0x1C513F] != 0u || *reinterpret_cast<const DWORD*>(gameImage + 0x1C9C60) != 0u) return false;
    if (*reinterpret_cast<const uint16_t*>(body + 0x194) == 0x2711u) return false;
    // 3. No KO Slow-Mo / Self Dead (0x5C5140 == 0xFF is Final Draw extra round -> allowed!)
    const DWORD koFlag = *reinterpret_cast<const DWORD*>(gameImage + 0x1C5140);
    if ((koFlag != 0u && koFlag != 0xFFu) || body[0x1B2] != 0u) return false;
    // 4. Partner exists, loaded, and alive
    const uint32_t teamIdx = body[0x2F0] & 1u;
    const DWORD* team = tagTeamInfo(teamIdx);
    if (team[3] == 0u || team[1] != 0u) return false; // requires partner & Tag Ready
    BYTE* partner = *reinterpret_cast<BYTE**>(body + 0x328);
    if (!tagPairReady(body, partner) || partner[0x1B2] != 0u) return false;
    // 5. Grounded (Standing == 0 or Crouching == 2)
    BYTE* anim = *reinterpret_cast<BYTE**>(body + 0x31C);
    BYTE* frameInfo = anim ? *reinterpret_cast<BYTE**>(anim + 0x38) : nullptr;
    if (!frameInfo || (frameInfo[0x0C] != 0u && frameInfo[0x0C] != 2u)) return false;
    // 6. No Hitstun / Untechable / Blockstun / Shield / Guard Crush
    if (body[0x177] != 0u || body[0x1AC] != 0u) return false;
    if (body[0x16C] != 0u || body[0x17F] != 0u || *reinterpret_cast<const int32_t*>(body + 0x168) > 0 ||
        body[0x19E] != 0u || body[0x313] != 0u) return false;
    if (*reinterpret_cast<const int32_t*>(body + 0xC8) == 2) return false;
    // 7. No Throw Attacker / Victim / Hitstop (+16E) / Hit-reaction (+1A8) / Full Moon Charge
    if (tagThrowBlocksSwap(teamIdx, body, partner)) return false;
    if (body[0x16E] != 0u) return false;
    if (*reinterpret_cast<const int32_t*>(body + 0x1A8) != 0) return false;
    if (*reinterpret_cast<const DWORD*>(body + 0x0C) == 0x109u) return false;
    // 8. Strictly neutral or normal/special cancelable (0x0BA9F0: ECX=body, DL=mode, plain ret -> __fastcall!)
    const auto canCancel = reinterpret_cast<int(__fastcall*)(BYTE*, int)>(gameImage + 0x0BA9F0);
    if (canCancel(body, 0) != 1 && canCancel(body, 1) != 1) return false;
    if (outFrameInfo) *outFrameInfo = frameInfo;
    return true;
}

inline int tryCommitTagSwitch(BYTE* body) noexcept {
    const int ok = reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagTrySwitchTarget)(body);
    if (ok) {
        tagTeamInfo(body[0x2F0] & 1u)[2] = 0u;
        BYTE* slotPtr = *reinterpret_cast<BYTE**>(body + 0x324);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0C3FB0)(slotPtr + 0x3E8);
    }
    return ok;
}

int __fastcall tagDetectHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagDetectTarget)(body);
    }

    if (!body) return 0;
    // Consume stock command dispatch while tag-out is pending so AI/player attacks (0x7530) never overwrite TagOut (0x270F)!
    const uint32_t side = body[0x2F0] & 1u;
    const DWORD curState = tagTeamInfo(side)[1];
    if (tagSwapPending(curState)) return 1;
    // CPU slots tag via tagAiTrySwitchHook; skip player command parsing/canCancel for CPU.
    if (body[3] != 0u) return 0;

    // Validate eligibility once BEFORE matching commands (also blocks Battle Init pre-run!).
    BYTE* frameInfo = nullptr;
    if (!canFighterExecuteTagNow(body, &frameInfo)) return 0;

    const auto& bind = (side == 0u) ? activeTagConfig().p1Bind : activeTagConfig().p2Bind;
    BYTE* slotPtr = *reinterpret_cast<BYTE**>(body + 0x324);

    // Stock 0x0C30C0..0x0C30F1 writes digits as 0..9, preserves ASCII buttons and
    // appends FF. The matcher takes cmdBuf+4, i.e. just these token sequences.
    static constexpr BYTE kVirtualF[] = {'F', 0xFF};
    static constexpr BYTE k22D[] = {0, 2, 0, 2, 'D', 0xFF};
    static constexpr BYTE k222D[] = {0, 2, 0, 2, 0, 2, 'D', 0xFF};
    const auto prepCmdBuf = reinterpret_cast<int(__fastcall*)(BYTE*)>(gameImage + 0x0C45C0);
    const auto matchCmd = reinterpret_cast<int(__fastcall*)(BYTE*, const BYTE*)>(gameImage + 0x0C4480);
    prepCmdBuf(slotPtr);

    bool triggered = false;
    if (bind.kind == tag::TagBindKind::Preset22D) {
        const BYTE cState = body[0xE4];
        const int32_t meter = *reinterpret_cast<const int32_t*>(body + 0xDC);
        if (frameInfo[0x11] == 1u && ((cState == 0u && meter >= 10000) || cState == 2u)) {
            if (matchCmd(slotPtr, k222D)) return 0;
        }
        triggered = matchCmd(slotPtr, k22D) != 0;
    } else {
        triggered = matchCmd(slotPtr, kVirtualF) != 0;
    }
    if (!triggered) return 0;
    return tryCommitTagSwitch(body);
}

DWORD __fastcall tagAiTagTypeHook(DWORD charId) {
    if (isTagBattleActive()) return 1u;
    return reinterpret_cast<DWORD(__fastcall*)(DWORD)>(gameImage + kTagAiTagTypeTarget)(charId);
}

int __fastcall tagAiTrySwitchHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagTrySwitchTarget)(body);
    }
    if (!canFighterExecuteTagNow(body)) return 0;
    const BYTE* partner = *reinterpret_cast<const BYTE* const*>(body + 0x328);
    const int32_t maxHp  = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int32_t selfHp = *reinterpret_cast<const int32_t*>(body + 0xB8);
    const int32_t redHp  = *reinterpret_cast<const int32_t*>(body + 0xBC);
    const int32_t partHp = *reinterpret_cast<const int32_t*>(partner + 0xB8);
    if (!tag::shouldCpuTagOut(selfHp, redHp, partHp, maxHp)) return 0;
    return tryCommitTagSwitch(body);
}

// ============================================================================
// 5. Tag Swap (four-Moon Math), Corner Clamp, Offscreen Park, Bench Regen & KO
// ============================================================================

struct TagPushSpan { int left, right; };

// 0C6D26 takes the first box and 0701A0 mirrors it, doubles group 0,
// then converts the coordinates to signed stage units. A pose without a
// pushbox (notably PAT 991) must never be sized from its rendered sprite.
inline TagPushSpan tagPushSpan(const BYTE* body) noexcept {
    const auto* pose = i18n::readUnaligned<const BYTE*>(body + 0x31C);
    if (!pose || !pose[0x42]) return {};
    const auto* boxes = i18n::readUnaligned<const BYTE*>(pose + 0x4C);
    const auto* box = boxes ? i18n::readUnaligned<const BYTE*>(boxes) : nullptr;
    if (!box) return {};
    const int scale = (i18n::readUnaligned<WORD>(pose) == 0 ? 256 : 128) * (body[0x310] ? -1 : 1);
    const int a = i18n::readUnaligned<int16_t>(box) * scale;
    const int b = i18n::readUnaligned<int16_t>(box + 4) * scale;
    return {(std::min)(a, b), (std::max)(a, b)};
}

inline int tagGiantEntryX(int x, int lo, int hi, const BYTE* body, const BYTE* other) noexcept {
    const auto span = tagPushSpan(body);
    const int left = lo - (std::min)(span.left, 0);
    const int right = hi - (std::max)(span.right, 0);
    if (left < right) { lo = left; hi = right; }
    x = std::clamp(x, lo, hi);
    if (!other || other[0x174] || other[0x1B2] || tagInThrow(other)) return x;
    const auto enemy = tagPushSpan(other);
    const int ox = std::clamp(i18n::readUnaligned<int>(other + 0x104), -0x10000, 0x10000);
    // Even a frame with no pushbox needs distinct origins for auto-facing.
    const int before = ox + (std::min)(-0x100, enemy.left - span.right);
    const int after = ox + (std::max)(0x100, enemy.right - span.left);
    if (x <= before || x >= after) return x;
    // Prefer the native entrance side. At a crowded wall use the opposite
    // edge only when the current side has no room to separate the fighters.
    if (!body[0x310] && before >= lo) return (std::min)(before, hi);
    if (after <= hi) return (std::max)(after, lo);
    if (before >= lo) return (std::min)(before, hi);
    return before - lo >= hi - after ? lo : hi;
}

inline void tagClampEntry(BYTE* body) noexcept {
    if (tagInThrow(body)) return;
    const auto edge = reinterpret_cast<int32_t(__fastcall*)(int)>(gameImage + 0x0A2770);
    int lo = (std::max)(-0x10000, edge(0));
    int hi = (std::min)( 0x10000, edge(1));
    if (lo > hi) { lo = -0x10000; hi = 0x10000; }
    auto& x = *reinterpret_cast<int32_t*>(body + 0x104);
    const auto enemy = tagTeamInfo(body[0x2F0] ^ 1u)[0] & 3u;
    const auto* other = tagFighterSlot(enemy)[0] ? tagFighterBody(enemy) : nullptr;
    x = tag::isGiantBossChar(body[1]) || (other && tag::isGiantBossChar(other[1]))
        ? tagGiantEntryX(x, lo, hi, body, other) : std::clamp(x, lo, hi);
    *reinterpret_cast<int32_t*>(body + 0x110) = x;
    *reinterpret_cast<int32_t*>(body + 0x114) = i18n::readUnaligned<int32_t>(body + 0x108);
}

inline void tagParkOffscreen(BYTE* body) noexcept {
    if (body[0x1B2] || tagInThrow(body)) return;
    // Keep LIVING benched partners well outside the visible stage (native -0x10000 is visible at left corner!).
    body[0x16E] = 0u;
    body[0x174] = 1u;
    body[0x176] = 0u; // Clash checks at 0x0C737E/0x0C7486 ignore +174.
    *reinterpret_cast<uint16_t*>(body + 0x181) = 0x0202u;
    *reinterpret_cast<int32_t*>(body + 0x104) = -0x20000;
    *reinterpret_cast<int32_t*>(body + 0x110) = -0x20000;
    *reinterpret_cast<int32_t*>(body + 0x108) = 0;
    *reinterpret_cast<int32_t*>(body + 0x114) = 0;
    // Clear retreat motion only while parked, before 0x0BD442 starts the entry PAT.
    std::memset(body + 0x118, 0, 0x0E); // speeds, acceleration and limit (0x0B982E/0x0B9AA9)
    std::memset(body + 0x128, 0, 0x16); // queued impulses and inertia (0x0B9544..0x0B96BF)
    *reinterpret_cast<uint16_t*>(body + 0x140) = 0; // PAT-change impulse (0x0B9380)
    *reinterpret_cast<uint16_t*>(body + 0x142) = 0; // X/Y modulation (0x0B9848/0x0B9950)
    *reinterpret_cast<uint16_t*>(body + 0x14A) = 0;
    if (*reinterpret_cast<const int32_t*>(body + 0x0C) != 0 &&
        *reinterpret_cast<const int16_t*>(body + 0x30A) < 1000) {
        *reinterpret_cast<DWORD*>(body + 0x308) = 0x03E80000u;
        body[0x1F5] = 0u;
    }
}

inline bool tagShouldCancelPendingSwap(uint32_t side, const BYTE* active, const BYTE* partner,
                                       const tag::TeamMeterBank& bank, bool sdOn) noexcept {
    return !tagPairReady(active, partner) || partner[0x1B2] != 0u ||
           tagThrowBlocksSwap(side, active, partner) ||
           (active[0x1B2] != 0u && (sdOn || !bank.forcedKoTagArmed));
}

inline void tagCancelPendingSwap(DWORD* team, BYTE* partner, tag::TeamMeterBank& bank) noexcept {
    team[1] = 0u;
    team[2] = 0u;
    bank.pendingSwapTicks = 0;
    bank.c8WatchTicks = 0;
    tagParkOffscreen(partner);
}

inline void tagKeepFallenBodyOnStage(BYTE* body) noexcept {
    if (tagInThrow(body)) return;
    // Leave Y, velocity and landing PAT to 0x0B9790/0x0B8D30 even after a timeout swap.
    body[0x174] = 1u;
    body[0x176] = 0u;
    *reinterpret_cast<uint16_t*>(body + 0x181) = 0x0202u;
    auto& x = *reinterpret_cast<int32_t*>(body + 0x104);
    x = std::clamp(x, -0x10000, 0x10000);
    *reinterpret_cast<int32_t*>(body + 0x110) = x;
}

inline void observeTagHeat(tag::TeamMeterBank& bank, uint32_t moon, BYTE state) noexcept {
    if (state != 1u && state != 3u) {
        bank.heatInstantHealUsed = false;
    } else if (moon == 1u && state != bank.lastCircuitState) {
        bank.heatInstantHealUsed = true;
    }
    bank.lastCircuitState = state;
}

void cleanupCasterSummons(const BYTE* caster, const BYTE* second = nullptr) noexcept {
    const auto markDead = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0AA1F0);
    BYTE* base = gameImage + 0x2E28F0; // g_Effects[1000], stride 0x33C
    for (int i = 0; i < 1000; ++i) {
        BYTE* effSlot = base + i * 0x33C;
        if (!effSlot[0]) continue;
        BYTE* eff = effSlot + 4;
        const BYTE* owner = *reinterpret_cast<BYTE* const*>(eff + 0x2C8);
        if (!owner || (owner != caster && owner != second)) continue;
        if (owner[0x1B2] && owner[1] == 27u) {
            const auto pat = i18n::readUnaligned<DWORD>(eff + 0x0C);
            if (pat == 109u || pat == 110u) continue; // finite G666 KO effects
        }
        if (owner[0x1B2] || (eff[0x22] & 0x04u) != 0u) markDead(eff);
    }
}

void __cdecl tagSwapHook() {
    if (g_teamCircuit) return teamClearLinks();
    if (!isTagBattleActive()) {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagSwapTarget)();
        return;
    }

    const bool sdOn = (*reinterpret_cast<const DWORD*>(gameImage + 0x1C9C78) & 1u) != 0u;
    uint32_t prevActive[2]{};
    bool pending[2]{};
    bool override194[2]{};
    uint16_t saved194[2]{};
    tag::CircuitSnapshot prevSnap[2]{};
    uint32_t prevMoon[2]{};

    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* team = tagTeamInfo(t);
        auto& bank = g_tag.session.meter[t];
        prevActive[t] = team[0] & 3u;
        const uint32_t partnerSlot = prevActive[t] ^ 2u;
        BYTE* oldBody = tagFighterBody(prevActive[t]);
        BYTE* partBody = tagFighterBody(partnerSlot);

        // A grab or KO can land after command dispatch. Cancel before the C8 watchdog
        // or native FF/100 commit (0x0BD600), including a live request predating KO.
        if (tagSwapPending(team[1]) && tagShouldCancelPendingSwap(t, oldBody, partBody, bank, sdOn)) {
            tagCancelPendingSwap(team, partBody, bank);
        }

        // Team-level watchdogs (advance even if 0x0C5C3C skips inactive updates).
        if (team[1] == 0xC8u) {
            if (++bank.c8WatchTicks >= 30) {
                bank.c8WatchTicks = 0;
                if (!oldBody[0x1B2]) {
                    tagCancelPendingSwap(team, partBody, bank);
                } else if (!partBody[0x1B2] && tagPairReady(oldBody, partBody)) {
                    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagInactiveTarget)(partBody);
                    if (team[1] == 0xFFu) tagClampEntry(partBody);
                }
            }
        } else {
            bank.c8WatchTicks = 0;
        }

        if (team[1] == 0x64u) {
            if (!tagInThrow(partBody) && ++bank.retreatWatchTicks >= tag::kRetreatFailsafeFrames) {
                team[1] = 0x65u;
                team[2] = 0u;
                bank.retreatWatchTicks = 0;
                if (!partBody[0x1B2]) tagParkOffscreen(partBody);
            }
        } else {
            bank.retreatWatchTicks = 0;
        }

        // Bounded FE/FF resolution (eliminates permanent vector-99 -1 death-swap & live-swap deadlocks!).
        if (team[1] == 0xFEu) team[1] = 0xFFu;
        if (team[1] == 0xFFu) {
            ++bank.pendingSwapTicks;
            auto& w194 = *reinterpret_cast<uint16_t*>(oldBody + 0x194);
            const int32_t a1A8 = *reinterpret_cast<const int32_t*>(oldBody + 0x1A8);
            const bool nativeBlocked = (w194 == 0u && a1A8 != 0);

            if (!sdOn && oldBody[0x1B2] != 0u && team[3] != 0u &&
                tagFighterSlot(partnerSlot)[0] && partBody[0x1B2] == 0u) {
                // Death swap: vector 99 sets +1A8=-1 and +194=0 permanently -> bypass native block cleanly!
                if (nativeBlocked) {
                    saved194[t] = w194;
                    w194 = 1u;
                    override194[t] = true;
                }
            } else if (oldBody[0x1B2] == 0u) {
                const bool interrupted = oldBody[0x177] != 0u || oldBody[0x1AC] != 0u;
                if (interrupted || bank.pendingSwapTicks >= 20) {
                    // Active got hit/grabbed before handoff (or stuck): abort uncommitted swap & re-park partner.
                    tagCancelPendingSwap(team, partBody, bank);
                } else if (nativeBlocked && bank.pendingSwapTicks >= 4) {
                    saved194[t] = w194;
                    w194 = 1u;
                    override194[t] = true;
                }
            }
        } else if (team[1] != 0x100u) {
            bank.pendingSwapTicks = 0;
        }

        pending[t] = (team[1] == 0xFFu || team[1] == 0x100u);
        if (!pending[t]) continue;
        prevMoon[t] = tagBodyMoon(oldBody);
        prevSnap[t] = {
            *reinterpret_cast<const int32_t*>(oldBody + 0xDC),
            *reinterpret_cast<const int32_t*>(oldBody + 0xE0),
            oldBody[0xE4],
            *reinterpret_cast<const int16_t*>(oldBody + 0xEA)
        };
    }

    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagSwapTarget)();

    const auto clearReverseBeat = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080);
    const BYTE* outgoing[2]{};
    const auto clearCmd = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0C3FB0);
    for (uint32_t t = 0; t < 2u; ++t) {
        if (override194[t]) {
            *reinterpret_cast<uint16_t*>(tagFighterBody(prevActive[t]) + 0x194) = saved194[t];
        }
        if (!pending[t]) continue;
        const uint32_t newActive = tagTeamInfo(t)[0] & 3u;
        if (newActive == prevActive[t]) continue;

        BYTE* oldSlot = tagFighterSlot(prevActive[t]);
        BYTE* oldBody = oldSlot + 4;
        BYTE* newSlot = tagFighterSlot(newActive);
        BYTE* newBody = newSlot + 4;
        const uint32_t newMoon = tagBodyMoon(newBody);

        // 0. Guarantee incoming fighter stays strictly inside both stage walls & camera bounds.
        tagClampEntry(newBody);

        // 1. Apply AACC four-Moon shared-reserve & state conversion math!
        auto& bank = g_tag.session.meter[t];
        observeTagHeat(bank, prevMoon[t], prevSnap[t].circuitState);
        const auto nextSnap = tag::computeMoonTagTransfer(prevMoon[t], newMoon, prevSnap[t], bank);
        *reinterpret_cast<int32_t*>(newBody + 0xDC) = nextSnap.circuit;
        *reinterpret_cast<int32_t*>(newBody + 0xE0) = nextSnap.heatTimer;
        newBody[0xE4] = nextSnap.circuitState;
        *reinterpret_cast<int16_t*>(newBody + 0xEA) = nextSnap.heatMax;
        bank.lastCircuitState = nextSnap.circuitState;

        // 2. Transfer Circuit Break (+FC..100), 10% gain penalty (+D8), and circuit hold timers (+E8/+EC/+EE).
        memcpy(newBody + 0xFC, oldBody + 0xFC, 6);
        *reinterpret_cast<uint16_t*>(newBody + 0xD8) = *reinterpret_cast<const uint16_t*>(oldBody + 0xD8);
        *reinterpret_cast<uint16_t*>(newBody + 0xE8) = *reinterpret_cast<const uint16_t*>(oldBody + 0xE8);
        *reinterpret_cast<uint16_t*>(newBody + 0xEC) = *reinterpret_cast<const uint16_t*>(oldBody + 0xEC);
        *reinterpret_cast<uint16_t*>(newBody + 0xEE) = *reinterpret_cast<const uint16_t*>(oldBody + 0xEE);
        std::memset(oldBody + 0xFC, 0, 6);
        *reinterpret_cast<uint16_t*>(oldBody + 0xD8) = 0u;

        // 3. Clear F-Moon offscreen charge, ExGuard state, full Reverse Beat mask (0x0B8080), & command buffers.
        *reinterpret_cast<int32_t*>(oldBody + 0xA0) = 0;
        std::memset(oldSlot + 0x348, 0, 12);
        std::memset(newSlot + 0x348, 0, 12);
        clearReverseBeat(newBody);
        clearCmd(oldSlot + 0x3E8);
        clearCmd(newSlot + 0x3E8);

        // 4. Clean owner-follow summons (or all summons if outgoing is dead).
        //    Keep defeated fighters lying where they fell (untouchable, behind living fighters, stage-clamped)!
        outgoing[t] = oldBody;
        if (oldBody[0x1B2] != 0u) tagKeepFallenBodyOnStage(oldBody);

        // 5. Reset cooldown timer, confirm swap, and snap HUD bars to incoming fighter.
        tagTeamInfo(t)[2] = 0u;
        bank.lastActiveSlot = newActive;
        bank.forcedKoTagArmed = false;
        bank.forcedKoTagTimer = 0;
        bank.koSettledTicks = 0;
        bank.pendingSwapTicks = 0;
        bank.c8WatchTicks = 0;
        bank.retreatWatchTicks = 0;
        snapTagHudSlot(t);
    }
    // Simultaneous swaps share one scan of the 1,000 effect slots.
    if (outgoing[0] || outgoing[1]) cleanupCasterSummons(outgoing[0], outgoing[1]);
}

int __fastcall tagRetreatWallHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagRetreatWallTarget)(body);
    }
    if (tag::isGiantBossChar(body[1])) {
        if (tagInThrow(body)) return 0;
        const auto edge = reinterpret_cast<int32_t(__fastcall*)(int)>(gameImage + 0x0A2770);
        const auto span = tagPushSpan(body);
        const int64_t x = i18n::readUnaligned<int>(body + 0x104);
        // 0A2770 insets the camera by 0x800. Test the trailing edge in
        // the retreat direction until native parking or the 65-tick limit.
        const bool clear = body[0x310] ? x + span.left >= int64_t(edge(1)) + 0x800
                                       : x + span.right <= int64_t(edge(0)) - 0x800;
        return clear || x <= -0x10000 || x >= 0x10000 ? 0x100 : 0;
    }
    const int64_t cam = *reinterpret_cast<const int32_t*>(gameImage + 0x1BC35C);
    const int64_t x   = *reinterpret_cast<const int32_t*>(body + 0x104);
    return (x <= -0x10000 || x >= 0x10000 || x - cam > 0x9000 || cam - x > 0x9000) ? 0x100 : 0;
}

void __fastcall tagInactiveHook(BYTE* body, void*) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagInactiveTarget);
    if (!isTagBattleActive()) {
        orig(body);
        return;
    }
    if (!body || !tagPairReady(body, tagFighterBody(body[0] ^ 2u))) return;
    const uint32_t side = body[0x2F0] & 1u;
    DWORD* team = tagTeamInfo(side);
    const DWORD before = team[1];
    if (tagInThrow(body)) return; // Native park and entry both overwrite X.
    if (before == 0x64u) {
        const auto* pose = i18n::readUnaligned<const BYTE*>(body + 0x31C);
        // 0BD38A dereferences the movement record. The team watchdog
        // continues independently when a transitional pose lacks one.
        if (!i18n::readUnaligned<const BYTE*>(pose + 0x38)) return;
    }
    if (before == 0xC8u) {
        BYTE* active = tagFighterBody(team[0]);
        auto& bank = g_tag.session.meter[side];
        const bool sdOn = (*reinterpret_cast<const DWORD*>(gameImage + 0x1C9C78) & 1u) != 0u;
        if (tagShouldCancelPendingSwap(side, active, body, bank, sdOn)) {
            tagCancelPendingSwap(team, body, bank);
            return;
        }
    }
    // State 0 parks at -0x10000 and queues PAT 0 (0x0BD349/36B). Use the
    // KO-aware 0x65 branch for this tick, preserving native meter sync and timer.
    const bool parkedKo = before == 0u && body[0x1B2] && (team[0] & 3u) != (body[0] & 3u);
    if (parkedKo) team[1] = 0x65u;
    orig(body);
    if (parkedKo) team[1] = before;
    if ((team[0] & 3u) == (body[0] & 3u)) return;

    if (before == 0xC8u && team[1] == 0xFFu) tagClampEntry(body);
    if (team[1] == 0x64u && team[2] >= static_cast<DWORD>(tag::kRetreatFailsafeFrames)) {
        team[1] = 0x65u;
        team[2] = 0u;
    }
    if (team[1] == 0u || team[1] == 0x65u) {
        if (!body[0x1B2]) {
            tagParkOffscreen(body);
        } else {
            tagKeepFallenBodyOnStage(body);
        }
    }
}

// Called from updateVnCircuit (0x0B8F00 -> 0x0B7590): returns true if TAG handled a benched fighter.
bool handleTagCircuitUpdate(BYTE* body) noexcept {
    if (!isTagFighterBody(body)) return false; // ignore non-TAG and effect objects!
    const uint32_t slot = body[0] & 3u;
    const uint32_t teamIdx = body[0x2F0] & 1u;
    const uint32_t activeSlot = tagTeamInfo(teamIdx)[0] & 3u;

    if (slot == activeSlot) {
        const uint32_t moon = tagBodyMoon(body);
        observeTagHeat(g_tag.session.meter[teamIdx], moon, body[0xE4]);
        return false;
    }

    // Benched fighter: suppress stock 0x4B7590 active Heat regen & tick +1 HP/frame RedHP recovery.
    const BYTE* activeBody = tagFighterBody(activeSlot);
    const bool paused = body[0x1B2] != 0u
                     || gameImage[0x1CA79A] != 0u
                     || gameImage[0x1C513F] != 0u
                     || body[0x16E] || activeBody[0x16E]
                     || i18n::readUnaligned<DWORD>(gameImage + 0x1C9C60)
                     || *reinterpret_cast<const int32_t*>(activeBody + 0x1A8) != 0;
    if (!paused) {
        int32_t& hp = *reinterpret_cast<int32_t*>(body + 0xB8);
        if (hp > 0 && hp < *reinterpret_cast<const int32_t*>(body + 0xBC)) hp += 1;
    }
    return true;
}

int __fastcall tagHeatHealImpl(BYTE* body, DWORD state) {
    if (isTagFighterBody(body) && g_tag.session.meter[body[0x2F0] & 1u].heatInstantHealUsed) {
        return 0; // F-Moon already claimed instant RedHP heal for this Heat/BH activation
    }
    return reinterpret_cast<int(__fastcall*)(BYTE*, DWORD)>(gameImage + kTagHeatHealTarget)(body, state);
}

// Host callers (0x0B76D4/E8, 0x0B77E2/F6) expect ECX preserved across 0x0B7530!
__declspec(naked) void tagHeatHealHook() {
    __asm {
        push ecx
        call tagHeatHealImpl
        pop ecx
        ret
    }
}

void __fastcall tagFullMoonChargeHook(BYTE* body, void*) {
    if (isTagFighterBody(body)) {
        const uint32_t slot = body[0] & 3u;
        if (slot != (tagTeamInfo(body[0x2F0] & 1u)[0] & 3u)) {
            *reinterpret_cast<int32_t*>(body + 0xA0) = 0;
            return; // block F-Moon offscreen charge exploit
        }
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagFullMoonChargeTarget)(body);
}

int __fastcall tagPrincessKoHook(BYTE* body, void*) {
    if (isTagBattleActive()) return 0;
    return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagPrincessKoTarget)(body);
}

// G666 stays on PAT 33. Its fourth frame spawns effect 109, which emits
// the ten PAT 110 bursts. Waiting for a body PAT 110 would always time out.
// Keep the entire first pass of PAT 33 before counting the settled beat.
constexpr unsigned kG666KoTicks = 22 + 2 + 2 + 60 + 60;
static_assert(kG666KoTicks + tag::kForcedKoSettleBeat < tag::kForcedKoMaxWaitFrames);
inline bool soloKoSettled(const BYTE* body, unsigned elapsed, const BYTE* info) noexcept {
    if (!body[0x1B2]) return false;
    if (body[1] == 27u) return elapsed >= kG666KoTicks;
    return (body[0x1B1] & 0x10u) || (info && info[0x11]);
}

int __cdecl tagCheckRoundEndHook() {
    const int res = reinterpret_cast<int(__cdecl*)()>(gameImage + kTagCheckRoundEndTarget)();
    if (g_teamCircuit) teamAfterRoundCheck(res);
    if (!isTagBattleActive() || res != 0) return res;
    if ((*reinterpret_cast<const DWORD*>(gameImage + 0x1C9C78) & 1u) != 0u) return res; // SD ON

    auto link = [](BYTE* b, unsigned off) noexcept -> BYTE*& {
        return *reinterpret_cast<BYTE**>(b + off);
    };
    auto clearHold = [&](BYTE* attacker, BYTE* victim) noexcept {
        if (attacker && link(attacker, 0x2C0) == victim) {
            link(attacker, 0x2C0) = nullptr;
            attacker[0x2C4] = 0u;
        }
    };
    auto releaseStrandedVictim = [&](BYTE* victim) noexcept {
        if (BYTE* attacker = link(victim, 0x2CC)) {
            clearHold(attacker, victim);
            clearHold(link(attacker, 0x2C8), victim);
        }
        // While held, rendering adds +154/+158 (0x071296). Fold them into the
        // world position like 0x0C58A1 before removing the hold, even at a wall.
        auto pos = [&](unsigned off) noexcept -> int32_t& { return *reinterpret_cast<int32_t*>(victim + off); };
        pos(0x104) = std::clamp(pos(0x104) + pos(0x154), -0x10000, 0x10000);
        pos(0x108) = (std::min)(pos(0x108) + pos(0x158), 0);
        pos(0x154) = pos(0x158) = 0;
        pos(0x110) = pos(0x104);
        pos(0x114) = pos(0x108);
        std::memset(victim + 0x2F4, 0, 12); // Throw transform reset at 0x0B3AAC..0x0B3AC0.
        victim[0x172] = 0u;
        link(victim, 0x2CC) = nullptr;
    };

    const BYTE* koCasters[2]{};
    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* team = tagTeamInfo(t);
        const uint32_t activeSlot = team[0] & 3u;
        const uint32_t partnerSlot = activeSlot ^ 2u;
        if (!tagFighterSlot(partnerSlot)[0]) continue;
        BYTE* activeBody = tagFighterBody(activeSlot);
        if (activeBody[0x1B2] == 0u || tagFighterBody(partnerSlot)[0x1B2] != 0u) continue;

        auto& bank = g_tag.session.meter[t];
        if (!bank.forcedKoTagArmed) {
            // A pre-KO request must not inherit the death-swap bypass at 0x0BD5C4.
            if (tagSwapPending(team[1])) tagCancelPendingSwap(team, tagFighterBody(partnerSlot), bank);
            bank.forcedKoTagArmed = true;
            bank.forcedKoTagTimer = 0;
            bank.koSettledTicks = 0;
            // A dead thrower cannot finish its script. A live one still owns
            // movement (0x0B9B69), wall correction (0x0A1D2D) and release.
            if (BYTE* victim = link(activeBody, 0x2C0)) {
                BYTE* attacker = link(victim, 0x2CC);
                if (victim[0x172] && (!attacker || attacker == activeBody || link(attacker, 0x2C8) == activeBody)) {
                    releaseStrandedVictim(victim);
                }
                clearHold(activeBody, victim);
            }
            koCasters[t] = activeBody;
        }

        // Wait until the defeated fighter completely lands & settles on the floor (stock 0x0CC430 semantics!)
        // before spawning the living partner — NEVER teleport the fallen body while still visible!
        if (*reinterpret_cast<const DWORD*>(gameImage + 0x1C9C60) != 0u) continue;
        if (team[1] == 0u || team[1] == 0x65u) {
            ++bank.forcedKoTagTimer;
            const bool timedOut = bank.forcedKoTagTimer >= tag::kForcedKoMaxWaitFrames;
            BYTE* opponent = tagFighterBody(tagTeamInfo(t ^ 1u)[0]);
            if (activeBody[0x172] || link(opponent, 0x2C0) == activeBody) {
                bank.koSettledTicks = 0;
                const BYTE* attacker = activeBody[0x172] ? link(activeBody, 0x2CC) : opponent;
                const bool holdTimedOut = bank.forcedKoTagTimer >= tag::kForcedKoMaxWaitFrames * 2;
                if (!holdTimedOut && (!attacker || !attacker[0x1B2])) continue;
                if (activeBody[0x172]) releaseStrandedVictim(activeBody);
                // A missing +2CC on timeout must not leave the other side blocking every retry.
                clearHold(opponent, activeBody);
            }
            const BYTE* anim = *reinterpret_cast<const BYTE* const*>(activeBody + 0x31C);
            const BYTE* fi = anim ? *reinterpret_cast<const BYTE* const*>(anim + 0x38) : nullptr;
            const bool settled = (*reinterpret_cast<const int32_t*>(activeBody + 0x108) >= 0) &&
                                 soloKoSettled(activeBody, bank.forcedKoTagTimer, fi);
            if (settled) ++bank.koSettledTicks;
            else bank.koSettledTicks = 0; // A bounce interrupts the grounded beat.

            if (bank.koSettledTicks >= tag::kForcedKoSettleBeat || timedOut) {
                *reinterpret_cast<uint16_t*>(activeBody + 0x181) = 0x0202u;
                team[1] = 0xC8u; // native 0x4BD2C0 -> 0x4BD41D spawns partner -> 0xFF -> tagSwapHook swaps!
                team[2] = 0u;
                bank.forcedKoTagTimer = 0;
                bank.koSettledTicks = 0;
            }
        }
    }
    if (koCasters[0] || koCasters[1]) cleanupCasterSummons(koCasters[0], koCasters[1]);
    return res;
}

uint8_t __cdecl tagTimeOverHook() {
    const uint8_t stockRes = reinterpret_cast<uint8_t(__cdecl*)()>(gameImage + kTagTimeOverTarget)();
    if (g_teamCircuit) return teamTimeOver();
    if (!isTagBattleActive()) return stockRes;
    if ((*reinterpret_cast<const DWORD*>(gameImage + 0x1C9C78) & 1u) != 0u) return stockRes; // SD ON = stock active HP!

    int32_t activeHp[2]{}, partnerHp[2]{};
    bool activeAlive[2]{}, partnerAlive[2]{};
    for (uint32_t t = 0; t < 2u; ++t) {
        const uint32_t a = tagTeamInfo(t)[0] & 3u;
        const uint32_t p = a ^ 2u;
        const BYTE* ab = tagFighterBody(a);
        const BYTE* pb = tagFighterBody(p);
        activeAlive[t]  = (tagFighterSlot(a)[0] != 0u) && (ab[0x1B2] == 0u);
        partnerAlive[t] = (tagFighterSlot(p)[0] != 0u) && (pb[0x1B2] == 0u);
        activeHp[t]  = *reinterpret_cast<const int32_t*>(ab + 0xB8);
        partnerHp[t] = *reinterpret_cast<const int32_t*>(pb + 0xB8);
    }
    return tag::computeTimeOverWinner(false, activeHp, activeAlive, partnerHp, partnerAlive);
}

// Defense-in-depth clamp GaugeRatio (0x0B70B0, float xmm0) <= 1.0f across Moon transitions.
alignas(4) static constexpr float kTagOneFloat = 1.0f;
__declspec(naked) void tagGaugeRatioHook() {
    __asm {
        mov eax, gameImage
        add eax, kTagGaugeRatioTarget
        call eax
        cmp dword ptr [g_tagBattleFlag], 0
        je ratio_done
        minss xmm0, dword ptr [kTagOneFloat]
    ratio_done:
        ret
    }
}

// ============================================================================
// 6. Preserved Stock Battle UI + Compact Top-Stacked Partner Mini-HP Bar & Bezels
// ============================================================================

struct HostFaceSlot {
    void* faceTex;
    void* palTex;
    void* cutins[6];
};
static_assert(sizeof(HostFaceSlot) == 0x20, "HostFaceSlot stride must be 0x20");

void drawTagPartnerHud() noexcept {
    const float slide = i18n::readUnaligned<float>(gameImage + 0x1C5124);
    if (!(slide < 1.f) || !beginTagBattleHud()) return;
    const int dx = static_cast<int>(320.f * (std::max)(0.f, slide));
    const int rawMax = i18n::readUnaligned<int32_t>(gameImage + 0x1C5108);
    const int cap = rawMax > 0 ? rawMax : tag::kTagMaxHp;
    void* gauge = i18n::readUnaligned<void*>(gameImage + 0x1BC330);
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    for (uint32_t side = 0; side < 2; ++side) {
        if (!i18n::readUnaligned<DWORD>(gameImage + 0x3B4508 + side * 0x1C)) continue;
        const bool right = side != 0;
        const int slideX = right ? dx : -dx;
        // The pair is in committed order even when the active member changes.
        const auto& picks = g_tag.session.picks[side];
        const auto first = picks[0].valid ? picks[0].charId : tagFighterBody(side)[1];
        const auto second = picks[1].valid ? picks[1].charId : tagFighterBody(side + 2)[1];
        drawTagBattleTeamName(side, first, second, slideX);

        const auto* info = tagTeamInfo(side);
        const unsigned bench = (info[0] & 3u) ^ 2u;
        if (!tagFighterSlot(bench)[0]) continue;
        const BYTE* body = tagFighterBody(bench);
        const bool ko = body[0x1B2] != 0;
        const bool ready = !ko && info[1] == 0;
        drawTagPartnerVitals(body, side, slideX, cap, ready);

        using namespace std::string_view_literals;
        const auto status = ko ? "KO"sv : ready ? "OK"sv :
                            info[1] == 0x65u ? tag::cooldownLabel(info[2]) : "WAIT"sv;
        constexpr int width = 84;
        const int bar = (right ? 367 : 189) + slideX;
        tagDrawGauge01Text(bar + (right ? 0 : width), 3, status, 8, 12, 7,
                           ko ? 0xFFFF666Au : ready ? 0xFFB5EFFFu : 0xFFEDD5B0u, 0x2BF, !right);

        // The outer timer ring (0x2C2) reaches the clock-side ends of both meters.
        // Sample only the flat six rows of gauge00, with two clear rows above and below.
        tagSolidRect(bar, 26, width, 3, 0xFF101624u, 0x2C3);
        if (ko || (!ready && info[1] != 0x65u)) continue;
        const uint32_t elapsed = ready ? tag::kCooldownTicks :
            (std::min)(static_cast<uint32_t>(info[2]), tag::kCooldownTicks);
        const int pixels = static_cast<int>((elapsed * width + tag::kCooldownTicks / 2) / tag::kCooldownTicks);
        if (!pixels) continue;
        const int source = (pixels * 116 + width / 2) / width;
        // Dark edge at the portrait, light edge toward the timer on both sides.
        tagUiQuad(gauge, bar + (right ? width - pixels : 0), 26, pixels, 3,
                  right ? 436 - source : 320, right ? 105 : 73, source, 6,
                  ready ? 0xFF8CE8FFu : 0xFF6B86AAu, 0x2C4);
    }
}

void __cdecl tagDrawBattleGaugesHook() {
    const auto orig = reinterpret_cast<void(__cdecl*)()>(gameImage + kTagDrawBattleGaugesTarget);
    if (g_teamCircuit) { orig(); return teamBattleDraw(); }
    if (!isTagBattleActive()) {
        orig();
        return;
    }

    // Preserve 100% stock Battle UI verbatim; temporarily project activeSlot's faceTex & palTex into slots 0..1!
    auto* faceSlots = reinterpret_cast<HostFaceSlot*>(gameImage + 0x1CB530);
    void* savedFace[2]{};
    void* savedPal[2]{};
    bool redirected[2]{};

    for (uint32_t t = 0; t < 2u; ++t) {
        const uint32_t activeSlot = tagTeamInfo(t)[0] & 3u;
        if (activeSlot != t) {
            redirected[t] = true;
            savedFace[t] = faceSlots[t].faceTex;
            savedPal[t] = faceSlots[t].palTex;
            faceSlots[t].faceTex = faceSlots[activeSlot].faceTex;
            faceSlots[t].palTex  = faceSlots[activeSlot].palTex;
        }
        *reinterpret_cast<DWORD*>(gameImage + 0x1CB3C0 + t * 0x5C + 0x48) = tagSlotColor(activeSlot);
    }

    orig();

    for (uint32_t t = 0; t < 2u; ++t) {
        if (!redirected[t]) continue;
        faceSlots[t].faceTex = savedFace[t];
        faceSlots[t].palTex  = savedPal[t];
    }

    drawTagPartnerHud();
}

bool g_giantBossLayerRemapActive = false;

inline int giantBossSpeciesTier(uint32_t cid) noexcept {
    switch (cid) {
    case 16u: return 0; // Giant Akiha (backmost)
    case 27u: return 1; // Black G666 (middle)
    case 32u: return 2; // Dust of Osiris (frontmost giant)
    default:  return -1;
    }
}

void __fastcall giantBossSpriteDispatchHook(DWORD* param) noexcept {
    if (g_giantBossLayerRemapActive && param && param[0x34 / 4] == 0x10Du) {
        // G-Akiha (GiantFlag == 2) normally redirects PRPR >= 0x80 parts into
        // fixed bucket 0x10D, interleaving with other giant bosses. Keep her
        // back parts inside her own disjoint slot slice [frontZ - 2, frontZ].
        const DWORD frontZ = param[0x04 / 4];
        if (frontZ >= 0x142u && frontZ <= 0x16Au) {
            param[0x34 / 4] = frontZ - 2u;
        }
    }
    reinterpret_cast<void(__thiscall*)(DWORD*)>(gameImage + kGiantBossSpriteDispatchTarget)(param);
}

// When 2+ Giant Bosses (16/27/32) are simultaneously visible, assign each active
// giant boss its own strictly disjoint 8-bucket slice in 0x140..0x15A (back to
// front: G-Akiha < Black G666 < Dust of Osiris; mirrors ordered by living then
// native attack priority), eliminating cross-boss and mirror interpenetration
// while leaving 1-Giant-Boss matches and gameplay/replay state untouched.
struct ScopedGiantBossLayering {
    struct Entry {
        uint32_t slot;
        uint32_t cid;
        int tier;
        int living;
        int16_t origZ;
    };
    Entry entries[4]{};
    uint32_t count = 0;
    bool active = false;

    explicit ScopedGiantBossLayering(const uint32_t* visArr) noexcept {
        if (!gameImage || !visArr) return;
        for (uint32_t i = 0; i < 4u; ++i) {
            if (!tagFighterSlot(i)[0] || !visArr[i]) continue;
            const BYTE* body = tagFighterBody(i);
            const uint32_t cid = body[1];
            const int tier = giantBossSpeciesTier(cid);
            if (tier < 0) continue;
            entries[count++] = {
                i, cid, tier, body[0x1B2] == 0u ? 1 : 0,
                *reinterpret_cast<const int16_t*>(body + 0x160)
            };
        }
        if (count < 2u) return;
        for (uint32_t a = 0; a < count; ++a) {
            for (uint32_t b = a + 1u; b < count; ++b) {
                const auto& ea = entries[a];
                const auto& eb = entries[b];
                const bool swap =
                    (eb.tier != ea.tier) ? (eb.tier < ea.tier) :
                    (eb.living != ea.living) ? (eb.living < ea.living) :
                    (eb.origZ != ea.origZ) ? (eb.origZ < ea.origZ) :
                    (eb.slot < ea.slot);
                if (swap) std::swap(entries[a], entries[b]);
            }
        }
        for (uint32_t r = 0; r < count; ++r) {
            BYTE* body = tagFighterBody(entries[r].slot);
            const int16_t basePrio = static_cast<int16_t>(0x40 + static_cast<int>(r) * 8);
            *reinterpret_cast<int16_t*>(body + 0x160) =
                entries[r].cid == 16u ? static_cast<int16_t>(basePrio + 2) : basePrio;
        }
        g_giantBossLayerRemapActive = true;
        active = true;
    }

    ~ScopedGiantBossLayering() noexcept {
        if (!active) return;
        g_giantBossLayerRemapActive = false;
        for (uint32_t r = 0; r < count; ++r) {
            BYTE* body = tagFighterBody(entries[r].slot);
            *reinterpret_cast<int16_t*>(body + 0x160) = entries[r].origZ;
        }
    }
};

// Override only the draw pass. Native sprite visibility and afterimages use independent gates.
void __cdecl tagDrawFightersHook() {
    if (g_teamCircuit) return teamDrawFighters();
    const auto orig = reinterpret_cast<void(__cdecl*)()>(gameImage + kTagDrawFightersTarget);
    auto* visArr = reinterpret_cast<uint32_t*>(gameImage + 0x3CDD90);
    if (!isTagBattleActive()) {
        ScopedGiantBossLayering giantLayers(visArr);
        orig();
        return;
    }
    DWORD savedVis[2]{};
    BYTE savedAfter[2]{};
    int16_t savedZ[2]{};
    uint32_t benchSlot[2]{4u, 4u};
    for (uint32_t t = 0; t < 2u; ++t) {
        const DWORD* team = tagTeamInfo(t);
        const DWORD st = team[1];
        // 0xC8 is still waiting for entry. 0x0BD47B sets FF when the partner spawns.
        if (st != 0u && st != 0x65u && st != 0xC8u) continue;
        const uint32_t partner = (team[0] & 3u) ^ 2u;
        if (!tagFighterSlot(partner)[0]) continue;
        BYTE* pBody = tagFighterBody(partner);
        auto& z = *reinterpret_cast<int16_t*>(pBody + 0x160);
        const bool fallen = pBody[0x1B2] != 0u;
        benchSlot[t] = partner;
        savedVis[t] = visArr[partner];
        savedAfter[t] = pBody[0x1E2];
        savedZ[t] = z;
        visArr[partner] = fallen ? 1u : 0u;
        pBody[0x1E2] = 0u;
        if (fallen) z = 0x70; // Above shadows (0x6E), behind normal fighters (0x71..0x80).
    }
    {
        ScopedGiantBossLayering giantLayers(visArr);
        orig();
    }
    for (uint32_t t = 0; t < 2u; ++t) {
        const uint32_t partner = benchSlot[t];
        if (partner == 4u) continue;
        BYTE* pBody = tagFighterBody(partner);
        visArr[partner] = savedVis[t];
        pBody[0x1E2] = savedAfter[t];
        *reinterpret_cast<int16_t*>(pBody + 0x160) = savedZ[t];
    }
}

void loadTagSideBezels() noexcept {
    releaseTagBezels();
    const char* langFolder = (i18n::current()->nativeSlot == 1) ? "eng" : "jpn";
    for (uint32_t slot = 0; slot < 4u; ++slot) {
        char path[96];
        sprintf_s(path, ".\\apm_com\\%s\\apm_com_%02u_%01up_%01u",
                  langFolder, tagSlotChar(slot), (slot & 1u) + 1u, tagSlotMoon(slot));
        auto& bezel = g_tag.bezels[slot];
        bezel = i18n::nativeTexture(path, 0, 0);
        // Missing E/giant command panels must not display the previous fighter.
        if (!bezel) {
            sprintf_s(path, ".\\apm_com\\%s\\apm_com_default_%up", langFolder, (slot & 1u) + 1u);
            bezel = i18n::nativeTexture(path, 0, 0);
        }
    }
}

void __stdcall tagBezelDrawHook(DWORD a1, DWORD a2, DWORD a3, DWORD a4) {
    const auto orig = reinterpret_cast<void(__stdcall*)(DWORD, DWORD, DWORD, DWORD)>(
        gameImage + kTagBezelDrawTarget);
    if (!isTagBattleActive() || !*reinterpret_cast<const DWORD*>(gameImage + 0x1CB5C0)) {
        orig(a1, a2, a3, a4);
        return;
    }
    auto** slots = reinterpret_cast<void**>(gameImage + 0x1BC368);
    void* saved[2]{};
    bool redirected[2]{};
    for (uint32_t t = 0; t < 2u; ++t) {
        void* bezel = g_tag.bezels[tagTeamInfo(t)[0] & 3u];
        if (!bezel || bezel == slots[t]) continue;
        redirected[t] = true;
        saved[t] = slots[t];
        slots[t] = bezel;
    }
    orig(a1, a2, a3, a4);
    for (uint32_t t = 0; t < 2u; ++t) {
        if (redirected[t]) slots[t] = saved[t];
    }
}

int __fastcall tagCmdListOpenHook(DWORD port) {
    if (g_teamCircuit) return teamCommandList(port);
    const auto orig = reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + kTagCmdListOpenTarget);
    if (!isTagBattleActive()) return orig(port);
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
    if (!isTagBattleActive()) return false;
    auto& modeWord = *reinterpret_cast<DWORD*>(gameImage + 0x1CA794);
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
    if (*reinterpret_cast<const DWORD*>(demo + 0x4C) && quoteIdx >= 100u) quoteIdx = 0u;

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
    if (quote >= count) quote = 0;
    if (!count || cid == 27u) return 0;
    const WORD expr = i18n::readUnaligned<WORD>(gameImage + 0x3DC498 + quote * 0x226);
    return (cid == 16u && expr > 1u) || (cid == 32u && expr > 3u) ? 0 : expr;
}

// Called BEFORE stock 0x092D20 so 0x0DD7A0 loads the currently controlled winning fighter's portrait/expression!
void onTagWinDemoInit(BYTE* winDemo) noexcept {
    const BYTE winner = gameImage[0x1BB6A1];
    if (winner >= 2u) return;
    auto& quoteIdx = *reinterpret_cast<DWORD*>(winDemo + 0x5C);
    const uint32_t cid = tagSlotChar(tagTeamInfo(winner)[0] & 3u);
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC310) = activeTagSideIsCpu(winner) ? 2u : winner;
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC314) = cid;
    *reinterpret_cast<DWORD*>(gameImage + 0x3DC318) = soloWinExpression(cid, quoteIdx);
}

void onTagPauseCharaSelect() noexcept {
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) return;
    g_tag.session.phase = tag::Phase::Css;
    g_tag.resetBattleInput();
    syncTagPodFlags();
    restoreHostBattleRules();
    releaseTagBezels();
    tagNameHudReleaseAll();
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kStockMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x101u;
    *reinterpret_cast<DWORD*>(gameImage + 0x1C9C78) = activeTagConfig().suddenDeath ? 1u : 0u;
}

void onTagCssEnter() noexcept {
    if (!isTagActive()) return;
    if (isTagBattleActive()) onTagPauseCharaSelect();
    configureTagCssCursors(false);
}

// ============================================================================
// 7. Four Clean Naked Thunks (Pause Start, Pause CharaSel, Draw Game, Last Arc)
// ============================================================================

__declspec(naked) void tagPauseStartHook() {
    // Replaces 0x0A2AEB (5B): cmp eax, 0x12; ja 0x4A2B01
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne allow_pause
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_pause
        cmp eax, 101h
        je allow_pause
    stock_pause:
        cmp eax, 12h
        ja above_12
        jmp dword ptr [g_tagPauseStartNext]
    allow_pause:
        jmp dword ptr [g_tagPauseStartAllow]
    above_12:
        jmp dword ptr [g_tagPauseStartAbove]
    }
}

__declspec(naked) void tagPauseCharaSelModeHook() {
    // Replaces 0x0A35C6 (5B): mov eax, dword ptr [0x5CA794]
    __asm {
        mov eax, gameImage
        mov eax, dword ptr [eax + 1CA794h]
        cmp dword ptr [g_teamCircuit], 0
        jne allow_team_pcs
        cmp dword ptr [g_tagBattleFlag], 0
        je done_pcs
        cmp eax, 101h
        jne done_pcs
    allow_team_pcs:
        mov eax, 1
    done_pcs:
        ret
    }
}

__declspec(naked) void tagDrawGameModeHook() {
    // Replaces 0x07B15C (7B): cmp dword ptr [0x5CA794], 1 (sets ZF=1 when mode == 1 || (TAG && mode == 0x101))
    __asm {
        push eax
        mov eax, gameImage
        mov eax, dword ptr [eax + 1CA794h]
        cmp dword ptr [g_teamCircuit], 1
        je is_vs_like
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_dg
        cmp eax, 101h
        je is_vs_like
    stock_dg:
        cmp eax, 1
    is_vs_like:
        pop eax
        ret
    }
}

__declspec(naked) void tagLastArcCheckHook() {
    // Replaces 0x0BF3EE (7B): cmp byte ptr [edi + 0xE4], 3 (blocks Half Moon from illegal Last Arc in TAG)
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne check_half
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_la
    check_half:
        cmp word ptr [edi + 8], 2
        je deny_la
    stock_la:
        cmp byte ptr [edi + 0E4h], 3
        ret
    deny_la:
        cmp word ptr [edi + 8], 3
        ret
    }
}
