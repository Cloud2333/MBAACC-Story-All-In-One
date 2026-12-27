#pragma once

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace boss_rush {

constexpr int edition = 3;
constexpr unsigned shikiId = 7;
constexpr unsigned gAkihaId = 16;
constexpr unsigned ryougiId = 33;
constexpr char action[] = "ARCADE_BOSS_RUSH";

constexpr unsigned archetypeEarthId = 51;
constexpr int archetypeEarthStyle = 9;
constexpr uint32_t archetypeEarthStage = 18;
constexpr uint8_t archetypeEarthBgm = 18;
constexpr int archetypeEarthHp = 11000;
constexpr uint32_t gAkihaStage = 58;
constexpr uint32_t gAkihaRouteIndex = 7;
constexpr uint32_t retailRouteCount = 8;

inline int cpuStyle(unsigned actor) {
    switch (actor) {
    case 53: return 8;
    case gAkihaId: case 58: case 59: case 72: case 73: case 85: return 9;
    default: return -1;
    }
}

inline std::string_view opening(unsigned actor) {
    // SLPM-55184 opening selector at 0x29D5C0.
    switch (actor) {
    case shikiId: return "shiki_boss_start.txt";
    // The PS2 opening with Ryougi is triggered by either Neco fighter.
    case 20: case 25: return "boss_rash_start02.txt";
    case 0: case 1: case 2: case 3: case 4: case 5: case 6: case 8:
    case 14: case 17: case 18: case 19: case 22: case 29: case 30:
    case ryougiId: case 34: case 35: case 51: return "boss_rash_start00.txt";
    default: return "boss_rash_start01.txt";
    }
}

inline std::string_view script(std::string_view leaf, unsigned player) {
    const auto endsWith = [&](std::string_view suffix) {
        return leaf.size() >= suffix.size() && leaf.substr(leaf.size() - suffix.size()) == suffix;
    };
    if (endsWith("_table.txt"))
        return player == shikiId ? "shiki_boss_table.txt" : "boss_rash_table.txt";
    if (endsWith("_start.txt"))
        return opening(player);
    if (player != shikiId) return {};
    if (endsWith("_ending.txt"))
        return "shiki_boss_end.txt";
    if (leaf.substr(0, 7) == "shikiex") leaf.remove_prefix(7);
    else if (leaf.substr(0, 5) == "shiki") leaf.remove_prefix(5);
    else return {};
    if (leaf == "01.txt") return "shiki_boss_rash01.txt";
    if (leaf == "03.txt") return "shiki_boss_rash03.txt";
    if (leaf == "05.txt") return "shiki_boss_rash05.txt";
    if (leaf == "07.txt") return "shiki_boss_rash07.txt";
    if (leaf == "08.txt") return "shiki_boss_rash08.txt";
    return {};
}

enum class Progress : uint8_t { ShikiFirst = 0, RyougiBonus = 1, Open = 2 };

constexpr Progress promoteProgress(Progress current, Progress target) noexcept {
    return target > current && target <= Progress::Open ? target : current;
}

// v1 is one ASCII digit. Accept a single LF or CRLF from a text editor.
enum class ProgressStatus { Missing, Valid, Malformed, IoError };

namespace progress_detail {

inline std::mutex fileMutex;
using File = std::unique_ptr<void, decltype(&CloseHandle)>;

inline std::filesystem::path pathFor(const std::filesystem::path& modDir) {
    return modDir / L"Saves" / L"boss_rush_progress.v1";
}

// Hold the validated bytes stable while preparing the sibling file.
inline ProgressStatus read(const std::filesystem::path& path, File& file, Progress& value) noexcept {
    HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                           FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
            ? ProgressStatus::Missing : ProgressStatus::IoError;
    }
    file.reset(h);
    char data[4]{};
    DWORD length = 0;
    if (!ReadFile(h, data, sizeof(data), &length, nullptr)) return ProgressStatus::IoError;
    if (data[0] < '0' || data[0] > '2' ||
        !(length == 1 || (length == 2 && data[1] == '\n') ||
          (length == 3 && data[1] == '\r' && data[2] == '\n')))
        return ProgressStatus::Malformed;
    value = static_cast<Progress>(data[0] - '0');
    return ProgressStatus::Valid;
}

inline bool write(const std::filesystem::path& path, Progress value, File& current) {
    static uint32_t serial = 0; // under fileMutex
    const auto prefix = path.native() + L"." + std::to_wstring(GetCurrentProcessId()) + L".";
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const auto tmp = prefix + std::to_wstring(serial++) + L".tmp";
        HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            return false;
        }
        const char digit = static_cast<char>('0' + static_cast<int>(value));
        DWORD written = 0;
        const bool ok = WriteFile(h, &digit, 1, &written, nullptr) && written == 1 && FlushFileBuffers(h);
        const BOOL closed = CloseHandle(h);
        // A file that appeared after Missing has never been validated.
        const DWORD flags = current ? MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH
                                    : MOVEFILE_WRITE_THROUGH;
        current.reset(); // MoveFileExW requires the old destination to be closed.
        if (ok && closed && MoveFileExW(tmp.c_str(), path.c_str(), flags)) return true;
        DeleteFileW(tmp.c_str());
        return false;
    }
    return false;
}

} // namespace progress_detail

inline Progress loadProgress(const std::filesystem::path& modDir, ProgressStatus& status) noexcept {
    status = ProgressStatus::IoError;
    Progress value = Progress::ShikiFirst;
    try {
        if (modDir.empty()) return value;
        const std::lock_guard<std::mutex> lock(progress_detail::fileMutex);
        progress_detail::File file(nullptr, &CloseHandle);
        status = progress_detail::read(progress_detail::pathFor(modDir), file, value);
    } catch (...) {
        return Progress::ShikiFirst;
    }
    return value;
}

// Call outside combat. A failed save leaves the in-session promotion intact.
inline bool saveProgress(const std::filesystem::path& modDir, Progress p) noexcept {
    if (modDir.empty() || p > Progress::Open) return false;
    try {
        const std::lock_guard<std::mutex> lock(progress_detail::fileMutex);
        const auto path = progress_detail::pathFor(modDir);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
        // Exclude another process across the read/close/rename gap without risking
        // a permanent stale .lock file if the process crashes or loses power.
        const auto reservation = path.native() + L".lock";
        HANDLE writer = CreateFileW(reservation.c_str(), GENERIC_WRITE,
                                    FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                    nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_TEMPORARY, nullptr);
        if (writer == INVALID_HANDLE_VALUE) return false;
        const progress_detail::File guard(writer, &CloseHandle);
        OVERLAPPED ov{};
        if (!LockFileEx(writer, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, 1, 0, &ov))
            return false;
        struct UnlockGuard {
            HANDLE h;
            ~UnlockGuard() { OVERLAPPED u{}; UnlockFileEx(h, 0, 1, 0, &u); }
        } unlock{writer};
        progress_detail::File file(nullptr, &CloseHandle);
        Progress current{};
        const auto status = progress_detail::read(path, file, current);
        if (status == ProgressStatus::Valid && p <= current) return p == current;
        if (status != ProgressStatus::Valid && status != ProgressStatus::Missing) return false;
        return progress_detail::write(path, p, file);
    } catch (...) {
        return false;
    }
}

struct IntrusionQuery {
    bool inBossRush = false;
    bool alreadyIntruded = false;
    uint32_t routeIndex = 0;
    uint32_t routeCount = 0;
    bool exFlag = false;
    unsigned actor = 0;
    Progress progressAtStart = Progress::ShikiFirst;
    bool missed = false;
    bool terminalHumanWin = false;
    bool scoreReachedTarget = false;
    bool exitingOrReselecting = false;
    bool resourcesReady = false;
    uint32_t nativeIntrusionFlag = 0;
};

// A missing bonus asset must still allow an ordinary eighth victory.
constexpr bool isRegularClear(const IntrusionQuery& q) noexcept {
    return q.inBossRush && !q.alreadyIntruded && q.routeIndex == gAkihaRouteIndex &&
           q.routeCount == retailRouteCount && !q.exFlag && q.terminalHumanWin &&
           q.scoreReachedTarget && !q.exitingOrReselecting && q.nativeIntrusionFlag == 0;
}

// SLPM_551.84 1C9738..1CA720. Ryougi's exception bypasses only the miss test.
constexpr bool shouldTriggerArchetypeEarth(const IntrusionQuery& q) noexcept {
    return isRegularClear(q) && q.resourcesReady && q.actor != archetypeEarthId &&
           !(q.actor == shikiId && q.progressAtStart == Progress::ShikiFirst) &&
           ((q.actor == ryougiId && q.progressAtStart == Progress::RyougiBonus) || !q.missed);
}

enum class Phase : uint8_t {
    Idle, Selecting, Regular, RequestedEarth, FightingEarth, TerminalGameOver, ReturningToMenu
};
enum class Outcome : uint8_t { None, HumanWin, CpuWin, DrawAsLoss };

// One owner on the game thread. The adapter validates native mode, local human,
// route signature and ownership before dispatch, and restores owned fields on exit.
struct BossRushRun {
    Phase phase = Phase::Idle;
    uint32_t generation = 0;
    uint32_t side = 0;
    unsigned playerActor = 0;
    Progress progressAtStart = Progress::ShikiFirst;
    Progress progressToSave = Progress::ShikiFirst;
    bool missed = false;
    bool roundTerminal = false;
    Outcome lastOutcome = Outcome::None;
    uint32_t resultStamp = 0;
    bool rewardCredit = false;
    int savedHpCeiling = 0;
    bool hpCeilingSaved = false;
    bool damageBypassActive = false; // plain byte for the existing 0CFCC4 stub
    bool forceGameOver = false;
    bool bArcCpuActive = false;
    bool shikiEndingPending = false;

    // Restore the caller-owned ceiling before reset on both completion and abort.
    void reset() noexcept { *this = {}; }

    bool beginSelection() noexcept {
        if (phase != Phase::Idle) return false;
        phase = Phase::Selecting;
        return true;
    }

    bool beginRun(uint32_t humanSide, unsigned actor, Progress savedProgress) noexcept {
        if ((phase != Phase::Idle && phase != Phase::Selecting) ||
            humanSide > 1 || savedProgress > Progress::Open) return false;
        static std::atomic<uint32_t> serial{0};
        do { generation = ++serial; } while (!generation);
        side = humanSide;
        playerActor = actor;
        progressAtStart = progressToSave = savedProgress;
        phase = Phase::Regular;
        return true;
    }

    bool regularMatchActive() const noexcept {
        return phase == Phase::Regular && !ordinaryClearPending && !shikiEndingPending;
    }

    void onRoundStarted() noexcept {
        if (!inBattle()) return;
        resultSeen = roundTerminal = false;
        lastOutcome = Outcome::None;
        resultStamp = 0;
    }

    // Capture the first 0CDCBA result before the engine substitutes a CPU win
    // for a sudden-death draw. Stamp identifies this run, match and round.
    void onRoundResult(unsigned rawWinner, int nativeResult, uint32_t stamp) noexcept {
        if (!inBattle() || roundTerminal || (resultSeen && resultStamp == stamp)) return;
        resultSeen = true;
        resultStamp = stamp;
        if (rawWinner == 0xFF || rawWinner == (side ^ 1u)) missed = true;
        if (rawWinner == 0xFF && nativeResult == -1)
            lastOutcome = Outcome::DrawAsLoss;
        else if (rawWinner < 2 && nativeResult == 1)
            lastOutcome = rawWinner == side ? Outcome::HumanWin : Outcome::CpuWin;
        roundTerminal = lastOutcome != Outcome::None;
    }

    void onContinueAccepted() noexcept {
        if (!regularMatchActive()) return;
        missed = true;
        onRoundStarted();
    }

    // Call on every regular qualification probe, including ineligible players.
    // The live winner/score must agree with the captured result. Only the single
    // successful caller may set the native intrusion flag and return 1 at 0CDE5D.
    bool tryRequestEarth(IntrusionQuery q, uint32_t stamp) {
        static std::mutex requestMutex;
        const std::lock_guard<std::mutex> lock(requestMutex);
        if (phase != Phase::Regular || !roundTerminal || resultStamp != stamp ||
            lastOutcome != Outcome::HumanWin || q.actor != playerActor || !isRegularClear(q))
            return false;
        // The save snapshot is immutable. A live miss can only add to the latch.
        q.progressAtStart = progressAtStart;
        missed = missed || q.missed;
        q.missed = missed;
        roundTerminal = false; // consume this final result on either route
        if (!shouldTriggerArchetypeEarth(q)) {
            ordinaryClearPending = true;
            return false;
        }
        phase = Phase::RequestedEarth;
        return true;
    }

    // Called after the native commit. Screen 8 loads the challenger on the
    // same 7/8 row. Screen 5 is the only result handoff to CWinDemo.
    bool onMatchCommitted(uint32_t nextScreen) noexcept {
        if (phase == Phase::RequestedEarth) {
            if (nextScreen != 8 || bArcCpuActive) return false;
            bArcCpuActive = true;
            return true;
        }
        if (nextScreen != 5) return false;
        if (phase == Phase::FightingEarth && roundTerminal) {
            rewardCredit = lastOutcome == Outcome::HumanWin && !missed;
            if (rewardCredit) progressToSave = Progress::Open;
            else if (playerActor == ryougiId)
                progressToSave = promoteProgress(progressToSave, Progress::RyougiBonus);
            roundTerminal = false;
            if (playerActor == shikiId && lastOutcome == Outcome::HumanWin) {
                // Let Shiki's victory advance route index 7 -> 8 natively so his
                // Boss Rush ending still plays after defeating Archetype: Earth,
                // then transition to GAME OVER once the ending completes.
                phase = Phase::Regular;
                damageBypassActive = bArcCpuActive = false;
                shikiEndingPending = true;
                return true;
            }
            enterGameOver();
            return true;
        }
        if (phase != Phase::Regular) return false;
        roundTerminal = false; // a late probe cannot reuse an earlier match's win
        if (!ordinaryClearPending) return false;
        ordinaryClearPending = false;
        if (playerActor == shikiId) {
            shikiEndingPending = true; // let the native epilogue run first
        } else {
            if (playerActor == ryougiId)
                progressToSave = promoteProgress(progressAtStart, Progress::RyougiBonus);
            enterGameOver();
        }
        return true;
    }

    bool usesBArcCpu(uint32_t port, unsigned actor) const noexcept {
        return bArcCpuActive && port == (side ^ 1u) && actor == archetypeEarthId;
    }

    // Only after the adapter confirms the native CPU, style, stage and cue.
    bool onEarthBattleEntered() noexcept {
        if (phase != Phase::RequestedEarth || !bArcCpuActive) return false;
        phase = Phase::FightingEarth;
        damageBypassActive = true;
        onRoundStarted();
        return true;
    }

    void applyEarthHpCeiling(int& ceiling) noexcept {
        if (phase != Phase::FightingEarth) return;
        if (!hpCeilingSaved) {
            savedHpCeiling = ceiling;
            hpCeilingSaved = true;
        }
        ceiling = archetypeEarthHp;
    }

    void restoreHpCeiling(int& ceiling) noexcept {
        if (!hpCeilingSaved) return;
        ceiling = savedHpCeiling;
        savedHpCeiling = 0;
        hpCeilingSaved = false;
    }

    // Supply the original completion code only on ending screen 9, phase 1.
    bool onShikiEndingFinished(int result) noexcept {
        if (!shikiEndingPending || (result != 0xFF && result != 0x100)) return false;
        progressToSave = promoteProgress(progressToSave, Progress::RyougiBonus);
        enterGameOver();
        return true;
    }

    bool onShikiEndingLoadFailed() noexcept {
        if (!shikiEndingPending) return false;
        enterGameOver();
        return true;
    }

    bool consumeGameOver() noexcept {
        if (phase != Phase::TerminalGameOver || !forceGameOver) return false;
        forceGameOver = false; // dispatch 492B60 exactly once
        return true;
    }

    bool onGameOverFinished() noexcept {
        if (phase != Phase::TerminalGameOver || forceGameOver) return false;
        phase = Phase::ReturningToMenu; // the adapter may now return to screen 0x19
        return true;
    }

private:
    bool resultSeen = false;
    bool ordinaryClearPending = false;

    bool inBattle() const noexcept {
        return phase == Phase::FightingEarth || regularMatchActive();
    }

    void enterGameOver() noexcept {
        phase = Phase::TerminalGameOver;
        shikiEndingPending = damageBypassActive = bArcCpuActive = false;
        forceGameOver = true;
    }
};

// Rebuild this view from the live encounter at each callback. The adapter
// checks local/non-replay ownership, active opposing bodies and no intrusion.
// encounterStage is the row value, even while dialogue keeps stage 44 loaded.
struct GAkihaIntroContext {
    const BossRushRun& run;
    uint32_t side;
    uint32_t routeIndex;
    uint32_t routeCount;
    uint32_t encounterStage;
    uint32_t roundIndex;
    unsigned opponent;
    int scriptFlag;
    uint32_t runGeneration = run.generation; // snapshot even when the owner object is reused

    bool eligible() const noexcept {
        return run.regularMatchActive() && runGeneration != 0 && runGeneration == run.generation &&
               side == run.side && run.playerActor == shikiId && opponent == gAkihaId &&
               routeIndex == gAkihaRouteIndex && routeCount == retailRouteCount &&
               encounterStage == gAkihaStage && roundIndex == 0 && scriptFlag == 0;
    }
};

enum class IntroPhase : uint8_t { Idle, Loaded, AwaitingResume, IntroReady, Consumed };

struct GAkihaIntroState {
    IntroPhase phase = IntroPhase::Idle;
    uint32_t runGeneration = 0;
    uint32_t side = 0;

    // Reset on retry, new round, reselect, abort or lost ownership. A second
    // curtain open after a manual intro skip is still the same round.
    void reset() noexcept { *this = {}; }

    bool onDialogueLoaded(const GAkihaIntroContext& c, bool loaded) noexcept {
        if (!loaded || !c.eligible()) {
            reset();
            return false;
        }
        if (phase != IntroPhase::Idle && matches(c)) return false;
        runGeneration = c.runGeneration;
        side = c.side;
        phase = IntroPhase::Loaded;
        return true;
    }

    bool onDialogueResult(const GAkihaIntroContext& c, int result) noexcept {
        if (!matches(c) || phase != IntroPhase::Loaded || (result != 0xFF && result != 0x100))
            return false;
        phase = IntroPhase::AwaitingResume;
        return true;
    }

    // At 0CB92D, after restoring BG58 and before the native update. The
    // callback validates and initializes BOTH PAT 50s, rolling back on failure.
    template<class InitBoth>
    bool onResume(const GAkihaIntroContext& c, uint32_t nativeState, bool stage58Ready,
                  InitBoth initBoth) noexcept {
        if (initializing || !matches(c) || phase != IntroPhase::AwaitingResume) return false;
        if (nativeState != 0x64 || !stage58Ready) {
            reset();
            return false;
        }
        // Native PAT setup can re-enter a wrapper or cancel this encounter.
        initializing = true;
        const bool ready = initBoth();
        initializing = false;
        if (phase != IntroPhase::AwaitingResume || !matches(c)) return false;
        if (!ready) {
            reset();
            return false;
        }
        phase = IntroPhase::IntroReady;
        return true;
    }

    // Only at 0CB9DD. True means write state 1 and return. False means call
    // 0CB1C0 unchanged, including normal completion (1) and skip (1->65->64).
    bool consumeIntro(const GAkihaIntroContext& c, uint32_t nativeState, bool unfinished) noexcept {
        if (!matches(c) || phase != IntroPhase::IntroReady) return false;
        phase = IntroPhase::Consumed;
        return nativeState == 0x64 && unfinished;
    }

private:
    bool initializing = false;

    bool matches(const GAkihaIntroContext& c) noexcept {
        if (runGeneration == c.runGeneration && side == c.side && c.eligible()) return true;
        reset();
        return false;
    }
};

} // namespace boss_rush
