#pragma once
#include <atomic>
#include <cstdint>

// Scalar breadcrumbs only. A faulting worker must not call the session,
// initialize TLS, take a game lock or follow any live scene pointers.
namespace mbaa::diagnostics {
inline std::atomic<uint32_t> screen{}, storyEdition{};
inline std::atomic<uint32_t> phase{}, cssSite{}, cssSeat{}, port{};
inline std::atomic<uint32_t> rollback{}, frame{}, site{}, silent{}, speculative{};
static_assert(std::atomic<uint32_t>::is_always_lock_free);

inline void snapshotScene(uint32_t currentScreen, uint32_t edition) noexcept {
    screen.store(currentScreen, std::memory_order_relaxed);
    storyEdition.store(edition, std::memory_order_relaxed);
}
inline void clearCss() noexcept {
    cssSite.store(0, std::memory_order_relaxed);
    cssSeat.store(0, std::memory_order_relaxed);
}
inline void clearRollback() noexcept {
    rollback.store(0, std::memory_order_relaxed);
    site.store(0, std::memory_order_relaxed);
    frame.store(0, std::memory_order_relaxed);
    silent.store(0, std::memory_order_relaxed);
    speculative.store(0, std::memory_order_relaxed);
}
inline void clearOnline() noexcept {
    clearCss();
    clearRollback();
    phase.store(0, std::memory_order_relaxed);
    port.store(0, std::memory_order_relaxed);
}
} // namespace mbaa::diagnostics
