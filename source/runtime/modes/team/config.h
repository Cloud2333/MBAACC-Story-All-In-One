#pragma once
// Isolated TEAM BATTLE settings. As in TAG, modDir is <gameDir>\MBAACC_CN.

#include "state.h"
#include "../../core/file_io.h"
#include "../../../../vn_ingame/third_party/json.hpp"

#include <filesystem>
#include <mutex>
#include <string>

namespace team {

constexpr uint32_t kTeamConfigSchema = 1;

inline std::filesystem::path configFilePath(const std::filesystem::path& modDir) {
    return modDir / L"Saves" / L"team_config.json";
}

namespace team_config_detail {

// MoveFileExW can fail while another thread still has the destination open.
// Serialize access within this process, including readers, through handle close.
inline std::mutex fileMutex;

// is_number_integer() also accepts unsigned JSON integers. Check the original
// 64-bit value against the field's domain before narrowing in either branch.
inline uint32_t readOption(const nlohmann::json& doc, const char* key, uint32_t fallback,
                           uint32_t low, uint32_t high) {
    const auto it = doc.find(key);
    if (it == doc.end()) {
        return fallback;
    }
    if (it->is_number_unsigned()) {
        const auto value = it->get<uint64_t>();
        if (value >= low && value <= high) {
            return static_cast<uint32_t>(value);
        }
    } else if (it->is_number_integer()) {
        const auto value = it->get<int64_t>();
        if (value >= low && value <= high) {
            return static_cast<uint32_t>(value);
        }
    }
    return fallback;
}

inline bool readBool(const nlohmann::json& doc, const char* key, bool fallback) {
    const auto it = doc.find(key);
    return it != doc.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

// CREATE_NEW reserves the sibling file without truncating another writer's
// pending save. Retry collisions in case a previous process left a stale file.
inline bool replaceFile(const std::filesystem::path& path, const std::string& payload) {
    const std::lock_guard<std::mutex> lock(fileMutex);
    static uint32_t serial = 0;
    return mbaa::replaceWithRetry(path.native(), serial, payload, [] {
        return MOVEFILE_REPLACE_EXISTING;
    });
}

} // namespace team_config_detail

inline TeamConfig loadConfig(const std::filesystem::path& modDir) noexcept {
    using namespace team_config_detail;
    if (modDir.empty()) {
        return {};
    }
    try {
        const std::lock_guard<std::mutex> lock(fileMutex);
        const auto path = configFilePath(modDir);
        const mbaa::FileHandle file{CreateFileW(
            path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        if (file.value == INVALID_HANDLE_VALUE || GetFileType(file.value) != FILE_TYPE_DISK) {
            return {};
        }
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(file.value, &size) || size.QuadPart <= 0 || size.QuadPart > 65536) {
            return {};
        }
        std::string raw(static_cast<size_t>(size.QuadPart), '\0');
        if (!mbaa::readExact(file.value, raw.data(), static_cast<DWORD>(raw.size()))) {
            return {};
        }

        const auto doc = nlohmann::json::parse(raw, nullptr, false);
        if (!doc.is_object() ||
            readOption(doc, "schema", 0u, kTeamConfigSchema, kTeamConfigSchema) == 0u) {
            return {};
        }

        TeamConfig cfg{};
        cfg.matchup = readOption(doc, "matchup", cfg.matchup, 0u, kMatchupCount - 1u);
        cfg.timerSpeed = readOption(doc, "timerSpeed", cfg.timerSpeed, 0u, kMaxTimerSpeed);
        cfg.winCount = readOption(doc, "winCount", cfg.winCount, kMinWinCount, kMaxWinCount);
        cfg.difficulty = readOption(doc, "difficulty", cfg.difficulty, 0u, kMaxDifficulty);
        cfg.damageLevel = readOption(doc, "damageLevel", cfg.damageLevel, 0u, kMaxDamageLevel);
        cfg.suddenDeath = readBool(doc, "suddenDeath", cfg.suddenDeath);
        cfg.takeoverOnKo = readBool(doc, "takeoverOnKo", cfg.takeoverOnKo);
        cfg.playerMarkers = normalizeTeamOutlineMode(
            readOption(doc, "playerMarkers", cfg.playerMarkers, 0u, kTeamOutlineLegacyMax));
        return cfg;
    } catch (...) {
        return {};
    }
}

inline bool saveConfig(const std::filesystem::path& modDir, const TeamConfig& rawCfg) noexcept {
    if (modDir.empty()) {
        return false;
    }
    try {
        TeamConfig cfg = rawCfg;
        normalizeTeamConfig(cfg);
        const nlohmann::json doc{
            {"schema", kTeamConfigSchema},        {"matchup", cfg.matchup},
            {"timerSpeed", cfg.timerSpeed},       {"winCount", cfg.winCount},
            {"difficulty", cfg.difficulty},       {"damageLevel", cfg.damageLevel},
            {"suddenDeath", cfg.suddenDeath},     {"takeoverOnKo", cfg.takeoverOnKo},
            {"playerMarkers", cfg.playerMarkers},
        };
        const auto path = configFilePath(modDir);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
        return team_config_detail::replaceFile(path, doc.dump(2) + "\n");
    } catch (...) {
        return false;
    }
}

} // namespace team
