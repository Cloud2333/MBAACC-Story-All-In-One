#pragma once
// Giant Attack 666 host runtime: encounter setup, shuffled battle music, AC Ver.B scoring, combo tracking, and hooks.
#include "host_state.h"
#include "../survival/host.h"
#include "../tag/host.h"
#include "ac_ver_b.h"
#include "g666_shadow_fix.h"
#include "titles.h"
#include "result_combo.h"

namespace giant_attack {
// --- Constants & Shuffled Battle Music ---

constexpr char kPage[] = "MENU_GIANT_ATTACK";
constexpr char kStart[] = "GIANT_ATTACK_START";
constexpr char kRanking[] = "GIANT_ATTACK_RANKING";

inline uint32_t selectBattleMusic() noexcept {
    // Private to this mode. Keep the shuffle across pause, menu and ranking visits.
    static thread_local auto tracks = kBattleTracks;
    static thread_local uint32_t left = static_cast<uint32_t>(kBattleTracks.size()), seed = 0;
    if (!seed) {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        seed = t.LowPart ^ GetCurrentProcessId() ^ GetTickCount();
        if (!seed) {
            seed = 0x9E3779B9u;
        }
    }
    // Draw one Fisher-Yates step. The last track of an exhausted shuffle
    // is at index 0, so omit just that index on the first draw of a refill.
    const uint32_t first = left ? 0u : 1u;
    if (!left) {
        left = static_cast<uint32_t>(kBattleTracks.size());
    }
    const uint32_t count = left - first;
    do {
        seed ^= seed << 13;
        seed ^= seed >> 17;
        seed ^= seed << 5;
    } while (seed > UINT32_MAX - UINT32_MAX % count);
    const uint32_t index = first + (seed - 1) % count;
    std::swap(tracks[index], tracks[--left]);
    return tracks[left];
}

// --- Mode Runtime State & Lifecycle ---

struct Runtime {
    std::atomic<Phase> phase{Phase::Idle}; // also queried by the native loader
    expansion::HostState host;
    unsigned side{};
    Player player;
    ResultCombo combo;
    bool confirmed{}, returnToPage{};

    static constexpr bool isBattlePhase(Phase p) noexcept {
        return p == Phase::Loading || p == Phase::Fighting;
    }

    bool battle() const noexcept {
        return isBattlePhase(phase.load());
    }

    void stop(bool returnHere) noexcept {
        const auto previous = phase.exchange(Phase::Idle);
        if (previous == Phase::Result || previous == Phase::Ranking) {
            abortSurvivalSession();
        }
        host.restore();
        releaseTextures();
        combo = {};
        confirmed = false;
        returnToPage = returnHere;
    }

    void css(unsigned port) noexcept {
        side = port & 1u;
        confirmed = false;
        phase = Phase::Css;
        gameRef(0x3D7110 + side * kArcadeRouteStride) = 0xFFFFFFFFu;
    }

    void begin(unsigned port) noexcept {
        stop(false);
        setStoryEdition(0);
        host.save();
        css(port);
    }

    void showRanking() noexcept {
        stop(false);
        setStoryEdition(0);
        host.save();
        phase = Phase::Ranking;
        beginNativeRanking(SurvivalRankMode::GiantAttack);
    }

    void configure(Player pick) noexcept {
        if (!valid(pick) || !gameRef<void*>(0x3B6230 + kStage * 4)) {
            logLine("GIANT ATTACK 666: invalid CSS selection or missing stage 33\r\n");
            stop(true);
            reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
            return;
        }
        player = pick;
        combo = {};
        confirmed = false;
        const auto reset =
            reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnArcadeRouteReset);
        const auto option = reinterpret_cast<unsigned(__cdecl*)()>(gameImage + kFighterOption)();
        for (unsigned port = 0; port < 2; ++port) {
            reset(gameImage + kArcadeRouteOffset + port * kArcadeRouteStride);
            resetNativeRunStats(port);
            auto* f = arcadeFighter(port);
            std::fill_n(f, 11, 0u);
            f[0] = port == side ? 0u : 1u;
            f[1] = port == side ? pick.color : 0u;
            f[2] = port == side ? pick.cid : kBoss;
            f[4] = port;
            f[5] = port == side ? pick.moon : kCpuMoon;
            f[7] = 100;
            f[8] = option;
        }
        auto* route =
            reinterpret_cast<DWORD*>(gameImage + kArcadeRouteOffset + side * kArcadeRouteStride);
        route[0] = 0;
        route[1] = 1;
        // One 0x24-byte encounter. Flags 0, script -1, no ending or intrusion.
        const DWORD fight[] = {kBoss, 0xFF, 0, 0, kStage, selectBattleMusic(), 0, 0xFFFFFFFFu, 0};
        memcpy(route + 3, fight, sizeof(fight));
        route[0x1230 / 4] = pick.cid;
        route[0x1234 / 4] = pick.color;
        route[0x1238 / 4] = pick.moon;
        gameRef(mbaa::rva::battle::kMode) = 0x10;
        gameRef(0x3E9C54) = side;
        gameImage[kVnMenuInitFlag + 1] = static_cast<BYTE>(side);
        gameRef(0x3B4508) = gameRef(0x3B4524) = 1;
        phase = Phase::Loading;
        gameRef(kVnCurrentScreen) = 8;
        gameImage[kVnMenuInitFlag] = 1;
    }

    void rules() const noexcept {
        if (!battle()) {
            return;
        }
        gameRef(0x1BEF6C) = 1;
        gameRef(0x1C5148) = 2;
        gameRef(0x1C9C64) = kTimerSpeed;
        gameRef(0x1CA980) = kDifficulty;
        gameRef(0x1C5108) = kLife;
        gameRef(0x1C9C78) = 0;
    }

    void finish() noexcept {
        // Enter only the shared post-battle path: no Survival recovery,
        // opponent deck, stage scaling or perfect-bonus override in combat.
        auto& session = g_survival.session;
        session.reset();
        session.side = side;
        session.playerChar = player.cid;
        session.playerMoon = player.moon;
        session.playerColor = player.color;
        session.wins = gameImage[kVnBattleWinner] == side ? 1u : 0u;
        phase = Phase::Result;
        gameRef(kVnCurrentScreen) = 5;
        gameImage[kVnMenuInitFlag] = 1;
        // AC 41EE1F and 41EAD0 read the same two fields. AACC's extra
        // join counter at +30h is not part of either calculation.
        const auto stats = mbaa::rva::battle::kStats + side * 0x20C;
        const auto score = ac_ver_b::ranking(gameRef(stats + 0x14), gameRef(stats + 0x34));
        // Only the two post-fight maxima are shared with CWinDemo and
        // the ranking serializer. HostState restores both banks on exit.
        auto& hits = gameRef(stats + 0x50);
        auto& damage = gameRef(stats + 0x54);
        hits = (std::max)(hits, combo.bestHits);
        damage = (std::max)(damage, combo.bestDamage);
        enterNativeResult(SurvivalRankMode::GiantAttack, arcadeRoute(side)[0x1220 / 4], score);
    }
} state;

// --- Public Mode Queries & Menu Integration ---

inline bool active() noexcept {
    return state.phase != Phase::Idle;
}

inline bool cssActive() noexcept {
    return state.phase == Phase::Css;
}

inline void setSide(unsigned port) noexcept {
    if (cssActive()) {
        state.css(port);
    }
}

inline bool bossAssets() noexcept {
    if (!state.battle() || !gameImage || g_storyEdition ||
        gameRef(mbaa::rva::battle::kMode) != 0x10 || gameRef(mbaa::rva::battle::kRecording) ||
        gameRef(0x1CA98C) || gameRef(0x3E9C50) || gameRef(0x3E9C4C) == 1) {
        return false;
    }
    const auto screen = gameRef(kVnCurrentScreen);
    const DWORD* cpu = arcadeFighter(state.side ^ 1u);
    return (screen == 8 || screen == 1 || screen == 5) && cpu[0] == 1 && cpu[2] == kBoss;
}

inline void appendPage(void* pages, void* root, BYTE* parent, unsigned pageId, unsigned startId,
                       unsigned rankId) {
    appendTwoActionSubmenu(pages, root, parent, kPage, pageId, kStart, startId, kRanking, rankId);
}

inline int dispatch(std::string_view action) noexcept {
    if (action == kStart) {
        abortSurvivalSession();
        state.begin(arcadePlayerSide());
        return 1;
    }
    if (action == kRanking) {
        state.showRanking();
        return 2;
    }
    if (active()) {
        state.stop(false);
    }
    return 0;
}

// Keep the host snapshot through CWinDemo, Name Entry and the ranking
// scene, including tab changes. Never take over the screen 25 menu tick.
inline bool screenChanged(DWORD screen) noexcept {
    const auto p = state.phase.load();
    if (p == Phase::Idle) {
        if (screen != 25) {
            state.returnToPage = false;
        }
    } else if (screen == 0x0B && (p == Phase::Ranking || p == Phase::Result)) {
        state.phase = Phase::Ranking;
    } else if (!((screen == 20 && p == Phase::Css) ||
                 ((screen == 8 || screen == 1) && Runtime::isBattlePhase(p)) ||
                 (screen == 5 && p == Phase::Result))) {
        state.stop(screen == 25);
    }
    return false;
}

inline void pauseSelect() noexcept {
    if (!state.battle()) {
        return;
    }
    state.css(state.side);
    releaseTextures();
}

inline bool copyCss() noexcept {
    if (!cssActive()) {
        return false;
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalCssCopyTarget)();
    return true;
}

inline bool initRound() {
    if (!state.battle()) {
        return false;
    }
    if (battleWord(0x1BC324) == 0u) {
        state.combo = {};
    } else {
        state.combo.hits = state.combo.damage = 0;
        state.combo.remaining = state.combo.pending = 0;
        state.combo.held = false;
    }
    state.rules();
    survivalRoundInitHook();
    state.phase = Phase::Fighting;
    return true;
}

inline bool consumeReturn() noexcept {
    return std::exchange(state.returnToPage, false);
}

// --- CSS, Battle & Result Hook Adapters ---

void __fastcall cssExit(void* css) {
    if (!cssActive()) {
        return survivalCssExitHook(css);
    }
    const auto* f = arcadeFighter(state.side);
    state.configure({f[2], f[5], f[1]});
}

void __fastcall cpuStyle(unsigned port) {
    if (!state.battle()) {
        return selectVnCpuStyle(port);
    }
    if (port == (state.side ^ 1u)) {
        arcadeFighter(port)[5] = kCpuMoon;
        arcadeFighter(port)[1] = 0;
    }
}

void __cdecl loadRules() {
    loadVnArcadeRules();
    state.rules();
}

int __fastcall result(unsigned winner) {
    const int code = captureVnArcadeResult(winner);
    // 0CDCBA runs after the native bonus add. A final draw returns -1
    // and Arcade substitutes the CPU winner at 0CDD25.
    if (state.phase == Phase::Fighting) {
        state.confirmed = code != 0;
    }
    return code;
}

void __fastcall commit(void* fight) {
    if (state.phase != Phase::Fighting) {
        return commitVnFight(fight);
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnCommitFight)(fight);
    const auto screen = gameRef(kVnCurrentScreen);
    if (state.confirmed && (screen == 5 || screen == 20)) {
        state.finish();
    }
}

// --- AC Ver.B Scoring, Combo Tracking & Patch Spec ---

// AC has one score call, 455096 (attack power before scaling). AACC
// adds a second call in the scripted HP-change handler at 0B4602.
// Only Giant Attack bypasses that extra credit. Native damage still runs.
constexpr DWORD kHitCall = 0x0C9D36, kScriptCall = 0x0B4602, kHitTarget = 0x0CFFB0;
constexpr DWORD kHitCalls[] = {kHitCall};
constexpr DWORD kScriptCalls[] = {kScriptCall};
constexpr DWORD kBonusCalls[] = {0x0CD182, 0x0CD9C1};
constexpr DWORD kBonusTarget = 0x0CC560;
constexpr DWORD kReactionCalls[] = {0x0CACD0}, kReactionTarget = 0x0C91A0;
constexpr DWORD kComboCalls[] = {0x0CF373}, kComboTarget = 0x0CEEA0;

int __fastcall reaction(BYTE* victim, const DWORD* info) {
    const int result = reinterpret_cast<int(__fastcall*)(BYTE*, const DWORD*)>(
        gameImage + kReactionTarget)(victim, info);
    if (state.phase == Phase::Fighting && victim == tagFighterBody(state.side ^ 1u) &&
        victim[1] == kBoss && info && !info[2]) {
        state.combo.pending =
            ResultCombo::duration(info[0x2C / 4], mbaa::ref<short>(victim, 0x18A));
    }
    return result;
}

int __fastcall comboClosed(unsigned port) {
    const int closed = reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kComboTarget)(port);
    if (state.phase == Phase::Fighting && port == state.side) {
        const BYTE* boss = tagFighterBody(port ^ 1u);
        if (boss[-4] && boss[1] == kBoss && boss[0x2F0] == (port ^ 1u)) {
            // 0B8EE5 clears +334 and 0B908A sets it only when this body
            // actually advances past hitstop. 0C5B76 skips frozen bodies.
            const bool advanced = boss[0x334] && !gameRef(0x1C9C60) && !gameImage[0x1C441F];
            state.combo.observe(gameImage + mbaa::rva::battle::kStats + port * 0x20C, closed != 0,
                                advanced);
        }
    }
    return closed;
}

int __fastcall hit(const BYTE* body, int power) {
    if (state.phase != Phase::Fighting) {
        return reinterpret_cast<int(__fastcall*)(const BYTE*, int)>(gameImage + kHitTarget)(body,
                                                                                            power);
    }
    if (!body || body[3] == 1 || body[0x2F0] != state.side) {
        return 0;
    }
    const auto port = body[0x2F0];
    return ac_ver_b::hit(&gameRef<uint32_t>(mbaa::rva::battle::kStats + 0x14 + port * 0x20C),
                         power);
}

int __fastcall scriptedHit(const BYTE* body, int power) {
    if (state.phase == Phase::Fighting) {
        return 0;
    }
    return reinterpret_cast<int(__fastcall*)(const BYTE*, int)>(gameImage + kHitTarget)(body,
                                                                                        power);
}

int __cdecl roundBonus() {
    if (state.phase != Phase::Fighting) {
        return reinterpret_cast<int(__cdecl*)()>(gameImage + kBonusTarget)();
    }
    const auto winner = gameImage[kVnBattleWinner];
    const auto mode = gameRef(mbaa::rva::battle::kMode);
    // AC 450636..450659 credits only a human win, even at time over.
    const bool award =
        winner < 2 && winner == gameImage[kVnMenuInitFlag + 1] && (mode == 0x10 || mode == 0x30);
    ac_ver_b::Bonus bonus{};
    if (award) {
        const BYTE* body = survivalActiveFighterBody(winner);
        const auto hp = body ? *reinterpret_cast<const int*>(body + 0xB8)
                             : gameRef<int>(kVnFirstFighterBody + winner * kVnFighterStride + 0xB8);
        ac_ver_b::bonus(&bonus, hp, gameRef<int>(0x1C5108), gameRef<int>(0x1C4414));
    }
    // Feed both the native banner (0CDA64) and the one native score
    // addition (0CDB2C). AC's 42E3B9..42E415 has no AACC TECH row.
    gameRef<int>(0x3B40D8) = bonus.life;
    gameRef<int>(0x3B40D0) = bonus.time;
    gameRef<int>(0x3B40B8) = bonus.perfect;
    gameRef<int>(0x2E28E8) = 0;
    gameRef<int>(0x3B40DC) = bonus.total;
    return award ? 1 : 0;
}

const mbaa::CallSpec giantCalls[] = {
    {kReactionCalls, kReactionTarget, reaction},
    {kComboCalls, kComboTarget, comboClosed},
    {kHitCalls, kHitTarget, hit},
    {kScriptCalls, kHitTarget, scriptedHit},
    {kBonusCalls, kBonusTarget, roundBonus},
};

inline bool check(const BYTE* base) noexcept {
    return g666_shadow::check(base) && mbaa::checkCalls(base, giantCalls);
}

inline void install(BYTE*, std::vector<i18n::Hook>& hooks) {
    g666_shadow::install(hooks);
    mbaa::appendCalls(hooks, giantCalls);
}
} // namespace giant_attack
