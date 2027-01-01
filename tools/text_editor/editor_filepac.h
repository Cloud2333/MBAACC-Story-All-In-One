#pragma once

// Read-only FilePacHeaderA (.p) stock archive reader and cached multi-pack pool.

#include "editor_utf8.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <limits>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace loctool {

// --- FilePac (.p) archive reader ---

// Pure C++ reader for Steam MBAACC FilePacHeaderA (.p) archives (mirrors source/patch/filepac.py).
class FilePacArchive {
public:
    struct Entry {
        uint64_t offset = 0;
        uint32_t size = 0;
    };

    bool open(const fs::path& p) {
        path_ = p;
        entries_.clear();
        std::ifstream in(p, std::ios::binary);
        if (!in) return false;

        in.seekg(0, std::ios::end);
        const auto endPos = in.tellg();
        if (endPos < 52) return false;
        const uint64_t fileSize = static_cast<uint64_t>(endPos);
        in.seekg(0, std::ios::beg);

        uint8_t hdr[52]{};
        if (!in.read(reinterpret_cast<char*>(hdr), 52)) return false;
        if (std::memcmp(hdr, "FilePacHeaderA\0\0", 16) != 0) return false;

        auto rd32 = [](const uint8_t* b) -> uint32_t {
            return static_cast<uint32_t>(b[0]) | (static_cast<uint32_t>(b[1]) << 8) |
                   (static_cast<uint32_t>(b[2]) << 16) | (static_cast<uint32_t>(b[3]) << 24);
        };
        uint32_t version = rd32(hdr + 16);
        seed_ = rd32(hdr + 20);
        uint32_t body = rd32(hdr + 24);
        uint32_t bodySize = rd32(hdr + 28);
        uint32_t folders = rd32(hdr + 32);
        uint32_t files = rd32(hdr + 36);
        step_ = rd32(hdr + 44);
        window_ = rd32(hdr + 48);

        const uint64_t folderBytes = static_cast<uint64_t>(folders) * 268ULL;
        const uint64_t fileBytes = static_cast<uint64_t>(files) * 44ULL;
        const uint64_t expectedBody = 52ULL + folderBytes + fileBytes;
        const uint64_t maxAlloc = static_cast<uint64_t>((std::numeric_limits<size_t>::max)());
        const uint64_t maxRead = static_cast<uint64_t>((std::numeric_limits<std::streamsize>::max)());
        if (version != 1 || expectedBody != static_cast<uint64_t>(body) ||
            static_cast<uint64_t>(body) + static_cast<uint64_t>(bodySize) != fileSize ||
            window_ == 0 ||
            folderBytes > maxAlloc || fileBytes > maxAlloc ||
            folderBytes > maxRead || fileBytes > maxRead) {
            return false;
        }

        std::vector<uint8_t> folderRaw(static_cast<size_t>(folderBytes));
        std::vector<uint8_t> fileRaw(static_cast<size_t>(fileBytes));
        if (!folderRaw.empty() && !in.read(reinterpret_cast<char*>(folderRaw.data()), static_cast<std::streamsize>(folderRaw.size())))
            return false;
        if (!fileRaw.empty() && !in.read(reinterpret_cast<char*>(fileRaw.data()), static_cast<std::streamsize>(fileRaw.size())))
            return false;

        struct DirRec { uint32_t start; std::string name; };
        std::vector<DirRec> populated;
        for (uint32_t i = 0; i < folders; ++i) {
            const uint8_t* rec = folderRaw.data() + static_cast<size_t>(i) * 268;
            uint32_t start = rd32(rec + 4);
            uint32_t count = rd32(rec + 8);
            if (count == 0) continue;
            std::string name = unpackName(rec + 12, 256, count);
            for (char& c : name) if (c == '\\') c = '/';
            while (!name.empty() && name.back() == '/') name.pop_back();
            populated.push_back({start, std::move(name)});
        }
        if (populated.empty()) populated.push_back({0, "."});
        populated.push_back({files, ""});

        struct FileRec { uint32_t offset; uint32_t size; std::string name; };
        std::vector<FileRec> fileTable;
        fileTable.reserve(files);
        for (uint32_t i = 0; i < files; ++i) {
            const uint8_t* rec = fileRaw.data() + static_cast<size_t>(i) * 44;
            uint32_t off = rd32(rec + 0);
            uint32_t sz = rd32(rec + 8);
            if (static_cast<uint64_t>(off) + static_cast<uint64_t>(sz) > static_cast<uint64_t>(bodySize)) return false;
            fileTable.push_back({off, sz, unpackName(rec + 12, 32, sz)});
        }

        entries_.reserve(files);
        for (size_t di = 0; di + 1 < populated.size(); ++di) {
            uint32_t start = populated[di].start;
            uint32_t stop = populated[di + 1].start;
            const std::string& folder = populated[di].name;
            for (uint32_t fi = start; fi < stop && fi < files; ++fi) {
                std::string full;
                if (folder.empty() || folder == ".") full = fileTable[fi].name;
                else full = folder + "/" + fileTable[fi].name;
                std::string key = normalizeKey(full);
                entries_[key] = {static_cast<uint64_t>(body) + fileTable[fi].offset, fileTable[fi].size};
            }
        }
        return true;
    }

    bool readEntry(std::string_view virtualPath, std::string& outBytes) const {
        std::string k = normalizeKey(virtualPath);
        auto it = entries_.find(k);
        if (it == entries_.end()) return false;
        std::ifstream in(path_, std::ios::binary);
        if (!in) return false;
        in.seekg(static_cast<std::streamoff>(it->second.offset), std::ios::beg);
        if (!in) return false;
        outBytes.resize(it->second.size);
        if (it->second.size > 0 && !in.read(outBytes.data(), static_cast<std::streamsize>(it->second.size))) {
            outBytes.clear();
            return false;
        }
        cryptPayload(reinterpret_cast<uint8_t*>(outBytes.data()), outBytes.size());
        return true;
    }

private:
    fs::path path_;
    uint32_t seed_ = 0;
    uint32_t step_ = 1;
    uint32_t window_ = 0;
    std::unordered_map<std::string, Entry> entries_;

    static std::string normalizeKey(std::string_view p) {
        std::string s;
        s.reserve(p.size());
        for (char c : p) {
            if (c == '\\') c = '/';
            else if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
            if (c == '/' && !s.empty() && s.back() == '/') continue;
            s.push_back(c);
        }
        while (s.size() >= 2 && s[0] == '.' && s[1] == '/') s.erase(0, 2);
        while (!s.empty() && s.front() == '/') s.erase(0, 1);
        return s;
    }

    void xorRegion(uint8_t* data, size_t n, uint32_t stepVal) const {
        uint8_t s[4] = {
            static_cast<uint8_t>(seed_ & 0xFFu),
            static_cast<uint8_t>((seed_ >> 8) & 0xFFu),
            static_cast<uint8_t>((seed_ >> 16) & 0xFFu),
            static_cast<uint8_t>((seed_ >> 24) & 0xFFu)
        };
        uint8_t st = static_cast<uint8_t>(stepVal & 0xFFu);
        if (st == 0) st = 1;
        for (size_t i = 0; i < n; ++i) {
            uint8_t block = static_cast<uint8_t>((i >> 2) & 0xFFu);
            uint8_t inc = static_cast<uint8_t>((block * st) & 0xFFu);
            data[i] ^= static_cast<uint8_t>((s[i & 3u] + inc) & 0xFFu);
        }
    }

    std::string unpackName(const uint8_t* raw, size_t maxLen, uint32_t sizeStep) const {
        uint8_t data[256];
        const size_t n = (std::min)(maxLen, sizeof(data));
        std::memcpy(data, raw, n);
        xorRegion(data, n, sizeStep);
        size_t len = 0;
        while (len < n && data[len] != 0) ++len;
        if (len == 0) return {};
        // Convert CP932 name to UTF-8
        int wlen = MultiByteToWideChar(932, 0, reinterpret_cast<const char*>(data), static_cast<int>(len), nullptr, 0);
        if (wlen <= 0) return std::string(reinterpret_cast<const char*>(data), len);
        std::wstring ws(static_cast<size_t>(wlen), L'\0');
        MultiByteToWideChar(932, 0, reinterpret_cast<const char*>(data), static_cast<int>(len), ws.data(), wlen);
        return toUtf8(ws);
    }

    void cryptPayload(uint8_t* data, size_t n) const {
        if (n == 0) return;
        size_t lead = (std::min)(n, size_t{window_});
        xorRegion(data, lead, step_);
        if (static_cast<uint64_t>(n) >= static_cast<uint64_t>(window_) * 2ULL) {
            xorRegion(data + (n - window_), window_, step_);
        }
    }
};

// --- Lazy cached stock .p archive pool ---

class StockPackPool {
public:
    void setGameDir(const fs::path& dir) {
        if (_wcsicmp(gameDir_.c_str(), dir.c_str()) == 0) return;
        gameDir_ = dir;
        packs_.clear();
    }

    bool readFromContainer(const std::string& containerName, std::string_view entryPath, std::string& outBytes) {
        if (gameDir_.empty() || containerName.empty() || entryPath.empty()) return false;
        auto* pac = getPack(containerName);
        if (!pac) return false;
        return pac->readEntry(entryPath, outBytes);
    }

    bool findAndRead(std::string_view entryPath, std::string& outBytes, std::string& outContainer) {
        if (gameDir_.empty() || entryPath.empty()) return false;
        static constexpr const char* kPackNames[9] = {
            "0000.p", "0001.p", "0002.p", "0003.p", "0004.p", "0005.p", "0006.p", "0007.p", "0008.p"
        };
        for (const char* name : kPackNames) {
            if (auto* pac = getPack(name); pac && pac->readEntry(entryPath, outBytes)) {
                outContainer = name;
                return true;
            }
        }
        return false;
    }

private:
    fs::path gameDir_;
    std::unordered_map<std::string, std::unique_ptr<FilePacArchive>> packs_;

    FilePacArchive* getPack(const std::string& name) {
        std::string key = toLowerAscii(name);
        auto it = packs_.find(key);
        if (it != packs_.end()) return it->second.get();
        fs::path p = gameDir_ / toWide(key);
        auto pac = std::make_unique<FilePacArchive>();
        if (!isRegularFileSafe(p) || !pac->open(p)) {
            packs_[key] = nullptr;
            return nullptr;
        }
        auto* raw = pac.get();
        packs_[key] = std::move(pac);
        return raw;
    }
};

inline fs::path detectGameDirFromRelease(const fs::path& releaseRoot) {
    if (!releaseRoot.empty() && releaseRoot.has_parent_path()) {
        fs::path parent = releaseRoot.parent_path();
        if (isRegularFileSafe(parent / L"0003.p") && isRegularFileSafe(parent / L"MBAA.exe"))
            return parent;
    }
    for (const auto& lib : discoverSteamLibraries()) {
        fs::path cand = lib / L"steamapps" / L"common" / L"MELTY BLOOD Actress Again Current Code";
        if (isRegularFileSafe(cand / L"0003.p") && isRegularFileSafe(cand / L"MBAA.exe"))
            return cand;
    }
    return {};
}

} // namespace loctool
