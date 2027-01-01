#pragma once
// Virtual filesystem overlay: manifest-backed route resolution, SRW publication
// read-lock, and Win32/native pack file interception hooks.
#include "catalog.h"

namespace i18n {
// --- Manifest route resolution ---
enum class Operation { Probe, Open, PackCheck };
inline thread_local bool inOverlay = false;

struct OverlayGuard {
    const bool previous = inOverlay;

    OverlayGuard() noexcept {
        inOverlay = true;
    }

    ~OverlayGuard() {
        inOverlay = previous;
    }

    OverlayGuard(const OverlayGuard&) = delete;
    OverlayGuard& operator=(const OverlayGuard&) = delete;
};

inline thread_local DWORD lastProbeAttributes = INVALID_FILE_ATTRIBUTES;

// A dynamic alias is still an immutable manifest record, never a filesystem search.
inline Route checkedFile(const Catalog&, const FileRecord* file, Operation operation) {
    if (!file) {
        return {Action::Absent};
    }
    const DWORD attr = GetFileAttributesW(file->physical.c_str());
    if (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY)) {
        return {Action::Error, file};
    }
    if (operation == Operation::Probe) {
        lastProbeAttributes = attr;
    } else if (operation == Operation::PackCheck) {
        FileHandle check{CreateFileW(file->physical.c_str(), GENERIC_READ,
                                     FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                     nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        uint64_t bytes = 0;
        if (!diskFileSize(check.value, bytes) || bytes != file->bytes) {
            return {Action::Error, file};
        }
    }
    return {Action::Override, file};
}

// A declared stock/absent route is terminal. Only a miss permits dynamic aliases
// or inheritance from base, whose overrides must authorize the consuming mode.
inline const Route* matchNormalizedIndexed(const Catalog& catalog, int modeIdx,
                                           int langIdx, std::string_view path,
                                           bool inheritBase = false) noexcept {
    if (inheritBase && modeIdx == Catalog::kBaseMode) {
        return nullptr;
    }
    if (!inheritBase && modeIdx < 0) {
        return nullptr;
    }
    const int scopeIdx = inheritBase ? Catalog::kBaseMode : modeIdx;
    for (const int layer : {langIdx, Catalog::kCommonLayer}) {
        const auto* match = catalog.findIndexed(scopeIdx, layer, path);
        if (!match) {
            continue;
        }
        if (inheritBase && match->action == Action::Override &&
            (static_cast<unsigned>(modeIdx) >= std::size(modes) ||
             !(match->file->allowedModeMask & (1u << static_cast<unsigned>(modeIdx))))) {
            continue;
        }
        return match;
    }
    return nullptr;
}

inline const Route* matchNormalized(const Catalog& catalog, std::string_view mode, const char* lang,
                                    std::string_view path, bool inheritBase = false) {
    const int modeIdx = indexOf(modes, mode);
    const int langIdx = lang ? Catalog::layerIndex(lang) : -1;
    return matchNormalizedIndexed(catalog, modeIdx, langIdx, path, inheritBase);
}

inline Route resolveMatch(const Catalog& catalog, const Route* match, Operation operation) {
    if (!match) {
        return {};
    }
    return match->action == Action::Override ? checkedFile(catalog, match->file, operation)
                                             : *match;
}

inline Route resolveNormalized(const LocaleSnapshot& snapshot, std::string_view mode,
                               std::string_view path, Operation operation) {
    const auto& catalog = *snapshot.catalog;
    if (path.empty()) {
        return {Action::Error};
    }
    if (stockArchive(path) || path.compare(0, 7, "system/") == 0 ||
        path.compare(0, 6, "saves/") == 0 || path.compare(0, 10, "mbaacc_cn/") == 0) {
        return {};
    }
    const int modeIdx = indexOf(modes, mode);
    if (modeIdx < 0 || static_cast<unsigned>(snapshot.lang) >= std::size(locales)) {
        return {Action::Error};
    }
    const int langIdx = static_cast<int>(snapshot.lang);
    const auto* match = matchNormalizedIndexed(catalog, modeIdx, langIdx, path);
    if (!match) {
        match = matchNormalizedIndexed(catalog, modeIdx, langIdx, path, true);
    }
    return resolveMatch(catalog, match, operation);
}

inline Route resolve(const LocaleSnapshot& snapshot, std::string_view mode,
                     std::wstring_view virtualPath, Operation operation) {
    if (resolveContext.forceStock || !snapshot.catalog) {
        return {};
    }
    const auto& catalog = *snapshot.catalog;
    char normBuf[MAX_PATH];
    const auto path = normalizeInto(virtualPath, normBuf, catalog.normalizedGameDir, true);
    return resolveNormalized(snapshot, mode, path, operation);
}

inline Route resolve(const LocaleSnapshot& snapshot, std::string_view mode, std::string_view path,
                     Operation operation) {
    if (resolveContext.forceStock || !snapshot.catalog) {
        return {};
    }
    char normBuf[MAX_PATH];
    const auto normalized =
        normalizeAsciiInto(path, normBuf, snapshot.catalog->normalizedGameDir, true);
    return resolveNormalized(snapshot, mode, normalized, operation);
}

// --- Publication lock & host path routing ---
inline SRWLOCK publicationLock = SRWLOCK_INIT;
inline thread_local bool preparingLocale = false;
inline thread_local unsigned readDepth = 0;

struct LocalizedRead {
    bool locked = false;

    LocalizedRead() noexcept {
        if (!readDepth++ && !preparingLocale) {
            AcquireSRWLockShared(&publicationLock);
            locked = true;
        }
    }

    ~LocalizedRead() {
        --readDepth;
        if (locked) {
            ReleaseSRWLockShared(&publicationLock);
        }
    }

    LocalizedRead(const LocalizedRead&) = delete;
    LocalizedRead& operator=(const LocalizedRead&) = delete;
};

using SceneRoute = Route (*)(const Snapshot&, std::string_view, Operation);
using MediaOpened = void (*)(std::string_view, const FileRecord*);
inline SceneRoute sceneRoute = nullptr;
inline MediaOpened mediaOpened = nullptr;

inline std::wstring_view hostPathView(LPCWSTR path, wchar_t (&)[MAX_PATH],
                                      bool* decodedAsSjis = nullptr) noexcept {
    if (decodedAsSjis) {
        *decodedAsSjis = false;
    }
    return path ? std::wstring_view(path) : std::wstring_view{};
}

inline std::wstring_view hostPathView(LPCSTR path, wchar_t (&wide)[MAX_PATH],
                                      bool* decodedAsSjis = nullptr) noexcept {
    if (decodedAsSjis) {
        *decodedAsSjis = false;
    }
    if (!path) {
        return {};
    }
    // Fast path for pure ASCII paths (nearly all resource keys) without Win32 calls.
    for (size_t i = 0; i < MAX_PATH; ++i) {
        const unsigned char c = static_cast<unsigned char>(path[i]);
        if (!c) {
            wide[i] = 0;
            return i ? std::wstring_view(wide, i) : std::wstring_view{};
        }
        if (c >= 0x80) {
            int n = MultiByteToWideChar(932, MB_ERR_INVALID_CHARS, path, -1, wide, MAX_PATH);
            if (n > 0) {
                if (decodedAsSjis) {
                    *decodedAsSjis = true;
                }
            } else if (GetACP() != 932) {
                n = MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, path, -1, wide, MAX_PATH);
            }
            return n > 1 ? std::wstring_view(wide, static_cast<size_t>(n - 1))
                         : std::wstring_view{};
        }
        wide[i] = static_cast<wchar_t>(c);
    }
    return {};
}

inline void opened(std::string_view path, const FileRecord* file) noexcept {
    if (mediaOpened && !path.empty() && !resolveContext.forceStock && !inOverlay) {
        const DWORD error = GetLastError();
        try {
            mediaOpened(path, file);
        } catch (...) {
            report("Could not bind media loop");
        }
        SetLastError(error);
    }
}

template <class Char> inline bool clearlyOutsideNamespace(const Char* path) noexcept {
    // Empty, UNC/device (\\.\, \\?\), or root-relative (\foo, /foo) paths can
    // never normalize to a game-relative resource key.
    return !path || !path[0] || path[0] == Char('\\') || path[0] == Char('/');
}

// The successful-open callback borrows the normalized key owned by this request.

template <class Path>
inline Route hostRoute(const Snapshot& snapshot, Path path, Operation operation,
                       std::string* mediaPathOut = nullptr) noexcept {
    if (mediaPathOut) {
        mediaPathOut->clear();
    }
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock || !snapshot ||
        !snapshot->catalog) {
        return {};
    }
    OverlayGuard guard;
    try {
        wchar_t wideBuf[MAX_PATH];
        bool decodedAsSjis = false;
        auto view = hostPathView(path, wideBuf, &decodedAsSjis);
        if (view.empty()) {
            return {};
        }
        // Short-circuit absolute paths outside the game directory (e.g. C:\Windows\..., Steam\...)
        // before any heap allocation, normalization or scene routing.
        const auto& root = snapshot->catalog->normalizedGameDir;
        std::wstring_view relative = view;
        bool rootStripped = false;
        if (view.size() >= 2 && view[1] == L':') {
            if (!pathStartsWithDir(view, root)) {
                if constexpr (std::is_convertible_v<Path, LPCSTR>) {
                    // Non-ASCII CP_ACP game install directories can accidentally decode as valid
                    // Shift-JIS mojibake; retry CP_ACP before rejecting an absolute ANSI path.
                    if (!decodedAsSjis || GetACP() == 932) {
                        return {};
                    }
                    const int n =
                        MultiByteToWideChar(CP_ACP, MB_ERR_INVALID_CHARS, path, -1, wideBuf,
                                            MAX_PATH);
                    if (n <= 1) {
                        return {};
                    }
                    const std::wstring_view acpView(wideBuf, static_cast<size_t>(n - 1));
                    if (!pathStartsWithDir(acpView, root)) {
                        return {};
                    }
                    view = acpView;
                    relative = acpView;
                } else {
                    return {};
                }
            }
            relative.remove_prefix(root.size());
            rootStripped = true;
        }
        const bool rootHasDrive = root.size() >= 2 && root[1] == L':';
        char normBuf[MAX_PATH];
        const auto normalizedPath = (rootStripped || rootHasDrive)
                                        ? normalizeInto(relative, normBuf)
                                        : normalizeInto(view, normBuf, root, true);
        auto route = sceneRoute ? sceneRoute(snapshot, normalizedPath, operation)
                                : resolveNormalized(*snapshot, resolveContext.mode, normalizedPath,
                                                    operation);
        // A rejected non-resource path belongs to the host. A broken declared
        // override must never fall through to stock or a stale loose file.
        if (route.action == Action::Error && !route.file) {
            return {};
        }
        if (route.action == Action::Error) {
            report(route.file->id.c_str());
            char epochBuf[32];
            _snprintf_s(epochBuf, sizeof(epochBuf), _TRUNCATE, "epoch=%llu", snapshot->epoch);
            report(epochBuf);
        }
        if (mediaPathOut && mediaOpened && normalizedPath.size() >= 9 &&
            normalizedPath.compare(0, 9, "bgm/bgmme") == 0) {
            mediaPathOut->assign(normalizedPath.data(), normalizedPath.size());
        }
        return route;
    } catch (...) {
        report("Overlay lookup failed");
        return {Action::Error};
    }
}

// --- Win32 & native pack hooks ---
inline DWORD WINAPI hookedGetFileAttributesA(LPCSTR path) {
    if (clearlyOutsideNamespace(path) || inOverlay || resolveContext.forceStock) {
        return GetFileAttributesA(path);
    }
    LocalizedRead read;
    const DWORD saved = GetLastError();
    lastProbeAttributes = INVALID_FILE_ATTRIBUTES;
    auto snapshot = current();
    const auto route = hostRoute(snapshot, path, Operation::Probe);
    if (route.action == Action::Stock) {
        SetLastError(saved);
        return GetFileAttributesA(path);
    }
    if (route.action == Action::Override) {
        if (lastProbeAttributes != INVALID_FILE_ATTRIBUTES) {
            SetLastError(saved);
            return lastProbeAttributes;
        }
        return GetFileAttributesW(route.file->physical.c_str());
    }
    SetLastError(ERROR_FILE_NOT_FOUND);
    return INVALID_FILE_ATTRIBUTES;
}

template <class Path, class Original>
inline HANDLE openResource(Path path, DWORD access, DWORD share, LPSECURITY_ATTRIBUTES security,
                           DWORD disposition, DWORD flags, HANDLE pattern, Original original) {
    constexpr DWORD writes = GENERIC_WRITE | GENERIC_ALL | DELETE | WRITE_DAC | WRITE_OWNER |
                             FILE_WRITE_DATA | FILE_APPEND_DATA | FILE_WRITE_EA |
                             FILE_WRITE_ATTRIBUTES | FILE_DELETE_CHILD | MAXIMUM_ALLOWED;
    if (disposition == OPEN_EXISTING && !(access & writes) &&
        !(flags & FILE_FLAG_DELETE_ON_CLOSE) && !clearlyOutsideNamespace(path) && !inOverlay &&
        !resolveContext.forceStock) {
        LocalizedRead read;
        const DWORD saved = GetLastError();
        auto snapshot = current();
        std::string media;
        const auto route = hostRoute(snapshot, path, Operation::Open, &media);
        SetLastError(saved);
        if (route.action == Action::Override || route.action == Action::Stock) {
            HANDLE result =
                route.file ? CreateFileW(route.file->physical.c_str(), access, share, security,
                                         disposition, flags, pattern)
                           : original(path, access, share, security, disposition, flags, pattern);
            const DWORD error = GetLastError();
            if (result != INVALID_HANDLE_VALUE) {
                if (route.file && GetFileType(result) != FILE_TYPE_DISK) {
                    CloseHandle(result);
                    report(route.file->id.c_str());
                    SetLastError(ERROR_FILE_NOT_FOUND);
                    return INVALID_HANDLE_VALUE;
                }
                opened(media, route.file);
            } else if (route.file) {
                report(route.file->id.c_str());
            }
            SetLastError(error);
            return result;
        }
        SetLastError(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    return original(path, access, share, security, disposition, flags, pattern);
}

inline HANDLE WINAPI hookedCreateFileA(LPCSTR path, DWORD access, DWORD share,
                                       LPSECURITY_ATTRIBUTES security, DWORD disposition,
                                       DWORD flags, HANDLE pattern) {
    return openResource(path, access, share, security, disposition, flags, pattern, CreateFileA);
}

inline HANDLE WINAPI hookedCreateFileW(LPCWSTR path, DWORD access, DWORD share,
                                       LPSECURITY_ATTRIBUTES security, DWORD disposition,
                                       DWORD flags, HANDLE pattern) {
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
    if (manager != image + 0x3D5EA4) {
        return stockOpen(manager, nullptr, path);
    }
    LocalizedRead read;
    const auto snapshot = current();
    std::string media;
    if (hostRoute(snapshot, path, Operation::Open, &media).action != Action::Stock) {
        return nullptr;
    }
    auto* result = stockOpen(manager, nullptr, path);
    if (result) {
        opened(media, nullptr);
    }
    return result;
}

inline int __fastcall packFindTexHook(void* manager, void*, const char* path) {
    if (manager != image + 0x3D5EA4) {
        return stockFind(manager, nullptr, path);
    }
    LocalizedRead read;
    const auto action = hostRoute(current(), path, Operation::PackCheck).action;
    if (action != Action::Stock) {
        return action == Action::Override ? 1 : 0;
    }
    return stockFind(manager, nullptr, path);
}

inline const Hook overlayHooks[] = {
    jump(0x11F410, 6, packOpenHook), jump(0x11F5E0, 6, packFindTexHook),
    pointer(0x16B124, hookedGetFileAttributesA), pointer(0x16B07C, hookedCreateFileA),
    pointer(0x16B1EC, hookedCreateFileW)};
} // namespace i18n
