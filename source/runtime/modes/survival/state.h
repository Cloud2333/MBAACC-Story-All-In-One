#pragma once
// Isolated Survival Mode state machine, 31x3 AACC roster deck, and exact PS2 MBAA rules.
// Intentionally free of Windows/D3D/host-memory dependencies so offline unit tests can
// exercise every formula, shuffle invariant, and state transition directly.

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>

namespace survival {

// --- Constants & Roster/Stage Tables ---

constexpr int kMaxHp = 11400;
constexpr int kInitialCircuit = 10000;
constexpr int kMoonCount = 3;   // 0=Crescent, 1=Full, 2=Half
constexpr int kColorCount = 36; // 0..35
constexpr size_t kRosterCount = 31;
constexpr size_t kDeckSize = kRosterCount * kMoonCount; // 93 unique (char, moon) pairs

enum class Phase : unsigned {
    Idle = 0,
    Css = 1,
    Battle = 2,
    ResultDemo = 3,
    GameOver = 4,
};

// All 31 playable AACC characters (verified against MBAA.exe 0x1895F0 CSS grid and 0003.p rank_ch00XX).
constexpr std::array<uint32_t, kRosterCount> kPlayableRoster = {
    0,  1,  2,  3,  4,  5,  6,  7,  8,  9,
    10, 11, 12, 13, 14, 15, 17, 18, 19, 20,
    22, 23, 25, 28, 29, 30, 31, 33, 34, 35,
    51,
};

// All 76 playable stages across AACC (1..59, including restored 11/14/15/33) and
// extended MB / MBAC / Re-ACT / extra variant stages (68..84), matching common/base/bg/bglist.ini.
constexpr std::array<uint32_t, 76> kStagePool = {
     1,  2,  3,  4,  5,  6,  7,  8,  9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
    31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 48, 49, 50,
    51, 52, 53, 54, 55, 56, 57, 58, 59,
    68, 69, 70, 71, 72, 73, 74, 75, 76, 77,
    78, 79, 80, 81, 82, 83, 84,
};

// --- Native PS2/MBAA Rule Formulas ---

inline uint32_t bgmForStage(uint32_t stage) noexcept {
    // Variant stages 70..84 reuse their authentic MBAC/Re-ACT/extra track IDs
    // (matching commitExtendedStage in hook.cpp & VARIANT_STAGES in arcade_stages.py);
    // stages 1..59, 68 (bgmme15), and 69 (bgac28) map 1:1 in common/base/bgm/bgm.txt.
    static constexpr uint32_t kTracks70To84[] = {
        2, 3, 5, 9, 16, 17, 26, 1, 7, 12, 16, 18, 11, 15, 33
    };
    if (stage >= 70u && stage <= 84u) {
        return kTracks70To84[stage - 70u];
    }
    return stage;
}

inline int rosterIndex(uint32_t cid) noexcept {
    const auto it = std::lower_bound(kPlayableRoster.begin(), kPlayableRoster.end(), cid);
    return (it != kPlayableRoster.end() && *it == cid)
               ? static_cast<int>(it - kPlayableRoster.begin())
               : -1;
}

inline bool isPlayableChar(uint32_t cid) noexcept {
    return rosterIndex(cid) >= 0;
}

inline int maxCircuitForMoon(uint32_t moon) noexcept {
    // Verified in MBAA.exe: 0=Crescent (300%), 1=Full (300%), 2=Half (200%).
    return moon == 2u ? 20000 : 30000;
}

inline int difficultyForWins(uint32_t wins) noexcept {
    // Authentic PS2 MBAA Survival curve (0x09F8DA): min(wins / 5, 4).
    const uint32_t tier = wins / 5u;
    return tier > 4u ? 4 : static_cast<int>(tier);
}

inline int perfectBonusForWins(uint32_t winsBefore) noexcept {
    // Authentic MBAA.exe 0x0CC62A..0x0CC640: (min(stage / 2, 10) + 3) * 50.
    const int tier = (std::min)(static_cast<int>(winsBefore / 2u), 10);
    return (tier + 3) * 50;
}

inline uint64_t composeNativeScore64(uint32_t scoreHi, uint32_t lo0, uint32_t lo1) noexcept {
    // Exact MBAA.exe 0x0DB1FF..0x0DB220 & 0x0F7AFD formula: scoreHi * 100 + min(lo0 + lo1, 99).
    const auto sub = (std::min)(static_cast<int64_t>(lo0) + lo1, int64_t{99});
    return static_cast<uint64_t>(scoreHi) * 100ull + static_cast<uint64_t>(sub);
}

// --- Data Structures ---

struct DeckEntry {
    uint32_t charId = 0;
    uint32_t moon = 0;
};

struct OpponentSpec {
    uint32_t charId = 0;
    uint32_t moon = 0;
    uint32_t color = 0;
    uint32_t stage = 1;
    uint32_t bgm = 1;
};

struct RecoveryResult {
    int healGreen = 0;
    int healRed = 0;
    int nextHp = kMaxHp;
    int nextRedHp = kMaxHp;
};

// Exact native PS2 / MBAA.exe 0x0CDB66..0x0CDBBC post-win HP & RedHP recovery formula.
inline RecoveryResult computeNativeRecovery(int endHp, int endRedHp, int maxHp, int nativeTimeBonus,
                                            bool timerZero) noexcept {
    RecoveryResult out{};
    const int cap = maxHp > 0 ? maxHp : kMaxHp;
    const int hp = std::clamp(endHp, 1, cap);
    const int red = std::clamp(endRedHp, hp, cap);
    const int64_t tb = (std::max)(nativeTimeBonus, 0);
    const int64_t rawGreen = timerZero ? 1000 : (1000 + tb * 6);
    const int64_t rawRed = rawGreen / 2;
    out.nextRedHp = static_cast<int>((std::min)(static_cast<int64_t>(cap), red + rawRed));
    out.nextHp = static_cast<int>((std::min)(static_cast<int64_t>(out.nextRedHp), hp + rawGreen));
    out.healRed = out.nextRedHp - red;
    out.healGreen = out.nextHp - hp;
    return out;
}

struct FinalSummary {
    uint32_t characterId = 7;
    uint32_t moon = 0;
    uint32_t color = 0;
    uint32_t wins = 0;
    uint64_t score64 = 0;
    uint32_t maxComboHits = 0;
    uint32_t maxDamage = 0;
    uint32_t timeFrames = 0;
    char timestamp[32]{};
};

// --- Session State Machine ---

class Session {
  public:
    Phase phase = Phase::Idle;
    uint32_t side = 0;

    // Player selection
    uint32_t playerChar = 7;
    uint32_t playerMoon = 0;
    uint32_t playerColor = 0;

    // Live run progress (score/maxCombo/maxDamage are owned natively by MBAA.exe 0x5BF014..54!)
    uint32_t wins = 0;
    uint32_t totalFrames = 0;
    int carriedHp = kMaxHp;
    int carriedRedHp = kMaxHp;
    int carriedCircuit = kInitialCircuit;

    // Per-match state
    bool battleDraw = false;
    bool koRecoveryApplied = false;
    OpponentSpec currentOpponent{};
    uint32_t lastStage = 0xFFFFFFFFu;
    FinalSummary finalSummary{};

    void reset() noexcept {
        phase = Phase::Idle;
        side = 0;
        playerChar = 7;
        playerMoon = 0;
        playerColor = 0;
        wins = 0;
        totalFrames = 0;
        carriedHp = kMaxHp;
        carriedRedHp = kMaxHp;
        carriedCircuit = kInitialCircuit;
        battleDraw = false;
        koRecoveryApplied = false;
        currentOpponent = {};
        lastStage = 0xFFFFFFFFu;
        finalSummary = {};
        deckCursor_ = kDeckSize;
        lastDealtChar_ = 0xFFFFFFFFu;
        stageCursor_ = kStagePool.size();
    }

    bool isActive() const noexcept {
        return phase != Phase::Idle;
    }

    bool isCssActive() const noexcept {
        return phase == Phase::Css;
    }

    bool isBattleActive() const noexcept {
        return phase == Phase::Battle;
    }

    bool isResultDemoActive() const noexcept {
        return phase == Phase::ResultDemo;
    }

    bool isGameOverActive() const noexcept {
        return phase == Phase::GameOver;
    }

    void beginCss(uint32_t playerSide) noexcept {
        reset();
        side = playerSide & 1u;
        phase = Phase::Css;
    }

    OpponentSpec beginRun(uint32_t playerSide, uint32_t cid, uint32_t moon, uint32_t color,
                          uint32_t seed) noexcept {
        reset();
        side = playerSide & 1u;
        playerChar = isPlayableChar(cid) ? cid : 7u;
        playerMoon = moon < static_cast<uint32_t>(kMoonCount) ? moon : 0u;
        playerColor = color % static_cast<uint32_t>(kColorCount);
        rng_ = seed ? seed : 0x5A17C3E9u;
        phase = Phase::Battle;
        carriedCircuit = (std::min)(kInitialCircuit, maxCircuitForMoon(playerMoon));
        currentOpponent = dealNextOpponent();
        return currentOpponent;
    }

    void onMatchStart() noexcept {
        battleDraw = false;
        koRecoveryApplied = false;
    }

    // Called during post-KO WinBanner or CommitFight to record recovered HP/RedHP/Circuit.
    RecoveryResult applyWinRecovery(int endHp, int endRedHp, int maxHp, int endCircuit,
                                    int nativeTimeBonus, bool timerZero) noexcept {
        const auto rec = computeNativeRecovery(endHp, endRedHp, maxHp, nativeTimeBonus, timerZero);
        carriedHp = rec.nextHp;
        carriedRedHp = rec.nextRedHp;
        carriedCircuit = std::clamp(endCircuit, 0, maxCircuitForMoon(playerMoon));
        koRecoveryApplied = true;
        return rec;
    }

    OpponentSpec advanceAfterWin(uint32_t elapsedFrames) noexcept {
        ++wins;
        totalFrames += elapsedFrames;
        koRecoveryApplied = false;
        battleDraw = false;
        currentOpponent = dealNextOpponent();
        return currentOpponent;
    }

    void enterResultDemo(uint32_t elapsedFrames, uint64_t nativeScore64, uint32_t maxComboHits,
                         uint32_t maxDamage) noexcept {
        totalFrames += elapsedFrames;
        finalSummary.characterId = playerChar;
        finalSummary.moon = playerMoon;
        finalSummary.color = playerColor;
        finalSummary.wins = wins;
        finalSummary.score64 = nativeScore64;
        finalSummary.maxComboHits = maxComboHits;
        finalSummary.maxDamage = maxDamage;
        finalSummary.timeFrames = totalFrames;
        phase = Phase::ResultDemo;
    }

    int currentDifficulty() const noexcept {
        return difficultyForWins(wins);
    }

    OpponentSpec dealNextOpponent() noexcept {
        if (deckCursor_ >= kDeckSize) {
            refillAndShuffleDeck();
        }
        // Every 31-fight block contains all 31 characters uniquely, so deck_[cursor + 1]
        // is guaranteed distinct whenever another slot remains in the block.
        const size_t blockEnd = ((deckCursor_ / kRosterCount) + 1u) * kRosterCount;
        if (deck_[deckCursor_].charId == lastDealtChar_ && deckCursor_ + 1 < blockEnd &&
            deckCursor_ + 1 < kDeckSize) {
            std::swap(deck_[deckCursor_], deck_[deckCursor_ + 1]);
        }
        const DeckEntry entry = deck_[deckCursor_++];
        lastDealtChar_ = entry.charId;

        OpponentSpec spec{};
        spec.charId = entry.charId;
        spec.moon = entry.moon;

        // Avoid identical palette in mirror matches.
        uint32_t color = nextRand() % static_cast<uint32_t>(kColorCount);
        if (spec.charId == playerChar && color == playerColor) {
            color = (color + 1u + (nextRand() % static_cast<uint32_t>(kColorCount - 1))) %
                    static_cast<uint32_t>(kColorCount);
        }
        spec.color = color;

        // Draw next stage from the shuffled 76-stage all-edition pool (AACC + MB + MBAC + Re-ACT + extra),
        // preventing consecutive duplicate stages even across deck refills.
        const uint32_t stage = dealNextStage();
        spec.stage = stage;
        spec.bgm = bgmForStage(stage);
        lastStage = stage;
        return spec;
    }

  private:
    std::array<DeckEntry, kDeckSize> deck_{};
    size_t deckCursor_ = kDeckSize;
    uint32_t lastDealtChar_ = 0xFFFFFFFFu;
    std::array<uint32_t, kStagePool.size()> stageDeck_{};
    size_t stageCursor_ = kStagePool.size();
    uint32_t rng_ = 0x5A17C3E9u;

    uint32_t dealNextStage() noexcept {
        if (stageCursor_ >= stageDeck_.size()) {
            stageDeck_ = kStagePool;
            for (size_t i = stageDeck_.size() - 1; i > 0; --i) {
                const size_t j = nextRand() % (i + 1u);
                std::swap(stageDeck_[i], stageDeck_[j]);
            }
            stageCursor_ = 0;
        }
        if (stageDeck_[stageCursor_] == lastStage && stageCursor_ + 1 < stageDeck_.size()) {
            std::swap(stageDeck_[stageCursor_], stageDeck_[stageCursor_ + 1]);
        }
        return stageDeck_[stageCursor_++];
    }

    uint32_t nextRand() noexcept {
        uint32_t x = rng_;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        rng_ = x ? x : 0x5A17C3E9u;
        return rng_;
    }

    void refillAndShuffleDeck() noexcept {
        // 3-block Latin-permuted 31x3 deck:
        //   - Each 31-fight block contains all 31 playable AACC characters exactly once (random order).
        //   - Across the 3 blocks (93 fights), each character appears in all 3 Moon Styles (C/F/H)
        //     in an independent random permutation, covering all 93 unique (char, moon) matchups.
        std::array<std::array<uint32_t, kMoonCount>, kRosterCount> moonPerm{};
        for (size_t i = 0; i < kRosterCount; ++i) {
            moonPerm[i] = {0u, 1u, 2u};
            for (size_t m = kMoonCount - 1; m > 0; --m) {
                std::swap(moonPerm[i][m], moonPerm[i][nextRand() % (m + 1u)]);
            }
        }
        for (size_t blk = 0; blk < static_cast<size_t>(kMoonCount); ++blk) {
            const size_t base = blk * kRosterCount;
            for (size_t i = 0; i < kRosterCount; ++i) {
                deck_[base + i] = {kPlayableRoster[i], moonPerm[i][blk]};
            }
            for (size_t i = kRosterCount - 1; i > 0; --i) {
                const size_t j = nextRand() % (i + 1u);
                std::swap(deck_[base + i], deck_[base + j]);
            }
        }
        deckCursor_ = 0;
    }
};

} // namespace survival
