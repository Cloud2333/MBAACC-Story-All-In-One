#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// Heroine12 mini-VN player lifecycle, synchronized WndProc subclass registry, and input bridge.

struct Heroine12WndProcEntry {
    HWND hwnd = nullptr;
    WNDPROC prev = nullptr;
    bool unicode = false;
};
constexpr size_t kMaxHeroine12Subclasses = 8;

struct Heroine12State {
    SRWLOCK wndProcLock = SRWLOCK_INIT;
    Heroine12WndProcEntry subclasses[kMaxHeroine12Subclasses]{};
    std::atomic<HWND> targetHwnd{nullptr};
    std::atomic<bool> active{false};
    std::atomic<bool> playerOpen{false};
    std::atomic<LONG> wheelDelta{0};

    heroine12::Player* player = nullptr;
    bool openRequested = false;
    bool waitForRelease = false;
    bool returnToStory = false;
    unsigned padHeld = 0;
    unsigned padFreshEdges = 0;
    unsigned padPrevPortDirs[2]{};
    bool suppressStartOnEnter[2]{};
    vn_ingame::MenuPadController menuInput;
    heroine12::InputEdges skipGate;
    unsigned prevMouseBtns = 0;
    POINT prevMousePt{-10000, -10000};
    bool hasPrevMousePt = false;
    bool wasFocused = false;
    ULONGLONG lastTickMs = 0;

    void resetInput() noexcept {
        padHeld = padFreshEdges = 0;
        padPrevPortDirs[0] = padPrevPortDirs[1] = 0;
        suppressStartOnEnter[0] = suppressStartOnEnter[1] = false;
        menuInput.reset();
        skipGate.reset();
        prevMouseBtns = 0;
        prevMousePt = {-10000, -10000};
        hasPrevMousePt = false;
        wasFocused = false;
    }

    void clearPadEdges() noexcept {
        padHeld = padFreshEdges = 0;
        padPrevPortDirs[0] = padPrevPortDirs[1] = 0;
    }
} g_heroine12;

bool isHeroine12Active() noexcept {
    return g_heroine12.active.load(std::memory_order_acquire);
}

// Caller holds g_heroine12.wndProcLock (shared or exclusive).
Heroine12WndProcEntry* findHeroine12SubclassLocked(HWND hwnd) noexcept {
    if (!hwnd) return nullptr;
    for (auto& entry : g_heroine12.subclasses) {
        if (entry.hwnd == hwnd) return &entry;
    }
    return nullptr;
}

LRESULT CALLBACK heroine12WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (msg == kRestoreCursor) {
        // Runs synchronously on the window's owning UI thread: safe to restore host cursor
        // visibility and unhook GWLP_WNDPROC without racing concurrent UI-thread dispatches.
        AcquireSRWLockExclusive(&g_heroine12.wndProcLock);
        if (g_heroine12.targetHwnd.load(std::memory_order_acquire) != hwnd) {
            setThreadCursorVisible(hostWindowed() && !g_display.borderless, true);
            if (Heroine12WndProcEntry* entry = findHeroine12SubclassLocked(hwnd)) {
                const auto self = reinterpret_cast<LONG_PTR>(&heroine12WndProc);
                const LONG_PTR current = entry->unicode ? GetWindowLongPtrW(hwnd, GWLP_WNDPROC)
                                                        : GetWindowLongPtrA(hwnd, GWLP_WNDPROC);
                if (current == self && entry->prev && entry->prev != &heroine12WndProc) {
                    const auto prev = reinterpret_cast<LONG_PTR>(entry->prev);
                    if (entry->unicode) SetWindowLongPtrW(hwnd, GWLP_WNDPROC, prev);
                    else SetWindowLongPtrA(hwnd, GWLP_WNDPROC, prev);
                    *entry = {};
                }
            }
        }
        ReleaseSRWLockExclusive(&g_heroine12.wndProcLock);
        return 0;
    }
    if (msg == WM_ACTIVATE || msg == WM_SETFOCUS) {
        g_threadCursorState = -1;
    }
    if (msg == WM_SETCURSOR && LOWORD(lParam) == HTCLIENT &&
        hwnd == g_heroine12.targetHwnd.load(std::memory_order_acquire) &&
        g_heroine12.active.load(std::memory_order_acquire) &&
        g_heroine12.playerOpen.load(std::memory_order_acquire)) {
        static const HCURSOR arrowCursor = LoadCursorW(nullptr, reinterpret_cast<LPCWSTR>(IDC_ARROW));
        setThreadCursorVisible(true, false);
        SetCursor(arrowCursor);
        return TRUE;
    }
    if (msg == WM_MOUSEWHEEL &&
        hwnd == g_heroine12.targetHwnd.load(std::memory_order_acquire) &&
        g_heroine12.active.load(std::memory_order_acquire) &&
        g_heroine12.playerOpen.load(std::memory_order_acquire)) {
        g_heroine12.wheelDelta.fetch_add(static_cast<LONG>(GET_WHEEL_DELTA_WPARAM(wParam)),
                                         std::memory_order_relaxed);
        return 0;
    }

    WNDPROC prev = nullptr;
    bool unicode = false;
    if (msg == WM_NCDESTROY) {
        g_threadCursorState = -1;
        AcquireSRWLockExclusive(&g_heroine12.wndProcLock);
        if (g_heroine12.targetHwnd.load(std::memory_order_relaxed) == hwnd) {
            g_heroine12.targetHwnd.store(nullptr, std::memory_order_release);
            g_heroine12.wheelDelta.store(0, std::memory_order_relaxed);
        }
        Heroine12WndProcEntry* entry = findHeroine12SubclassLocked(hwnd);
        if (entry) {
            prev = entry->prev;
            unicode = entry->unicode;
            if (prev && prev != &heroine12WndProc) {
                const auto self = reinterpret_cast<LONG_PTR>(&heroine12WndProc);
                const LONG_PTR current = unicode ? GetWindowLongPtrW(hwnd, GWLP_WNDPROC)
                                                 : GetWindowLongPtrA(hwnd, GWLP_WNDPROC);
                if (current == self) {
                    if (unicode) SetWindowLongPtrW(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(prev));
                    else SetWindowLongPtrA(hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(prev));
                }
            }
            *entry = {};
        } else {
            unicode = IsWindowUnicode(hwnd) != FALSE;
        }
        ReleaseSRWLockExclusive(&g_heroine12.wndProcLock);
    } else {
        AcquireSRWLockShared(&g_heroine12.wndProcLock);
        Heroine12WndProcEntry* entry = findHeroine12SubclassLocked(hwnd);
        if (entry) {
            prev = entry->prev;
            unicode = entry->unicode;
        } else {
            unicode = IsWindowUnicode(hwnd) != FALSE;
        }
        ReleaseSRWLockShared(&g_heroine12.wndProcLock);
    }

    if (prev && prev != &heroine12WndProc) {
        return unicode ? CallWindowProcW(prev, hwnd, msg, wParam, lParam)
                       : CallWindowProcA(prev, hwnd, msg, wParam, lParam);
    }
    return unicode ? DefWindowProcW(hwnd, msg, wParam, lParam)
                   : DefWindowProcA(hwnd, msg, wParam, lParam);
}

// Never called while holding overlayDeviceMutex (SendMessageTimeoutW talks to the UI thread).
void detachHeroine12WndProc() {
    g_heroine12.targetHwnd.store(nullptr, std::memory_order_release);
    g_heroine12.wheelDelta.store(0, std::memory_order_relaxed);

    HWND restoreTargets[kMaxHeroine12Subclasses]{};
    size_t targetCount = 0;
    AcquireSRWLockShared(&g_heroine12.wndProcLock);
    for (const auto& entry : g_heroine12.subclasses) {
        if (entry.hwnd && IsWindow(entry.hwnd) && targetCount < kMaxHeroine12Subclasses)
            restoreTargets[targetCount++] = entry.hwnd;
    }
    ReleaseSRWLockShared(&g_heroine12.wndProcLock);

    // Always notify heroine12WndProc on the owning UI thread to restore the host cursor state
    // and perform the GWLP_WNDPROC unhook synchronously (even when Steam Overlay or another
    // third-party overlay sits above heroine12WndProc, the cursor restore still runs).
    for (size_t i = 0; i < targetCount; ++i) {
        SendMessageTimeoutW(restoreTargets[i], kRestoreCursor, 0, 0, SMTO_ABORTIFHUNG, 50, nullptr);
    }

    // Only prune slots whose HWND has already been destroyed; live HWNDs are unhooked
    // exclusively on their owning UI thread inside kRestoreCursor / WM_NCDESTROY so a
    // concurrent UI-thread message dispatch can never observe a cleared slot.
    AcquireSRWLockExclusive(&g_heroine12.wndProcLock);
    for (auto& entry : g_heroine12.subclasses) {
        if (entry.hwnd && !IsWindow(entry.hwnd)) {
            entry = {};
        }
    }
    ReleaseSRWLockExclusive(&g_heroine12.wndProcLock);
}

void attachHeroine12WndProc(HWND hwnd) {
    if (!hwnd || hwnd == g_heroine12.targetHwnd.load(std::memory_order_acquire)) return;
    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid != GetCurrentProcessId()) return;

    AcquireSRWLockExclusive(&g_heroine12.wndProcLock);
    Heroine12WndProcEntry* freeSlot = nullptr;
    for (auto& entry : g_heroine12.subclasses) {
        if (entry.hwnd && !IsWindow(entry.hwnd)) entry = {};
        if (entry.hwnd == hwnd) {
            g_heroine12.wheelDelta.store(0, std::memory_order_relaxed);
            g_heroine12.targetHwnd.store(hwnd, std::memory_order_release);
            ReleaseSRWLockExclusive(&g_heroine12.wndProcLock);
            return;
        }
        if (!entry.hwnd && !freeSlot) freeSlot = &entry;
    }
    if (freeSlot) {
        const bool unicode = IsWindowUnicode(hwnd) != FALSE;
        const auto self = reinterpret_cast<LONG_PTR>(&heroine12WndProc);
        const LONG_PTR current = unicode ? GetWindowLongPtrW(hwnd, GWLP_WNDPROC)
                                         : GetWindowLongPtrA(hwnd, GWLP_WNDPROC);
        if (current && current != self) {
            // Holding exclusive wndProcLock across SetWindowLongPtr + slot write guarantees
            // heroine12WndProc can never observe a null slot while installed.
            const LONG_PTR prev = unicode ? SetWindowLongPtrW(hwnd, GWLP_WNDPROC, self)
                                          : SetWindowLongPtrA(hwnd, GWLP_WNDPROC, self);
            if (prev && prev != self) {
                freeSlot->hwnd = hwnd;
                freeSlot->prev = reinterpret_cast<WNDPROC>(prev);
                freeSlot->unicode = unicode;
                g_heroine12.wheelDelta.store(0, std::memory_order_relaxed);
                g_heroine12.targetHwnd.store(hwnd, std::memory_order_release);
            }
        }
    }
    ReleaseSRWLockExclusive(&g_heroine12.wndProcLock);
}

void updateHeroine12(IDirect3DDevice9* device) {
    bool needDetach = false;
    HWND focusHwnd = nullptr;
    {
        std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
        if (deviceLost) return;
        const ULONGLONG now = GetTickCount64();
        const bool opening = g_heroine12.openRequested;
        if (opening) {
            g_heroine12.openRequested = false;
            if (!g_heroine12.player) g_heroine12.player = new heroine12::Player;
            const auto s = i18n::current();
            i18n::ScopedResolveMode scope(s, "heroine12");
            const auto roots = playerRoots(s, "heroine12");
            const auto saves = std::filesystem::path(modDirectory) / L"Saves";
            if (!g_heroine12.player->open(roots.common, roots.localized, roots.localeCode, saves)) {
                g_heroine12.playerOpen.store(false, std::memory_order_release);
                g_heroine12.active.store(false, std::memory_order_release);
                g_heroine12.waitForRelease = true;
                g_heroine12.returnToStory = true;
                g_heroine12.resetInput();
                logLine("Heroine12: failed to open localized manifest\r\n");
                return;
            }
            g_heroine12.playerOpen.store(true, std::memory_order_release);
            muteVnMenuMusic();
            g_heroine12.lastTickMs = now;
        }
        if (!g_heroine12.player || !g_heroine12.player->isOpen()) {
            g_heroine12.playerOpen.store(false, std::memory_order_release);
            g_heroine12.active.store(false, std::memory_order_release);
            restoreVnMenuMusic();
            needDetach = true;
        } else {
            g_heroine12.player->setHostVolumes(*reinterpret_cast<const LONG*>(gameImage + kHostBgmVolume),
                                               *reinterpret_cast<const LONG*>(gameImage + kHostSeVolume));

            const double dtMs = (g_heroine12.lastTickMs > 0 && now >= g_heroine12.lastTickMs)
                ? static_cast<double>((std::min<ULONGLONG>)(now - g_heroine12.lastTickMs, 100))
                : 16.667;
            g_heroine12.lastTickMs = now;

            D3DDEVICE_CREATION_PARAMETERS params{};
            const bool hasWindow = SUCCEEDED(device->GetCreationParameters(&params)) && params.hFocusWindow != nullptr;
            if (hasWindow) focusHwnd = params.hFocusWindow;
            const bool focused = hasWindow && params.hFocusWindow == GetForegroundWindow();

            // Sample the first focused frame as a baseline. Held keys must not become fresh presses.
            const bool acceptInput = focused && g_heroine12.wasFocused && !opening && !g_heroine12.waitForRelease;
            g_heroine12.wasFocused = focused;

            constexpr unsigned kConfirmBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Confirm);
            constexpr unsigned kBackBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Back);
            constexpr unsigned kUpBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Up);
            constexpr unsigned kDownBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Down);
            constexpr unsigned kLeftBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Left);
            constexpr unsigned kRightBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Right);
            constexpr unsigned kVertBits = kUpBit | kDownBit;
            constexpr unsigned kHorizBits = kLeftBit | kRightBit;

            unsigned curKeys = 0;
            bool ctrlHeld = false;
            if (focused) {
                if ((GetAsyncKeyState(VK_RETURN) < 0) || (GetAsyncKeyState(VK_SPACE) < 0) || (GetAsyncKeyState('Z') < 0))
                    curKeys |= kConfirmBit;
                if ((GetAsyncKeyState(VK_ESCAPE) < 0) || (GetAsyncKeyState(VK_BACK) < 0) || (GetAsyncKeyState('X') < 0))
                    curKeys |= kBackBit;
                if ((GetAsyncKeyState(VK_UP) < 0) || (GetAsyncKeyState('W') < 0))
                    curKeys |= kUpBit;
                if ((GetAsyncKeyState(VK_DOWN) < 0) || (GetAsyncKeyState('S') < 0))
                    curKeys |= kDownBit;
                if ((GetAsyncKeyState(VK_LEFT) < 0) || (GetAsyncKeyState('A') < 0))
                    curKeys |= kLeftBit;
                if ((GetAsyncKeyState(VK_RIGHT) < 0) || (GetAsyncKeyState('D') < 0))
                    curKeys |= kRightBit;
                ctrlHeld = GetAsyncKeyState(VK_CONTROL) < 0;
            }

            const auto h12Screen = g_heroine12.player->inputScreen();
            vn_ingame::MenuPadRepeat repeat{};
            switch (h12Screen) {
            case heroine12::Player::InputScreen::Clock:
                repeat.allowedDirs = kVertBits | kHorizBits;
                repeat.initialDelayMs = 420;
                repeat.repeatIntervalMs = 180;
                repeat.horizIntervalMs = 180;
                break;
            case heroine12::Player::InputScreen::Pause:
                repeat.allowedDirs = kVertBits;
                repeat.initialDelayMs = 420;
                repeat.repeatIntervalMs = 180;
                break;
            case heroine12::Player::InputScreen::Story:
                repeat.allowedDirs = kVertBits | kHorizBits;
                repeat.initialDelayMs = 380;
                repeat.repeatIntervalMs = 140;
                repeat.horizIntervalMs = 240;
                break;
            case heroine12::Player::InputScreen::Characters:
                repeat.allowedDirs = kVertBits | kHorizBits;
                repeat.initialDelayMs = 380;
                repeat.repeatIntervalMs = 140;
                repeat.horizIntervalMs = 220;
                break;
            case heroine12::Player::InputScreen::Backlog:
                repeat.allowedDirs = kVertBits;
                repeat.initialDelayMs = 380;
                repeat.repeatIntervalMs = 140;
                break;
            default:
                // Title, ChapterReading, ChapterChoices, PauseConfirm, HideUi: single-step only.
                break;
            }

            // Coalesce PC navigation keys with the host's mapped pad/keyboard ports into
            // one debounced stream so a single keypress never double-steps menus.
            const unsigned freshEdges = g_heroine12.padFreshEdges;
            g_heroine12.padFreshEdges = 0;
            const unsigned combinedHeld = curKeys | g_heroine12.padHeld;
            const auto pad = g_heroine12.menuInput.update(now, combinedHeld, freshEdges, acceptInput,
                                                          static_cast<unsigned>(h12Screen), repeat);
            const bool reading = g_heroine12.player->reading();
            const bool fastForward = g_heroine12.skipGate.fastForward(
                ctrlHeld, (combinedHeld & kRightBit) != 0, acceptInput && reading, now);
            g_heroine12.player->setFocused(focused);
            const LONG wheelDelta = g_heroine12.wheelDelta.exchange(0, std::memory_order_relaxed);
            if (acceptInput && wheelDelta != 0) {
                g_heroine12.player->onMouseWheel(static_cast<int>(wheelDelta));
            }

            // Optional mouse support (only fires hover when cursor moves inside the 800x600 viewport)
            bool mouseMoved = false, mouseLeftClick = false, mouseRightClick = false;
            double mouseVx = -1.0, mouseVy = -1.0;
            if (focused) {
                const unsigned mb = ((GetAsyncKeyState(VK_LBUTTON) < 0) ? 1u : 0u) |
                                    ((GetAsyncKeyState(VK_RBUTTON) < 0) ? 2u : 0u);
                const unsigned mbPressed = acceptInput ? (mb & ~g_heroine12.prevMouseBtns) : 0u;
                g_heroine12.prevMouseBtns = mb;
                POINT pt{};
                RECT client{};
                if (GetCursorPos(&pt) && ScreenToClient(params.hFocusWindow, &pt) &&
                    GetClientRect(params.hFocusWindow, &client)) {
                    if (acceptInput && g_heroine12.hasPrevMousePt &&
                        g_heroine12.player->mapClientToVirtual(static_cast<float>(pt.x), static_cast<float>(pt.y),
                                                               static_cast<float>(client.right - client.left),
                                                               static_cast<float>(client.bottom - client.top),
                                                               mouseVx, mouseVy)) {
                        mouseMoved = (pt.x != g_heroine12.prevMousePt.x || pt.y != g_heroine12.prevMousePt.y);
                        mouseLeftClick = (mbPressed & 1u) != 0;
                        mouseRightClick = (mbPressed & 2u) != 0;
                    }
                    g_heroine12.prevMousePt = pt;
                    g_heroine12.hasPrevMousePt = true;
                }
            } else {
                g_heroine12.prevMouseBtns = 0;
                g_heroine12.hasPrevMousePt = false;
            }

            g_heroine12.player->tick(dtMs, pad, fastForward, mouseMoved, mouseVx, mouseVy,
                                     mouseLeftClick, mouseRightClick);
            if (g_heroine12.player->exitRequested()) {
                g_heroine12.playerOpen.store(false, std::memory_order_release);
                g_heroine12.player->close();
                restoreVnMenuMusic();
                g_heroine12.active.store(false, std::memory_order_release);
                g_heroine12.waitForRelease = true;
                g_heroine12.returnToStory = true;
                g_heroine12.resetInput();
                gameImage[kVnMenuInitFlag] = 1;
                needDetach = true;
            } else {
                g_heroine12.player->draw(device);
            }
        }
    }
    if (needDetach) detachHeroine12WndProc();
    else if (focusHwnd) attachHeroine12WndProc(focusHwnd);
}
