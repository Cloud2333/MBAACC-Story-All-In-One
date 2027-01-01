#pragma once
// Pure C++17 TAG BATTLE (2v2 AACC-adapted) state machine, four-Moon transfer math,
// solo roster, pattern tables and custom binding definitions.
// Strictly isolated: zero Win32, Direct3D, or host-memory dependencies (unit-testable offline).

#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include "../../contracts/fighters.h"

namespace tag {
// ---------------------------------------------------------------------------
// Contracts Re-exports, Constants & Tag Patterns
// ---------------------------------------------------------------------------
using fighters::charBitmask;
using fighters::defaultMoonForChar;
using fighters::displayIndexToRawMoon;
using fighters::FighterPick;
using fighters::inCharMask;
using fighters::isAllowedMoonForChar;
using fighters::isDisallowedDuoChar;
using fighters::isGiantBossChar;
using fighters::isRandomEligibleChar;
using fighters::isTagPlayableChar;
using fighters::kColorCount;
using fighters::kDisplayMoonCount;
using fighters::kEclipseRawMoon;
using fighters::kMoonCount;
using fighters::kSoloRandomRoster;
using fighters::kTagTeamBossGrid;
using fighters::kVsBossGrid;
using fighters::moonDisplayIndex;
using fighters::moonShortLetter;
using fighters::resolveFourWayColors;
using fighters::shortHudLabel;
using fighters::validCommittedSoloSlots;
constexpr int kStockMaxHp = 11400;
constexpr int kTagMaxHp = 9120; // 0.80x stock MaxHP -> 18,240 team HP (balanced for AACC 3-Moon)
constexpr int kTagCooldownFrames =
    120; // native 0x004BD40B resets tagState=0 when timer > 120 (121f)
constexpr int kForcedKoSettleBeat =
    18; // natural beat after KO'd fighter completely settles on floor
constexpr int kForcedKoMaxWaitFrames =
    180; // 3s hard failsafe if exotic KO never signals ground settle
constexpr int kRetreatFailsafeFrames = 65;

// 6 AA/AACC newcomers whose TAG-only PAT 990 (交代登場) & PAT 991 (交代退避) are synthesized into TAG-scoped HA6.
constexpr std::array<uint32_t, 6> kNewcomerChars = {19, 29, 30, 31, 33, 51};

constexpr uint32_t kSynthesizedTagInPat = 990;
constexpr uint32_t kSynthesizedTagOutPat = 991;

inline constexpr uint64_t kNewcomerMask = charBitmask(kNewcomerChars);

constexpr bool isNewcomerChar(uint32_t cid) noexcept {
    return inCharMask(kNewcomerMask, cid);
}

struct TagPatternPair {
    uint32_t tagIn;
    uint32_t tagOut;
};

// Steam 0002.p: 15 veterans use 241/242 (including the TAG Hisui overlay).
// Seven veterans use distinct pairs from their HA6 titles.
constexpr TagPatternPair tagPatternsForChar(uint32_t cid) noexcept {
    if (isGiantBossChar(cid) || isNewcomerChar(cid)) {
        return {kSynthesizedTagInPat, kSynthesizedTagOutPat};
    }
    switch (cid) {
    case 1:
        return {235, 236}; // ARC (交代退出)
    case 2:
        return {243, 244}; // CIEL
    case 3:
        return {177, 178}; // AKIHA
    case 6:
        return {188, 189}; // KOHAKU
    case 10:
        return {244, 245}; // NERO
    case 12:
        return {197, 198}; // WARC
    case 22:
        return {240, 241}; // AOKO
    default:
        return {241, 242};
    }
}

// Native cooldown ends when the timer exceeds the threshold, including frame zero.
constexpr uint32_t kCooldownTicks = kTagCooldownFrames + 1u;

constexpr std::string_view cooldownLabel(uint32_t timer) noexcept {
    const uint32_t left = kCooldownTicks - (std::min)(timer, kCooldownTicks - 1u);
    using namespace std::string_view_literals;
    constexpr uint32_t fps = 60;
    return left > 2 * fps ? "3S"sv : left > fps ? "2S"sv : "1S"sv;
}

// ---------------------------------------------------------------------------
// Bindings & Match Configuration
// ---------------------------------------------------------------------------

enum class Matchup : uint32_t {
    P1VsCpu = 0,
    P1VsP2 = 1,
    CpuVsCpu = 2,
};

enum class TagBindKind : uint32_t {
    PresetBC = 0,  // B+C (default: zero collision across all AACC 3-Moon mechanics)
    PresetCD = 1,  // C+D
    PresetDE = 2,  // D+E
    Preset22D = 3, // 22D (Classic MBAC Ver.B)
    PresetQA = 4,  // E (Quick Action dedicated)
    PresetFN1 = 5, // FN1 controller button
    PresetFN2 = 6, // FN2 controller button
    CustomKey = 7, // Any captured DirectInput keyboard DIK scan code
    CustomPad = 8, // Any captured DirectInput joystick button index (0..31)
};

constexpr uint32_t kPresetBindCount = static_cast<uint32_t>(TagBindKind::CustomKey);

struct TagBinding {
    TagBindKind kind = TagBindKind::PresetBC;
    uint32_t dikCode = 0;   // 1..255 when kind == CustomKey
    int32_t padButton = -1; // 0..31 when kind == CustomPad

    bool operator==(const TagBinding& o) const noexcept {
        return kind == o.kind && dikCode == o.dikCode && padButton == o.padButton;
    }

    bool isCustom() const noexcept {
        return kind == TagBindKind::CustomKey || kind == TagBindKind::CustomPad;
    }

    uint32_t menuOptionIndex() const noexcept {
        return isCustom() ? kPresetBindCount : static_cast<uint32_t>(kind);
    }

    void sanitize() noexcept {
        if (kind == TagBindKind::CustomKey && dikCode >= 1 && dikCode <= 255) {
            padButton = -1;
        } else if (kind == TagBindKind::CustomPad && padButton >= 0 && padButton <= 31) {
            dikCode = 0;
        } else {
            *this =
                static_cast<uint32_t>(kind) < kPresetBindCount ? TagBinding{kind} : TagBinding{};
        }
    }
};

struct TagConfig {
    Matchup matchup = Matchup::P1VsCpu;
    bool suddenDeath = false;
    uint32_t timerSpeed = 2; // 0=Infinity, 1=Slow(60f), 2=Normal(48f), 3=Fast(36f), 4=Fastest(27f)
    uint32_t winCount = 2;   // 1..3 rounds to win
    uint32_t cpuDifficulty = 2; // 0=Easiest .. 4=Hardest
    uint32_t damageLevel = 2;   // 0=Lowest(0.4x) .. 4=Highest(1.8x)
    TagBinding p1Bind{};
    TagBinding p2Bind{};

    void sanitize() noexcept {
        if (static_cast<uint32_t>(matchup) > static_cast<uint32_t>(Matchup::CpuVsCpu)) {
            matchup = Matchup::P1VsCpu;
        }
        if (timerSpeed > 4u) {
            timerSpeed = 2u;
        }
        if (winCount < 1u || winCount > 3u) {
            winCount = 2u;
        }
        if (cpuDifficulty > 4u) {
            cpuDifficulty = 2u;
        }
        if (damageLevel > 4u) {
            damageLevel = 2u;
        }
        p1Bind.sanitize();
        p2Bind.sanitize();
    }
};

// ---------------------------------------------------------------------------
// AACC C/F/H/E Native Circuit / Heat / MAX / Blood Heat Transfer Engine
// ---------------------------------------------------------------------------
constexpr int kTeamCircuitMax = 30000;

constexpr int maxCircuitForMoon(uint32_t moon) noexcept {
    // Type_9 has the same 30,000 ceiling as C and F. Only H auto-activates at 20,000.
    return moon == 2u ? 20000 : kTeamCircuitMax;
}

constexpr int heatBaseFramesForMoon(uint32_t) noexcept {
    // Stock 0x4B7020: Heat duration is 550f across all four Moons.
    return 550;
}

constexpr int maxBaseFramesForMoon(uint32_t) noexcept {
    // Stock 0x4B7020: MAX duration is 600f (C/F/E).
    return 600;
}

constexpr int bloodHeatBaseFramesForMoon(uint32_t moon) noexcept {
    // Type_9 and Crescent use 500f. Full alone gets 750f.
    return moon == 1u ? 750 : 500;
}

struct CircuitSnapshot {
    int32_t circuit = 0;      // +0xDC
    int32_t heatTimer = 0;    // +0xE0
    uint8_t circuitState = 0; // +0xE4: 0=Normal, 1=Heat, 2=MAX, 3=BloodHeat, 5=Unlimited
    int16_t heatMax = 0;      // +0xEA
};

struct TeamMeterBank {
    int32_t sharedReserve = 0; // 0..10001 surplus meter preserved when C/F/E tags into Half Moon
    bool heatInstantHealUsed = false; // only a real F activation can claim the instant heal
    uint8_t lastCircuitState = 0;     // tracks true F-Moon 0/2 -> 1/3 activation transition
    bool forcedKoTagArmed = false;
    int forcedKoTagTimer = 0;
    int koSettledTicks = 0;
    int pendingSwapTicks = 0;
    int c8WatchTicks = 0;
    int retreatWatchTicks = 0;
    uint32_t lastActiveSlot = 0;

    void resetForRound(uint32_t initialActiveSlot) noexcept {
        *this = {};
        lastActiveSlot = initialActiveSlot;
    }
};

// Same-Moon swaps keep the host's exact snapshot, including transient timer values.
// Heat uses one clock on all Moons. Only MAX and Blood Heat require a duration conversion.
inline CircuitSnapshot computeMoonTagTransfer(uint32_t oldMoon, uint32_t newMoon,
                                              const CircuitSnapshot& outgoing,
                                              TeamMeterBank& bank) noexcept {

    if (moonDisplayIndex(oldMoon) >= kDisplayMoonCount ||
        moonDisplayIndex(newMoon) >= kDisplayMoonCount) {
        return outgoing;
    }
    const bool normal = outgoing.circuitState == 0;
    if (normal) {
        bank.heatInstantHealUsed = false;
    }
    if (oldMoon == newMoon) {
        return outgoing;
    }

    CircuitSnapshot in = outgoing;
    const bool toHalf = newMoon == 2u;
    if (normal) {
        in.heatTimer = 0;
        in.heatMax = 0;
    } else if (outgoing.circuitState == 1 && outgoing.heatMax <= 0) {
        in.heatMax = static_cast<int16_t>(heatBaseFramesForMoon(newMoon));
    } else if (outgoing.circuitState == 2 || outgoing.circuitState == 3) {
        const auto baseFrames = [&outgoing](uint32_t moon) {
            return outgoing.circuitState == 2 ? maxBaseFramesForMoon(moon)
                                              : bloodHeatBaseFramesForMoon(moon);
        };
        const int32_t oldMax = outgoing.heatMax > 0 ? outgoing.heatMax : baseFrames(oldMoon);
        const int32_t newMax = toHalf ? heatBaseFramesForMoon(newMoon) : baseFrames(newMoon);
        in.heatTimer = std::clamp(outgoing.heatTimer, 0, oldMax) * newMax / oldMax;
        in.heatMax = static_cast<int16_t>(newMax);
        if (toHalf) {
            // MAX/Blood Heat is spent on H-Heat. No meter remains to trigger another Auto-Heat.
            in.circuitState = 1;
            in.circuit = 0;
            bank.sharedReserve = 0;
            return in;
        }
    }

    // Heat and Unlimited (5) keep their remaining frames. Reserve all meter at or above H Auto-Heat.
    const int32_t total = static_cast<int32_t>(std::clamp<int64_t>(
        static_cast<int64_t>(outgoing.circuit) + bank.sharedReserve, 0, kTeamCircuitMax));
    const int32_t ceiling = maxCircuitForMoon(newMoon) - (toHalf ? 1 : 0);
    in.circuit = (std::min)(total, ceiling);
    bank.sharedReserve = total - in.circuit;
    return in;
}

// ---------------------------------------------------------------------------
// Time Over, CPU AI & Session State
// ---------------------------------------------------------------------------

// Time Over winner:
// - Sudden Death OFF: combined alive team HP (active + partner) decides winner (fair for 2-fighter health pool).
// - Sudden Death ON: active fighter HP decides winner (1-KO rule).
// Returns 0 (P1 win), 1 (P2 win), or 0xFF (Draw).
inline uint8_t computeTimeOverWinner(bool suddenDeathOn, const int32_t activeHp[2],
                                     const bool activeAlive[2], const int32_t partnerHp[2],
                                     const bool partnerAlive[2]) noexcept {
    int64_t total[2] = {0, 0};
    for (int t = 0; t < 2; ++t) {
        if (activeAlive[t] && activeHp[t] > 0) {
            total[t] += activeHp[t];
        }
        if (!suddenDeathOn && partnerAlive[t] && partnerHp[t] > 0) {
            total[t] += partnerHp[t];
        }
    }
    if (total[0] > total[1]) {
        return 0u;
    }
    if (total[1] > total[0]) {
        return 1u;
    }
    return 0xFFu;
}

// Native 0x0A977D already applies the random gate. Only test the health preference here.
constexpr bool shouldCpuTagOut(int32_t selfHp, int32_t selfRedHp, int32_t partnerHp,
                               int32_t maxHp) noexcept {
    if (maxHp <= 0 || partnerHp <= 0) {
        return false;
    }
    const int64_t advantage = static_cast<int64_t>(partnerHp) - selfHp;
    const int64_t recoverable = static_cast<int64_t>(selfRedHp) - selfHp;
    // The tactical threshold (1/12) also covers the low-life escape threshold (1/6).
    return advantage > maxHp / 12 || (recoverable >= maxHp / 5 && partnerHp > maxHp / 3);
}

enum class Phase : uint8_t {
    Inactive = 0,
    Css = 1,
    Battle = 2,
};

struct TagSession {
    Phase phase = Phase::Inactive;
    TagConfig config{};
    uint32_t humanSide = 0;      // 0=P1, 1=P2 (used in P1VsCpu)
    uint8_t cssStep[2] = {0, 0}; // 0=picking Main, 1=picking Partner, 2=Ready
    FighterPick picks[2][2]{};   // [side][0=Main, 1=Partner]
    TeamMeterBank meter[2]{};
    bool returnToTagMenu = false; // Consumed by the main menu, survives resetAll().

    void resetMeters() noexcept {
        meter[0].resetForRound(0);
        meter[1].resetForRound(1);
    }

    void resetAll() noexcept {
        phase = Phase::Inactive;
        cssStep[0] = cssStep[1] = 0;
        picks[0][0] = picks[0][1] = picks[1][0] = picks[1][1] = {};
        resetMeters();
    }

    void beginCss(uint32_t side) noexcept {
        resetAll();
        humanSide = side & 1u;
        phase = Phase::Css;
    }

    bool readyToCommit() const noexcept {
        for (unsigned side = 0; side < 2; ++side) {
            if (cssStep[side] != 2u || !picks[side][0].isReady() || !picks[side][1].isReady()) {
                return false;
            }
        }
        return true;
    }

    void beginBattle() noexcept {
        phase = Phase::Battle;
        resetMeters();
    }

    bool isActive() const noexcept {
        return phase != Phase::Inactive;
    }

    bool isCssActive() const noexcept {
        return phase == Phase::Css;
    }

    bool isBattleActive() const noexcept {
        return phase == Phase::Battle;
    }

    bool sideIsCpu(uint32_t side) const noexcept {
        const uint32_t s = side & 1u;
        if (config.matchup == Matchup::CpuVsCpu) {
            return true;
        }
        if (config.matchup == Matchup::P1VsP2) {
            return false;
        }
        return s != (humanSide & 1u);
    }
};

} // namespace tag
