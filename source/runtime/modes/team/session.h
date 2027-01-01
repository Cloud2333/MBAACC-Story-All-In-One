#pragma once
// TEAM BATTLE runtime state, control/flag publication, and replay round-vector lifetime.
#include "projection.h"

inline namespace mbaacc {
constexpr char kTeamMenuPage[] = "MENU_TEAM";
constexpr char kTeamSaveDir[] = "./MBAACC_CN/Replays/Team/";
constexpr const char* kTeamMatchHints[] = {"TEAM_MATCHUP_0", "TEAM_MATCHUP_1", "TEAM_MATCHUP_2",
                                           "TEAM_MATCHUP_3", "TEAM_MATCHUP_4", "TEAM_MATCHUP_5"};

struct TeamRound {
    struct Member {
        DWORD koOrder{};
        unsigned attacker = 4;
        int x{}, y{};
        DWORD action{}, stable{}, age{};
        BYTE camera{};
        bool frozen{};
    } slot[4]{};

    DWORD koSerial{}, tick{};
    int32_t bossReserveHp{};
    bool timeout{}, ended{};
};

// Present and the native menu dispatcher publish / revoke these borrowed
// references directly. Keep their dependent state on the same lifetime.
bool g_teamOutlineEnabled{};

struct TeamMenuRefs {
    BYTE* ptr{};
    BYTE* rows[8]{};
    uint32_t syncedMarkers{};

    void operator=(std::nullptr_t) noexcept {
        ptr = nullptr;
        std::fill_n(rows, 8, nullptr);
        syncedMarkers = 0;
    }
};

struct TeamRuntime {
    team::TeamSession session;
    TeamHostBackup host;
    TeamRound round;
    TeamHudState hud{};
    IDirect3DDevice9* device{}; // borrowed until device loss
    uint32_t matchId{}, menuPort{}, hpMax = team::kTeamMaxHp;
    TeamMenuRefs page;
    bool configLoaded{}, returnToMenu{}, result{}, winnerCpu{}, committed{}, raidMode{};
    bool waitRelease[2]{};
    int assigned[4]{};
    int xUsers[16]{-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
    DWORD xUsed{}, xReserved{};
    team::TeamReplayFooter loaded{};
    bool loadedValid{}, ownsRounds{};
    std::atomic<uint32_t> cacheGeneration{0};
    std::atomic<bool> replayOwned{false}, vsRoute{false};
    std::mutex cacheMutex;
    std::unordered_map<std::string, team::TeamReplayFooter> cache;
} g_team;

TeamHudState g_tagNameHud;

void tagNameHudReleaseAll() noexcept {
    teamHudReleaseAll(g_tagNameHud);
}

bool isTeamActive() noexcept {
    return g_team.session.isActive();
}

bool isTeamCssActive() noexcept {
    return g_team.session.isCssActive();
}

bool isTeamBattleActive() noexcept {
    return g_team.session.isBattleActive() && gameImage &&
           gameRef(mbaa::rva::battle::kMode) == team::kTeamBattleMode;
}

bool isTeamReplayOwned() noexcept {
    return g_team.replayOwned.load(std::memory_order_acquire);
}

bool isTeamReplayPlayback() noexcept {
    return g_team.session.phase == team::TeamPhase::ReplayPlayback;
}

inline const team::TeamPick& teamPick(unsigned slot) noexcept {
    return g_team.session.picks[slot & 1][slot >> 1];
}

inline unsigned teamSlotOf(const BYTE* f) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(tagFighterBody(0));
    const auto addr = reinterpret_cast<uintptr_t>(f);
    if (addr < base) {
        return 4;
    }
    const uintptr_t diff = addr - base;
    return diff <= 3u * 0xAFCu && diff % 0xAFCu == 0 ? static_cast<unsigned>(diff / 0xAFCu) : 4u;
}

inline bool teamLiving(unsigned i) noexcept {
    return i < 4 && *tagFighterSlot(i) && !tagFighterBody(i)[0x1B2];
}

void publishTeamControls() noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        const auto& c = g_team.session.roundControls[i];
        g_teamSlotPort[i] = c.cpu ? int8_t(-1) : c.humanPort;
    }
}

void publishTeamFlags() noexcept {
    publishTeamControls();
    g_team.vsRoute.store(g_team.session.isBattleActive(), std::memory_order_release);
    InterlockedExchange(&g_teamPlayback, isTeamReplayPlayback());
    InterlockedExchange(&g_teamCss, isTeamCssActive());
    InterlockedExchange(&g_teamCircuit, isTeamBattleActive() && !g_team.result);
}

void applyTeamBattleRules() noexcept {
    if (online().ownsBattle()) {
        return customApplyRules();
    }
    if (!isTeamBattleActive() || g_team.result) {
        return;
    }
    const auto& c = g_team.session.activeBattleConfig;
    gameRef(0x1C9C64) = c.timerSpeed;
    gameRef(0x1BEF6C) = c.winCount;
    gameRef(0x1CA980) = c.difficulty;
    gameRef(0x1C5148) = c.damageLevel;
    gameRef(0x1C9C78) = c.suddenDeath;
    gameRef(0x1C5108) = g_team.hpMax;
}

void clearTeamReplayCache() noexcept {
    std::lock_guard<std::mutex> lock(g_team.cacheMutex);
    ++g_team.cacheGeneration;
    // MSVC unordered_map::clear keeps the high-water bucket array.
    try {
        decltype(g_team.cache){}.swap(g_team.cache);
    } catch (...) {
        g_team.cache.clear();
    }
}

void resetTeamRound() noexcept {
    // Also reached by CSS entry, rematch, replay start/restart and browser return.
    team_outline::invalidateGeneration();
    std::fill_n(g_team.hud.takeoverStart, 2, 0u);
    g_team.round = {};
    g_team.session.beginRound();
    g_team.winnerCpu = false;
    g_teamFrozenMask = 0;
    publishTeamControls();
}

constexpr DWORD kTeamRoundVector = 0x3E9BFC;
constexpr DWORD kTeamResetRecorder = 0x0993A0;
constexpr DWORD kTeamResizeRounds = 0x09E360;
constexpr DWORD kTeamCloseReader = 0x06B5A0;
constexpr DWORD kTeamRngAppend = 0x09E2A0;
constexpr DWORD kTeamClearFiler = 0x096200;

void __fastcall teamRecorderResetHook(void* ctrl) {
    i18n::host<void(__thiscall*)(void*)>(kTeamResetRecorder)(ctrl);
    // 09185B has just destroyed all previous tracks. Opening a menu or
    // browsing someone else's file never transfers ownership.
    g_team.ownsRounds = !online().ownsBattle() && ctrl == gameImage + 0x3E9B90 &&
                        isTeamBattleActive() && !isTeamReplayPlayback();
}

void releaseTeamRounds() noexcept {
    if (!g_team.ownsRounds) {
        return;
    }
    g_team.ownsRounds = false;
    // Only after leaving playback / the save UI or discarding a failed load.
    // 09E310 takes the vector, destroys live 138h records, frees the backing
    // store and zeroes all three pointers. Do not reset the shared controller.
    i18n::host<void(__thiscall*)(void*)>(kTeamRoundDestroySite)(gameImage + kTeamRoundVector);
    gameRef(0x3E9C08) = gameRef(0x3E9B98) = 0;
}

void __fastcall teamRngAppendHook(void* vec, void*, const DWORD* sample) {
    // 099D02 already advanced RNG. The original and this shim both pop 4.
    // Stock 099D07..099D24 indexes [3E9BFC] + [3E9C08]*138h + 12Ch without checking
    // whether the round vector is allocated or in bounds (unlike 099D36 and 099D93).
    // Guard against an empty/released vector during Pause -> Menu/CSS teardown ticks.
    const DWORD begin = gameRef(kTeamRoundVector), end = gameRef(kTeamRoundVector + 4);
    const DWORD roundIdx = gameRef(0x3E9C08);
    if (!begin || end <= begin || roundIdx >= (end - begin) / 0x138u ||
        reinterpret_cast<uintptr_t>(vec) !=
            uintptr_t(begin) + uintptr_t(roundIdx) * 0x138u + 0x12Cu) {
        return;
    }
    if (g_teamCircuit && g_team.ownsRounds && isTeamBattleActive() && !isTeamReplayPlayback() &&
        gameRef(mbaa::rva::battle::kRecording) == 1 && !gameRef(0x3E9B90) && !gameRef(0x3E9C40)) {
        return;
    }
    i18n::host<void(__thiscall*)(void*, const DWORD*)>(kTeamRngAppend)(vec, sample);
}

void __fastcall teamFilerRescanHook(void* filer) {
    if (isTeamReplayOwned()) {
        clearTeamReplayCache();
    }
    i18n::host<void(__thiscall*)(void*)>(kTeamClearFiler)(filer);
}

void abortTeamSession(bool returnToMenu) noexcept {
    if (!isTeamActive() && !g_team.host.valid && !isTeamReplayOwned()) {
        return;
    }
    const bool owned = g_team.host.valid;
    g_team.replayOwned = false;
    g_team.session.resetSession();
    g_team.result = g_team.committed = g_team.loadedValid = false;
    resetTeamRound();
    publishTeamFlags();
    clearTeamReplayCache();
    if (!owned) {
        return;
    }
    const bool hadOwnedRounds = g_team.ownsRounds;
    releaseTeamRounds();
    teamHudReleaseAll(g_team.hud);
    g_team.host.restore();
    // Never restore a stale recording/playback flag (e.g. host.replay == 1 from an earlier
    // TAG/VS match) onto a released/empty round vector while the exiting battle finishes teardown.
    if (hadOwnedRounds || !gameRef(kTeamRoundVector)) {
        gameRef(mbaa::rva::battle::kRecording) = 0;
        gameRef(0x3E9C40) = 0;
    }
    g_team.returnToMenu = returnToMenu;
}

void shutdownTeamRuntime() noexcept {
    expansion::shutdown();
    tagNameHudReleaseAll();
    if (g_team.host.valid) {
        abortTeamSession(false);
    } else {
        teamHudReleaseAll(g_team.hud);
    }
    team_outline::releaseAll();
    g_team.page = nullptr;
    g_team.device = nullptr;
    shutdownBanks();
}
} // namespace mbaacc
