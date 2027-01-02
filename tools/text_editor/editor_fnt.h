#pragma once

// Native MBAACC .fnt bitmap font parser, dynamic GDI 4x supersampled glyph rasterizer,
// free carrier allocator, and persistent <releaseRoot>/loctool_glyphs.json sidecar.

#include "editor_utf8.h"
#include "editor_bitmap_tables.h"

#include "../../vn_ingame/third_party/json.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace loctool {

inline constexpr size_t kFntTableWords = 0x7EFF; // 32511
inline constexpr size_t kFntBitmapsOffset = 8 + 2 * kFntTableWords; // 65030
inline constexpr uint16_t kFntMissing = 0xFFFFu;

inline uint16_t fntSlotIndex(uint16_t code) noexcept {
    return static_cast<uint16_t>((static_cast<uint32_t>(code) + 0x7F00u) & 0xFFFFu);
}

inline bool isSafeCarrierCode(uint16_t code) noexcept {
    const uint8_t lead = static_cast<uint8_t>(code >> 8);
    const uint8_t trail = static_cast<uint8_t>(code & 0xFFu);
    const bool leadOk = (lead >= 0x81u && lead <= 0x9Fu) || (lead >= 0xE0u && lead <= 0xFCu);
    const bool trailOk = (trail >= 0x40u && trail <= 0xFCu) && trail != 0x5Cu && trail != 0x7Fu;
    return leadOk && trailOk;
}

inline std::vector<uint16_t> buildCarrierOrder() {
    std::vector<uint16_t> out;
    out.reserve(12000);
    auto pushRange = [&](uint8_t lo, uint8_t hi) {
        for (unsigned lead = lo; lead < hi; ++lead) {
            for (unsigned trail = 0x40u; trail <= 0xFCu; ++trail) {
                if (trail == 0x5Cu || trail == 0x7Fu) continue;
                uint16_t code = static_cast<uint16_t>((lead << 8) | trail);
                if (fntSlotIndex(code) < kFntTableWords) {
                    out.push_back(code);
                }
            }
        }
    };
    pushRange(0xF0u, 0xFAu);
    pushRange(0x81u, 0xA0u);
    pushRange(0xE0u, 0xF0u);
    pushRange(0xFAu, 0xFDu);
    return out;
}

struct ParsedFnt {
    uint16_t count = 0;
    uint16_t width = 0;
    uint16_t height = 0;
    uint8_t group = 0;
    uint8_t shades = 0;
    size_t stride = 0;
    bool extended = false; // FNT MAKE EX + TABLE_WORDS advance bytes
    std::vector<uint16_t> table;
    std::string pixels;
    std::vector<uint8_t> advance;

    bool parse(std::string_view raw, std::string& err) {
        if (raw.size() < kFntBitmapsOffset) {
            err = "FNT file too small";
            return false;
        }
        auto rd16 = [&](size_t off) -> uint16_t {
            return static_cast<uint16_t>(static_cast<uint8_t>(raw[off]) |
                                         (static_cast<uint16_t>(static_cast<uint8_t>(raw[off + 1])) << 8));
        };
        count = rd16(0);
        width = rd16(2);
        height = rd16(4);
        group = static_cast<uint8_t>(raw[6]);
        shades = static_cast<uint8_t>(raw[7]);
        if (!count || !width || !height || width % group != 0 ||
            !((group == 2 && shades == 4) || (group == 8 && shades == 0))) {
            err = "Unsupported FNT header";
            return false;
        }
        stride = static_cast<size_t>(width / group) * height;
        const size_t baseEnd = kFntBitmapsOffset + static_cast<size_t>(count) * stride;
        if (raw.size() == baseEnd) {
            extended = false;
        } else if (raw.size() == baseEnd + 24 + kFntTableWords &&
                   std::memcmp(raw.data() + baseEnd, "FNT MAKE EX\0\0\0\0\0", 16) == 0) {
            extended = true;
        } else {
            err = "Unexpected FNT size";
            return false;
        }
        table.resize(kFntTableWords);
        for (size_t i = 0; i < kFntTableWords; ++i) {
            table[i] = rd16(8 + i * 2);
        }
        pixels.assign(raw.data() + kFntBitmapsOffset, static_cast<size_t>(count) * stride);
        advance.clear();
        if (extended) {
            advance.assign(reinterpret_cast<const uint8_t*>(raw.data() + baseEnd + 24),
                           reinterpret_cast<const uint8_t*>(raw.data() + baseEnd + 24 + kFntTableWords));
        }
        return true;
    }

    std::string serialize() const {
        std::string out;
        out.reserve(kFntBitmapsOffset + pixels.size() + (extended ? (24 + kFntTableWords) : 0));
        auto wr16 = [&](uint16_t v) {
            out.push_back(static_cast<char>(v & 0xFFu));
            out.push_back(static_cast<char>((v >> 8) & 0xFFu));
        };
        wr16(count);
        wr16(width);
        wr16(height);
        out.push_back(static_cast<char>(group));
        out.push_back(static_cast<char>(shades));
        for (uint16_t v : table) wr16(v);
        out.append(pixels);
        if (extended) {
            static constexpr char kEx[24] = {
                'F','N','T',' ','M','A','K','E',' ','E','X',0,0,0,0,0,
                1,0,0,0, 24,0,0,0
            };
            out.append(kEx, sizeof(kEx));
            out.append(reinterpret_cast<const char*>(advance.data()), advance.size());
        }
        return out;
    }

    bool appendGlyph(uint16_t code, std::string_view tileBytes, uint8_t adv, std::string& err) {
        if (!isSafeCarrierCode(code)) {
            err = "Unsafe carrier code";
            return false;
        }
        const uint16_t slot = fntSlotIndex(code);
        if (slot >= kFntTableWords || table[slot] != kFntMissing) {
            err = "Carrier slot already occupied";
            return false;
        }
        if (count >= kFntMissing - 1) {
            err = "FNT glyph capacity exhausted";
            return false;
        }
        if (tileBytes.size() != stride) {
            err = "FNT tile byte size mismatch";
            return false;
        }
        table[slot] = count;
        ++count;
        pixels.append(tileBytes.data(), tileBytes.size());
        if (extended) {
            advance[slot] = std::clamp<uint8_t>(adv, 4, static_cast<uint8_t>(width));
        }
        return true;
    }
};

// Rasterizes a single BMP Unicode character via GDI 4x supersampling into an MBAACC FNT tile.
inline bool rasterizeFntGlyph(const std::string& lang,
                              uint32_t cp,
                              uint16_t targetW,
                              uint16_t targetH,
                              uint8_t group,
                              std::string& outTile,
                              uint8_t& outAdvance,
                              std::string& err) {
    if (cp == 0 || cp > 0xFFFFu) {
        err = "Only BMP Unicode characters (U+0001..U+FFFF) are supported in bitmap fonts";
        return false;
    }
    const int scale = 4;
    const int hiW = static_cast<int>(targetW) * scale;
    const int hiH = static_cast<int>(targetH) * scale;

    HDC hdc = CreateCompatibleDC(nullptr);
    if (!hdc) {
        err = "CreateCompatibleDC failed";
        return false;
    }
    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = hiW;
    bmi.bmiHeader.biHeight = -hiH; // top-down
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HBITMAP hbmp = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!hbmp || !bits) {
        if (hbmp) DeleteObject(hbmp);
        DeleteDC(hdc);
        err = "CreateDIBSection failed";
        return false;
    }
    HGDIOBJ oldBmp = SelectObject(hdc, hbmp);

    const wchar_t* faceName = L"Segoe UI";
    int fontPx = (targetH == 24) ? 74 : (hiH - 4);
    int weight = FW_SEMIBOLD;
    if (lang == "zh") {
        faceName = L"Microsoft YaHei";
        fontPx = (targetH == 24) ? 86 : (hiH - 2);
        weight = FW_NORMAL;
    } else if (lang == "kor") {
        faceName = L"Malgun Gothic";
        fontPx = (targetH == 24) ? 84 : (hiH - 2);
        weight = FW_NORMAL;
    } else if (lang == "jpn") {
        faceName = L"Yu Gothic";
        fontPx = (targetH == 24) ? 84 : (hiH - 2);
    }

    HFONT hfont = CreateFontW(-fontPx, 0, 0, 0, weight, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS,
                              ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, faceName);
    HGDIOBJ oldFont = hfont ? SelectObject(hdc, hfont) : nullptr;

    std::memset(bits, 0, static_cast<size_t>(hiW) * static_cast<size_t>(hiH) * 4);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(255, 255, 255));

    wchar_t wch = static_cast<wchar_t>(cp);
    RECT rc{0, 0, hiW, hiH};
    DrawTextW(hdc, &wch, 1, &rc, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
    GdiFlush();

    // Measure tight ink bounds to center/fit cleanly and derive proportional advance for extended fonts
    const auto* px32 = static_cast<const uint8_t*>(bits);
    int minX = hiW, minY = hiH, maxX = -1, maxY = -1;
    for (int y = 0; y < hiH; ++y) {
        for (int x = 0; x < hiW; ++x) {
            uint8_t v = px32[(static_cast<size_t>(y) * hiW + x) * 4 + 1];
            if (v > 8) {
                if (x < minX) minX = x;
                if (y < minY) minY = y;
                if (x > maxX) maxX = x;
                if (y > maxY) maxY = y;
            }
        }
    }

    // Downsample 4x4 -> targetW x targetH grayscale coverage
    std::vector<uint8_t> gray(static_cast<size_t>(targetW) * targetH, 0);
    for (int y = 0; y < static_cast<int>(targetH); ++y) {
        for (int x = 0; x < static_cast<int>(targetW); ++x) {
            unsigned sum = 0;
            for (int dy = 0; dy < scale; ++dy) {
                for (int dx = 0; dx < scale; ++dx) {
                    int sx = x * scale + dx;
                    int sy = y * scale + dy;
                    sum += px32[(static_cast<size_t>(sy) * hiW + sx) * 4 + 1];
                }
            }
            gray[static_cast<size_t>(y) * targetW + x] = static_cast<uint8_t>(sum / (scale * scale));
        }
    }

    if (maxX >= minX) {
        int inkW = (maxX - minX + 1 + scale - 1) / scale;
        outAdvance = static_cast<uint8_t>(std::clamp(inkW + 3, 6, static_cast<int>(targetW)));
    } else {
        outAdvance = static_cast<uint8_t>(targetW / 3);
    }

    if (oldFont) SelectObject(hdc, oldFont);
    if (hfont) DeleteObject(hfont);
    SelectObject(hdc, oldBmp);
    DeleteObject(hbmp);
    DeleteDC(hdc);

    // Pack to MBAACC native FNT tile format (4-bit grayscale or 1-bit monochrome)
    outTile.clear();
    if (group == 2) {
        outTile.reserve(gray.size() / 2);
        for (size_t i = 0; i + 1 < gray.size(); i += 2) {
            uint8_t hi = static_cast<uint8_t>((gray[i] + 8) / 17);
            uint8_t lo = static_cast<uint8_t>((gray[i + 1] + 8) / 17);
            outTile.push_back(static_cast<char>((hi << 4) | lo));
        }
    } else if (group == 8) {
        outTile.reserve(gray.size() / 8);
        for (size_t i = 0; i + 7 < gray.size(); i += 8) {
            uint8_t byte = 0;
            for (size_t b = 0; b < 8; ++b) {
                if (gray[i + b] >= 72) byte |= static_cast<uint8_t>(1u << (7 - b));
            }
            outTile.push_back(static_cast<char>(byte));
        }
    } else {
        err = "Unsupported FNT pixel group";
        return false;
    }
    return true;
}

// Persistent custom glyph registry saved in <releaseRoot>/loctool_glyphs.json
// so any user-added characters outside the frozen tables decode cleanly on future launches.
struct DynamicGlyphStore {
    // lang -> (carrierCode -> cp)
    std::map<std::string, std::map<uint16_t, uint32_t>> byLang;
    bool dirty = false;

    static fs::path storePath(const fs::path& releaseRoot) {
        return releaseRoot / L"loctool_glyphs.json";
    }

    void load(const fs::path& releaseRoot) {
        byLang.clear();
        dirty = false;
        fs::path p = storePath(releaseRoot);
        if (!isRegularFileSafe(p)) return;
        std::string raw, err;
        if (!readAllBytes(p, raw, err)) return;
        try {
            nlohmann::json j = nlohmann::json::parse(raw);
            if (!j.is_object()) return;
            for (auto it = j.begin(); it != j.end(); ++it) {
                if (!it.value().is_object()) continue;
                auto& dst = byLang[it.key()];
                for (auto cit = it.value().begin(); cit != it.value().end(); ++cit) {
                    if (cit.key().size() == 4 && cit.value().is_number_unsigned()) {
                        uint16_t code = static_cast<uint16_t>(std::stoul(cit.key(), nullptr, 16));
                        uint32_t cp = cit.value().get<uint32_t>();
                        dst[code] = cp;
                    }
                }
            }
        } catch (...) {
        }
    }

    bool saveIfDirty(const fs::path& releaseRoot, std::string& err) {
        if (!dirty) return true;
        nlohmann::json j = nlohmann::json::object();
        for (const auto& [lang, m] : byLang) {
            nlohmann::json lm = nlohmann::json::object();
            for (const auto& [code, cp] : m) {
                char hex[8];
                snprintf(hex, sizeof(hex), "%04x", static_cast<unsigned>(code));
                lm[hex] = cp;
            }
            j[lang] = std::move(lm);
        }
        if (!writeFileAtomic(storePath(releaseRoot), j.dump(2) + "\n", err)) return false;
        dirty = false;
        return true;
    }

    void add(const std::string& lang, uint16_t code, uint32_t cp) {
        byLang[lang][code] = cp;
        dirty = true;
    }

    bool findCodeForCp(const std::string& lang, uint32_t cp, uint16_t& outCode) const {
        auto it = byLang.find(lang);
        if (it == byLang.end()) return false;
        for (const auto& [code, c] : it->second) {
            if (c == cp) {
                outCode = code;
                return true;
            }
        }
        return false;
    }

    bool findCpForCode(const std::string& lang, uint16_t code, uint32_t& outCp) const {
        auto it = byLang.find(lang);
        if (it == byLang.end()) return false;
        auto cit = it->second.find(code);
        if (cit == it->second.end()) return false;
        outCp = cit->second;
        return true;
    }
};

// Manages loading & patching a language's .fnt files on demand during a text save transaction.
struct FntPatchSession {
    fs::path releaseRoot;
    fs::path revDir;
    std::string lang;
    DynamicGlyphStore* dynStore = nullptr;
    bool loaded = false;
    bool modified = false;
    std::vector<std::pair<std::string, ParsedFnt>> fonts; // (relPath, parsed)

    bool ensureLoaded(std::string& err) {
        if (loaded) return true;
        fonts.clear();
        std::vector<std::string> rels;
        if (lang == "zh" || lang == "kor") {
            rels = {lang + "/base/font.fnt", lang + "/base/fontl.fnt", lang + "/base/fonts.fnt"};
        } else if (lang == "rus" || lang == "fra" || lang == "spa") {
            rels = {lang + "/base/fontl_eng.fnt"};
        } else {
            err = "Dynamic font patching is not supported for stock language: " + lang;
            return false;
        }
        for (const auto& rel : rels) {
            std::string raw;
            if (!readAllBytes(revDir / toWide(rel), raw, err)) return false;
            ParsedFnt f;
            if (!f.parse(raw, err)) {
                err = rel + ": " + err;
                return false;
            }
            fonts.emplace_back(rel, std::move(f));
        }
        loaded = true;
        return true;
    }

    bool allocateAndAppendGlyph(uint32_t cp, uint16_t& outCode, std::string& err) {
        if (dynStore && dynStore->findCodeForCp(lang, cp, outCode)) return true;
        if (!ensureLoaded(err)) return false;

        static const std::vector<uint16_t> kOrder = buildCarrierOrder();
        uint16_t chosen = 0;
        for (uint16_t code : kOrder) {
            const uint16_t slot = fntSlotIndex(code);
            bool freeAll = true;
            for (const auto& [_, f] : fonts) {
                if (f.table[slot] != kFntMissing || (f.extended && f.advance[slot] != 0)) {
                    freeAll = false;
                    break;
                }
            }
            if (freeAll) {
                chosen = code;
                break;
            }
        }
        if (chosen == 0) {
            err = "No free carrier slots remain in " + lang + " bitmap fonts";
            return false;
        }

        // Rasterize and append into every font file of this language (24x24 & 8x8)
        for (auto& [rel, f] : fonts) {
            std::string tile;
            uint8_t adv = 24;
            if (!rasterizeFntGlyph(lang, cp, f.width, f.height, f.group, tile, adv, err)) {
                return false;
            }
            if (!f.appendGlyph(chosen, tile, adv, err)) {
                err = rel + ": " + err;
                return false;
            }
        }
        modified = true;
        outCode = chosen;
        if (dynStore) dynStore->add(lang, chosen, cp);
        return true;
    }

    void collectUpdates(std::vector<std::pair<std::string, std::string>>& outUpdates) const {
        if (!modified) return;
        for (const auto& [rel, f] : fonts) {
            outUpdates.emplace_back(rel, f.serialize());
        }
    }
};

} // namespace loctool
