#pragma once

// 7-language native MBAACC script (.txt: MD/XM/WIN/com_txt) and codepage (.ini) scanner,
// lossless decoder, encoder with automatic dynamic FNT glyph patching, and span replacer.

#include "editor_utf8.h"
#include "editor_bitmap_tables.h"
#include "editor_fnt.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace loctool {

// --- Carrier lookup maps ---

struct BitmapLangTables {
    std::unordered_map<uint16_t, uint32_t> codeToCp;
    std::unordered_map<uint32_t, uint16_t> cpToCode;
};

inline const BitmapLangTables& getStaticBitmapTables(const std::string& lang) {
    static const auto build = [](const CarrierPair* arr, size_t n, bool addAsciiRemap, bool addMarkers) {
        BitmapLangTables t;
        t.codeToCp.reserve(n + 128);
        t.cpToCode.reserve(n + 128);
        for (size_t i = 0; i < n; ++i) {
            t.codeToCp[arr[i].code] = arr[i].cp;
            if (t.cpToCode.find(arr[i].cp) == t.cpToCode.end()) {
                t.cpToCode[arr[i].cp] = arr[i].code;
            }
        }
        if (addAsciiRemap) {
            for (int i = 0; i < 95; ++i) {
                uint32_t cp = static_cast<uint32_t>(32 + i);
                uint16_t w = kRemapWords[i];
                if (t.cpToCode.find(cp) == t.cpToCode.end()) t.cpToCode[cp] = w;
                if (t.codeToCp.find(w) == t.codeToCp.end()) t.codeToCp[w] = cp;
            }
            if (t.codeToCp.find(0x8166u) == t.codeToCp.end()) t.codeToCp[0x8166u] = '\'';
            if (t.codeToCp.find(0xFA56u) == t.codeToCp.end()) t.codeToCp[0xFA56u] = '\'';
        }
        if (addMarkers) {
            static constexpr CarrierPair kMarkers[] = {
                {0x8740u, 0x2460u}, // ①
                {0x8741u, 0x2461u}, // ②
                {0x8742u, 0x2462u}, // ③
                {0x8743u, 0x2463u}, // ④
                {0x8744u, 0x2464u}, // ⑤
                {0x81A1u, 0x25A0u}, // ■
                {0x81DDu, 0x2202u}, // ∂
            };
            for (const auto& m : kMarkers) {
                t.codeToCp[m.code] = m.cp;
                t.cpToCode[m.cp] = m.code;
            }
            t.cpToCode[0x2665u] = 0x81DDu; // ♥ -> ∂ heart event glyph
        }
        return t;
    };

    static const BitmapLangTables kZh = build(kZhCustomGlyphs, std::size(kZhCustomGlyphs), false, true);
    static const BitmapLangTables kKor = build(kKorGlyphs, std::size(kKorGlyphs), false, true);
    static const BitmapLangTables kRus = build(kRusGlyphs, std::size(kRusGlyphs), true, true);
    static const BitmapLangTables kLat = build(kLatinGlyphs, std::size(kLatinGlyphs), true, true);
    static const BitmapLangTables kEng = build(nullptr, 0, true, true);
    static const BitmapLangTables kJpn = build(nullptr, 0, false, true);

    if (lang == "zh") return kZh;
    if (lang == "kor") return kKor;
    if (lang == "rus") return kRus;
    if (lang == "fra" || lang == "spa") return kLat;
    if (lang == "eng") return kEng;
    return kJpn;
}

inline const std::unordered_map<uint16_t, std::vector<const LatinRunEntry*>>& getZhRunsByLead() {
    static const auto map = []() {
        std::unordered_map<uint16_t, std::vector<const LatinRunEntry*>> m;
        for (const auto& r : kZhLatinRuns) {
            if (r.byteLen >= 2) {
                uint16_t lead = static_cast<uint16_t>((static_cast<uint16_t>(r.bytes[0]) << 8) | r.bytes[1]);
                m[lead].push_back(&r);
            }
        }
        for (auto& [_, vec] : m) {
            std::sort(vec.begin(), vec.end(), [](const LatinRunEntry* a, const LatinRunEntry* b) {
                return a->byteLen > b->byteLen;
            });
        }
        return m;
    }();
    return map;
}

inline const std::unordered_map<char, std::vector<const LatinRunEntry*>>& getZhRunsByFirstChar() {
    static const auto map = []() {
        std::unordered_map<char, std::vector<const LatinRunEntry*>> m;
        for (const auto& r : kZhLatinRuns) {
            if (r.text && r.text[0] != '\0') {
                m[r.text[0]].push_back(&r);
            }
        }
        for (auto& [_, vec] : m) {
            std::sort(vec.begin(), vec.end(), [](const LatinRunEntry* a, const LatinRunEntry* b) {
                return std::strlen(a->text) > std::strlen(b->text);
            });
        }
        return m;
    }();
    return map;
}

inline bool isSjisLeadByte(uint8_t b) noexcept {
    return (b >= 0x81u && b <= 0x9Fu) || (b >= 0xE0u && b <= 0xFCu);
}

// Decodes native MBAACC bitmap-encoded bytes to UTF-8 (with \n line breaks).
// For WIN quotes, converts 0x81A1 ('■') to '\n' for natural multi-line editing.
inline std::string decodeBitmapBytes(const std::string& lang,
                                     std::string_view raw,
                                     const DynamicGlyphStore* dynStore,
                                     bool isWinQuote) {
    const auto& tbl = getStaticBitmapTables(lang);
    const auto& zhRuns = getZhRunsByLead();
    std::string out;
    out.reserve(raw.size() * 2);

    size_t i = 0;
    const size_t n = raw.size();
    while (i < n) {
        uint8_t b = static_cast<uint8_t>(raw[i]);
        if (b == '\r') {
            if (i + 1 < n && raw[i + 1] == '\n') ++i;
            out.push_back('\n');
            ++i;
            continue;
        }
        if (b < 0x80u) {
            out.push_back(static_cast<char>(b));
            ++i;
            continue;
        }
        if (b >= 0xA1u && b <= 0xDFu) {
            // Half-width katakana
            out += codepageToUtf8(932, raw.substr(i, 1));
            ++i;
            continue;
        }
        if (isSjisLeadByte(b) && i + 1 < n) {
            uint16_t code = static_cast<uint16_t>((static_cast<uint16_t>(b) << 8) | static_cast<uint8_t>(raw[i + 1]));
            if (isWinQuote && code == 0x81A1u) {
                out.push_back('\n');
                i += 2;
                continue;
            }
            if (lang == "zh") {
                auto rit = zhRuns.find(code);
                if (rit != zhRuns.end()) {
                    bool matched = false;
                    for (const LatinRunEntry* r : rit->second) {
                        if (i + r->byteLen <= n &&
                            std::memcmp(raw.data() + i, r->bytes, r->byteLen) == 0) {
                            out.append(r->text);
                            i += r->byteLen;
                            matched = true;
                            break;
                        }
                    }
                    if (matched) continue;
                }
            }
            uint32_t dynCp = 0;
            if (dynStore && dynStore->findCpForCode(lang, code, dynCp)) {
                appendUtf8(out, dynCp);
                i += 2;
                continue;
            }
            auto it = tbl.codeToCp.find(code);
            if (it != tbl.codeToCp.end()) {
                appendUtf8(out, it->second);
                i += 2;
                continue;
            }
            // Fallback: standard CP932 Shift-JIS character (stock kanji/kana/punct)
            std::string dec = codepageToUtf8(932, raw.substr(i, 2));
            if (!dec.empty()) {
                out += dec;
            } else {
                appendUtf8(out, 0xFFFDu);
            }
            i += 2;
            continue;
        }
        appendUtf8(out, 0xFFFDu);
        ++i;
    }
    return out;
}

inline bool encodeSingleCp932Word(uint32_t cp, uint16_t& outCode) {
    std::string u8;
    appendUtf8(u8, cp);
    std::string mb;
    bool usedDef = false;
    if (!utf8ToCodepage(932, u8, mb, usedDef) || usedDef || mb.size() != 2) return false;
    uint8_t b0 = static_cast<uint8_t>(mb[0]);
    uint8_t b1 = static_cast<uint8_t>(mb[1]);
    if (!isSjisLeadByte(b0) || b1 == 0x5Cu || b1 == 0x3Cu || b1 == 0x3Eu) return false;
    outCode = static_cast<uint16_t>((static_cast<uint16_t>(b0) << 8) | b1);
    return true;
}

// Encodes UTF-8 editor text back into native MBAACC script bytes.
// Automatically patches the language's .fnt files via fntSession if a brand-new character is used!
inline bool encodeBitmapBytes(const std::string& lang,
                              std::string_view utf8,
                              bool isWinQuote,
                              bool isMoveName,
                              FntPatchSession* fntSession,
                              std::string& outBytes,
                              std::string& err) {
    outBytes.clear();
    const auto& tbl = getStaticBitmapTables(lang);
    const auto& zhRunsFirst = getZhRunsByFirstChar();
    const std::string norm = normalizeLf(utf8);
    outBytes.reserve(norm.size() * 2);

    auto emitWord = [&](uint16_t w) {
        outBytes.push_back(static_cast<char>((w >> 8) & 0xFFu));
        outBytes.push_back(static_cast<char>(w & 0xFFu));
    };

    size_t i = 0;
    const size_t n = norm.size();
    while (i < n) {
        if (norm[i] == '\n') {
            if (isMoveName) {
                err = "Move names must be a single line";
                return false;
            }
            if (isWinQuote) {
                emitWord(0x81A1u); // '■'
            } else {
                outBytes.append("\r\n");
            }
            ++i;
            continue;
        }

        // For ZH, prefer exact existing packed Latin runs (e.g. "TATARI", "G666", "1P") when present.
        if (lang == "zh" && static_cast<unsigned char>(norm[i]) < 0x80u) {
            auto rit = zhRunsFirst.find(norm[i]);
            if (rit != zhRunsFirst.end()) {
                bool matched = false;
                for (const LatinRunEntry* r : rit->second) {
                    size_t rlen = std::strlen(r->text);
                    if (i + rlen <= n && std::memcmp(norm.data() + i, r->text, rlen) == 0) {
                        // Ensure we don't slice the middle of a longer ASCII identifier
                        bool nextIsAlnum = (i + rlen < n) &&
                                           std::isalnum(static_cast<unsigned char>(norm[i + rlen]));
                        bool prevIsAlnum = (i > 0) &&
                                           std::isalnum(static_cast<unsigned char>(norm[i - 1]));
                        if (!nextIsAlnum && !prevIsAlnum) {
                            outBytes.append(reinterpret_cast<const char*>(r->bytes), r->byteLen);
                            i += rlen;
                            matched = true;
                            break;
                        }
                    }
                }
                if (matched) continue;
            }
        }

        uint32_t cp = 0;
        decodeUtf8Next(norm, i, cp);

        // Normalize common typography characters cleanly per language
        if (cp == 0x00A0u) cp = 0x20u; // NBSP -> space
        if ((lang == "rus" || lang == "fra" || lang == "spa" || lang == "eng") && cp == 0x3000u) cp = 0x20u;
        if ((lang == "rus" || lang == "fra" || lang == "spa" || lang == "eng" || lang == "kor") &&
            cp >= 0xFF01u && cp <= 0xFF5Eu) {
            cp -= 0xFEE0u;
        }
        if (lang == "zh" && cp >= 0x20u && cp <= 0x7Eu) {
            // Standard MBAACC dialogue cells are 2 bytes per glyph (ASCII -> fullwidth stock slot)
            emitWord(kAsciiWords[cp - 0x20u]);
            continue;
        }

        // 1. Static language carrier table (exact match for zh/kor/rus/fra/spa/eng/markers)
        auto it = tbl.cpToCode.find(cp);
        if (it != tbl.cpToCode.end()) {
            emitWord(it->second);
            continue;
        }

        // 2. Dynamic user-added glyph registry
        uint16_t dynCode = 0;
        if (fntSession && fntSession->dynStore && fntSession->dynStore->findCodeForCp(lang, cp, dynCode)) {
            emitWord(dynCode);
            continue;
        }

        // 3. Stock CP932 2-byte character (for jpn, zh stock kanji/kana/punct, eng)
        if (lang == "jpn" || lang == "zh" || lang == "eng") {
            if (lang == "jpn" && cp >= 0x20u && cp <= 0x7Eu) {
                emitWord(kAsciiWords[cp - 0x20u]);
                continue;
            }
            uint16_t sjisWord = 0;
            if (encodeSingleCp932Word(cp, sjisWord)) {
                emitWord(sjisWord);
                continue;
            }
            // Half-width katakana or ASCII in JPN
            if (lang == "jpn") {
                std::string u8;
                appendUtf8(u8, cp);
                std::string mb;
                bool usedDef = false;
                if (utf8ToCodepage(932, u8, mb, usedDef) && !usedDef && !mb.empty()) {
                    outBytes.append(mb);
                    continue;
                }
            }
        }

        // 4. Brand-new character for zh / kor / rus / fra / spa -> dynamically rasterize & patch .fnt!
        if (fntSession && (lang == "zh" || lang == "kor" || lang == "rus" || lang == "fra" || lang == "spa")) {
            uint16_t newCode = 0;
            if (!fntSession->allocateAndAppendGlyph(cp, newCode, err)) {
                return false;
            }
            emitWord(newCode);
            continue;
        }

        char hexBuf[32];
        snprintf(hexBuf, sizeof(hexBuf), "U+%04X", static_cast<unsigned>(cp));
        err = std::string("Unsupported character ") + hexBuf + " for language " + lang;
        return false;
    }
    return true;
}

// --- Raw-byte MBAACC script (.txt) & command-list (com_txt) scanners ---

struct RawScriptSpan {
    std::string key;   // e.g. "MD:1", "XM:2", "WIN:3", "CM:1"
    std::string kind;  // "MD", "XM", "WIN", "MOVE"
    size_t begin = 0;
    size_t end = 0;
    std::string voice;
};

inline bool isSpaceTab(char c) noexcept { return c == ' ' || c == '\t'; }

inline size_t findRawBackslash(std::string_view line) noexcept {
    size_t i = 0;
    const size_t n = line.size();
    while (i < n) {
        uint8_t b = static_cast<uint8_t>(line[i]);
        if (b == '\\') return i;
        if (isSjisLeadByte(b) && i + 1 < n) i += 2;
        else ++i;
    }
    return std::string_view::npos;
}

inline bool matchPageHeader(std::string_view content, std::string& outKind) {
    size_t i = 0;
    while (i < content.size() && isSpaceTab(content[i])) ++i;
    if (i + 3 > content.size()) return false;
    char c0 = asciiLowerChar(content[i]);
    char c1 = asciiLowerChar(content[i + 1]);
    if (!((c0 == 'm' && c1 == 'd') || (c0 == 'x' && c1 == 'm'))) return false;
    size_t j = i + 2;
    if (j >= content.size() || !isSpaceTab(content[j])) return false;
    while (j < content.size() && isSpaceTab(content[j])) ++j;
    if (j >= content.size() || content[j] < '0' || content[j] > '9') return false;
    outKind = (c0 == 'm') ? "MD" : "XM";
    return true;
}

inline bool matchWinPrefix(std::string_view content, size_t& outTextStart, std::string& outVoice) {
    size_t i = 0;
    auto skipWs = [&]() {
        size_t s = i;
        while (i < content.size() && isSpaceTab(content[i])) ++i;
        return i > s;
    };
    auto skipDigits = [&]() {
        size_t s = i;
        while (i < content.size() && content[i] >= '0' && content[i] <= '9') ++i;
        return i > s;
    };
    skipWs();
    if (!skipDigits() || !skipWs()) return false;
    if (!skipDigits() || !skipWs()) return false;
    if (!skipDigits() || !skipWs()) return false;
    // Optional audio filename token ending in .adx / .wav / .ogg
    size_t tokStart = i;
    size_t tokEnd = i;
    while (tokEnd < content.size() &&
           static_cast<unsigned char>(content[tokEnd]) >= 0x21u &&
           static_cast<unsigned char>(content[tokEnd]) <= 0x7Eu) {
        ++tokEnd;
    }
    std::string tokLower = toLowerAscii(content.substr(tokStart, tokEnd - tokStart));
    auto endsWith = [&](std::string_view suf) {
        return tokLower.size() > suf.size() &&
               tokLower.compare(tokLower.size() - suf.size(), suf.size(), suf) == 0;
    };
    if ((endsWith(".adx") || endsWith(".wav") || endsWith(".ogg")) &&
        tokEnd < content.size() && isSpaceTab(content[tokEnd])) {
        i = tokEnd;
        skipWs();
    }
    outTextStart = i;
    outVoice = std::string(content.substr(0, i));
    while (!outVoice.empty() && isSpaceTab(outVoice.back())) outVoice.pop_back();
    return i < content.size();
}

inline bool hasNonWsBytes(std::string_view s) noexcept {
    for (char c : s) {
        if (c != ' ' && c != '\t' && c != '\r' && c != '\n') return true;
    }
    return false;
}

inline std::vector<RawScriptSpan> scanRawScriptSpans(std::string_view fileName, std::string_view data) {
    struct LineView { size_t off; size_t len; size_t contentLen; };
    std::vector<LineView> lines;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t start = pos;
        while (pos < data.size() && data[pos] != '\r' && data[pos] != '\n') ++pos;
        size_t contentEnd = pos;
        if (pos < data.size() && data[pos] == '\r') {
            ++pos;
            if (pos < data.size() && data[pos] == '\r') ++pos;
            if (pos < data.size() && data[pos] == '\n') ++pos;
        } else if (pos < data.size() && data[pos] == '\n') {
            ++pos;
        }
        lines.push_back({start, pos - start, contentEnd - start});
    }

    std::string lowerFn = toLowerAscii(fileName);
    const bool isWinFile = lowerFn.size() >= 8 && lowerFn.compare(lowerFn.size() - 8, 8, "_win.txt") == 0;

    std::vector<RawScriptSpan> out;
    int mdCount = 0, xmCount = 0, winCount = 0;
    std::string curVoice;

    for (size_t r = 0; r < lines.size(); ++r) {
        std::string_view content = data.substr(lines[r].off, lines[r].contentLen);
        // Track SE voice cues
        size_t ws = 0;
        while (ws < content.size() && isSpaceTab(content[ws])) ++ws;
        if (content.size() > ws + 3 && content.compare(ws, 3, "SE ") == 0) {
            std::string_view v = content.substr(ws + 3);
            while (!v.empty() && isSpaceTab(v.front())) v.remove_prefix(1);
            while (!v.empty() && isSpaceTab(v.back())) v.remove_suffix(1);
            curVoice = std::string(v);
        }

        size_t winTextStart = 0;
        std::string winVoice;
        if (isWinFile && matchWinPrefix(content, winTextStart, winVoice)) {
            ++winCount;
            out.push_back({"WIN:" + std::to_string(winCount), "WIN",
                           lines[r].off + winTextStart, lines[r].off + lines[r].contentLen, winVoice});
            continue;
        }

        std::string pageKind;
        if (matchPageHeader(content, pageKind)) {
            size_t begin = lines[r].off + lines[r].len;
            ++r;
            bool anyText = false;
            while (r < lines.size()) {
                std::string_view lcont = data.substr(lines[r].off, lines[r].contentLen);
                std::string nextKind;
                if (!hasNonWsBytes(lcont) ||
                    (lcont.size() >= 2 && lcont[0] == '/' && lcont[1] == '/') ||
                    matchPageHeader(lcont, nextKind)) {
                    --r;
                    break;
                }
                size_t bs = findRawBackslash(lcont);
                if (bs != std::string_view::npos) {
                    if (hasNonWsBytes(lcont.substr(0, bs))) anyText = true;
                    size_t end = lines[r].off + bs;
                    if (anyText) {
                        int ord = (pageKind == "MD") ? ++mdCount : ++xmCount;
                        out.push_back({pageKind + ":" + std::to_string(ord), pageKind, begin, end, curVoice});
                    }
                    break;
                }
                if (hasNonWsBytes(lcont)) anyText = true;
                ++r;
            }
        }
    }
    return out;
}

inline std::vector<RawScriptSpan> scanCommandListSpans(std::string_view data) {
    std::vector<RawScriptSpan> out;
    std::string curSection;
    int ord = 0;
    size_t pos = 0;
    while (pos < data.size()) {
        size_t start = pos;
        while (pos < data.size() && data[pos] != '\r' && data[pos] != '\n') ++pos;
        std::string_view line = data.substr(start, pos - start);
        if (pos < data.size() && data[pos] == '\r') ++pos;
        if (pos < data.size() && data[pos] == '\n') ++pos;

        size_t i = 0;
        while (i < line.size() && isSpaceTab(line[i])) ++i;
        if (i < line.size() && line[i] == '[') {
            size_t close = line.find(']', i + 1);
            if (close != std::string_view::npos) {
                curSection = std::string(line.substr(i + 1, close - i - 1));
            }
            continue;
        }
        // Match: Name = <value>
        if (i + 4 <= line.size() && toLowerAscii(line.substr(i, 4)) == "name") {
            size_t j = i + 4;
            while (j < line.size() && isSpaceTab(line[j])) ++j;
            if (j < line.size() && line[j] == '=') {
                ++j;
                while (j < line.size() && isSpaceTab(line[j])) ++j;
                if (j < line.size()) {
                    ++ord;
                    std::string key = curSection.empty() ? ("Name:" + std::to_string(ord)) : curSection;
                    out.push_back({std::move(key), "MOVE", start + j, start + line.size(), ""});
                }
            }
        }
    }
    return out;
}

inline bool replaceRawSpans(std::string_view data,
                            const std::vector<std::tuple<size_t, size_t, std::string>>& spans,
                            std::string& out,
                            std::string& err) {
    out.clear();
    out.reserve(data.size() + 256);
    size_t cursor = 0;
    for (const auto& [b, e, val] : spans) {
        if (b < cursor || e < b || e > data.size()) {
            err = "Invalid or overlapping script span";
            return false;
        }
        out.append(data.substr(cursor, b - cursor));
        out.append(val);
        cursor = e;
    }
    out.append(data.substr(cursor));
    return true;
}

// --- Codepage .ini parser / updater (for base/information/*.ini, training.ini, gametext.ini) ---

inline UINT iniCodepageForLang(const std::string& lang) noexcept {
    if (lang == "zh") return 936;
    if (lang == "kor") return 949;
    if (lang == "rus") return 1251;
    if (lang == "fra" || lang == "spa") return 1252;
    // Both jpn and eng stock/modded INIs use CP932 (matches manifest.json encoding "cp932")
    return 932;
}

struct IniEntrySpan {
    std::string key;       // "Key", "Key#2", or "line:005" for quoted-line word tables
    std::string section;
    std::string name;
    size_t valBegin = 0;
    size_t valEnd = 0;
    std::string utf8Value;
};

inline std::vector<IniEntrySpan> parseCodepageIni(const std::string& lang, std::string_view data) {
    const UINT cp = iniCodepageForLang(lang);
    std::vector<IniEntrySpan> out;
    std::unordered_map<std::string, int> seenKeys;
    std::string curSec;
    size_t pos = 0;
    size_t lineNo = 0;
    while (pos < data.size()) {
        ++lineNo;
        size_t start = pos;
        while (pos < data.size() && data[pos] != '\r' && data[pos] != '\n') ++pos;
        std::string_view line = data.substr(start, pos - start);
        if (pos < data.size() && data[pos] == '\r') ++pos;
        if (pos < data.size() && data[pos] == '\n') ++pos;

        size_t i = 0;
        while (i < line.size() && isSpaceTab(line[i])) ++i;
        if (i >= line.size() || line[i] == ';' || (i + 1 < line.size() && line[i] == '/' && line[i + 1] == '/'))
            continue;
        if (line[i] == '[') {
            size_t close = line.find(']', i + 1);
            if (close != std::string_view::npos) {
                curSec = std::string(line.substr(i + 1, close - i - 1));
            }
            continue;
        }
        // Skip non-translatable [Font] section (Name / Height)
        if (toLowerAscii(curSec) == "font") continue;

        // Quoted-line word tables (netvsselectword.ini, netvskillinfoword.ini): `"..."`
        if (line[i] == '"') {
            size_t endTrim = line.size();
            while (endTrim > i + 1 && isSpaceTab(line[endTrim - 1])) --endTrim;
            if (endTrim > i + 1 && line[endTrim - 1] == '"') {
                size_t innerStart = i + 1;
                size_t innerEnd = endTrim - 1;
                if (innerEnd > innerStart) {
                    char lbuf[32];
                    snprintf(lbuf, sizeof(lbuf), "line:%03zu", lineNo);
                    std::string_view rawVal = line.substr(innerStart, innerEnd - innerStart);
                    out.push_back({lbuf, curSec, lbuf,
                                   start + innerStart, start + innerEnd,
                                   codepageToUtf8(cp, rawVal)});
                }
                continue;
            }
        }

        size_t eq = line.find('=', i);
        if (eq == std::string_view::npos) continue;
        size_t nameEnd = eq;
        while (nameEnd > i && isSpaceTab(line[nameEnd - 1])) --nameEnd;
        if (nameEnd <= i) continue;
        std::string name(line.substr(i, nameEnd - i));

        size_t valStart = eq + 1;
        while (valStart < line.size() && isSpaceTab(line[valStart])) ++valStart;
        std::string_view rawVal = line.substr(valStart);
        int dup = ++seenKeys[name];
        std::string fullKey = (dup == 1) ? name : (name + "#" + std::to_string(dup));
        out.push_back({std::move(fullKey), curSec, std::move(name),
                       start + valStart, start + line.size(),
                       codepageToUtf8(cp, rawVal)});
    }
    return out;
}

} // namespace loctool
