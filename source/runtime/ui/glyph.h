#pragma once
#include "../core/d3d_quad.h"
#include "../i18n/menu.h"
#include "menu_font.h"
#include <array>

// Shared Direct3D device binding and LRU sprite-label glyph cache for runtime UI
// (Special lists, gallery overlays, extra localized menu strings, and netplay lobby).
namespace expui {
namespace detail {
using mbaa::ComPtr;
using mbaa::NativeTexture;
using mbaa::Texture;

struct Device : mbaa::DeviceView, mbaa::ImageCache {};
inline Device frame;

inline Texture upload(const mbaa::Surface& s) noexcept {
    return mbaa::uploadBgra(frame.dev, s);
}
} // namespace detail

struct Label {
    const i18n::SpritePlacement* placement{};
    detail::NativeTexture** texture{};
};

namespace detail {
struct Glyph {
    std::wstring text;
    int maxWidth{}, px{}, width{}, height{};
    i18n::AppLang language{};
    mbaa::menu_font::Style style = mbaa::menu_font::Style::Ui;
    Texture tex;
    NativeTexture native;
    NativeTexture* handle = nullptr;
    i18n::SpritePlacement placement{};
};

inline uint32_t glyphHash(std::wstring_view s, int width, int px, int height,
                          mbaa::menu_font::Style style, i18n::AppLang lang) noexcept {
    uint32_t h = 2166136261u;
    const auto mix = [&](uint32_t v) noexcept {
        h ^= v;
        h *= 16777619u;
    };
    mix(static_cast<uint32_t>(lang));
    mix(static_cast<uint32_t>(style));
    mix(static_cast<uint32_t>(width));
    mix(static_cast<uint32_t>(px));
    mix(static_cast<uint32_t>(height));
    for (wchar_t c : s) {
        mix(static_cast<uint32_t>(c));
    }
    return h;
}

struct GlyphIndex {
    static constexpr size_t kBuckets = 256;
    static constexpr size_t kMask = kBuckets - 1;

    struct Slot {
        uint32_t hash{};
        std::list<Glyph>::iterator it{};
        bool occupied{};
    };

    std::array<Slot, kBuckets> buckets{};

    void clear() noexcept {
        buckets.fill({});
    }

    bool find(uint32_t hash, std::wstring_view s, int width, int px, int height,
              mbaa::menu_font::Style style, i18n::AppLang lang,
              std::list<Glyph>::iterator& out) const noexcept {
        size_t idx = hash & kMask;
        for (size_t step = 0; step < kBuckets && buckets[idx].occupied; ++step) {
            if (buckets[idx].hash == hash) {
                const auto it = buckets[idx].it;
                if (it->language == lang && it->style == style && it->maxWidth == width &&
                    it->px == px && it->height == height && it->text == s) {
                    out = it;
                    return true;
                }
            }
            idx = (idx + 1u) & kMask;
        }
        return false;
    }

    void insert(uint32_t hash, std::list<Glyph>::iterator it) noexcept {
        size_t idx = hash & kMask;
        for (size_t step = 0; step < kBuckets; ++step) {
            if (!buckets[idx].occupied) {
                buckets[idx] = {hash, it, true};
                return;
            }
            idx = (idx + 1u) & kMask;
        }
    }

    void erase(uint32_t hash, std::list<Glyph>::iterator target) noexcept {
        size_t pos = hash & kMask;
        for (size_t step = 0; step < kBuckets && buckets[pos].occupied; ++step) {
            if (buckets[pos].hash == hash && buckets[pos].it == target) {
                size_t hole = pos;
                size_t cur = (hole + 1u) & kMask;
                for (size_t shift = 0; shift < kBuckets && buckets[cur].occupied; ++shift) {
                    const size_t home = buckets[cur].hash & kMask;
                    if (((hole - home) & kMask) < ((cur - home) & kMask)) {
                        buckets[hole] = buckets[cur];
                        hole = cur;
                    }
                    cur = (cur + 1u) & kMask;
                }
                buckets[hole] = {};
                return;
            }
            pos = (pos + 1u) & kMask;
        }
    }
};

// 06D344 dereferences a handle. 06D40B queues the raw D3D pointer, so
// keep evicted native nodes (including their COM references) through Present.
inline std::list<Glyph> options, retiredLabels;
inline GlyphIndex optionIndex;
inline ComPtr<IDWriteFactory> factory;

inline int measure(std::wstring_view text, int width, int px, int height, i18n::AppLang language,
                   mbaa::menu_font::Style style) {
    return mbaa::menu_font::measure(factory, language, text, width, px, height, style);
}

inline int measure(std::wstring_view text, int width, int px, int height, i18n::AppLang language) {
    return measure(text, width, px, height, language, mbaa::menu_font::defaultStyle(height));
}

inline bool raster(Glyph& g, std::vector<uint32_t>& pixels) {
    return mbaa::menu_font::rasterize(factory, g.language, g.text, g.maxWidth, g.px, g.height,
                                      g.style, pixels, g.width);
}

inline Glyph* lookupCell(std::wstring_view s, int width, int px, int height,
                         mbaa::menu_font::Style style, i18n::AppLang lang) {
    if (!frame.dev || !mbaa::menu_font::validLang(lang) || s.empty() || s.size() > 2048 ||
        width < 8 || width > 2048 || px < 6 || px > 100 || height < 6 || height > 150) {
        return nullptr;
    }
    const uint32_t hash = glyphHash(s, width, px, height, style, lang);
    std::list<Glyph>::iterator hit;
    if (optionIndex.find(hash, s, width, px, height, style, lang, hit)) {
        if (hit != options.begin()) {
            options.splice(options.begin(), options, hit);
        }
        return &options.front();
    }
    std::vector<uint32_t> pixels;
    int rasterWidth = 0;
    if (!mbaa::menu_font::rasterize(factory, lang, s, width, px, height, style, pixels,
                                    rasterWidth) ||
        rasterWidth <= 0 || rasterWidth > width) {
        return nullptr;
    }
    Texture tex = upload({reinterpret_cast<const BYTE*>(pixels.data()), UINT(rasterWidth),
                          UINT(height), UINT(rasterWidth) * 4u, 0,
                          pixels.size() * sizeof(uint32_t)});
    if (!tex) {
        return nullptr;
    }
    Glyph g{std::wstring(s), width, px, rasterWidth, height, lang, style};
    g.tex = std::move(tex);
    g.native.texture = g.tex.Get();
    g.native.w = DWORD(rasterWidth);
    g.native.h = DWORD(height);
    g.placement = {0, 0, 0, rasterWidth, height, 0, (rasterWidth + 2) / 3};
    options.push_front(std::move(g));
    options.front().handle = &options.front().native;
    optionIndex.insert(hash, options.begin());
    if (options.size() > 96) {
        const auto victim = std::prev(options.end());
        optionIndex.erase(glyphHash(victim->text, victim->maxWidth, victim->px, victim->height,
                                    victim->style, victim->language),
                          victim);
        retiredLabels.splice(retiredLabels.end(), options, victim);
    }
    return &options.front();
}

inline Glyph* lookupCell(std::wstring_view s, int width, int px, int height,
                         mbaa::menu_font::Style style) {
    return lookupCell(s, width, px, height, style, i18n::currentLang());
}

inline Glyph* lookupCell(std::wstring_view s, int width, int px, int height) {
    return lookupCell(s, width, px, height, mbaa::menu_font::defaultStyle(height),
                      i18n::currentLang());
}
} // namespace detail

inline void lost() noexcept {
    detail::optionIndex.clear();
    detail::retiredLabels.splice(detail::retiredLabels.end(), detail::options);
    detail::factory.Reset();
    detail::frame.clear();
    static_cast<mbaa::DeviceView&>(detail::frame) = {};
}
} // namespace expui
