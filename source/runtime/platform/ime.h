#pragma once
#include <windows.h>
#include <imm.h>
#include <atomic>
#pragma comment(lib, "imm32.lib")

namespace game_ime {
inline bool disableProcess() noexcept {
    return ImmDisableIME(static_cast<DWORD>(-1)) != FALSE;
}

// A window created before DirectInput startup can already have a context.
// Display setup and Present may run on different threads. Claim each new
// game HWND once, without touching the foreground window or its keyboard layout.
inline bool detach(HWND window) noexcept {
    static std::atomic<HWND> last{};
    if (!window || last.load(std::memory_order_relaxed) == window) {
        return false;
    }
    DWORD process{};
    if (!GetWindowThreadProcessId(window, &process) || process != GetCurrentProcessId()) {
        return false;
    }
    if (last.exchange(window, std::memory_order_relaxed) == window) {
        return false;
    }
    return ImmAssociateContextEx(window, nullptr, 0) != FALSE;
}
} // namespace game_ime
