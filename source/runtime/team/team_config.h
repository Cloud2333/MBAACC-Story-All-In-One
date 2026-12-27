#pragma once
// Isolated TEAM BATTLE settings. As in TAG, modDir is <gameDir>\MBAACC_CN.

#include "team_state.h"
#include "../../../vn_ingame/third_party/json.hpp"

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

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
    if (it == doc.end()) return fallback;
    if (it->is_number_unsigned()) {
        const auto value = it->get<uint64_t>();
        if (value >= low && value <= high) return static_cast<uint32_t>(value);
    } else if (it->is_number_integer()) {
        const auto value = it->get<int64_t>();
        if (value >= low && value <= high) return static_cast<uint32_t>(value);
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
    const auto prefix = path.native() + L"." + std::to_wstring(GetCurrentProcessId()) + L".";
    for (unsigned attempt = 0; attempt < 16; ++attempt) {
        const auto tmp = prefix + std::to_wstring(serial++) + L".tmp";
        HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) {
            if (GetLastError() == ERROR_FILE_EXISTS) continue;
            return false;
        }
        const DWORD size = static_cast<DWORD>(payload.size());
        DWORD written = 0;
        const bool ok = WriteFile(h, payload.data(), size, &written, nullptr)
                     && written == size && FlushFileBuffers(h);
        const BOOL closed = CloseHandle(h);
        if (ok && closed && MoveFileExW(tmp.c_str(), path.c_str(),
                                        MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
        DeleteFileW(tmp.c_str());
        return false;
    }
    return false;
}

} // namespace team_config_detail

inline TeamConfig loadConfig(const std::filesystem::path& modDir) noexcept {
    using namespace team_config_detail;
    if (modDir.empty()) return {};
    try {
        const std::lock_guard<std::mutex> lock(fileMutex);
        const auto path = configFilePath(modDir);
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return {};
        const std::unique_ptr<void, decltype(&CloseHandle)> file(h, &CloseHandle);
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(h, &size) || size.QuadPart <= 0 || size.QuadPart > 65536) return {};
        std::string raw(static_cast<size_t>(size.QuadPart), '\0');
        DWORD got = 0;
        if (!ReadFile(h, raw.data(), static_cast<DWORD>(raw.size()), &got, nullptr) ||
            got != raw.size() || raw.find('\0') != std::string::npos) return {};

        const auto doc = nlohmann::json::parse(raw, nullptr, false);
        if (!doc.is_object() || readOption(doc, "schema", 0u, kTeamConfigSchema, kTeamConfigSchema) == 0u)
            return {};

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
    if (modDir.empty()) return false;
    try {
        TeamConfig cfg = rawCfg;
        normalizeTeamConfig(cfg);
        const nlohmann::json doc{
            {"schema", kTeamConfigSchema},
            {"matchup", cfg.matchup},
            {"timerSpeed", cfg.timerSpeed},
            {"winCount", cfg.winCount},
            {"difficulty", cfg.difficulty},
            {"damageLevel", cfg.damageLevel},
            {"suddenDeath", cfg.suddenDeath},
            {"takeoverOnKo", cfg.takeoverOnKo},
            {"playerMarkers", cfg.playerMarkers},
        };
        const auto path = configFilePath(modDir);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;
        return team_config_detail::replaceFile(path, doc.dump(2) + "\n");
    } catch (...) {
        return false;
    }
}

} // namespace team
