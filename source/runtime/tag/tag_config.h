#pragma once
// Isolated atomic JSON persistence for TAG BATTLE settings:
//   MBAACC_CN\Saves\tag_config.json
// Never touches stock System\_App.ini or System\_AAPlayData.dat.

#include "tag_state.h"
#include "../../../vn_ingame/third_party/json.hpp"

#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <string_view>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace tag {

constexpr int kTagConfigSchema = 1;

inline std::filesystem::path configFilePath(const std::filesystem::path& modDir) {
    return modDir / L"Saves" / L"tag_config.json";
}

struct BindKindName {
    TagBindKind kind;
    const char* name;
};
inline constexpr BindKindName kBindKindNames[] = {
    {TagBindKind::PresetBC,  "B+C"},
    {TagBindKind::PresetCD,  "C+D"},
    {TagBindKind::PresetDE,  "D+E"},
    {TagBindKind::Preset22D, "22D"},
    {TagBindKind::PresetQA,  "QA"},
    {TagBindKind::PresetFN1, "FN1"},
    {TagBindKind::PresetFN2, "FN2"},
    {TagBindKind::CustomKey, "CUSTOM_KEY"},
    {TagBindKind::CustomPad, "CUSTOM_PAD"},
};

inline const char* bindKindToString(TagBindKind k) noexcept {
    for (const auto& entry : kBindKindNames)
        if (entry.kind == k) return entry.name;
    return "B+C";
}

inline TagBindKind bindKindFromString(std::string_view s) noexcept {
    for (const auto& entry : kBindKindNames)
        if (s == entry.name) return entry.kind;
    return TagBindKind::PresetBC;
}

inline nlohmann::json serializeBinding(const TagBinding& b) {
    return nlohmann::json{
        {"kind", bindKindToString(b.kind)},
        {"dik", b.dikCode},
        {"pad", b.padButton},
    };
}

// nlohmann accepts narrowing conversions even when the value wraps into a valid option.
inline uint32_t readU32(const nlohmann::json& obj, const char* key, uint32_t fallback) {
    const auto it = obj.find(key);
    if (it == obj.end()) return fallback;
    if (it->is_number_unsigned()) {
        const auto v = it->get<uint64_t>();
        if (v <= UINT32_MAX) return static_cast<uint32_t>(v);
    } else if (it->is_number_integer()) {
        const auto v = it->get<int64_t>();
        if (v >= 0 && v <= UINT32_MAX) return static_cast<uint32_t>(v);
    }
    return fallback;
}

inline TagBinding deserializeBindingRaw(const nlohmann::json& j) noexcept {
    TagBinding b{};
    if (!j.is_object()) return b;
    try {
        if (const auto it = j.find("kind"); it != j.end() && it->is_string()) {
            b.kind = bindKindFromString(it->get_ref<const std::string&>());
        }
        b.dikCode = readU32(j, "dik", 0u);
        const auto pad = readU32(j, "pad", UINT32_MAX);
        if (pad <= 31u) b.padButton = static_cast<int32_t>(pad);
    } catch (...) {
        b = {};
    }
    return b;
}

inline TagConfig loadConfig(const std::filesystem::path& modDir) noexcept {
    TagConfig cfg{};
    if (modDir.empty()) return cfg;
    try {
        const auto path = configFilePath(modDir);
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ,
                               FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return cfg;
        const std::unique_ptr<void, decltype(&CloseHandle)> file(h, &CloseHandle);
        LARGE_INTEGER sz{};
        std::string raw;
        if (GetFileSizeEx(h, &sz) && sz.QuadPart > 0 && sz.QuadPart <= 65536) {
            raw.resize(static_cast<size_t>(sz.QuadPart));
            DWORD got = 0;
            if (!ReadFile(h, raw.data(), static_cast<DWORD>(raw.size()), &got, nullptr) || got != raw.size()) {
                raw.clear();
            }
        }
        if (raw.empty()) return cfg;

        auto doc = nlohmann::json::parse(raw, nullptr, false);
        if (!doc.is_object()) return cfg;
        if (readU32(doc, "schema", 0u) != kTagConfigSchema) return cfg;

        cfg.matchup = static_cast<Matchup>(readU32(doc, "matchup", 0u));
        if (const auto it = doc.find("sudden_death"); it != doc.end() && it->is_boolean())
            cfg.suddenDeath = it->get<bool>();
        cfg.timerSpeed = readU32(doc, "timer_speed", 2u);
        cfg.winCount = readU32(doc, "win_count", 2u);
        cfg.cpuDifficulty = readU32(doc, "cpu_difficulty", 2u);
        cfg.damageLevel = readU32(doc, "damage_level", 2u);
        if (const auto it = doc.find("p1"); it != doc.end()) cfg.p1Bind = deserializeBindingRaw(*it);
        if (const auto it = doc.find("p2"); it != doc.end()) cfg.p2Bind = deserializeBindingRaw(*it);
        cfg.sanitize();
    } catch (...) {
        cfg = {};
    }
    return cfg;
}

inline bool saveConfig(const std::filesystem::path& modDir, const TagConfig& rawCfg) noexcept {
    if (modDir.empty()) return false;
    static std::mutex fileMutex;
    static std::atomic<uint64_t> serial{0};
    try {
        TagConfig cfg = rawCfg;
        cfg.sanitize();
        const auto path = configFilePath(modDir);

        nlohmann::json doc{
            {"schema", kTagConfigSchema},
            {"matchup", static_cast<uint32_t>(cfg.matchup)},
            {"sudden_death", cfg.suddenDeath},
            {"timer_speed", cfg.timerSpeed},
            {"win_count", cfg.winCount},
            {"cpu_difficulty", cfg.cpuDifficulty},
            {"damage_level", cfg.damageLevel},
            {"p1", serializeBinding(cfg.p1Bind)},
            {"p2", serializeBinding(cfg.p2Bind)},
        };
        const std::string payload = doc.dump(2) + "\n";

        std::lock_guard<std::mutex> lock(fileMutex);
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) return false;

        auto tmp = path;
        tmp += L".tmp." + std::to_wstring(GetCurrentProcessId()) + L"." +
               std::to_wstring(++serial);
        HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                               FILE_ATTRIBUTE_NORMAL, nullptr);
        if (h == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const BOOL writeOk = WriteFile(h, payload.data(), static_cast<DWORD>(payload.size()), &written, nullptr)
                          && written == static_cast<DWORD>(payload.size())
                          && FlushFileBuffers(h);
        const BOOL closeOk = CloseHandle(h);
        if (!writeOk || !closeOk) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        if (!MoveFileExW(tmp.c_str(), path.c_str(),
                         MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
            DeleteFileW(tmp.c_str());
            return false;
        }
        return true;
    } catch (...) {
        return false;
    }
}

} // namespace tag
