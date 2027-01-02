#pragma once

// UTF-8 string utilities, atomic file I/O, SHA-256 hashing, and Steam/repo path discovery.

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <bcrypt.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

#pragma comment(lib, "bcrypt.lib")

namespace loctool {

namespace fs = std::filesystem;

// --- Filesystem & encoding ---

inline bool isRegularFileSafe(const fs::path& p) noexcept {
    std::error_code ec;
    return !p.empty() && fs::is_regular_file(p, ec) && !ec;
}

inline bool isDirectorySafe(const fs::path& p) noexcept {
    std::error_code ec;
    return !p.empty() && fs::is_directory(p, ec) && !ec;
}

inline std::wstring toWide(std::string_view utf8) {
    if (utf8.empty() || utf8.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
    int need = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), nullptr, 0);
    if (need <= 0) return {};
    std::wstring out(static_cast<size_t>(need), L'\0');
    int written = MultiByteToWideChar(CP_UTF8, 0, utf8.data(), static_cast<int>(utf8.size()), out.data(), need);
    if (written <= 0) return {};
    return out;
}

inline std::string toUtf8(std::wstring_view wide) {
    if (wide.empty() || wide.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
    int need = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), nullptr, 0, nullptr, nullptr);
    if (need <= 0) return {};
    std::string out(static_cast<size_t>(need), '\0');
    int written = WideCharToMultiByte(CP_UTF8, 0, wide.data(), static_cast<int>(wide.size()), out.data(), need, nullptr, nullptr);
    if (written <= 0) return {};
    return out;
}

inline void appendUtf8(std::string& out, uint32_t cp) {
    if (cp < 0x80u) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800u) {
        out.push_back(static_cast<char>(0xC0u | (cp >> 6)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp < 0x10000u) {
        out.push_back(static_cast<char>(0xE0u | (cp >> 12)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    } else if (cp <= 0x10FFFFu) {
        out.push_back(static_cast<char>(0xF0u | (cp >> 18)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 12) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | ((cp >> 6) & 0x3Fu)));
        out.push_back(static_cast<char>(0x80u | (cp & 0x3Fu)));
    }
}

inline std::string codepageToUtf8(UINT cp, std::string_view raw) {
    if (raw.empty() || raw.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return {};
    int wneed = MultiByteToWideChar(cp, 0, raw.data(), static_cast<int>(raw.size()), nullptr, 0);
    if (wneed <= 0) return {};
    std::wstring w(static_cast<size_t>(wneed), L'\0');
    if (MultiByteToWideChar(cp, 0, raw.data(), static_cast<int>(raw.size()), w.data(), wneed) <= 0) return {};
    return toUtf8(w);
}

inline bool utf8ToCodepage(UINT cp, std::string_view utf8, std::string& out, bool& usedDefault) {
    out.clear();
    usedDefault = false;
    if (utf8.empty()) return true;
    std::wstring w = toWide(utf8);
    if (w.empty() || w.size() > static_cast<size_t>((std::numeric_limits<int>::max)())) return false;
    BOOL defUsed = FALSE;
    DWORD flags = (cp == CP_UTF8 || cp == 54936) ? 0u : WC_NO_BEST_FIT_CHARS;
    BOOL* pDef = (cp == CP_UTF8 || cp == 54936) ? nullptr : &defUsed;
    int need = WideCharToMultiByte(cp, flags, w.data(), static_cast<int>(w.size()), nullptr, 0, nullptr, pDef);
    if (need <= 0) return false;
    out.resize(static_cast<size_t>(need));
    if (WideCharToMultiByte(cp, flags, w.data(), static_cast<int>(w.size()), out.data(), need, nullptr, pDef) <= 0) {
        out.clear();
        return false;
    }
    usedDefault = (defUsed != FALSE);
    return true;
}

// --- String & UTF-8 helpers ---

inline std::string normalizeLf(std::string_view s) {
    if (s.find('\r') == std::string_view::npos) return std::string(s);
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') continue;
            out.push_back('\n');
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

inline std::string toCrLf(std::string_view s) {
    std::string out;
    out.reserve(s.size() + 16);
    for (size_t i = 0; i < s.size(); ++i) {
        if (s[i] == '\r') {
            if (i + 1 < s.size() && s[i + 1] == '\n') continue;
            out += "\r\n";
        } else if (s[i] == '\n') {
            out += "\r\n";
        } else {
            out.push_back(s[i]);
        }
    }
    return out;
}

inline std::string replaceAll(std::string_view s, std::string_view from, std::string_view to) {
    if (from.empty()) return std::string(s);
    size_t found = s.find(from);
    if (found == std::string_view::npos) return std::string(s);
    std::string out;
    out.reserve(s.size());
    size_t pos = 0;
    do {
        out.append(s.substr(pos, found - pos));
        out.append(to);
        pos = found + from.size();
        found = s.find(from, pos);
    } while (found != std::string_view::npos);
    out.append(s.substr(pos));
    return out;
}

inline std::string_view stripUtf8BomView(std::string_view s) noexcept {
    if (s.size() >= 3 &&
        static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB &&
        static_cast<unsigned char>(s[2]) == 0xBF) {
        s.remove_prefix(3);
    }
    return s;
}

inline char asciiLowerChar(char c) noexcept {
    return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& c : out) {
        c = asciiLowerChar(c);
    }
    return out;
}

inline bool containsInsensitive(std::string_view hay, std::string_view needle) {
    if (needle.empty()) return true;
    if (needle.size() > hay.size()) return false;
    auto it = std::search(hay.begin(), hay.end(), needle.begin(), needle.end(),
                          [](char a, char b) { return asciiLowerChar(a) == asciiLowerChar(b); });
    return it != hay.end();
}

inline bool decodeUtf8Next(std::string_view s, size_t& i, uint32_t& cp) {
    if (i >= s.size()) return false;
    unsigned char b0 = static_cast<unsigned char>(s[i]);
    if (b0 < 0x80u) {
        cp = b0;
        i += 1;
        return true;
    }
    if (b0 >= 0xC2u && b0 <= 0xDFu && i + 1 < s.size()) {
        unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
        if ((b1 & 0xC0u) == 0x80u) {
            cp = ((b0 & 0x1Fu) << 6) | (b1 & 0x3Fu);
            i += 2;
            return true;
        }
    } else if ((b0 & 0xF0u) == 0xE0u && i + 2 < s.size()) {
        unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
        unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u) {
            uint32_t v = ((b0 & 0x0Fu) << 12) | ((b1 & 0x3Fu) << 6) | (b2 & 0x3Fu);
            if (v >= 0x800u && !(v >= 0xD800u && v <= 0xDFFFu)) {
                cp = v;
                i += 3;
                return true;
            }
        }
    } else if (b0 >= 0xF0u && b0 <= 0xF4u && i + 3 < s.size()) {
        unsigned char b1 = static_cast<unsigned char>(s[i + 1]);
        unsigned char b2 = static_cast<unsigned char>(s[i + 2]);
        unsigned char b3 = static_cast<unsigned char>(s[i + 3]);
        if ((b1 & 0xC0u) == 0x80u && (b2 & 0xC0u) == 0x80u && (b3 & 0xC0u) == 0x80u) {
            uint32_t v = ((b0 & 0x07u) << 18) | ((b1 & 0x3Fu) << 12) | ((b2 & 0x3Fu) << 6) | (b3 & 0x3Fu);
            if (v >= 0x10000u && v <= 0x10FFFFu) {
                cp = v;
                i += 4;
                return true;
            }
        }
    }
    cp = 0xFFFDu;
    i += 1;
    return true;
}

inline bool isUtf8Boundary(std::string_view s, size_t bytePos) {
    if (bytePos > s.size()) return false;
    if (bytePos == s.size()) return true;
    return (static_cast<unsigned char>(s[bytePos]) & 0xC0u) != 0x80u;
}

// --- File I/O & SHA-256 ---

inline bool readAllBytes(const fs::path& p, std::string& out, std::string& err) {
    out.clear();
    std::ifstream in(p, std::ios::binary);
    if (!in) {
        err = "无法打开文件: " + toUtf8(p.wstring());
        return false;
    }
    in.seekg(0, std::ios::end);
    const auto sz = in.tellg();
    if (sz < 0) {
        err = "无法读取文件大小: " + toUtf8(p.wstring());
        return false;
    }
    const uint64_t uSize = static_cast<uint64_t>(sz);
    if (uSize > static_cast<uint64_t>((std::numeric_limits<size_t>::max)()) ||
        uSize > static_cast<uint64_t>((std::numeric_limits<std::streamsize>::max)())) {
        err = "文件过大无法载入内存: " + toUtf8(p.wstring());
        return false;
    }
    out.resize(static_cast<size_t>(uSize));
    in.seekg(0, std::ios::beg);
    if (uSize > 0 && !in.read(out.data(), static_cast<std::streamsize>(uSize))) {
        out.clear();
        err = "读取文件失败: " + toUtf8(p.wstring());
        return false;
    }
    return true;
}

inline bool writeFileAtomic(const fs::path& p, std::string_view data, std::string& err) {
    std::error_code ec;
    if (p.has_parent_path()) {
        fs::create_directories(p.parent_path(), ec);
        if (ec) {
            err = "创建目录失败: " + toUtf8(p.parent_path().wstring());
            return false;
        }
    }
    fs::path tmp = p;
    tmp += L"." + std::to_wstring(GetCurrentProcessId()) + L".tmp";
    HANDLE h = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = "创建临时文件失败: " + toUtf8(tmp.wstring());
        return false;
    }
    const char* ptr = data.data();
    size_t left = data.size();
    bool ok = true;
    while (left > 0) {
        DWORD chunk = static_cast<DWORD>((std::min)(left, size_t{1u << 20}));
        DWORD written = 0;
        if (!WriteFile(h, ptr, chunk, &written, nullptr) || written != chunk) {
            ok = false;
            break;
        }
        ptr += written;
        left -= written;
    }
    if (ok && !FlushFileBuffers(h) && GetLastError() != ERROR_INVALID_FUNCTION) {
        ok = false;
    }
    CloseHandle(h);
    if (!ok) {
        DeleteFileW(tmp.c_str());
        err = "写入文件失败: " + toUtf8(p.wstring());
        return false;
    }
    if (!MoveFileExW(tmp.c_str(), p.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmp.c_str());
        err = "替换目标文件失败: " + toUtf8(p.wstring());
        return false;
    }
    return true;
}

inline std::string sha256Hex(std::string_view data) {
    BCRYPT_ALG_HANDLE hAlg = nullptr;
    BCRYPT_HASH_HANDLE hHash = nullptr;
    std::string result;
    if (BCryptOpenAlgorithmProvider(&hAlg, BCRYPT_SHA256_ALGORITHM, nullptr, 0) >= 0) {
        DWORD objLen = 0, cbData = 0;
        if (BCryptGetProperty(hAlg, BCRYPT_OBJECT_LENGTH, reinterpret_cast<PUCHAR>(&objLen), sizeof(objLen), &cbData, 0) >= 0) {
            std::vector<UCHAR> obj(objLen);
            if (BCryptCreateHash(hAlg, &hHash, obj.data(), objLen, nullptr, 0, 0) >= 0) {
                bool hashOk = true;
                size_t pos = 0;
                while (pos < data.size()) {
                    ULONG chunk = static_cast<ULONG>((std::min)(data.size() - pos, size_t{1u << 28}));
                    if (BCryptHashData(hHash,
                                       reinterpret_cast<PUCHAR>(const_cast<char*>(data.data() + pos)),
                                       chunk, 0) < 0) {
                        hashOk = false;
                        break;
                    }
                    pos += chunk;
                }
                if (hashOk) {
                    UCHAR digest[32]{};
                    if (BCryptFinishHash(hHash, digest, sizeof(digest), 0) >= 0) {
                        static constexpr char kHex[] = "0123456789abcdef";
                        result.reserve(64);
                        for (UCHAR b : digest) {
                            result.push_back(kHex[b >> 4]);
                            result.push_back(kHex[b & 0x0F]);
                        }
                    }
                }
                BCryptDestroyHash(hHash);
            }
        }
        BCryptCloseAlgorithmProvider(hAlg, 0);
    }
    return result;
}

// --- Workspace & Steam discovery ---

inline fs::path getExeDirectory() {
    wchar_t buf[32768]{};
    DWORD n = GetModuleFileNameW(nullptr, buf, static_cast<DWORD>(std::size(buf)));
    if (n == 0 || n >= static_cast<DWORD>(std::size(buf))) {
        std::error_code ec;
        return fs::current_path(ec);
    }
    return fs::path(std::wstring_view(buf, n)).parent_path();
}

inline bool isReleaseRoot(const fs::path& dir) {
    return isRegularFileSafe(dir / L"active.json") &&
           isDirectorySafe(dir / L"releases");
}

// Accepts either <Steam Game Folder> (containing MBAACC_CN\active.json) or <...>\MBAACC_CN directly.
inline fs::path normalizeReleaseRoot(const fs::path& dir) {
    if (dir.empty()) return {};
    if (isReleaseRoot(dir)) return dir;
    if (isReleaseRoot(dir / L"MBAACC_CN")) return dir / L"MBAACC_CN";
    return {};
}

inline bool isMbaaProcessRunning() noexcept {
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool running = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, L"MBAA.exe") == 0) {
                running = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return running;
}

inline std::vector<fs::path> discoverSteamLibraries() {
    std::vector<fs::path> steamLibs;
    HKEY hKey = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &hKey) == ERROR_SUCCESS) {
        wchar_t val[MAX_PATH]{};
        DWORD type = 0;
        DWORD sz = sizeof(val) - sizeof(wchar_t);
        if (RegQueryValueExW(hKey, L"SteamPath", nullptr, &type, reinterpret_cast<LPBYTE>(val), &sz) == ERROR_SUCCESS &&
            (type == REG_SZ || type == REG_EXPAND_SZ)) {
            val[sz / sizeof(wchar_t)] = L'\0';
            fs::path sp(val);
            steamLibs.push_back(sp);
            std::string vdf, err;
            if (readAllBytes(sp / L"steamapps" / L"libraryfolders.vdf", vdf, err)) {
                size_t pos = 0;
                while ((pos = vdf.find("\"path\"", pos)) != std::string::npos) {
                    pos += 6;
                    size_t q1 = vdf.find('"', pos);
                    if (q1 == std::string::npos) break;
                    size_t q2 = vdf.find('"', q1 + 1);
                    if (q2 == std::string::npos) break;
                    std::string raw = replaceAll(vdf.substr(q1 + 1, q2 - q1 - 1), "\\\\", "\\");
                    steamLibs.push_back(fs::path(toWide(raw)));
                    pos = q2 + 1;
                }
            }
        }
        RegCloseKey(hKey);
    }
    for (wchar_t drv = L'C'; drv <= L'Z'; ++drv) {
        std::wstring root;
        root.push_back(drv);
        root += L":\\SteamLibrary";
        steamLibs.push_back(fs::path(root));
    }
    return steamLibs;
}

inline std::vector<fs::path> detectReleaseRoots(const fs::path& exeDir) {
    std::vector<fs::path> out;
    auto pushUnique = [&](const fs::path& candidate) {
        fs::path p = normalizeReleaseRoot(candidate);
        if (p.empty()) return;
        std::error_code ec;
        fs::path norm = fs::weakly_canonical(p, ec);
        if (ec) norm = p;
        for (const auto& existing : out) {
            if (_wcsicmp(existing.c_str(), norm.c_str()) == 0) return;
        }
        out.push_back(norm);
    };

    // 1. Steam library discovery first so players' modded Steam folder is the default selection
    for (const auto& lib : discoverSteamLibraries()) {
        pushUnique(lib / L"steamapps" / L"common" / L"MELTY BLOOD Actress Again Current Code");
    }

    // 2. Exe folder and parent directories (portable placement inside or next to game folder)
    fs::path cur = exeDir;
    for (int i = 0; i < 4 && !cur.empty(); ++i) {
        pushUnique(cur);
        pushUnique(cur / L".build" / L"stage" / L"v2_release");
        if (!cur.has_parent_path() || cur.parent_path() == cur) break;
        cur = cur.parent_path();
    }
    return out;
}

} // namespace loctool
