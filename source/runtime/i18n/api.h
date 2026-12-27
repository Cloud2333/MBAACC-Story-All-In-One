#pragma once
#ifndef NOMINMAX
#define NOMINMAX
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
enum class AppLang : int { Jpn = 0, Eng = 1, Zh = 2, Kor = 3, Rus = 4 };
constexpr int nativeSlot(AppLang lang) noexcept {
    return lang == AppLang::Eng || lang == AppLang::Rus ? 1 : 0;
}
constexpr UINT codePage(AppLang lang) noexcept {
    switch (lang) {
    case AppLang::Zh: return 936u;
    case AppLang::Kor: return 949u;
    case AppLang::Rus: return 1251u;
    default: return 932u;
    }
}
constexpr const char* locales[] = {"jpn", "eng", "zh", "kor", "rus"};
constexpr bool isLocalizedSpriteLang(AppLang lang) noexcept {
    return lang == AppLang::Zh || lang == AppLang::Kor || lang == AppLang::Rus;
}
constexpr const char* modes[] = {"base", "vn", "react", "mbac", "boss_rush", "drama", "heroine12", "vs"};

class Catalog;
struct MenuCatalog;
struct LocaleSnapshot {
    const AppLang lang;
    const int nativeSlot;
    const uint64_t epoch, deviceEpoch;
    const std::shared_ptr<const Catalog> catalog;
    const std::shared_ptr<const MenuCatalog> menu;
    explicit LocaleSnapshot(AppLang l, uint64_t generation = 0, uint64_t device = 0,
                            std::shared_ptr<const Catalog> files = {}, std::shared_ptr<const MenuCatalog> atlas = {})
        : lang(l), nativeSlot(i18n::nativeSlot(l)), epoch(generation), deviceEpoch(device),
          catalog(std::move(files)), menu(std::move(atlas)) {}
};
using Snapshot = std::shared_ptr<const LocaleSnapshot>;
inline Snapshot published = std::make_shared<LocaleSnapshot>(AppLang::Jpn);
inline std::atomic<AppLang> publishedLang{AppLang::Jpn};
inline AppLang activeLang() noexcept { return publishedLang.load(std::memory_order_acquire); }
inline Snapshot active() { return std::atomic_load(&published); }
inline void publish(Snapshot next) {
    publishedLang.store(next ? next->lang : AppLang::Jpn, std::memory_order_release);
    std::atomic_store(&published, std::move(next));
}

// A scene pins the same snapshot across probes and opens. Preparation may nest
// another scope without publishing it to the current frame or to worker threads.
struct ResolveContext {
    Snapshot snapshot;
    const char* mode = "base";
    bool forceStock = false;
};
inline thread_local ResolveContext resolveContext;
inline Snapshot current() { return resolveContext.snapshot ? resolveContext.snapshot : active(); }
inline AppLang currentLang() noexcept {
    return resolveContext.snapshot ? resolveContext.snapshot->lang : activeLang();
}
class ScopedResolveMode {
    const ResolveContext saved = resolveContext;
public:
    ScopedResolveMode(Snapshot snapshot, const char* mode, bool stock = false) {
        resolveContext = {std::move(snapshot), mode, stock};
    }
    ~ScopedResolveMode() { resolveContext = saved; }
    ScopedResolveMode(const ScopedResolveMode&) = delete;
    ScopedResolveMode& operator=(const ScopedResolveMode&) = delete;
};
struct ScopedForceStock : ScopedResolveMode {
    ScopedForceStock() : ScopedResolveMode(current(), resolveContext.mode, true) {}
};

inline BYTE* image = reinterpret_cast<BYTE*>(GetModuleHandleW(nullptr));
#ifdef MBAACC_TEST_HOST
BYTE* hostAddress(DWORD rva);
#else
inline BYTE* hostAddress(DWORD rva) { return image + rva; }
#endif
template<class T> inline T host(DWORD rva) { return reinterpret_cast<T>(hostAddress(rva)); }
inline DWORD callerRva(const void* ret) noexcept {
    return DWORD(reinterpret_cast<uintptr_t>(ret) - reinterpret_cast<uintptr_t>(image));
}
// Instruction operands can start at any byte, unlike aligned host fields.
template<class T> inline T readUnaligned(const void* p) noexcept {
    static_assert(std::is_trivially_copyable_v<T>);
    T value;
    std::memcpy(&value, p, sizeof(value));
    return value;
}
template<class T> inline T& field(void* p, DWORD offset) {
    return *reinterpret_cast<T*>(static_cast<BYTE*>(p) + offset);
}
template<class T> inline T& global(DWORD rva) { return field<T>(image, rva); }
inline void* allocate(size_t size) { return host<void*(__cdecl*)(size_t)>(0x12CD13)(size); }
inline const char* stringData(void* s) {
    return field<size_t>(s, 0x14) >= 16 ? field<const char*>(s, 0) : static_cast<char*>(s);
}
inline void* assign(void* s, const char* bytes, size_t n) {
    return host<void*(__thiscall*)(void*, const char*, size_t)>(0x003F50)(s, bytes, n);
}
inline void report(const char* message) noexcept {
    OutputDebugStringA("[MBAACC i18n] ");
    OutputDebugStringA(message);
    OutputDebugStringA("\n");
}

// The host queries the current row every frame. Report a deferred request
// only when its blocking condition changes.
inline void (*localeLog)(const char*) noexcept = nullptr;
inline thread_local const char* lastLocaleGuard = nullptr;
inline void traceLocale(const char* event, int target = -1) noexcept {
    char line[200];
    const auto s = active();
    _snprintf_s(line, sizeof(line) - 2, _TRUNCATE,
                "[locale] tid=%lu lang=%d target=%d epoch=%llu device=%llu %s",
                GetCurrentThreadId(), int(s->lang), target, s->epoch, s->deviceEpoch, event);
    report(line);
    if (localeLog) {
        strcat_s(line, "\r\n");
        localeLog(line);
    }
}
inline bool localeFailure(const char* guard) noexcept {
    if (lastLocaleGuard != guard) traceLocale(guard);
    lastLocaleGuard = guard;
    return false;
}

// Integration consumes these descriptors in its single validated patch batch.
// Call = E8, Indirect = FF 15 replaced by E8 + NOP, Pointer = IAT/vtable.
// LiteralCall is a five-byte push/mov imm32 replaced by E8. Validate the
// original relocated operand at rva+1, not a relative call destination.
enum class PatchKind { Call, Jump, Indirect, Pointer, LiteralCall, Bytes, InlineCall };
struct Hook {
    DWORD rva;
    PatchKind kind;
    DWORD span;
    DWORD originalTarget; // RVA for direct calls, IAT operand or vtable entry
    const void* replacement;
};
template<class F> inline Hook call(DWORD site, DWORD original, F replacement) {
    return {site, PatchKind::Call, 5, original, reinterpret_cast<const void*>(replacement)};
}
template<class F> inline Hook jump(DWORD site, DWORD length, F replacement) {
    return {site, PatchKind::Jump, length, 0, reinterpret_cast<const void*>(replacement)};
}
template<class F> inline Hook pointer(DWORD site, F replacement, DWORD original = 0) {
    return {site, PatchKind::Pointer, 4, original, reinterpret_cast<const void*>(replacement)};
}
template<class F> inline Hook indirect(DWORD site, DWORD slot, F replacement) {
    return {site, PatchKind::Indirect, 6, slot, reinterpret_cast<const void*>(replacement)};
}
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
