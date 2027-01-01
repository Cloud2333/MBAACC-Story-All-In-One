#pragma once
// Pure C++17 state for native simultaneous TEAM BATTLE. No host memory or Win32 dependencies.

#include <algorithm>
#include <array>
#include <cstdint>
#include "../../contracts/fighters.h"

namespace team {

// --- Constants & Roster Queries ---

constexpr uint32_t kTeamBattleMode = 0x200u;
constexpr int32_t kStockBaseHp = 11400;
constexpr int32_t kTeamMaxHp = 12540; // PS2 AA: 110% per fighter
static_assert(kTeamMaxHp * 10 == kStockBaseHp * 11);

// Share immutable selection data only. Each mode owns its session and meters.
using fighters::defaultMoonForChar;
using fighters::displayIndexToRawMoon;
using fighters::isAllowedMoonForChar;
using fighters::isGiantBossChar;
using fighters::isRandomEligibleChar;
using fighters::kDisplayMoonCount;
using fighters::kEclipseRawMoon;
using fighters::kRosterCount;
using fighters::moonDisplayIndex;
using fighters::moonShortLetter;
constexpr uint32_t kMoonCount = fighters::kMoonCount;
constexpr uint32_t kPaletteCount = fighters::kColorCount;
constexpr uint32_t kSlotCount = 4;
constexpr uint32_t kTeamCount = 2;
constexpr uint32_t kTakeoverBannerTicks = 180; // 3 seconds at 60 Hz
constexpr uint32_t kMaxTimerSpeed = 4;
constexpr uint32_t kMinWinCount = 1;
constexpr uint32_t kMaxWinCount = 3;
constexpr uint32_t kMaxDifficulty = 4;
constexpr uint32_t kMaxDamageLevel = 4;

inline constexpr auto kTeamSoloIndexByCid = []() constexpr noexcept {
    std::array<int8_t, 52> index{};
    for (auto& slot : index) {
        slot = -1;
    }
    for (std::size_t i = 0; i < fighters::kSoloRoster.size(); ++i) {
        index[fighters::kSoloRoster[i]] = static_cast<int8_t>(i);
    }
    return index;
}();

constexpr int teamSoloIndex(uint32_t cid) noexcept {
    return cid < kTeamSoloIndexByCid.size() ? kTeamSoloIndexByCid[cid] : -1;
}

constexpr bool isTeamPlayableChar(uint32_t cid) noexcept {
    return teamSoloIndex(cid) >= 0;
}

constexpr const char* teamCharShortName(uint32_t cid) noexcept {
    return isTeamPlayableChar(cid) ? fighters::shortHudName(cid) : "PARTNER";
}

// --- Matchup, Outline Mode & Battle Config ---

enum class TeamMatchup : uint32_t {
    OnePvsCpu = 0,
    OnePvsTwoP = 1,
    CoopVsCpu = 2,
    CpuVsCpu = 3,
    ThreePlayer = 4,
    FourPlayer = 5,
};
constexpr uint32_t kMatchupCount = 6;

// These values are stored in the schema-1 playerMarkers field.
enum class TeamMarkersMode : uint32_t {
    Auto = 0,
    On = 1,
    Off = 2,
};
constexpr uint32_t kTeamOutlineModeCount = 3;
constexpr uint32_t kTeamOutlineLegacyMax = 3;
inline constexpr std::array<TeamMarkersMode, kTeamOutlineModeCount> kTeamOutlineUiOrder = {
    TeamMarkersMode::Off, TeamMarkersMode::Auto, TeamMarkersMode::On
};

inline constexpr uint32_t normalizeTeamOutlineMode(uint32_t raw) noexcept {
    if (raw == kTeamOutlineLegacyMax) {
        return static_cast<uint32_t>(TeamMarkersMode::On);
    }
    return raw < kTeamOutlineModeCount ? raw : static_cast<uint32_t>(TeamMarkersMode::Auto);
}

inline constexpr uint32_t teamOutlineModeToUiIndex(uint32_t storedMode) noexcept {
    // Stored: 0=Auto -> UI 1, 1=On -> UI 2, 2=Off -> UI 0.
    return (normalizeTeamOutlineMode(storedMode) + 1u) % kTeamOutlineModeCount;
}

inline constexpr uint32_t teamOutlineUiIndexToMode(uint32_t uiIndex) noexcept {
    return static_cast<uint32_t>(uiIndex < kTeamOutlineModeCount ? kTeamOutlineUiOrder[uiIndex]
                                                                 : TeamMarkersMode::Auto);
}

// The caller must first gate the frame and the individual fighter for safe emission.
inline constexpr float teamOutlineTargetAlpha(uint32_t storedMode, bool autoTriggered,
                                              bool hasNativeActivity) noexcept {
    const float alpha = hasNativeActivity ? 0.56f : 0.76f;
    switch (storedMode) {
    case 0:
        return autoTriggered ? alpha : 0.0f;
    case 1:
    case 3:
        return alpha;
    default:
        return 0.0f;
    }
}

struct TeamConfig {
    uint32_t matchup = 0;
    uint32_t timerSpeed = 2; // 0=infinity, 1..4=slow through fastest
    uint32_t winCount = 2;
    uint32_t difficulty = 2;
    uint32_t damageLevel = 2;
    bool suddenDeath = false;
    bool takeoverOnKo = true;
    uint32_t playerMarkers = static_cast<uint32_t>(TeamMarkersMode::On);
};

constexpr bool operator==(const TeamConfig& a, const TeamConfig& b) noexcept {
    return a.matchup == b.matchup && a.timerSpeed == b.timerSpeed && a.winCount == b.winCount &&
           a.difficulty == b.difficulty && a.damageLevel == b.damageLevel &&
           a.suddenDeath == b.suddenDeath && a.takeoverOnKo == b.takeoverOnKo &&
           a.playerMarkers == b.playerMarkers;
}

constexpr void normalizeTeamConfig(TeamConfig& cfg) noexcept {
    cfg.playerMarkers = normalizeTeamOutlineMode(cfg.playerMarkers);
    cfg.matchup = std::clamp(cfg.matchup, 0u, kMatchupCount - 1u);
    cfg.timerSpeed = std::clamp(cfg.timerSpeed, 0u, kMaxTimerSpeed);
    cfg.winCount = std::clamp(cfg.winCount, kMinWinCount, kMaxWinCount);
    cfg.difficulty = std::clamp(cfg.difficulty, 0u, kMaxDifficulty);
    cfg.damageLevel = std::clamp(cfg.damageLevel, 0u, kMaxDamageLevel);
}

inline constexpr bool
shouldShowTeamOutlineAuto(const TeamConfig& cfg, uint32_t roundTick,
                          const std::array<uint32_t, kSlotCount>& charIds,
                          const std::array<bool, kSlotCount>& alive,
                          const std::array<uint32_t, kTeamCount>& takeoverBannerTicks) noexcept {
    const auto matchup = static_cast<TeamMatchup>(cfg.matchup);
    if (roundTick <= 180u || takeoverBannerTicks[0] || takeoverBannerTicks[1] ||
        matchup == TeamMatchup::CoopVsCpu || matchup == TeamMatchup::ThreePlayer ||
        matchup == TeamMatchup::FourPlayer) {
        return true;
    }

    // Physical slots alternate sides. Only living opponents can form a mirror.
    for (uint32_t i = 0; i < kSlotCount; i += 2u) {
        for (uint32_t j = 1; j < kSlotCount; j += 2u) {
            if (alive[i] && alive[j] && charIds[i] == charIds[j]) {
                return true;
            }
        }
    }
    return false;
}

// --- Slot Control & KO Takeover ---

struct SlotControl {
    bool cpu = true;
    int8_t humanPort = -1; // 0..3 = 1P..4P
};

// Native physical order is A1, B1, A2, B2. Each team's two slots are two apart.
constexpr std::array<SlotControl, kSlotCount> defaultSlotControls(TeamMatchup matchup) noexcept {
    constexpr SlotControl cpu{}, p1{false, 0}, p2{false, 1}, p3{false, 2}, p4{false, 3};
    switch (matchup) {
    case TeamMatchup::OnePvsTwoP:
        return {p1, p2, cpu, cpu};
    case TeamMatchup::CoopVsCpu:
        return {p1, cpu, p2, cpu};
    case TeamMatchup::CpuVsCpu:
        return {cpu, cpu, cpu, cpu};
    case TeamMatchup::ThreePlayer:
        return {p1, p3, p2, cpu};
    case TeamMatchup::FourPlayer:
        return {p1, p3, p2, p4};
    case TeamMatchup::OnePvsCpu:
    default:
        return {p1, cpu, cpu, cpu};
    }
}

constexpr const char* slotControlLabel(const SlotControl& control) noexcept {
    if (control.cpu) {
        return "CPU";
    }
    switch (control.humanPort) {
    case 0:
        return "1P";
    case 1:
        return "2P";
    case 2:
        return "3P";
    case 3:
        return "4P";
    default:
        return "CPU";
    }
}

struct TakeoverResult {
    bool happened = false;
    uint32_t fromSlot = 0;
    uint32_t toSlot = 0;
    int8_t port = -1;
};

// Emit one event per call. For simultaneous KOs, call again with the same alive flags
// until happened is false so both transfers can be announced in the same frame.
constexpr TakeoverResult evaluateTeamTakeover(const std::array<bool, kSlotCount>& alive,
                                              bool takeoverEnabled,
                                              std::array<SlotControl, kSlotCount>& activeControls,
                                              std::array<bool, kTeamCount>& teamTookOver) noexcept {
    if (!takeoverEnabled) {
        return {};
    }
    for (uint32_t t = 0; t < kTeamCount; ++t) {
        if (teamTookOver[t]) {
            continue;
        }
        const uint32_t from = activeControls[t].cpu ? t + 2u : t;
        const uint32_t to = from ^ 2u;
        const auto human = activeControls[from];
        if (human.cpu || human.humanPort < 0 || human.humanPort > 3 || alive[from] ||
            !activeControls[to].cpu || !alive[to]) {
            continue;
        }

        activeControls[to] = human;
        activeControls[from] = {};
        teamTookOver[t] = true;
        return {true, from, to, human.humanPort};
    }
    return {};
}

constexpr void resetRoundControls(const std::array<SlotControl, kSlotCount>& baseControls,
                                  std::array<SlotControl, kSlotCount>& activeControls,
                                  std::array<bool, kTeamCount>& teamTookOver) noexcept {
    activeControls = baseControls;
    teamTookOver = {};
}

// --- Color Resolution & Time-Over Rules ---

constexpr void resolveFourWayTeamColors(const uint32_t cids[kSlotCount],
                                        uint32_t colors[kSlotCount]) noexcept {
    static_assert(kPaletteCount >= kSlotCount);
    for (uint32_t i = 0; i < kSlotCount; ++i) {
        // All giant mirrors use the same physical palette in battle and replay.
        if (isGiantBossChar(cids[i])) {
            colors[i] = 0;
            continue;
        }
        uint32_t color = colors[i] % kPaletteCount;
        for (uint32_t tries = 0; tries < kSlotCount; ++tries) {
            bool conflict = false;
            for (uint32_t j = 0; j < i; ++j) {
                if (cids[j] == cids[i] && colors[j] == color) {
                    conflict = true;
                    break;
                }
            }
            if (!conflict) {
                break;
            }
            color = (color + 1u) % kPaletteCount;
        }
        colors[i] = color;
    }
}

// Sudden death changes the KO stop condition. At timeout both simultaneous
// fighters contribute surviving HP in either mode. A tie within one team is irrelevant.
constexpr uint8_t computeTeamTimeOverWinner(const int32_t hp[kSlotCount], const bool ko[kSlotCount],
                                            bool /*suddenDeath*/) noexcept {
    int64_t total[kTeamCount]{};
    for (uint32_t i = 0; i < kSlotCount; ++i) {
        if (!ko[i] && hp[i] > 0) {
            total[i & 1u] += hp[i];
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

// --- Session State Machine ---

struct TeamPick {
    uint32_t charId = 0;
    uint32_t moon = 0;
    uint32_t color = 0;
    bool valid = false;

    constexpr bool isReady() const noexcept {
        return valid && color < kPaletteCount && isTeamPlayableChar(charId) &&
               isAllowedMoonForChar(charId, moon);
    }
};

enum class TeamPhase : uint8_t { Idle, Menu, Css, Battle, ReplayBrowser, ReplayPlayback };

struct TeamSession {
    TeamPhase phase = TeamPhase::Idle;
    TeamConfig config{};
    TeamConfig activeBattleConfig{};
    TeamPick picks[kTeamCount][2]{}; // [team][main, partner]
    uint32_t cssStep[kTeamCount]{};  // 0=main, 1=partner, 2=locked
    uint32_t cssOwnerPort[kTeamCount]{};
    std::array<SlotControl, kSlotCount> baseControls = defaultSlotControls(TeamMatchup::OnePvsCpu);
    std::array<SlotControl, kSlotCount> roundControls = baseControls;
    std::array<bool, kTeamCount> roundTookOver{};
    std::array<uint32_t, kTeamCount> takeoverBannerTicks{};
    uint32_t winnerCharId = UINT32_MAX;
    uint32_t loserCharId = UINT32_MAX;
    uint32_t winnerTeam = 0xFFu;
    bool battleActive = false;
    bool replayOwned = false;

    bool isActive() const noexcept {
        return phase != TeamPhase::Idle;
    }

    bool isCssActive() const noexcept {
        return phase == TeamPhase::Css;
    }

    bool isBattleActive() const noexcept {
        return battleActive && (phase == TeamPhase::Battle || phase == TeamPhase::ReplayPlayback);
    }

    void resetSession() noexcept {
        const TeamConfig saved = config;
        *this = {};
        config = saved;
    }

    void resetRoundControls() noexcept {
        team::resetRoundControls(baseControls, roundControls, roundTookOver);
        takeoverBannerTicks = {};
    }

    void beginCss(uint32_t menuPort = 0) noexcept {
        resetSession();
        normalizeTeamConfig(config);
        phase = TeamPhase::Css;
        baseControls = defaultSlotControls(static_cast<TeamMatchup>(config.matchup));
        resetRoundControls();
        for (uint32_t t = 0; t < kTeamCount; ++t) {
            // The menu controller picks CPU-only sides. A human also picks their CPU partner.
            cssOwnerPort[t] = baseControls[t].cpu
                                  ? (menuPort < kSlotCount ? menuPort : 0u)
                                  : static_cast<uint32_t>(baseControls[t].humanPort);
        }
    }

    bool lockCssPick(uint32_t side, const TeamPick& pick) noexcept {
        if (!isCssActive() || side >= kTeamCount || cssStep[side] >= 2u || !pick.isReady()) {
            return false;
        }
        picks[side][cssStep[side]++] = pick;
        const auto& partner = baseControls[side + 2u];
        if (!partner.cpu) {
            cssOwnerPort[side] = static_cast<uint32_t>(partner.humanPort);
        }
        return true;
    }

    bool lockCssPick(uint32_t side, uint32_t charId, uint32_t moon, uint32_t color) noexcept {
        return lockCssPick(side, {charId, moon, color, true});
    }

    bool cancelCssPick(uint32_t side) noexcept {
        if (!isCssActive() || side >= kTeamCount || cssStep[side] == 0) {
            return false;
        }
        const uint32_t step = --cssStep[side];
        picks[side][step] = {};
        const auto& owner = baseControls[side + 2u * step];
        if (!owner.cpu) {
            cssOwnerPort[side] = static_cast<uint32_t>(owner.humanPort);
        }
        return true;
    }

    bool isReadyToCommit() const noexcept {
        if (!isCssActive()) {
            return false;
        }
        for (uint32_t t = 0; t < kTeamCount; ++t) {
            if (cssStep[t] != 2u || !picks[t][0].isReady() || !picks[t][1].isReady()) {
                return false;
            }
        }
        return true;
    }

    // Resolve once in native order and keep the replay/HUD picks identical to the committed slots.
    bool commitPicksToSlots(TeamPick slots[kSlotCount]) noexcept {
        if (!slots || !isReadyToCommit()) {
            return false;
        }
        uint32_t cids[kSlotCount]{}, colors[kSlotCount]{};
        for (uint32_t i = 0; i < kSlotCount; ++i) {
            const auto& pick = picks[i & 1u][i / 2u];
            cids[i] = pick.charId;
            colors[i] = pick.color;
        }
        resolveFourWayTeamColors(cids, colors);
        for (uint32_t i = 0; i < kSlotCount; ++i) {
            auto& pick = picks[i & 1u][i / 2u];
            pick.color = colors[i];
            slots[i] = pick;
        }
        return true;
    }

    void beginRound() noexcept {
        resetRoundControls();
        winnerCharId = loserCharId = UINT32_MAX;
        winnerTeam = 0xFFu;
    }

    // Playback supplies activeBattleConfig and sets replayOwned before entering battle.
    void beginBattle() noexcept {
        if (!replayOwned) {
            activeBattleConfig = config;
        }
        normalizeTeamConfig(activeBattleConfig);
        baseControls = defaultSlotControls(static_cast<TeamMatchup>(activeBattleConfig.matchup));
        phase = replayOwned ? TeamPhase::ReplayPlayback : TeamPhase::Battle;
        battleActive = true;
        beginRound();
    }

    TakeoverResult evaluateTakeover(const std::array<bool, kSlotCount>& alive) noexcept {
        if (!isBattleActive()) {
            return {};
        }
        const auto result = evaluateTeamTakeover(alive, activeBattleConfig.takeoverOnKo,
                                                 roundControls, roundTookOver);
        if (result.happened) {
            takeoverBannerTicks[result.toSlot & 1u] = kTakeoverBannerTicks;
        }
        return result;
    }
};

} // namespace team
