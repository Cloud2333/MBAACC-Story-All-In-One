#pragma once

// Shared atomic release manifest manager for both Text and Image edits directly inside <Game>\MBAACC_CN.

#include "editor_utf8.h"

#include "../../vn_ingame/third_party/json.hpp"

#include <algorithm>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace loctool {

using CanonicalJson = nlohmann::json; // sorted std::map keys -> canonical dump() matching catalog.h

inline bool isValidRevId(std::string_view rev) noexcept {
    return rev.size() == 20 && rev.find_first_not_of("0123456789abcdef") == std::string_view::npos;
}

inline bool readActiveReleaseInfo(const fs::path& releaseRoot,
                                  std::string& outRev,
                                  fs::path& outManifestPath,
                                  std::string& err) {
    std::string raw;
    if (!readAllBytes(releaseRoot / L"active.json", raw, err)) return false;
    try {
        CanonicalJson a = CanonicalJson::parse(raw);
        if (!a.contains("rev") || !a["rev"].is_string()) {
            err = "active.json missing rev";
            return false;
        }
        std::string rev = a["rev"].get<std::string>();
        if (!isValidRevId(rev)) {
            err = "active.json invalid rev";
            return false;
        }
        fs::path manifestPath = releaseRoot / L"releases" / toWide(rev) / L"manifest.json";
        if (!isRegularFileSafe(manifestPath)) {
            err = "manifest.json not found: " + toUtf8(manifestPath.wstring());
            return false;
        }
        outRev = std::move(rev);
        outManifestPath = std::move(manifestPath);
        return true;
    } catch (const std::exception& ex) {
        err = std::string("active.json parse error: ") + ex.what();
        return false;
    }
}

struct ReleaseFilePromote {
    std::string id;
    std::string mode;
    std::string lang;
    std::string relPath;
    std::string encoding;
    std::string fontSetId;
    std::string container;
    std::string originalEntry;
    std::vector<std::string> allowedModes;
    std::string routeMode;
    std::string routeVPath; // e.g. "story/battle/eng/arc_start.txt"
    std::string bytes;
};

struct ReleaseFileDemote {
    std::string relPath;
    std::string routeMode;
    std::string lang;
    std::string routeVPath;
};

inline fs::path releaseBackupPath(const fs::path& releaseRoot, std::string_view relPath) {
    return releaseRoot / L"backups" / toWide(relPath);
}

inline bool backupReleaseFileIfNeeded(const fs::path& releaseRoot,
                                      std::string_view relPath,
                                      const fs::path& physicalPath,
                                      std::string& err,
                                      bool* outCreated = nullptr) {
    if (outCreated) *outCreated = false;
    fs::path bp = releaseBackupPath(releaseRoot, relPath);
    if (isRegularFileSafe(bp)) return true;
    if (!isRegularFileSafe(physicalPath)) return true;
    std::string raw;
    if (!readAllBytes(physicalPath, raw, err)) return false;
    if (!writeFileAtomic(bp, raw, err)) return false;
    if (outCreated) *outCreated = true;
    return true;
}

// Re-signs manifest.json, computes exact catalog.h rev, renames releases/<old> -> releases/<new>,
// and atomically updates active.json. Supports updating existing files, promoting stock routes to
// overrides, and demoting overrides back to stock — with full disk rollback on any failure.
inline bool commitReleaseChanges(const fs::path& releaseRoot,
                                 const std::vector<std::pair<std::string, std::string>>& updatesIn,
                                 const std::vector<ReleaseFilePromote>& promotes,
                                 const std::vector<ReleaseFileDemote>& demotes,
                                 std::string& outNewRev,
                                 std::string& err,
                                 bool checkGameRunning = true) {
    if (updatesIn.empty() && promotes.empty() && demotes.empty()) return true;
    if (checkGameRunning && isMbaaProcessRunning()) {
        err = "MBAA.exe is currently running. Please close the game before saving changes.";
        return false;
    }

    std::string oldRev;
    fs::path manifestPath;
    if (!readActiveReleaseInfo(releaseRoot, oldRev, manifestPath, err)) return false;

    std::string mRaw;
    if (!readAllBytes(manifestPath, mRaw, err)) return false;
    CanonicalJson manifest;
    try {
        manifest = CanonicalJson::parse(mRaw);
    } catch (const std::exception& ex) {
        err = std::string("manifest.json parse error: ") + ex.what();
        return false;
    }
    if (!manifest.is_object() ||
        !manifest.contains("files") || !manifest["files"].is_array() ||
        !manifest.contains("routes") || !manifest["routes"].is_object()) {
        err = "manifest.json missing files or routes";
        return false;
    }

    // Deduplicate updates by relPath (last write wins) and pre-hash everything in memory.
    std::unordered_map<std::string, std::pair<uint64_t, std::string>> updatesMeta;
    std::vector<std::pair<std::string, std::string>> diskWrites;
    diskWrites.reserve(updatesIn.size() + promotes.size());

    for (const auto& [relPath, bytes] : updatesIn) {
        std::string sha = sha256Hex(bytes);
        if (sha.size() != 64) {
            err = "Failed to compute SHA-256 for " + relPath;
            return false;
        }
        updatesMeta[relPath] = {static_cast<uint64_t>(bytes.size()), std::move(sha)};
        diskWrites.emplace_back(relPath, bytes);
    }

    std::vector<std::pair<uint64_t, std::string>> promoteHashes;
    promoteHashes.reserve(promotes.size());
    for (const auto& p : promotes) {
        std::string sha = sha256Hex(p.bytes);
        if (sha.size() != 64) {
            err = "Failed to compute SHA-256 for " + p.relPath;
            return false;
        }
        promoteHashes.emplace_back(static_cast<uint64_t>(p.bytes.size()), std::move(sha));
        diskWrites.emplace_back(p.relPath, p.bytes);
    }

    std::string newRev;
    std::string manifestCanon;
    std::string activeCanon;
    try {
        // 1. Apply updates to existing file records
        size_t patchedCount = 0;
        for (auto& f : manifest["files"]) {
            if (!f.is_object()) {
                err = "manifest.json format error: file entry is not an object";
                return false;
            }
            const std::string& rel = f.at("rel_path").get_ref<const std::string&>();
            auto it = updatesMeta.find(rel);
            if (it != updatesMeta.end()) {
                f["bytes"] = it->second.first;
                f["sha256"] = it->second.second;
                ++patchedCount;
            }
        }
        if (patchedCount != updatesMeta.size()) {
            err = "manifest missing updated entries (" +
                  std::to_string(patchedCount) + "/" + std::to_string(updatesMeta.size()) + ")";
            return false;
        }

        // 2. Apply promotions (insert/replace sorted by id and add override route)
        if (!promotes.empty()) {
            auto& arr = manifest["files"];
            for (size_t i = 0; i < promotes.size(); ++i) {
                const auto& p = promotes[i];
                CanonicalJson rec = CanonicalJson::object();
                rec["allowed_modes"] = p.allowedModes;
                rec["bytes"] = promoteHashes[i].first;
                rec["container"] = p.container;
                rec["encoding"] = p.encoding;
                rec["font_set_id"] = p.fontSetId;
                rec["id"] = p.id;
                rec["lang"] = p.lang;
                rec["mode"] = p.mode;
                rec["original_entry"] = p.originalEntry;
                rec["rel_path"] = p.relPath;
                rec["sha256"] = promoteHashes[i].second;

                bool replaced = false;
                for (auto& existing : arr) {
                    if (existing.at("id").get_ref<const std::string&>() == p.id) {
                        existing = std::move(rec);
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) {
                    arr.push_back(std::move(rec));
                }
                if (!p.routeMode.empty() && !p.routeVPath.empty()) {
                    CanonicalJson r = CanonicalJson::object();
                    r["action"] = "override";
                    r["file_id"] = p.id;
                    r["rel_path"] = p.relPath;
                    manifest["routes"][p.routeMode][p.lang][p.routeVPath] = std::move(r);
                }
            }
            std::sort(arr.begin(), arr.end(), [](const CanonicalJson& a, const CanonicalJson& b) {
                return a.at("id").get_ref<const std::string&>() < b.at("id").get_ref<const std::string&>();
            });
        }

        // 3. Apply demotions (remove from files[] and erase route override so stock passthrough resumes)
        if (!demotes.empty()) {
            auto& arr = manifest["files"];
            for (const auto& d : demotes) {
                arr.erase(std::remove_if(arr.begin(), arr.end(), [&](const CanonicalJson& f) {
                    return f.is_object() && f.value("rel_path", "") == d.relPath;
                }), arr.end());
                if (!d.routeMode.empty() && !d.routeVPath.empty() &&
                    manifest["routes"].contains(d.routeMode) &&
                    manifest["routes"][d.routeMode].contains(d.lang)) {
                    manifest["routes"][d.routeMode][d.lang].erase(d.routeVPath);
                }
            }
        }

        // 4. Exact rev calculation matching source/runtime/i18n/catalog.h:312-343
        CanonicalJson expanded = manifest;
        for (auto& modeItem : expanded["routes"].items()) {
            if (!modeItem.value().is_object()) {
                err = "manifest.json format error: route mode entry is not an object";
                return false;
            }
            for (auto& langItem : modeItem.value().items()) {
                if (!langItem.value().is_object()) {
                    err = "manifest.json format error: route locale entry is not an object";
                    return false;
                }
                for (auto& routeItem : langItem.value().items()) {
                    auto& r = routeItem.value();
                    if (!r.is_object()) {
                        err = "manifest.json format error: route entry is not an object";
                        return false;
                    }
                    const std::string& act = r.at("action").get_ref<const std::string&>();
                    if (r.size() == 1 && (act == "stock" || act == "absent")) {
                        r["file_id"] = "";
                        r["rel_path"] = "";
                    }
                }
            }
        }
        expanded.erase("rev");
        const std::string expandedCanon = expanded.dump() + "\n";
        newRev = sha256Hex(expandedCanon).substr(0, 20);
        if (newRev.size() != 20) {
            err = "Failed to compute new revision SHA-256";
            return false;
        }

        manifest["rev"] = newRev;
        manifestCanon = manifest.dump() + "\n";
        const std::string manifestSha = sha256Hex(manifestCanon);
        if (manifestSha.size() != 64) {
            err = "Failed to compute manifest SHA-256";
            return false;
        }

        CanonicalJson active;
        active["abi"] = 1;
        active["schema"] = 2;
        active["rev"] = newRev;
        active["manifest"] = "releases/" + newRev + "/manifest.json";
        active["manifest_sha256"] = manifestSha;
        activeCanon = active.dump() + "\n";
    } catch (const std::exception& ex) {
        err = std::string("manifest.json format error: ") + ex.what();
        return false;
    }

    // 5. Snapshot originals on disk before mutating so any failure rolls back completely.
    const fs::path oldRevDir = releaseRoot / L"releases" / toWide(oldRev);
    struct RollbackEntry {
        fs::path dest;
        bool existed = false;
        std::string origBytes;
    };
    std::vector<RollbackEntry> touchedFiles;
    touchedFiles.reserve(diskWrites.size() + demotes.size());

    auto rollbackDisk = [&](bool manifestWritten) {
        std::string dummyErr;
        if (manifestWritten) {
            writeFileAtomic(manifestPath, mRaw, dummyErr);
        }
        for (auto it = touchedFiles.rbegin(); it != touchedFiles.rend(); ++it) {
            if (it->existed) {
                writeFileAtomic(it->dest, it->origBytes, dummyErr);
            } else {
                std::error_code ec;
                fs::remove(it->dest, ec);
            }
        }
    };

    for (const auto& [relPath, bytes] : diskWrites) {
        fs::path dest = oldRevDir / toWide(relPath);
        RollbackEntry rb;
        rb.dest = dest;
        if (isRegularFileSafe(dest)) {
            rb.existed = true;
            if (!readAllBytes(dest, rb.origBytes, err)) {
                rollbackDisk(false);
                return false;
            }
        }
        if (!writeFileAtomic(dest, bytes, err)) {
            rollbackDisk(false);
            return false;
        }
        touchedFiles.push_back(std::move(rb));
    }

    for (const auto& d : demotes) {
        fs::path dest = oldRevDir / toWide(d.relPath);
        if (isRegularFileSafe(dest)) {
            RollbackEntry rb;
            rb.dest = dest;
            rb.existed = true;
            if (!readAllBytes(dest, rb.origBytes, err)) {
                rollbackDisk(false);
                return false;
            }
            std::error_code ec;
            fs::remove(dest, ec);
            touchedFiles.push_back(std::move(rb));
        }
    }

    if (!writeFileAtomic(manifestPath, manifestCanon, err)) {
        rollbackDisk(false);
        return false;
    }

    const fs::path newRevDir = releaseRoot / L"releases" / toWide(newRev);
    if (newRev != oldRev) {
        std::error_code ec;
        if (fs::exists(newRevDir, ec)) {
            fs::remove_all(newRevDir, ec);
        }
        if (!MoveFileExW(oldRevDir.c_str(), newRevDir.c_str(), MOVEFILE_WRITE_THROUGH)) {
            rollbackDisk(true);
            err = "Failed to rename release dir (" + oldRev + " -> " + newRev + ") — close MBAA.exe first";
            return false;
        }
    }

    if (!writeFileAtomic(releaseRoot / L"active.json", activeCanon, err)) {
        if (newRev == oldRev || MoveFileExW(newRevDir.c_str(), oldRevDir.c_str(), MOVEFILE_WRITE_THROUGH)) {
            rollbackDisk(true);
        }
        return false;
    }

    outNewRev = newRev;
    return true;
}

inline bool commitReleaseUpdates(const fs::path& releaseRoot,
                                 const std::vector<std::pair<std::string, std::string>>& relPathToBytes,
                                 std::string& outNewRev,
                                 std::string& err,
                                 bool checkGameRunning = true) {
    return commitReleaseChanges(releaseRoot, relPathToBytes, {}, {}, outNewRev, err, checkGameRunning);
}

} // namespace loctool
