#pragma once
// Direct Win32 stock FilePac (.p) archive reader and bounded LRU cache (bypasses host hooks).
#include "file_io.h"
#include "pe.h"
#include "utf8.h"
#include <algorithm>
#include <climits>
#include <cstring>
#include <cwchar>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string_view>
#include <utility>
#include <vector>

// Read stock archives through this DLL's own Win32 imports. Never call the
// executable's FilePac, media aliases, or scene resolver while holding the lock.
namespace stockpac {
namespace detail {
// --- Archive Index & LRU Cache State ---
using Bytes = std::vector<uint8_t>;
struct Entry {
    uint64_t offset;
    DWORD size;
};
struct Index {
    DWORD seed{}, step{}, window{};
    uint64_t length{};
    FILETIME stamp{};
    std::map<std::wstring, Entry, std::less<>> entries;
};
struct Hit {
    unsigned pack;
    std::wstring name;
    std::shared_ptr<const Bytes> bytes;
};
struct Store {
    std::map<unsigned, Index> packs;
    std::list<Hit> recent;
    size_t used{};
    void purge(unsigned id) noexcept {
        packs.erase(id);
        for (auto it = recent.begin(); it != recent.end();) {
            if (it->pack != id) {
                ++it;
                continue;
            }
            used -= it->bytes->size();
            it = recent.erase(it);
        }
    }
};
inline Store store;
inline std::mutex lock;
inline constexpr size_t budget = 12 * 1024 * 1024, capacity = 12;
inline constexpr DWORD kMaxEntryBytes = 64u * 1024u * 1024u;
inline constexpr bool validPack(unsigned pack) noexcept {
    return pack == 1 || pack == 3 || pack == 5 || pack == 7;
}
inline bool validEntry(const Index& idx, const Entry& entry) noexcept {
    return entry.size != 0u && entry.size <= kMaxEntryBytes && entry.offset <= idx.length &&
           entry.size <= idx.length - entry.offset;
}
#ifdef SPECIAL_RUNTIME_TEST
inline std::wstring testGameRoot;
#endif
inline std::wstring gameRoot() {
#ifdef SPECIAL_RUNTIME_TEST
    return testGameRoot;
#else
    static const std::wstring cached = []() -> std::wstring {
        wchar_t path[MAX_PATH];
        const DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
        if (!n || n >= MAX_PATH) {
            return {};
        }
        auto* end = wcsrchr(path, L'\\');
        return end ? std::wstring(path, end + 1) : std::wstring{};
    }();
    return cached;
#endif
}
// --- Path Normalization & FilePac Decryption ---

inline std::wstring key(std::string_view raw, UINT cp = CP_UTF8) {
    if (raw.size() > 512) {
        return {};
    }
    wchar_t w[513];
    const int decoded = mbaa::text::decodeInto(raw, w, cp);
    if (decoded <= 0) {
        return {};
    }
    const size_t n = static_cast<size_t>(decoded);
    size_t start = 0;
    if (cp == 932 && n >= 2 && w[0] == L'.' && (w[1] == L'/' || w[1] == L'\\')) {
        start = 2;
    }
    if (start >= n) {
        return {};
    }
    bool asciiOnly = true;
    for (size_t i = start; i < n; ++i) {
        wchar_t& ch = w[i];
        if (ch == L'\\') {
            ch = L'/';
        }
        if (ch < 32 || ch == L':' || ch == L'*' || ch == L'?' || ch == L'"' || ch == L'<' ||
            ch == L'>' || ch == L'|') {
            return {};
        }
        if (ch == L'/') {
            if (i == start || i + 1 == n || w[i - 1] == L'/' || w[i - 1] == L'.' ||
                w[i - 1] == L' ') {
                return {};
            }
        } else if (ch == L'.') {
            if ((i > start && w[i - 1] == L'.') || i + 1 == n) {
                return {};
            }
        } else if (ch == L' ' && i + 1 == n) {
            return {};
        } else if (ch >= L'A' && ch <= L'Z') {
            ch = static_cast<wchar_t>(ch + (L'a' - L'A'));
        } else if (ch >= 128) {
            asciiOnly = false;
        }
    }
    const size_t len = n - start;
    if (asciiOnly) {
        return std::wstring(w + start, len);
    }
    std::wstring lower(len, L'\0');
    const int mapped = LCMapStringW(LOCALE_INVARIANT, LCMAP_LOWERCASE, w + start,
                                    static_cast<int>(len), lower.data(), static_cast<int>(len));
    if (mapped <= 0 || static_cast<size_t>(mapped) > lower.size()) {
        return {};
    }
    lower.resize(static_cast<size_t>(mapped));
    return lower;
}
inline DWORD word(const BYTE* p) noexcept {
    return mbaa::load<DWORD>(p);
}
inline bool block(HANDLE file, uint64_t offset, BYTE* dst, DWORD n) noexcept {
    if (offset > static_cast<uint64_t>(LLONG_MAX)) {
        return false;
    }
    LARGE_INTEGER start{};
    start.QuadPart = static_cast<LONGLONG>(offset);
    return SetFilePointerEx(file, start, nullptr, FILE_BEGIN) && mbaa::readExact(file, dst, n);
}
// Same little-endian byte layout and independent windows as source/patch/filepac.py.
inline void region(BYTE* bytes, DWORD n, DWORD seed, DWORD step) noexcept {
    step &= 255u;
    if (!step) {
        step = 1u;
    }
    const BYTE s0 = static_cast<BYTE>(seed);
    const BYTE s1 = static_cast<BYTE>(seed >> 8);
    const BYTE s2 = static_cast<BYTE>(seed >> 16);
    const BYTE s3 = static_cast<BYTE>(seed >> 24);
    const BYTE inc = static_cast<BYTE>(step);
    const DWORD aligned = n & ~DWORD{3};
    BYTE delta = 0;
    DWORD i = 0;
    for (; i < aligned; i += 4u, delta = static_cast<BYTE>(delta + inc)) {
        bytes[i] ^= static_cast<BYTE>(s0 + delta);
        bytes[i + 1u] ^= static_cast<BYTE>(s1 + delta);
        bytes[i + 2u] ^= static_cast<BYTE>(s2 + delta);
        bytes[i + 3u] ^= static_cast<BYTE>(s3 + delta);
    }
    for (; i < n; ++i) {
        bytes[i] ^= static_cast<BYTE>((seed >> (8u * (i & 3u))) + delta);
    }
}
inline std::wstring name(BYTE* p, DWORD len, DWORD seed, DWORD size) {
    region(p, len, seed, size);
    const auto str = reinterpret_cast<const char*>(p);
    return key({str, strnlen_s(str, len)}, 932);
}
// --- Archive Table Parser ---

inline bool parse(HANDLE file, Index& idx) {
    BYTE h[52]{};
    if (!block(file, 0, h, sizeof(h)) || std::memcmp(h, "FilePacHeaderA\0", 16) ||
        word(h + 16) != 1) {
        return false;
    }
    idx.seed = word(h + 20);
    const DWORD body = word(h + 24), size = word(h + 28), folders = word(h + 32),
                files = word(h + 36);
    idx.step = word(h + 44);
    idx.window = word(h + 48);
    if (!files || !idx.window || uint64_t(body) + size != idx.length || body > 16u * 1024 * 1024 ||
        body != 52 + uint64_t(folders) * 268 + uint64_t(files) * 44) {
        return false;
    }
    Bytes table(body - 52);
    if (!block(file, 52, table.data(), DWORD(table.size()))) {
        return false;
    }
    std::vector<std::pair<DWORD, std::wstring>> dirs;
    dirs.reserve(static_cast<size_t>(folders) + 2);
    auto p = table.data();
    for (DWORD i = 0; i < folders; ++i, p += 268) {
        const DWORD first = word(p + 4), bytes = word(p + 8);
        if (first > files || uint64_t(word(p)) + bytes > size) {
            return false;
        }
        if (!bytes) {
            continue;
        }
        auto folder = name(p + 12, 256, idx.seed, bytes);
        if (folder.empty() || first == files ||
            (dirs.empty() ? first != 0 : first <= dirs.back().first)) {
            return false;
        }
        folder.push_back(L'/');
        dirs.emplace_back(first, std::move(folder));
    }
    if (dirs.empty()) {
        dirs.emplace_back(0, L"");
    }
    dirs.emplace_back(files, L"");
    size_t dir = 0;
    for (DWORD i = 0; i < files; ++i, p += 44) {
        if (i == dirs[dir + 1].first) {
            ++dir;
        }
        const DWORD off = word(p), bytes = word(p + 8);
        auto leaf = name(p + 12, 32, idx.seed, bytes);
        if (leaf.empty() || leaf.find(L'/') != leaf.npos || uint64_t(off) + bytes > size ||
            !idx.entries
                 .emplace(dirs[dir].second.empty() ? std::move(leaf) : (dirs[dir].second + leaf),
                          Entry{uint64_t(body) + off, bytes})
                 .second) {
            return false;
        }
    }
    return idx.entries.size() == files;
}
inline const Index* openPack(unsigned pack, mbaa::FileHandle& file) {
    if (!validPack(pack)) {
        return nullptr;
    }
    auto root = gameRoot();
    if (root.empty()) {
        return nullptr;
    }
    std::wstring archive = L"0000.p";
    archive[3] = wchar_t(L'0' + pack);
    file.reset(CreateFileW((root + archive).c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
                           OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, nullptr));
    BY_HANDLE_FILE_INFORMATION info{};
    if (!mbaa::queryDiskFileInfo(file.value, &info)) {
        return nullptr;
    }
    const uint64_t length = mbaa::fileInfoSize(info);
    auto it = store.packs.find(pack);
    if (it == store.packs.end() || it->second.length != length ||
        CompareFileTime(&it->second.stamp, &info.ftLastWriteTime)) {
        store.purge(pack);
        Index fresh;
        fresh.length = length;
        fresh.stamp = info.ftLastWriteTime;
        if (!parse(file.value, fresh)) {
            return nullptr;
        }
        it = store.packs.emplace(pack, std::move(fresh)).first;
    }
    return &it->second;
}
} // namespace detail

// --- Public Archive Read API ---

inline std::shared_ptr<const detail::Bytes> readShared(unsigned pack,
                                                       std::string_view entry) noexcept {
    using namespace detail;
    if (!validPack(pack)) {
        return {};
    }
    try {
        auto path = key(entry);
        if (path.empty()) {
            return {};
        }
        std::lock_guard<std::mutex> guard(detail::lock);
        mbaa::FileHandle file;
        const auto* idx = openPack(pack, file);
        if (!idx) {
            return {};
        }
        auto& lru = store.recent;
        for (auto h = lru.begin(); h != lru.end(); ++h) {
            if (h->pack == pack && h->name == path) {
                if (h != lru.begin()) {
                    lru.splice(lru.begin(), lru, h);
                }
                return h->bytes;
            }
        }
        const auto found = idx->entries.find(path);
        if (found == idx->entries.end() || !validEntry(*idx, found->second)) {
            return {};
        }
        const DWORD n = found->second.size;
        auto bytes = std::make_shared<Bytes>(n);
        if (!block(file.value, found->second.offset, bytes->data(), n)) {
            return {};
        }
        region(bytes->data(), (std::min)(n, idx->window), idx->seed, idx->step);
        if (idx->window <= n / 2) {
            region(bytes->data() + n - idx->window, idx->window, idx->seed, idx->step);
        }
        if (n <= budget) {
            while (!lru.empty() && (store.used + n > budget || lru.size() >= capacity)) {
                store.used -= lru.back().bytes->size();
                lru.pop_back();
            }
            lru.push_front({pack, std::move(path), bytes});
            store.used += n;
        }
        return bytes;
    } catch (...) {
        return {};
    }
}
inline bool contains(unsigned pack, std::string_view entry) noexcept {
    using namespace detail;
    if (!validPack(pack)) {
        return false;
    }
    try {
        auto path = key(entry);
        if (path.empty()) {
            return false;
        }
        std::lock_guard<std::mutex> guard(detail::lock);
        mbaa::FileHandle file;
        const auto* idx = openPack(pack, file);
        if (!idx) {
            return false;
        }
        const auto found = idx->entries.find(path);
        return found != idx->entries.end() && validEntry(*idx, found->second);
    } catch (...) {
        return false;
    }
}
inline bool read(unsigned pack, std::string_view entry, std::vector<uint8_t>& out) noexcept {
    out.clear();
    auto bytes = readShared(pack, entry);
    if (!bytes) {
        return false;
    }
    try {
        out = *bytes;
        return true;
    } catch (...) {
        out.clear();
        return false;
    }
}
inline void clear() noexcept {
    std::lock_guard<std::mutex> guard(detail::lock);
    detail::store = {};
}
} // namespace stockpac
