#pragma once
// Transient native host-state backup/restore for expansion scenario playback.
#include "../modes/giant_attack/host_state.h"
#include "ports.h"

inline namespace mbaacc {
namespace expansion {
// Preserve transient host settings and both complete route/stat banks. Scene
// number and the init pulse are transitions owned by the native dispatcher.
void HostState::save() noexcept {
    if (owned || !gameImage) {
        return;
    }
    forEachField([](auto& field) {
        field.save();
    });
    for (size_t i = 0; i < std::size(words); ++i) {
        values[i] = gameRef(words[i]);
    }
    owned = true;
}

void HostState::restore() noexcept {
    if (!owned || !gameImage) {
        return;
    }
    forEachField([](auto& field) {
        field.restore();
    });
    for (size_t i = 0; i < std::size(words); ++i) {
        gameRef(words[i]) = values[i];
    }
    owned = false;
}
} // namespace expansion
} // namespace mbaacc
