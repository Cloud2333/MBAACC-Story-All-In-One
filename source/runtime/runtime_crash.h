#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// Stack-safe crash logging (0xC00000FD VEH) and per-thread stack guarantee setup.

inline void ensureThreadStackGuarantee() noexcept {
    static thread_local bool guaranteed = false;
    if (!guaranteed) {
        guaranteed = true;
        ULONG stackGuarantee = 32768;
        SetThreadStackGuarantee(&stackGuarantee);
    }
}

struct CrashBuf {
    char data[4096];
    size_t len = 0;
    void put(const char* s) noexcept {
        while (s && *s && len + 1 < sizeof(data)) data[len++] = *s++;
    }
    void hex32(DWORD v) noexcept {
        static constexpr char kHex[] = "0123456789ABCDEF";
        for (int shift = 28; shift >= 0 && len + 1 < sizeof(data); shift -= 4)
            data[len++] = kHex[(v >> shift) & 0xFu];
    }
    void dec(DWORD v) noexcept {
        char tmp[16];
        int n = 0;
        do { tmp[n++] = static_cast<char>('0' + (v % 10)); v /= 10; } while (v && n < 16);
        while (n > 0 && len + 1 < sizeof(data)) data[len++] = tmp[--n];
    }
};
std::atomic_flag g_crashLogged = ATOMIC_FLAG_INIT;
CrashBuf g_crashBuf;
char g_crashModPath[MAX_PATH];
wchar_t g_crashLogPath[MAX_PATH];

void appendCrashModuleResolved(DWORD addr, HMODULE mod) noexcept {
    g_crashBuf.hex32(addr);
    if (mod) {
        g_crashModPath[0] = '\0';
        if (GetModuleFileNameA(mod, g_crashModPath, MAX_PATH)) {
            const char* base = g_crashModPath;
            for (const char* p = g_crashModPath; *p; ++p)
                if (*p == '\\' || *p == '/') base = p + 1;
            g_crashBuf.put("(");
            g_crashBuf.put(base);
            g_crashBuf.put("+0x");
            g_crashBuf.hex32(addr - static_cast<DWORD>(reinterpret_cast<uintptr_t>(mod)));
            g_crashBuf.put(")");
        }
    }
}

void appendCrashModule(DWORD addr) noexcept {
    HMODULE mod = nullptr;
    if (!GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                            GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(addr)), &mod)) {
        mod = nullptr;
    }
    appendCrashModuleResolved(addr, mod);
}

// Minimal stack-safe diagnostic logger for fatal 0xC00000FD stack overflows.
// Never suppresses or alters exception dispatch (always returns EXCEPTION_CONTINUE_SEARCH).
LONG WINAPI onStackOverflow(EXCEPTION_POINTERS* ep) {
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord) return EXCEPTION_CONTINUE_SEARCH;
    if (ep->ExceptionRecord->ExceptionCode != EXCEPTION_STACK_OVERFLOW) return EXCEPTION_CONTINUE_SEARCH;
    if (g_crashLogged.test_and_set()) return EXCEPTION_CONTINUE_SEARCH;
    g_crashBuf.len = 0;
    const auto* ctx = ep->ContextRecord;
    g_crashBuf.put("[crash] 0xC00000FD tid=");
    g_crashBuf.dec(GetCurrentThreadId());
    g_crashBuf.put(" eip=0x");
    appendCrashModule(ctx->Eip);
    g_crashBuf.put(" esp=0x");
    g_crashBuf.hex32(ctx->Esp);
    g_crashBuf.put(" ebp=0x");
    g_crashBuf.hex32(ctx->Ebp);
    g_crashBuf.put(" ed=");
    g_crashBuf.dec(static_cast<DWORD>(g_storyEdition));
    if (gameImage) {
        g_crashBuf.put(" scr=");
        g_crashBuf.dec(*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen));
    }
    g_crashBuf.put("\r\n[crash] ebp_chain:");
    const auto* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    const DWORD stackHi = static_cast<DWORD>(reinterpret_cast<uintptr_t>(tib->StackBase));
    const DWORD stackLo = static_cast<DWORD>(reinterpret_cast<uintptr_t>(tib->StackLimit));
    const DWORD lo = stackLo > ctx->Esp ? stackLo : ctx->Esp;
    DWORD frame = ctx->Ebp;
    for (int i = 0; i < 24 && frame >= lo && frame < stackHi && stackHi - frame >= 8 && (frame & 3u) == 0; ++i) {
        const DWORD next = *reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(frame));
        const DWORD ret = *reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(frame + 4));
        g_crashBuf.put(" 0x");
        appendCrashModule(ret);
        if (next <= frame) break;
        frame = next;
    }
    g_crashBuf.put("\r\n[crash] stack_scan:");
    DWORD sp = (lo & 3u) ? (lo <= 0xFFFFFFFCu ? ((lo + 3u) & ~3u) : stackHi) : lo;
    int hits = 0;
    for (int i = 0; i < 256 && hits < 20 && sp >= lo && sp < stackHi && stackHi - sp >= 4; ++i, sp += 4) {
        const DWORD val = *reinterpret_cast<const DWORD*>(static_cast<uintptr_t>(sp));
        HMODULE mod = nullptr;
        if (val >= 0x10000u && GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                                  GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                                                  reinterpret_cast<LPCSTR>(static_cast<uintptr_t>(val)),
                                                  &mod) && mod) {
            g_crashBuf.put(" 0x");
            appendCrashModuleResolved(val, mod);
            ++hits;
        }
    }
    g_crashBuf.put("\r\n");
    if (modDirectory[0] && appendPath(g_crashLogPath, modDirectory, L"hook.log")) {
        HANDLE file = CreateFileW(g_crashLogPath, FILE_APPEND_DATA,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                                  OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            WriteFile(file, g_crashBuf.data, static_cast<DWORD>(g_crashBuf.len), &written, nullptr);
            CloseHandle(file);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
