#pragma once
// Native MBAAReplayFile reader and crash-safe metadata footer appender for TAG/TEAM replays.
#include "file_io.h"
#include <climits>
#include <cstring>
#include <type_traits>

namespace replay_io {
struct File {
    HANDLE handle;

    File(const char* path, DWORD access, DWORD share) noexcept
        : handle(path ? CreateFileA(path, access, share, nullptr, OPEN_EXISTING,
                                    FILE_ATTRIBUTE_NORMAL, nullptr)
                      : INVALID_HANDLE_VALUE) {}

    File(const File&) = delete;
    File& operator=(const File&) = delete;

    ~File() {
        if (handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }

    bool readAt(LONGLONG offset, void* data, DWORD count) const noexcept {
        if (handle == INVALID_HANDLE_VALUE || offset < 0) {
            return false;
        }
        LARGE_INTEGER pos{};
        pos.QuadPart = offset;
        return SetFilePointerEx(handle, pos, nullptr, FILE_BEGIN) &&
               ::mbaa::readExact(handle, data, count);
    }

    bool hasNativeHeader() const noexcept {
        uint8_t header[20]{};
        // The NUL-terminated signature is followed by padding, then a little-endian DWORD.
        return readAt(0, header, sizeof(header)) &&
               std::memcmp(header, "MBAAReplayFile", sizeof("MBAAReplayFile")) == 0 &&
               std::memcmp(header + 16, "\x04\x00\x00\xC0", 4) == 0;
    }

    bool readNativeRoundCount(uint32_t& outRounds) const noexcept {
        outRounds = 0u;
        if (!readAt(0x5C, &outRounds, sizeof(outRounds)) || outRounds == 0u) {
            outRounds = 0u;
            return false;
        }
        return true;
    }

    bool appendBytes(LARGE_INTEGER size, const void* data, DWORD len) const noexcept {
        if (handle == INVALID_HANDLE_VALUE || !data || len == 0 || size.QuadPart < 0 ||
            size.QuadPart > LLONG_MAX - static_cast<LONGLONG>(len) ||
            !SetFilePointerEx(handle, size, nullptr, FILE_BEGIN)) {
            return false;
        }
        LARGE_INTEGER finalSize{};
        if (::mbaa::writeExact(handle, data, len) && FlushFileBuffers(handle) &&
            GetFileSizeEx(handle, &finalSize) &&
            finalSize.QuadPart == size.QuadPart + static_cast<LONGLONG>(len)) {
            return true;
        }
        // Recover the exact native payload even on a short write or failed flush.
        if (!SetFilePointerEx(handle, size, nullptr, FILE_BEGIN) || !SetEndOfFile(handle)) {
            FILE_END_OF_FILE_INFO eof{size};
            SetFileInformationByHandle(handle, FileEndOfFileInfo, &eof, sizeof(eof));
        }
        FlushFileBuffers(handle);
        return false;
    }

    template <class Footer> bool append(LARGE_INTEGER size, const Footer& footer) const noexcept {
        static_assert(std::is_trivially_copyable_v<Footer>);
        static_assert(sizeof(Footer) <= MAXDWORD);
        return appendBytes(size, &footer, static_cast<DWORD>(sizeof(footer)));
    }
};
} // namespace replay_io
