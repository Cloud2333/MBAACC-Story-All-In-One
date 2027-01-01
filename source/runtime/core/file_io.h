#pragma once
// RAII Win32 handle wrapper, exact I/O, and atomic replacement.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <cstdint>
#include <string>
#include <string_view>

namespace mbaa {
// --- Handle I/O ---

struct FileHandle {
    HANDLE value;

    explicit FileHandle(HANDLE h = INVALID_HANDLE_VALUE) noexcept : value(h) {}

    FileHandle(const FileHandle&) = delete;
    FileHandle& operator=(const FileHandle&) = delete;

    bool valid() const noexcept {
        return value != nullptr && value != INVALID_HANDLE_VALUE;
    }

    bool close() noexcept {
        if (!valid()) {
            value = INVALID_HANDLE_VALUE;
            return false;
        }
        const HANDLE h = value;
        value = INVALID_HANDLE_VALUE;
        return CloseHandle(h) != FALSE;
    }

    void reset(HANDLE h = INVALID_HANDLE_VALUE) noexcept {
        if (valid()) {
            CloseHandle(value);
        }
        value = h;
    }

    ~FileHandle() {
        reset();
    }
};

inline uint64_t fileInfoSize(const BY_HANDLE_FILE_INFORMATION& info) noexcept {
    return (static_cast<uint64_t>(info.nFileSizeHigh) << 32) |
           static_cast<uint64_t>(info.nFileSizeLow);
}

inline bool queryDiskFileInfo(HANDLE file,
                              BY_HANDLE_FILE_INFORMATION* outInfo = nullptr) noexcept {
    if (!file || file == INVALID_HANDLE_VALUE || GetFileType(file) != FILE_TYPE_DISK) {
        return false;
    }
    BY_HANDLE_FILE_INFORMATION info{};
    if (!GetFileInformationByHandle(file, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0u) {
        return false;
    }
    if (outInfo) {
        *outInfo = info;
    }
    return true;
}

inline bool readExact(HANDLE file, void* data, DWORD length) noexcept {
    if (length && !data) {
        return false;
    }
    auto* dst = static_cast<BYTE*>(data);
    DWORD remaining = length;
    while (remaining > 0) {
        DWORD read = 0;
        if (!ReadFile(file, dst, remaining, &read, nullptr) || read == 0) {
            return false;
        }
        dst += read;
        remaining -= read;
    }
    return true;
}

inline bool writeExact(HANDLE file, const void* data, size_t length) noexcept {
    if (length && !data) {
        return false;
    }
    const auto* src = static_cast<const BYTE*>(data);
    size_t remaining = length;
    while (remaining > 0) {
        DWORD chunk = 0;
        if constexpr (sizeof(size_t) > sizeof(DWORD)) {
            chunk = remaining > MAXDWORD ? MAXDWORD : static_cast<DWORD>(remaining);
        } else {
            chunk = static_cast<DWORD>(remaining);
        }
        DWORD written = 0;
        if (!WriteFile(file, src, chunk, &written, nullptr) || written == 0) {
            return false;
        }
        src += written;
        remaining -= written;
    }
    return true;
}

template <class Buffer>
inline bool readExact(const std::wstring& path, Buffer& out, DWORD limit, uint64_t expected = 0) {
    static_assert(sizeof(typename Buffer::value_type) == 1);
    if (path.empty()) {
        return false;
    }
    FileHandle file{CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                FILE_ATTRIBUTE_NORMAL, nullptr)};
    BY_HANDLE_FILE_INFORMATION info{};
    if (!queryDiskFileInfo(file.value, &info)) {
        return false;
    }
    const uint64_t length = fileInfoSize(info);
    if (!length || length > limit || (expected && length != expected)) {
        return false;
    }
    out.resize(info.nFileSizeLow);
    if (!readExact(file.value, out.data(), info.nFileSizeLow)) {
        out.clear();
        return false;
    }
    return true;
}

// --- Atomic File Replacement ---

// The caller owns sibling naming, serialization and collision retries.
// Only remove a temporary file that this invocation created.
enum class ReplaceResult { Written, Collision, Failed };

template <class BeforeMove>
inline ReplaceResult atomicReplace(const wchar_t* path, const wchar_t* temp, std::string_view bytes,
                                   BeforeMove beforeMove, bool requireClose = true) noexcept {
    if (!path || !*path || !temp || !*temp) {
        return ReplaceResult::Failed;
    }
    FileHandle file{CreateFileW(temp, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL,
                                nullptr)};
    if (!file.valid()) {
        return GetLastError() == ERROR_FILE_EXISTS ? ReplaceResult::Collision
                                                   : ReplaceResult::Failed;
    }
    const bool ok =
        writeExact(file.value, bytes.data(), bytes.size()) && FlushFileBuffers(file.value);
    const bool temporaryClosed = file.close();
    if (ok && (temporaryClosed || !requireClose)) {
        const DWORD flags = beforeMove() | MOVEFILE_WRITE_THROUGH;
        if (MoveFileExW(temp, path, flags)) {
            return ReplaceResult::Written;
        }
    }
    DeleteFileW(temp);
    return ReplaceResult::Failed;
}

inline ReplaceResult atomicReplace(const wchar_t* path, const wchar_t* temp, std::string_view bytes,
                                   bool requireClose = true) noexcept {
    return atomicReplace(
        path, temp, bytes,
        [] {
            return MOVEFILE_REPLACE_EXISTING;
        },
        requireClose);
}

// Boss progress and TEAM options use the same serial convention and retry policy.
// The mode owns its serial under its file mutex.
template <class BeforeMove>
inline bool replaceWithRetry(const std::wstring& path, uint32_t& serial, std::string_view bytes,
                             BeforeMove beforeMove) {
    if (path.empty()) {
        return false;
    }
    const auto prefix = path + L"." + std::to_wstring(GetCurrentProcessId()) + L".";
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const auto temp = prefix + std::to_wstring(serial++) + L".tmp";
        const auto result = atomicReplace(path.c_str(), temp.c_str(), bytes, beforeMove);
        if (result != ReplaceResult::Collision) {
            return result == ReplaceResult::Written;
        }
    }
    return false;
}
} // namespace mbaa
