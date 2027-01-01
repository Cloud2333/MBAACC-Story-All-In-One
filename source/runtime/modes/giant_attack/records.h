#pragma once
// Isolated Top-10 Giant Attack 666 records persistence (MBAACC_CN/Saves/giant_attack_records.json).
#include "state.h"
#include "../survival/records.h"

#include <stdexcept>

namespace giant_attack {
using Path = std::filesystem::path;
using Board = std::vector<survival::Record>;
// 41EE1F multiplies an unsigned DWORD and adds another DWORD with carry.
constexpr uint64_t kMaxNativeScore = uint64_t{UINT32_MAX} * 100 + UINT32_MAX;

inline bool valid(Player p) noexcept {
    return survival::isPlayableChar(p.cid) && p.moon < 3u && p.color < 36u;
}

inline Path recordsPath(const Path& root) {
    return root / L"Saves" / L"giant_attack_records.json";
}

// Like AC Ver.B (41D750..41D768), keep existing entries ahead on
// equal scores. A single-round loss can still place on points alone.
inline bool higherScore(const survival::Record& a, const survival::Record& b) noexcept {
    return a.score64 > b.score64;
}

inline Board loadBoard(const Path& root, bool* legacy = nullptr) {
    if (legacy) {
        *legacy = false;
    }
    std::string raw;
    const auto readStatus = survival::readRecordText(
        recordsPath(root), FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, raw);
    if (readStatus == survival::LoadStatus::Missing) {
        return {};
    }
    if (readStatus != survival::LoadStatus::Valid) {
        throw std::runtime_error(readStatus == survival::LoadStatus::Corrupt
                                     ? "Invalid Giant Attack board"
                                     : "Unreadable Giant Attack board");
    }
    const auto doc = nlohmann::json::parse(raw);
    if (!doc.is_object()) {
        throw std::runtime_error("Invalid Giant Attack board");
    }
    const auto& schema = doc.at("schema");
    if (!schema.is_number_unsigned()) {
        throw std::runtime_error("Invalid Giant Attack board");
    }
    const auto& records = doc.at("records");
    if (!records.is_array() || records.size() > survival::kMaxRecords) {
        throw std::runtime_error("Invalid Giant Attack board");
    }
    // The old points cannot be converted back into native scores. Keep the
    // entire file, including the last attempt, before the first native save.
    if (schema == 1) {
        const auto& last = doc.at("last");
        if (last.is_object() && last.contains("technical_counts")) {
            if (legacy) {
                *legacy = true;
            }
            return {};
        }
    }
    if (schema != survival::kRecordsSchema) {
        throw std::runtime_error("Unsupported Giant Attack board");
    }
    // Survival's reader rejects winless attempts. Giant Attack keeps the
    // same on-disk fields but has a one-round WIN COUNT of either 0 or 1.
    Board board;
    board.reserve(records.size());
    for (const auto& item : records) {
        if (!item.is_object()) {
            throw std::runtime_error("Invalid Giant Attack record");
        }
        auto& r = board.emplace_back();
        const auto number = [&](const char* key, uint32_t limit = UINT32_MAX) {
            const auto& v = item.at(key);
            if (!v.is_number_unsigned() || v.get<uint64_t>() > limit) {
                throw std::runtime_error("Invalid Giant Attack statistic");
            }
            return v.get<uint32_t>();
        };
        r.characterId = number("character_id");
        r.moon = number("moon", 2);
        r.color = number("color", 35);
        r.wins = number("wins", 1);
        r.maxComboHits = number("max_combo_hits");
        r.maxDamage = number("max_damage");
        r.timeFrames = number("time_frames");
        r.timestamp = item.at("timestamp").get<std::string>();
        survival::sanitizeInitials(r.name, item.at("name").get<std::string>().c_str());
        const auto& isDefault = item.at("is_default");
        const auto& score = item.at("score64");
        if (!survival::isPlayableChar(r.characterId) || !isDefault.is_boolean() ||
            isDefault.get<bool>() || !score.is_number_unsigned() || score == 0 ||
            score.get<uint64_t>() > kMaxNativeScore) {
            throw std::runtime_error("Invalid Giant Attack record");
        }
        r.score64 = score.get<uint64_t>();
    }
    std::stable_sort(board.begin(), board.end(), higherScore);
    return board;
}

namespace detail {
inline bool backupLegacyBoard(const Path& path) {
    const Path bakPath = path.wstring() + L".v1.bak";
    if (CopyFileW(path.c_str(), bakPath.c_str(), TRUE)) {
        return true;
    }
    const DWORD err = GetLastError();
    if (err != ERROR_FILE_EXISTS && err != ERROR_ALREADY_EXISTS) {
        return false;
    }
    constexpr DWORD kShare = FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE;
    std::string curData, bakData;
    if (survival::readRecordText(path, kShare, curData) == survival::LoadStatus::Valid &&
        survival::readRecordText(bakPath, kShare, bakData) == survival::LoadStatus::Valid &&
        curData == bakData) {
        return true;
    }
    static uint32_t backupSerial = 0; // under survival::records_detail::fileMutex
    const std::wstring prefix =
        path.wstring() + L".v1." + std::to_wstring(GetTickCount64()) + L".";
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const std::wstring uniqBak = prefix + std::to_wstring(++backupSerial) + L".bak";
        if (CopyFileW(path.c_str(), uniqBak.c_str(), TRUE)) {
            return true;
        }
        const DWORD copyErr = GetLastError();
        if (copyErr != ERROR_FILE_EXISTS && copyErr != ERROR_ALREADY_EXISTS) {
            return false;
        }
    }
    return false;
}
} // namespace detail

// Both native P07NAM00 initialization and commit must see the same ordering.
// Recheck the file at commit so a failed read can never erase prior results.
inline uint32_t rank1Based(const Path& root, const survival::Record& run, bool commit) {
    if (root.empty() || !run.score64 || run.score64 > kMaxNativeScore || run.wins > 1 ||
        !valid({run.characterId, run.moon, run.color})) {
        return 0;
    }
    const std::lock_guard<std::recursive_mutex> lock(survival::records_detail::fileMutex);
    bool legacy;
    auto board = loadBoard(root, &legacy);
    const auto pos = std::upper_bound(board.begin(), board.end(), run, higherScore);
    const auto rank = static_cast<uint32_t>(pos - board.begin()) + 1;
    if (rank > survival::kMaxRecords) {
        return 0;
    }
    if (commit) {
        const auto path = recordsPath(root);
        if (legacy && !detail::backupLegacyBoard(path)) {
            return 0;
        }
        auto clean = run;
        clean.isDefault = false;
        survival::sanitizeInitials(clean.name, run.name);
        board.insert(pos, std::move(clean));
        if (board.size() > survival::kMaxRecords) {
            board.pop_back();
        }
        if (!survival::saveRecordsAtomic(path, board)) {
            return 0;
        }
    }
    return rank;
}
} // namespace giant_attack
