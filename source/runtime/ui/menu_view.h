#pragma once
#include "../contracts/frame.h"
#include "../core/pe.h"

// Safe indexed lookups for the host menu manager's active page and row pointers
// (also re-exports mbaa::MenuView via contracts/frame.h).
namespace expui {
namespace detail {
inline void* indexedPointer(const void* base, std::size_t indexOffset, std::size_t beginOffset,
                            std::size_t endOffset) noexcept {
    if (!base) {
        return nullptr;
    }
    const auto index = mbaa::load<DWORD>(base, indexOffset);
    const auto first = mbaa::load<uintptr_t>(base, beginOffset);
    const auto last = mbaa::load<uintptr_t>(base, endOffset);
    if (!first || last <= first || (last - first) % sizeof(void*) != 0) {
        return nullptr;
    }
    const auto count = (last - first) / sizeof(void*);
    if (index >= count) {
        return nullptr;
    }
    return reinterpret_cast<void* const*>(first)[index];
}
} // namespace detail

inline void* activePage(const BYTE* manager) noexcept {
    return detail::indexedPointer(manager, 4, 0x0c, 0x10);
}

inline void* activeRow(const void* page) noexcept {
    return detail::indexedPointer(page, 0x38, 0x40, 0x44);
}
} // namespace expui
