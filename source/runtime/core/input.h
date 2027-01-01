#pragma once
// Host DirectInput state readers, foreground focus check, key polling, and menu port sampler.
#include "pe.h"
#include <intrin.h>

namespace mbaa::input {
// --- Focus & Native Input State ---

struct Focus {
    HWND window;
    bool local;

    static Focus current() noexcept {
        const auto window = GetForegroundWindow();
        DWORD pid{};
        return {window, window != nullptr && GetWindowThreadProcessId(window, &pid) != 0 &&
                            pid == GetCurrentProcessId()};
    }
};

// Only the owner replacing the stock menu tick may poll. Network injection
// and passive readers must leave the mapped records untouched.
struct MenuDevices {
    BYTE* manager;
    const BYTE* provider;
    explicit MenuDevices(BYTE* base) noexcept
        : manager(base ? load<BYTE*>(base, rva::input::kManager) : nullptr),
          provider(base ? load<const BYTE*>(base, rva::input::kProvider) : nullptr) {}

    template <class Resolve> bool poll(Resolve resolve) const {
        if (!manager || !provider) {
            return false;
        }
        using Step = void(__thiscall*)(void*);
        fn<Step>(resolve(rva::input::kPoll))(manager);
        fn<Step>(resolve(rva::input::kMap))(manager);
        return true;
    }
};

inline const BYTE* record(const BYTE* manager, unsigned port) noexcept {
    return manager + 0x518 + port * 0x2C;
}

// Returns -1 for an empty mask. Device numbers are one based, buttons are zero based.
inline int firstBit(uint32_t mask) noexcept {
    unsigned long index = 0;
    return _BitScanForward(&index, mask) ? static_cast<int>(index) : -1;
}
inline bool dikHeld(const BYTE* base, unsigned dik) noexcept {
    return base && dik < 256u && (base[rva::input::kKeys + dik] & 0x80u) != 0;
}
inline DWORD buttons(const BYTE* base, unsigned device) noexcept {
    return load<DWORD>(base, rva::input::kDevices + device * 0x38 + 0x24);
}
inline bool buttonHeld(const BYTE* base, unsigned port, unsigned button,
                       bool singlePlayer) noexcept {
    if (!base || button >= 32u) {
        return false;
    }
    const auto slot = load<unsigned>(base, rva::input::kProfiles + port * 0x164);
    const DWORD mask = 1u << button;
    if (slot >= 1 && slot <= 16) {
        return (buttons(base, slot - 1) & mask) != 0;
    }
    if (singlePlayer) {
        for (unsigned device = 0; device < 16; ++device) {
            if (buttons(base, device) & mask) {
                return true;
            }
        }
    }
    return false;
}

// --- Key Polling & Menu Port Sampling ---

inline constexpr int navigation[] = {VK_RETURN, VK_ESCAPE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};
template <size_t N>
inline unsigned heldKeys(const int (&keys)[N], unsigned enabled = ~0u) noexcept {
    static_assert(N <= 32);
    if (!enabled) {
        return 0;
    }
    unsigned held = 0;
    for (unsigned i = 0; i < N; ++i) {
        if ((enabled & (1u << i)) && GetAsyncKeyState(keys[i]) < 0) {
            held |= 1u << i;
        }
    }
    return held;
}

// A short Enter press can leave START held in a later DirectInput sample.
inline void updateStart(bool& suppress, BYTE start, bool enter) noexcept {
    suppress = (start & 1) && (enter || suppress);
}
struct PadSample {
    unsigned held{}, edges{};
    bool waiting{};
};

// The caller supplies the game's directional policy and the optional START mapping.
template <class Held, class Edges, class Any>
inline PadSample samplePorts(const BYTE* const* ports, unsigned (&history)[2], unsigned dirs,
                             bool horizontal, bool waiting, bool opening, Held held, Edges edges,
                             Any any, bool enter = false, bool* suppress = nullptr,
                             unsigned back = 0) {
    PadSample result;
    if (!ports) {
        return result;
    }
    for (unsigned p = 0; p < 2; ++p) {
        const auto* record = ports[p];
        if (!record) {
            continue;
        }
        const unsigned keys = held(record, history[p], horizontal);
        history[p] = keys & dirs;
        result.held |= keys;
        const BYTE start = suppress ? record[3] : 0;
        unsigned startMask = 0;
        if (suppress) {
            updateStart(suppress[p], start, enter);
            if (!enter && !suppress[p]) {
                startMask = back;
            }
            if (start & 1) {
                result.held |= startMask;
            }
        }
        if (waiting) {
            result.waiting |= any(record) || (start & 1);
        } else if (!opening) {
            result.edges |= edges(record, horizontal);
            if (start & 2) {
                result.edges |= startMask;
            }
        }
    }
    return result;
}
} // namespace mbaa::input
