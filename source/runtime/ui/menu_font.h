#pragma once
#include "../core/font_runtime.h"
#include "../core/image_decode.h"
#include "../core/stockpac.h"
#include "../i18n/gdi.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string_view>
#include <vector>

// Unified MBAACC menu typography engine:
// - Eng/Jpn menu labels render from stock grp/system/dbgfnt02.png (16x16 tiles, plus a
//   synthetic middle dot for U+00B7) with the exact pair_step kerning used by
//   trilang_base_ui.py. Mixed Jpn/Eng titles composite stock DBGFNT02 for English tokens
//   alongside bold-oblique DirectWrite for Japanese runs, horizontally scaling cleanly to
//   maxWidth without losing DBGFNT02.
// - Localized runtime menu labels (zh/kor/rus/fra/spa) render strictly in one unified
//   bold-oblique system vector typeface (no inline DBGFNT02 mashup): zh uses Microsoft YaHei
//   (via i18n::fontFace for deterministic behavior on all Windows machines), kor uses Malgun
//   Gothic, rus/fra/spa use Arial.
// - Body text, hints, nicknames, and 1x gallery bars keep Style::Ui.
namespace mbaa::menu_font {

// --- Constants & Basic Predicates ---

enum class Style : uint8_t { Ui = 0, Menu = 1 };

inline constexpr int kMaxWidth = 4096;
inline constexpr int kMaxHeight = 256;
inline constexpr int kMaxPx = 256;

inline constexpr bool validLang(i18n::AppLang lang) noexcept {
    return static_cast<unsigned>(lang) < std::size(i18n::locales);
}

inline constexpr Style defaultStyle(int height) noexcept {
    return height > 24 ? Style::Menu : Style::Ui;
}

inline constexpr int borderPad(int height) noexcept {
    return height >= 32 ? 2 : 0;
}

inline bool validDimensions(int maxWidth, int px, int height) noexcept {
    return maxWidth >= 8 && maxWidth <= kMaxWidth && px >= 1 && px <= kMaxPx && height >= 1 &&
           height <= kMaxHeight;
}

inline bool checkedPixelCount(int width, int height, size_t& outCount) noexcept {
    if (width <= 0 || height <= 0 || width > kMaxWidth || height > kMaxHeight) {
        outCount = 0;
        return false;
    }
    outCount = size_t(width) * size_t(height);
    return true;
}

inline bool isAsciiLetter(wchar_t c) noexcept {
    return (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z');
}

inline bool isAsciiGraph(wchar_t c) noexcept {
    return c >= 0x21 && c <= 0x7E;
}

// --- Font Face Selection & Pixel Surface Utilities ---

inline void clearOuterBorder(std::vector<uint32_t>& pixels, int width, int height) noexcept {
    size_t pixelCount = 0;
    if (height < 32 || width < 3 || !checkedPixelCount(width, height, pixelCount) ||
        pixels.size() < pixelCount) {
        return;
    }
    const size_t w = size_t(width);
    std::fill_n(pixels.data(), w, 0u);
    std::fill_n(pixels.data() + size_t(height - 1) * w, w, 0u);
    for (int y = 1; y < height - 1; ++y) {
        const size_t row = size_t(y) * w;
        pixels[row] = 0u;
        pixels[row + w - 1] = 0u;
    }
}

inline mbaa::font::Face gdiFace(i18n::AppLang lang) noexcept {
    const auto safeLang = validLang(lang) ? lang : i18n::AppLang::Jpn;
    const auto base = i18n::fontFace(safeLang);
    if (safeLang == i18n::AppLang::Rus || safeLang == i18n::AppLang::Fra ||
        safeLang == i18n::AppLang::Spa || safeLang == i18n::AppLang::Eng) {
        return {L"Arial", base.charset, base.locale};
    }
    if (safeLang == i18n::AppLang::Jpn) {
        // Prefer full-width Yu Gothic Bold (matching offline YuGothB.ttc) over thin Yu Gothic UI.
        return {L"Yu Gothic", base.charset, base.locale};
    }
    return base;
}

// --- Stock DBGFNT02 Bitmap Atlas Engine ---

// Stock DBGFNT02 atlas (grp/system/dbgfnt02.png in 0003.p: 256x256, 16x16 tiles, ASCII 33..126)
// plus one synthetic centered middle-dot tile (index 94) for U+00B7 in English quote rows.
struct DbgFont {
    static constexpr int kAsciiCount = 94;
    static constexpr int kDotTile = 94;
    static constexpr int kTileCount = 95;
    static constexpr int kMaxNaturalWidth = 4096;

    struct Tile {
        std::array<uint8_t, 256> alpha{};
        int left = 16;
        int right = 0;
        std::array<int8_t, 16> first1{};
        std::array<int8_t, 16> last1{};
        std::array<int8_t, 16> first128{};
        std::array<int8_t, 16> last128{};
    };

    std::array<Tile, kTileCount> tiles{};
    std::array<std::array<int8_t, kTileCount>, kTileCount> pairSteps{};
    std::atomic<uint8_t> loadState{0}; // 0=uninitialized, 1=loaded, 2=failed
    std::mutex lock;

    static DbgFont& instance() noexcept {
        static DbgFont font;
        return font;
    }

    static int mapTile(wchar_t wc) noexcept {
        if (wc >= 0x21 && wc <= 0x7E) {
            return int(wc - 33);
        }
        switch (wc) {
        case 0x00B7: // middle dot '·'
            return kDotTile;
        case 0x00D7: // multiplication sign '×'
            return int('x' - 33);
        case 0x2018:
        case 0x2019: // curly single quotes
            return int('\'' - 33);
        case 0x201C:
        case 0x201D: // curly double quotes
            return int('"' - 33);
        case 0x2013:
        case 0x2014: // en-dash / em-dash
            return int('-' - 33);
        default:
            return -1;
        }
    }

    template <class Sample> static void computeEdgesFrom(Tile& t, Sample sample) noexcept {
        t.left = 16;
        t.right = 0;
        for (int y = 0; y < 16; ++y) {
            int f1 = 16, l1 = -1, f128 = 16, l128 = -1;
            for (int x = 0; x < 16; ++x) {
                const uint8_t a = sample(x, y);
                if (a >= 1u) {
                    if (f1 == 16) {
                        f1 = x;
                    }
                    l1 = x;
                    if (x < t.left) {
                        t.left = x;
                    }
                    if (x + 1 > t.right) {
                        t.right = x + 1;
                    }
                }
                if (a >= 128u) {
                    if (f128 == 16) {
                        f128 = x;
                    }
                    l128 = x;
                }
            }
            t.first1[size_t(y)] = int8_t(f1);
            t.last1[size_t(y)] = int8_t(l1);
            t.first128[size_t(y)] = int8_t(f128);
            t.last128[size_t(y)] = int8_t(l128);
        }
    }

    int computePairStep(int leftIdx, int rightIdx) const noexcept {
        const char leftCh = leftIdx < kAsciiCount ? char(leftIdx + 33) : 0;
        const char rightCh = rightIdx < kAsciiCount ? char(rightIdx + 33) : 0;
        if ((leftCh == 'M' && rightCh == 'O') || (leftCh == 'O' && rightCh == 'D') ||
            (leftCh == 'D' && rightCh == 'E')) {
            return 14;
        }
        const bool bothUpper =
            (leftCh >= 'A' && leftCh <= 'Z') && (rightCh >= 'A' && rightCh <= 'Z');
        const int target = bothUpper ? 3 : 2;
        const Tile& a = tiles[size_t(leftIdx)];
        const Tile& b = tiles[size_t(rightIdx)];
        int step = 0;
        for (int y = 0; y < 16; ++y) {
            if (a.last1[size_t(y)] >= 0 && b.first1[size_t(y)] < 16) {
                step = (std::max)(step, int(a.last1[size_t(y)]) + 1 + 1 - int(b.first1[size_t(y)]));
            }
            if (a.last128[size_t(y)] >= 0 && b.first128[size_t(y)] < 16) {
                step = (std::max)(step,
                                  int(a.last128[size_t(y)]) + 1 + target -
                                      int(b.first128[size_t(y)]));
            }
        }
        return (std::min)(14, (std::max)(step, a.right - b.left - 1));
    }

    bool loadFromBitmap(const mbaa::image::Bitmap& bmp) noexcept {
        if (bmp.width != 256u || bmp.height != 256u || bmp.size() < 256u * 256u * 4u) {
            return false;
        }
        for (int n = 1; n <= kAsciiCount; ++n) {
            Tile& t = tiles[size_t(n - 1)];
            const int tx = (n % 16) * 16;
            const int ty = (n / 16) * 16;
            computeEdgesFrom(t, [&](int x, int y) noexcept {
                const uint8_t a =
                    bmp.pixels[(size_t(ty + y) * 256u + size_t(tx + x)) * 4u + 3u];
                t.alpha[size_t(y) * 16u + size_t(x)] = a;
                return a;
            });
            if (t.left >= t.right) {
                return false;
            }
        }
        // Build crisp DBGFNT02-matched centered middle dot '·' (U+00B7) at tile index 94.
        Tile& dot = tiles[size_t(kDotTile)];
        computeEdgesFrom(dot, [&](int x, int y) noexcept {
            uint8_t a = 0u;
            if (y >= 6 && y <= 9 && x >= 6 && x <= 9) {
                const bool corner = (y == 6 || y == 9) && (x == 6 || x == 9);
                a = corner ? 160u : 255u;
            }
            dot.alpha[size_t(y) * 16u + size_t(x)] = a;
            return a;
        });
        for (int l = 0; l < kTileCount; ++l) {
            for (int r = 0; r < kTileCount; ++r) {
                pairSteps[size_t(l)][size_t(r)] = int8_t(computePairStep(l, r));
            }
        }
        return true;
    }

    bool ensure() noexcept {
        const uint8_t s = loadState.load(std::memory_order_acquire);
        if (s != 0u) {
            return s == 1u;
        }
        std::lock_guard<std::mutex> guard(lock);
        const uint8_t cur = loadState.load(std::memory_order_relaxed);
        if (cur != 0u) {
            return cur == 1u;
        }
        bool ok = false;
        try {
            const auto bytes = stockpac::readShared(3, "grp/system/dbgfnt02.png");
            mbaa::image::Bitmap bmp;
            if (bytes && mbaa::image::decode(*bytes, bmp)) {
                ok = loadFromBitmap(bmp);
            }
        } catch (...) {
            ok = false;
        }
        loadState.store(ok ? 1u : 2u, std::memory_order_release);
        return ok;
    }

    int pairStepIdx(int leftIdx, int rightIdx) const noexcept {
        if (leftIdx < 0 || leftIdx >= kTileCount || rightIdx < 0 || rightIdx >= kTileCount) {
            return 14;
        }
        return int(pairSteps[size_t(leftIdx)][size_t(rightIdx)]);
    }

    struct Placement {
        int tileIdx;
        int x;
    };

    // Mirrors trilang_base_ui.py::stock_positions while also honoring multi-space runs
    // (e.g. "<  AUTO  >") and leading/trailing spaces without failing.
    int layout(std::wstring_view text, std::vector<Placement>* out) const {
        if (out) {
            out->clear();
        }
        int cursor = 0;
        int prevIdx = -1;
        int prevX = 0;
        int pendingSpaces = 0;
        bool hasGlyph = false;
        for (wchar_t wc : text) {
            if (wc == L' ') {
                ++pendingSpaces;
                if (pendingSpaces > kMaxNaturalWidth) {
                    if (out) {
                        out->clear();
                    }
                    return 0;
                }
                continue;
            }
            const int idx = mapTile(wc);
            if (idx < 0) {
                if (out) {
                    out->clear();
                }
                return 0;
            }
            if (!hasGlyph) {
                cursor = pendingSpaces * 8;
            } else if (pendingSpaces > 0) {
                const Tile& pt = tiles[size_t(prevIdx)];
                const Tile& nt = tiles[size_t(idx)];
                const int wordGap = 8 + (std::min)(14, pt.right + 2 - nt.left);
                cursor = prevX + wordGap + (pendingSpaces - 1) * 8;
            } else {
                cursor += pairStepIdx(prevIdx, idx);
            }
            if (cursor < 0 || cursor > kMaxNaturalWidth + 256) {
                if (out) {
                    out->clear();
                }
                return 0;
            }
            if (out) {
                out->push_back({idx, cursor});
            }
            prevIdx = idx;
            prevX = cursor;
            pendingSpaces = 0;
            hasGlyph = true;
        }
        if (!hasGlyph) {
            if (out) {
                out->clear();
            }
            return 0;
        }
        const int totalW = prevX + 16 + pendingSpaces * 8;
        if (totalW <= 0 || totalW > kMaxNaturalWidth) {
            if (out) {
                out->clear();
            }
            return 0;
        }
        return totalW;
    }

    static int effectiveGlyphHeight(int px, int height) noexcept {
        if (height <= 16) {
            return (std::max)(1, height);
        }
        if (int64_t(px) * 4 >= int64_t(height) * 3) {
            return height;
        }
        return std::clamp(int(double(px) * 1.18 + 0.5), 16, height);
    }

    static int scaledNaturalWidth(int natW, int glyphH) noexcept {
        const int64_t raw = (int64_t(natW) * int64_t(glyphH) + 8) / 16;
        return int(std::clamp<int64_t>(raw, 1, kMaxWidth));
    }

    static bool validDbgDimensions(int maxWidth, int px, int height) noexcept {
        return maxWidth > 0 && maxWidth <= kMaxWidth && px > 0 && px <= kMaxPx && height > 0 &&
               height <= kMaxHeight;
    }

    static bool computeScaledMetrics(int natW, int maxWidth, int px, int height, int& outWidth,
                                     int& outGlyphH, int& outPad, size_t& outPixels) noexcept {
        if (natW <= 0 || natW > kMaxNaturalWidth) {
            return false;
        }
        outGlyphH = effectiveGlyphHeight(px, height);
        outPad = borderPad(height);
        const int rawW = scaledNaturalWidth(natW, outGlyphH);
        outWidth = (std::min)(maxWidth, rawW + 2 * outPad);
        return checkedPixelCount(outWidth, height, outPixels);
    }

    int measureScaled(std::wstring_view text, int maxWidth, int px, int height) const noexcept {
        if (!validDbgDimensions(maxWidth, px, height)) {
            return 0;
        }
        int outW = 0, glyphH = 0, pad = 0;
        size_t pixelCount = 0;
        return computeScaledMetrics(layout(text, nullptr), maxWidth, px, height, outW, glyphH,
                                    pad, pixelCount)
                   ? outW
                   : 0;
    }

    bool rasterize(std::wstring_view text, int maxWidth, int px, int height,
                   std::vector<uint32_t>& outPixels, int& outWidth) const {
        outWidth = 0;
        if (!validDbgDimensions(maxWidth, px, height)) {
            return false;
        }
        std::vector<Placement> pos;
        const int natW = layout(text, &pos);
        int candidateW = 0, glyphH = 0, pad = 0;
        size_t pixelCount = 0;
        if (!computeScaledMetrics(natW, maxWidth, px, height, candidateW, glyphH, pad,
                                  pixelCount)) {
            return false;
        }
        static_assert(kMaxNaturalWidth + 1 <= 65535);
        const size_t stripStride = size_t(natW) + 2u;
        std::vector<uint8_t> strip(stripStride * 18u, 0u);
        for (const auto& p : pos) {
            const Tile& t = tiles[size_t(p.tileIdx)];
            for (int y = 0; y < 16; ++y) {
                if (t.last1[size_t(y)] < 0) {
                    continue;
                }
                const int rxStart = (std::max)(int(t.first1[size_t(y)]), -p.x);
                const int rxEnd = (std::min)(int(t.last1[size_t(y)]) + 1, natW - p.x);
                if (rxStart >= rxEnd) {
                    continue;
                }
                const uint8_t* tileRow = t.alpha.data() + size_t(y) * 16u;
                uint8_t* stripRow = strip.data() + size_t(y + 1) * stripStride + 1u;
                for (int x = rxStart; x < rxEnd; ++x) {
                    const uint8_t src = tileRow[size_t(x)];
                    uint8_t& dst = stripRow[size_t(p.x + x)];
                    if (src > dst) {
                        dst = src;
                    }
                }
            }
        }
        const int drawW = (std::max)(1, candidateW - 2 * pad);
        const int yOff = (height - glyphH) / 2;
        const int dyStart = (std::max)(0, -yOff);
        const int dyEnd = (std::min)(glyphH, height - yOff);
        const int dxEnd = (std::min)(drawW, candidateW - pad);
        outPixels.assign(pixelCount, 0u);
        outWidth = candidateW;

        if (dxEnd > 0 && dyStart < dyEnd) {
            struct XSample {
                uint16_t i0;
                uint16_t i1;
                float w0;
                float w1;
            };
            std::vector<XSample> xSamples(static_cast<size_t>(dxEnd));
            for (int dx = 0; dx < dxEnd; ++dx) {
                const float sx = (float(dx) + 0.5f) * float(natW) / float(drawW) - 0.5f;
                const int x0 = int(sx < 0.0f ? sx - 1.0f : sx);
                const float fx = sx - float(x0);
                xSamples[size_t(dx)] = {
                    static_cast<uint16_t>(std::clamp(x0 + 1, 0, natW + 1)),
                    static_cast<uint16_t>(std::clamp(x0 + 2, 0, natW + 1)),
                    1.0f - fx,
                    fx,
                };
            }
            for (int dy = dyStart; dy < dyEnd; ++dy) {
                const float sy = (float(dy) + 0.5f) * 16.0f / float(glyphH) - 0.5f;
                const int y0 = int(sy < 0.0f ? sy - 1.0f : sy);
                const float fy = sy - float(y0);
                const float oneMinusFy = 1.0f - fy;
                const uint8_t* topRow =
                    strip.data() + size_t(std::clamp(y0 + 1, 0, 17)) * stripStride;
                const uint8_t* botRow =
                    strip.data() + size_t(std::clamp(y0 + 2, 0, 17)) * stripStride;
                uint32_t* outRow =
                    outPixels.data() + size_t(yOff + dy) * size_t(outWidth) + size_t(pad);
                for (int dx = 0; dx < dxEnd; ++dx) {
                    const auto& xs = xSamples[size_t(dx)];
                    const float top = float(topRow[xs.i0]) * xs.w0 + float(topRow[xs.i1]) * xs.w1;
                    const float bot = float(botRow[xs.i0]) * xs.w0 + float(botRow[xs.i1]) * xs.w1;
                    const float v = top * oneMinusFy + bot * fy;
                    const int a = std::clamp(int((v - 18.0f) * 1.15f + 0.5f), 0, 255);
                    if (a > 0) {
                        outRow[size_t(dx)] = (uint32_t(a) << 24) | 0x00FEFEFEu;
                    }
                }
            }
        }
        clearOuterBorder(outPixels, outWidth, height);
        return true;
    }
};

// --- Mixed-Script Segmentation & Compositing Helpers ---

namespace detail {

enum class RunKind : uint8_t { Dbg, Vector, Space };

struct Segment {
    RunKind kind;
    std::wstring_view text;
};

// Split a jpn/eng mixed-script menu string into DBGFNT02 runs (any printable ASCII
// word containing at least one Latin letter, merging adjacent ASCII words across spaces),
// Vector (bold-oblique) runs, and explicit inter-script spaces.
inline bool splitMixedRuns(std::wstring_view text, std::vector<Segment>& out) {
    out.clear();
    bool anyAsciiLetter = false;
    for (wchar_t c : text) {
        if (isAsciiLetter(c)) {
            anyAsciiLetter = true;
            break;
        }
    }
    if (!anyAsciiLetter) {
        return false;
    }
    bool hasDbg = false;
    bool hasVec = false;
    size_t i = 0;
    const size_t n = text.size();

    // Linear-time ASCII token scan: always advances endOut to the end of the contiguous
    // ASCII graphic run and reports whether it contains at least one Latin letter.
    auto scanAsciiToken = [&](size_t pos, size_t& endOut) -> bool {
        size_t j = pos;
        bool letter = false;
        while (j < n && isAsciiGraph(text[j])) {
            if (isAsciiLetter(text[j])) {
                letter = true;
            }
            ++j;
        }
        endOut = j;
        return letter;
    };

    while (i < n) {
        size_t wordEnd = i;
        if (isAsciiGraph(text[i]) && scanAsciiToken(i, wordEnd)) {
            size_t runEnd = wordEnd;
            while (runEnd < n && text[runEnd] == L' ') {
                size_t spEnd = runEnd;
                while (spEnd < n && text[spEnd] == L' ') {
                    ++spEnd;
                }
                size_t nextWordEnd = spEnd;
                if (spEnd < n && isAsciiGraph(text[spEnd]) && scanAsciiToken(spEnd, nextWordEnd)) {
                    runEnd = nextWordEnd;
                } else {
                    break;
                }
            }
            out.push_back({RunKind::Dbg, text.substr(i, runEnd - i)});
            hasDbg = true;
            i = runEnd;
        } else if (text[i] == L' ') {
            size_t j = i;
            while (j < n && text[j] == L' ') {
                ++j;
            }
            out.push_back({RunKind::Space, text.substr(i, j - i)});
            i = j;
        } else {
            size_t j = wordEnd;
            while (j < n && text[j] != L' ') {
                if (isAsciiGraph(text[j])) {
                    size_t tokenEnd = j;
                    if (scanAsciiToken(j, tokenEnd)) {
                        break;
                    }
                    j = tokenEnd;
                    continue;
                }
                ++j;
            }
            out.push_back({RunKind::Vector, text.substr(i, j - i)});
            hasVec = true;
            i = j;
        }
    }
    return hasDbg && hasVec;
}

inline bool allowDbgFont(i18n::AppLang lang) noexcept {
    return lang == i18n::AppLang::Jpn || lang == i18n::AppLang::Eng;
}

// Keep descender headroom inside 3x menu cells (e.g. 36px in 48px) while preserving full cap height.
inline int menuVectorPx(int px, int height) noexcept {
    if (height >= 32 && int64_t(px) * 4 > int64_t(height) * 3) {
        return int((int64_t(height) * 3) / 4);
    }
    return px;
}

inline uint32_t boostMenuAlpha(uint32_t pixel) noexcept {
    const unsigned a = pixel >> 24;
    if (!a) {
        return 0u;
    }
    const unsigned boosted = (std::min)(255u, (a * 118u + 50u) / 100u);
    return (boosted << 24) | 0x00FEFEFEu;
}

inline bool rescaleHorizontal(const std::vector<uint32_t>& src, int srcW, int dstW, int height,
                              std::vector<uint32_t>& dst) {
    size_t srcPixels = 0;
    size_t dstPixels = 0;
    if (!checkedPixelCount(srcW, height, srcPixels) ||
        !checkedPixelCount(dstW, height, dstPixels) || src.size() < srcPixels) {
        dst.clear();
        return false;
    }
    dst.assign(dstPixels, 0u);
    struct Span {
        int ix0;
        int ix1;
        float firstW;
        float lastW;
        float weight;
    };
    std::vector<Span> spans(static_cast<size_t>(dstW));
    const float scale = float(srcW) / float(dstW);
    for (int dx = 0; dx < dstW; ++dx) {
        const float x0 = float(dx) * scale;
        const float x1 = float(dx + 1) * scale;
        const int ix0 = (std::max)(0, int(x0));
        const int ix1 = (std::min)(srcW - 1, int(x1));
        float firstW = 0.0f;
        float lastW = 0.0f;
        float weight = 0.0f;
        for (int sx = ix0; sx <= ix1; ++sx) {
            const float lo = (std::max)(x0, float(sx));
            const float hi = (std::min)(x1, float(sx + 1));
            const float w = hi - lo;
            if (w > 0.0f) {
                if (sx == ix0) {
                    firstW = w;
                } else if (sx == ix1) {
                    lastW = w;
                }
                weight += w;
            }
        }
        spans[size_t(dx)] = {ix0, ix1, firstW, lastW, weight};
    }
    for (int y = 0; y < height; ++y) {
        const uint32_t* srcRow = src.data() + size_t(y) * size_t(srcW);
        uint32_t* dstRow = dst.data() + size_t(y) * size_t(dstW);
        for (int dx = 0; dx < dstW; ++dx) {
            const auto& sp = spans[size_t(dx)];
            if (sp.weight <= 0.0f) {
                continue;
            }
            float sum = 0.0f;
            if (sp.firstW > 0.0f) {
                sum += float(srcRow[size_t(sp.ix0)] >> 24) * sp.firstW;
            }
            for (int sx = sp.ix0 + 1; sx < sp.ix1; ++sx) {
                sum += float(srcRow[size_t(sx)] >> 24);
            }
            if (sp.ix1 > sp.ix0 && sp.lastW > 0.0f) {
                sum += float(srcRow[size_t(sp.ix1)] >> 24) * sp.lastW;
            }
            const int a = std::clamp(int(sum / sp.weight + 0.5f), 0, 255);
            if (a > 0) {
                dstRow[size_t(dx)] = (uint32_t(a) << 24) | 0x00FEFEFEu;
            }
        }
    }
    return true;
}

struct MixedPlan {
    struct Item {
        RunKind kind;
        std::wstring_view text;
        int x{};
        int width{};
        int advance{};
        mbaa::font::Layout vecLayout;
    };
    std::vector<Item> items;
    int totalWidth{};
    size_t fullPixels{};
};

inline bool buildMixedPlan(mbaa::font::ComPtr<IDWriteFactory>& factory, const DbgFont& dbg,
                           i18n::AppLang lang, const std::vector<Segment>& segs, int px, int height,
                           MixedPlan& plan) {
    plan.items.clear();
    plan.totalWidth = 0;
    plan.fullPixels = 0;
    if (px <= 0 || px > kMaxPx || height <= 0 || height > kMaxHeight) {
        return false;
    }
    const auto face = gdiFace(lang);
    const int vecPx = menuVectorPx(px, height);
    const int glyphH = DbgFont::effectiveGlyphHeight(px, height);
    const int spaceStep = int((std::max<int64_t>)(4, (int64_t(glyphH) * 7 + 12) / 24));
    const int scriptGap = (std::max)(2, glyphH / 12);
    const int pad = borderPad(height);
    constexpr int kUnclampedBudget = kMaxWidth;
    int64_t cursor = pad;
    int64_t maxRight = pad;
    RunKind prevKind = RunKind::Space;

    for (const auto& seg : segs) {
        if (prevKind != RunKind::Space && seg.kind != RunKind::Space && prevKind != seg.kind) {
            cursor += scriptGap;
        }
        if (cursor + pad > kUnclampedBudget) {
            return false;
        }
        MixedPlan::Item item{};
        item.kind = seg.kind;
        item.text = seg.text;
        item.x = int(cursor);
        if (seg.kind == RunKind::Space) {
            const int64_t remaining = int64_t(kUnclampedBudget - pad) - cursor;
            if (remaining < 0 || seg.text.size() > size_t(remaining / spaceStep)) {
                return false;
            }
            const int adv = int(int64_t(spaceStep) * int64_t(seg.text.size()));
            item.advance = adv;
            item.width = adv;
            cursor += adv;
            maxRight = (std::max)(maxRight, cursor);
        } else if (seg.kind == RunKind::Dbg) {
            const int natW = dbg.layout(seg.text, nullptr);
            if (natW <= 0 || natW > DbgFont::kMaxNaturalWidth) {
                return false;
            }
            const int64_t scaledW = (int64_t(natW) * int64_t(glyphH) + 8) / 16;
            if (scaledW < 1 || scaledW + 2 * pad > kUnclampedBudget) {
                return false;
            }
            item.width = int(scaledW);
            item.advance = item.width;
            cursor += item.advance;
            maxRight = (std::max)(maxRight, cursor);
        } else {
            if (!item.vecLayout.measure(factory, face, seg.text, kUnclampedBudget, vecPx, height,
                                        DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STYLE_OBLIQUE) ||
                item.vecLayout.width <= 0 || item.vecLayout.advanceWidth <= 0) {
                return false;
            }
            item.x = int((std::max<int64_t>)(0, cursor - item.vecLayout.drawOffsetX));
            item.width = item.vecLayout.width;
            item.advance = item.vecLayout.advanceWidth;
            cursor = int64_t(item.x) + item.vecLayout.drawOffsetX + item.advance;
            maxRight = (std::max)(maxRight, int64_t(item.x) + item.width);
        }
        if ((std::max)(cursor, maxRight) + pad > kUnclampedBudget) {
            return false;
        }
        prevKind = seg.kind;
        plan.items.push_back(std::move(item));
    }
    const int totalW = int(maxRight + pad);
    size_t pixelCount = 0;
    if (!checkedPixelCount(totalW, height, pixelCount)) {
        return false;
    }
    plan.totalWidth = totalW;
    plan.fullPixels = pixelCount;
    return true;
}

inline bool blitMax(const std::vector<uint32_t>& src, int srcW, int srcStart, int copyW,
                    std::vector<uint32_t>& dst, int dstW, int dstX, int height,
                    bool boost) noexcept {
    if (srcW <= 0 || dstW <= 0 || height <= 0 || srcStart < 0 || copyW <= 0 ||
        srcStart + copyW > srcW || src.size() < size_t(srcW) * size_t(height) ||
        dst.size() < size_t(dstW) * size_t(height)) {
        return false;
    }
    const int xBegin = (std::max)(0, -dstX);
    const int xEnd = (std::min)(copyW, dstW - dstX);
    if (xBegin >= xEnd) {
        return true;
    }
    for (int y = 0; y < height; ++y) {
        const uint32_t* srcRow = src.data() + size_t(y) * size_t(srcW) + size_t(srcStart);
        uint32_t* dstRow = dst.data() + size_t(y) * size_t(dstW);
        for (int x = xBegin; x < xEnd; ++x) {
            uint32_t sp = srcRow[size_t(x)];
            if (boost) {
                sp = boostMenuAlpha(sp);
            }
            uint32_t& dp = dstRow[size_t(dstX + x)];
            if ((sp >> 24) > (dp >> 24)) {
                dp = sp;
            }
        }
    }
    return true;
}

inline bool rasterizeMixed(mbaa::font::ComPtr<IDWriteFactory>& factory, const DbgFont& dbg,
                           const MixedPlan& plan, int maxWidth, int px, int height,
                           std::vector<uint32_t>& outPixels, int& outWidth) {
    const int fullW = plan.totalWidth;
    if (!plan.fullPixels) {
        return false;
    }
    std::vector<uint32_t> full(plan.fullPixels, 0u);
    std::vector<uint32_t> tmp;
    const int pad = borderPad(height);
    for (const auto& item : plan.items) {
        if (item.kind == RunKind::Space) {
            continue;
        }
        int segW = 0;
        if (item.kind == RunKind::Dbg) {
            if (!dbg.rasterize(item.text, item.width + 2 * pad, px, height, tmp, segW)) {
                return false;
            }
            const int copyW = (std::min)(item.width, segW - 2 * pad);
            if (!blitMax(tmp, segW, pad, copyW, full, fullW, item.x, height, false)) {
                return false;
            }
        } else {
            if (!item.vecLayout.rasterize(factory.Get(), tmp)) {
                return false;
            }
            segW = item.vecLayout.width;
            if (!blitMax(tmp, segW, 0, segW, full, fullW, item.x, height, true)) {
                return false;
            }
        }
    }
    if (fullW <= maxWidth) {
        outPixels = std::move(full);
        outWidth = fullW;
    } else {
        if (!rescaleHorizontal(full, fullW, maxWidth, height, outPixels)) {
            return false;
        }
        outWidth = maxWidth;
    }
    clearOuterBorder(outPixels, outWidth, height);
    return true;
}

} // namespace detail

// --- Public Measure & Rasterize Entry Points ---

inline int measure(mbaa::font::ComPtr<IDWriteFactory>& factory, i18n::AppLang lang,
                   std::wstring_view text, int maxWidth, int px, int height, Style style) {
    if (text.empty() || !validLang(lang) || !validDimensions(maxWidth, px, height)) {
        return 0;
    }
    if (style == Style::Menu) {
        if (detail::allowDbgFont(lang)) {
            auto& dbg = DbgFont::instance();
            if (dbg.ensure()) {
                if (const int w = dbg.measureScaled(text, maxWidth, px, height)) {
                    return w;
                }
                std::vector<detail::Segment> segs;
                if (detail::splitMixedRuns(text, segs)) {
                    detail::MixedPlan plan;
                    if (detail::buildMixedPlan(factory, dbg, lang, segs, px, height, plan)) {
                        return (std::min)(maxWidth, plan.totalWidth);
                    }
                }
            }
        }
        mbaa::font::Layout run;
        return run.measure(factory, gdiFace(lang), text, maxWidth,
                           detail::menuVectorPx(px, height), height, DWRITE_FONT_WEIGHT_BOLD,
                           DWRITE_FONT_STYLE_OBLIQUE)
                   ? run.width
                   : 0;
    }
    mbaa::font::Layout run;
    return run.measure(factory, i18n::fontFace(lang), text, maxWidth, px, height) ? run.width : 0;
}

inline bool rasterize(mbaa::font::ComPtr<IDWriteFactory>& factory, i18n::AppLang lang,
                      std::wstring_view text, int maxWidth, int px, int height, Style style,
                      std::vector<uint32_t>& outPixels, int& outWidth) {
    outWidth = 0;
    if (text.empty() || !validLang(lang) || !validDimensions(maxWidth, px, height)) {
        return false;
    }
    if (style == Style::Menu) {
        if (detail::allowDbgFont(lang)) {
            auto& dbg = DbgFont::instance();
            if (dbg.ensure()) {
                if (dbg.rasterize(text, maxWidth, px, height, outPixels, outWidth)) {
                    return true;
                }
                std::vector<detail::Segment> segs;
                if (detail::splitMixedRuns(text, segs)) {
                    detail::MixedPlan plan;
                    if (detail::buildMixedPlan(factory, dbg, lang, segs, px, height, plan)) {
                        return detail::rasterizeMixed(factory, dbg, plan, maxWidth, px, height,
                                                      outPixels, outWidth);
                    }
                }
            }
        }
        mbaa::font::Layout run;
        if (!run.measure(factory, gdiFace(lang), text, maxWidth,
                         detail::menuVectorPx(px, height), height, DWRITE_FONT_WEIGHT_BOLD,
                         DWRITE_FONT_STYLE_OBLIQUE) ||
            !run.rasterize(factory.Get(), outPixels)) {
            return false;
        }
        outWidth = run.width;
        for (auto& px32 : outPixels) {
            px32 = detail::boostMenuAlpha(px32);
        }
        clearOuterBorder(outPixels, outWidth, height);
        return true;
    }
    mbaa::font::Layout run;
    if (!run.measure(factory, i18n::fontFace(lang), text, maxWidth, px, height) ||
        !run.rasterize(factory.Get(), outPixels)) {
        return false;
    }
    outWidth = run.width;
    return true;
}

} // namespace mbaa::menu_font
