#pragma once
// TAG v1/v2 append the same fixed little-endian record to the unchanged native replay.
#include "tag_state.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <type_traits>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <filesystem>
#endif

namespace tag {

inline constexpr char kTagReplayDirRel[] = ".\\MBAACC_CN\\Replays\\Tag";
inline constexpr char kTagReplayDirRelSlash[] = ".\\MBAACC_CN\\Replays\\Tag\\";
inline constexpr uint16_t kTagReplayVersion = 1u;
inline constexpr uint16_t kTagReplayVersion2 = 2u;
inline constexpr uint16_t kTagReplayFlagSuddenDeath = 1u;

struct TagReplaySlotMeta {
    uint8_t charId;
    uint8_t moon;
    uint8_t color;
    uint8_t isCpu;
};
static_assert(sizeof(TagReplaySlotMeta) == 4);

struct TagReplayFooter {
    uint8_t magic[4];
    uint16_t version;
    uint16_t flags;
    uint8_t matchup;
    uint8_t humanSide;
    uint8_t timerSpeed;
    uint8_t winCount;
    uint8_t cpuDifficulty;
    uint8_t damageLevel;
    uint8_t p1BindKind;
    uint8_t p2BindKind;
    TagReplaySlotMeta slots[4]; // P1 main, P2 main, P1 partner, P2 partner
    uint32_t stageId;
    uint32_t nativePayloadEnd;
    uint32_t reserved[4];
    uint32_t crc32;
    uint8_t tailMagic[4];
};
static_assert(sizeof(TagReplayFooter) == 64);
static_assert(std::is_trivial_v<TagReplayFooter> && std::is_standard_layout_v<TagReplayFooter>);
static_assert(offsetof(TagReplayFooter, slots) == 16 && offsetof(TagReplayFooter, stageId) == 32);
static_assert(offsetof(TagReplayFooter, crc32) == 56 && offsetof(TagReplayFooter, tailMagic) == 60);

inline uint32_t crc32Bytes(const void* data, size_t len) noexcept {
    const auto* bytes = static_cast<const uint8_t*>(data);
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
    }
    return ~crc;
}

inline bool validateTagReplayFooter(const TagReplayFooter& f, uint64_t fileSize) noexcept {
    if (fileSize < sizeof(f) + 0x60u || f.nativePayloadEnd != fileSize - sizeof(f) ||
        std::memcmp(f.magic, "MBTG", 4) != 0 || std::memcmp(f.tailMagic, "TGR1", 4) != 0 ||
        (f.version != kTagReplayVersion && f.version != kTagReplayVersion2) ||
        (f.flags & ~kTagReplayFlagSuddenDeath) != 0 ||
        f.crc32 != crc32Bytes(&f, offsetof(TagReplayFooter, crc32))) return false;

    for (uint32_t value : f.reserved)
        if (value != 0) return false;

    if (f.matchup > 2 || f.humanSide > 1 || f.timerSpeed > 4 || f.winCount < 1 || f.winCount > 3 ||
        f.cpuDifficulty > 4 || f.damageLevel > 4 || f.p1BindKind > 7 || f.p2BindKind > 7) return false;

    if (f.version == kTagReplayVersion2 &&
        (f.stageId >= 99u || !validCommittedSoloSlots(f.slots))) return false;
    for (const auto& slot : f.slots) {
        if (slot.isCpu > 1) return false;
        if (f.version == kTagReplayVersion && (!isRandomEligibleChar(slot.charId) ||
            slot.moon >= kMoonCount || slot.color >= kColorCount)) return false;
    }
    if (f.slots[0].isCpu != f.slots[2].isCpu || f.slots[1].isCpu != f.slots[3].isCpu) return false;
    switch (static_cast<Matchup>(f.matchup)) {
        case Matchup::P1VsCpu:
            return !f.slots[f.humanSide].isCpu && f.slots[f.humanSide ^ 1u].isCpu;
        case Matchup::P1VsP2:   return !f.slots[0].isCpu && !f.slots[1].isCpu;
        case Matchup::CpuVsCpu: return f.slots[0].isCpu && f.slots[1].isCpu;
        default: return false;
    }
}

// Derive the version from the final slot values both for pending metadata and
// after the stock writer has closed. Never normalize a record while reading it.
inline void finalizeTagReplayFooter(TagReplayFooter& f) noexcept {
    f.version = kTagReplayVersion;
    for (auto& slot : f.slots) {
        const bool fixed = isGiantBossChar(slot.charId);
        if (fixed || slot.moon == kEclipseRawMoon) f.version = kTagReplayVersion2;
        if (fixed && slot.color < kColorCount) slot.color = 0;
    }
    f.crc32 = crc32Bytes(&f, offsetof(TagReplayFooter, crc32));
}

inline TagReplayFooter makeTagReplayFooter(const TagSession& session, uint32_t stageId,
                                           uint32_t nativePayloadEnd = 0) noexcept {
    // Preserve invalid input as invalid instead of wrapping a 32-bit field into range.
    // v1/v2 have one custom slot (7); both keyboard and pad record virtual F.
    const auto byteField = [](uint32_t value) { return static_cast<uint8_t>((std::min)(value, 255u)); };
    const auto bindField = [&](TagBindKind kind) {
        return byteField(static_cast<uint32_t>(kind == TagBindKind::CustomPad ? TagBindKind::CustomKey : kind));
    };
    const auto& cfg = session.config;
    TagReplayFooter f{};
    std::memcpy(f.magic, "MBTG", 4);
    std::memcpy(f.tailMagic, "TGR1", 4);
    f.flags = cfg.suddenDeath ? kTagReplayFlagSuddenDeath : 0;
    f.matchup = byteField(static_cast<uint32_t>(cfg.matchup));
    f.humanSide = byteField(session.humanSide);
    f.timerSpeed = byteField(cfg.timerSpeed);
    f.winCount = byteField(cfg.winCount);
    f.cpuDifficulty = byteField(cfg.cpuDifficulty);
    f.damageLevel = byteField(cfg.damageLevel);
    f.p1BindKind = bindField(cfg.p1Bind.kind);
    f.p2BindKind = bindField(cfg.p2Bind.kind);
    for (uint32_t i = 0; i < 4; ++i) {
        const uint32_t side = i & 1u;
        const auto& pick = session.picks[side][i / 2];
        f.slots[i] = {byteField(pick.charId), byteField(pick.moon), byteField(pick.color),
                      static_cast<uint8_t>(session.sideIsCpu(side))};
    }
    f.stageId = stageId;
    f.nativePayloadEnd = nativePayloadEnd;
    finalizeTagReplayFooter(f);
    return f;
}

// Playback only. Both versions store binding kinds, never machine-specific key codes.
inline TagConfig tagConfigFromFooter(const TagReplayFooter& f) noexcept {
    TagConfig cfg{};
    cfg.matchup = static_cast<Matchup>(f.matchup);
    cfg.suddenDeath = (f.flags & kTagReplayFlagSuddenDeath) != 0;
    cfg.timerSpeed = f.timerSpeed;
    cfg.winCount = f.winCount;
    cfg.cpuDifficulty = f.cpuDifficulty;
    cfg.damageLevel = f.damageLevel;
    cfg.p1Bind.kind = static_cast<TagBindKind>(f.p1BindKind);
    cfg.p2Bind.kind = static_cast<TagBindKind>(f.p2BindKind);
    return cfg;
}

inline std::string normalizeReplayPathKey(const char* path) noexcept {
    if (!path) return {};
    try {
        while (path[0] == '.' && (path[1] == '\\' || path[1] == '/')) path += 2;
        std::string key(path);
        for (char& c : key) {
            if (c == '/') c = '\\';
            else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
        }
        return key;
    } catch (...) {
        return {};
    }
}

inline std::string buildTagReplayMatchupLine(const TagReplayFooter& f) {
    std::string line;
    const auto fighter = [&line](const TagReplaySlotMeta& slot) {
        line += shortHudLabel(slot.charId);
        line += '[';
        line += moonShortLetter(slot.moon);
        line += ']';
    };
    for (unsigned side = 0; side < 2; ++side) {
        if (side) line += " vs ";
        fighter(f.slots[side]);
        line += '+';
        fighter(f.slots[side + 2]);
    }
    if (f.flags & kTagReplayFlagSuddenDeath) line += " [SD]";
    return line;
}

#ifdef _WIN32
namespace replay_detail {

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

    bool hasNativeHeader() const noexcept {
        uint8_t header[20]{};
        // The NUL-terminated signature is followed by padding, then a little-endian DWORD.
        return readAt(0, header, sizeof(header)) &&
               std::memcmp(header, "MBAAReplayFile", sizeof("MBAAReplayFile")) == 0 &&
               std::memcmp(header + 16, "\x04\x00\x00\xC0", 4) == 0;
    }
};

} // namespace replay_detail

inline bool ensureTagReplayDirectory(const wchar_t* gameRoot = nullptr) noexcept {
    try {
        const auto dir = std::filesystem::path(gameRoot ? gameRoot : L".") / L"MBAACC_CN\\Replays\\Tag";
        return std::filesystem::create_directories(dir) || std::filesystem::is_directory(dir);
    } catch (...) {
        return false;
    }
}

inline bool appendTagReplayFooter(const char* ansiPath, TagReplayFooter footer) noexcept {
    if (!ansiPath || !*ansiPath ||
        (footer.version != kTagReplayVersion && footer.version != kTagReplayVersion2)) return false;
    const replay_detail::ReplayFile file(ansiPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ);
    LARGE_INTEGER size{};
    if (file.handle == INVALID_HANDLE_VALUE || GetFileType(file.handle) != FILE_TYPE_DISK ||
        !GetFileSizeEx(file.handle, &size) ||
        size.QuadPart < 0x60 || size.QuadPart >= 64 * 1024 * 1024 || !file.hasNativeHeader()) return false;

    // Refuse to double-append onto a replay that already carries a TAG or TEAM footer.
    uint8_t tail[80]{};
    const DWORD tailLen = size.QuadPart >= 80 ? 80u : 64u;
    if (file.readAt(size.QuadPart - tailLen, tail, tailLen)) {
        const uint8_t* tagTail = tail + (tailLen - 64u);
        if (std::memcmp(tagTail, "MBTG", 4) == 0 && std::memcmp(tagTail + 60, "TGR1", 4) == 0) return false;
        if (tailLen == 80u && std::memcmp(tail, "MBTM", 4) == 0 && std::memcmp(tail + 76, "TMR1", 4) == 0)
            return false;
    }

    footer.nativePayloadEnd = static_cast<uint32_t>(size.QuadPart);
    finalizeTagReplayFooter(footer);
    const auto expected = size.QuadPart + static_cast<LONGLONG>(sizeof(footer));
    if (!validateTagReplayFooter(footer, static_cast<uint64_t>(expected)) ||
        !SetFilePointerEx(file.handle, size, nullptr, FILE_BEGIN)) return false;

    DWORD written = 0;
    LARGE_INTEGER finalSize{};
    if (WriteFile(file.handle, &footer, sizeof(footer), &written, nullptr) && written == sizeof(footer) &&
        FlushFileBuffers(file.handle) && GetFileSizeEx(file.handle, &finalSize) &&
        finalSize.QuadPart == expected) return true;

    // Roll back even when a short write reports success or flushing the new tail failed.
    if (!SetFilePointerEx(file.handle, size, nullptr, FILE_BEGIN) || !SetEndOfFile(file.handle)) {
        FILE_END_OF_FILE_INFO eof{size};
        SetFileInformationByHandle(file.handle, FileEndOfFileInfo, &eof, sizeof(eof));
    }
    FlushFileBuffers(file.handle);
    return false;
}

inline bool readTagReplayFooter(const char* ansiPath, TagReplayFooter& out) noexcept {
    if (!ansiPath || !*ansiPath) return false;
    const replay_detail::ReplayFile file(ansiPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE);
    LARGE_INTEGER size{};
    constexpr LONGLONG footerSize = sizeof(TagReplayFooter);
    if (file.handle == INVALID_HANDLE_VALUE || !GetFileSizeEx(file.handle, &size) ||
        size.QuadPart < 0x60 + footerSize || !file.hasNativeHeader()) return false;

    TagReplayFooter candidate{};
    if (!file.readAt(size.QuadPart - footerSize, &candidate, sizeof(candidate)) ||
        !validateTagReplayFooter(candidate, static_cast<uint64_t>(size.QuadPart))) return false;
    out = candidate;
    return true;
}
#endif

} // namespace tag
