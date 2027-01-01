#pragma once
// Canonical per-seat input representation, native port record extraction, and Tag F chord filter.

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>

namespace netplay::rollback {
enum class SyncMode : std::uint8_t { Rollback, Delay };
enum class AudioPolicy : std::uint8_t { ConfirmedOnly, Hybrid };
} // namespace netplay::rollback

namespace netplay::sync {

// Seat bits describe levels at one simulation tick. Never transmit native edges,
// repeat age, local key codes, facing or uninitialized native record padding.
struct CanonicalInput {
    std::uint32_t bits;
};
static_assert(sizeof(CanonicalInput) == 4 && std::is_trivial_v<CanonicalInput> &&
              std::is_standard_layout_v<CanonicalInput>);
using SeatInputs = std::array<CanonicalInput, 4>;

enum InputBit : std::uint32_t {
    Up = 1u,
    Down = 2u,
    Left = 4u,
    Right = 8u,
    ButtonA = 1u << 4,
    ButtonB = 1u << 5,
    ButtonC = 1u << 6,
    ButtonD = 1u << 7,
    QuickAction = 1u << 8,
    ButtonAB = 1u << 9,
    FN1 = 1u << 10,
    FN2 = 1u << 11,
    Start = 1u << 12,
    VirtualTagF = 1u << 13,
    PauseRequest = 1u << 14,
    RematchVote = 1u << 15,
    // Bits 16..19 carry the independent auxiliary numpad direction at +28h.
    ExtraButton = 1u << 20,
    MenuAccept = 1u << 21,
    MenuCancel = 1u << 22,
    MenuOther = 1u << 23
};

constexpr bool operator==(CanonicalInput a, CanonicalInput b) noexcept {
    return a.bits == b.bits;
}
constexpr bool operator!=(CanonicalInput a, CanonicalInput b) noexcept {
    return !(a == b);
}

constexpr CanonicalInput canonicalize(std::uint32_t bits) noexcept {
    bits &= 0xffffffu;
    if ((bits & 3u) == 3u) {
        bits &= ~3u;
    }
    if ((bits & 12u) == 12u) {
        bits &= ~12u;
    }
    const auto aux = (bits >> 16) & 15u;
    if (aux > 9 || aux == 5) {
        bits &= ~0xf0000u;
    }
    return {bits};
}

constexpr bool validInput(CanonicalInput input) noexcept {
    return canonicalize(input.bits) == input;
}

namespace detail {
inline void put32(std::uint8_t* dst, std::uint32_t x) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        dst[i] = static_cast<std::uint8_t>(x >> (i * 8));
    }
}
inline std::uint32_t get32(const std::uint8_t* src) noexcept {
    std::uint32_t x = 0;
    for (unsigned i = 0; i < 4; ++i) {
        x |= std::uint32_t(src[i]) << (i * 8);
    }
    return x;
}
} // namespace detail

// --- Port Record Extraction ---

// Battle = I+468h, system = I+518h. Offsets in the exe are RVAs.
enum class Bank { Battle, System };
struct PortRecord {
    std::uint8_t bytes[0x2c];
};
static_assert(sizeof(PortRecord) == 0x2c);

constexpr std::uint8_t direction(CanonicalInput input) noexcept {
    const auto d = canonicalize(input.bits).bits & 15u;
    if (!d) {
        return 0;
    }
    return static_cast<std::uint8_t>((d & Up     ? 8
                                      : d & Down ? 2
                                                 : 5) +
                                     (d & Left    ? -1
                                      : d & Right ? 1
                                                  : 0));
}

constexpr std::uint32_t mappedButtons(CanonicalInput in, Bank bank) noexcept {
    // 0F0220 maps A..E and the AB macro. 0F02B0 maps system controls.
    if (bank == Bank::Battle) {
        return (in.bits >> 4) & 63u;
    }
    return ((in.bits >> 21) & 3u) | ((in.bits & Start) ? 4u : 0u) | (((in.bits >> 10) & 3u) << 3) |
           ((in.bits & MenuOther) ? 0x80000000u : 0u);
}

// Reads copies of mapped records. Custom key/pad Tag bindings arrive as a
// local level from the caller, before the frame is queued and made immutable.
inline CanonicalInput fromRecords(const PortRecord& battle, const PortRecord& system,
                                  std::uint32_t controls = 0) noexcept {
    constexpr std::uint32_t dirs[16] = {0, Down | Left, Down,      Down | Right, Left,
                                        0, Right,       Up | Left, Up,           Up | Right};
    std::uint32_t bits = dirs[battle.bytes[0] & 15u] | ((battle.bytes[0x28] & 15u) << 16);
    for (unsigned i = 0; i < 6; ++i) {
        bits |= (battle.bytes[i + 1] & 1u) << (4 + i);
    }
    constexpr std::uint32_t sys[5] = {MenuAccept, MenuCancel, Start, FN1, FN2};
    for (unsigned i = 0; i < 5; ++i) {
        if (system.bytes[i + 1] & 1u) {
            bits |= sys[i];
        }
    }
    if (system.bytes[32] & 1u) {
        bits |= MenuOther;
    }
    if (battle.bytes[0x21] & 1u) {
        bits |= ExtraButton;
    }
    return canonicalize(bits | (controls & (VirtualTagF | PauseRequest | RematchVote)));
}

// --- Tag Binding Filter ---

enum class TagBinding { External, BC, CD, DE, QA, Function1, Function2, DownDownD };

// Resolve once per submitted local simulation frame. Neither waits nor replay
// advance the tap window. Leave 222D intact when the active body can Heat.
struct TagFilter {
    std::uint32_t suppressMask{};

    unsigned taps{}, age{};
    bool down{}, dHeld{};
    bool downDownD(CanonicalInput raw, bool heat) noexcept {
        const auto dir = direction(raw);
        const bool d = !!(raw.bits & ButtonD);
        if (age <= 15) {
            ++age;
        }
        if (age > 15 || (dir && dir != 2)) {
            taps = 0;
        }
        if (dir == 2 && !down) {
            if (taps < 3) {
                ++taps;
            }
            age = 0;
        }
        down = dir == 2;
        const bool fire = d && !dHeld && taps >= 2 && !(heat && taps >= 3);
        if (d) {
            taps = 0;
        }
        dHeld = d;
        return fire;
    }
    CanonicalInput sample(CanonicalInput raw, TagBinding binding, bool heat = false) noexcept {
        auto bits = raw.bits;
        const auto held = ((bits >> 4) & 31u) | ((bits & ButtonAB) ? 3u : 0u);
        suppressMask &= held;
        std::uint32_t chord = 0;
        switch (binding) {
        case TagBinding::BC:
            if ((held & 7u) == 6u) {
                chord = 6;
            }
            break;
        case TagBinding::CD:
            if ((held & 12u) == 12u) {
                chord = 12;
            }
            break;
        case TagBinding::DE:
            if ((held & 24u) == 24u) {
                chord = 24;
            }
            break;
        case TagBinding::QA:
            chord = held & 16u;
            break;
        case TagBinding::Function1:
            if (bits & FN1) {
                bits = (bits & ~FN1) | VirtualTagF;
            }
            break;
        case TagBinding::Function2:
            if (bits & FN2) {
                bits = (bits & ~FN2) | VirtualTagF;
            }
            break;
        case TagBinding::DownDownD:
            if (downDownD(raw, heat)) {
                chord = 8;
            }
            break;
        case TagBinding::External:
            break;
        }
        if (chord) {
            bits |= VirtualTagF;
        }
        suppressMask |= chord;
        if (suppressMask) {
            if (suppressMask & 3u) {
                bits = (bits & ~0x3f0u) | ((held & ~suppressMask) << 4);
            } else {
                bits &= ~(suppressMask << 4);
            }
        }
        return canonicalize(bits);
    }
};

constexpr std::uint8_t seatBit(unsigned seat) noexcept {
    return static_cast<std::uint8_t>(seat < 4 ? 1u << seat : 0u);
}

} // namespace netplay::sync
