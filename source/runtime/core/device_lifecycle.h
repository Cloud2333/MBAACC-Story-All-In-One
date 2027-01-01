#pragma once
// Borrowed D3D9 device epoch view and deterministic multi-owner teardown helper.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d9.h>
#include <cstdint>

namespace mbaa {
// Borrowed for the duration of a render operation. The locale owner publishes
// a new epoch only after D3D reset and managed-wrapper recovery both succeed.
struct DeviceView {
    IDirect3DDevice9* dev{};
    uint64_t epoch{};

    bool matches(const DeviceView& other) const noexcept {
        return dev == other.dev && epoch == other.epoch;
    }
};

// Run on the owner thread, in declaration order. Queue retirement and fence
// completion are distinct events, never implied by device loss.
template <class... Owners> inline void releaseOwners(Owners... release) noexcept {
    (release(), ...);
}
} // namespace mbaa
