#pragma once
// Shared fighter roster, Moon/color rules, CSS boss grids, HUD labels, and four-way palette resolver.
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace fighters {
// --- Roster, Moon & Palette Constants ---
constexpr int kMoonCount = 3; // Standard Moons only (Random and v1 replays)
constexpr uint32_t kEclipseRawMoon = 9;
constexpr uint32_t kDisplayMoonCount = 4;
constexpr int kColorCount = 36; // 0..35 palettes per character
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

// --- Character Select Grids & Bitmasks ---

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

template <std::size_t N>
constexpr uint64_t charBitmask(const std::array<uint32_t, N>& ids) noexcept {
    uint64_t mask = 0;
    for (uint32_t id : ids) {
        if (id < 64u) {
            mask |= uint64_t{1} << id;
        }
    }
    return mask;
}

inline constexpr uint64_t kSoloRosterMask = charBitmask(kSoloRoster);
inline constexpr uint64_t kSoloRandomRosterMask = charBitmask(kSoloRandomRoster);
inline constexpr uint64_t kDisallowedDuoMask = charBitmask(kDisallowedDuoChars);
inline constexpr uint64_t kGiantBossMask =
    (uint64_t{1} << 16) | (uint64_t{1} << 27) | (uint64_t{1} << 32);

// --- Character & Moon Predicates ---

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
    if (cid == 16u) {
        return rawMoon == kEclipseRawMoon;
    }
    if (cid == 32u) {
        return rawMoon == 0u || rawMoon == kEclipseRawMoon;
    }
    return moonDisplayIndex(rawMoon) < kDisplayMoonCount &&
           (cid == 27u || isRandomEligibleChar(cid) || isDisallowedDuoChar(cid));
}

// Both v2 formats store the committed physical colors. Only fixed-palette
// fighters can repeat a (character, color) pair in the four native slots.
template <class Slot> constexpr bool validCommittedSoloSlots(const Slot (&slots)[4]) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        const auto& s = slots[i];
        if (!isTagPlayableChar(s.charId) || !isAllowedMoonForChar(s.charId, s.moon) ||
            s.color >= kColorCount) {
            return false;
        }
        if (isGiantBossChar(s.charId)) {
            if (s.color != 0) {
                return false;
            }
            continue;
        }
        for (unsigned j = 0; j < i; ++j) {
            if (slots[j].charId == s.charId && slots[j].color == s.color) {
                return false;
            }
        }
    }
    return true;
}

// --- HUD Labels, Picks & Grid Index ---

// Compact ASCII HUD names for AACC gauge01.png partner bar (<= 8 chars, fits cleanly inside 80px).
constexpr std::string_view shortHudLabel(uint32_t cid) noexcept {
    using namespace std::string_view_literals;
    switch (cid) {
    case 0:
        return "SION"sv;
    case 1:
        return "ARCUEID"sv;
    case 2:
        return "CIEL"sv;
    case 3:
        return "AKIHA"sv;
    case 5:
        return "HISUI"sv;
    case 6:
        return "KOHAKU"sv;
    case 7:
        return "SHIKI"sv;
    case 8:
        return "MIYAKO"sv;
    case 9:
        return "WARAKIA"sv;
    case 10:
        return "NERO"sv;
    case 11:
        return "V.SION"sv;
    case 12:
        return "W.ARC"sv;
    case 13:
        return "V.AKIHA"sv;
    case 14:
        return "M.HISUI"sv;
    case 15:
        return "NANAYA"sv;
    case 16:
        return "G.AKIHA"sv;
    case 17:
        return "SATSUKI"sv;
    case 18:
        return "LEN"sv;
    case 19:
        return "P.CIEL"sv;
    case 20:
        return "NECO"sv;
    case 22:
        return "AOKO"sv;
    case 23:
        return "W.LEN"sv;
    case 25:
        return "N.CHAOS"sv;
    case 27:
        return "G666"sv;
    case 28:
        return "KISHIMA"sv;
    case 29:
        return "S.AKIHA"sv;
    case 30:
        return "RIES"sv;
    case 31:
        return "ROA"sv;
    case 32:
        return "HERMES"sv;
    case 33:
        return "RYOUGI"sv;
    case 51:
        return "A.EARTH"sv;
    default:
        return "PARTNER"sv;
    }
}

constexpr const char* shortHudName(uint32_t cid) noexcept {
    return shortHudLabel(cid).data();
}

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

struct GridIndex {
    std::array<int8_t, 100> first{};

    constexpr GridIndex() noexcept {
        for (auto& cell : first) {
            cell = -1;
        }
    }

    constexpr void add(int cid, int cell) noexcept {
        if (static_cast<unsigned>(cid) < first.size() && first[cid] < 0) {
            first[cid] = static_cast<int8_t>(cell);
        }
    }

    constexpr int find(unsigned cid) const noexcept {
        return cid < first.size() ? first[cid] : -1;
    }
};

inline constexpr GridIndex kVsIndex = [] {
    GridIndex index;
    for (int i = 0; i < 63; ++i) {
        index.add(kVsBossGrid[i], i);
    }
    return index;
}();
static_assert(kVsIndex.find(99) == 58 && kVsIndex.find(4) == 19 && kVsIndex.find(~0u) == -1);
} // namespace fighters
