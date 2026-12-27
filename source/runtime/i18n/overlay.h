#pragma once
#include "catalog.h"

namespace i18n {
enum class Operation { Probe, Open, PackCheck };
inline thread_local bool inOverlay = false;
struct OverlayGuard {
    const bool previous = inOverlay;
    OverlayGuard() { inOverlay = true; }
    ~OverlayGuard() { inOverlay = previous; }
};

inline thread_local DWORD lastProbeAttributes = INVALID_FILE_ATTRIBUTES;

// A dynamic alias is still an immutable manifest record, never a filesystem search.
inline Route checkedFile(const Catalog& catalog, const FileRecord* file, Operation operation) {
    if (!file) return {Action::Absent};
    DWORD attr = INVALID_FILE_ATTRIBUTES;
    if (!regularFile(catalog.gameDirectory, file->relative, &attr)) return {Action::Error, file};
    lastProbeAttributes = attr;
    if (operation == Operation::PackCheck) {
        FileHandle check{CreateFileW(file->physical.c_str(), GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        LARGE_INTEGER bytes{};
        if (!GetFileSizeEx(check.value, &bytes) || static_cast<uint64_t>(bytes.QuadPart) != file->bytes)
            return {Action::Error, file};
    }
    return {Action::Override, file};
}
// A declared stock/absent route is terminal. Only a miss permits dynamic aliases
// or inheritance from base, whose overrides must authorize the consuming mode.
inline const Route* matchNormalized(const Catalog& catalog, std::string_view mode,
                                    const char* lang, std::string_view path, bool inheritBase = false) {
    if (inheritBase && mode == "base") return nullptr;
    const std::string_view scope = inheritBase ? std::string_view("base") : mode;
    for (const auto language : {lang, "common"}) {
        const auto* match = catalog.find(scope, language, path);
        if (!match) continue;
        if (inheritBase && match->action == Action::Override &&
            match->file->allowed_modes.find(mode) == match->file->allowed_modes.end()) continue;
        return match;
    }
    return nullptr;
}
inline Route resolveMatch(const Catalog& catalog, const Route* match, Operation operation) {
    if (!match) return {};
    return match->action == Action::Override ? checkedFile(catalog, match->file, operation) : *match;
}
inline Route resolve(const LocaleSnapshot& snapshot, std::string_view mode,
                     std::wstring_view virtualPath, Operation operation) {
    if (resolveContext.forceStock || !snapshot.catalog) return {};
    const auto& catalog = *snapshot.catalog;
    const auto path = normalize(virtualPath, catalog.normalizedGameDir, true);
    if (path.empty()) return {Action::Error};
    if (stockArchive(path) || path.compare(0, 7, "system/") == 0 || path.compare(0, 6, "saves/") == 0 ||
        path.compare(0, 10, "mbaacc_cn/") == 0) return {};
    if (!known(modes, mode) || static_cast<unsigned>(snapshot.lang) >= std::size(locales))
        return {Action::Error};
    const char* lang = locales[int(snapshot.lang)];
    const auto* match = matchNormalized(catalog, mode, lang, path);
    if (!match) match = matchNormalized(catalog, mode, lang, path, true);
    return resolveMatch(catalog, match, operation);
}
inline Route resolve(const LocaleSnapshot& snapshot, std::string_view mode, std::string_view path,
                     Operation operation) {
    return resolve(snapshot, mode, wideAscii(path), operation);
}

inline SRWLOCK publicationLock = SRWLOCK_INIT;
inline thread_local bool preparingLocale = false;
inline thread_local unsigned readDepth = 0;
struct LocalizedRead {
    LocalizedRead() { if (!readDepth++ && !preparingLocale) AcquireSRWLockShared(&publicationLock); }
    ~LocalizedRead() { if (!--readDepth && !preparingLocale) ReleaseSRWLockShared(&publicationLock); }
};
using SceneRoute = Route(*)(const Snapshot&, const std::wstring&, Operation);
using MediaOpened = void(*)(const Snapshot&, const std::wstring&, const FileRecord*);
inline SceneRoute sceneRoute = nullptr;
inline MediaOpened mediaOpened = nullptr;
inline std::wstring_view hostPathView(LPCWSTR path, wchar_t (&)[MAX_PATH]) noexcept {
    return path ? std::wstring_view(path) : std::wstring_view{};
}
inline std::wstring_view hostPathView(LPCSTR path, wchar_t (&wide)[MAX_PATH]) noexcept {
    int n = MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, path, -1, wide, MAX_PATH);
    if (!n && GetACP() != 932)
        n = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, path, -1, wide, MAX_PATH);
    return n > 1 ? std::wstring_view(wide, static_cast<size_t>(n - 1)) : std::wstring_view{};
}
inline void opened(const Snapshot& snapshot, const std::wstring& path, const FileRecord* file) noexcept {
    if (mediaOpened && !path.empty() && !resolveContext.forceStock && !inOverlay) {
        const DWORD error = GetLastError();
        try { mediaOpened(snapshot, path, file); }
        catch (...) { report("Could not bind media loop"); }
        SetLastError(error);
    }
}
template<class Char> inline bool clearlyOutsideNamespace(const Char* path) noexcept {
    // Empty, UNC/device (\\.\, \\?\), or root-relative (\foo, /foo) paths can
    // never normalize to a game-relative resource key.
    return !path || !path[0] || path[0] == Char('\\') || path[0] == Char('/');
}
// mediaWasOpened only consumes bgm/bgmme*. Keep the already converted path for
// those opens. The callback remains responsible for full resource-key validation.
inline bool isBgmRequest(std::wstring_view path) noexcept {
    while (path.size() >= 2 && path[0] == L'.' && (path[1] == L'/' || path[1] == L'\\'))
        path.remove_prefix(2);
    if (!pathStartsWithDir(path, L"bgm/")) return false;
    path.remove_prefix(4);
    while (!path.empty() && (path.front() == L'/' || path.front() == L'\\')) path.remove_prefix(1);
    return pathStartsWithDir(path, L"bgmme");
}
template<class Path> inline Route hostRoute(const Snapshot& snapshot, Path path, Operation operation,
                                            std::wstring* mediaPathOut = nullptr) noexcept {
    if (mediaPathOut) mediaPathOut->clear();
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock || !snapshot->catalog) return {};
    OverlayGuard guard;
    try {
        wchar_t wideBuf[MAX_PATH];
        const auto view = hostPathView(path, wideBuf);
        if (view.empty()) return {};
        // Short-circuit absolute paths outside the game directory (e.g. C:\Windows\..., Steam\...)
        // before any heap allocation, normalization or scene routing.
        std::wstring_view relative = view;
        if (view.size() >= 2 && view[1] == L':') {
            const auto& root = snapshot->catalog->normalizedGameDir;
            if (!pathStartsWithDir(view, root)) return {};
            relative.remove_prefix(root.size());
        }
        std::wstring wide(view);
        auto route = sceneRoute ? sceneRoute(snapshot, wide, operation)
                                : resolve(*snapshot, resolveContext.mode, wide, operation);
        // A rejected non-resource path belongs to the host. A broken declared
        // override must never fall through to stock or a stale loose file.
        if (route.action == Action::Error && !route.file) return {};
        if (route.action == Action::Error) {
            report(route.file->id.c_str());
            report(("epoch=" + std::to_string(snapshot->epoch)).c_str());
        }
        if (mediaPathOut && mediaOpened && isBgmRequest(relative))
            *mediaPathOut = std::move(wide);
        return route;
    } catch (...) { report("Overlay lookup failed"); return {Action::Error}; }
}
inline DWORD WINAPI hookedGetFileAttributesA(LPCSTR path) {
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock)
        return GetFileAttributesA(path);
    LocalizedRead read;
    lastProbeAttributes = INVALID_FILE_ATTRIBUTES;
    auto snapshot = current();
    const auto route = hostRoute(snapshot, path, Operation::Probe);
    if (route.action == Action::Stock) return GetFileAttributesA(path);
    if (route.action == Action::Override)
        return lastProbeAttributes != INVALID_FILE_ATTRIBUTES
            ? lastProbeAttributes : GetFileAttributesW(route.file->physical.c_str());
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_FILE_ATTRIBUTES;
}
template<class Path, class Original> inline HANDLE openResource(Path path, DWORD access, DWORD share,
    LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE pattern, Original original) {
    constexpr DWORD writes = GENERIC_WRITE | GENERIC_ALL | DELETE | WRITE_DAC | WRITE_OWNER |
        FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA | FILE_WRITE_ATTRIBUTES | FILE_DELETE_CHILD |
        MAXIMUM_ALLOWED;
    if (disposition == OPEN_EXISTING && !(access & writes) && !(flags & FILE_FLAG_DELETE_ON_CLOSE) &&
        !clearlyOutsideNamespace(path) && !inOverlay && !resolveContext.forceStock) {
        LocalizedRead read;
        const DWORD saved = GetLastError();
        auto snapshot = current();
        std::wstring media;
        const auto route = hostRoute(snapshot, path, Operation::Open, &media);
        SetLastError(saved);
        if (route.action == Action::Override || route.action == Action::Stock) {
            HANDLE result = route.file ?
                CreateFileW(route.file->physical.c_str(), access, share, security, disposition, flags, pattern)
                : original(path, access, share, security, disposition, flags, pattern);
            const DWORD error = GetLastError();
            if (result != INVALID_HANDLE_VALUE) opened(snapshot, media, route.file);
            else if (route.file) report(route.file->id.c_str());
            SetLastError(error);
            return result;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return original(path, access, share, security, disposition, flags, pattern);
}
inline HANDLE WINAPI hookedCreateFileA(LPCSTR path, DWORD access, DWORD share,
        LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE pattern) {
    return openResource(path, access, share, security, disposition, flags, pattern, CreateFileA);
}
inline HANDLE WINAPI hookedCreateFileW(LPCWSTR path, DWORD access, DWORD share,
        LPSECURITY_ATTRIBUTES security, DWORD disposition, DWORD flags, HANDLE pattern) {
    return openResource(path, access, share, security, disposition, flags, pattern, CreateFileW);
}

inline BYTE* packOpenResume = image + 0x11F416;
inline BYTE* packFindResume = image + 0x11F5E6;
__declspec(naked) inline void* __fastcall stockOpen(void*, void*, const char*) {
    __asm {
        push ebp
        mov ebp, esp
        sub esp, 10h
        jmp [packOpenResume]
    }
}
__declspec(naked) inline int __fastcall stockFind(void*, void*, const char*) {
    __asm {
        push ebp
        mov ebp, esp
        and esp, -8
        jmp [packFindResume]
    }
}
inline void* __fastcall packOpenHook(void* manager, void*, const char* path) {
    if (manager != image + 0x3D5EA4) return stockOpen(manager, nullptr, path);
    LocalizedRead read;
    const auto snapshot = current();
    std::wstring media;
    if (hostRoute(snapshot, path, Operation::Open, &media).action != Action::Stock) return nullptr;
    auto* result = stockOpen(manager, nullptr, path);
    if (result) opened(snapshot, media, nullptr);
    return result;
}
inline int __fastcall packFindTexHook(void* manager, void*, const char* path) {
    if (manager != image + 0x3D5EA4) return stockFind(manager, nullptr, path);
    LocalizedRead read;
    const auto action = hostRoute(current(), path, Operation::PackCheck).action;
    if (action != Action::Stock) return action == Action::Override ? 1 : 0;
    return stockFind(manager, nullptr, path);
}
inline const Hook overlayHooks[] = {
    jump(0x11F410, 6, packOpenHook), jump(0x11F5E0, 6, packFindTexHook),
    pointer(0x16B124, hookedGetFileAttributesA), pointer(0x16B07C, hookedCreateFileA),
    pointer(0x16B1EC, hookedCreateFileW)
};
} // namespace i18n
