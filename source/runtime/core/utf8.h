#pragma once
// Strict Win32 UTF-8/legacy code-page decoding and encoding helpers (no silent replacement).
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <climits>
#include <string>
#include <string_view>

namespace mbaa::text {
// Explicit byte lengths preserve embedded zeroes. A -1 count includes the
// terminator in the Win32 result and excludes it from the returned string.
inline std::wstring wideText(const char* s, int count, UINT cp) {
    if (!s || count == 0 || count < -1) {
        return {};
    }
    const int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, count, nullptr, 0);
    if (n <= 0) {
        return {};
    }
    std::wstring result(static_cast<size_t>(n), 0);
    if (MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, count, result.data(), n) != n) {
        return {};
    }
    if (count == -1) {
        result.pop_back();
    }
    return result;
}
inline std::wstring decode(std::string_view bytes, size_t limit, UINT cp = CP_UTF8) {
    if (bytes.empty() || bytes.size() > limit || bytes.size() > static_cast<size_t>(INT_MAX)) {
        return {};
    }
    // A valid UTF-8 or DBCS string has at most one UTF-16 unit per byte.
    std::wstring out(bytes.size(), 0);
    const int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()),
                                      out.data(), int(out.size()));
    if (n <= 0) {
        return {};
    }
    out.resize(static_cast<size_t>(n));
    return out;
}
template <size_t N>
inline int decodeInto(std::string_view bytes, wchar_t (&out)[N], UINT cp = CP_UTF8) noexcept {
    static_assert(N > 1, "A decoded text buffer needs space for data and its terminator");
    out[0] = 0;
    if (bytes.empty() || bytes.size() > static_cast<size_t>(INT_MAX)) {
        return 0;
    }
    const int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()),
                                      out, int(N - 1));
    if (n <= 0) {
        out[0] = 0;
        return 0;
    }
    out[n] = 0;
    return n;
}
inline int encodeInto(std::wstring_view text, char* out, int capacity, UINT cp,
                      DWORD flags) noexcept {
    if (text.empty() || text.size() > static_cast<size_t>(INT_MAX) || capacity < 0 ||
        (capacity > 0 && !out)) {
        return 0;
    }
    return WideCharToMultiByte(cp, flags, text.data(), int(text.size()), out, capacity, nullptr,
                               nullptr);
}
inline std::string exactLegacy(std::wstring_view text, UINT cp) {
    if (text.empty() || text.size() > static_cast<size_t>(INT_MAX)) {
        return {};
    }
    BOOL substituted = FALSE;
    const int n = WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, text.data(), int(text.size()),
                                      nullptr, 0, nullptr, &substituted);
    if (n <= 0 || substituted) {
        return {};
    }
    std::string bytes(static_cast<size_t>(n), '\0');
    substituted = FALSE;
    if (WideCharToMultiByte(cp, WC_NO_BEST_FIT_CHARS, text.data(), int(text.size()), bytes.data(),
                            n, nullptr, &substituted) != n ||
        substituted) {
        return {};
    }
    return bytes;
}
} // namespace mbaa::text
