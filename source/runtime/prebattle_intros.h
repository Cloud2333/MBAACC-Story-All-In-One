#pragma once
// First-round decisions only. The adapter owns game memory, object provenance,
// PAT/frame dispatch and the lifetime of the local battle or replay.
#include "tag/tag_state.h"

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace prebattle {

enum class IntroModeKind : uint8_t { None = 0, VsLocal = 1, TagLocal = 2 };
enum class IntroEra : uint8_t { Aacc = 0, Ps2Aa = 1, Mbac = 2, React = 3, Mb2002 = 4 };

// Stable wire IDs. The script adapter resolves these against its own assets.
enum class IntroVariantId : uint16_t {
    DefaultAacc = 0,
    AkihaKohaku_ReactMbac = 1,
    AkihaKohaku_Mb2002 = 2,
    AkaAkihaShiki_Mb2002 = 3,
    ShikiArc_Mb2002 = 4,
    ShikiArc_ReactMbac = 5,
    ShikiNanaya_Mb2002 = 6,
    ShikiNanaya_ReactMbac = 7,
    HisuiShiki_Legacy = 8,
    GAkihaShiki_React = 9,
    NeroG666_Mbac = 10,
    MiyakoRare_Mb2002 = 11,
    MechHisuiRare_Legacy = 12,
    DuoMechNeco_Ps2Aa = 13,
    DuoKohakuMech_Ps2Aa = 14,
    ArchetypeEarthMirror_Unlock = 15,
    ArchetypeEarth_Ps2BArc = 16,
    CielSerious_Mb2002 = 17,
    CielSerious_ReactMbac = 18
};

enum class IntroScope : uint8_t { Native, Coupled, Solo, Rare, VsDuo };

struct IntroVariant {
    IntroVariantId id;
    IntroScope scope;
    uint8_t actorCid;
    uint8_t opponentCid;
    uint32_t eraMask;
    const char* voice1;
    const char* voice2;
};

constexpr uint32_t eraBit(IntroEra era) noexcept { return 1u << static_cast<unsigned>(era); }

inline constexpr auto kIntroRegistry = [] {
    using Id = IntroVariantId;
    using Scope = IntroScope;
    constexpr uint8_t any = 0xFF;
    constexpr auto aacc = eraBit(IntroEra::Aacc);
    constexpr auto ps2 = eraBit(IntroEra::Ps2Aa);
    constexpr auto mbac = eraBit(IntroEra::Mbac);
    constexpr auto react = eraBit(IntroEra::React);
    constexpr auto mb = eraBit(IntroEra::Mb2002);
    constexpr auto legacy = react | mbac;
    return std::array<IntroVariant, 19>{{
        {Id::DefaultAacc, Scope::Native, any, any, aacc, nullptr, nullptr}, // PAT 50
        {Id::AkihaKohaku_ReactMbac, Scope::Coupled, 3, 6, legacy, "akiha52_ra", "kohaku61_ra"}, // frame 8
        {Id::AkihaKohaku_Mb2002, Scope::Coupled, 3, 6, mb, "akiha52_02", "kohaku61_02"}, // frame 8
        {Id::AkaAkihaShiki_Mb2002, Scope::Solo, 13, 7, mb, "akaakiha36_02", nullptr},
        {Id::ShikiArc_Mb2002, Scope::Coupled, 7, 1, mb, "shiki48_02", "arc46_02"},
        {Id::ShikiArc_ReactMbac, Scope::Coupled, 7, 1, legacy, "shiki06_ac", "arc05_ra"},
        {Id::ShikiNanaya_Mb2002, Scope::Coupled, 7, 15, mb, "shiki49_02", nullptr},
        {Id::ShikiNanaya_ReactMbac, Scope::Coupled, 7, 15, legacy, "shiki05_ra", nullptr},
        {Id::HisuiShiki_Legacy, Scope::Solo, 5, 7, mb | legacy, "hisui46_leg", nullptr},
        {Id::GAkihaShiki_React, Scope::Coupled, 16, 7, react, "gakiha95", nullptr}, // Shiki PAT 48
        {Id::NeroG666_Mbac, Scope::Solo, 10, 27, mbac, "nero52", nullptr}, // PAT 46
        {Id::MiyakoRare_Mb2002, Scope::Rare, 8, any, mb, "miyako41_02", nullptr}, // 80/81/82
        {Id::MechHisuiRare_Legacy, Scope::Rare, 14, any, legacy | ps2, "m_hisui45_ra", "m_hisui46_ra"}, // PAT 237
        {Id::DuoMechNeco_Ps2Aa, Scope::VsDuo, 34, any, ps2, "m_hisui_b0aa500", "neco_b0aa502"},
        {Id::DuoKohakuMech_Ps2Aa, Scope::VsDuo, 35, any, ps2, "kohaku_b0aa500", "m_hisui_b0aa600"},
        {Id::ArchetypeEarthMirror_Unlock, Scope::Coupled, 51, 51, aacc, nullptr, nullptr}, // IF32 exchange
        {Id::ArchetypeEarth_Ps2BArc, Scope::Solo, 51, any, ps2, "sarc_b2aa000", nullptr},
        {Id::CielSerious_Mb2002, Scope::Rare, 2, any, mb, "ciel48_02", "ciel56"}, // frame 32
        {Id::CielSerious_ReactMbac, Scope::Rare, 2, any, legacy, "ciel48_ra", "ciel56"} // frame 32
    }};
}();

struct IntroCandidate {
    IntroVariantId sideVariant[2]{};
    uint8_t nativeSkit[2]{}; // zero-based for native 34/35 only
};

struct IntroCandidates {
    // At most five native skits plus one PS2 skit per side.
    std::array<IntroCandidate, 6 * 6> items{};
    uint32_t count = 0;

    constexpr bool contains(IntroVariantId p1, IntroVariantId p2) const noexcept {
        for (uint32_t i = 0; i < count; ++i)
            if (items[i].sideVariant[0] == p1 && items[i].sideVariant[1] == p2) return true;
        return false;
    }
};

namespace detail {

constexpr bool validStarter(IntroModeKind mode, uint32_t cid) noexcept {
    return (mode == IntroModeKind::VsLocal || mode == IntroModeKind::TagLocal) &&
           (tag::isTagPlayableChar(cid) || (mode == IntroModeKind::VsLocal && tag::isDisallowedDuoChar(cid)));
}

// Protect both native IF21 and directed E9 conditions. Shiki also addresses
// Mech-Hisui even though her own PAT 50 has no explicit opponent test.
constexpr bool keepNativeBanter(uint32_t actor, uint32_t opponent) noexcept {
    if (actor == 8) return opponent == 3 || opponent == 7 || opponent == 20;
    if (actor == 14) return opponent == 7;
    if (actor == 2) {
        switch (opponent) {
        case 7: case 9: case 10: case 11: case 12: case 15: case 17: case 28: case 31: case 51:
            return true;
        }
    }
    return false;
}

struct SideChoice {
    IntroVariantId id;
    uint8_t skit;
};

struct SideChoices {
    std::array<SideChoice, 6> items{};
    uint32_t count = 1; // DefaultAacc
};

} // namespace detail

constexpr IntroCandidates listMatchIntros(IntroModeKind mode, uint32_t p1Cid, uint32_t p2Cid) noexcept {
    IntroCandidates result{};
    if (!detail::validStarter(mode, p1Cid) || !detail::validStarter(mode, p2Cid)) return result;
    detail::SideChoices left{};
    detail::SideChoices right{};
    const auto addSolo = [&](detail::SideChoices& dst, uint32_t actor, uint32_t opponent, const IntroVariant& v) {
        if (v.actorCid != actor || (v.opponentCid != 0xFF && v.opponentCid != opponent)) return;
        if (v.scope == IntroScope::Rare && detail::keepNativeBanter(actor, opponent)) return;
        if (v.scope == IntroScope::VsDuo) {
            if (mode != IntroModeKind::VsLocal) return;
            for (uint8_t s = 1; s < 5; ++s) dst.items[dst.count++] = {IntroVariantId::DefaultAacc, s};
        }
        dst.items[dst.count++] = {v.id, 0};
    };
    result.count = 1; // Native / native
    for (std::size_t i = 1; i < kIntroRegistry.size(); ++i) {
        const auto& v = kIntroRegistry[i];
        if (v.scope == IntroScope::Coupled) {
            if ((v.actorCid == p1Cid && v.opponentCid == p2Cid) ||
                (v.actorCid == p2Cid && v.opponentCid == p1Cid))
                result.items[result.count++] = {{v.id, v.id}, {}};
        } else {
            addSolo(left, p1Cid, p2Cid, v);
            addSolo(right, p2Cid, p1Cid, v);
        }
    }
    if (result.count > 1) {
        // In a mirror the PS2 solo must also run on both sides or neither.
        constexpr auto ps2 = IntroVariantId::ArchetypeEarth_Ps2BArc;
        if (p1Cid == 51 && p2Cid == 51) result.items[result.count++] = {{ps2, ps2}, {}};
        return result;
    }

    result.count = 0;
    for (uint32_t i = 0; i < left.count; ++i) {
        for (uint32_t j = 0; j < right.count; ++j) {
            const auto a = left.items[i], b = right.items[j];
            result.items[result.count++] = {{a.id, b.id}, {a.skit, b.skit}};
        }
    }
    return result;
}

struct IntroDecision {
    IntroVariantId sideVariant[2]{};
    uint32_t introSubSeed = 0; // zero signals an invalid draw
};

// The low two base-five digits of a duo sub-seed identify the native skits.
// Consult this only for DefaultAacc on 34/35. All other decisions keep the full seed.
constexpr uint32_t nativeDuoSkit(uint32_t subSeed, uint32_t side) noexcept {
    return side > 1 ? UINT32_MAX : (subSeed / (side ? 5u : 1u)) % 5u;
}

struct IntroSelector {
    explicit IntroSelector(uint32_t seed = static_cast<uint32_t>(
        std::chrono::steady_clock::now().time_since_epoch().count())) noexcept
        : state(seed ? seed : 0x9E3779B9u) {}

    uint32_t state;
    IntroModeKind previousMode = IntroModeKind::None;
    uint32_t previousCid[2]{};
    uint32_t previousIndex = 0;

    uint32_t next() noexcept {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return state;
    }

    // xorshift32 visits 1..UINT32_MAX. Reject the incomplete last bucket.
    uint32_t uniform(uint32_t count) noexcept {
        if (count < 2u) return 0;
        const uint32_t limit = UINT32_MAX - UINT32_MAX % count;
        uint32_t value = next();
        while (value > limit) value = next();
        return (value - 1u) % count;
    }
};

inline IntroDecision selectMatchIntro(IntroSelector& rng, IntroModeKind mode,
                                      uint32_t p1Cid, uint32_t p2Cid) noexcept {
    // Canonical order gives each decision a stable index even if the players
    // switch sides. Restore physical P1/P2 order before encoding the result.
    const unsigned p1 = p1Cid > p2Cid ? 1u : 0u;
    const unsigned p2 = p1 ^ 1u;
    const uint32_t first = p1 ? p2Cid : p1Cid;
    const uint32_t second = p1 ? p1Cid : p2Cid;
    const auto pool = listMatchIntros(mode, first, second);
    if (!pool.count) return {};
    const bool skip = pool.count > 1 && mode == rng.previousMode &&
                      first == rng.previousCid[0] && second == rng.previousCid[1];
    uint32_t index = rng.uniform(pool.count - (skip ? 1u : 0u));
    if (skip && index >= rng.previousIndex) ++index;
    const auto& c = pool.items[index];
    rng.previousMode = mode;
    rng.previousCid[0] = first;
    rng.previousCid[1] = second;
    rng.previousIndex = index;

    const bool duo = p1Cid == 34 || p1Cid == 35 || p2Cid == 34 || p2Cid == 35;
    const uint32_t seed = duo ? 25u * (1u + rng.uniform((UINT32_MAX - 24u) / 25u)) +
                                c.nativeSkit[p1] + 5u * c.nativeSkit[p2] : rng.next();
    return {{c.sideVariant[p1], c.sideVariant[p2]}, seed};
}

// v1 is a little-endian sibling file. Neither the native bytes nor the TAG
// footer (including its reserved fields) are changed.
inline constexpr uint32_t kIntroMagic = 0x4E49424Du;     // MBIN
inline constexpr uint32_t kIntroTailMagic = 0x31524249u; // IBR1
inline constexpr uint32_t kIntroVersion = 1;
inline constexpr uint32_t kTagIf21Restored = 1u;
inline constexpr uint32_t kE9StarterOnly = 2u;

struct IntroReplaySidecar {
    uint32_t magic;
    uint32_t version;
    uint32_t flags;
    uint32_t replayFileSize;
    uint32_t nativePayloadCrc32; // full file, including any TAG footer
    uint8_t modeKind;
    uint8_t stageId;
    uint16_t reserved0;
    uint8_t p1StarterCid;
    uint8_t p2StarterCid;
    uint8_t reserved1[2];
    uint16_t p1VariantId;
    uint16_t p2VariantId;
    uint32_t introSubSeed;
    uint32_t reserved2[5];
    uint32_t crc32;
    uint32_t tailMagic;
};

static_assert(sizeof(IntroReplaySidecar) == 64 && std::is_trivial_v<IntroReplaySidecar> &&
              std::is_standard_layout_v<IntroReplaySidecar> && std::is_trivially_copyable_v<IntroReplaySidecar>);
static_assert(offsetof(IntroReplaySidecar, magic) == 0 && offsetof(IntroReplaySidecar, version) == 4 &&
              offsetof(IntroReplaySidecar, flags) == 8 && offsetof(IntroReplaySidecar, replayFileSize) == 12 &&
              offsetof(IntroReplaySidecar, nativePayloadCrc32) == 16 && offsetof(IntroReplaySidecar, modeKind) == 20 &&
              offsetof(IntroReplaySidecar, stageId) == 21 && offsetof(IntroReplaySidecar, reserved0) == 22 &&
              offsetof(IntroReplaySidecar, p1StarterCid) == 24 && offsetof(IntroReplaySidecar, p2StarterCid) == 25 &&
              offsetof(IntroReplaySidecar, reserved1) == 26 && offsetof(IntroReplaySidecar, p1VariantId) == 28 &&
              offsetof(IntroReplaySidecar, p2VariantId) == 30 && offsetof(IntroReplaySidecar, introSubSeed) == 32 &&
              offsetof(IntroReplaySidecar, reserved2) == 36 && offsetof(IntroReplaySidecar, crc32) == 56 &&
              offsetof(IntroReplaySidecar, tailMagic) == 60);

inline uint32_t crc32Bytes(const void* data, std::size_t length, uint32_t previous = 0) noexcept {
    static constexpr auto table = [] {
        std::array<uint32_t, 256> values{};
        for (uint32_t i = 0; i < values.size(); ++i) {
            uint32_t x = i;
            for (unsigned bit = 0; bit < 8; ++bit) x = (x >> 1) ^ ((x & 1u) ? 0xEDB88320u : 0u);
            values[i] = x;
        }
        return values;
    }();
    const auto* bytes = static_cast<const uint8_t*>(data);
    uint32_t crc = ~previous;
    for (std::size_t i = 0; i < length; ++i) crc = table[(crc ^ bytes[i]) & 255u] ^ (crc >> 8);
    return ~crc;
}

inline void finalizeSidecar(IntroReplaySidecar& s) noexcept {
    s.magic = kIntroMagic;
    s.version = kIntroVersion;
    s.tailMagic = kIntroTailMagic;
    s.crc32 = crc32Bytes(&s, offsetof(IntroReplaySidecar, crc32));
}

namespace detail {

constexpr uint32_t flagsForMode(IntroModeKind mode) noexcept {
    // Never restore IF21 with unconstrained reserve matching.
    return mode == IntroModeKind::TagLocal ? kTagIf21Restored | kE9StarterOnly : 0u;
}

inline bool validRecord(const IntroReplaySidecar& s) noexcept {
    const auto mode = static_cast<IntroModeKind>(s.modeKind);
    if (s.magic != kIntroMagic || s.version != kIntroVersion || s.tailMagic != kIntroTailMagic ||
        s.flags != flagsForMode(mode) || s.stageId >= 99 || s.reserved0 || s.reserved1[0] || s.reserved1[1] ||
        s.crc32 != crc32Bytes(&s, offsetof(IntroReplaySidecar, crc32))) return false;
    for (uint32_t word : s.reserved2)
        if (word) return false;
    const auto choices = listMatchIntros(mode, s.p1StarterCid, s.p2StarterCid);
    return choices.contains(static_cast<IntroVariantId>(s.p1VariantId), static_cast<IntroVariantId>(s.p2VariantId));
}

} // namespace detail

inline bool validateSidecar(const IntroReplaySidecar& s) noexcept {
    return s.replayFileSize != 0 && detail::validRecord(s);
}

inline bool sidecarMatchesReplay(const IntroReplaySidecar& s, uint64_t actualRepSize, uint32_t actualRepCrc32,
                                 IntroModeKind expectedMode, uint32_t p1Cid, uint32_t p2Cid) noexcept {
    return s.replayFileSize == actualRepSize && s.nativePayloadCrc32 == actualRepCrc32 &&
           s.modeKind == static_cast<uint8_t>(expectedMode) && s.p1StarterCid == p1Cid &&
           s.p2StarterCid == p2Cid && validateSidecar(s);
}

// Set the owner only from the committed local battle or playback route.
// Several unrelated screens temporarily use mode 1.
enum class IntroOwner : uint8_t { None, Player, Cpu, CpuPair, TagBattle, Replay };

struct IntroModeContext {
    IntroOwner owner = IntroOwner::None;
    uint32_t mode = 0;
    uint32_t recording = 0;
    uint32_t storyEdition = 0;
    uint32_t storyOffFlag = 0;
    uint32_t autoCvcFlag = 0;
    uint32_t roundIndex = 0;
    bool survival = false;
    bool team = false;
    bool tag = false; // active TAG battle, including restored TAG playback
    bool net = false;
    bool demo = false;
    bool arcade = false;
    bool scripted = false;
    bool bossRush = false;
    bool vn = false;
    bool drama = false;
    bool heroine12 = false;
    bool winDemo = false;
    bool replayBrowser = false;
};

struct IntroReplayBinding {
    const IntroReplaySidecar* sidecar = nullptr;
    uint64_t actualRepSize = 0;
    uint32_t actualRepCrc32 = 0;
    uint32_t p1Cid = UINT32_MAX;
    uint32_t p2Cid = UINT32_MAX;
    uint32_t stageId = UINT32_MAX;
};

inline bool isAuthorizedIntroMode(const IntroModeContext& c, const IntroReplayBinding& replay = {}) noexcept {
    if (c.roundIndex || c.storyEdition || c.storyOffFlag || c.autoCvcFlag || c.survival || c.team ||
        c.net || c.demo || c.arcade || c.scripted || c.bossRush || c.vn || c.drama || c.heroine12 ||
        c.winDemo || c.replayBrowser) return false;
    if (c.recording == 2) {
        // Native playback restores VS mode 1, then the TAG adapter restores 0x101.
        if (c.owner != IntroOwner::Replay || c.mode != (c.tag ? 0x101u : 1u) || !replay.sidecar ||
            replay.sidecar->stageId != replay.stageId) return false;
        return sidecarMatchesReplay(*replay.sidecar, replay.actualRepSize, replay.actualRepCrc32,
            c.tag ? IntroModeKind::TagLocal : IntroModeKind::VsLocal, replay.p1Cid, replay.p2Cid);
    }
    if (c.recording != 1 || replay.sidecar) return false;
    if (c.tag) return c.owner == IntroOwner::TagBattle && c.mode == 0x101;
    return (c.owner == IntroOwner::Player && c.mode == 1) ||
           (c.owner == IntroOwner::Cpu && c.mode == 0x11) ||
           (c.owner == IntroOwner::CpuPair && c.mode == 0x12);
}

struct IntroSession {
    bool active = false;
    IntroModeKind modeKind = IntroModeKind::None;
    bool fromReplaySidecar = false;
    bool tagIf21Restored = false;
    bool e9StarterOnly = false;
    uint32_t starterSlot[2]{};
    uint32_t starterCid[2]{};
    IntroVariantId sideVariant[2]{};
    uint32_t introSubSeed = 0;
    uint32_t matchGeneration = 0;
    bool sideApplied[2]{};
    bool introCompleted = false;
    bool hasLastMatchRecord = false;
    IntroReplaySidecar lastMatchRecord{};

    IntroSession() noexcept = default;
    explicit IntroSession(uint32_t seed) noexcept : selector(seed) {}

    // Call once at the authorized round-zero entry. A repeated entry cannot
    // redraw or replace a decision already being applied.
    bool beginLiveMatch(IntroModeKind mode, uint32_t p1Slot, uint32_t p1Cid,
                        uint32_t p2Slot, uint32_t p2Cid, uint32_t stageId) noexcept {
        if (active) return false;
        resetAll();
        if (!validSlots(mode, p1Slot, p2Slot) || stageId >= 99) return false;
        const auto decision = selectMatchIntro(selector, mode, p1Cid, p2Cid);
        if (!decision.introSubSeed) return false;
        auto& s = lastMatchRecord;
        s.flags = detail::flagsForMode(mode);
        s.modeKind = static_cast<uint8_t>(mode);
        s.stageId = static_cast<uint8_t>(stageId);
        s.p1StarterCid = static_cast<uint8_t>(p1Cid);
        s.p2StarterCid = static_cast<uint8_t>(p2Cid);
        s.p1VariantId = static_cast<uint16_t>(decision.sideVariant[0]);
        s.p2VariantId = static_cast<uint16_t>(decision.sideVariant[1]);
        s.introSubSeed = decision.introSubSeed;
        finalizeSidecar(s); // size/CRC stay unbound until the stock writer has closed
        hasLastMatchRecord = true;
        activate(s, p1Slot, p2Slot, false);
        return true;
    }

    // Pass only the record matched by readAndVerifySidecarForReplay and
    // isAuthorizedIntroMode for this playback. Never enqueue a playback for save.
    bool beginReplayMatch(const IntroReplaySidecar& sidecar, uint32_t p1Slot, uint32_t p2Slot) noexcept {
        if (active) return false;
        const auto s = sidecar;
        resetAll();
        if (!validateSidecar(s) || !validSlots(static_cast<IntroModeKind>(s.modeKind), p1Slot, p2Slot))
            return false;
        activate(s, p1Slot, p2Slot, true);
        return true;
    }

    void clearRoundIntro() noexcept {
        active = fromReplaySidecar = tagIf21Restored = e9StarterOnly = false;
        roundInitGeneration = 0;
        modeKind = IntroModeKind::None;
        starterSlot[0] = starterSlot[1] = starterCid[0] = starterCid[1] = 0;
        sideVariant[0] = sideVariant[1] = IntroVariantId::DefaultAacc;
        introSubSeed = 0;
        sideApplied[0] = sideApplied[1] = false;
        introCompleted = true;
    }

    void resetAll() noexcept {
        clearRoundIntro();
        matchGeneration = 0;
        introCompleted = hasLastMatchRecord = false;
        lastMatchRecord = {};
    }

    bool isStarterSlot(uint32_t slot) const noexcept {
        return active && (slot == starterSlot[0] || slot == starterSlot[1]);
    }

    uint32_t opponentStarterSlot(uint32_t side) const noexcept {
        return active && side < 2 ? starterSlot[side ^ 1u] : UINT32_MAX;
    }

    uint32_t opponentStarterCid(uint32_t side) const noexcept {
        return active && side < 2 ? starterCid[side ^ 1u] : UINT32_MAX;
    }

    bool markSideApplied(uint32_t slot, uint32_t generation) noexcept {
        if (!isStarterSlot(slot) || generation != matchGeneration) return false;
        const unsigned side = slot == starterSlot[0] ? 0u : 1u;
        if (sideApplied[side]) return false;
        sideApplied[side] = true;
        return true;
    }

    // Wrap only the native 47DC40 call. Its first frame may execute before
    // 47E142 sets phase 2. A re-entrant reset must not authorize a new match.
    template<class Init>
    void duringRoundInit(Init&& init) noexcept(noexcept(init())) {
        struct Restore {
            uint32_t& current;
            uint32_t previous;
            ~Restore() { current = previous; }
        } restore{roundInitGeneration, roundInitGeneration};
        roundInitGeneration = active ? matchGeneration : 0;
        init();
    }

    bool shouldAllowTagIf21(uint32_t fighterSlot, uint32_t roundIndex, uint32_t battlePhase) const noexcept {
        return tagIf21Restored && inTagIntro(fighterSlot, roundIndex, battlePhase);
    }

    bool shouldRestrictE9ToStarter(uint32_t fighterSlot, uint32_t roundIndex, uint32_t battlePhase) const noexcept {
        return e9StarterOnly && inTagIntro(fighterSlot, roundIndex, battlePhase);
    }

private:
    // Retain the independent sequence and non-repeating generation counter
    // across CSS resets. Neither owns any pending battle or replay state.
    IntroSelector selector{};
    uint32_t serial = 0;
    uint32_t roundInitGeneration = 0;

    static bool validSlots(IntroModeKind mode, uint32_t p1, uint32_t p2) noexcept {
        if (mode == IntroModeKind::VsLocal) return p1 == 0 && p2 == 1;
        return mode == IntroModeKind::TagLocal && (p1 == 0 || p1 == 2) && (p2 == 1 || p2 == 3);
    }

    bool inTagIntro(uint32_t slot, uint32_t round, uint32_t phase) const noexcept {
        const bool firstFrame = phase < 2 && roundInitGeneration && roundInitGeneration == matchGeneration;
        return modeKind == IntroModeKind::TagLocal && !round && (phase == 2 || firstFrame) && isStarterSlot(slot);
    }

    void activate(const IntroReplaySidecar& s, uint32_t p1Slot, uint32_t p2Slot, bool replay) noexcept {
        if (!++serial) ++serial;
        matchGeneration = serial;
        modeKind = static_cast<IntroModeKind>(s.modeKind);
        fromReplaySidecar = replay;
        tagIf21Restored = (s.flags & kTagIf21Restored) != 0;
        e9StarterOnly = (s.flags & kE9StarterOnly) != 0;
        starterSlot[0] = p1Slot;
        starterSlot[1] = p2Slot;
        starterCid[0] = s.p1StarterCid;
        starterCid[1] = s.p2StarterCid;
        sideVariant[0] = static_cast<IntroVariantId>(s.p1VariantId);
        sideVariant[1] = static_cast<IntroVariantId>(s.p2VariantId);
        introSubSeed = s.introSubSeed;
        active = true;
    }
};

template<class Char>
inline bool validSidecarReplayPathView(std::basic_string_view<Char> path) noexcept {
    const auto separator = [](Char c) { return c == Char('/') || c == Char('\\'); };
    if (path.size() < 5) return false;
    for (Char c : path) {
        if (c == Char('<') || c == Char('>') || c == Char('"') || c == Char('|') ||
            c == Char('?') || c == Char('*')) return false;
    }
    if (separator(path[0]) && separator(path[1]) && path[2] == Char('.') && separator(path[3])) return false;
    std::size_t pos = 0;
    if (path[1] == Char(':')) {
        if (!((path[0] >= Char('a') && path[0] <= Char('z')) ||
              (path[0] >= Char('A') && path[0] <= Char('Z'))) ||
            !separator(path[2])) return false;
        pos = 3;
    }
    if (path.find(Char(':'), pos) != path.npos) return false; // drive-relative names and alternate streams
    for (;;) {
        std::size_t next = path.npos;
        for (std::size_t i = pos; i < path.size(); ++i) {
            if (separator(path[i])) { next = i; break; }
        }
        const auto part = path.substr(pos, next - pos);
        // Reject parent components and trailing dots/spaces that Win32 may trim.
        if (!(part.size() == 1 && part[0] == Char('.')) && !part.empty() &&
            (part.back() == Char(' ') || part.back() == Char('.'))) return false;
        if (next == path.npos) {
            if (part.size() < 5) return false;
            const auto ext = part.substr(part.size() - 4);
            return ext[0] == Char('.') && (ext[1] == Char('r') || ext[1] == Char('R')) &&
                   (ext[2] == Char('e') || ext[2] == Char('E')) &&
                   (ext[3] == Char('p') || ext[3] == Char('P'));
        }
        pos = next + 1;
    }
}

inline std::string sidecarPathForReplay(const char* repPath) noexcept {
    if (!repPath || !*repPath) return {};
#ifdef _WIN32
    // Decode under CP_ACP to UTF-16 so CP932/GBK DBCS trail bytes 0x5C/0x7C
    // are never misread as path separators or illegal pipe characters.
    wchar_t stackBuf[MAX_PATH];
    std::wstring heapBuf;
    std::wstring_view wide;
    int n = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, repPath, -1, stackBuf, MAX_PATH);
    if (n > 1) {
        wide = std::wstring_view(stackBuf, static_cast<std::size_t>(n - 1));
    } else if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
        const int need = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, repPath, -1, nullptr, 0);
        if (need <= 1) return {};
        try {
            heapBuf.resize(static_cast<std::size_t>(need));
        } catch (...) {
            return {};
        }
        if (MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, repPath, -1, heapBuf.data(), need) != need)
            return {};
        wide = std::wstring_view(heapBuf.data(), static_cast<std::size_t>(need - 1));
    } else {
        return {};
    }
    if (!validSidecarReplayPathView(wide)) return {};
#else
    if (!validSidecarReplayPathView(std::string_view(repPath))) return {};
#endif
    try {
        return std::string(repPath) + ".intro";
    } catch (...) {
        return {};
    }
}

#ifdef _WIN32
namespace detail {

// Keep the replay open without write/delete sharing until verification or
// publication finishes. The adapter has already accepted the native replay.
struct ReplayInput {
    HANDLE handle;

    explicit ReplayInput(const char* path) noexcept
        : handle(CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                             FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_SEQUENTIAL_SCAN, nullptr)) {}
    ReplayInput(const ReplayInput&) = delete;
    ReplayInput& operator=(const ReplayInput&) = delete;
    ~ReplayInput() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }

    uint32_t size() const noexcept {
        LARGE_INTEGER length{};
        if (handle == INVALID_HANDLE_VALUE || GetFileType(handle) != FILE_TYPE_DISK ||
            !GetFileSizeEx(handle, &length) || length.QuadPart <= 0 || length.QuadPart > UINT32_MAX) return 0;
        return static_cast<uint32_t>(length.QuadPart);
    }

    bool read(void* dst, DWORD count) const noexcept {
        DWORD n = 0;
        return ReadFile(handle, dst, count, &n, nullptr) && n == count;
    }

    bool checksum(uint32_t length, uint32_t& crc) const noexcept {
        uint8_t bytes[8192];
        crc = 0;
        while (length) {
            const DWORD chunk = length < sizeof(bytes) ? length : static_cast<DWORD>(sizeof(bytes));
            if (!read(bytes, chunk)) return false;
            crc = crc32Bytes(bytes, chunk, crc);
            length -= chunk;
        }
        return true;
    }
};

inline bool publishSidecar(const std::string& dest, const IntroReplaySidecar& s) {
    const auto prefix = dest + "." + std::to_string(GetCurrentProcessId()) +
                        "." + std::to_string(GetCurrentThreadId()) + ".";
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const auto tmp = prefix + std::to_string(attempt) + ".tmp";
        HANDLE file = CreateFileA(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                                  FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            return false;
        }
        DWORD n = 0;
        const bool written = WriteFile(file, &s, sizeof(s), &n, nullptr) && n == sizeof(s) &&
                             FlushFileBuffers(file);
        const BOOL closed = CloseHandle(file);
        if (written && closed && MoveFileExA(tmp.c_str(), dest.c_str(),
                                             MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        DeleteFileA(tmp.c_str());
        return false;
    }
    return false;
}

} // namespace detail

// Call after native save and, for TAG, after appending its final footer.
// Accept either a sealed pending record or a record already bound to this file.
// Never rebind a stale or corrupt on-disk decision.
inline bool writeSidecarForReplay(const char* repPath, const IntroReplaySidecar& s) noexcept {
    const auto dest = sidecarPathForReplay(repPath);
    if (dest.empty() || !detail::validRecord(s) || (!s.replayFileSize && s.nativePayloadCrc32)) return false;
    const detail::ReplayInput replay(repPath);
    const uint32_t length = replay.size();
    uint32_t crc = 0;
    if (!length || (s.replayFileSize && s.replayFileSize != length) || !replay.checksum(length, crc) ||
        (s.replayFileSize && s.nativePayloadCrc32 != crc)) return false;
    auto bound = s;
    bound.replayFileSize = length;
    bound.nativePayloadCrc32 = crc;
    finalizeSidecar(bound);
    try {
        return detail::publishSidecar(dest, bound);
    } catch (...) {
        return false;
    }
}

inline bool readAndVerifySidecarForReplay(const char* repPath, IntroModeKind expectedMode,
                                          uint32_t p1Cid, uint32_t p2Cid, IntroReplaySidecar& out) noexcept {
    out = {};
    const auto path = sidecarPathForReplay(repPath);
    if (path.empty()) return false;
    const detail::ReplayInput replay(repPath);
    const uint32_t length = replay.size();
    if (!length) return false;
    const detail::ReplayInput file(path.c_str());
    IntroReplaySidecar candidate{};
    if (file.size() != sizeof(candidate) || !file.read(&candidate, sizeof(candidate)) ||
        candidate.replayFileSize != length ||
        candidate.modeKind != static_cast<uint8_t>(expectedMode) ||
        candidate.p1StarterCid != p1Cid || candidate.p2StarterCid != p2Cid ||
        !validateSidecar(candidate)) return false;
    uint32_t crc = 0;
    if (!replay.checksum(length, crc) || candidate.nativePayloadCrc32 != crc) return false;
    out = candidate;
    return true;
}
#endif

} // namespace prebattle
