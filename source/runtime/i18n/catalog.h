#pragma once
#include "api.h"
#include "../../../vn_ingame/third_party/json.hpp"
#include <bcrypt.h>
#include <map>
#include <set>
#include <stdexcept>
#pragma comment(lib, "bcrypt.lib")

namespace i18n {
using Json = nlohmann::json;
inline void require(bool ok, const char* what) {
    if (!ok) throw std::runtime_error(what);
}
inline bool hexString(const std::string& s, size_t length) {
    return s.size() == length && s.find_first_not_of("0123456789abcdef") == std::string::npos;
}
class Digest {
    BCRYPT_ALG_HANDLE ownedAlg{};
    BCRYPT_HASH_HANDLE hash{};
public:
    explicit Digest(BCRYPT_ALG_HANDLE sharedAlg = nullptr) {
        BCRYPT_ALG_HANDLE alg = sharedAlg;
        if (!alg) {
            require(BCryptOpenAlgorithmProvider(&ownedAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0,
                    "SHA provider");
            alg = ownedAlg;
        }
        const auto status = BCryptCreateHash(alg, &hash, nullptr, 0, nullptr, 0, 0);
        if (status < 0) {
            if (ownedAlg) {
                BCryptCloseAlgorithmProvider(ownedAlg, 0);
                ownedAlg = nullptr;
            }
            throw std::runtime_error("SHA-256 init");
        }
    }
    Digest(const Digest&) = delete;
    Digest& operator=(const Digest&) = delete;
    ~Digest() {
        // Canonical CNG order: destroy child hash handle before closing parent algorithm provider.
        if (hash) BCryptDestroyHash(hash);
        if (ownedAlg) BCryptCloseAlgorithmProvider(ownedAlg, 0);
    }
    void add(const char* data, ULONG length) {
        require(BCryptHashData(hash, reinterpret_cast<PUCHAR>(const_cast<char*>(data)), length, 0) >= 0,
                "SHA-256 update");
    }
    std::string finish() {
        BYTE bytes[32]{};
        require(BCryptFinishHash(hash, bytes, sizeof(bytes), 0) >= 0, "SHA-256 finish");
        constexpr char digits[] = "0123456789abcdef";
        std::string result;
        result.reserve(64);
        for (auto b : bytes) {
            result += digits[b >> 4];
            result += digits[b & 15];
        }
        return result;
    }
};
inline std::string sha256(const std::string& data) {
    Digest digest;
    digest.add(data.data(), static_cast<ULONG>(data.size()));
    return digest.finish();
}
inline std::wstring wideAscii(std::string_view s) { return {s.begin(), s.end()}; }
inline std::string normalize(std::wstring_view rawPath, std::wstring_view gameDirectory = {},
                             bool gameDirNormalized = false) {
    if (rawPath.empty()) return {};
    wchar_t stackBuf[MAX_PATH * 2];
    std::wstring heapPath;
    wchar_t* data = stackBuf;
    const size_t rawLen = rawPath.size();
    if (rawLen > _countof(stackBuf)) {
        heapPath.assign(rawPath);
        data = heapPath.data();
    } else {
        wmemcpy(stackBuf, rawPath.data(), rawLen);
    }
    for (size_t i = 0; i < rawLen; ++i)
        if (data[i] == L'\\') data[i] = L'/';
    std::wstring_view path(data, rawLen);
    if (path.front() == L'/') return {};
    if (!gameDirectory.empty()) {
        std::wstring_view root = gameDirectory;
        std::wstring normRoot;
        if (!gameDirNormalized && (root.find(L'\\') != std::wstring_view::npos || root.back() != L'/')) {
            normRoot.assign(root);
            std::replace(normRoot.begin(), normRoot.end(), L'\\', L'/');
            if (normRoot.back() != L'/') normRoot += L'/';
            root = normRoot;
        }
        const auto n = static_cast<int>(root.size());
        if (path.size() >= root.size() &&
            CompareStringOrdinal(path.data(), n, root.data(), n, TRUE) == CSTR_EQUAL)
            path.remove_prefix(root.size());
    }
    while (path.size() >= 2 && path[0] == L'.' && path[1] == L'/') path.remove_prefix(2);
    if (path.empty() || path.front() == L'/' || path.back() == L'/' || path.size() >= MAX_PATH) return {};
    std::string result;
    result.reserve(path.size());
    for (const auto c : path) {
        if (c < 32 || c > 126 || c == L':' || c == L'*' || c == L'?' || c == L'"' ||
            c == L'<' || c == L'>' || c == L'|') return {};
        if (c == L'/' && !result.empty() && result.back() == '/') continue;
        result += static_cast<char>(c >= L'A' && c <= L'Z' ? c + 32 : c);
    }
    const std::string_view view(result);
    for (size_t pos = 0; pos < view.size();) {
        const auto end = view.find('/', pos);
        const auto part = end == std::string_view::npos ? view.substr(pos) : view.substr(pos, end - pos);
        if (part.empty() || part.back() == '.' || part.back() == ' ') return {};
        const auto dot = part.find('.');
        const auto name = dot == std::string_view::npos ? part : part.substr(0, dot);
        if (name == "con" || name == "nul" || name == "aux" || name == "prn" ||
            (name.size() == 4 && (name.substr(0, 3) == "com" || name.substr(0, 3) == "lpt")
             && name[3] >= '1' && name[3] <= '9')) return {};
        if (end == std::string_view::npos) break;
        pos = end + 1;
    }
    return result;
}
inline bool stockArchive(std::string_view s) {
    return s.size() == 6 && s.substr(0,3) == "000" && s[3] >= '0' && s[3] <= '8' && s.substr(4) == ".p";
}

inline bool regularFile(const std::wstring& root, const std::wstring& rel) {
    // Check every component below the trusted game root, including MBAACC_CN.
    const size_t rootLen = root.size(), relLen = rel.size();
    wchar_t stackBuf[MAX_PATH * 2];
    std::wstring heapBuf;
    wchar_t* buf = stackBuf;
    if (rootLen + relLen + 1 > _countof(stackBuf)) {
        heapBuf.resize(rootLen + relLen);
        buf = heapBuf.data();
    }
    wmemcpy(buf, root.data(), rootLen);
    wmemcpy(buf + rootLen, rel.data(), relLen);
    buf[rootLen + relLen] = L'\0';
    for (size_t i = 0; ; ++i) {
        i = rel.find_first_of(L"/\\", i);
        const size_t cut = (i == std::wstring::npos) ? (rootLen + relLen) : (rootLen + i);
        const wchar_t saved = buf[cut];
        buf[cut] = L'\0';
        const DWORD attributes = GetFileAttributesW(buf);
        buf[cut] = saved;
        if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
        if (i == std::wstring::npos) return !(attributes & FILE_ATTRIBUTE_DIRECTORY);
        if (!(attributes & FILE_ATTRIBUTE_DIRECTORY)) return false;
    }
}
struct FileHandle {
    HANDLE value;
    ~FileHandle() { if (value != INVALID_HANDLE_VALUE) CloseHandle(value); }
};
inline std::string readDocument(const std::wstring& root, const std::wstring& rel) {
    require(regularFile(root, rel), "Missing or unsafe catalog path");
    FileHandle file{CreateFileW((root + rel).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
    LARGE_INTEGER bytes{};
    require(GetFileSizeEx(file.value, &bytes) && bytes.QuadPart > 0 &&
            bytes.QuadPart <= 128 * 1024 * 1024, "Invalid catalog size");
    std::string data(bytes.LowPart, '\0');
    DWORD read = 0;
    require(ReadFile(file.value, data.data(), bytes.LowPart, &read, nullptr) &&
            read == bytes.LowPart, "Short catalog read");
    return data;
}
inline void exactFields(const Json& doc, std::initializer_list<const char*> names) {
    require(doc.is_object() && doc.size() == names.size() &&
            std::all_of(names.begin(), names.end(), [&](const char* k) { return doc.contains(k); }),
            "Unexpected JSON fields");
}
inline std::string canonical(const Json& doc) { return doc.dump() + "\n"; }
inline Json parseDocument(const std::string& bytes) {
    std::vector<std::set<std::string>> keys;
    auto doc = Json::parse(bytes, [&](int, Json::parse_event_t event, Json& value) {
        if (event == Json::parse_event_t::object_start) keys.emplace_back();
        if (event == Json::parse_event_t::key)
            require(keys.back().insert(value.get<std::string>()).second, "Duplicate JSON key");
        if (event == Json::parse_event_t::object_end) keys.pop_back();
        return true;
    });
    require(doc.at("schema").is_number_integer() && doc.at("schema") == 2 &&
            doc.at("abi").is_number_integer() && doc.at("abi") == 1, "Unsupported schema or ABI");
    require(bytes == canonical(doc), "Noncanonical JSON");
    return doc;
}
enum class Action { Stock, Override, Absent, Error };
struct FileRecord {
    std::string id, mode, lang, rel_path, sha256, encoding, font_set_id, original_entry;
    uint64_t bytes{};
    std::set<std::string, std::less<>> allowed_modes;
    std::wstring relative, physical;
};
struct Route {
    Action action = Action::Stock;
    const FileRecord* file = nullptr;
};
template<size_t N> inline bool known(const char* const (&names)[N], std::string_view key) {
    return std::find(std::begin(names), std::end(names), key) != std::end(names);
}

class Catalog {
    using Table = std::map<std::string, Route, std::less<>>;
    std::map<std::string, FileRecord> files;
    std::map<std::string, std::map<std::string, Table, std::less<>>, std::less<>> routes;
    std::map<std::string, const FileRecord*, std::less<>> byPath;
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
        for (auto& value : hashes) require(hexString(value.get<std::string>(), 64), "Invalid stock SHA-256");
        std::set<std::string> paths;
        constexpr const char* encodings[] = {"ascii-control","cp932","cp936-ui","bitmap-stock",
                                             "bitmap-zh","utf8","binary"};
        for (const auto& f : manifest.at("files")) {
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
            const auto container = f.at("container").get<std::string>();
            f.at("original_entry").get_to(record.original_entry);
            require((container.empty() || (stockArchive(container) && !record.original_entry.empty())) &&
                    (record.original_entry.empty() || !normalize(wideAscii(record.original_entry)).empty()) &&
                    known(encodings, record.encoding) && (record.lang == "zh" ||
                    (record.encoding != "bitmap-zh" && record.encoding != "cp936-ui")), "Invalid origin or encoding");
            require(f.at("bytes").is_number_unsigned() && hexString(record.sha256, 64) &&
                !record.id.empty() && known(modes, record.mode) &&
                (record.lang == "common" || known(locales, record.lang)) &&
                f.at("allowed_modes").is_array(), "Invalid file metadata");
            record.bytes = f.at("bytes").get<uint64_t>();
            for (const auto& consumer : f.at("allowed_modes")) {
                const auto mode = consumer.get<std::string>();
                require(known(modes, mode) && record.allowed_modes.insert(mode).second, "Invalid file consumer");
            }
            const auto path = normalize(wideAscii(record.rel_path));
            const auto prefix = record.lang + "/" + record.mode + "/";
            require(record.allowed_modes.count(record.mode) && record.id == normalize(wideAscii(record.id)) &&
                    record.id.find(prefix) == 0 && (files.empty() || files.rbegin()->first < record.id) &&
                    path == record.rel_path && path.find(prefix) == 0 && path.substr(path.size()-2) != ".p" &&
                    paths.insert(path).second, "Invalid or duplicate output path");
            for (const auto* layer : {"jpn","eng","zh","common"})
                require(path.find(std::string("/") + layer + "/", prefix.size()-1) == std::string::npos,
                        "Nested language directory");
            record.relative = release + wideAscii(record.rel_path);
            record.physical = gameDirectory + record.relative;
            const auto id = record.id;
            require(files.emplace(id, std::move(record)).second, "Duplicate file id");
        }
        // Map nodes are stable for the life of the catalog. Preserve the original ID order.
        for (const auto& entry : files) {
            const auto& record = entry.second;
            const auto& path = record.rel_path;
            byPath.emplace(path, &record);
            if (path.compare(0, 18, "common/base/movie/") || record.physical.size() >= MAX_PATH) continue;
            const auto dot = path.rfind('.');
            if (dot == std::string::npos) continue;
            const auto ext = std::string_view(path).substr(dot + 1);
            if (ext == "mpeg" || ext == "mpg" || ext == "wmv" || ext == "avi") movies.push_back(&record);
        }
        for (const auto& path : paths)
            for (size_t pos = path.find('/'); pos != std::string::npos; pos = path.find('/', pos+1))
                require(!paths.count(path.substr(0, pos)), "File/directory collision");
        for (auto& m : manifest.at("routes").items()) {
            require(known(modes, m.key()) && m.value().is_object(), "Invalid route mode");
            for (auto& l : m.value().items()) {
                require((known(locales,l.key()) || l.key() == "common") && l.value().is_object(),
                        "Invalid route locale");
                auto& table = routes[m.key()][l.key()];
                for (auto& entry : l.value().items()) {
                    auto& r = entry.value();
                    const auto& path = entry.key();
                    require(!path.empty() && !stockArchive(path) && normalize(wideAscii(path)) == path,
                            "Invalid virtual path");
                    const auto action = r.at("action").get<std::string>();
                    // catalog.py expands shorthand stock/absent before hashing the revision.
                    if (r.size() == 1 && (action == "stock" || action == "absent")) {
                        r["file_id"] = "";
                        r["rel_path"] = "";
                    }
                    exactFields(r, {"action","file_id","rel_path"});
                    Route route;
                    if (action == "override") {
                        const auto& file = files.at(r.at("file_id").get<std::string>());
                        require(file.rel_path == r.at("rel_path") && file.lang == l.key() &&
                            file.allowed_modes.count(m.key()), "Invalid route target");
                        route = {Action::Override, &file};
                    } else {
                        require((action == "stock" || action == "absent") &&
                                r.at("file_id") == "" && r.at("rel_path") == "", "Invalid passthrough");
                        if (action == "absent") route.action = Action::Absent;
                    }
                    table.emplace(path, route);
                }
            }
        }
        manifest.erase("rev");
        require(sha256(canonical(manifest)).substr(0, 20) == rev, "Manifest revision mismatch");
    }
    void verifyDirectory(const std::wstring& folder, const std::set<std::wstring>& listed) const {
        WIN32_FIND_DATAW entry{};
        struct Directory {
            HANDLE h;
            ~Directory() { if (h != INVALID_HANDLE_VALUE) FindClose(h); }
        } dir{FindFirstFileW((gameDirectory + folder + L"*").c_str(), &entry)};
        require(dir.h != INVALID_HANDLE_VALUE, "Unreadable release directory");
        do {
            if (!wcscmp(entry.cFileName,L".") || !wcscmp(entry.cFileName,L"..")) continue;
            require(!(entry.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT), "Reparse point in release");
            auto relative = folder + entry.cFileName;
            if (entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) verifyDirectory(relative + L"/", listed);
            else require(listed.count(relative) != 0, "Unlisted file in release");
        } while (FindNextFileW(dir.h, &entry));
        require(GetLastError() == ERROR_NO_MORE_FILES, "Release directory enumeration failed");
    }
    void verifyFiles() const {
        std::set<std::wstring> listed{release + L"manifest.json"};
        for (const auto& pair : files) listed.insert(pair.second.relative);
        verifyDirectory(release,listed);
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
            require(regularFile(gameDirectory, record.relative), "Unsafe or missing release file");
            FileHandle handle{CreateFileW(record.physical.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                                         OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr)};
            LARGE_INTEGER bytes{};
            require(GetFileSizeEx(handle.value, &bytes) && uint64_t(bytes.QuadPart) == record.bytes,
                    "Incorrect file length");
            Digest digest(shaProvider.handle);
            DWORD n = 0;
            do {
                require(ReadFile(handle.value, block.data(), DWORD(block.size()), &n, nullptr), "Read failed");
                if (n) digest.add(block.data(), n);
            } while (n);
            if (digest.finish() != record.sha256) throw std::runtime_error("File SHA-256 mismatch: " + record.id);
        }
    }
public:
    std::wstring gameDirectory, normalizedGameDir, release;
    std::string rev;
    const FileRecord* listed(std::string_view relative) const {
        const auto it = byPath.find(relative);
        return it == byPath.end() ? nullptr : it->second;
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
            if (result->normalizedGameDir.back() != L'/') result->normalizedGameDir += L'/';
            result->rev = id;
            result->release = prefix + L"releases/" + wideAscii(id) + L"/";
            const auto data = readDocument(gameRoot, result->release + L"manifest.json");
            require(a.at("manifest_sha256") == sha256(data), "Manifest SHA-256 mismatch");
            result->ingest(parseDocument(data));
            result->verifyFiles();
            return result;
        } catch (const std::exception& ex) { error = ex.what(); return {}; }
    }
    const Route* find(std::string_view mode, std::string_view lang, std::string_view path) const {
        const auto m = routes.find(mode);
        if (m == routes.end()) return nullptr;
        const auto l = m->second.find(lang);
        if (l == m->second.end()) return nullptr;
        const auto it = l->second.find(path);
        return it == l->second.end() ? nullptr : &it->second;
    }
};
} // namespace i18n
