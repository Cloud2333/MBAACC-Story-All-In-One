#pragma once
// Persistent Training Mode display toggles stored under <gameDir>\MBAACC_CN\Saves\training_config.json.

#include "state.h"
#include "../../core/file_io.h"
#include "../../../../vn_ingame/third_party/json.hpp"

#include <filesystem>
#include <mutex>
#include <string>

namespace training {

inline constexpr uint32_t kTrainingConfigSchema = 1;

inline std::filesystem::path configFilePath(const std::filesystem::path& modDir) {
    return modDir / L"Saves" / L"training_config.json";
}

namespace config_detail {

inline std::mutex fileMutex;

inline uint32_t readSchema(const nlohmann::json& doc) {
    const auto it = doc.find("schema");
    if (it == doc.end()) {
        return 0u;
    }
    if (it->is_number_unsigned()) {
        const auto v = it->get<uint64_t>();
        return v == kTrainingConfigSchema ? kTrainingConfigSchema : 0u;
    }
    if (it->is_number_integer()) {
        const auto v = it->get<int64_t>();
        return v == kTrainingConfigSchema ? kTrainingConfigSchema : 0u;
    }
    return 0u;
}

inline bool readBool(const nlohmann::json& doc, const char* key, bool fallback) {
    const auto it = doc.find(key);
    return it != doc.end() && it->is_boolean() ? it->get<bool>() : fallback;
}

inline bool replaceFile(const std::filesystem::path& path, const std::string& payload) {
    const std::lock_guard<std::mutex> lock(fileMutex);
    static uint32_t serial = 0;
    return mbaa::replaceWithRetry(path.native(), serial, payload, [] {
        return MOVEFILE_REPLACE_EXISTING;
    });
}

} // namespace config_detail

inline TrainingConfig loadConfig(const wchar_t* modDir) noexcept {
    using namespace config_detail;
    TrainingConfig cfg{};
    cfg.loaded = true;
    if (!modDir || modDir[0] == 0) {
        return cfg;
    }
    try {
        const std::lock_guard<std::mutex> lock(fileMutex);
        const auto path = configFilePath(std::filesystem::path(modDir));
        mbaa::FileHandle file{CreateFileW(path.c_str(), GENERIC_READ,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        BY_HANDLE_FILE_INFORMATION info{};
        if (file.value == INVALID_HANDLE_VALUE || GetFileType(file.value) != FILE_TYPE_DISK ||
            !GetFileInformationByHandle(file.value, &info) ||
            (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || info.nFileSizeHigh != 0 ||
            info.nFileSizeLow == 0 || info.nFileSizeLow > 65536u) {
            return cfg;
        }
        std::string raw(static_cast<size_t>(info.nFileSizeLow), '\0');
        if (!mbaa::readExact(file.value, raw.data(), info.nFileSizeLow) ||
            raw.find('\0') != std::string::npos) {
            return cfg;
        }
        if (raw.size() >= 3 && static_cast<unsigned char>(raw[0]) == 0xEFu &&
            static_cast<unsigned char>(raw[1]) == 0xBBu &&
            static_cast<unsigned char>(raw[2]) == 0xBFu) {
            raw.erase(0, 3);
        }
        const auto doc = nlohmann::json::parse(raw, nullptr, false);
        if (!doc.is_object() || readSchema(doc) != kTrainingConfigSchema) {
            return cfg;
        }
        cfg.dualInput = readBool(doc, "dual_input", false);
        cfg.hitboxViewer = readBool(doc, "box_viewer", false);
        cfg.frameMeter = readBool(doc, "frame_meter", false);
        return cfg;
    } catch (...) {
        return cfg;
    }
}

inline bool saveConfig(const wchar_t* modDir, const TrainingConfig& cfg) noexcept {
    if (!modDir || modDir[0] == 0) {
        return false;
    }
    try {
        const nlohmann::json doc{
            {"schema", kTrainingConfigSchema},
            {"dual_input", cfg.dualInput},
            {"box_viewer", cfg.hitboxViewer},
            {"frame_meter", cfg.frameMeter},
        };
        const auto path = configFilePath(std::filesystem::path(modDir));
        std::error_code ec;
        std::filesystem::create_directories(path.parent_path(), ec);
        if (ec) {
            return false;
        }
        return config_detail::replaceFile(path, doc.dump(2) + "\n");
    } catch (...) {
        return false;
    }
}

} // namespace training
