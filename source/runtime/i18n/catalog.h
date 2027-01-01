#pragma once
// Immutable v2 release manifest loader, canonical path normalization/validation,
// and SHA-256 release directory verification.
#include "api.h"
#include "../core/digest.h"
#include "../core/file_io.h"
#include "../../../vn_ingame/third_party/json.hpp"
#include <map>
#include <set>
#include <stdexcept>

namespace i18n {
using Json = nlohmann::json;

// --- Path normalization & validation ---
inline bool hexString(const std::string& s, size_t length) {
    return s.size() == length && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}
using mbaa::Digest;
using mbaa::sha256;
inline std::wstring wideAscii(std::string_view s) {
    std::wstring out;
    out.reserve(s.size());
    for (unsigned char c : s) out.push_back(static_cast<wchar_t>(c));
    return out;
}
inline void stripLeadingDotSlash(std::wstring_view& path) noexcept {
    while (path.size() >= 2 && path[0] == L'.' && (path[1] == L'/' || path[1] == L'\\'))
        path.remove_prefix(2);
}
inline bool pathStartsWithDir(std::wstring_view path, std::wstring_view normDir) noexcept {
    if (path.size() < normDir.size()) return false;
    for (size_t i = 0; i < normDir.size(); ++i) {
        wchar_t a = path[i] == L'\\' ? L'/' : path[i];
        wchar_t b = normDir[i];
        if (a == b) continue;
        if (a < 128 && b < 128) {
            if (a >= L'A' && a <= L'Z') a = static_cast<wchar_t>(a + 32);
            if (b >= L'A' && b <= L'Z') b = static_cast<wchar_t>(b + 32);
            if (a != b) return false;
        } else if (CompareStringOrdinal(&a, 1, &b, 1, TRUE) != CSTR_EQUAL) {
            return false;
        }
    }
    return true;
}
inline bool validPathSegment(std::string_view part) noexcept {
    if (part.empty() || part.back() == '.' || part.back() == ' ') return false;
    const auto dot = part.find('.');
    const auto name = dot == std::string_view::npos ? part : part.substr(0, dot);
    if (name.size() == 3) {
        if (name == "con" || name == "nul" || name == "aux" || name == "prn") return false;
    } else if (name.size() == 4) {
        if ((name.compare(0, 3, "com") == 0 || name.compare(0, 3, "lpt") == 0) &&
            name[3] >= '1' && name[3] <= '9') return false;
    }
    return true;
}
inline constexpr bool invalidPathChar(unsigned c) noexcept {
    return c < 32u || c > 126u || c == ':' || c == '*' || c == '?' || c == '"' ||
           c == '<' || c == '>' || c == '|';
}
inline bool isNormalizedPath(std::string_view s) noexcept {
    if (s.empty() || s.size() >= static_cast<size_t>(MAX_PATH) ||
        s.front() == '/' || s.back() == '/') return false;
    size_t segStart = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (invalidPathChar(c) || c == '\\' || (c >= 'A' && c <= 'Z'))
            return false;
        if (c == '/') {
            if (!validPathSegment(s.substr(segStart, i - segStart))) return false;
            segStart = i + 1;
        }
    }
    return validPathSegment(s.substr(segStart));
}
inline std::string_view normalizeInto(std::wstring_view rawPath, char (&out)[MAX_PATH],
                                      std::wstring_view gameDirectory = {},
                                      bool gameDirNormalized = false) {
    if (rawPath.empty() || rawPath.front() == L'/' || rawPath.front() == L'\\') return {};
    std::wstring_view path = rawPath;
    if (!gameDirectory.empty()) {
        std::wstring_view root = gameDirectory;
        std::wstring normRoot;
        if (!gameDirNormalized && (root.find(L'\\') != std::wstring_view::npos || root.back() != L'/')) {
            normRoot.assign(root);
            std::replace(normRoot.begin(), normRoot.end(), L'\\', L'/');
            if (normRoot.back() != L'/') normRoot += L'/';
            root = normRoot;
        }
        if (pathStartsWithDir(path, root)) path.remove_prefix(root.size());
    }
    stripLeadingDotSlash(path);
    if (path.empty() || path.front() == L'/' || path.front() == L'\\' ||
        path.back() == L'/' || path.back() == L'\\' ||
        path.size() >= static_cast<size_t>(MAX_PATH)) return {};
    size_t len = 0;
    size_t segStart = 0;
    for (const auto raw : path) {
        const wchar_t c = raw == L'\\' ? L'/' : raw;
        if (invalidPathChar(c)) return {};
        if (c == L'/') {
            if (len > 0 && out[len - 1] == '/') continue;
            if (!validPathSegment(std::string_view(out + segStart, len - segStart))) return {};
            out[len++] = '/';
            segStart = len;
        } else {
            out[len++] = static_cast<char>(c >= L'A' && c <= L'Z' ? c + 32 : c);
        }
    }
    if (!validPathSegment(std::string_view(out + segStart, len - segStart))) return {};
    out[len] = '\0';
    return std::string_view(out, len);
}
inline std::string_view normalizeAsciiInto(std::string_view rawPath, char (&out)[MAX_PATH],
                                           std::wstring_view gameDirectory = {},
                                           bool gameDirNormalized = false) {
    if (rawPath.size() < static_cast<size_t>(MAX_PATH)) {
        wchar_t wideBuf[MAX_PATH];
        for (size_t i = 0; i < rawPath.size(); ++i)
            wideBuf[i] = static_cast<wchar_t>(static_cast<unsigned char>(rawPath[i]));
        return normalizeInto(std::wstring_view(wideBuf, rawPath.size()), out, gameDirectory,
                             gameDirNormalized);
    }
    return normalizeInto(wideAscii(rawPath), out, gameDirectory, gameDirNormalized);
}
inline std::string normalize(std::wstring_view rawPath, std::wstring_view gameDirectory = {},
                             bool gameDirNormalized = false) {
    char buf[MAX_PATH];
    const auto view = normalizeInto(rawPath, buf, gameDirectory, gameDirNormalized);
    return view.empty() ? std::string{} : std::string(view);
}
inline bool stockArchive(std::string_view s) {
    return s.size() == 6 && s.substr(0,3) == "000" && s[3] >= '0' && s[3] <= '8' && s.substr(4) == ".p";
}

// --- Canonical JSON & document loading ---
using mbaa::FileHandle;
inline bool diskFileSize(HANDLE handle, uint64_t& bytes) noexcept {
    BY_HANDLE_FILE_INFORMATION info{};
    if (handle == INVALID_HANDLE_VALUE || GetFileType(handle) != FILE_TYPE_DISK ||
        !GetFileInformationByHandle(handle, &info) ||
        (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        return false;
    }
    bytes = (uint64_t(info.nFileSizeHigh) << 32) | info.nFileSizeLow;
    return true;
}
inline std::string readDocument(const std::wstring& root, const std::wstring& rel) {
    require(!root.empty() && !rel.empty(), "Missing or unsafe catalog path");
    std::string data;
    require(mbaa::readExact(root + rel, data, 128u * 1024 * 1024), "Invalid or unreadable catalog");
    return data;
}
inline void exactFields(const Json& doc, std::initializer_list<const char*> names) {
    require(doc.is_object() && doc.size() == names.size() &&
            std::all_of(names.begin(), names.end(), [&](const char* k) { return doc.contains(k); }),
            "Unexpected JSON fields");
}
inline std::string canonical(const Json& doc) { return doc.dump() + "\n"; }
inline Json parseDocument(const std::string& bytes) {
    auto doc = Json::parse(bytes);
    require(doc.at("schema").is_number_integer() && doc.at("schema") == 2 &&
            doc.at("abi").is_number_integer() && doc.at("abi") == 1, "Unsupported schema or ABI");
    require(bytes == canonical(doc), "Noncanonical JSON");
    return doc;
}

// --- Manifest model & Catalog ---
enum class Action { Stock, Override, Absent, Error };
struct FileRecord {
    std::string id, mode, lang, rel_path, sha256, encoding, font_set_id, original_entry;
    uint64_t bytes{};
    uint32_t allowedModeMask{};
    std::wstring relative, physical;
};
struct Route {
    Action action = Action::Stock;
    const FileRecord* file = nullptr;
};
template<size_t N> inline int indexOf(const char* const (&names)[N], std::string_view key) noexcept {
    for (size_t i = 0; i < N; ++i)
        if (key == names[i]) return static_cast<int>(i);
    return -1;
}
template<size_t N> inline bool known(const char* const (&names)[N], std::string_view key) noexcept {
    return indexOf(names, key) >= 0;
}
inline bool validEncodingForLang(std::string_view lang, std::string_view encoding) noexcept {
    if (encoding == "ascii-control" || encoding == "cp932" || encoding == "bitmap-stock" ||
        encoding == "utf8" || encoding == "binary") {
        return true;
    }
    if (encoding == "bitmap-zh" || encoding == "cp936-ui") return lang == "zh";
    if (encoding == "bitmap-kor" || encoding == "cp949-ui") return lang == "kor";
    if (encoding == "bitmap-rus" || encoding == "cp1251-ui") return lang == "rus";
    if (encoding == "bitmap-fra") return lang == "fra";
    if (encoding == "bitmap-spa") return lang == "spa";
    if (encoding == "cp1252-ui") return lang == "fra" || lang == "spa";
    return false;
}

class Catalog {
    static constexpr size_t kModeCount = std::size(modes);
    static constexpr size_t kLayerCount = std::size(locales) + 1; // locales + "common"
    static_assert(kModeCount <= 32);
    struct RouteEntry {
        std::string path;
        Route route;
    };
    using Table = std::vector<RouteEntry>;
    std::map<std::string, FileRecord> files;
    Table routes[kModeCount][kLayerCount];
    std::vector<std::pair<std::string_view, const FileRecord*>> byPath;
    std::vector<const FileRecord*> movies;
    Catalog() = default;
    void ingest(Json manifest) {
        exactFields(manifest, {"abi","schema","rev","stock_hashes","files","routes","locales","modes"});
        require(manifest.at("rev") == rev && manifest.at("locales") == Json(locales) &&
            manifest.at("modes") == Json(modes) && manifest.at("files").is_array() &&
            manifest.at("routes").is_object(), "Manifest identity or structure");
        const auto& hashes = manifest.at("stock_hashes");
        exactFields(hashes, {"MBAA.exe","steam_api.dll","0000.p","0001.p","0002.p","0003.p",
                            "0004.p","0005.p","0006.p","0007.p","0008.p"});
        for (const auto& value : hashes)
            require(hexString(value.get_ref<const std::string&>(), 64), "Invalid stock SHA-256");
        const auto& fileEntries = manifest.at("files");
        byPath.reserve(fileEntries.size());
        for (const auto& f : fileEntries) {
            exactFields(f, {"id","mode","lang","rel_path","bytes","sha256","encoding","font_set_id",
                            "container","original_entry","allowed_modes"});
            FileRecord record;
            f.at("id").get_to(record.id);
            f.at("mode").get_to(record.mode);
            f.at("lang").get_to(record.lang);
            f.at("rel_path").get_to(record.rel_path);
            f.at("sha256").get_to(record.sha256);
            f.at("encoding").get_to(record.encoding);
            f.at("font_set_id").get_to(record.font_set_id);
            const auto& container = f.at("container").get_ref<const std::string&>();
            f.at("original_entry").get_to(record.original_entry);
            char normBuf[MAX_PATH];
            const bool originalEntryValid =
                record.original_entry.empty() ||
                !normalizeAsciiInto(record.original_entry, normBuf).empty();
            require((container.empty() || (stockArchive(container) && !record.original_entry.empty())) &&
                    originalEntryValid &&
                    validEncodingForLang(record.lang, record.encoding),
                    "Invalid origin or encoding");
            const int modeIdx = indexOf(modes, record.mode);
            require(f.at("bytes").is_number_unsigned() && hexString(record.sha256, 64) &&
                !record.id.empty() && modeIdx >= 0 &&
                layerIndex(record.lang) >= 0 &&
                f.at("allowed_modes").is_array(), "Invalid file metadata");
            record.bytes = f.at("bytes").get<uint64_t>();
            for (const auto& consumer : f.at("allowed_modes")) {
                const auto& mode = consumer.get_ref<const std::string&>();
                const int consumerIdx = indexOf(modes, mode);
                const uint32_t bit = consumerIdx >= 0 ? (1u << static_cast<unsigned>(consumerIdx)) : 0u;
                require(consumerIdx >= 0 && !(record.allowedModeMask & bit),
                        "Invalid file consumer");
                record.allowedModeMask |= bit;
            }
            char prefixBuf[32];
            const size_t langLen = record.lang.size();
            const size_t modeLen = record.mode.size();
            const size_t prefixLen = langLen + modeLen + 2;
            require(prefixLen <= sizeof(prefixBuf), "Invalid file metadata");
            memcpy(prefixBuf, record.lang.data(), langLen);
            prefixBuf[langLen] = '/';
            memcpy(prefixBuf + langLen + 1, record.mode.data(), modeLen);
            prefixBuf[langLen + 1 + modeLen] = '/';
            const std::string_view prefix(prefixBuf, prefixLen);
            const std::string_view relView(record.rel_path);
            const bool relOk = isNormalizedPath(relView);
            const bool idOk = record.id == record.rel_path ? relOk : isNormalizedPath(record.id);
            require((record.allowedModeMask & (1u << static_cast<unsigned>(modeIdx))) != 0 && idOk &&
                    std::string_view(record.id).compare(0, prefix.size(), prefix) == 0 &&
                    (files.empty() || files.rbegin()->first < record.id) &&
                    relOk && relView.compare(0, prefix.size(), prefix) == 0 &&
                    relView.substr(relView.size() - 2) != ".p",
                    "Invalid or duplicate output path");
            // Single-pass scan over directory segments after "<lang>/<mode>/" rejects nested layers.
            for (size_t segStart = prefix.size(), slash = relView.find('/', segStart);
                 slash != std::string_view::npos;
                 segStart = slash + 1, slash = relView.find('/', segStart)) {
                require(layerIndex(relView.substr(segStart, slash - segStart)) < 0,
                        "Nested language directory");
            }
            record.relative.reserve(release.size() + relView.size());
            record.relative.assign(release);
            for (unsigned char c : relView) record.relative.push_back(static_cast<wchar_t>(c));
            record.physical.reserve(gameDirectory.size() + record.relative.size());
            record.physical.assign(gameDirectory);
            record.physical.append(record.relative);
            std::string id = record.id;
            const auto it = files.emplace_hint(files.end(), std::move(id), std::move(record));
            const auto& stored = it->second;
            byPath.emplace_back(stored.rel_path, &stored);
        }
        std::sort(byPath.begin(), byPath.end(), [](const auto& a, const auto& b) noexcept {
            return a.first < b.first;
        });
        for (size_t i = 1; i < byPath.size(); ++i) {
            require(byPath[i - 1].first != byPath[i].first, "Invalid or duplicate output path");
        }
        // Only the four independent release openings join the original movie.
        // Look them up in this snapshot so future media extras stay opt-in.
        for (const auto path : {"common/base/movie/muji_op.mpg", "common/base/movie/mbac_ps2_op.mpg",
                                "common/base/movie/mbac_op.mpg", "common/base/movie/mbaa_op.mpg"}) {
            if (const auto* record = listed(path); record && record->physical.size() < MAX_PATH)
                movies.push_back(record);
        }
        std::string_view prevDir;
        for (const auto& entry : byPath) {
            const std::string_view path = entry.first;
            const size_t lastSlash = path.rfind('/');
            if (lastSlash == std::string_view::npos) continue;
            const std::string_view dir = path.substr(0, lastSlash);
            if (dir == prevDir) continue;
            prevDir = dir;
            for (size_t pos = dir.find('/');; pos = dir.find('/', pos + 1)) {
                const std::string_view prefix = pos == std::string_view::npos ? dir : dir.substr(0, pos);
                require(!listed(prefix), "File/directory collision");
                if (pos == std::string_view::npos) break;
            }
        }
        for (auto& m : manifest.at("routes").items()) {
            const int mi = indexOf(modes, m.key());
            require(mi >= 0 && m.value().is_object(), "Invalid route mode");
            for (auto& l : m.value().items()) {
                const int li = layerIndex(l.key());
                require(li >= 0 && l.value().is_object(), "Invalid route locale");
                auto& table = routes[mi][li];
                table.reserve(l.value().size());
                for (auto& entry : l.value().items()) {
                    auto& r = entry.value();
                    const auto& path = entry.key();
                    require(!stockArchive(path) && isNormalizedPath(path),
                            "Invalid virtual path");
                    const auto& action = r.at("action").get_ref<const std::string&>();
                    // catalog.py expands shorthand stock/absent before hashing the revision.
                    if (r.size() == 1 && (action == "stock" || action == "absent")) {
                        r["file_id"] = "";
                        r["rel_path"] = "";
                    }
                    exactFields(r, {"action","file_id","rel_path"});
                    Route route;
                    if (action == "override") {
                        const auto& file = files.at(r.at("file_id").get_ref<const std::string&>());
                        require(file.rel_path == r.at("rel_path") && file.lang == l.key() &&
                            (file.allowedModeMask & (1u << static_cast<unsigned>(mi))) != 0,
                            "Invalid route target");
                        route = {Action::Override, &file};
                    } else {
                        require((action == "stock" || action == "absent") &&
                                r.at("file_id") == "" && r.at("rel_path") == "", "Invalid passthrough");
                        if (action == "absent") route.action = Action::Absent;
                    }
                    table.push_back({path, route});
                }
            }
        }
        manifest.erase("rev");
        require(sha256(canonical(manifest)).substr(0, 20) == rev, "Manifest revision mismatch");
    }
    void verifyDirectory(const std::wstring& folder, const std::vector<std::wstring_view>& listed,
                         unsigned depth = 0) const {
        require(depth < 32, "Release directory nested too deeply");
        WIN32_FIND_DATAW entry{};
        struct Directory {
            HANDLE h;
            ~Directory() { if (h != INVALID_HANDLE_VALUE) FindClose(h); }
        } dir{FindFirstFileW((gameDirectory + folder + L"*").c_str(), &entry)};
        require(dir.h != INVALID_HANDLE_VALUE, "Unreadable release directory");
        do {
            if (!wcscmp(entry.cFileName,L".") || !wcscmp(entry.cFileName,L"..")) continue;
            auto relative = folder + entry.cFileName;
            if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) verifyDirectory(relative + L"/", listed, depth + 1);
            else require(std::binary_search(listed.begin(), listed.end(), std::wstring_view(relative)),
                         "Unlisted file in release");
        } while (FindNextFileW(dir.h, &entry));
        require(GetLastError() == ERROR_NO_MORE_FILES, "Release directory enumeration failed");
    }
    void verifyFiles() const {
        const std::wstring manifestRel = release + L"manifest.json";
        std::vector<std::wstring_view> listed;
        listed.reserve(files.size() + 1);
        listed.push_back(manifestRel);
        for (const auto& pair : files) listed.push_back(pair.second.relative);
        std::sort(listed.begin(), listed.end());
        verifyDirectory(release, listed);
        struct AlgProvider {
            BCRYPT_ALG_HANDLE handle{};
            AlgProvider() {
                require(BCryptOpenAlgorithmProvider(&handle, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0,
                        "SHA provider");
            }
            ~AlgProvider() { if (handle) BCryptCloseAlgorithmProvider(handle, 0); }
            AlgProvider(const AlgProvider&) = delete;
            AlgProvider& operator=(const AlgProvider&) = delete;
        } shaProvider;
        std::vector<char> block(256*1024);
        for (const auto& entry : files) {
            const auto& record = entry.second;
            FileHandle handle{CreateFileW(record.physical.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
            uint64_t fileBytes = 0;
            require(diskFileSize(handle.value, fileBytes), "Unsafe or missing release file");
            require(fileBytes == record.bytes, "Incorrect file length");
            Digest digest(shaProvider.handle);
            digest.stream(handle.value, block.data(), DWORD(block.size()));
            if (digest.finish() != record.sha256) throw std::runtime_error("File SHA-256 mismatch: " + record.id);
        }
    }
public:
    static constexpr int kBaseMode = 0;
    static constexpr int kCommonLayer = static_cast<int>(std::size(locales));
    static int layerIndex(std::string_view lang) noexcept {
        if (lang == "common") return kCommonLayer;
        return indexOf(locales, lang);
    }
    std::wstring gameDirectory, normalizedGameDir, release;
    std::string rev;
    const FileRecord* listed(std::string_view relative) const noexcept {
        const auto it = std::lower_bound(byPath.begin(), byPath.end(), relative,
            [](const auto& entry, std::string_view key) noexcept {
                return entry.first < key;
            });
        return it != byPath.end() && it->first == relative ? it->second : nullptr;
    }
    const auto& records() const { return files; }
    const auto& opMovies() const { return movies; }
    Catalog(const Catalog&) = delete;
    Catalog& operator=(const Catalog&) = delete;
    static std::shared_ptr<const Catalog> load(std::wstring gameRoot, std::string& error, bool stage = false) {
        try {
            error.clear();
            require(!gameRoot.empty(), "Empty game root");
            if (gameRoot.back() != L'\\' && gameRoot.back() != L'/') gameRoot += L'\\';
            const std::wstring prefix = stage ? L"" : L"MBAACC_CN/";
            const auto a = parseDocument(readDocument(gameRoot, prefix + L"active.json"));
            exactFields(a, {"schema","abi","rev","manifest","manifest_sha256"});
            const auto id = a.at("rev").get<std::string>();
            require(hexString(id, 20) && a.at("manifest") == "releases/" + id + "/manifest.json",
                    "Invalid release pointer");
            std::shared_ptr<Catalog> result(new Catalog);
            result->gameDirectory = gameRoot;
            result->normalizedGameDir = gameRoot;
            std::replace(result->normalizedGameDir.begin(), result->normalizedGameDir.end(), L'\\', L'/');
            result->rev = id;
            result->release = prefix + L"releases/" + wideAscii(id) + L"/";
            const auto data = readDocument(gameRoot, result->release + L"manifest.json");
            require(a.at("manifest_sha256") == sha256(data), "Manifest SHA-256 mismatch");
            result->ingest(parseDocument(data));
            result->verifyFiles();
            return result;
        } catch (const std::exception& ex) { error = ex.what(); return {}; }
    }
    const Route* findIndexed(int modeIndex, int layer, std::string_view path) const noexcept {
        if (modeIndex < 0 || modeIndex >= static_cast<int>(kModeCount) ||
            layer < 0 || layer >= static_cast<int>(kLayerCount)) return nullptr;
        const auto& table = routes[modeIndex][layer];
        if (table.empty()) return nullptr;
        const auto it = std::lower_bound(table.begin(), table.end(), path,
            [](const RouteEntry& entry, std::string_view key) noexcept {
                return std::string_view(entry.path) < key;
            });
        return it != table.end() && std::string_view(it->path) == path ? &it->route : nullptr;
    }
    const Route* find(std::string_view mode, std::string_view lang, std::string_view path) const {
        return findIndexed(indexOf(modes, mode), layerIndex(lang), path);
    }
};
static_assert(std::string_view(modes[Catalog::kBaseMode]) == "base");
} // namespace i18n
