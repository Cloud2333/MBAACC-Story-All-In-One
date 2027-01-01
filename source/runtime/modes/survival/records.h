#pragma once
// Isolated Top-10 Survival Records persistence (MBAACC_CN/Saves/survival_records.json).
// Uses exact PS2 Melty Blood: Actress Again (SLPM_551.84 @ 0x347860) default Top-10 backfill
// so native Screen 0x0B (RANKING BOARD) always has 10 valid AACC records with zero _AAPlayData.dat pollution.

#include "state.h"

#include "../../../../vn_ingame/third_party/json.hpp"
#include "../../core/file_io.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <string>
#include <vector>

namespace survival {

// --- Record Types, Initials & Ordering ---

constexpr size_t kMaxRecords = 10;
constexpr int kRecordsSchema = 3;

struct Record {
    uint64_t score64 = 0; // Exact 10-digit native score (scoreHi * 100 + scoreLo)
    char name[8] = "MBA"; // 3-letter ASCII initials (0x20..0x5F) for native rank_font00.dds
    uint32_t characterId = 7;
    uint32_t moon = 0;  // 0=Crescent, 1=Full, 2=Half
    uint32_t color = 0; // 0..35
    uint32_t wins = 0;
    uint32_t maxComboHits = 0;
    uint32_t maxDamage = 0;
    uint32_t timeFrames = 0;
    bool isDefault = false;
    std::string timestamp;
};

inline void sanitizeInitials(char (&dst)[8], const char* src) noexcept {
    char tmp[8]{};
    size_t n = 0;
    if (src) {
        for (size_t i = 0; src[i] && n < 3; ++i) {
            unsigned char c = static_cast<unsigned char>(src[i]);
            if (c >= 'a' && c <= 'z') {
                c = static_cast<unsigned char>(c - 'a' + 'A');
            }
            if (c >= 0x20 && c <= 0x5F) {
                tmp[n++] = static_cast<char>(c);
            }
        }
    }
    if (n == 0) {
        std::memcpy(tmp, "MBA", 4);
    }
    std::memcpy(dst, tmp, sizeof(dst));
}

inline bool recordBetter(const Record& a, const Record& b) noexcept {
    if (a.wins != b.wins) {
        return a.wins > b.wins;
    }
    // Authentic PS2 SLPM_551.84 (0x24C14C) behavior: any real player run beats placeholder
    // defaults with equal wins (so every 1-win run qualifies and never loses a tie to a default).
    if (a.isDefault != b.isDefault) {
        return !a.isDefault;
    }
    if (a.score64 != b.score64) {
        return a.score64 > b.score64;
    }
    if (a.timeFrames != b.timeFrames) {
        return a.timeFrames < b.timeFrames;
    }
    return a.timestamp < b.timestamp;
}

// --- PS2 Default Top-10 Backfill ---

// Exact PS2 Melty Blood: Actress Again (SLPM_551.84 @ 0x347860) default Survival Top-10 table.
// Verified at 0x1D7F18 / 0x24FEE8: PS2 stores already-x100 scores (15,000 down to 10,500).
// Every character ID is verified playable in Steam AACC (including 33 = Ryougi).
struct Ps2DefaultSeed {
    uint32_t wins;
    uint64_t score64;
    uint32_t cid;
    uint32_t moon;
    uint32_t color;
};

inline constexpr std::array<Ps2DefaultSeed, kMaxRecords> kPs2DefaultSeeds = {{
    {10, 15000ull,  2, 1, 25}, // Ciel (Full)
    { 9, 14500ull, 17, 2, 16}, // Satsuki (Half)
    { 8, 14000ull,  8, 1,  7}, // Miyako (Full)
    { 7, 13500ull, 33, 0, 35}, // Ryougi (Crescent)
    { 6, 13000ull, 10, 2,  1}, // Nero (Half)
    { 5, 12500ull,  5, 0,  1}, // Hisui (Crescent)
    { 4, 12000ull, 15, 0, 12}, // Nanaya (Crescent)
    { 3, 11500ull, 28, 1, 10}, // Kouma (Full)
    { 2, 11000ull,  9, 2, 33}, // Wallachia (Half)
    { 1, 10500ull, 20, 1, 23}, // Neco-Arc (Full)
}};

inline Record recordFromSeed(const Ps2DefaultSeed& s) {
    Record r{};
    r.score64 = s.score64;
    std::memcpy(r.name, "MBA", 4);
    r.characterId = s.cid;
    r.moon = s.moon;
    r.color = s.color;
    r.wins = s.wins;
    r.isDefault = true;
    return r;
}

inline std::vector<Record> defaultPs2Records() {
    std::vector<Record> out;
    out.reserve(kMaxRecords);
    for (const auto& s : kPs2DefaultSeeds) {
        out.push_back(recordFromSeed(s));
    }
    return out;
}

// --- File I/O & JSON Persistence ---

inline void formatUtcTimestamp(char (&buf)[32]) noexcept {
    SYSTEMTIME st{};
    GetSystemTime(&st);
    sprintf_s(buf, "%04u-%02u-%02uT%02u:%02u:%02uZ", st.wYear, st.wMonth, st.wDay, st.wHour,
              st.wMinute, st.wSecond);
}

inline std::filesystem::path recordsPath(const std::filesystem::path& modDir) {
    return modDir / L"Saves" / L"survival_records.json";
}

enum class LoadStatus { Missing, Valid, Corrupt, IoError };
constexpr DWORD kRecordFileLimit = 1024 * 1024;

namespace records_detail {
// Serialize in-process record reads, legacy backups, and atomic replaces so
// MoveFileExW never races an open read handle and read-modify-write commits stay atomic.
inline std::recursive_mutex fileMutex;
} // namespace records_detail

inline LoadStatus readRecordText(const std::filesystem::path& path, DWORD shareMode,
                                 std::string& raw) {
    raw.clear();
    const std::lock_guard<std::recursive_mutex> lock(records_detail::fileMutex);
    mbaa::FileHandle file(CreateFileW(path.c_str(), GENERIC_READ, shareMode, nullptr,
                                      OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr));
    if (file.value == INVALID_HANDLE_VALUE) {
        const DWORD error = GetLastError();
        return error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND
                   ? LoadStatus::Missing
                   : LoadStatus::IoError;
    }
    if (GetFileType(file.value) != FILE_TYPE_DISK) {
        return LoadStatus::IoError;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file.value, &size)) {
        return LoadStatus::IoError;
    }
    if (size.QuadPart <= 0 || size.QuadPart > kRecordFileLimit) {
        return LoadStatus::Corrupt;
    }
    raw.assign(size.LowPart, '\0');
    if (!mbaa::readExact(file.value, raw.data(), size.LowPart)) {
        raw.clear();
        return LoadStatus::IoError;
    }
    if (raw.find('\0') != std::string::npos) {
        raw.clear();
        return LoadStatus::Corrupt;
    }
    return LoadStatus::Valid;
}

inline bool readRecord(const nlohmann::json& item, Record& r) {
    if (!item.is_object()) {
        return false;
    }
    if (item.value("is_default", false)) {
        r.isDefault = true; // Replace serialized placeholders with current PS2 defaults.
        return true;
    }
    const auto number = [&](const char* key, uint32_t& dst) {
        const auto it = item.find(key);
        if (it == item.end()) {
            return true;
        }
        if (!it->is_number_unsigned()) {
            return false;
        }
        const auto value = it->get<uint64_t>();
        if (value > UINT32_MAX) {
            return false;
        }
        dst = static_cast<uint32_t>(value);
        return true;
    };
    if (!number("character_id", r.characterId) || !isPlayableChar(r.characterId) ||
        !number("moon", r.moon) || !number("color", r.color) || !number("wins", r.wins) ||
        !r.wins || !number("max_combo_hits", r.maxComboHits) ||
        !number("max_damage", r.maxDamage) || !number("time_frames", r.timeFrames)) {
        return false;
    }
    if (r.moon >= kMoonCount) {
        r.moon = 0;
    }
    r.color %= kColorCount;
    auto score = item.find("score64");
    if (score == item.end()) {
        score = item.find("score");
    }
    if (score != item.end()) {
        if (!score->is_number_unsigned()) {
            return false;
        }
        r.score64 = score->get<uint64_t>();
    }
    sanitizeInitials(r.name, item.value("name", std::string("MBA")).c_str());
    r.timestamp = item.value("timestamp", std::string{});
    return true;
}

inline LoadStatus readBoard(const std::filesystem::path& path, std::vector<Record>& list) {
    std::string raw;
    const auto readStatus =
        readRecordText(path, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, raw);
    if (readStatus != LoadStatus::Valid) {
        return readStatus;
    }
    const auto doc = nlohmann::json::parse(raw, nullptr, false);
    if (!doc.is_object()) {
        return LoadStatus::Corrupt;
    }
    const auto recordsIt = doc.find("records");
    if (recordsIt == doc.end() || !recordsIt->is_array()) {
        return LoadStatus::Corrupt;
    }
    const auto schema = doc.find("schema");
    if (schema != doc.end() &&
        (!schema->is_number_unsigned() || schema->get<uint64_t>() > kRecordsSchema)) {
        return LoadStatus::Corrupt;
    }
    LoadStatus status = LoadStatus::Valid;
    for (const auto& item : *recordsIt) {
        try {
            Record r{};
            if (!readRecord(item, r)) {
                status = LoadStatus::Corrupt;
            } else if (!r.isDefault) {
                list.push_back(std::move(r));
            }
        } catch (const nlohmann::json::exception&) {
            status = LoadStatus::Corrupt;
        }
    }
    return status;
}

// --- Top-10 Board Queries & Atomic Save ---

// Salvage readable rows for display, but never rewrite a partially decoded file.
inline std::vector<Record> loadTop10Board(const std::filesystem::path& path,
                                          LoadStatus* outStatus = nullptr) noexcept {
    if (outStatus) {
        *outStatus = LoadStatus::IoError;
    }
    try {
        std::vector<Record> list;
        list.reserve(kMaxRecords);
        const auto status = readBoard(path, list);
        for (const auto& s : kPs2DefaultSeeds) {
            if (list.size() >= kMaxRecords) {
                break;
            }
            list.push_back(recordFromSeed(s));
        }
        std::stable_sort(list.begin(), list.end(), recordBetter);
        if (list.size() > kMaxRecords) {
            list.resize(kMaxRecords);
        }
        if (outStatus) {
            *outStatus = status;
        }
        return list;
    } catch (...) {
        return {};
    }
}

inline bool canSave(LoadStatus status) noexcept {
    return status == LoadStatus::Valid || status == LoadStatus::Missing;
}

inline size_t findInsertIndex(const std::vector<Record>& board, const Record& candidate) noexcept {
    const size_t limit = (std::min)(board.size(), kMaxRecords);
    const auto end = board.begin() + static_cast<std::ptrdiff_t>(limit);
    return static_cast<size_t>(std::upper_bound(board.begin(), end, candidate, recordBetter) -
                               board.begin());
}

// Returns 1..10 if candidate beats at least one entry in Top-10 (and wins > 0), else 0.
inline uint32_t qualifyRank1Based(const std::filesystem::path& path,
                                  const Record& candidate) noexcept {
    if (candidate.wins == 0) {
        return 0u;
    }
    LoadStatus status;
    const auto board = loadTop10Board(path, &status);
    if (!canSave(status)) {
        return 0u;
    }
    const size_t limit = (std::min)(board.size(), kMaxRecords);
    const size_t idx = findInsertIndex(board, candidate);
    return idx < limit ? static_cast<uint32_t>(idx + 1) : 0u;
}

inline bool saveRecordsAtomic(const std::filesystem::path& path,
                              const std::vector<Record>& records) noexcept {
    if (path.empty()) {
        return false;
    }
    try {
        nlohmann::json arr = nlohmann::json::array();
        const size_t limit = (std::min)(records.size(), kMaxRecords);
        for (size_t i = 0; i < limit; ++i) {
            const auto& r = records[i];
            arr.push_back({
                {"name", std::string(r.name, strnlen_s(r.name, sizeof(r.name)))},
                {"character_id", r.characterId},
                {"moon", r.moon},
                {"color", r.color},
                {"wins", r.wins},
                {"score64", r.score64},
                {"max_combo_hits", r.maxComboHits},
                {"max_damage", r.maxDamage},
                {"time_frames", r.timeFrames},
                {"is_default", r.isDefault},
                {"timestamp", r.timestamp},
            });
        }
        nlohmann::json doc = {
            {"schema", kRecordsSchema},
            {"records", std::move(arr)},
        };
        const std::string payload = doc.dump(2) + "\n";

        if (payload.size() > kRecordFileLimit) {
            return false;
        }
        const std::lock_guard<std::recursive_mutex> lock(records_detail::fileMutex);
        std::error_code ec;
        if (path.has_parent_path()) {
            std::filesystem::create_directories(path.parent_path(), ec);
        }
        if (ec) {
            return false;
        }
        static uint32_t serial = 0; // under records_detail::fileMutex
        return mbaa::replaceWithRetry(path.native(), serial, payload, [] {
            return MOVEFILE_REPLACE_EXISTING;
        });
    } catch (...) {
        return false;
    }
}

// A nonnegative rank always denotes a committed save. On failure return the original board.
inline std::vector<Record> insertAndSaveRecord(const std::filesystem::path& path,
                                               const Record& candidate,
                                               int* outPlacedRank = nullptr) noexcept {
    if (outPlacedRank) {
        *outPlacedRank = -1;
    }
    std::vector<Record> list;
    try {
        const std::lock_guard<std::recursive_mutex> lock(records_detail::fileMutex);
        LoadStatus status;
        list = loadTop10Board(path, &status);
        if (!canSave(status) || !candidate.wins) {
            return list;
        }
        Record clean = candidate;
        clean.isDefault = false;
        sanitizeInitials(clean.name, candidate.name);
        const size_t limit = (std::min)(list.size(), kMaxRecords);
        const size_t idx = findInsertIndex(list, clean);
        if (idx >= limit) {
            return list;
        }
        const auto rank = static_cast<int>(idx);
        auto updated = list;
        updated.insert(updated.begin() + rank, std::move(clean));
        if (updated.size() > kMaxRecords) {
            updated.resize(kMaxRecords);
        }
        if (!saveRecordsAtomic(path, updated)) {
            return list;
        }
        if (outPlacedRank) {
            *outPlacedRank = rank;
        }
        return updated;
    } catch (...) {
        return list;
    }
}

} // namespace survival
