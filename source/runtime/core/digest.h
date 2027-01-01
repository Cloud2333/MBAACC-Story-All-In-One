#pragma once
// CNG SHA-256 streaming digest, hex formatting, file hashing, and fail-fast require helper.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <bcrypt.h>
#include "file_io.h"
#include <cstring>
#include <stdexcept>
#include <string>
#pragma comment(lib, "bcrypt.lib")

namespace mbaa {
inline void require(bool ok, const char* what) {
    if (!ok) {
        throw std::runtime_error(what);
    }
}
inline std::string hexDigest(const BYTE (&bytes)[32]) {
    constexpr char digits[] = "0123456789abcdef";
    std::string result(64, '\0');
    char* dst = result.data();
    for (BYTE b : bytes) {
        *dst++ = digits[b >> 4];
        *dst++ = digits[b & 15];
    }
    return result;
}
class Digest {
    BCRYPT_ALG_HANDLE ownedAlg{};
    BCRYPT_HASH_HANDLE hash{};

public:
    explicit Digest(BCRYPT_ALG_HANDLE sharedAlg = nullptr) {
        BCRYPT_ALG_HANDLE alg = sharedAlg;
        if (!alg) {
            require(BCryptOpenAlgorithmProvider(&ownedAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >=
                        0,
                    "SHA provider");
            alg = ownedAlg;
        }
        const auto status = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0);
        if (status < 0) {
            if (ownedAlg) {
                BCryptCloseAlgorithmProvider(ownedAlg, 0);
            }
            throw std::runtime_error("SHA-256 init");
        }
    }
    Digest(const Digest&) = delete;
    Digest& operator=(const Digest&) = delete;
    ~Digest() {
        // Canonical CNG order: destroy child hash handle before closing parent algorithm provider.
        if (hash) {
            BCryptDestroyHash(hash);
        }
        if (ownedAlg) {
            BCryptCloseAlgorithmProvider(ownedAlg, 0);
        }
    }
    void add(const char* data, ULONG length) {
        if (!length) {
            return;
        }
        require(data != nullptr &&
                    BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(data)), length,
                                   0) >= 0,
                "SHA-256 update");
    }
    void stream(HANDLE file, char* block, DWORD capacity) {
        require(block != nullptr && capacity > 0, "Read failed");
        for (;;) {
            DWORD count = 0;
            require(ReadFile(file, block, capacity, &count, nullptr) != FALSE, "Read failed");
            if (!count) {
                return;
            }
            add(block, count);
        }
    }
    void finish(BYTE (&bytes)[32]) {
        require(BCryptFinishHash(hash, bytes, sizeof(bytes), 0) >= 0, "SHA-256 finish");
    }
    std::string finish() {
        BYTE bytes[32];
        finish(bytes);
        return hexDigest(bytes);
    }
};
inline std::string sha256(const std::string& data) {
    Digest digest;
    const char* ptr = data.data();
    size_t remaining = data.size();
    while (remaining > 0) {
        ULONG chunk = 0;
        if constexpr (sizeof(size_t) > sizeof(ULONG)) {
            chunk = remaining > MAXDWORD ? MAXDWORD : static_cast<ULONG>(remaining);
        } else {
            chunk = static_cast<ULONG>(remaining);
        }
        digest.add(ptr, chunk);
        ptr += chunk;
        remaining -= chunk;
    }
    return digest.finish();
}

inline bool sha256File(const wchar_t* path, BYTE (&out)[32]) noexcept {
    std::memset(out, 0, sizeof(out));
    if (!path || !*path) {
        return false;
    }
    FileHandle file{CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
                                FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
    if (!queryDiskFileInfo(file.value)) {
        return false;
    }
    try {
        Digest hash;
        char block[16384];
        hash.stream(file.value, block, sizeof(block));
        hash.finish(out);
    } catch (...) {
        std::memset(out, 0, sizeof(out));
        return false;
    }
    return true;
}
} // namespace mbaa
