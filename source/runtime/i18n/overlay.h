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

// A dynamic alias is still an immutable manifest record, never a filesystem search.
inline Route checkedFile(const Catalog& catalog, const FileRecord* file, Operation operation) {
    if (!file) return {Action::Absent};
    if (!regularFile(catalog.gameDirectory, file->relative)) return {Action::Error, file};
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
inline std::wstring hostPath(LPCWSTR path) { return path; }
inline std::wstring hostPath(LPCSTR path) {
    wchar_t wide[MAX_PATH];
    return MultiByteToWideChar(932,MB_ERR_INVALID_CHARS,path,-1,wide,MAX_PATH) ? wide : L"";
}
template<class Path> inline void opened(const Snapshot& snapshot, Path path, const FileRecord* file) noexcept {
    if (mediaOpened && path && !resolveContext.forceStock && !inOverlay) {
        const DWORD error = GetLastError();
        try { mediaOpened(snapshot, hostPath(path), file); }
        catch (...) { report("Could not bind media loop"); }
        SetLastError(error);
    }
}
template<class Char> inline bool clearlyOutsideNamespace(const Char* path) noexcept {
    // Empty, UNC/device (\\.\, \\?\), or root-relative (\foo, /foo) paths can
    // never normalize to a game-relative resource key.
    return !path || !path[0] || path[0] == Char('\\') || path[0] == Char('/');
}
inline bool pathStartsWithDir(std::wstring_view path, std::wstring_view normDir) noexcept {
    if (path.size() < normDir.size()) return false;
    for (size_t i = 0; i < normDir.size(); ++i) {
        wchar_t a = path[i] == L'\\' ? L'/' : path[i];
        wchar_t b = normDir[i];
        if (a == b) continue;
        if (a < 128 && b < 128) {
            if (a >= L'A' && a <= L'Z') a = static_cast<wchar_t>(a + 32);
            if (b >= L'A' && b <= L'Z') b = static_cast<wchar_t>(b + 32);
            if (a != b) return false;
        } else if (CompareStringOrdinal(&a, 1, &b, 1, TRUE) != CSTR_EQUAL) {
            return false;
        }
    }
    return true;
}
template<class Path> inline Route hostRoute(const Snapshot& snapshot, Path path, Operation operation) noexcept {
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock || !snapshot->catalog) return {};
    OverlayGuard guard;
    try {
        const auto wide = hostPath(path);
        if (wide.empty()) return {};
        // Short-circuit absolute paths outside the game directory (e.g. C:\Windows\..., Steam\...)
        // before incurring normalization or scene routing.
        if (wide.size() >= 2 && wide[1] == L':' &&
            !pathStartsWithDir(wide, snapshot->catalog->normalizedGameDir))
            return {};
        auto route = sceneRoute ? sceneRoute(snapshot, wide, operation)
                                : resolve(*snapshot, resolveContext.mode, wide, operation);
        // A rejected non-resource path belongs to the host. A broken declared
        // override must never fall through to stock or a stale loose file.
        if (route.action == Action::Error && !route.file) return {};
        if (route.action == Action::Error) {
            report(route.file->id.c_str());
            report(("epoch=" + std::to_string(snapshot->epoch)).c_str());
        }
        return route;
    } catch (...) { report("Overlay lookup failed"); return {Action::Error}; }
}
inline DWORD WINAPI hookedGetFileAttributesA(LPCSTR path) {
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock)
        return GetFileAttributesA(path);
    LocalizedRead read;
    auto snapshot = current();
    const auto route = hostRoute(snapshot, path, Operation::Probe);
    if (route.action == Action::Stock) return GetFileAttributesA(path);
    if (route.action == Action::Override) return GetFileAttributesW(route.file->physical.c_str());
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
        const auto route = hostRoute(snapshot, path, Operation::Open);
        SetLastError(saved);
        if (route.action == Action::Override || route.action == Action::Stock) {
            HANDLE result = route.file ?
                CreateFileW(route.file->physical.c_str(), access, share, security, disposition, flags, pattern)
                : original(path, access, share, security, disposition, flags, pattern);
            const DWORD error = GetLastError();
            if (result != INVALID_HANDLE_VALUE) opened(snapshot, path, route.file);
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
    if (hostRoute(snapshot, path, Operation::Open).action != Action::Stock) return nullptr;
    auto* result = stockOpen(manager, nullptr, path);
    if (result) opened(snapshot, path, nullptr);
    return result;
}
inline int __fastcall packFindTexHook(void* manager, void*, const char* path) {
    LocalizedRead read;
    if (manager == image + 0x3D5EA4) {
        const auto action = hostRoute(current(), path, Operation::PackCheck).action;
        if (action != Action::Stock) return action == Action::Override ? 1 : 0;
    }
    return stockFind(manager, nullptr, path);
}
inline const Hook overlayHooks[] = {
    jump(0x11F410, 6, packOpenHook), jump(0x11F5E0, 6, packFindTexHook),
    pointer(0x16B124, hookedGetFileAttributesA), pointer(0x16B07C, hookedCreateFileA),
    pointer(0x16B1EC, hookedCreateFileW)
};
} // namespace i18n
