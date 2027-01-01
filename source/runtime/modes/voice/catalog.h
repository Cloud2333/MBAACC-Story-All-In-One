#pragma once
// Built-in & custom system voice catalog, slot mapping, and _App.ini selection persistence.
#ifndef MBAACC_VOICE_TEST_BINDINGS
#include "../session.h"
#endif

// Built-in names are atlas tokens. A player name never goes through CP932.
namespace system_voice {
constexpr int firstSlot = 75, lastSlot = 154, slotCount = lastSlot - firstSlot + 1;
// Private clip IDs after the normal bank. Never index the host SE table with these.
constexpr int roundCount = 9, firstCombined = lastSlot + 1, clipCount = slotCount + roundCount;
// The integrator passes the generated SYSTEM_VOICEId. Adjacent values keep
// working if other new menu groups are placed before this group.
inline unsigned labelBase = 354;
constexpr int fight = 89;
// Custom file numbers 01..09 are complete round calls. 10..20 map to
// individual host cues in file-number order, skipping non-announcer effects.
constexpr int customCalls[] = {86, fight, 90, 91, 92, 94, 95, 96, 97, 98, 99};
constexpr int customCount = roundCount + static_cast<int>(std::size(customCalls));
static_assert(customCount == 20);

constexpr int customClip(int index) noexcept {
    return index < roundCount ? firstCombined + index : customCalls[index - roundCount];
}

constexpr wchar_t customPrefix[] = L"custom:";
constexpr const char* builtinIds[] = {
    "default",      "mb2002_warakia", "mbac_wlen",   "mbac_arc",    "mbac_ciel",
    "mbac_akiha",   "mbac_hisui",     "mbac_kohaku", "mbac_miyako", "mbac_sion",
    "mbac_satsuki", "mbac_aoko",      "mbac_neco"};
static_assert(std::size(builtinIds) == 13);

struct Candidate {
    int clip, priority;
    std::wstring filename;
};

struct Voice {
    std::wstring id;     // exact INI identifier, independent of the current sort order
    const char* builtin; // null for a player directory
    std::vector<Candidate> candidates{};

    std::wstring_view folder() const noexcept {
        constexpr size_t prefixLen = std::size(customPrefix) - 1;
        const std::wstring_view view(id);
        return !builtin && view.size() > prefixLen &&
                       view.compare(0, prefixLen, customPrefix, prefixLen) == 0
                   ? view.substr(prefixLen)
                   : std::wstring_view{};
    }
};

inline std::vector<Voice> voices;
inline std::wstring iniFile;
inline size_t selected = 0, entry = 0;

// _App.ini is normally an ANSI file. ProfileStringW still converts through
// ACP on such files. Escape UTF-8 only when a name cannot round-trip or
// contains the escape prefix itself. Existing UTF-16 INIs stay UTF-16.
inline std::wstring iniValue(const Voice& voice) {
    if (voice.builtin) {
        return voice.id;
    }
    const auto name = voice.folder();
    if (name.empty()) {
        return {};
    }
    char bytes[1024]{};
    if (name.front() != L'%') {
        i18n::FileHandle h{CreateFileW(iniFile.c_str(), GENERIC_READ,
                                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        WORD bom{};
        DWORD got{};
        if (h.value != INVALID_HANDLE_VALUE && GetFileType(h.value) == FILE_TYPE_DISK &&
            ReadFile(h.value, &bom, 2, &got, nullptr) && got == 2 && bom == 0xfeff) {
            return voice.id;
        }
        const int size = mbaa::text::encodeInto(name, bytes, sizeof(bytes), CP_ACP, 0);
        if (size && i18n::wideText(bytes, size, CP_ACP) == name) {
            return voice.id;
        }
    }
    const int count =
        mbaa::text::encodeInto(name, bytes, sizeof(bytes), CP_UTF8, WC_ERR_INVALID_CHARS);
    if (!count) {
        return {};
    }
    constexpr wchar_t hex[] = L"0123456789ABCDEF";
    std::wstring value;
    value.reserve((std::size(customPrefix) - 1) + static_cast<size_t>(count) * 3);
    value.append(customPrefix, std::size(customPrefix) - 1);
    for (int i = 0; i < count; ++i) {
        const BYTE c = static_cast<BYTE>(bytes[i]);
        value += L'%';
        value += hex[c >> 4];
        value += hex[c & 15];
    }
    return value;
}

inline size_t readSelection() {
    if (iniFile.empty()) {
        return 0;
    }
    wchar_t key[4096]{};
    const DWORD n = GetPrivateProfileStringW(L"System", L"SystemVoice", L"default", key,
                                             _countof(key), iniFile.c_str());
    if (!n || n >= _countof(key) - 1) {
        return 0;
    }
    std::wstring value(key, n);
    if (value.compare(0, 8, L"custom:%") == 0) {
        std::string bytes;
        for (size_t i = std::size(customPrefix) - 1; i < n; i += 3) {
            if (i + 2 >= n || key[i] != L'%') {
                return 0;
            }
            const auto digit = [](wchar_t c) {
                return c >= L'0' && c <= L'9'   ? c - L'0'
                       : c >= L'A' && c <= L'F' ? c - L'A' + 10
                                                : -1;
            };
            const int hi = digit(key[i + 1]), lo = digit(key[i + 2]);
            if (hi < 0 || lo < 0) {
                return 0;
            }
            bytes += static_cast<char>(hi * 16 + lo);
        }
        value =
            customPrefix + i18n::wideText(bytes.data(), static_cast<int>(bytes.size()), CP_UTF8);
    }
    size_t legacyIndex = voices.size();
    if (value == L"0") {
        legacyIndex = 0;
    } else if (!voices.empty() && !value.empty() && value[0] >= L'1' && value[0] <= L'9') {
        size_t parsed = 0;
        bool valid = true;
        for (wchar_t c : value) {
            if (c < L'0' || c > L'9' || parsed > (voices.size() - 1) / 10) {
                valid = false;
                break;
            }
            parsed = parsed * 10 + static_cast<size_t>(c - L'0');
        }
        if (valid && parsed < voices.size()) {
            legacyIndex = parsed;
        }
    }
    for (size_t i = 0; i < voices.size(); ++i) {
        if (voices[i].id == value || (voices[i].builtin && i == legacyIndex)) {
            return i;
        }
    }
    return 0; // a stale or unrecognized path is never used to open a file
}

inline bool saveSelection() {
    if (selected >= voices.size() || iniFile.empty()) {
        return false;
    }
    const auto value = iniValue(voices[selected]);
    return !value.empty() &&
           WritePrivateProfileStringW(L"System", L"SystemVoice", value.c_str(), iniFile.c_str()) &&
           readSelection() == selected;
}
} // namespace system_voice
