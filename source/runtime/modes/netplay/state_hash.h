#pragma once
// Deterministic battle-state region inventory and FNV-1a confirmed-frame digest.
// Steam MBAA.exe 11270cf2...e6c46. The view is a mapped image, never a raw PE.
// Call on the simulation thread, after a confirmed outer step. No pointer walks.
#include "../../core/pe.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <type_traits>

namespace netplay::bridge {
using Byte = std::uint8_t;
using Word = std::uint32_t;
using Hash = std::uint64_t;
inline constexpr Word imageSize = mbaa::rva::image::kSize;
inline constexpr Word fighters = mbaa::rva::battle::kFighters, fighterStride = 0xAFC;
inline constexpr Word stats = mbaa::rva::battle::kStats, statsStride = 0x20C;
inline constexpr Word streams = 0x1CA9D0, streamStride = 0xE4, streamCount = 11;
inline constexpr Word inputRecords = mbaa::rva::input::kRecords, portBytes = 0x2C;

using mbaa::ImageView;
inline Word readWord(const Byte* p) noexcept {
    return mbaa::load<Word>(p);
}

// --- Native Memory Region Inventory ---

// Inventory for Stage 2, not an instruction to copy or restore an entire region.
// Audit = candidate only. A rebase tag describes known edges, not completeness.
// Reject unknown, dangling, or cross-generation references on any future restore.
enum class RegionUse : Byte { Scalars, Audit, SlotOrder, Freeze, Exclude };
enum class Rebase : Byte { None, FighterAndResource, FollowTarget, SlotId, Resource, Forbidden };
struct SnapshotRegion {
    const char* name;
    Word rva, count, stride;
    RegionUse use;
    Rebase rebase;
    constexpr Word end() const noexcept {
        return rva + count * stride;
    }
};
inline constexpr SnapshotRegion snapshotRegions[] = {
    {"settings and language", 0x1BAF80, 1, 0x1EC, RegionUse::Exclude, Rebase::Forbidden},
    {"settings root", 0x1BB170, 1, 4, RegionUse::Exclude, Rebase::Forbidden},
    {"winner", 0x1BB6A1, 1, 1, RegionUse::Scalars, Rebase::None},
    {"round index", 0x1BC324, 1, 4, RegionUse::Scalars, Rebase::None},
    {"fighter slots", fighters, 4, fighterStride, RegionUse::Audit, Rebase::FighterAndResource},
    {"camera and rules", 0x1BEF60, 1, 0xA0, RegionUse::Audit, Rebase::Resource},
    {"combo and teams", stats, 2, statsStride, RegionUse::Audit, Rebase::None},
    {"pending freeze", 0x1BF858, 1, 4, RegionUse::Scalars, Rebase::None},
    {"flash", 0x1C441F, 1, 1, RegionUse::Scalars, Rebase::None},
    {"slow", 0x1C444C, 1, 2, RegionUse::Scalars, Rebase::None},
    {"freeze gate", 0x1C5130, 1, 4, RegionUse::Scalars, Rebase::None},
    {"round state", 0x1C513F, 1, 1, RegionUse::Scalars, Rebase::None},
    {"KO", 0x1C5140, 1, 4, RegionUse::Scalars, Rebase::None},
    {"tick and time left", 0x1C9C54, 2, 4, RegionUse::Scalars, Rebase::None},
    {"freeze", 0x1C9C60, 1, 4, RegionUse::Scalars, Rebase::None},
    {"pending slow", 0x1C9C94, 1, 2, RegionUse::Scalars, Rebase::None},
    {"stock network mode", 0x1CA98C, 1, 4, RegionUse::Exclude, Rebase::Forbidden},
    {"input root", mbaa::rva::input::kManager, 1, 4, RegionUse::Exclude, Rebase::Forbidden},
    {"last output and calls", 0x1CA9BC, 2, 4, RegionUse::Scalars, Rebase::None},
    {"PRNG", streams, streamCount, streamStride, RegionUse::Scalars, Rebase::None},
    {"music", 0x1CB64A, 1, 1, RegionUse::Exclude, Rebase::Forbidden},
    {"fighter auxiliary", 0x1CB6D0, 4, 0xE0, RegionUse::Audit, Rebase::Resource},
    {"CPU banks", 0x1CBA50, 4, 0x2E3CC, RegionUse::Audit, Rebase::Resource},
    {"small pool metadata", 0x284980, 1, 0x360, RegionUse::Audit, Rebase::Resource},
    {"small objects", 0x284CE0, 4000, 0x60, RegionUse::Audit, Rebase::FollowTarget},
    {"large pool metadata", 0x2E28E0, 1, 16, RegionUse::Audit, Rebase::None},
    {"large objects", 0x2E28F0, 1000, 0x33C, RegionUse::Audit, Rebase::FighterAndResource},
    {"sorted fighters", 0x3ACB50, 4, 4, RegionUse::SlotOrder, Rebase::SlotId},
    {"update controls", 0x3B40A4, 1, 0x8C, RegionUse::Audit, Rebase::Resource},
    {"selection and readiness", 0x3B4370, 1, 0x1C8, RegionUse::Freeze, Rebase::None},
    {"stage", 0x3B6228, 1, 4, RegionUse::Freeze, Rebase::None},
    {"stage objects", 0x3B6E80, 2000, 0x2C, RegionUse::Audit, Rebase::Resource},
    {"stage tick", 0x3CC640, 1, 4, RegionUse::Scalars, Rebase::None},
    {"route banks", 0x3D5EE0, 2, 0x12A0, RegionUse::Audit, Rebase::Resource},
    {"input devices", 0x3D8428, 1, 0x468, RegionUse::Exclude, Rebase::Forbidden},
    {"mapped ports", inputRecords, 12, portBytes, RegionUse::Scalars, Rebase::None},
    {"replay vectors and stock flags", 0x3E9B90, 1, 0xD8, RegionUse::Exclude, Rebase::Forbidden},
    {"stock network seed", 0x3EC174, 1, 4, RegionUse::Exclude, Rebase::Forbidden},
    {"stock network object and history", 0x41EB70, 1, 0x99D510 - 0x41EB70, RegionUse::Exclude,
     Rebase::Forbidden},
    {"network manager", 0xF1EBA0, 1, 0x284, RegionUse::Exclude, Rebase::Forbidden}};
constexpr bool validRegions() noexcept {
    Word end = 0;
    for (auto r : snapshotRegions) {
        if (r.rva < end || !r.count || !r.stride || r.rva >= imageSize ||
            r.count > (imageSize - r.rva) / r.stride) {
            return false;
        }
        end = r.end();
    }
    return true;
}
static_assert(validRegions() && fighters + 4 * fighterStride == 0x1BEF60 &&
              streams + streamCount * streamStride == 0x1CB39C);

// --- Deterministic Frame Digest (FNV-1a) ---

// Native physical slot indices. Supply only simulation data, zero unused fields.
struct CustomModeSnapshot {
    Word mode, activeSlot[2], swapState[2], swapCooldown[2];
    Word pendingTicks[2], forcedKoTicks[2], settledTicks[2];
    Byte koMask, forcedKoMask, virtualFMask, humanMask;
    std::int8_t slotPort[4];
    std::int32_t bossReserveHp;
};
struct StateDigest {
    Hash confirmedFrameDigest, fightersDigest, rngDigest, timerComboDigest, customModeDigest;
};
static_assert(std::is_trivial_v<CustomModeSnapshot> && std::is_standard_layout_v<StateDigest>);

namespace detail {
struct Fnv {
    Hash value = 14695981039346656037ull;
    void byte(Byte b) noexcept {
        value = (value ^ b) * 1099511628211ull;
    }
    void bytes(const Byte* p, Word n) noexcept {
        Hash h = value;
        while (n--) {
            h = (h ^ *p++) * 1099511628211ull;
        }
        value = h;
    }
    void number(Hash v, Word n = 4) noexcept {
        Hash h = value;
        while (n--) {
            h = (h ^ static_cast<Byte>(v)) * 1099511628211ull;
            v >>= 8;
        }
        value = h;
    }
};
struct Field {
    Word offset, width;
};
inline constexpr Field bodyFields[] = {{0x0C, 4},  {0x10, 4},  {0xB8, 4},  {0xBC, 4},  {0xDC, 4},
                                       {0xE4, 1},  {0x104, 4}, {0x108, 4}, {0x168, 4}, {0x16E, 1},
                                       {0x1A8, 4}, {0x1B2, 1}, {0x310, 1}, {0x311, 1}};
inline constexpr Field clocks[] = {{0x1C9C54, 4}, {0x1C9C58, 4}, {0x1C9C60, 4}, {0x1C5130, 4},
                                   {0x1C513F, 1}, {0x1BB6A1, 1}, {0x1BF858, 4}, {0x1C444C, 2},
                                   {0x1C9C94, 2}, {0x1C441F, 1}, {0x1BC324, 4}, {0x1C5140, 4}};
inline constexpr Field combo[] = {{0x48, 4}, {0x50, 4}, {0x54, 4}, {0x58, 4},
                                  {0x64, 4}, {0x68, 4}, {0xA0, 1}, {0xA1, 1}};
inline constexpr Field hit[] = {{0, 2}, {4, 4}, {8, 1}, {10, 1}, {12, 2}};
template <std::size_t N>
inline void fields(Fnv& h, const Byte* base, const Field (&list)[N]) noexcept {
    for (auto f : list) {
        h.bytes(base + f.offset, f.width);
    }
}

// A live frame folds host fields into the same pass as the digest. A replayed
// snapshot already carries those values and supplies its own port assignments.
inline StateDigest frameDigest(const Byte* base, Word frame, const CustomModeSnapshot& custom,
                               const std::int8_t* livePorts) noexcept {
    Byte koMask = 0;
    Fnv f, r, t, m, all;
    for (Word i = 0; i < 4; ++i) {
        const Byte* slot = base + fighters + fighterStride * i;
        const Byte active = *slot;
        f.byte(active);
        if (active) {
            if (livePorts && slot[4 + 0x1B2]) {
                koMask |= static_cast<Byte>(1u << i);
            }
            fields(f, slot + 4, bodyFields);
        }
    }
    // 1CA9BC/C0 are the last output and a partial call counter. Only the
    // cursors and initialized words below determine the next random draw.
    for (Word i = 0; i < streamCount; ++i) {
        const Byte* p = base + streams + i * streamStride;
        r.bytes(p, 4);
        r.bytes(p + 8, 55 * 4); // +4 is unused table[0], not initialized by 079B00
    }
    fields(t, base, clocks);
    for (Word side = 0; side < 2; ++side) {
        const Byte* s = base + stats + statsStride * side;
        fields(t, s, combo);
        for (Word j = 0; j < 8; ++j) {
            fields(t, s + 0xA4 + j * 0x2C, hit);
        }
        m.number(livePorts ? readWord(s) : custom.activeSlot[side]);
        m.number(livePorts ? readWord(s + 4) : custom.swapState[side]);
        m.number(livePorts ? readWord(s + 8) : custom.swapCooldown[side]);
        m.number(custom.pendingTicks[side]);
        m.number(custom.forcedKoTicks[side]);
        m.number(custom.settledTicks[side]);
    }
    m.number(custom.mode);
    m.byte(livePorts ? koMask : custom.koMask);
    m.byte(custom.forcedKoMask);
    m.byte(custom.virtualFMask);
    m.byte(custom.humanMask);
    const auto ports = livePorts ? livePorts : custom.slotPort;
    for (Word i = 0; i < 4; ++i) {
        m.byte(static_cast<Byte>(ports[i]));
    }
    m.number(static_cast<Word>(custom.bossReserveHp));
    all.number(1); // schema
    all.number(frame);
    for (Hash h : {f.value, r.value, t.value, m.value}) {
        all.number(h, 8);
    }
    return {all.value, f.value, r.value, t.value, m.value};
}
} // namespace detail

inline bool confirmedFrameDigest(ImageView image, Word frame, const CustomModeSnapshot& custom,
                                 StateDigest& out) noexcept {
    if (!image.valid()) {
        out = {};
        return false;
    }
    out = detail::frameDigest(image.data, frame, custom, nullptr);
    return true;
}
} // namespace netplay::bridge
