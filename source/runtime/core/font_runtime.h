#pragma once
// DirectWrite grayscale text rasterizer and GDI ink-scanning canvas for runtime fonts/nameplates.
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <algorithm>
#include <climits>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <vector>
#pragma comment(lib, "dwrite.lib")
#pragma comment(lib, "gdi32.lib")

namespace mbaa::font {
// --- Shared Face & Coverage Mask Helpers ---
using Microsoft::WRL::ComPtr;
struct Face {
    const wchar_t* family;
    BYTE charset;
    const wchar_t* locale;
};
inline constexpr uint32_t whiteMask(uint32_t alpha) noexcept {
    return (alpha << 24) | 0x00ffffffu;
}

// --- DirectWrite Shaping & Grayscale Rasterizer ---

// IDWriteTextLayout shapes the complete run, including script fallback.
// The GDI interop target is a top-down 32-bit DIB. A grayscale coverage
// texture avoids ClearType fringes after resizing and works on dark backdrops.
struct Renderer final : IDWriteTextRenderer {
    ComPtr<IDWriteBitmapRenderTarget> target;
    ComPtr<IDWriteRenderingParams> params;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id, void** out) override {
        if (!out) {
            return E_POINTER;
        }
        *out = nullptr;
        if (id != __uuidof(IUnknown) && id != __uuidof(IDWritePixelSnapping) &&
            id != __uuidof(IDWriteTextRenderer)) {
            return E_NOINTERFACE;
        }
        *out = static_cast<IDWriteTextRenderer*>(this);
        AddRef();
        return S_OK;
    }
    ULONG STDMETHODCALLTYPE AddRef() override {
        return 1;
    }
    ULONG STDMETHODCALLTYPE Release() override {
        return 1;
    }
    HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void*, BOOL* v) override {
        if (!v) {
            return E_POINTER;
        }
        *v = FALSE;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentTransform(void*, DWRITE_MATRIX* t) override {
        return target ? target->GetCurrentTransform(t) : E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void*, FLOAT* v) override {
        if (!v) {
            return E_POINTER;
        }
        *v = 1;
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawGlyphRun(void*, FLOAT x, FLOAT y, DWRITE_MEASURING_MODE mode,
                                           const DWRITE_GLYPH_RUN* run,
                                           const DWRITE_GLYPH_RUN_DESCRIPTION*,
                                           IUnknown*) override {
        return target ? target->DrawGlyphRun(x, y, mode, run, params.Get(), RGB(255, 255, 255))
                      : E_UNEXPECTED;
    }
    HRESULT STDMETHODCALLTYPE DrawUnderline(void*, FLOAT, FLOAT, const DWRITE_UNDERLINE*,
                                            IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawStrikethrough(void*, FLOAT, FLOAT, const DWRITE_STRIKETHROUGH*,
                                                IUnknown*) override {
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DrawInlineObject(void* ctx, FLOAT x, FLOAT y,
                                               IDWriteInlineObject* obj, BOOL side, BOOL rtl,
                                               IUnknown* effect) override {
        return obj ? obj->Draw(ctx, this, x, y, side, rtl, effect) : E_POINTER;
    }
};

// Layout is valid for the complete shaped run. Width probes stop after GetMetrics.
struct Layout {
    ComPtr<IDWriteTextLayout> layout;
    int width{}, height{};
    int drawOffsetX = 2;
    int advanceWidth{};

    bool measure(ComPtr<IDWriteFactory>& factory, Face face, std::wstring_view text, int maxWidth,
                 int px, int lineHeight,
                 DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_SEMI_BOLD,
                 DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL) {
        layout.Reset();
        width = height = advanceWidth = 0;
        if (maxWidth <= 0 || px <= 0 || lineHeight <= 0 || !face.family || !face.locale) {
            return false;
        }
        if constexpr (sizeof(size_t) > sizeof(UINT32)) {
            if (text.size() > UINT32_MAX) {
                return false;
            }
        }
        if (!factory &&
            FAILED(DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                                       reinterpret_cast<IUnknown**>(factory.GetAddressOf())))) {
            return false;
        }
        ComPtr<IDWriteTextFormat> format;
        if (FAILED(factory->CreateTextFormat(face.family, nullptr, weight, style,
                                             DWRITE_FONT_STRETCH_NORMAL, float(px), face.locale,
                                             &format))) {
            return false;
        }
        format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
        format->SetParagraphAlignment(DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
        ComPtr<IDWriteInlineObject> ellipsis;
        DWRITE_TRIMMING trim{DWRITE_TRIMMING_GRANULARITY_CHARACTER, 0, 0};
        if (SUCCEEDED(factory->CreateEllipsisTrimmingSign(format.Get(), &ellipsis))) {
            format->SetTrimming(&trim, ellipsis.Get());
        }
        const bool oblique = (style == DWRITE_FONT_STYLE_OBLIQUE || style == DWRITE_FONT_STYLE_ITALIC);
        drawOffsetX = oblique ? (std::max)(2, px / 12 + 2) : 2;
        const int extraRight = oblique ? (px / 4 + 4) : 3;
        const int layoutBudget = (std::max)(4, maxWidth - drawOffsetX - extraRight);
        DWRITE_TEXT_METRICS metrics{};
        const wchar_t* textPtr = text.empty() ? L"" : text.data();
        if (FAILED(factory->CreateTextLayout(textPtr, static_cast<UINT32>(text.size()),
                                             format.Get(), float(layoutBudget), float(lineHeight),
                                             &layout)) ||
            FAILED(layout->GetMetrics(&metrics))) {
            layout.Reset();
            return false;
        }
        constexpr float kMaxIntFloat = 2147483648.0f;
        const float rawAdvance = metrics.width >= 0.f ? metrics.width + 0.99f : 0.f;
        advanceWidth =
            rawAdvance >= kMaxIntFloat ? INT_MAX : (std::max)(1, static_cast<int>(rawAdvance));
        width = static_cast<int>(
            (std::min<int64_t>)(maxWidth, int64_t(drawOffsetX) + advanceWidth + extraRight));
        height = lineHeight;
        return true;
    }

    bool rasterize(IDWriteFactory* factory, std::vector<uint32_t>& pixels) const {
        if (!factory || !layout || width <= 0 || height <= 0 || width > 16384 || height > 16384 ||
            uint64_t(width) * uint64_t(height) > 64u * 1024 * 1024) {
            return false;
        }
        ComPtr<IDWriteGdiInterop> interop;
        if (FAILED(factory->GetGdiInterop(&interop))) {
            return false;
        }
        Renderer renderer;
        if (FAILED(interop->CreateBitmapRenderTarget(nullptr, width, height, &renderer.target)) ||
            FAILED(factory->CreateCustomRenderingParams(1.8f, 0, 0, DWRITE_PIXEL_GEOMETRY_FLAT,
                                                        DWRITE_RENDERING_MODE_NATURAL_SYMMETRIC,
                                                        &renderer.params))) {
            return false;
        }
        renderer.target->SetPixelsPerDip(1);
        const auto dc = renderer.target->GetMemoryDC();
        BITMAP map{};
        if (!dc || !PatBlt(dc, 0, 0, width, height, BLACKNESS) ||
            FAILED(layout->Draw(nullptr, &renderer, float(drawOffsetX), 0)) ||
            !GetObjectW(GetCurrentObject(dc, OBJ_BITMAP), sizeof(map), &map) || !map.bmBits ||
            map.bmBitsPixel != 32 || map.bmWidth < width || map.bmHeight < height ||
            map.bmWidthBytes < 0 || uint64_t(map.bmWidthBytes) < uint64_t(width) * 4) {
            return false;
        }
        GdiFlush();
        pixels.resize(size_t(width) * size_t(height));
        for (int y = 0; y < height; ++y) {
            const auto* row =
                static_cast<const uint8_t*>(map.bmBits) + size_t(y) * size_t(map.bmWidthBytes);
            auto* dstRow = pixels.data() + size_t(y) * size_t(width);
            for (int x = 0; x < width; ++x) {
                dstRow[x] = whiteMask(row[size_t(x) * 4 + 1]);
            }
        }
        return true;
    }
};

// --- GDI Ink Measurement & Coverage Canvas ---

struct Ink {
    int x{}, y{}, w{}, h{};
};

// Scan the actual grayscale ink, including GDI font substitution and overhang.
// The DIB high byte is undefined. Keep the canvas and selected objects local.
struct NameDc {
    int width = 0, height = 0;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bitmap = nullptr;
    HGDIOBJ saved = nullptr;
    void* bits = nullptr;

    NameDc() = default;
    NameDc(const NameDc&) = delete;
    NameDc& operator=(const NameDc&) = delete;

    void restore(HGDIOBJ old) noexcept {
        if (!dc || !old || old == HGDI_ERROR) {
            return;
        }
        const auto result = SelectObject(dc, old);
        if (!result || result == HGDI_ERROR) {
            // Tear down the selection before releasing either owned object.
            DeleteDC(dc);
            dc = nullptr;
        }
    }
    void releaseBitmap() noexcept {
        if (saved) {
            restore(saved);
            saved = nullptr;
        }
        if (bitmap) {
            DeleteObject(bitmap);
            bitmap = nullptr;
        }
        bits = nullptr;
        width = height = 0;
    }
    ~NameDc() {
        releaseBitmap();
        if (dc) {
            DeleteDC(dc);
        }
    }

    struct Font {
        NameDc& canvas;
        HFONT handle;
        HGDIOBJ old;

        Font(NameDc& target, Face face, int height, int weight = FW_SEMIBOLD, bool italic = false,
             BYTE precision = OUT_DEFAULT_PRECIS) noexcept
            : canvas(target), handle(CreateFontW(height, 0, 0, 0, weight, italic, FALSE, FALSE,
                                                 face.charset, precision, CLIP_DEFAULT_PRECIS,
                                                 ANTIALIASED_QUALITY, DEFAULT_PITCH, face.family)),
              old(handle && canvas.dc ? SelectObject(canvas.dc, handle) : nullptr) {}
        Font(const Font&) = delete;
        Font& operator=(const Font&) = delete;
        bool ok() const noexcept {
            return old && old != HGDI_ERROR;
        }
        ~Font() {
            canvas.restore(old);
            if (handle) {
                DeleteObject(handle);
            }
        }
    };

    bool init(int w, int h) noexcept {
        releaseBitmap();
        if (!dc || w <= 0 || h <= 0 || w > 8192 || h > 8192) {
            return false;
        }
        BITMAPINFO info{};
        auto& header = info.bmiHeader;
        header.biSize = sizeof(header);
        header.biWidth = w;
        header.biHeight = -h;
        header.biPlanes = 1;
        header.biBitCount = 32;
        header.biCompression = BI_RGB;
        bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
        if (!bitmap || !bits) {
            releaseBitmap();
            return false;
        }
        saved = SelectObject(dc, bitmap);
        if (!saved || saved == HGDI_ERROR || !SetBkMode(dc, TRANSPARENT) ||
            SetTextColor(dc, RGB(255, 255, 255)) == CLR_INVALID) {
            releaseBitmap();
            return false;
        }
        width = w;
        height = h;
        return true;
    }

    bool extent(std::wstring_view text, SIZE& size) const noexcept {
        if (!dc || text.empty() || text.size() > static_cast<size_t>(INT_MAX)) {
            return false;
        }
        return GetTextExtentPoint32W(dc, text.data(), static_cast<int>(text.size()), &size) &&
               size.cx > 0 && size.cy > 0;
    }

    // An empty result is a size miss. Never use clipped ink to measure a line.
    bool scan(std::wstring_view text, Ink& ink, const SIZE* knownSize = nullptr) noexcept {
        ink = {};
        if (!dc || !bits || width <= 0 || height <= 0 || text.empty() ||
            text.size() > static_cast<size_t>(INT_MAX)) {
            return false;
        }
        SIZE size{};
        if (knownSize) {
            size = *knownSize;
            if (size.cx <= 0 || size.cy <= 0) {
                return false;
            }
        } else if (!extent(text, size)) {
            return false;
        }
        if (size.cx > width - 2 || size.cy > height - 2) {
            return true;
        }
        std::memset(bits, 0, size_t(width) * size_t(height) * sizeof(uint32_t));
        if (!TextOutW(dc, (width - size.cx) / 2, (height - size.cy) / 2, text.data(),
                      static_cast<int>(text.size())) ||
            !GdiFlush()) {
            return false;
        }
        const auto* src = static_cast<const uint32_t*>(bits);
        int l = width, r = -1, top = height, bottom = -1;
        for (int y = 0; y < height; ++y) {
            const auto* row = src + size_t(y) * size_t(width);
            int rowLeft = 0;
            while (rowLeft < width && !(row[rowLeft] & 255u)) {
                ++rowLeft;
            }
            if (rowLeft == width) {
                continue;
            }
            if (y == 0 || y == height - 1 || rowLeft == 0) {
                return true;
            }
            if (top == height) {
                top = y;
            }
            bottom = y;
            if (rowLeft < l) {
                l = rowLeft;
            }
            if (rowLeft > r) {
                r = rowLeft;
            }
            for (int x = width - 1; x > r; --x) {
                if (row[x] & 255u) {
                    r = x;
                    break;
                }
            }
            if (r == width - 1) {
                return true;
            }
        }
        if (r < l) {
            return false;
        }
        ink = {l, top, r - l + 1, bottom - top + 1};
        return true;
    }

    void paint(const Ink& ink, int x, int y, uint32_t* mask, bool white = false) const noexcept {
        if (!bits || !mask || width <= 0 || height <= 0 || ink.w <= 0 || ink.h <= 0 || ink.x < 0 ||
            ink.y < 0 || ink.x > width - ink.w || ink.y > height - ink.h) {
            return;
        }
        const int startJ = (std::max)(0, -y);
        const int endJ = (std::min)(ink.h, height - y);
        const int startI = (std::max)(0, -x);
        const int endI = (std::min)(ink.w, width - x);
        if (startJ >= endJ || startI >= endI) {
            return;
        }
        const auto* src = static_cast<const uint32_t*>(bits) + size_t(ink.y) * size_t(width) +
                          size_t(ink.x);
        const int span = endI - startI;
        for (int j = startJ; j < endJ; ++j) {
            auto* dst = mask + size_t(y + j) * size_t(width) + size_t(x + startI);
            const auto* srcRow = src + size_t(j) * size_t(width) + size_t(startI);
            if (white) {
                for (int i = 0; i < span; ++i) {
                    dst[i] = whiteMask(srcRow[i] & 255u);
                }
            } else {
                for (int i = 0; i < span; ++i) {
                    dst[i] = srcRow[i] & 255u;
                }
            }
        }
    }
    void whitePlate(const Ink& ink, int inset, std::vector<uint32_t>& pixels) const {
        if (width <= 0 || height <= 0) {
            pixels.clear();
            return;
        }
        pixels.assign(size_t(width) * size_t(height), whiteMask(0));
        paint(ink, inset, (height - ink.h) / 2, pixels.data(), true);
    }
};

} // namespace mbaa::font
