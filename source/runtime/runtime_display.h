#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// Display mode integration: Borderless fullscreen, Alt+Enter, _App.ini persistence, window styles.

template<typename T = int>
T& displayGlobal(DWORD rva) {
    return *reinterpret_cast<T*>(gameImage + rva);
}

int& hostWindowed() { return displayGlobal(kHostWindowed); }
int& hostPosX() { return displayGlobal(kHostPosX); }
int& hostPosY() { return displayGlobal(kHostPosY); }

struct DisplayState {
    std::atomic<bool> borderless{false};
    bool lastFullscreenBorderless = false;
    bool targetBorderless = false;
    std::atomic<int> pendingBorderless{-1}; // -1 = none, 0 = disabled, 1 = enabled
    int savedWindowPosX = 0, savedWindowPosY = 0;
    bool hasSavedWindowPos = false;
    bool restoreSavedPosPending = false;
    LONG savedExStyle = 0;
    bool savedExStyleValid = false;
} g_display;

DWORD originalFillD3dParams = 0, liveBackBufferResume = 0, altEnterResume = 0;
constexpr UINT kRestoreCursor = WM_APP + 0x71;

// Per-thread cursor visibility cache (-1 = unknown, 0 = hidden, 1 = visible) to avoid
// redundant ShowCursor() syscall pairs on every WM_SETCURSOR mouse move.
thread_local int g_threadCursorState = -1;

void setThreadCursorVisible(bool visible, bool force = true) noexcept {
    const int target = visible ? 1 : 0;
    if (!force && g_threadCursorState == target) return;
    bool reached = false;
    for (int i = 0; i < 32; ++i) {
        const int count = ShowCursor(visible);
        if (count == (visible ? 0 : -1)) { reached = true; break; }
        if ((count >= 0) == visible) {
            ShowCursor(!visible);
            reached = true;
            break;
        }
    }
    g_threadCursorState = reached ? target : -1;
}

int currentDisplayMode() {
    return !hostWindowed() ? 0 : (g_display.borderless.load(std::memory_order_acquire) ? 2 : 1);
}

void restoreWindowPosition() {
    hostPosX() = g_display.savedWindowPosX;
    hostPosY() = g_display.savedWindowPosY;
}

int __cdecl loadAppIniHook() {
    const int result = reinterpret_cast<int(__cdecl*)()>(gameImage + kLoadAppIni)();
    g_display.savedWindowPosX = hostPosX();
    g_display.savedWindowPosY = hostPosY();
    g_display.hasSavedWindowPos = true;
    wchar_t path[MAX_PATH];
    const bool borderless = appendPath(path, gameDirectory, L"System\\_App.ini")
        && GetPrivateProfileIntW(L"System", L"Borderless", 0, path) != 0;
    g_display.borderless.store(borderless, std::memory_order_release);
    if (borderless) hostWindowed() = 1;
    g_display.lastFullscreenBorderless = g_display.targetBorderless = borderless;
    g_display.pendingBorderless.store(-1, std::memory_order_release);
    return result;
}

int __cdecl saveAppIniHook() {
    if (!hostWindowed()) g_display.borderless.store(false, std::memory_order_release);
    const bool isBorderless = g_display.borderless.load(std::memory_order_acquire);
    const int x = hostPosX(), y = hostPosY();
    const bool swapPosition = isBorderless && g_display.hasSavedWindowPos;
    if (swapPosition) restoreWindowPosition();
    const int result = reinterpret_cast<int(__cdecl*)()>(gameImage + kSaveAppIni)();
    if (swapPosition) {
        hostPosX() = x;
        hostPosY() = y;
    }
    wchar_t path[MAX_PATH];
    if (appendPath(path, gameDirectory, L"System\\_App.ini")) {
        if (i18n::active()->catalog) i18n::saveLanguageIni();
        WritePrivateProfileStringW(L"System", L"Borderless", isBorderless ? L" 1" : L" 0", path);
    }
    return result;
}

RECT displayMonitor(HWND hwnd) {
    RECT rc{};
    HMONITOR monitor;
    if (g_display.hasSavedWindowPos && (!hwnd || !GetWindowRect(hwnd, &rc) || IsRectEmpty(&rc))) {
        monitor = MonitorFromPoint({g_display.savedWindowPosX + 32, g_display.savedWindowPosY + 32},
                                   MONITOR_DEFAULTTONEAREST);
    } else {
        monitor = MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST);
    }
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) return info.rcMonitor;
    return {0, 0, GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN)};
}

struct D3dInitParams {
    HWND hwnd;
    int windowed, width, height;
};

void __cdecl adjustD3dParams(D3dInitParams* out) {
    if (!g_display.borderless.load(std::memory_order_acquire) || !hostWindowed()) return;
    const RECT rc = displayMonitor(out->hwnd);
    out->windowed = 1;
    out->width = rc.right - rc.left;
    out->height = rc.bottom - rc.top;
}

// The caller reuses EDX as the next call's ECX.
__declspec(naked) void fillD3dParamsHook() {
    __asm {
        push edx
        call dword ptr [originalFillD3dParams]
        call adjustD3dParams
        pop edx
        ret
    }
}

void __fastcall appendScreenModeHook(void* vec, void*, void** item) {
    using Construct = void*(__thiscall*)(void*, const char*, const char*, int);
    using Attach = void(__thiscall*)(void*, void*);
    using Append = void(__thiscall*)(void*, void**);
    if (item && *item) {
        if (void* storage = mbaaNew(0x34)) {
            void* value = reinterpret_cast<Construct>(gameImage + 0x034DB0)(storage, "BORDERLESS", "BORDERLESS", 2);
            auto** methods = *static_cast<void***>(*item);
            reinterpret_cast<Attach>(methods[0x44 / 4])(*item, value);
        }
    }
    reinterpret_cast<Append>(gameImage + kAppendScreenMode)(vec, item);
}

void __fastcall initScreenModeHook(void* page, void*, const char* key, int) {
    using SetValue = void(__thiscall*)(void*, const char*, int);
    reinterpret_cast<SetValue>(gameImage + kInitScreenMode)(page, key, currentDisplayMode());
}

int selectedVsync(void* opts) {
    using Find = void*(__thiscall*)(void*, const char*);
    using Index = int(__thiscall*)(void*);
    using Value = int(__thiscall*)(void*, int);
    void* page = **reinterpret_cast<void***>(static_cast<BYTE*>(opts) + 0xC);
    void* item = reinterpret_cast<Find>(gameImage + 0x04C890)(page, "Vsync");
    if (!item) return 0;
    auto** methods = *static_cast<void***>(item);
    const int index = reinterpret_cast<Index>(methods[0x28 / 4])(item);
    return reinterpret_cast<Value>(methods[0x18 / 4])(item, index);
}

int __fastcall readScreenCfgHook(void* opts, void*, int* res, int* cur, int* sel) {
    using Read = int(__thiscall*)(void*, int*, int*, int*);
    reinterpret_cast<Read>(gameImage + kReadScreenCfg)(opts, res, cur, sel);
    *cur = currentDisplayMode();
    const auto* settings = displayGlobal<BYTE*>(kHostSettingsPtr);
    const bool vsyncChanged = settings && selectedVsync(opts) != *reinterpret_cast<const int*>(settings + 0x1E8);
    return *cur != *sel || res[0] != displayGlobal(kHostScreenW) || res[1] != displayGlobal(kHostScreenH)
        || vsyncChanged;
}

void queueBorderless(bool enabled) {
    g_display.pendingBorderless.store(enabled ? 1 : 0, std::memory_order_release);
}

int __fastcall confirmScreenCfgHook(void* opts, void*, int* res, int* cur, int* sel) {
    if (!readScreenCfgHook(opts, nullptr, res, cur, sel)) return 0;
    queueBorderless(*sel == 2);
    // Stock compares these two values to decide whether D3D Windowed must toggle.
    *cur = *cur != 0;
    *sel = *sel != 0;
    return 1;
}

void __stdcall resolveLiveBackBufferSize(int windowed, int* width, int* height) {
    const int pending = g_display.pendingBorderless.exchange(-1, std::memory_order_acq_rel);
    const bool want = pending >= 0 ? (pending != 0) : g_display.borderless.load(std::memory_order_acquire);
    g_display.targetBorderless = windowed && want;
    if (g_display.targetBorderless) {
        HWND hwnd = displayGlobal<HWND>(kHostHwnd);
        const RECT rc = displayMonitor(hwnd ? hwnd : displayGlobal<HWND>(kHostMainHwnd));
        *width = rc.right - rc.left;
        *height = rc.bottom - rc.top;
    } else {
        *width = displayGlobal(kHostScreenW);
        *height = displayGlobal(kHostScreenH);
    }
}

// ECX and XMM1 both carry presentation parameters past the replaced stores.
__declspec(naked) void liveBackBufferHook() {
    __asm {
        pushad
        sub esp, 16
        movdqu [esp], xmm1
        lea eax, [ebp-4Ch]
        push eax
        lea eax, [ebp-50h]
        push eax
        push ecx
        call resolveLiveBackBufferSize
        movdqu xmm1, [esp]
        add esp, 16
        popad
        jmp dword ptr [liveBackBufferResume]
    }
}

void handleAltEnter() {
    auto& request = displayGlobal(kHostRequestChangeScreen);
    if (request || displayGlobal<BYTE>(kHostResetPending)) return;
    const int mode = currentDisplayMode();
    if (mode != 1) g_display.lastFullscreenBorderless = mode == 2;
    queueBorderless(mode == 1 && g_display.lastFullscreenBorderless);
    displayGlobal(kHostKeepWindowedFlag) = g_display.lastFullscreenBorderless;
    request = 1;
}

__declspec(naked) void altEnterHook() {
    __asm {
        pushfd
        pushad
        call handleAltEnter
        popad
        popfd
        jmp dword ptr [altEnterResume]
    }
}

BOOL __fastcall onModeChangedHook(HWND* window, int windowed) {
    const bool wasWindowed = hostWindowed() != 0;
    const bool wasBorderless = g_display.borderless.load(std::memory_order_acquire);
    RECT rc{};
    if (wasWindowed && !wasBorderless && window && *window && !IsIconic(*window) &&
        GetWindowRect(*window, &rc)) {
        g_display.savedWindowPosX = rc.left;
        g_display.savedWindowPosY = rc.top;
        g_display.hasSavedWindowPos = true;
    }
    const bool nowBorderless = windowed && g_display.targetBorderless;
    g_display.borderless.store(nowBorderless, std::memory_order_release);
    if (nowBorderless || !windowed) g_display.lastFullscreenBorderless = nowBorderless;
    g_display.restoreSavedPosPending =
        windowed && !nowBorderless && (wasBorderless || !wasWindowed) && g_display.hasSavedWindowPos;
    return reinterpret_cast<BOOL(__fastcall*)(HWND*, int)>(gameImage + kOnModeChanged)(window, windowed);
}

void __fastcall applyWindowStyleHook(HWND* window, void*) {
    HWND hwnd = window ? *window : nullptr;
    if (hostWindowed() && g_display.borderless.load(std::memory_order_acquire) && hwnd) {
        const RECT rc = displayMonitor(hwnd);
        if (!g_display.savedExStyleValid) {
            g_display.savedExStyle = GetWindowLongA(hwnd, GWL_EXSTYLE);
            g_display.savedExStyleValid = true;
        }
        constexpr LONG style = static_cast<LONG>(WS_POPUP | WS_VISIBLE | WS_CLIPCHILDREN | WS_SYSMENU | WS_MINIMIZEBOX);
        constexpr LONG edges = WS_EX_DLGMODALFRAME | WS_EX_WINDOWEDGE | WS_EX_CLIENTEDGE | WS_EX_STATICEDGE;
        SetWindowLongA(hwnd, GWL_STYLE, style);
        SetWindowLongA(hwnd, GWL_EXSTYLE, g_display.savedExStyle & ~edges);
        SetWindowPos(hwnd, HWND_NOTOPMOST, rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
        ShowWindow(hwnd, SW_SHOWNORMAL);
        setThreadCursorVisible(isHeroine12Active(), true);
        UpdateWindow(hwnd);
        return;
    }
    if (hwnd && g_display.savedExStyleValid) {
        SetWindowLongA(hwnd, GWL_EXSTYLE, g_display.savedExStyle);
        g_display.savedExStyleValid = false;
    }
    if (hostWindowed() && g_display.restoreSavedPosPending) {
        restoreWindowPosition();
        g_display.restoreSavedPosPending = false;
    }
    reinterpret_cast<void(__thiscall*)(HWND*)>(gameImage + kApplyWindowStyle)(window);
    g_threadCursorState = -1;
    if (hostWindowed() && hwnd) {
        SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
}
