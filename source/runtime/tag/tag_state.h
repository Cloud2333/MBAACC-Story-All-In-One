#pragma once
// Pure C++17 TAG BATTLE (2v2 AACC-adapted) state machine, four-Moon transfer math,
// solo roster, pattern tables and custom binding definitions.
// Strictly isolated: zero Win32, Direct3D, or host-memory dependencies (unit-testable offline).

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace tag {

constexpr int kStockMaxHp = 11400;
constexpr int kTagMaxHp = 9120;          // 0.80x stock MaxHP -> 18,240 team HP (balanced for AACC 3-Moon)
constexpr int kMoonCount = 3;            // Standard Moons only (Random and v1 replays)
constexpr uint32_t kEclipseRawMoon = 9;
constexpr uint32_t kDisplayMoonCount = 4;
constexpr int kColorCount = 36;          // 0..35 palettes per character
constexpr int kTagCooldownFrames = 120;  // native 0x004BD40B resets tagState=0 when timer > 120 (121f)
constexpr int kForcedKoSettleBeat = 18;  // natural beat after KO'd fighter completely settles on floor
constexpr int kForcedKoMaxWaitFrames = 180; // 3s hard failsafe if exotic KO never signals ground settle
constexpr int kRetreatFailsafeFrames = 65;

// Keep the original Random/v1 order independent of the expanded selection order.
constexpr uint32_t kSoloRandomCount = 28;
constexpr uint32_t kRosterCount = 31;
inline constexpr std::array<uint32_t, kSoloRandomCount> kSoloRandomRoster = {
    0,  1,  2,  3,  5,  6,  7,  8,  9, 10,
   11, 12, 13, 14, 15, 17, 18, 19, 20, 22,
   23, 25, 28, 29, 30, 31, 33, 51,
};
inline constexpr std::array<uint32_t, kRosterCount> kSoloRoster = {
    0,  1,  2,  3,  5,  6,  7,  8,  9, 10,
   11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
   22, 23, 25, 27, 28, 29, 30, 31, 32, 33, 51,
};

// VS/Training keeps all 31 native fighters in place. Osiris and Random share the center column.
inline constexpr int kVsBossGrid[63] = {
    -1, -1, 22,  7, 51, 15, 28, -1, -1,
    -1,  8,  2,  0, 30, 11,  9, 31, -1,
    -1,  4,  3,  1, 19, 12, 13, 14, -1,
    -1, 29, 17, 18, 33, 23, 10, 25, -1,
    -1, 16, 35,  5, 20,  6, 34, 27, -1,
    -1, -1, -1, -1, 32, -1, -1, -1, -1,
    -1, -1, -1, -1, 99, -1, -1, -1, -1,
};
// TAG/TEAM excludes built-in duos and adds the three giants below Hisui, Neco and Kohaku.
inline constexpr int kTagTeamBossGrid[63] = {
    -1, -1, 22,  7, 51, 15, 28, -1, -1,
    -1,  8,  2,  0, 30, 11,  9, 31, -1,
    -1,  3,  1, 19, 99, 12, 13, 14, -1,
    -1, 29, 17, 18, 33, 23, 10, 25, -1,
    -1, -1, -1,  5, 20,  6, -1, -1, -1,
    -1, -1, -1, 16, 32, 27, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
};
static_assert(kTagTeamBossGrid[22] == 99 && kVsBossGrid[58] == 99);

// 2-slot built-in duo characters disallowed in 2v2 TAG CSS (their 4 solo forms 5/6/14/20 are in kSoloRoster).
constexpr std::array<uint32_t, 3> kDisallowedDuoChars = {4, 34, 35};

// 6 AA/AACC newcomers whose TAG-only PAT 990 (交代登場) & PAT 991 (交代退避) are synthesized into TAG-scoped HA6.
constexpr std::array<uint32_t, 6> kNewcomerChars = {19, 29, 30, 31, 33, 51};

constexpr uint32_t kSynthesizedTagInPat = 990;
constexpr uint32_t kSynthesizedTagOutPat = 991;

template <std::size_t N>
constexpr uint64_t charBitmask(const std::array<uint32_t, N>& ids) noexcept {
    uint64_t mask = 0;
    for (uint32_t id : ids) mask |= uint64_t{1} << id;
    return mask;
}

inline constexpr uint64_t kSoloRosterMask = charBitmask(kSoloRoster);
inline constexpr uint64_t kSoloRandomRosterMask = charBitmask(kSoloRandomRoster);
inline constexpr uint64_t kDisallowedDuoMask = charBitmask(kDisallowedDuoChars);
inline constexpr uint64_t kNewcomerMask = charBitmask(kNewcomerChars);
inline constexpr uint64_t kGiantBossMask = (uint64_t{1} << 16) | (uint64_t{1} << 27) | (uint64_t{1} << 32);

constexpr bool inCharMask(uint64_t mask, uint32_t cid) noexcept {
    return cid < 64u && ((mask >> cid) & 1ull) != 0u;
}

constexpr bool isDisallowedDuoChar(uint32_t cid) noexcept {
    return inCharMask(kDisallowedDuoMask, cid);
}

constexpr bool isTagPlayableChar(uint32_t cid) noexcept {
    return inCharMask(kSoloRosterMask, cid);
}

constexpr bool isGiantBossChar(uint32_t cid) noexcept {
    return inCharMask(kGiantBossMask, cid);
}

constexpr bool isRandomEligibleChar(uint32_t cid) noexcept {
    return inCharMask(kSoloRandomRosterMask, cid);
}

// Display slot 3 is never written to a fighter, the Type table or a replay.
constexpr uint32_t moonDisplayIndex(uint32_t rawMoon) noexcept {
    return rawMoon < kMoonCount ? rawMoon : rawMoon == kEclipseRawMoon ? 3u : 0xFFu;
}

constexpr uint32_t displayIndexToRawMoon(uint32_t idx) noexcept {
    return idx < kMoonCount ? idx : idx == 3u ? kEclipseRawMoon : 0xFFu;
}

constexpr char moonShortLetter(uint32_t rawMoon) noexcept {
    const auto idx = moonDisplayIndex(rawMoon);
    return idx < kDisplayMoonCount ? "CFHE"[idx] : '?';
}

constexpr uint32_t defaultMoonForChar(uint32_t cid) noexcept {
    return cid == 16u || cid == 27u ? kEclipseRawMoon : 0u;
}

// VS/Training can use the three duos. TAG and TEAM also check the solo roster.
constexpr bool isAllowedMoonForChar(uint32_t cid, uint32_t rawMoon) noexcept {
    if (cid == 16u) return rawMoon == kEclipseRawMoon;
    if (cid == 32u) return rawMoon == 0u || rawMoon == kEclipseRawMoon;
    return moonDisplayIndex(rawMoon) < kDisplayMoonCount &&
           (cid == 27u || isRandomEligibleChar(cid) || isDisallowedDuoChar(cid));
}

// Both v2 formats store the committed physical colors. Only fixed-palette
// fighters can repeat a (character, color) pair in the four native slots.
template<class Slot>
constexpr bool validCommittedSoloSlots(const Slot (&slots)[4]) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        const auto& s = slots[i];
        if (!isTagPlayableChar(s.charId) || !isAllowedMoonForChar(s.charId, s.moon) ||
            s.color >= kColorCount) return false;
        if (isGiantBossChar(s.charId)) {
            if (s.color != 0) return false;
            continue;
        }
        for (unsigned j = 0; j < i; ++j)
            if (slots[j].charId == s.charId && slots[j].color == s.color) return false;
    }
    return true;
}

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
    if (isGiantBossChar(cid) || isNewcomerChar(cid)) return {kSynthesizedTagInPat, kSynthesizedTagOutPat};
    switch (cid) {
        case 1:  return {235, 236}; // ARC (交代退出)
        case 2:  return {243, 244}; // CIEL
        case 3:  return {177, 178}; // AKIHA
        case 6:  return {188, 189}; // KOHAKU
        case 10: return {244, 245}; // NERO
        case 12: return {197, 198}; // WARC
        case 22: return {240, 241}; // AOKO
        default: return {241, 242};
    }
}

// Compact ASCII HUD names for AACC gauge01.png partner bar (<= 8 chars, fits cleanly inside 80px).
constexpr std::string_view shortHudLabel(uint32_t cid) noexcept {
    using namespace std::string_view_literals;
    switch (cid) {
        case 0:  return "SION"sv;
        case 1:  return "ARCUEID"sv;
        case 2:  return "CIEL"sv;
        case 3:  return "AKIHA"sv;
        case 5:  return "HISUI"sv;
        case 6:  return "KOHAKU"sv;
        case 7:  return "SHIKI"sv;
        case 8:  return "MIYAKO"sv;
        case 9:  return "WARAKIA"sv;
        case 10: return "NERO"sv;
        case 11: return "V.SION"sv;
        case 12: return "W.ARC"sv;
        case 13: return "V.AKIHA"sv;
        case 14: return "M.HISUI"sv;
        case 15: return "NANAYA"sv;
        case 16: return "G.AKIHA"sv;
        case 17: return "SATSUKI"sv;
        case 18: return "LEN"sv;
        case 19: return "P.CIEL"sv;
        case 20: return "NECO"sv;
        case 22: return "AOKO"sv;
        case 23: return "W.LEN"sv;
        case 25: return "N.CHAOS"sv;
        case 27: return "G666"sv;
        case 28: return "KISHIMA"sv;
        case 29: return "S.AKIHA"sv;
        case 30: return "RIES"sv;
        case 31: return "ROA"sv;
        case 32: return "HERMES"sv;
        case 33: return "RYOUGI"sv;
        case 51: return "A.EARTH"sv;
        default: return "PARTNER"sv;
    }
}

constexpr const char* shortHudName(uint32_t cid) noexcept {
    return shortHudLabel(cid).data();
}

// Native cooldown ends when the timer exceeds the threshold, including frame zero.
constexpr uint32_t kCooldownTicks = kTagCooldownFrames + 1u;

constexpr std::string_view cooldownLabel(uint32_t timer) noexcept {
    const uint32_t left = kCooldownTicks - (std::min)(timer, kCooldownTicks - 1u);
    using namespace std::string_view_literals;
    constexpr uint32_t fps = 60;
    return left > 2 * fps ? "3S"sv : left > fps ? "2S"sv : "1S"sv;
}

enum class Matchup : uint32_t {
    P1VsCpu  = 0,
    P1VsP2   = 1,
    CpuVsCpu = 2,
};

enum class TagBindKind : uint32_t {
    PresetBC  = 0, // B+C (default: zero collision across all AACC 3-Moon mechanics)
    PresetCD  = 1, // C+D
    PresetDE  = 2, // D+E
    Preset22D = 3, // 22D (Classic MBAC Ver.B)
    PresetQA  = 4, // E (Quick Action dedicated)
    PresetFN1 = 5, // FN1 controller button
    PresetFN2 = 6, // FN2 controller button
    CustomKey = 7, // Any captured DirectInput keyboard DIK scan code
    CustomPad = 8, // Any captured DirectInput joystick button index (0..31)
};

constexpr uint32_t kPresetBindCount = static_cast<uint32_t>(TagBindKind::CustomKey);

struct TagBinding {
    TagBindKind kind = TagBindKind::PresetBC;
    uint32_t dikCode = 0;    // 1..255 when kind == CustomKey
    int32_t padButton = -1;  // 0..31 when kind == CustomPad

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
            *this = static_cast<uint32_t>(kind) < kPresetBindCount ? TagBinding{kind} : TagBinding{};
        }
    }
};

struct TagConfig {
    Matchup matchup = Matchup::P1VsCpu;
    bool suddenDeath = false;
    uint32_t timerSpeed = 2;    // 0=Infinity, 1=Slow(60f), 2=Normal(48f), 3=Fast(36f), 4=Fastest(27f)
    uint32_t winCount = 2;      // 1..3 rounds to win
    uint32_t cpuDifficulty = 2; // 0=Easiest .. 4=Hardest
    uint32_t damageLevel = 2;   // 0=Lowest(0.4x) .. 4=Highest(1.8x)
    TagBinding p1Bind{};
    TagBinding p2Bind{};

    void sanitize() noexcept {
        if (static_cast<uint32_t>(matchup) > static_cast<uint32_t>(Matchup::CpuVsCpu)) {
            matchup = Matchup::P1VsCpu;
        }
        if (timerSpeed > 4u) timerSpeed = 2u;
        if (winCount < 1u || winCount > 3u) winCount = 2u;
        if (cpuDifficulty > 4u) cpuDifficulty = 2u;
        if (damageLevel > 4u) damageLevel = 2u;
        p1Bind.sanitize();
        p2Bind.sanitize();
    }
};

struct FighterPick {
    uint32_t charId = 7; // Shiki default
    uint32_t moon = 0;   // raw 0=C, 1=F, 2=H, 9=E
    uint32_t color = 0;  // 0..35
    uint32_t gridIdx = 0;
    bool valid = false;

    constexpr bool isReady() const noexcept {
        return valid && gridIdx < 63u && color < kColorCount && isTagPlayableChar(charId) &&
               isAllowedMoonForChar(charId, moon);
    }
};

// Fixed-palette mirrors intentionally share physical color zero, including on disk.
inline void resolveFourWayColors(FighterPick slots[4]) noexcept {
    static_assert(kColorCount >= 4);
    for (int i = 0; i < 4; ++i) {
        auto& pick = slots[i];
        if (isGiantBossChar(pick.charId)) {
            pick.color = 0;
            continue;
        }
        pick.color %= kColorCount;
        const auto conflict = [&pick](const FighterPick& prev) {
            return prev.charId == pick.charId && prev.color == pick.color;
        };
        while (std::any_of(slots, slots + i, conflict)) {
            pick.color = (pick.color + 1u) % kColorCount;
        }
    }
}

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
    int32_t circuit = 0;       // +0xDC
    int32_t heatTimer = 0;     // +0xE0
    uint8_t circuitState = 0;  // +0xE4: 0=Normal, 1=Heat, 2=MAX, 3=BloodHeat, 5=Unlimited
    int16_t heatMax = 0;       // +0xEA
};

struct TeamMeterBank {
    int32_t sharedReserve = 0;        // 0..10001 surplus meter preserved when C/F/E tags into Half Moon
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
inline CircuitSnapshot computeMoonTagTransfer(
    uint32_t oldMoon, uint32_t newMoon,
    const CircuitSnapshot& outgoing,
    TeamMeterBank& bank) noexcept {

    if (moonDisplayIndex(oldMoon) >= kDisplayMoonCount || moonDisplayIndex(newMoon) >= kDisplayMoonCount)
        return outgoing;
    const bool normal = outgoing.circuitState == 0;
    if (normal) bank.heatInstantHealUsed = false;
    if (oldMoon == newMoon) return outgoing;

    CircuitSnapshot in = outgoing;
    const bool toHalf = newMoon == 2u;
    if (normal) {
        in.heatTimer = 0;
        in.heatMax = 0;
    } else if (outgoing.circuitState == 1 && outgoing.heatMax <= 0) {
        in.heatMax = static_cast<int16_t>(heatBaseFramesForMoon(newMoon));
    } else if (outgoing.circuitState == 2 || outgoing.circuitState == 3) {
        const auto baseFrames = [&outgoing](uint32_t moon) {
            return outgoing.circuitState == 2 ? maxBaseFramesForMoon(moon) : bloodHeatBaseFramesForMoon(moon);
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

// Time Over winner:
// - Sudden Death OFF: combined alive team HP (active + partner) decides winner (fair for 2-fighter health pool).
// - Sudden Death ON: active fighter HP decides winner (1-KO rule).
// Returns 0 (P1 win), 1 (P2 win), or 0xFF (Draw).
inline uint8_t computeTimeOverWinner(
    bool suddenDeathOn,
    const int32_t activeHp[2], const bool activeAlive[2],
    const int32_t partnerHp[2], const bool partnerAlive[2]) noexcept {
    int32_t total[2] = {0, 0};
    for (int t = 0; t < 2; ++t) {
        if (activeAlive[t] && activeHp[t] > 0) total[t] += activeHp[t];
        if (!suddenDeathOn && partnerAlive[t] && partnerHp[t] > 0) total[t] += partnerHp[t];
    }
    if (total[0] > total[1]) return 0u;
    if (total[1] > total[0]) return 1u;
    return 0xFFu;
}

// Native 0x0A977D already applies the random gate. Only test the health preference here.
constexpr bool shouldCpuTagOut(int32_t selfHp, int32_t selfRedHp, int32_t partnerHp,
                               int32_t maxHp) noexcept {
    if (maxHp <= 0 || partnerHp <= 0) return false;
    const int64_t advantage = static_cast<int64_t>(partnerHp) - selfHp;
    const int64_t recoverable = static_cast<int64_t>(selfRedHp) - selfHp;
    // The tactical threshold (1/12) also covers the low-life escape threshold (1/6).
    return advantage > maxHp / 12 || (recoverable >= maxHp / 5 && partnerHp > maxHp / 3);
}

enum class Phase : uint8_t {
    Inactive = 0,
    Css      = 1,
    Battle   = 2,
};

struct TagSession {
    Phase phase = Phase::Inactive;
    TagConfig config{};
    uint32_t humanSide = 0;         // 0=P1, 1=P2 (used in P1VsCpu)
    uint8_t cssStep[2] = {0, 0};    // 0=picking Main, 1=picking Partner, 2=Ready
    FighterPick picks[2][2]{};      // [side][0=Main, 1=Partner]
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
            if (cssStep[side] != 2u || !picks[side][0].isReady() || !picks[side][1].isReady()) return false;
        }
        return true;
    }

    void beginBattle() noexcept {
        phase = Phase::Battle;
        resetMeters();
    }

    bool isActive() const noexcept { return phase != Phase::Inactive; }
    bool isCssActive() const noexcept { return phase == Phase::Css; }
    bool isBattleActive() const noexcept { return phase == Phase::Battle; }

    bool sideIsCpu(uint32_t side) const noexcept {
        const uint32_t s = side & 1u;
        if (config.matchup == Matchup::CpuVsCpu) return true;
        if (config.matchup == Matchup::P1VsP2) return false;
        return s != (humanSide & 1u);
    }
};

} // namespace tag
