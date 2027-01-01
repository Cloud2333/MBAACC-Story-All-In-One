#pragma once
// Core i18n runtime primitives: atomic locale snapshot publication, thread-local
// resolve scope, host memory/ABI helpers, locale diagnostics, and x86 state guards.
#include "../contracts/locale.h"
#include "../core/hooks.h"
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

namespace i18n {
static_assert(sizeof(void*) == 4, "MBAACC requires x86");

// --- Snapshot publication ---
inline Snapshot published = std::make_shared<LocaleSnapshot>(AppLang::Jpn);
inline std::atomic<AppLang> publishedLang{AppLang::Jpn};
inline std::atomic<uint64_t> publishedDeviceEpoch{0};

inline AppLang activeLang() noexcept {
    return publishedLang.load(std::memory_order_acquire);
}

inline uint64_t activeDeviceEpoch() noexcept {
    return publishedDeviceEpoch.load(std::memory_order_acquire);
}

inline Snapshot active() {
    return std::atomic_load(&published);
}

inline void publish(Snapshot next) {
    const AppLang lang = next ? next->lang : AppLang::Jpn;
    const uint64_t epoch = next ? next->deviceEpoch : 0;
    std::atomic_store(&published, std::move(next));
    publishedLang.store(lang, std::memory_order_release);
    publishedDeviceEpoch.store(epoch, std::memory_order_release);
}

// --- Thread-local resolve scope ---
// A scene pins the same snapshot across probes and opens. Preparation may nest
// another scope without publishing it to the current frame or to worker threads.
struct ResolveContext {
    Snapshot snapshot;
    const char* mode = "base";
    bool forceStock = false;
};

inline thread_local ResolveContext resolveContext;

inline Snapshot current() {
    return resolveContext.snapshot ? resolveContext.snapshot : active();
}

inline AppLang currentLang() noexcept {
    return resolveContext.snapshot ? resolveContext.snapshot->lang : activeLang();
}

inline uint64_t currentDeviceEpoch() noexcept {
    return resolveContext.snapshot ? resolveContext.snapshot->deviceEpoch : activeDeviceEpoch();
}

class ScopedResolveMode {
    ResolveContext saved;

  public:
    ScopedResolveMode(Snapshot snapshot, const char* mode, bool stock = false) noexcept
        : saved(std::move(resolveContext)) {
        resolveContext = {std::move(snapshot), mode, stock};
    }

    ~ScopedResolveMode() noexcept {
        resolveContext = std::move(saved);
    }

    ScopedResolveMode(const ScopedResolveMode&) = delete;
    ScopedResolveMode& operator=(const ScopedResolveMode&) = delete;
};

struct ScopedForceStock : ScopedResolveMode {
    ScopedForceStock() : ScopedResolveMode(current(), resolveContext.mode, true) {}
};

// --- Host memory & ABI helpers ---
inline BYTE* image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
#ifdef MBAACC_TEST_HOST
BYTE* hostAddress(DWORD rva);
#else
inline BYTE* hostAddress(DWORD rva) {
    return image + rva;
}
#endif
template <class T> inline T host(DWORD rva) {
    return mbaa::fn<T>(hostAddress(rva));
}

inline DWORD callerRva(const void* ret) noexcept {
    return DWORD(reinterpret_cast<uintptr_t>(ret) - reinterpret_cast<uintptr_t>(image));
}

// Instruction operands can start at any byte, unlike aligned host fields.
template <class T> inline T readUnaligned(const void* p) noexcept {
    return mbaa::load<T>(p);
}

template <class T> inline T& field(void* p, DWORD offset) noexcept {
    return mbaa::ref<T>(p, offset);
}

template <class T> inline T& global(DWORD rva) {
    return field<T>(image, rva);
}

inline void* allocate(size_t size) {
    return host<void*(__cdecl*)(size_t)>(0x12CD13)(size);
}

inline const char* stringData(void* s) {
    return field<size_t>(s, 0x14) >= 16 ? field<const char*>(s, 0) : static_cast<char*>(s);
}

inline void* assign(void* s, const char* bytes, size_t n) {
    return host<void*(__thiscall*)(void*, const char*, size_t)>(0x003F50)(s, bytes, n);
}

// --- Locale diagnostics ---
inline void report(const char* message) noexcept {
    OutputDebugStringA("[MBAACC i18n] ");
    OutputDebugStringA(message ? message : "");
    OutputDebugStringA("\n");
}

// The host queries the current row every frame. Report a deferred request
// only when its blocking condition changes.
inline void (*localeLog)(const char*) noexcept = nullptr;
inline thread_local const char* lastLocaleGuard = nullptr;

inline void traceLocale(const char* event, int target = -1) noexcept {
    char line[200]{};
    const auto s = active();
    _snprintf_s(line, sizeof(line) - 2, _TRUNCATE,
                "[locale] tid=%lu lang=%d target=%d epoch=%llu device=%llu %s",
                GetCurrentThreadId(), s ? int(s->lang) : -1, target,
                s ? s->epoch : 0ULL, s ? s->deviceEpoch : 0ULL, event ? event : "");
    report(line);
    if (localeLog) {
        strcat_s(line, "\r\n");
        localeLog(line);
    }
}

inline bool localeFailure(const char* guard) noexcept {
    if (lastLocaleGuard != guard) {
        traceLocale(guard);
    }
    lastLocaleGuard = guard;
    return false;
}

// --- Hook & x86 state-save aliases ---
using mbaa::call;
using mbaa::Hook;
using mbaa::indirect;
using mbaa::jump;
using mbaa::PatchKind;
using mbaa::pointer;
using mbaa::require;
} // namespace i18n

// EBP remains available to host code. EBP/ESP and all volatile state are
// restored by popad and fxrstor, including outstanding x87 temporaries.
#define MBAACC_SAVE_STATE \
    __asm pushfd \
    __asm pushad \
    __asm mov ebp, esp \
    __asm sub esp, 528 \
    __asm and esp, -16 \
    __asm fxsave [esp] \
    __asm fninit \
    __asm cld
#define MBAACC_RESTORE_STATE \
    __asm fxrstor [esp] \
    __asm mov esp, ebp \
    __asm popad \
    __asm popfd
