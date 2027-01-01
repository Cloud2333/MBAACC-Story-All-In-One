#pragma once
// Boss Rush host adapter: route validation, Archetype: Earth challenger lifecycle, round rules, and Game Over dispatch.
#include "../giant_attack/host.h"
#include "../prebattle/load.h"
#include "../survival/host.h"

namespace rollback_host {
void observeLoad() noexcept;
}

inline namespace mbaacc {
// --- Constants & Route/Ownership Validation ---

// Boss Rush owns the normal eight rows. The native challenger reuses row 7.
// Validate the player, edition and route before and after the native handoff.
using RushPhase = boss_rush::Phase;
constexpr DWORD kRushIntrusion = 0x120C / 4;
constexpr DWORD kRushActor = 0x1230 / 4;
constexpr DWORD kRushGameOver = 0x092B60;
constexpr DWORD kIntroSetPattern = 0x0B6700;
constexpr DWORD kIntroSetFrame = 0x0B6890;
DWORD g_previousRushRounds = 0;
bool g_ownsRushRounds = false;
bool g_bossProgressDirty = false;

bool localRushSide(unsigned side) noexcept {
    return side < 2 && inBossRush() && offlineBattleContext() &&
           gameImage[kVnMenuInitFlag + 1] == side && battleWord(mbaa::rva::battle::kMode) == 0x10 &&
           !battleWord(mbaa::rva::battle::kRecording) && !isTeamReplayOwned() &&
           !g_tag.replay.browserOwned && !g_tag.replay.playbackOwned &&
           !g_resetArcadeRouteOnNextSelect;
}

bool retailRushRoute(unsigned side, unsigned actor) noexcept {
    const auto* r = arcadeRoute(side);
    if (r[1] != boss_rush::retailRouteCount || r[2] || r[kRushActor] != actor) {
        return false;
    }
    constexpr DWORD ids[] = {59, 58, 73, 72, 85, 32, 53, 16};
    constexpr DWORD stages[] = {9, 9, 22, 22, 44, 44, 44, 58};
    for (unsigned i = 0; i < _countof(ids); ++i) {
        const DWORD* row = r + 3 + 9 * i;
        const DWORD script = actor == boss_rush::shikiId && (!(i & 1u) || i == 7) ? 0 : ~0u;
        if (row[0] != ids[i] || row[4] != stages[i] || row[5] || row[6] || row[7] != script) {
            return false;
        }
    }
    return true;
}

bool ownsRushRun() noexcept {
    const auto side = g_bossRush.side;
    return g_bossRush.generation && localRushSide(side) &&
           arcadeFighter(side)[2] == g_bossRush.playerActor &&
           retailRushRoute(side, g_bossRush.playerActor);
}

DWORD& rushIntrusion(unsigned side) noexcept {
    return battleWord(kArcadeRouteOffset + kArcadeRouteStride * side + 0x120C);
}

int& rushHpCeiling() noexcept {
    return *reinterpret_cast<int*>(gameImage + 0x1C5108);
}

void resetBossRush() noexcept {
    if (g_bossRush.phase != RushPhase::Idle) {
        if (gameImage) {
            g_bossRush.restoreHpCeiling(rushHpCeiling());
            if (g_ownsRushRounds && battleWord(0x1BEF6C) == 2) {
                battleWord(0x1BEF6C) = g_previousRushRounds;
            }
            if (g_bossOwnsIntrusion && retailRushRoute(g_bossRush.side, g_bossRush.playerActor) &&
                rushIntrusion(g_bossRush.side) == 1) {
                rushIntrusion(g_bossRush.side) = 0;
            }
        }
        g_bossRush.reset();
    }
    g_ownsRushRounds = g_bossOwnsIntrusion = g_bossAbortPending = false;
    g_bossIntro.reset();
}

// --- Selection, Intrusion & Result Commit ---

void beginBossSelection() {
    g_bossAbortPending = false;
    boss_rush::ProgressStatus status;
    const auto saved = boss_rush::loadProgress(modDirectory, status);
    if (status == boss_rush::ProgressStatus::Malformed ||
        status == boss_rush::ProgressStatus::IoError) {
        logLine("Boss Rush: cannot read progress; preserving existing save\r\n");
    }
    g_bossProgress = boss_rush::promoteProgress(g_bossProgress, saved);
    if (g_bossProgressDirty) {
        g_bossProgressDirty = !boss_rush::saveProgress(modDirectory, g_bossProgress);
    }
    g_bossRush.beginSelection();
}

void bindBossSelection() noexcept {
    const unsigned side = gameImage[kVnMenuInitFlag + 1];
    if (!localRushSide(side)) {
        return;
    }
    const unsigned actor = arcadeFighter(side)[2];
    if (arcadeFighter(side)[0] || !retailRushRoute(side, actor) ||
        arcadeRoute(side)[0] >= boss_rush::retailRouteCount) {
        g_bossAbortPending = true;
        return;
    }
    // Native Continue can rebuild the table, including after choosing a different
    // actor. The accepted Continue is still a miss for this entire run.
    const bool retry = g_bossRush.regularMatchActive();
    if (retry && actor == g_bossRush.playerActor && side == g_bossRush.side) {
        return;
    }
    if (retry) {
        resetBossRush();
        g_bossRush.beginSelection();
    }
    if (g_bossRush.phase == RushPhase::Selecting &&
        g_bossRush.beginRun(side, actor, g_bossProgress) && retry) {
        g_bossRush.onContinueAccepted();
    }
}

bool earthEncounter() noexcept {
    if (!g_bossOwnsIntrusion || !ownsRushRun()) {
        return false;
    }
    const DWORD* r = arcadeRoute(g_bossRush.side);
    const auto* cpu = arcadeFighter(g_bossRush.side ^ 1u);
    // usesBArcCpu is the encounter latch in BossRushRun. The Steam registry
    // must keep P_ARC + P_ARC_D together, including their own CPFs and SE lists.
    return r[0] == boss_rush::gAkihaRouteIndex && r[kRushIntrusion] == 1 &&
           g_bossRush.usesBArcCpu(g_bossRush.side ^ 1u, cpu[2]) && cpu[0] == 1 && !cpu[1] &&
           cpu[5] == boss_rush::archetypeEarthStyle &&
           battleWord(kLoadedStage) == boss_rush::archetypeEarthStage &&
           gameImage[kStageMusic] == boss_rush::archetypeEarthBgm;
}

void checkBossStage() noexcept {
    if (g_bossRush.phase == RushPhase::RequestedEarth && !earthEncounter()) {
        logLine("Boss Rush: native challenger selection failed validation\r\n");
        g_bossAbortPending = true;
    }
}

bool earthResourcesReady() noexcept {
    constexpr DWORD type9 = 0x3D4E00 + boss_rush::archetypeEarthStyle * 0xA4;
    if (battleWord(type9 + 4) != 30000) {
        return false;
    }
    static constexpr struct {
        DWORD cue;
        const char* stem;
        size_t stemBytes;
    } kEarthCues[] = {
        {18u, "bgmme18", 8},
        {81u, "bgmme81", 8},
        {83u, "bgmme83", 8},
    };
    for (const auto& entry : kEarthCues) {
        const BYTE* row = gameImage + kBgmTable + entry.cue * 0x30;
        if (!*reinterpret_cast<const DWORD*>(row) ||
            _strnicmp(reinterpret_cast<const char*>(row + 16), entry.stem, entry.stemBytes)) {
            return false;
        }
    }
    // Same pack manager and override precedence as the native project probe.
    for (const char* path :
         {".\\data\\p_arc_9.txt", ".\\data\\p_arc_9_c.txt", ".\\data\\p_arc.ha6",
          ".\\data\\p_arc_0.ha6", ".\\data\\p_arc_9.ha6", ".\\data\\p_arc.cg", ".\\data\\p_arc.pat",
          ".\\data\\p_arc.pal", ".\\data\\p_arc_9.cpf", ".\\data\\p_arc_d_9.txt",
          ".\\data\\p_arc_d_9_c.txt", ".\\data\\p_arc_d.ha6", ".\\data\\p_arc_d.cg",
          ".\\data\\p_arc_d.pal", ".\\data\\p_arc_d.cpf", ".\\bg\\bg18.dat", ".\\bgm\\bgmme18.ogg",
          ".\\bgm\\bgmme81.ogg", ".\\bgm\\bgmme83.ogg"}) {
        if (!i18n::packFindTexHook(gameImage + 0x3D5EA4, nullptr, path)) {
            logLine("Boss Rush: missing challenger dependency, using ordinary clear\r\n");
            return false;
        }
    }
    return true;
}

void captureBossResult(unsigned winner, int result) noexcept {
    if (!ownsRushRun() || battleWord(kVnCurrentScreen) != 1) {
        return;
    }
    g_bossRush.onRoundResult(winner, result, g_bossRoundStamp);
}

int requestBossIntrusion() {
    if (!g_bossRush.regularMatchActive() || !ownsRushRun()) {
        return 0;
    }
    const unsigned side = g_bossRush.side;
    const auto* r = arcadeRoute(side);
    const auto* score = reinterpret_cast<const DWORD*>(gameImage + 0x1C07A8 + side * 0x30);
    boss_rush::IntrusionQuery q{};
    q.inBossRush = true;
    q.alreadyIntruded = g_bossOwnsIntrusion;
    q.routeIndex = r[0];
    q.routeCount = r[1];
    q.exFlag = r[2] != 0;
    q.actor = arcadeFighter(side)[2];
    q.missed = g_bossRush.missed;
    q.terminalHumanWin =
        g_bossRush.roundTerminal && g_bossRush.lastOutcome == boss_rush::Outcome::HumanWin &&
        g_bossRush.resultStamp == g_bossRoundStamp && gameImage[kVnBattleWinner] == side;
    q.scoreReachedTarget = score[1] != 0 && score[0] >= score[1];
    q.exitingOrReselecting = battleWord(kVnCurrentScreen) != 1 || g_bossAbortPending;
    q.nativeIntrusionFlag = r[kRushIntrusion];
    if (boss_rush::isRegularClear(q) && arcadeFighter(side ^ 1u)[2] == boss_rush::gAkihaId) {
        q.resourcesReady = earthResourcesReady();
    }
    if (!g_bossRush.tryRequestEarth(q, g_bossRoundStamp)) {
        return 0;
    }
    g_bossOwnsIntrusion = true;
    rushIntrusion(side) = 1;
    return 1; // C9 -> stock challenger controller -> screen 8 with index still 7.
}

void commitBossResult(DWORD screen) noexcept {
    if (!ownsRushRun()) {
        return;
    }
    if (g_bossRush.phase == RushPhase::FightingEarth && screen == 5 &&
        (!earthEncounter() || !g_bossRush.roundTerminal ||
         g_bossRush.resultStamp != g_bossRoundStamp)) {
        g_bossAbortPending = true;
        return;
    }
    if (g_bossRush.onMatchCommitted(screen)) {
        g_bossIntro.reset();
        g_bossRush.restoreHpCeiling(rushHpCeiling());
    }
}

// --- Match/Round Initialization & Native Hooks ---

void applyBossRoundRules() noexcept {
    if (!ownsRushRun()) {
        return;
    }
    auto& rounds = battleWord(0x1BEF6C);
    if (!g_ownsRushRounds || rounds != 2) {
        g_previousRushRounds = rounds;
    }
    g_ownsRushRounds = true;
    rounds = 2;
}

void __cdecl initLocalMatch() {
    if (online().ownsBattle()) {
        if (!online().battle().initializeMatch()) {
            online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
        }
    } else {
        applyBossRoundRules();
    }
    tagInitMatchHook();
    completePrebattleLoad();
    rollback_host::observeLoad();
}

void __cdecl initLocalRound() {
    if (online().ownsBattle()) {
        if (!online().battle().initializeRound()) {
            online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
        }
        return survivalRoundInitHook();
    }
    if (giant_attack::initRound()) {
        return;
    }
    if (!ownsRushRun()) {
        return survivalRoundInitHook();
    }
    g_bossIntro.reset();
    ++g_bossRoundStamp;
    const bool earth = earthEncounter();
    if (earth) {
        if (g_bossRush.phase == RushPhase::RequestedEarth) {
            g_bossRush.onEarthBattleEntered();
        }
        g_bossRush.applyEarthHpCeiling(rushHpCeiling());
    }
    g_bossRush.onRoundStarted();
    survivalRoundInitHook();
    if (!earth) {
        return;
    }
    const BYTE* body = tagFighterBody(g_bossRush.side ^ 1u);
    if (!body[-4] || body[1] != boss_rush::archetypeEarthId ||
        *reinterpret_cast<const WORD*>(body + 8) != boss_rush::archetypeEarthStyle) {
        g_bossAbortPending = true;
        return;
    }
    // The ordinary round initializer seeds 100% on round 1 and carries meter
    // thereafter. Both HP colors and the HUD use the saved global ceiling.
    if (!battleWord(0x1BC324)) {
        for (unsigned slot = 0; slot < 4; ++slot) {
            BYTE* b = tagFighterBody(slot);
            if (!b[-4]) {
                continue;
            }
            *reinterpret_cast<int*>(b + 0xB8) = *reinterpret_cast<int*>(b + 0xBC) =
                boss_rush::archetypeEarthHp;
            *reinterpret_cast<int*>(b + 0xDC) = 10000;
        }
    }
}

void __fastcall rushParticipation(DWORD actor, DWORD style) {
    if (!earthEncounter()) {
        reinterpret_cast<void(__fastcall*)(DWORD, DWORD)>(gameImage + 0x029310)(actor, style);
    }
}

void __fastcall rushStageVisit(DWORD stage) {
    if (!earthEncounter()) {
        reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0293F0)(stage);
    }
}

int __cdecl rushEventCheck() {
    return earthEncounter() ? 0 : reinterpret_cast<int(__cdecl*)()>(gameImage + 0x09F630)();
}

void __fastcall rushContinue(void* demo, void*, DWORD* finished) {
    if (battleWord(0x3B47A4) && ownsRushRun()) {
        g_bossRush.onContinueAccepted();
        g_bossIntro.reset();
    }
    reinterpret_cast<void(__thiscall*)(void*, DWORD*)>(gameImage + 0x093E20)(demo, finished);
}

// This replaces the existing 0CFCC4 call target, with no additional detour.
const bool* const rushBypass = &g_bossRush.damageBypassActive;

// --- Terminal Game Over & Exit Dispatch ---

void queueBossGameOver() noexcept {
    // The dialogue caller will release its own resources. Enter CWinDemo on
    // the next dispatch so its normal constructor and cleanup both run.
    battleWord(kVnCurrentScreen) = 5;
    gameImage[kVnMenuInitFlag] = 1;
}

void __fastcall setupLocalWinDemo(void* demo) {
    if (special::win_quotes::native::setup(demo)) {
        return;
    }
    if (!g_bossRush.forceGameOver || battleWord(kVnCurrentScreen) != 5 || !ownsRushRun() ||
        !g_bossRush.consumeGameOver()) {
        return survivalWinDemoSetupHook(demo);
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kRushGameOver)(demo);
    // 4921AB zeroed these pending Arcade accounting fields before dispatch.
    std::fill_n(reinterpret_cast<DWORD*>(gameImage + 0x3E9F04), 5, 0u);
    gameImage[kVnBattleWinner] = 0xFF; // skip 4922F6, including win voices and Continue
    if (g_bossOwnsIntrusion && rushIntrusion(g_bossRush.side) == 1) {
        rushIntrusion(g_bossRush.side) = 0xFF;
        g_bossOwnsIntrusion = false;
    }
    const BYTE* self = static_cast<const BYTE*>(demo);
    if (*reinterpret_cast<const DWORD*>(self + 0x40) != 2 ||
        *reinterpret_cast<const DWORD*>(self + 0x54) != 0x10 || battleWord(0x3B47B8) != 2) {
        g_bossAbortPending = true;
        return;
    }
    const auto progress = boss_rush::promoteProgress(g_bossProgress, g_bossRush.progressToSave);
    if (progress != g_bossProgress || g_bossProgressDirty) {
        g_bossProgress = progress;
        g_bossProgressDirty = !boss_rush::saveProgress(modDirectory, progress);
        if (g_bossProgressDirty) {
            logLine("Boss Rush: progress retained for this session only\r\n");
        }
    }
}

void dispatchBossExit(DWORD screen) noexcept {
    if (g_bossRush.phase == RushPhase::Idle) {
        return;
    }
    // Native 493FD8 -> 494120 finishes the presentation and requests screen
    // 0x0B. Divert only this owned transition, after CWinDemo cleanup.
    if (screen == 2 || screen == 25 || !inBossRush() || !offlineBattleContext() ||
        battleWord(mbaa::rva::battle::kMode) != 0x10 || battleWord(mbaa::rva::battle::kRecording) ||
        (g_bossRush.generation && gameImage[kVnMenuInitFlag + 1] != g_bossRush.side)) {
        resetBossRush();
        return;
    }
    if ((g_bossRush.phase == RushPhase::FightingEarth && !earthEncounter()) || g_bossAbortPending ||
        (screen == 0x0B && g_bossRush.onGameOverFinished())) {
        resetBossRush();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
    }
}
} // namespace mbaacc
