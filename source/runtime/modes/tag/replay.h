#pragma once
// TAG v1/v2/v3 append a fixed little-endian footer (plus optional v3 per-round reserves) to the unchanged native replay.
#include "state.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <string_view>
#include <type_traits>

#ifdef _WIN32
#include "../../core/replay_file.h"
#include <filesystem>
#endif

namespace tag {

// ---------------------------------------------------------------------------
// Footer Layout & Validation
// ---------------------------------------------------------------------------

inline constexpr char kTagReplayDirRel[] = ".\\MBAACC_CN\\Replays\\Tag";
inline constexpr char kTagReplayDirRelSlash[] = ".\\MBAACC_CN\\Replays\\Tag\\";
inline constexpr uint16_t kTagReplayVersion = 1u;
inline constexpr uint16_t kTagReplayVersion2 = 2u;
inline constexpr uint16_t kTagReplayVersion3 = 3u;
inline constexpr uint32_t kTagReplayMaxReserveRounds = 32u;
inline constexpr uint16_t kTagReplayFlagSuddenDeath = 1u;

inline constexpr uint32_t expectedTagReserveRounds(uint32_t nativeRounds) noexcept {
    return nativeRounds < kTagReplayMaxReserveRounds ? nativeRounds : kTagReplayMaxReserveRounds;
}

struct TagReplayReserves {
    uint32_t count{};
    uint16_t values[kTagReplayMaxReserveRounds][2]{};
};

static_assert(sizeof(TagReplayReserves::values) == kTagReplayMaxReserveRounds * 4u);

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
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xEDB88320u : 0u);
        }
    }
    return ~crc;
}

inline uint32_t tagReplayReserveBytes(const TagReplayFooter& f) noexcept {
    return (f.version == kTagReplayVersion3 && f.reserved[0] >= 1u &&
            f.reserved[0] <= kTagReplayMaxReserveRounds)
               ? f.reserved[0] * 4u
               : 0u;
}

inline bool validateTagReplayFooter(const TagReplayFooter& f, uint64_t fileSize) noexcept {
    if (std::memcmp(f.magic, "MBTG", 4) != 0 || std::memcmp(f.tailMagic, "TGR1", 4) != 0 ||
        (f.version != kTagReplayVersion && f.version != kTagReplayVersion2 &&
         f.version != kTagReplayVersion3) ||
        (f.flags & ~kTagReplayFlagSuddenDeath) != 0 ||
        f.crc32 != crc32Bytes(&f, offsetof(TagReplayFooter, crc32))) {
        return false;
    }

    if (f.version == kTagReplayVersion3) {
        if (f.reserved[0] < 1u || f.reserved[0] > kTagReplayMaxReserveRounds ||
            f.reserved[2] != 0u || f.reserved[3] != 0u) {
            return false;
        }
        const uint64_t extra = uint64_t(f.reserved[0]) * 4u;
        if (fileSize < sizeof(f) + extra + 0x60u ||
            uint64_t(f.nativePayloadEnd) + extra + sizeof(f) != fileSize) {
            return false;
        }
    } else {
        if (fileSize < sizeof(f) + 0x60u || f.nativePayloadEnd != fileSize - sizeof(f)) {
            return false;
        }
        for (uint32_t value : f.reserved) {
            if (value != 0) {
                return false;
            }
        }
    }

    if (f.matchup > 2 || f.humanSide > 1 || f.timerSpeed > 4 || f.winCount < 1 || f.winCount > 3 ||
        f.cpuDifficulty > 4 || f.damageLevel > 4 || f.p1BindKind > 7 || f.p2BindKind > 7) {
        return false;
    }

    if ((f.version == kTagReplayVersion2 || f.version == kTagReplayVersion3) &&
        (f.stageId >= 99u || !validCommittedSoloSlots(f.slots))) {
        return false;
    }
    for (const auto& slot : f.slots) {
        if (slot.isCpu > 1) {
            return false;
        }
        if (f.version == kTagReplayVersion &&
            (!isRandomEligibleChar(slot.charId) || slot.moon >= kMoonCount ||
             slot.color >= kColorCount)) {
            return false;
        }
    }
    if (f.slots[0].isCpu != f.slots[2].isCpu || f.slots[1].isCpu != f.slots[3].isCpu) {
        return false;
    }
    switch (static_cast<Matchup>(f.matchup)) {
    case Matchup::P1VsCpu:
        return !f.slots[f.humanSide].isCpu && f.slots[f.humanSide ^ 1u].isCpu;
    case Matchup::P1VsP2:
        return !f.slots[0].isCpu && !f.slots[1].isCpu;
    case Matchup::CpuVsCpu:
        return f.slots[0].isCpu && f.slots[1].isCpu;
    default:
        return false;
    }
}

// Derive the version from the final slot values both for pending metadata and
// after the stock writer has closed. Never normalize a record while reading it.
inline void finalizeTagReplayFooter(TagReplayFooter& f, bool hasReserves = false) noexcept {
    f.version = hasReserves ? kTagReplayVersion3 : kTagReplayVersion;
    for (auto& slot : f.slots) {
        const bool fixed = isGiantBossChar(slot.charId);
        if (!hasReserves && (fixed || slot.moon == kEclipseRawMoon)) {
            f.version = kTagReplayVersion2;
        }
        if (fixed && slot.color < kColorCount) {
            slot.color = 0;
        }
    }
    f.crc32 = crc32Bytes(&f, offsetof(TagReplayFooter, crc32));
}

inline TagReplayFooter makeTagReplayFooter(const TagSession& session, uint32_t stageId,
                                           uint32_t nativePayloadEnd = 0) noexcept {
    // Preserve invalid input as invalid instead of wrapping a 32-bit field into range.
    // v1/v2 have one custom slot (7); both keyboard and pad record virtual F.
    const auto byteField = [](uint32_t value) {
        return static_cast<uint8_t>((std::min)(value, 255u));
    };
    const auto bindField = [&](TagBindKind kind) {
        return byteField(
            static_cast<uint32_t>(kind == TagBindKind::CustomPad ? TagBindKind::CustomKey : kind));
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

// ---------------------------------------------------------------------------
// Metadata Conversion & Display
// ---------------------------------------------------------------------------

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

inline bool normalizeReplayPathKeyInto(const char* path, std::string& out) noexcept {
    out.clear();
    if (!path) {
        return false;
    }
    while (path[0] == '.' && (path[1] == '\\' || path[1] == '/')) {
        path += 2;
    }
    if (!*path) {
        return false;
    }
    try {
        out.assign(path);
        for (char& c : out) {
            if (c == '/') {
                c = '\\';
            } else if (c >= 'A' && c <= 'Z') {
                c = static_cast<char>(c - 'A' + 'a');
            }
        }
        return true;
    } catch (...) {
        out.clear();
        return false;
    }
}

inline std::string normalizeReplayPathKey(const char* path) noexcept {
    std::string key;
    normalizeReplayPathKeyInto(path, key);
    return key;
}

inline size_t formatTagReplayMatchupLine(const TagReplayFooter& f, char* dst,
                                         size_t cap) noexcept {
    if (!dst || !cap) {
        return 0;
    }
    size_t pos = 0;
    const auto appendChar = [&](char c) noexcept {
        if (pos + 1 < cap) {
            dst[pos++] = c;
        }
    };
    const auto appendStr = [&](std::string_view sv) noexcept {
        const size_t avail = pos + 1 < cap ? (cap - 1 - pos) : 0;
        const size_t n = (std::min)(avail, sv.size());
        if (n) {
            std::memcpy(dst + pos, sv.data(), n);
            pos += n;
        }
    };
    const auto fighter = [&](const TagReplaySlotMeta& slot) noexcept {
        appendStr(shortHudLabel(slot.charId));
        appendChar('[');
        appendChar(moonShortLetter(slot.moon));
        appendChar(']');
    };
    for (unsigned side = 0; side < 2; ++side) {
        if (side) {
            appendStr(" vs ");
        }
        fighter(f.slots[side]);
        appendChar('+');
        fighter(f.slots[side + 2]);
    }
    if (f.flags & kTagReplayFlagSuddenDeath) {
        appendStr(" [SD]");
    }
    dst[pos] = '\0';
    return pos;
}

inline std::string buildTagReplayMatchupLine(const TagReplayFooter& f) {
    char buf[160];
    return std::string(buf, formatTagReplayMatchupLine(f, buf, sizeof(buf)));
}

#ifdef _WIN32

// ---------------------------------------------------------------------------
// Replay File I/O
// ---------------------------------------------------------------------------

namespace tag_replay_detail {
inline constexpr LONGLONG kMaxNativePayloadSize = 64LL * 1024 * 1024;

inline bool validateDiskReplayFile(const replay_io::File& file, LONGLONG minSize, LONGLONG maxSize,
                                   LARGE_INTEGER& outSize) noexcept {
    return file.handle != INVALID_HANDLE_VALUE && GetFileType(file.handle) == FILE_TYPE_DISK &&
           GetFileSizeEx(file.handle, &outSize) && outSize.QuadPart >= minSize &&
           outSize.QuadPart < maxSize && file.hasNativeHeader();
}

inline bool validReserveValues(const uint16_t (&values)[kTagReplayMaxReserveRounds][2],
                               uint32_t count) noexcept {
    if (count > kTagReplayMaxReserveRounds) {
        return false;
    }
    for (uint32_t r = 0; r < count; ++r) {
        if (values[r][0] > static_cast<uint16_t>(kTeamCircuitMax) ||
            values[r][1] > static_cast<uint16_t>(kTeamCircuitMax)) {
            return false;
        }
    }
    return true;
}

inline bool matchesNativeReserveCount(const replay_io::File& file, uint32_t count) noexcept {
    uint32_t nativeRounds = 0u;
    return file.readNativeRoundCount(nativeRounds) &&
           count == expectedTagReserveRounds(nativeRounds);
}
} // namespace tag_replay_detail

inline bool ensureTagReplayDirectory(const wchar_t* gameRoot = nullptr) noexcept {
    try {
        const auto dir =
            std::filesystem::path(gameRoot ? gameRoot : L".") / L"MBAACC_CN\\Replays\\Tag";
        std::error_code ec;
        std::filesystem::create_directories(dir, ec);
        return !ec && std::filesystem::is_directory(dir, ec) && !ec;
    } catch (...) {
        return false;
    }
}

inline bool appendTagReplayFooter(const char* ansiPath, TagReplayFooter footer,
                                  const TagReplayReserves* reserves = nullptr) noexcept {
    const bool hasReserves = reserves && reserves->count > 0u;
    if (!ansiPath || !*ansiPath) {
        return false;
    }
    if (hasReserves) {
        if (footer.version != kTagReplayVersion && footer.version != kTagReplayVersion2 &&
            footer.version != kTagReplayVersion3) {
            return false;
        }
        if (!tag_replay_detail::validReserveValues(reserves->values, reserves->count)) {
            return false;
        }
    } else if (footer.version != kTagReplayVersion && footer.version != kTagReplayVersion2) {
        return false;
    }
    const replay_io::File file(ansiPath, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ);
    LARGE_INTEGER size{};
    if (!tag_replay_detail::validateDiskReplayFile(file, 0x60,
                                                   tag_replay_detail::kMaxNativePayloadSize,
                                                   size)) {
        return false;
    }

    // Refuse to double-append onto a replay that already carries a TAG or TEAM footer.
    uint8_t tail[80]{};
    if (!file.readAt(size.QuadPart - static_cast<LONGLONG>(sizeof(tail)), tail,
                     static_cast<DWORD>(sizeof(tail)))) {
        return false;
    }
    const uint8_t* tagTail = tail + (sizeof(tail) - sizeof(TagReplayFooter));
    if (std::memcmp(tagTail, "MBTG", 4) == 0 && std::memcmp(tagTail + 60, "TGR1", 4) == 0) {
        return false;
    }
    if (std::memcmp(tail, "MBTM", 4) == 0 && std::memcmp(tail + 76, "TMR1", 4) == 0) {
        return false;
    }

    if (hasReserves) {
        if (!tag_replay_detail::matchesNativeReserveCount(file, reserves->count)) {
            return false;
        }
        const uint32_t extra = reserves->count * 4u;
        footer.nativePayloadEnd = static_cast<uint32_t>(size.QuadPart);
        footer.reserved[0] = reserves->count;
        footer.reserved[1] = crc32Bytes(reserves->values, extra);
        footer.reserved[2] = 0u;
        footer.reserved[3] = 0u;
        finalizeTagReplayFooter(footer, true);
        const DWORD totalLen = extra + static_cast<DWORD>(sizeof(footer));
        const auto expected = size.QuadPart + static_cast<LONGLONG>(totalLen);
        if (!validateTagReplayFooter(footer, static_cast<uint64_t>(expected))) {
            return false;
        }
        uint8_t buf[kTagReplayMaxReserveRounds * 4u + sizeof(TagReplayFooter)]{};
        std::memcpy(buf, reserves->values, extra);
        std::memcpy(buf + extra, &footer, sizeof(footer));
        return file.appendBytes(size, buf, totalLen);
    }

    footer.nativePayloadEnd = static_cast<uint32_t>(size.QuadPart);
    finalizeTagReplayFooter(footer);
    const auto expected = size.QuadPart + static_cast<LONGLONG>(sizeof(footer));
    return validateTagReplayFooter(footer, static_cast<uint64_t>(expected)) &&
           file.append(size, footer);
}

inline bool readTagReplayFooter(const char* ansiPath, TagReplayFooter& out,
                                TagReplayReserves* outReserves = nullptr) noexcept {
    if (outReserves) {
        *outReserves = {};
    }
    if (!ansiPath || !*ansiPath) {
        return false;
    }
    const replay_io::File file(ansiPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE);
    LARGE_INTEGER size{};
    constexpr LONGLONG footerSize = sizeof(TagReplayFooter);
    constexpr LONGLONG maxFileSize = tag_replay_detail::kMaxNativePayloadSize +
                                     static_cast<LONGLONG>(kTagReplayMaxReserveRounds) * 4LL +
                                     footerSize;
    if (!tag_replay_detail::validateDiskReplayFile(file, 0x60 + footerSize, maxFileSize, size)) {
        return false;
    }

    TagReplayFooter candidate{};
    if (!file.readAt(size.QuadPart - footerSize, &candidate, sizeof(candidate)) ||
        !validateTagReplayFooter(candidate, static_cast<uint64_t>(size.QuadPart)) ||
        candidate.nativePayloadEnd >=
            static_cast<uint32_t>(tag_replay_detail::kMaxNativePayloadSize)) {
        return false;
    }
    TagReplayReserves parsed{};
    if (candidate.version == kTagReplayVersion3) {
        const uint32_t count = candidate.reserved[0];
        if (!tag_replay_detail::matchesNativeReserveCount(file, count)) {
            return false;
        }
        const uint32_t extra = count * 4u;
        if (!file.readAt(static_cast<LONGLONG>(candidate.nativePayloadEnd), parsed.values, extra) ||
            crc32Bytes(parsed.values, extra) != candidate.reserved[1] ||
            !tag_replay_detail::validReserveValues(parsed.values, count)) {
            return false;
        }
        parsed.count = count;
    }
    out = candidate;
    if (outReserves) {
        *outReserves = parsed;
    }
    return true;
}
#endif

} // namespace tag
