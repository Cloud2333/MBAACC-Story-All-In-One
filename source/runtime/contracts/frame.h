#pragma once
// Per-frame borrowed menu view and shared device-lifecycle types for mode contracts.
#include "../core/device_lifecycle.h"

namespace mbaa {
// A borrowed view is valid only until the next native menu call.
struct MenuView {
    void* page{};
    void* row{};
};
} // namespace mbaa
