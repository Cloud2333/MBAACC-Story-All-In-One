#pragma once
// TEAM v1/v2 share a little-endian trailer. The native .rep payload stays byte-for-byte intact.
#include "team_state.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace team {

inline constexpr char kTeamReplayDirRelative[] = "./MBAACC_CN/Replays/Team";
inline constexpr uint32_t kTeamReplayVersion = 1u;
inline constexpr uint32_t kTeamReplayVersion2 = 2u;
inline constexpr uint32_t kTeamReplayFlagSuddenDeath = 1u << 0;
inline constexpr uint32_t kTeamReplayFlagTakeoverOnKo = 1u << 1;
inline constexpr uint32_t kTeamReplayFlagIndependentCircuits = 1u << 2;
inline constexpr uint32_t kTeamReplayFlagPs2Hp110 = 1u << 3;

struct TeamReplaySlot {
    uint8_t charId;
    uint8_t moon;
    uint8_t color;
    uint8_t cpu;
    int8_t humanPort; // -1 for CPU, otherwise a unique port in 0..3
    uint8_t pad[3];
};
static_assert(sizeof(TeamReplaySlot) == 8 && offsetof(TeamReplaySlot, humanPort) == 4);
static_assert(std::is_trivial_v<TeamReplaySlot> && std::is_standard_layout_v<TeamReplaySlot>);

struct TeamReplayFooter {
    char magic[4];
    uint32_t version;
    uint32_t flags;
    uint32_t nativePayloadEnd;
    uint32_t stageId;
    uint16_t hpMax;
    uint8_t matchup;
    uint8_t timerSpeed;
    uint8_t winCount;
    uint8_t difficulty;
    uint8_t damageLevel;
    uint8_t reserved0;
    TeamReplaySlot slots[4]; // A1, B1, A2, B2
    uint8_t reserved1[12];
    uint32_t crc32;
    char tailMagic[4];
};
static_assert(sizeof(TeamReplayFooter) == 80);
static_assert(std::is_trivial_v<TeamReplayFooter> && std::is_standard_layout_v<TeamReplayFooter>);
static_assert(offsetof(TeamReplayFooter, nativePayloadEnd) == 12 && offsetof(TeamReplayFooter, hpMax) == 20);
static_assert(offsetof(TeamReplayFooter, slots) == 28 && offsetof(TeamReplayFooter, reserved1) == 60);
static_assert(offsetof(TeamReplayFooter, crc32) == 72 && offsetof(TeamReplayFooter, tailMagic) == 76);

namespace team_replay_detail {

inline constexpr uint32_t requiredFlags = kTeamReplayFlagIndependentCircuits | kTeamReplayFlagPs2Hp110;
inline constexpr uint32_t optionalFlags = kTeamReplayFlagSuddenDeath | kTeamReplayFlagTakeoverOnKo;

constexpr bool validPayloadSize(uint64_t size) noexcept {
    return size >= 0x60u && size < 64u * 1024u * 1024u;
}

inline uint32_t checksum(const TeamReplayFooter& f) noexcept {
    const auto* bytes = reinterpret_cast<const uint8_t*>(&f);
    uint32_t crc = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < offsetof(TeamReplayFooter, crc32); ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

inline std::string pathBuffer(std::size_t count) noexcept {
#ifdef __cpp_exceptions
    try { return std::string(count, '\0'); }
    catch (...) { return {}; }
#else
    return std::string(count, '\0');
#endif
}

constexpr char pathKeyChar(char c) noexcept {
    if (c == '/') return '\\';
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

} // namespace team_replay_detail

inline void finalizeTeamReplayFooter(TeamReplayFooter& f) noexcept {
    std::memcpy(f.magic, "MBTM", 4);
    std::memcpy(f.tailMagic, "TMR1", 4);
    f.version = kTeamReplayVersion;
    f.flags |= team_replay_detail::requiredFlags;
    f.reserved0 = 0;
    for (auto& slot : f.slots) {
        const bool fixed = isGiantBossChar(slot.charId);
        if (fixed || slot.moon == kEclipseRawMoon) f.version = kTeamReplayVersion2;
        if (fixed && slot.color < kPaletteCount) slot.color = 0;
        std::memset(slot.pad, 0, sizeof(slot.pad));
    }
    std::memset(f.reserved1, 0, sizeof(f.reserved1));
    f.crc32 = team_replay_detail::checksum(f);
}

// A pending footer may use offset zero until the native writer closes the file.
inline bool validateTeamReplayFooter(const TeamReplayFooter& f) noexcept {
    if (std::memcmp(f.magic, "MBTM", 4) != 0 || std::memcmp(f.tailMagic, "TMR1", 4) != 0 ||
        (f.version != kTeamReplayVersion && f.version != kTeamReplayVersion2) ||
        (f.flags & ~team_replay_detail::optionalFlags) != team_replay_detail::requiredFlags ||
        f.crc32 != team_replay_detail::checksum(f)) return false;

    if ((f.nativePayloadEnd && !team_replay_detail::validPayloadSize(f.nativePayloadEnd)) ||
        (f.hpMax != kStockBaseHp && f.hpMax != kTeamMaxHp) || f.matchup >= kMatchupCount ||
        f.timerSpeed > kMaxTimerSpeed || f.winCount < kMinWinCount || f.winCount > kMaxWinCount ||
        f.difficulty > kMaxDifficulty || f.damageLevel > kMaxDamageLevel || f.reserved0) return false;
    for (uint8_t byte : f.reserved1)
        if (byte) return false;

    if (f.version == kTeamReplayVersion2 &&
        (f.stageId >= 99u || !tag::validCommittedSoloSlots(f.slots))) return false;
    bool used[4]{};
    for (const auto& slot : f.slots) {
        if (slot.cpu > 1) return false;
        if (f.version == kTeamReplayVersion && (!isRandomEligibleChar(slot.charId) ||
            slot.moon >= kMoonCount || slot.color >= kPaletteCount)) return false;
        for (uint8_t byte : slot.pad)
            if (byte) return false;
        if (slot.cpu) {
            if (slot.humanPort != -1) return false;
        } else {
            const int port = slot.humanPort;
            if (port < 0 || port > 3 || used[port]) return false;
            used[port] = true;
        }
    }
    return true;
}

inline bool validateTeamReplayFooter(const TeamReplayFooter& f, uint64_t fileSize) noexcept {
    return f.nativePayloadEnd != 0 && fileSize == uint64_t{f.nativePayloadEnd} + sizeof(f) &&
           validateTeamReplayFooter(f);
}

inline std::string normalizeTeamReplayPathKey(const char* path) noexcept {
    if (!path) return {};
    while (path[0] == '.' && (path[1] == '\\' || path[1] == '/')) path += 2;
    auto key = team_replay_detail::pathBuffer(std::strlen(path));
    for (char& c : key) c = team_replay_detail::pathKeyChar(*path++);
    return key;
}

inline std::string buildTeamReplayMatchupLine(const TeamReplayFooter& meta) {
    constexpr const char* labels[] = {"1P+CPU", "1P vs 2P", "CO-OP", "CvC", "3P", "4P"};
    std::string line = "TEAM 2v2 | ";
    const auto fighter = [&line, &meta](const char* name, unsigned index) {
        const auto& slot = meta.slots[index];
        const bool legacy = meta.version == kTeamReplayVersion;
        line += legacy ? name : teamCharShortName(slot.charId);
        line += legacy ? '(' : '[';
        line += moonShortLetter(slot.moon);
        line += legacy ? ')' : ']';
    };
    fighter("A1", 0);
    line += '+';
    fighter("A2", 2);
    line += " vs ";
    fighter("B1", 1);
    line += '+';
    fighter("B2", 3);
    line += " [";
    line += meta.matchup < kMatchupCount ? labels[meta.matchup] : "?";
    line += ']';
    if (meta.flags & kTeamReplayFlagSuddenDeath) line += " [SD]";
    return line;
}

#ifdef _WIN32
namespace team_replay_detail {

struct ReplayFile {
    HANDLE handle;
    ReplayFile(const char* path, DWORD access, DWORD share) noexcept
        : handle(CreateFileA(path, access, share, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)) {}
    ReplayFile(const ReplayFile&) = delete;
    ReplayFile& operator=(const ReplayFile&) = delete;
    ~ReplayFile() { if (handle != INVALID_HANDLE_VALUE) CloseHandle(handle); }

    bool readAt(LONGLONG offset, void* data, DWORD count) const noexcept {
        LARGE_INTEGER pos{};
        pos.QuadPart = offset;
        DWORD actual = 0;
        return SetFilePointerEx(handle, pos, nullptr, FILE_BEGIN) &&
               ReadFile(handle, data, count, &actual, nullptr) && actual == count;
    }

    static bool hasEmbeddedTrailer(const char (&tail)[sizeof(TeamReplayFooter)]) noexcept {
        return (std::memcmp(tail, "MBTM", 4) == 0 && std::memcmp(tail + 76, "TMR1", 4) == 0) ||
               (std::memcmp(tail + 16, "MBTG", 4) == 0 && std::memcmp(tail + 76, "TGR1", 4) == 0);
    }

    // Check the opened file's resolved Unicode path, including directory junctions and "..".
    bool isolatedPath() const noexcept {
        wchar_t stackBuf[MAX_PATH]{};
        std::wstring heapBuf;
        wchar_t* buf = stackBuf;
        DWORD len = GetFinalPathNameByHandleW(handle, stackBuf, MAX_PATH, 0);
        if (!len || len == MAXDWORD) return false;
        if (len >= MAX_PATH) {
            try { heapBuf.resize(len + 1); } catch (...) { return false; }
            len = GetFinalPathNameByHandleW(handle, heapBuf.data(), static_cast<DWORD>(heapBuf.size()), 0);
            if (!len || len >= heapBuf.size()) return false;
            buf = heapBuf.data();
        }
        for (DWORD i = 0; i < len; ++i) {
            if (buf[i] == L'/') buf[i] = L'\\';
            else if (buf[i] >= L'A' && buf[i] <= L'Z') buf[i] = static_cast<wchar_t>(buf[i] - L'A' + L'a');
        }
        const std::wstring_view path(buf, len);
        const auto lastSlash = path.rfind(L'\\');
        const auto dir = lastSlash == std::wstring_view::npos ? std::wstring_view{} : path.substr(0, lastSlash + 1);
        const auto endsWith = [&](std::wstring_view suffix) noexcept {
            return dir.size() >= suffix.size() && dir.substr(dir.size() - suffix.size()) == suffix;
        };
        return !endsWith(L"\\replayvs\\") && !endsWith(L"\\mbaacc_cn\\replays\\tag\\");
    }

    bool checkHeaderAndIsolation(LARGE_INTEGER& size, LONGLONG trailerSize) const noexcept {
        if (handle == INVALID_HANDLE_VALUE || GetFileType(handle) != FILE_TYPE_DISK ||
            !GetFileSizeEx(handle, &size) || size.QuadPart < trailerSize) return false;
        size.QuadPart -= trailerSize;
        if (!validPayloadSize(static_cast<uint64_t>(size.QuadPart)) || !isolatedPath()) return false;

        uint8_t header[20]{};
        return readAt(0, header, sizeof(header)) &&
               std::memcmp(header, "MBAAReplayFile", sizeof("MBAAReplayFile")) == 0 &&
               std::memcmp(header + 16, "\x04\x00\x00\xC0", 4) == 0;
    }

    bool nativeSize(LARGE_INTEGER& size, LONGLONG trailerSize) const noexcept {
        if (!checkHeaderAndIsolation(size, trailerSize)) return false;
        char tail[sizeof(TeamReplayFooter)]{};
        return readAt(size.QuadPart - static_cast<LONGLONG>(sizeof(tail)), tail, sizeof(tail)) &&
               !hasEmbeddedTrailer(tail);
    }
};

} // namespace team_replay_detail

inline bool appendTeamReplayFooterToFile(const char* path, const TeamReplayFooter& footer) noexcept {
    if (!path || !*path) return false;
    const team_replay_detail::ReplayFile file(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ);
    LARGE_INTEGER size{};
    if (!file.nativeSize(size, 0)) return false;

    TeamReplayFooter f = footer;
    f.nativePayloadEnd = static_cast<uint32_t>(size.QuadPart);
    finalizeTeamReplayFooter(f);
    const auto expected = size.QuadPart + static_cast<LONGLONG>(sizeof(f));
    if (!validateTeamReplayFooter(f, static_cast<uint64_t>(expected)) ||
        !SetFilePointerEx(file.handle, size, nullptr, FILE_BEGIN)) return false;

    DWORD written = 0;
    LARGE_INTEGER finalSize{};
    if (WriteFile(file.handle, &f, sizeof(f), &written, nullptr) && written == sizeof(f) &&
        FlushFileBuffers(file.handle) && GetFileSizeEx(file.handle, &finalSize) &&
        finalSize.QuadPart == expected) return true;

    // A short write, failed flush or size mismatch must leave the native replay intact.
    if (!SetFilePointerEx(file.handle, size, nullptr, FILE_BEGIN) || !SetEndOfFile(file.handle)) {
        FILE_END_OF_FILE_INFO eof{size};
        SetFileInformationByHandle(file.handle, FileEndOfFileInfo, &eof, sizeof(eof));
    }
    FlushFileBuffers(file.handle);
    return false;
}

inline bool readTeamReplayFooterFromFile(const char* path, TeamReplayFooter& out) noexcept {
    if (!path || !*path) return false;
    const team_replay_detail::ReplayFile file(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE);
    LARGE_INTEGER size{};
    if (!file.checkHeaderAndIsolation(size, sizeof(TeamReplayFooter))) return false;
    // Coalesce the trailing-payload check and the footer read into one I/O.
    struct TailPair {
        char prev[sizeof(TeamReplayFooter)];
        TeamReplayFooter candidate;
    } pair{};
    static_assert(sizeof(pair) == 2 * sizeof(TeamReplayFooter));
    if (!file.readAt(size.QuadPart - static_cast<LONGLONG>(sizeof(TeamReplayFooter)), &pair, sizeof(pair)) ||
        team_replay_detail::ReplayFile::hasEmbeddedTrailer(pair.prev) ||
        !validateTeamReplayFooter(pair.candidate, static_cast<uint64_t>(size.QuadPart) + sizeof(TeamReplayFooter)))
        return false;
    out = pair.candidate;
    return true;
}
#endif

} // namespace team
