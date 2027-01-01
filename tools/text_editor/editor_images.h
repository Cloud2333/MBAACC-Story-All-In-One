#pragma once

// Localized image catalog, stock archive reference lookup, and atomic release manifest re-signing.

#include "editor_utf8.h"
#include "editor_dds.h"
#include "editor_filepac.h"

#include "../../vn_ingame/third_party/json.hpp"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace loctool {

// --- Catalog structures & loading ---

using CanonicalJson = nlohmann::json; // sorted std::map keys -> canonical dump() matching catalog.h

struct ImageAssetEntry {
    std::string mode;          // base / boss_rush / drama / heroine12 / mbac / vn
    std::string subPath;       // e.g. "heroine12/image/xxx.png" (without leading "<lang>/")
    std::string leftRelPath;   // e.g. "jpn/heroine12/image/xxx.png"
    std::string rightRelPath;  // e.g. "fra/heroine12/image/xxx.png"
    fs::path leftPhysical;
    fs::path rightPhysical;
    fs::path commonFallbackPhysical; // e.g. releases/<rev>/common/mbac/grp/nextstage_aa/bg_name/map_bg0011.dds
    fs::path repoOverridePath;       // <repo>/source/content/art_overrides/<lang>/<subPath>
    fs::path backupPath;             // <release>/backups/<lang>/<subPath>
    std::string stockContainer;      // e.g. "0008.p"
    std::string stockOriginalEntry;  // e.g. "apm_com/jpn/apm_com_00_1p_0.bmp"
    std::string ext;                 // ".png", ".jpg", ".bmp", ".dds"
    uint64_t rightBytes = 0;
    bool hasLeft = false;
    bool hasRight = false;
    bool hasOverride = false;
    bool hasBackup = false;
};

struct ImageCatalog {
    fs::path releaseRoot;
    fs::path repoRoot;
    fs::path gameDir;
    std::string rev;
    std::string leftLang = "jpn";
    std::string rightLang = "zh";
    std::vector<ImageAssetEntry> assets;
    std::vector<std::string> availableModes;
    std::shared_ptr<StockPackPool> stockPacks = std::make_shared<StockPackPool>();
};

inline bool isSupportedImageExt(std::string_view ext) {
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg" || ext == ".bmp" || ext == ".dds";
}

inline std::string lowerExtFromRelPath(std::string_view rel) {
    size_t slash = rel.find_last_of("/\\");
    std::string_view base = (slash == std::string_view::npos) ? rel : rel.substr(slash + 1);
    if (base == "." || base == "..") return {};
    size_t dot = base.rfind('.');
    if (dot == std::string_view::npos || dot == 0) return {};
    return toLowerAscii(base.substr(dot));
}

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

inline bool loadImageCatalog(const fs::path& releaseRoot,
                             const fs::path& repoRoot,
                             const std::string& leftLang,
                             const std::string& rightLang,
                             ImageCatalog& out,
                             std::string& err) {
    ImageCatalog loaded{};
    loaded.stockPacks = out.stockPacks ? out.stockPacks : std::make_shared<StockPackPool>();
    loaded.releaseRoot = releaseRoot;
    loaded.repoRoot = repoRoot;
    loaded.leftLang = leftLang;
    loaded.rightLang = rightLang;
    loaded.gameDir = detectGameDirFromRelease(releaseRoot);
    if (!loaded.gameDir.empty()) {
        loaded.stockPacks->setGameDir(loaded.gameDir);
    }

    fs::path manifestPath;
    if (!readActiveReleaseInfo(releaseRoot, loaded.rev, manifestPath, err)) return false;

    std::string raw;
    if (!readAllBytes(manifestPath, raw, err)) return false;

    const fs::path revDir = releaseRoot / L"releases" / toWide(loaded.rev);
    std::map<std::string, ImageAssetEntry> bySubPath;
    std::unordered_map<std::string, fs::path> commonByTail;
    std::set<std::string> modeSet;

    try {
        CanonicalJson m = CanonicalJson::parse(raw);
        if (!m.is_object() || !m.contains("files") || !m["files"].is_array()) {
            err = "manifest.json missing files array";
            return false;
        }

        // Single pass: index common/ fallback images by tail AND left/right localized images + stock metadata.
        for (const auto& f : m["files"]) {
            if (!f.is_object()) continue;
            std::string lang = f.value("lang", "");
            if (lang == "common") {
                std::string rel = f.value("rel_path", "");
                size_t s1 = rel.find('/');
                if (s1 != std::string::npos) {
                    size_t s2 = rel.find('/', s1 + 1);
                    if (s2 != std::string::npos) {
                        std::string tail = rel.substr(s2 + 1);
                        std::string ext = lowerExtFromRelPath(tail);
                        if (isSupportedImageExt(ext) && commonByTail.find(tail) == commonByTail.end()) {
                            fs::path phys = revDir / toWide(rel);
                            if (isRegularFileSafe(phys)) {
                                commonByTail[std::move(tail)] = std::move(phys);
                            }
                        }
                    }
                }
            }
            if (lang != leftLang && lang != rightLang) continue;
            std::string rel = f.value("rel_path", "");
            std::string mode = f.value("mode", "");
            size_t slash = rel.find('/');
            if (slash == std::string::npos) continue;
            std::string sub = rel.substr(slash + 1); // "<mode>/..."
            std::string ext = lowerExtFromRelPath(sub);
            if (!isSupportedImageExt(ext)) continue;

            auto& entry = bySubPath[sub];
            entry.mode = std::move(mode);
            entry.subPath = std::move(sub);
            entry.ext = std::move(ext);

            if (entry.stockContainer.empty()) {
                std::string cont = f.value("container", "");
                std::string orig = f.value("original_entry", "");
                if (!cont.empty() && !orig.empty()) {
                    entry.stockContainer = std::move(cont);
                    entry.stockOriginalEntry = std::move(orig);
                }
            }

            const std::wstring wRel = toWide(rel);
            if (lang == leftLang) {
                entry.leftRelPath = rel;
                entry.leftPhysical = revDir / wRel;
                entry.hasLeft = isRegularFileSafe(entry.leftPhysical);
            }
            if (lang == rightLang) {
                entry.rightRelPath = std::move(rel);
                entry.rightPhysical = revDir / wRel;
                entry.rightBytes = f.value("bytes", uint64_t{0});
                entry.hasRight = isRegularFileSafe(entry.rightPhysical);
                if (!repoRoot.empty()) {
                    entry.repoOverridePath = repoRoot / L"source" / L"content" / L"art_overrides" / wRel;
                    entry.hasOverride = isRegularFileSafe(entry.repoOverridePath);
                }
                entry.backupPath = releaseRoot / L"backups" / wRel;
                entry.hasBackup = isRegularFileSafe(entry.backupPath);
            }
        }

        loaded.assets.reserve(bySubPath.size());
        for (auto& [_, e] : bySubPath) {
            if (!e.hasRight) continue;
            modeSet.insert(e.mode);
            size_t s = e.subPath.find('/');
            std::string tail = (s != std::string::npos) ? e.subPath.substr(s + 1) : e.subPath;
            auto cit = commonByTail.find(tail);
            if (cit != commonByTail.end()) {
                e.commonFallbackPhysical = cit->second;
            }
            loaded.assets.push_back(std::move(e));
        }
        loaded.availableModes.assign(modeSet.begin(), modeSet.end());
    } catch (const std::exception& ex) {
        err = std::string("manifest.json parse error: ") + ex.what();
        return false;
    }

    out = std::move(loaded);
    return true;
}

// --- Reference image resolution ---

// Resolves & loads Left Reference Image from:
// 1) release/<leftLang>/<subPath>
// 2) Steam stock .p archive (manifest container/original_entry, with jpn<->eng substitution for eng)
// 3) Steam stock .p archive search by virtual tail (including eboss/-stripped paths)
// 4) release/common/<tail> fallback
inline bool loadLeftReferenceImage(const ImageCatalog& cat,
                                   const ImageAssetEntry& asset,
                                   ImageRGBA& img,
                                   ImageMeta& meta,
                                   std::string& outSourceTag,
                                   std::string& err) {
    outSourceTag.clear();
    if (asset.hasLeft && isRegularFileSafe(asset.leftPhysical)) {
        if (loadAnyImage(asset.leftPhysical, img, meta, err)) {
            outSourceTag = asset.leftRelPath;
            return true;
        }
    }

    const bool wantEng = (cat.leftLang == "eng");
    auto toEngVariant = [](const std::string& p) -> std::string {
        std::string s = replaceAll(p, "/jpn/", "/eng/");
        s = replaceAll(s, "_jp", "_en");
        return s;
    };
    auto toJpnVariant = [](const std::string& p) -> std::string {
        std::string s = replaceAll(p, "/eng/", "/jpn/");
        s = replaceAll(s, "_en", "_jp");
        return s;
    };

    if (cat.stockPacks && !cat.gameDir.empty() && (cat.leftLang == "jpn" || cat.leftLang == "eng")) {
        std::vector<std::pair<std::string, std::string>> candidates;
        if (!asset.stockContainer.empty() && !asset.stockOriginalEntry.empty()) {
            if (wantEng) {
                std::string enEntry = toEngVariant(asset.stockOriginalEntry);
                if (enEntry != asset.stockOriginalEntry)
                    candidates.emplace_back(asset.stockContainer, enEntry);
            } else {
                std::string jpEntry = toJpnVariant(asset.stockOriginalEntry);
                if (jpEntry != asset.stockOriginalEntry)
                    candidates.emplace_back(asset.stockContainer, jpEntry);
            }
            candidates.emplace_back(asset.stockContainer, asset.stockOriginalEntry);
        }

        // Virtual tail candidates (e.g. "grp/...", "eboss/grp/..." -> "grp/...", "story/...")
        size_t s = asset.subPath.find('/');
        std::string tail = (s != std::string::npos) ? asset.subPath.substr(s + 1) : asset.subPath;
        auto pushTail = [&](const std::string& t) {
            if (wantEng) {
                std::string et = toEngVariant(t);
                if (et != t) candidates.emplace_back("", et);
            } else {
                std::string jt = toJpnVariant(t);
                if (jt != t) candidates.emplace_back("", jt);
            }
            candidates.emplace_back("", t);
        };
        pushTail(tail);
        if (tail.rfind("eboss/", 0) == 0) pushTail(tail.substr(6));
        if (tail.rfind("art/", 0) == 0) pushTail(tail.substr(4));

        for (const auto& [cont, entryPath] : candidates) {
            std::string rawBytes;
            std::string usedCont = cont;
            bool ok = !cont.empty()
                ? cat.stockPacks->readFromContainer(cont, entryPath, rawBytes)
                : cat.stockPacks->findAndRead(entryPath, rawBytes, usedCont);
            if (!ok && !cont.empty()) {
                ok = cat.stockPacks->findAndRead(entryPath, rawBytes, usedCont);
            }
            if (ok && !rawBytes.empty()) {
                std::string ext = lowerExtFromRelPath(entryPath);
                if (loadAnyImageFromBytes(reinterpret_cast<const uint8_t*>(rawBytes.data()), rawBytes.size(), ext, img, meta, err)) {
                    outSourceTag = usedCont + " : " + entryPath;
                    return true;
                }
            }
        }
    }

    if (!asset.commonFallbackPhysical.empty() && isRegularFileSafe(asset.commonFallbackPhysical)) {
        if (loadAnyImage(asset.commonFallbackPhysical, img, meta, err)) {
            outSourceTag = "common/" + asset.subPath;
            return true;
        }
    }
    return false;
}

// --- Atomic release manifest commit ---

// Re-signs manifest.json, computes exact catalog.h rev, renames releases/<old> -> releases/<new>, updates active.json
inline bool commitReleaseUpdates(const fs::path& releaseRoot,
                                 const std::vector<std::pair<std::string, std::string>>& relPathToBytes,
                                 std::string& outNewRev,
                                 std::string& err) {
    if (relPathToBytes.empty()) return true;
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

    // Validate all hashes and manifest entries in memory BEFORE mutating anything on disk.
    std::unordered_map<std::string, std::pair<uint64_t, std::string>> updates;
    updates.reserve(relPathToBytes.size());
    for (const auto& [relPath, bytes] : relPathToBytes) {
        std::string sha = sha256Hex(bytes);
        if (sha.size() != 64) {
            err = "Failed to compute SHA-256 for " + relPath;
            return false;
        }
        updates[relPath] = {static_cast<uint64_t>(bytes.size()), std::move(sha)};
    }

    std::string newRev;
    std::string manifestCanon;
    std::string activeCanon;
    try {
        size_t patchedCount = 0;
        for (auto& f : manifest["files"]) {
            if (!f.is_object()) {
                err = "manifest.json format error: file entry is not an object";
                return false;
            }
            const std::string& rel = f.at("rel_path").get_ref<const std::string&>();
            auto it = updates.find(rel);
            if (it != updates.end()) {
                f["bytes"] = it->second.first;
                f["sha256"] = it->second.second;
                ++patchedCount;
            }
        }
        if (patchedCount != updates.size()) {
            err = "manifest missing replaced entries (" +
                  std::to_string(patchedCount) + "/" + std::to_string(updates.size()) + ")";
            return false;
        }

        // Exact rev calculation matching source/runtime/i18n/catalog.h:312-343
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

    // Snapshot originals before writing so any mid-commit failure (e.g. MBAA.exe lock) rolls back cleanly.
    const fs::path oldRevDir = releaseRoot / L"releases" / toWide(oldRev);
    struct RollbackEntry {
        fs::path dest;
        bool existed = false;
        std::string origBytes;
    };
    std::vector<RollbackEntry> writtenFiles;
    writtenFiles.reserve(relPathToBytes.size());

    auto rollbackDisk = [&](bool manifestWritten) {
        std::string dummyErr;
        if (manifestWritten) {
            writeFileAtomic(manifestPath, mRaw, dummyErr);
        }
        for (auto it = writtenFiles.rbegin(); it != writtenFiles.rend(); ++it) {
            if (it->existed) {
                writeFileAtomic(it->dest, it->origBytes, dummyErr);
            } else {
                std::error_code ec;
                fs::remove(it->dest, ec);
            }
        }
    };

    for (const auto& [relPath, bytes] : relPathToBytes) {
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
        writtenFiles.push_back(std::move(rb));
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

// --- Single & batch export / replace / revert ---

inline bool exportSingleImage(const ImageAssetEntry& asset,
                              const fs::path& destPath,
                              bool convertDdsToPng,
                              std::string& err) {
    if (!asset.hasRight) {
        err = "Target image missing";
        return false;
    }
    (void)convertDdsToPng;
    std::string dstExt = toLowerAscii(toUtf8(destPath.extension().wstring()));
    if (dstExt == asset.ext) {
        std::string raw;
        if (!readAllBytes(asset.rightPhysical, raw, err)) return false;
        return writeFileAtomic(destPath, raw, err);
    }
    ImageRGBA img;
    ImageMeta meta;
    if (!loadAnyImage(asset.rightPhysical, img, meta, err)) return false;
    std::string outBytes;
    if (dstExt == ".png" || dstExt == ".jpg" || dstExt == ".jpeg" || dstExt == ".bmp") {
        if (!encodeImageByExt(img, meta, dstExt, outBytes, err)) return false;
    } else {
        if (!readAllBytes(asset.rightPhysical, outBytes, err)) return false;
    }
    return writeFileAtomic(destPath, outBytes, err);
}

inline bool isReadOnlyGeneratedFontOrAtlas(const ImageAssetEntry& asset) {
    auto norm = [](std::string_view s) {
        std::string out = toLowerAscii(s);
        std::replace(out.begin(), out.end(), '\\', '/');
        return out;
    };
    std::string sub = norm(asset.subPath);
    if (sub.empty()) {
        const std::string rel = norm(asset.rightRelPath);
        const size_t slash = rel.find('/');
        if (slash != std::string::npos) sub = rel.substr(slash + 1);
    }

    // Structural generated binary font pages & compiled glyph atlases whose headers or
    // baked glyph coordinates break on PNG round-trip.
    return sub == "base/grp/fontex00.dds" ||
           sub == "base/grp/fontex00_eng.dds" ||
           sub == "base/menu_atlas_0.dds";
}

inline bool prepareReplacementBytes(const ImageAssetEntry& asset,
                                    const fs::path& importPath,
                                    std::string& outBytes,
                                    std::string& outDimWarning,
                                    std::string& err) {
    outBytes.clear();
    outDimWarning.clear();
    if (isReadOnlyGeneratedFontOrAtlas(asset)) {
        const std::string& label = !asset.rightRelPath.empty() ? asset.rightRelPath : asset.subPath;
        err = "Asset (" + label +
              ") is a generated font/atlas texture and cannot be replaced directly (preview and export remain enabled).";
        return false;
    }

    ImageMeta origMeta;
    if (!inspectImageMeta(asset.rightPhysical, origMeta, err)) return false;

    std::string srcExt = toLowerAscii(toUtf8(importPath.extension().wstring()));
    std::string rawBytes;
    if (!readAllBytes(importPath, rawBytes, err)) return false;

    ImageRGBA img;
    ImageMeta inMeta;
    if (!loadAnyImageFromBytes(reinterpret_cast<const uint8_t*>(rawBytes.data()), rawBytes.size(),
                               srcExt, img, inMeta, err)) {
        return false;
    }
    if (img.width != origMeta.width || img.height != origMeta.height) {
        outDimWarning = std::to_string(origMeta.width) + "x" + std::to_string(origMeta.height) +
                        " -> " + std::to_string(img.width) + "x" + std::to_string(img.height);
    }

    const std::string targetExt = toLowerAscii(asset.ext);
    if (targetExt == ".dds") {
        const bool isDds = rawBytes.size() >= 4 && std::memcmp(rawBytes.data(), "DDS ", 4) == 0;
        const bool sameKind = inMeta.ddsKind != DdsKind::Unknown && inMeta.ddsKind == origMeta.ddsKind;
        const bool sameAlpha = (inMeta.ddsAMask != 0u) == (origMeta.ddsAMask != 0u);
        if (isDds && sameKind && sameAlpha) {
            outBytes = std::move(rawBytes);
            return true;
        }
    } else if (targetExt == ".png") {
        const bool isPng = rawBytes.size() >= 8 && std::memcmp(rawBytes.data(), "\x89PNG\r\n\x1a\n", 8) == 0;
        if (isPng) {
            outBytes = std::move(rawBytes);
            return true;
        }
    } else if (targetExt == ".jpg" || targetExt == ".jpeg") {
        const bool isJpg = rawBytes.size() >= 3 &&
                           static_cast<uint8_t>(rawBytes[0]) == 0xFF &&
                           static_cast<uint8_t>(rawBytes[1]) == 0xD8 &&
                           static_cast<uint8_t>(rawBytes[2]) == 0xFF;
        if (isJpg) {
            outBytes = std::move(rawBytes);
            return true;
        }
    }

    return encodeImageByExt(img, origMeta, targetExt, outBytes, err);
}

inline bool backupOriginalIfNeeded(const ImageAssetEntry& asset, std::string& err, bool* outCreated = nullptr) {
    if (outCreated) *outCreated = false;
    if (asset.backupPath.empty() || isRegularFileSafe(asset.backupPath)) return true;
    std::string raw;
    if (!readAllBytes(asset.rightPhysical, raw, err)) return false;
    if (!writeFileAtomic(asset.backupPath, raw, err)) return false;
    if (outCreated) *outCreated = true;
    return true;
}

inline bool replaceSingleImage(ImageCatalog& cat,
                               const ImageAssetEntry& asset,
                               const fs::path& importPath,
                               std::string& outDimWarning,
                               std::string& err) {
    std::string encoded;
    if (!prepareReplacementBytes(asset, importPath, encoded, outDimWarning, err)) return false;
    bool createdBackup = false;
    if (!backupOriginalIfNeeded(asset, err, &createdBackup)) return false;

    std::string newRev;
    std::vector<std::pair<std::string, std::string>> batch = {{asset.rightRelPath, encoded}};
    if (!commitReleaseUpdates(cat.releaseRoot, batch, newRev, err)) {
        if (createdBackup) {
            std::error_code ec;
            fs::remove(asset.backupPath, ec);
        }
        return false;
    }
    cat.rev = newRev;

    if (!asset.repoOverridePath.empty()) {
        if (!writeFileAtomic(asset.repoOverridePath, encoded, err)) return false;
    }
    return true;
}

inline bool revertSingleImage(ImageCatalog& cat,
                              const ImageAssetEntry& asset,
                              std::string& err) {
    if (!isRegularFileSafe(asset.backupPath)) {
        err = "Backup file not found";
        return false;
    }
    std::string origBytes;
    if (!readAllBytes(asset.backupPath, origBytes, err)) return false;

    std::string newRev;
    std::vector<std::pair<std::string, std::string>> batch = {{asset.rightRelPath, origBytes}};
    if (!commitReleaseUpdates(cat.releaseRoot, batch, newRev, err)) return false;
    cat.rev = newRev;

    std::error_code ec;
    if (!asset.repoOverridePath.empty() && isRegularFileSafe(asset.repoOverridePath)) {
        fs::remove(asset.repoOverridePath, ec);
    }
    if (!asset.backupPath.empty() && isRegularFileSafe(asset.backupPath)) {
        fs::remove(asset.backupPath, ec);
    }
    return true;
}

struct ImageBatchSummary {
    size_t exportedOrImported = 0;
    size_t skipped = 0;
    size_t dimWarnings = 0;
    size_t failed = 0;
    std::string firstError;
};

inline ImageBatchSummary batchExportImages(const ImageCatalog& cat,
                                           const std::string& modeFilter,
                                           const fs::path& outDir,
                                           bool convertDdsToPng,
                                           bool includeLeftRef) {
    ImageBatchSummary sum;
    for (const auto& a : cat.assets) {
        if (!modeFilter.empty() && modeFilter != "all" && a.mode != modeFilter) continue;
        fs::path relSub = toWide(a.subPath);
        if (convertDdsToPng && a.ext == ".dds") relSub.replace_extension(L".png");
        fs::path dest = outDir / toWide(cat.rightLang) / relSub;
        std::string err;
        if (exportSingleImage(a, dest, convertDdsToPng, err)) {
            ++sum.exportedOrImported;
        } else {
            ++sum.failed;
            if (sum.firstError.empty()) sum.firstError = a.subPath + ": " + err;
        }
        if (includeLeftRef) {
            ImageRGBA refImg;
            ImageMeta refMeta;
            std::string srcTag, rerr;
            if (loadLeftReferenceImage(cat, a, refImg, refMeta, srcTag, rerr)) {
                fs::path refDest = outDir / toWide("_ref_" + cat.leftLang) / relSub;
                std::string dstExt = toLowerAscii(toUtf8(refDest.extension().wstring()));
                std::string outBytes;
                if (encodeImageByExt(refImg, refMeta, dstExt, outBytes, rerr)) {
                    writeFileAtomic(refDest, outBytes, rerr);
                }
            }
        }
    }
    return sum;
}

inline ImageBatchSummary batchImportImages(ImageCatalog& cat,
                                           const std::string& modeFilter,
                                           const fs::path& inDir,
                                           std::string& err) {
    ImageBatchSummary sum;
    std::vector<std::pair<std::string, std::string>> releaseBatch;
    std::vector<std::pair<fs::path, size_t>> repoBatch;
    std::vector<fs::path> createdBackups;

    fs::path searchRoot = inDir;
    if (isDirectorySafe(inDir / toWide(cat.rightLang))) {
        searchRoot = inDir / toWide(cat.rightLang);
    }

    for (const auto& a : cat.assets) {
        if (!modeFilter.empty() && modeFilter != "all" && a.mode != modeFilter) continue;
        fs::path candExact = searchRoot / toWide(a.subPath);
        fs::path candPng = candExact;
        candPng.replace_extension(L".png");

        fs::path chosen;
        if (isRegularFileSafe(candExact)) chosen = candExact;
        else if (a.ext != ".png" && isRegularFileSafe(candPng)) chosen = candPng;
        else {
            ++sum.skipped;
            continue;
        }

        std::string encoded, dimWarn, itemErr;
        if (!prepareReplacementBytes(a, chosen, encoded, dimWarn, itemErr)) {
            ++sum.failed;
            if (sum.firstError.empty()) sum.firstError = a.subPath + ": " + itemErr;
            continue;
        }
        if (!dimWarn.empty()) ++sum.dimWarnings;
        bool createdBackup = false;
        if (!backupOriginalIfNeeded(a, itemErr, &createdBackup)) {
            ++sum.failed;
            if (sum.firstError.empty()) sum.firstError = a.subPath + ": " + itemErr;
            continue;
        }
        if (createdBackup) createdBackups.push_back(a.backupPath);
        const size_t batchIdx = releaseBatch.size();
        releaseBatch.emplace_back(a.rightRelPath, std::move(encoded));
        if (!a.repoOverridePath.empty()) repoBatch.emplace_back(a.repoOverridePath, batchIdx);
        ++sum.exportedOrImported;
    }

    if (!releaseBatch.empty()) {
        std::string newRev;
        if (!commitReleaseUpdates(cat.releaseRoot, releaseBatch, newRev, err)) {
            std::error_code ec;
            for (const auto& bp : createdBackups) fs::remove(bp, ec);
            sum.failed += releaseBatch.size();
            sum.exportedOrImported = 0;
            if (sum.firstError.empty()) sum.firstError = err;
            return sum;
        }
        cat.rev = newRev;
        for (const auto& [rp, batchIdx] : repoBatch) {
            std::string rerr;
            if (!writeFileAtomic(rp, releaseBatch[batchIdx].second, rerr)) {
                ++sum.failed;
                if (sum.firstError.empty()) sum.firstError = rerr;
            }
        }
    }
    return sum;
}

} // namespace loctool
