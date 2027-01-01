#pragma once
// Zero-heap VEH/SEH crash and first-chance local AV logging with bounded output.
#include "process.h"
#include "crash_context.h"
#include <tlhelp32.h>
#include <atomic>
#include <cstdio>

extern "C" IMAGE_DOS_HEADER __ImageBase;

inline namespace mbaacc {

// --- Stack Reserve & Fixed Crash Buffer ---

inline void ensureThreadStackGuarantee() noexcept {
    static thread_local bool guaranteed = false;
    if (!guaranteed) {
        ULONG stackGuarantee = 32768;
        if (SetThreadStackGuarantee(&stackGuarantee)) {
            guaranteed = true;
        }
    }
}

struct CrashBuf {
    static constexpr size_t limit = 4096 - 2; // Always leave room for CRLF.
    char data[limit + 2];
    size_t len = 0;

    void finish() noexcept {
        if (len > limit) {
            len = limit;
        }
        data[len++] = '\r';
        data[len++] = '\n';
    }

    void put(const char* s) noexcept {
        while (s && *s && len < limit) {
            data[len++] = *s++;
        }
    }

    void hex32(DWORD v) noexcept {
        static constexpr char kHex[] = "0123456789ABCDEF";
        for (int shift = 28; shift >= 0 && len < limit; shift -= 4) {
            data[len++] = kHex[(v >> shift) & 0xFu];
        }
    }

    void dec(DWORD v) noexcept {
        char tmp[16];
        int n = 0;
        do {
            tmp[n++] = static_cast<char>('0' + (v % 10));
            v /= 10;
        } while (v && n < 16);
        while (n > 0 && len < limit) {
            data[len++] = tmp[--n];
        }
    }
};

std::atomic_flag g_crashLogging = ATOMIC_FLAG_INIT;
CrashBuf g_crashBuf;
wchar_t g_crashLogPath[MAX_PATH], g_crashHookPath[MAX_PATH];
LPTOP_LEVEL_EXCEPTION_FILTER g_previousFilter{};
PVOID g_overflowHandler{};

// --- Loaded Module Cache ---

struct ModuleSpan {
    DWORD base, end;
    char name[65];
};
ModuleSpan g_modules[64]{};
unsigned g_moduleCount{}, g_localCount{};

const ModuleSpan* crashModule(DWORD addr, unsigned count) noexcept {
    for (unsigned i = 0; i < count; ++i) {
        const auto& m = g_modules[i];
        if (addr >= m.base && addr < m.end) {
            return &m;
        }
    }
    return nullptr;
}

// Populate once before registering either handler. The two local images take
// priority even if the loader snapshot is unavailable or the cache fills up.
void cacheModule(HMODULE module, DWORD size, const wchar_t* name) noexcept {
    const auto base = DWORD(module);
    if (!base || !size || size > ~DWORD{0} - base || g_moduleCount == _countof(g_modules) ||
        crashModule(base, g_moduleCount)) {
        return;
    }
    auto& m = g_modules[g_moduleCount++];
    m.base = base;
    m.end = base + size;
    unsigned i = 0;
    if (name) {
        for (; name[i] && i + 1 < _countof(m.name); ++i) {
            m.name[i] = name[i] < 128 ? char(name[i]) : '?';
        }
    }
    m.name[i] = '\0';
}

void cacheCrashModules() noexcept {
    HMODULE self{};
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS |
                                GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&g_crashBuf), &self)) {
        self = reinterpret_cast<HMODULE>(&__ImageBase);
    }
    const auto host = GetModuleHandleW(nullptr);
    for (auto module : {host, self}) {
        const auto* pe = mbaa::livePeHeaders(module);
        if (!pe) {
            continue;
        }
        wchar_t path[MAX_PATH]{};
        const auto length = GetModuleFileNameW(module, path, MAX_PATH);
        const wchar_t* name = module == host ? L"MBAA.exe" : L"dinput8.dll";
        if (length && length < MAX_PATH) {
            const auto* slash = wcsrchr(path, L'\\');
            name = slash ? slash + 1 : path;
        }
        cacheModule(module, pe->OptionalHeader.SizeOfImage, name);
    }
    g_localCount = g_moduleCount;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snapshot == INVALID_HANDLE_VALUE) {
        return;
    }
    MODULEENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    if (Module32FirstW(snapshot, &entry)) {
        do {
            cacheModule(entry.hModule, entry.modBaseSize, entry.szModule);
        } while (g_moduleCount < _countof(g_modules) && Module32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
}

// --- Stack Walk & Log Formatting ---

void appendCrashModule(DWORD addr, bool codeOnly = false) noexcept {
    const auto* module = crashModule(addr, g_moduleCount);
    if (codeOnly) {
        MEMORY_BASIC_INFORMATION page{};
        if (!module || !VirtualQuery(reinterpret_cast<void*>(addr), &page, sizeof(page)) ||
            DWORD(page.AllocationBase) != module->base || page.Type != MEM_IMAGE ||
            page.State != MEM_COMMIT || (page.Protect & (PAGE_GUARD | PAGE_NOACCESS)) ||
            !(page.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                              PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) {
            return;
        }
    }
    auto& out = g_crashBuf;
    out.put("0x");
    out.hex32(addr);
    if (module) {
        out.put("(");
        out.put(module->name);
        out.put("+0x");
        out.hex32(addr - module->base);
        out.put(")");
    }
}

void appendCrashStack(const CONTEXT& ctx) noexcept {
    const auto* tib = reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
    const DWORD hi = DWORD(tib->StackBase), limit = DWORD(tib->StackLimit);
    const DWORD lo = limit > ctx.Esp ? limit : ctx.Esp;
    auto& out = g_crashBuf;
    __try {
        out.put("\r\n[crash] ebp_chain");
        DWORD frame = ctx.Ebp;
        for (unsigned i = 0; i < 24 && out.len < out.limit && frame >= lo && frame < hi &&
                             hi - frame >= 8 && !(frame & 3u);
             ++i) {
            const auto* f = reinterpret_cast<const DWORD*>(frame);
            out.put(" ");
            appendCrashModule(f[1]);
            if (f[0] <= frame) {
                break;
            }
            frame = f[0];
        }
        // Optimized builds omit EBP. These are candidates, not unwound frames.
        out.put("\r\n[crash] stack_scan");
        DWORD sp = (lo + 3u) & ~3u;
        unsigned hits = 0;
        for (unsigned i = 0;
             i < 256 && hits < 20 && out.len < out.limit && sp >= lo && sp < hi && hi - sp >= 4;
             ++i, sp += 4) {
            const auto value = *reinterpret_cast<const DWORD*>(sp);
            if (value >= 0x10000u) {
                const auto before = out.len;
                out.put(" ");
                appendCrashModule(value, true);
                if (out.len > before + 1) {
                    ++hits;
                } else {
                    out.len = before;
                }
            }
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        out.put(" [unreadable stack]");
    }
}

bool writeCrashLog(const wchar_t* path) noexcept {
    const DWORD maxBytes =
        path == g_crashHookPath ? mbaa::log::kHookLogMaxBytes : mbaa::log::kCrashLogMaxBytes;
    return mbaa::log::appendBoundedNoHeap(path, g_crashBuf.data,
                                          static_cast<DWORD>(g_crashBuf.len), maxBytes);
}

// Protected by the same nonblocking guard as the shared formatting buffer.
bool firstAccessViolation(DWORD eip, DWORD faultVa) noexcept {
    struct Fault {
        DWORD eip, va;
    };
    static Fault seen[8]{};
    static unsigned count{};
    if (count == _countof(seen)) {
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (seen[i].eip == eip && seen[i].va == faultVa) {
            return false;
        }
    }
    seen[count++] = {eip, faultVa};
    return true;
}

void logCrash(const EXCEPTION_POINTERS* ep, bool firstChance = false) noexcept {
    if (!ep || !ep->ExceptionRecord || !ep->ContextRecord || g_crashLogging.test_and_set()) {
        return;
    }
    auto& out = g_crashBuf;
    const auto& ex = *ep->ExceptionRecord;
    const auto& ctx = *ep->ContextRecord;
    const DWORD faultVa = ex.NumberParameters >= 2 ? ex.ExceptionInformation[1] : 0;
    if (firstChance && !firstAccessViolation(ctx.Eip, faultVa)) {
        g_crashLogging.clear();
        return;
    }
    out.len = 0;
    out.put(firstChance ? "[first_chance_av] 0x" : "[crash] 0x");
    out.hex32(ex.ExceptionCode);
    out.put(" tid=");
    out.dec(GetCurrentThreadId());
    out.put(" fault=0x");
    out.hex32(DWORD(ex.ExceptionAddress));
    if ((ex.ExceptionCode == EXCEPTION_ACCESS_VIOLATION ||
         ex.ExceptionCode == EXCEPTION_IN_PAGE_ERROR) && ex.NumberParameters >= 2) {
        const auto op = ex.ExceptionInformation[0];
        out.put(op == 0 ? " read=0x" : op == 1 ? " write=0x" : op == 8 ? " execute=0x" : " va=0x");
        out.hex32(ex.ExceptionInformation[1]);
    }
    out.put(" eip=");
    appendCrashModule(ctx.Eip);
    const auto hexField = [&](const char* name, DWORD value) noexcept {
        out.put(name);
        out.hex32(value);
    };
    const auto decField = [&](const char* name, DWORD value) noexcept {
        out.put(name);
        out.dec(value);
    };
    hexField(" esp=0x", ctx.Esp);
    hexField(" ebp=0x", ctx.Ebp);
    hexField(" eax=0x", ctx.Eax);
    hexField(" ebx=0x", ctx.Ebx);
    hexField(" ecx=0x", ctx.Ecx);
    hexField(" edx=0x", ctx.Edx);
    hexField(" esi=0x", ctx.Esi);
    hexField(" edi=0x", ctx.Edi);
    using namespace mbaa::diagnostics;
    decField(" ed=", storyEdition.load(std::memory_order_relaxed));
    decField(" screen=", screen.load(std::memory_order_relaxed));
    decField(" online_phase=", phase.load(std::memory_order_relaxed));
    hexField(" css_site=0x", cssSite.load(std::memory_order_relaxed));
    decField(" css_seat=", cssSeat.load(std::memory_order_relaxed));
    decField(" local_port=", port.load(std::memory_order_relaxed));
    decField(" rollback_active=", rollback.load(std::memory_order_relaxed));
    hexField(" rollback_site=0x", site.load(std::memory_order_relaxed));
    decField(" step=", frame.load(std::memory_order_relaxed));
    decField(" silent=", silent.load(std::memory_order_relaxed));
    decField(" speculative=", speculative.load(std::memory_order_relaxed));
    const bool compact = firstChance || ex.ExceptionCode == EXCEPTION_STACK_OVERFLOW;
    if (!compact) {
        appendCrashStack(ctx);
    }
    out.finish();
    if (!writeCrashLog(g_crashLogPath) || !compact) {
        writeCrashLog(g_crashHookPath);
    }
    g_crashLogging.clear();
}

// --- Exception Handlers & Installation ---

LONG WINAPI onStackOverflow(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord) {
        const auto& ex = *ep->ExceptionRecord;
        if (ex.ExceptionCode == EXCEPTION_STACK_OVERFLOW) {
            logCrash(ep);
        } else if (ex.ExceptionCode == EXCEPTION_ACCESS_VIOLATION && ex.NumberParameters >= 2 &&
                   ep->ContextRecord && crashModule(ep->ContextRecord->Eip, g_localCount)) {
            logCrash(ep, true);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

LONG WINAPI onUnhandledCrash(EXCEPTION_POINTERS* ep) {
    if (ep && ep->ExceptionRecord &&
        (!g_overflowHandler || ep->ExceptionRecord->ExceptionCode != EXCEPTION_STACK_OVERFLOW)) {
        logCrash(ep);
    }
    return g_previousFilter ? g_previousFilter(ep) : EXCEPTION_CONTINUE_SEARCH;
}

void installCrashLogging() noexcept {
    if (g_crashLogPath[0] || !modDirectory[0]) {
        return;
    }
    if (!appendPath(g_crashLogPath, modDirectory, L"crash.log") ||
        !appendPath(g_crashHookPath, modDirectory, L"hook.log")) {
        g_crashLogPath[0] = 0;
        g_crashHookPath[0] = 0;
        return;
    }
    mbaa::log::maintainAll(modDirectory);
    cacheCrashModules();
    g_overflowHandler = AddVectoredExceptionHandler(1, onStackOverflow);
    g_previousFilter = SetUnhandledExceptionFilter(onUnhandledCrash);
    char message[96];
    sprintf_s(message, "[crash] installed veh=%u previous_filter=0x%08lX\r\n",
              unsigned(g_overflowHandler != nullptr), DWORD(g_previousFilter));
    logLine(message);
}
} // namespace mbaacc
