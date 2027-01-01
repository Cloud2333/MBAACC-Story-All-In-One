#pragma once
// Unified runtime log retention (7-day age expiration + bounded file size), safe
// temp-file trimming, per-log non-blocking VEH commit gating, and zero-heap Win32
// bounded append for crash/VEH handlers.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../core/file_io.h"
#include <cstdint>
#include <cstring>
#include <cwchar>

namespace mbaa::log {

// --- Retention Policy Constants ---

inline constexpr uint64_t kMaxAgeDays = 7u;
inline constexpr uint64_t kMaxAgeFileTime = kMaxAgeDays * 24ull * 60ull * 60ull * 10000000ull;
inline constexpr DWORD kHookLogMaxBytes = 256u * 1024u;
inline constexpr DWORD kCrashLogMaxBytes = 512u * 1024u;
inline constexpr DWORD kTelemetryLogMaxBytes = 512u * 1024u;

inline bool isExpired(const FILETIME& lastWrite, const FILETIME& nowUtc,
                      uint64_t maxAgeFileTime = kMaxAgeFileTime) noexcept {
    if (maxAgeFileTime == 0u) {
        return false;
    }
    const uint64_t written = (static_cast<uint64_t>(lastWrite.dwHighDateTime) << 32) |
                             static_cast<uint64_t>(lastWrite.dwLowDateTime);
    const uint64_t now = (static_cast<uint64_t>(nowUtc.dwHighDateTime) << 32) |
                         static_cast<uint64_t>(nowUtc.dwLowDateTime);
    return now > written && (now - written) >= maxAgeFileTime;
}

// --- Internal Helpers ---

namespace detail {

inline constexpr DWORD kSkipAttrs = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT;
inline constexpr DWORD kOpenFlags = FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OPEN_REPARSE_POINT;

// Dedicated commit gates for hook.log, crash.log, rollback_telemetry.log, and other paths.
// Normal writers hold SRWLOCK + gate across the full read->trim->replace cycle so VEH/SEH
// crash writes never interleave mid-replace, while VEH tries the atomic gate once without
// blocking and hook.log commits never block crash.log.
struct CommitSlot {
    SRWLOCK lock = SRWLOCK_INIT;
    volatile LONG gate = 0;
};

inline CommitSlot g_slots[4]{};

inline const wchar_t* leafName(const wchar_t* path) noexcept {
    if (!path) {
        return L"";
    }
    const wchar_t* leaf = path;
    for (const wchar_t* p = path; *p; ++p) {
        if (*p == L'\\' || *p == L'/') {
            leaf = p + 1;
        }
    }
    return leaf;
}

inline size_t slotIndexForPath(const wchar_t* path) noexcept {
    const wchar_t* leaf = leafName(path);
    if (_wcsicmp(leaf, L"hook.log") == 0) {
        return 0u;
    }
    if (_wcsicmp(leaf, L"crash.log") == 0) {
        return 1u;
    }
    if (_wcsicmp(leaf, L"rollback_telemetry.log") == 0) {
        return 2u;
    }
    return 3u;
}

struct NormalCommitGuard {
    CommitSlot* slot = nullptr;
    bool locked = false;

    explicit NormalCommitGuard(const wchar_t* path) noexcept
        : slot(&g_slots[slotIndexForPath(path)]) {
        AcquireSRWLockExclusive(&slot->lock);
        for (unsigned attempt = 0; attempt < 64u; ++attempt) {
            if (InterlockedCompareExchange(&slot->gate, 1, 0) == 0) {
                locked = true;
                return;
            }
            SwitchToThread();
        }
        ReleaseSRWLockExclusive(&slot->lock);
        slot = nullptr;
    }

    ~NormalCommitGuard() noexcept {
        if (locked && slot) {
            InterlockedExchange(&slot->gate, 0);
            ReleaseSRWLockExclusive(&slot->lock);
        }
    }

    NormalCommitGuard(const NormalCommitGuard&) = delete;
    NormalCommitGuard& operator=(const NormalCommitGuard&) = delete;
};

struct TryCommitGuard {
    CommitSlot* slot = nullptr;
    bool locked = false;

    explicit TryCommitGuard(const wchar_t* path) noexcept
        : slot(&g_slots[slotIndexForPath(path)]) {
        locked = InterlockedCompareExchange(&slot->gate, 1, 0) == 0;
    }

    ~TryCommitGuard() noexcept {
        if (locked && slot) {
            InterlockedExchange(&slot->gate, 0);
        }
    }

    TryCommitGuard(const TryCommitGuard&) = delete;
    TryCommitGuard& operator=(const TryCommitGuard&) = delete;
};

template <size_t N>
inline bool joinDir(wchar_t (&out)[N], const wchar_t* dir, const wchar_t* leaf) noexcept {
    if (!dir || !*dir || !leaf || !*leaf) {
        return false;
    }
    const size_t dirLen = std::wcslen(dir);
    const size_t leafLen = std::wcslen(leaf);
    const bool needSlash = dir[dirLen - 1] != L'\\' && dir[dirLen - 1] != L'/';
    const size_t extra = needSlash ? 1u : 0u;
    if (dirLen >= N || extra >= N - dirLen || leafLen >= N - dirLen - extra) {
        return false;
    }
    if (out != dir) {
        std::wmemmove(out, dir, dirLen);
    }
    if (needSlash) {
        out[dirLen] = L'\\';
    }
    std::wmemmove(out + dirLen + extra, leaf, leafLen + 1);
    return true;
}

template <size_t N>
inline bool buildTempPath(wchar_t (&out)[N], const wchar_t* path) noexcept {
    if (!path || !*path) {
        return false;
    }
    constexpr wchar_t kSuffix[] = L".tmp";
    constexpr size_t kSuffixLen = (sizeof(kSuffix) / sizeof(kSuffix[0])) - 1u;
    const size_t len = std::wcslen(path);
    if (len >= N || kSuffixLen >= N - len) {
        return false;
    }
    if (out != path) {
        std::wmemmove(out, path, len);
    }
    std::wmemcpy(out + len, kSuffix, kSuffixLen + 1u);
    return true;
}

inline bool isRegularFileHandle(HANDLE file,
                                BY_HANDLE_FILE_INFORMATION* outInfo = nullptr) noexcept {
    BY_HANDLE_FILE_INFORMATION bhfi{};
    if (!mbaa::queryDiskFileInfo(file, &bhfi)) {
        return false;
    }
    if ((bhfi.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0u ||
        bhfi.nFileSizeHigh >= 0x80000000u) {
        return false;
    }
    if (outInfo) {
        *outInfo = bhfi;
    }
    return true;
}

inline uint64_t infoFileSize(const BY_HANDLE_FILE_INFORMATION& bhfi) noexcept {
    return mbaa::fileInfoSize(bhfi);
}

// Stream the newest <= keepCap bytes starting after the first newline boundary from src
// into dst, followed by optional extraData. Distinguishes an intentional no-newline reset
// (returns true with 0 old bytes copied) from any I/O error (returns false).
inline bool trimStreamToFile(HANDLE src, uint64_t fileSize, DWORD keepCap, HANDLE dst,
                             const void* extraData, DWORD extraBytes) noexcept {
    if (extraBytes > 0u && !extraData) {
        return false;
    }
    if (keepCap > 0u && fileSize > 0u) {
        const uint64_t tailLen = fileSize < keepCap ? fileSize : keepCap;
        const uint64_t tailStart = fileSize - tailLen;
        LARGE_INTEGER startPos{};
        startPos.QuadPart = static_cast<LONGLONG>(tailStart);
        if (!SetFilePointerEx(src, startPos, nullptr, FILE_BEGIN)) {
            return false;
        }
        char buf[4096];
        uint64_t pos = tailStart;
        bool foundNewline = false;
        while (pos < fileSize) {
            const uint64_t remaining = fileSize - pos;
            const DWORD toRead = remaining < sizeof(buf) ? static_cast<DWORD>(remaining)
                                                         : static_cast<DWORD>(sizeof(buf));
            DWORD got = 0u;
            if (!ReadFile(src, buf, toRead, &got, nullptr) || got == 0u) {
                return false;
            }
            if (!foundNewline) {
                const auto* nl = static_cast<const char*>(std::memchr(buf, '\n', got));
                if (nl) {
                    const DWORD afterNl = static_cast<DWORD>(nl - buf) + 1u;
                    const DWORD firstChunk = got - afterNl;
                    if (firstChunk > 0u && !mbaa::writeExact(dst, buf + afterNl, firstChunk)) {
                        return false;
                    }
                    foundNewline = true;
                }
            } else if (!mbaa::writeExact(dst, buf, got)) {
                return false;
            }
            pos += got;
        }
    }
    return extraBytes == 0u || mbaa::writeExact(dst, extraData, extraBytes);
}

// Trim or replace an open regular log via a sibling .tmp file and MoveFileExW.
// On any I/O failure the .tmp file is removed and the original log stays untouched.
inline bool replaceViaTempFile(mbaa::FileHandle& src, const wchar_t* path, uint64_t fileSize,
                               DWORD keepCap, const void* extraData, DWORD extraBytes) noexcept {
    wchar_t tmpPath[MAX_PATH]{};
    if (!buildTempPath(tmpPath, path)) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA tmpInfo{};
    if (GetFileAttributesExW(tmpPath, GetFileExInfoStandard, &tmpInfo)) {
        if ((tmpInfo.dwFileAttributes & kSkipAttrs) != 0u) {
            return false;
        }
        DeleteFileW(tmpPath);
    }
    bool writtenOk = false;
    {
        mbaa::FileHandle tmp{CreateFileW(tmpPath, GENERIC_WRITE | FILE_READ_ATTRIBUTES,
                                         FILE_SHARE_READ, nullptr, CREATE_NEW, kOpenFlags,
                                         nullptr)};
        if (!tmp.valid()) {
            return false;
        }
        writtenOk = isRegularFileHandle(tmp.value) &&
                    trimStreamToFile(src.value, fileSize, keepCap, tmp.value, extraData, extraBytes);
    }
    if (!writtenOk) {
        DeleteFileW(tmpPath);
        return false;
    }
    src.close();

    WIN32_FILE_ATTRIBUTE_DATA curInfo{};
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &curInfo) ||
        (curInfo.dwFileAttributes & kSkipAttrs) != 0u ||
        !MoveFileExW(tmpPath, path, MOVEFILE_REPLACE_EXISTING)) {
        DeleteFileW(tmpPath);
        return false;
    }
    return true;
}

} // namespace detail

// --- Retention & Bounded Append API ---

inline bool maintainFile(const wchar_t* path, DWORD maxBytes,
                         uint64_t maxAgeFileTime = kMaxAgeFileTime) noexcept {
    if (!path || !*path) {
        return false;
    }
    WIN32_FILE_ATTRIBUTE_DATA info{};
    if (!GetFileAttributesExW(path, GetFileExInfoStandard, &info) ||
        (info.dwFileAttributes & detail::kSkipAttrs) != 0u) {
        return false;
    }
    FILETIME nowUtc{};
    GetSystemTimeAsFileTime(&nowUtc);
    const bool expired = isExpired(info.ftLastWriteTime, nowUtc, maxAgeFileTime);
    const bool oversized =
        maxBytes > 0u && (info.nFileSizeHigh != 0u || info.nFileSizeLow >= maxBytes);
    if (!expired && !oversized) {
        return false;
    }
    detail::NormalCommitGuard guard(path);
    if (!guard.locked) {
        return false;
    }
    mbaa::FileHandle file{CreateFileW(path, GENERIC_READ | GENERIC_WRITE | DELETE, FILE_SHARE_READ,
                                      nullptr, OPEN_EXISTING, detail::kOpenFlags, nullptr)};
    BY_HANDLE_FILE_INFORMATION bhfi{};
    if (!detail::isRegularFileHandle(file.value, &bhfi)) {
        return false;
    }
    GetSystemTimeAsFileTime(&nowUtc);
    if (isExpired(bhfi.ftLastWriteTime, nowUtc, maxAgeFileTime)) {
        FILE_DISPOSITION_INFO disp{};
        disp.DeleteFile = TRUE;
        return SetFileInformationByHandle(file.value, FileDispositionInfo, &disp, sizeof(disp)) !=
               FALSE;
    }
    const uint64_t fileSize = detail::infoFileSize(bhfi);
    if (maxBytes == 0u || fileSize < maxBytes) {
        return false;
    }
    return detail::replaceViaTempFile(file, path, fileSize, maxBytes / 2u, nullptr, 0u);
}

inline void maintainAll(const wchar_t* modDir) noexcept {
    if (!modDir || !*modDir) {
        return;
    }
    struct ManagedLog {
        const wchar_t* name;
        DWORD maxBytes;
    };
    static constexpr ManagedLog kManagedLogs[] = {
        {L"hook.log", kHookLogMaxBytes},
        {L"crash.log", kCrashLogMaxBytes},
        {L"rollback_telemetry.log", kTelemetryLogMaxBytes},
    };
    wchar_t path[MAX_PATH]{};
    for (const auto& entry : kManagedLogs) {
        if (detail::joinDir(path, modDir, entry.name)) {
            maintainFile(path, entry.maxBytes);
        }
    }

    FILETIME nowUtc{};
    GetSystemTimeAsFileTime(&nowUtc);
    for (const wchar_t* pattern : {L"*.log.old", L"*.log.bak", L"*.log.tmp"}) {
        if (!detail::joinDir(path, modDir, pattern)) {
            continue;
        }
        WIN32_FIND_DATAW fd{};
        HANDLE find = FindFirstFileW(path, &fd);
        if (find == INVALID_HANDLE_VALUE) {
            continue;
        }
        do {
            if ((fd.dwFileAttributes & detail::kSkipAttrs) != 0u) {
                continue;
            }
            if (isExpired(fd.ftLastWriteTime, nowUtc, kMaxAgeFileTime)) {
                wchar_t filePath[MAX_PATH]{};
                if (detail::joinDir(filePath, modDir, fd.cFileName)) {
                    DeleteFileW(filePath);
                }
            }
        } while (FindNextFileW(find, &fd));
        FindClose(find);
    }
}

// Normal-path bounded append: enforces 7-day expiry, strict final size <= maxBytes,
// exclusive write ownership, and safe temp-file trim/reset on expiry or overflow.
inline bool appendBounded(const wchar_t* path, const void* data, DWORD bytes, DWORD maxBytes,
                          uint64_t maxAgeFileTime = kMaxAgeFileTime) noexcept {
    if (!path || !*path || (bytes > 0u && !data)) {
        return false;
    }
    detail::NormalCommitGuard guard(path);
    if (!guard.locked) {
        return false;
    }
    const DWORD toWrite = (maxBytes > 0u && bytes > maxBytes) ? maxBytes : bytes;
    SetLastError(ERROR_SUCCESS);
    mbaa::FileHandle file{CreateFileW(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, nullptr,
                                      OPEN_ALWAYS, detail::kOpenFlags, nullptr)};
    const DWORD openErr = GetLastError();
    BY_HANDLE_FILE_INFORMATION bhfi{};
    if (!detail::isRegularFileHandle(file.value, &bhfi)) {
        return false;
    }
    const uint64_t fileSize = detail::infoFileSize(bhfi);
    bool expired = false;
    if (openErr == ERROR_ALREADY_EXISTS && maxAgeFileTime > 0u) {
        FILETIME nowUtc{};
        GetSystemTimeAsFileTime(&nowUtc);
        expired = isExpired(bhfi.ftLastWriteTime, nowUtc, maxAgeFileTime);
    }
    if (!expired && (maxBytes == 0u || (fileSize <= maxBytes && toWrite <= maxBytes - fileSize))) {
        LARGE_INTEGER zero{};
        return SetFilePointerEx(file.value, zero, nullptr, FILE_END) != FALSE &&
               (toWrite == 0u || mbaa::writeExact(file.value, data, toWrite));
    }
    DWORD keepCap = 0u;
    if (!expired) {
        const DWORD budget = maxBytes - toWrite;
        const DWORD halfCap = maxBytes / 2u;
        keepCap = budget < halfCap ? budget : halfCap;
    }
    return detail::replaceViaTempFile(file, path, fileSize, keepCap, data, toWrite);
}

// Pure Win32, zero heap, zero locks, minimal stack (safe inside VEH/SEH crash handlers).
inline bool appendBoundedNoHeap(const wchar_t* path, const void* data, DWORD bytes, DWORD maxBytes,
                                uint64_t maxAgeFileTime = kMaxAgeFileTime) noexcept {
    if (!path || !*path || (bytes > 0u && !data)) {
        return false;
    }
    detail::TryCommitGuard guard(path);
    if (!guard.locked) {
        return false;
    }
    SetLastError(ERROR_SUCCESS);
    mbaa::FileHandle file{CreateFileW(path, GENERIC_WRITE | FILE_READ_ATTRIBUTES, FILE_SHARE_READ,
                                      nullptr, OPEN_ALWAYS, detail::kOpenFlags, nullptr)};
    const DWORD openErr = GetLastError();
    BY_HANDLE_FILE_INFORMATION bhfi{};
    if (!detail::isRegularFileHandle(file.value, &bhfi)) {
        return false;
    }
    const uint64_t fileSize = detail::infoFileSize(bhfi);
    const DWORD toWrite = (maxBytes > 0u && bytes > maxBytes) ? maxBytes : bytes;
    bool resetLog = maxBytes > 0u && (fileSize > maxBytes || toWrite > maxBytes - fileSize);
    if (!resetLog && openErr == ERROR_ALREADY_EXISTS && maxAgeFileTime > 0u) {
        FILETIME nowUtc{};
        GetSystemTimeAsFileTime(&nowUtc);
        resetLog = isExpired(bhfi.ftLastWriteTime, nowUtc, maxAgeFileTime);
    }
    LARGE_INTEGER zero{};
    const bool positioned =
        resetLog ? (SetFilePointerEx(file.value, zero, nullptr, FILE_BEGIN) != FALSE &&
                    SetEndOfFile(file.value) != FALSE)
                 : (SetFilePointerEx(file.value, zero, nullptr, FILE_END) != FALSE);
    return positioned && (toWrite == 0u || mbaa::writeExact(file.value, data, toWrite));
}

} // namespace mbaa::log
