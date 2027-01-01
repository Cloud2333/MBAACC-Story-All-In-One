#pragma once
// Normalized expansion-UI input bitmask, analog stick, list cursor, and return target contracts.
#include <cstddef>
#include <cstdint>

namespace expui {
enum Bits : uint32_t {
    Up = 1,
    Down = 2,
    Left = 4,
    Right = 8,
    Ok = 16,
    Cancel = 32,
    Prev = 64,
    Next = 128,
    Aux = 256,
    ZoomIn = 512,
    ZoomOut = 1024,
    ToggleHud = 2048
};

struct Stick {
    float x{}, y{};

    bool active() const noexcept {
        return x != 0 || y != 0;
    }
};

struct Input {
    uint32_t edge, held;
    unsigned port;
    bool focused;
    Stick stick{};
};

struct Cursor {
    size_t first, index;
};

struct Return {
    const char* page;
    const char* action;
};
} // namespace expui
