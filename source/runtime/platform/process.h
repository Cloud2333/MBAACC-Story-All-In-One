#pragma once
// Host process image globals, path helpers, bounded hook logging and native memory utilities.
#include "../core/host_sites.h"
#include "log.h"
#include <cstring>
#include <cwchar>

inline namespace mbaacc {
BYTE* gameImage = nullptr;
int g_storyEdition = 0;
wchar_t gameDirectory[MAX_PATH]{};
wchar_t modDirectory[MAX_PATH]{};

template <size_t N>
bool appendPath(wchar_t (&out)[N], const wchar_t* directory, const wchar_t* suffix) noexcept {
    if (!directory || !suffix) {
        return false;
    }
    const size_t dirLen = std::wcslen(directory);
    const size_t sufLen = std::wcslen(suffix);
    if (dirLen >= N || sufLen >= N - dirLen) {
        return false;
    }
    if (out != directory) {
        std::wmemmove(out, directory, dirLen);
    }
    std::wmemmove(out + dirLen, suffix, sufLen + 1);
    return true;
}

void logLine(const char* line) noexcept {
    if (!line || !*line || !modDirectory[0]) {
        return;
    }
    wchar_t path[MAX_PATH];
    if (!appendPath(path, modDirectory, L"hook.log")) {
        return;
    }
    const size_t len = std::strlen(line);
    const DWORD bytes =
        len > mbaa::log::kHookLogMaxBytes ? mbaa::log::kHookLogMaxBytes : static_cast<DWORD>(len);
    mbaa::log::appendBounded(path, line, bytes, mbaa::log::kHookLogMaxBytes);
}

void* mbaaNew(size_t size) {
    return reinterpret_cast<void*(__cdecl*)(size_t)>(gameImage + 0x12CD13)(size);
}

void mbaaStringAssign(void* dst, const char* text) {
    if (!dst) {
        return;
    }
    const char* s = text ? text : "";
    reinterpret_cast<void(__thiscall*)(void*, const char*, size_t)>(gameImage + 0x003F50)(
        dst, s, std::strlen(s));
}

template <class T = DWORD> inline T& gameRef(DWORD rva) noexcept {
    return mbaa::ref<T>(gameImage, rva);
}

inline DWORD& battleWord(DWORD rva) noexcept {
    return mbaa::ref<DWORD>(gameImage, rva);
}
} // namespace mbaacc
