#pragma once
// Fullscreen artwork viewer, visible-bounds texture cache, and shared gallery HUD strip helpers.
#include "../../../ui/gallery_image.h"
#include "../controller/session.h"
#include <list>

namespace special::gallery {

// --- Epoch-Synced Texture Pool & Bar Cache ---

// Shared GPU epoch/retired-list pool. Retired textures stay alive until Present drains the queue.
template <class Entry> struct EpochTexturePool {
    std::list<Entry> live, retired;
    IDirect3DDevice9* device{};
    uint64_t deviceEpoch{};

    bool syncEpoch() noexcept {
        const auto& frame = expui::detail::frame;
        if (deviceEpoch != frame.epoch || device != frame.dev) {
            lost();
            deviceEpoch = frame.epoch;
            device = frame.dev;
            return true;
        }
        return false;
    }

    void lost() noexcept {
        retired.splice(retired.end(), live);
        deviceEpoch = 0;
        device = nullptr;
    }

    void drained() noexcept {
        retired.clear();
    }

    void clear() noexcept {
        lost();
    }
};

// Shared native-texture binding fields for gallery texture caches.
struct NativeTextureSlot {
    unsigned w{}, h{};
    mbaa::Texture tex;
    expui::detail::NativeTexture native{};
    expui::detail::NativeTexture* handle{};
    bool failed{};

    void bind(mbaa::Texture uploaded, unsigned width, unsigned height) noexcept {
        w = width;
        h = height;
        tex = std::move(uploaded);
        native.texture = tex.Get();
        native.w = width;
        native.h = height;
        handle = &native;
    }
};

// Dedicated epoch-synced cache for the two small gallery UI strips (Guide 256x64
// and RedBanner 256x32), isolated from expui::detail::frame so drawing a HUD bar
// can never evict an active full-screen artwork before Present drains the queue.
struct BarCache {
    enum Kind : unsigned { Guide, Banner, Count };

    EpochTexturePool<mbaa::Texture> pool;
    std::array<IDirect3DTexture9*, Count> slots{};

    void lost() noexcept {
        pool.lost();
        slots.fill(nullptr);
    }

    void drained() noexcept {
        pool.drained();
    }

    template <class Build>
    IDirect3DTexture9* ensure(Kind kind, unsigned w, unsigned h, Build build) {
        if (unsigned(kind) >= unsigned(Count)) {
            return nullptr;
        }
        if (pool.syncEpoch()) {
            slots.fill(nullptr);
        }
        if (auto* cached = slots[kind]) {
            return cached;
        }
        auto* dev = expui::detail::frame.dev;
        if (!dev) {
            return nullptr;
        }
        Bytes pixels;
        if (!build(pixels) || uint64_t(w) * h * 4u != pixels.size()) {
            return nullptr;
        }
        auto tex = mbaa::uploadBgra(dev, {pixels.data(), w, h, w * 4u, 0, pixels.size()});
        if (!tex) {
            return nullptr;
        }
        pool.live.push_front(std::move(tex));
        slots[kind] = pool.live.front().Get();
        return slots[kind];
    }
};

inline BarCache bars;

// --- Artwork Loading & Visible-Bounds Texture Cache ---

inline bool loadArt(const catalog::Art& a, Bitmap& out) {
    Bytes bytes;
    Bitmap image, mask;
    if (!catalog::bytes(a.source, bytes) || !decode(bytes, image)) {
        return false;
    }
    if (!a.mask.empty() && (!catalog::bytes(a.mask, bytes) || !decode(bytes, mask))) {
        return false;
    }
    if (!compose(image, a.mask.empty() ? nullptr : &mask)) {
        return false;
    }
    out = std::move(image);
    return true;
}

struct Cached {
    uint64_t key;
    Bitmap data;

    // Keep the original stride and cache only the bounds of nonzero alpha.
    struct Bounds {
        uint32_t offset, width, height;
    };

    static Bounds visible(const Bitmap& img) noexcept {
        if (!img.width || !img.height ||
            img.pixels.size() < size_t(img.width) * img.height * 4u) {
            return {0, 0, 0};
        }
        uint32_t left = img.width, top = img.height, right = 0, bottom = 0;
        const size_t stride = size_t(img.width) * 4u;
        for (uint32_t row = 0; row < img.height; ++row) {
            const auto* alpha = img.pixels.data() + size_t(row) * stride + 3u;
            uint32_t first = 0, last = img.width;
            while (first < last && !alpha[size_t(first) * 4u]) {
                ++first;
            }
            if (first == last) {
                continue;
            }
            while (last > right && !alpha[size_t(last - 1u) * 4u]) {
                --last;
            }
            if (!bottom) {
                top = row;
            }
            left = (std::min)(left, first);
            right = (std::max)(right, last);
            bottom = row + 1;
        }
        if (!bottom) {
            return {0, img.width, img.height};
        }
        return {(top * img.width + left) * 4u, right - left, bottom - top};
    }

    Bounds art = visible(data);

    // Full-screen artwork shares one bounded, device-epoch LRU.
    static IDirect3DTexture9* resident(uint64_t id, unsigned w, unsigned h) noexcept {
        return expui::detail::frame.find(id, w, h);
    }

    static IDirect3DTexture9* store(uint64_t id, const Bytes& pixels, unsigned w, unsigned h) {
        auto& frame = expui::detail::frame;
        if (uint64_t(w) * h * 4 != pixels.size()) {
            return nullptr;
        }
        return frame.store(frame.dev, {pixels.data(), w, h, w * 4, id, pixels.size()});
    }

    static Bytes extractStraight(const Bitmap& src, const Bounds& bounds) {
        const size_t bytes = size_t(bounds.width) * bounds.height * 4u;
        Bytes straight(bytes);
        const BYTE* const srcBase = src.pixels.data() + bounds.offset;
        if (bounds.width == src.width) {
            memcpy(straight.data(), srcBase, bytes);
        } else {
            const size_t srcStride = size_t(src.width) * 4u;
            const size_t dstStride = size_t(bounds.width) * 4u;
            for (unsigned j = 0; j < bounds.height; ++j) {
                memcpy(straight.data() + size_t(j) * dstStride, srcBase + size_t(j) * srcStride,
                       dstStride);
            }
        }
        mbaa::image::unpremultiply(straight.data(), bytes / 4u, mbaa::image::ZeroAlpha::Preserve);
        return straight;
    }

    // 1118A0 blend 1 expects straight alpha. Leave the CPU image in the
    // decoder's premultiplied format, and convert only on a GPU cache miss.
    IDirect3DTexture9* texture() const {
        if (auto tex = resident(key, art.width, art.height)) {
            return tex;
        }
        const auto straight = extractStraight(data, art);
        return store(key, straight, art.width, art.height);
    }
};

// --- Shared Bottom HUD Strip & Viewer Guide ---

template <class Draw>
inline void queueGlyph(Draw draw, expui::detail::Glyph* g, int x, int y, int layer) {
    const mbaa::Quad box = {x, y, g->width, g->height, 0, 0, g->width, g->height, -1, 0, layer};
    draw(&g->handle, box);
}

template <class Draw>
inline void queueGuideStrip(Draw draw, IDirect3DTexture9* tex, int top, int height, int margin,
                            int fade, int width, int gap, expui::detail::Glyph* const* labels,
                            size_t count, int barLayer, int textLayer, int firstAdvance = 0) {
    if (!tex) {
        return;
    }
    expui::detail::NativeTexture native{};
    native.texture = tex;
    native.w = 256;
    native.h = 64;
    auto* handle = &native;
    {
        // Dark menu tint (MBAA 128D20, RVA 128E39) at 75% opacity.
        constexpr int tint = int(0xbf73191e);
        i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
        const mbaa::Quad body = {0, top, width, height, 2, 6, 86, 20, tint, 0, barLayer};
        const mbaa::Quad tail = {width, top, fade, height, 88, 6, 128, 20, tint, 0, barLayer};
        draw(&handle, body);
        draw(&handle, tail);
    }
    int dx = margin;
    for (size_t i = 0; i < count; ++i) {
        auto* g = labels[i];
        queueGlyph(draw, g, dx, top + (height - g->height) / 2, textLayer);
        dx += (i == 0 && firstAdvance ? firstAdvance : g->width) + gap;
    }
}

// Keep the guide on the bottom edge regardless of the image bounds. The
// host retains queued textures (111505), and prepends within each layer.
struct Guide {
    using Glyph = expui::detail::Glyph;
    static constexpr int height = 22, top = 480 - height, margin = 12, fade = 64;
    Glyph* labels[6]{};
    int width{}, gap{}, zoomWidth{};

    static IDirect3DTexture9* bar() {
        return bars.ensure(BarCache::Guide, 256, 64, [](Bytes& out) {
            const auto bytes = stockpac::readShared(3, "grp/BgSelect/stsel_cursor00.dds");
            Bitmap b;
            if (!bytes || !decode(*bytes, b) || b.width != 256 || b.height != 64) {
                return false;
            }
            // Keep the stock fade as an alpha mask. Its pure red RGB would
            // otherwise zero the menu tint's green and blue during modulation.
            for (size_t i = 0; i < b.size(); i += 4) {
                b.pixels[i] = b.pixels[i + 1] = b.pixels[i + 2] = 255;
            }
            out = std::move(b.pixels);
            return true;
        });
    }

    bool layout(int value) {
        static constexpr const wchar_t* hints[][5] = {
            {L"+/- · RB/LB 拡縮", L"方向キー/左スティック 移動", L"0/A リセット",
             L"Tab/Start 背景", L"H/Y 隠す"},
            {L"+/- · RB/LB Zoom", L"Arrows/Left stick Pan", L"0/A Reset", L"Tab/Start BG",
             L"H/Y Hide"},
            {L"+/- · RB/LB 缩放", L"方向键/左摇杆 移动", L"0/A 复位", L"Tab/Start 背景",
             L"H/Y 隐藏"},
            {L"+/- · RB/LB 확대·축소", L"방향키/왼쪽 스틱 이동", L"0/A 초기화", L"Tab/Start 배경",
             L"H/Y 숨김"},
            {L"+/- · RB/LB Масштаб", L"Стрелки/стик Сдвиг", L"0/A Сброс", L"Tab/Start Фон",
             L"H/Y Скрыть"},
            {L"+/- · RB/LB Zoom", L"Flèches/stick G Déplacer", L"0/A Reset", L"Tab/Start Fond",
             L"H/Y Masquer"},
            {L"+/- · RB/LB Zoom", L"Flechas/stick Mover", L"0/A Reset", L"Tab/Start Fondo",
             L"H/Y Ocultar"}};
        static_assert(std::size(hints) == std::size(i18n::locales));

        // Only metrics survive a queue drain. Reacquire the six stable nodes for this draw.
        struct Metrics {
            i18n::AppLang language{};
            uint64_t textEpoch{}, deviceEpoch{};
            int fixed[4]{};
            int value{}, px{}, width{}, gap{}, zoom{};
            wchar_t percent[12]{};
        };

        static Metrics cache;
        const auto snap = i18n::current();
        if (!snap || unsigned(snap->lang) >= std::size(hints)) {
            return false;
        }
        const auto& frame = expui::detail::frame;
        if (cache.language != snap->lang || cache.textEpoch != snap->epoch ||
            cache.deviceEpoch != frame.epoch) {
            cache = {snap->lang, snap->epoch, frame.epoch};
        }
        const auto& text = hints[unsigned(snap->lang)];
        if (!cache.px || cache.value != value) {
            cache.px = 0;
            swprintf_s(cache.percent, L"%d%%", value);
            for (int px = 13; px >= 10; --px) {
                auto& fixed = cache.fixed[13 - px];
                if (!fixed) {
                    int sum = 2 * margin;
                    bool ok = true;
                    for (auto hint : text) {
                        const int w = expui::detail::measure(hint, 480, px, 20, snap->lang);
                        if (!w) {
                            return false;
                        }
                        if (w >= 480) {
                            ok = false;
                            break;
                        }
                        sum += w;
                    }
                    if (!ok) {
                        continue;
                    }
                    fixed = sum;
                }
                const int dynamicWidth =
                    expui::detail::measure(cache.percent, 480, px, 20, snap->lang);
                if (!dynamicWidth) {
                    return false;
                }
                if (dynamicWidth >= 480) {
                    continue;
                }
                const int zoom = (std::max)(dynamicWidth, 3 * px + 2);
                const int spacing = (std::min)(14, (632 - fade - fixed - zoom) / 5);
                if (spacing >= 8) {
                    cache.px = px;
                    cache.value = value;
                    cache.width = fixed + zoom + 5 * spacing;
                    cache.gap = spacing;
                    cache.zoom = zoom;
                    break;
                }
            }
            if (!cache.px) {
                return false;
            }
        }
        width = cache.width;
        gap = cache.gap;
        zoomWidth = cache.zoom;
        const auto style = mbaa::menu_font::defaultStyle(20);
        for (int i = 0; i < 6; ++i) {
            labels[i] = expui::detail::lookupCell(i ? text[i - 1] : cache.percent, 480, cache.px,
                                                  20, style, snap->lang);
            if (!labels[i]) {
                return false;
            }
        }
        return true;
    }

    template <class Draw> void queue(Draw draw) const {
        queueGuideStrip(draw, bar(), top, height, margin, fade, width, gap, labels,
                        std::size(labels), 0x303, 0x307, zoomWidth);
    }
};

// --- Fullscreen Artwork Viewer ---

struct Viewer {
    // Pixel data survives Reset. GPU copies belong only to expui's epoch cache.
    std::list<Cached> images;
    size_t used{};
    uint64_t current{};
    int zoom{}, x{}, y{}, background{};
    float fractionX{}, fractionY{};
    bool hud = true;
    static constexpr size_t budget = 32u * 1024 * 1024;

    void clear() noexcept {
        images.clear();
        used = 0;
        current = 0;
        reset();
        hud = true;
    }

    void reset() noexcept {
        zoom = x = y = 0;
        fractionX = fractionY = 0;
    }

    bool cache(const catalog::Art& a, bool prefetch) {
        for (auto it = images.begin(); it != images.end(); ++it) {
            if (it->key == a.key) {
                if (!prefetch) {
                    images.splice(images.begin(), images, it);
                }
                return true;
            }
        }
        Bitmap image;
        if (!loadArt(a, image)) {
            return false;
        }
        const size_t size = image.size();
        if (size > budget || (prefetch && (used + size > budget || images.size() >= 4))) {
            return false;
        }
        while (used + size > budget || images.size() >= 4) {
            used -= images.back().data.size();
            images.pop_back();
        }
        if (prefetch) {
            images.push_back({a.key, std::move(image)});
        } else {
            images.push_front({a.key, std::move(image)});
        }
        used += size;
        return true;
    }

    bool show(const catalog::Art& a) {
        if (!cache(a, false)) {
            return false;
        }
        current = a.key;
        reset();
        return true;
    }

    double scale() const noexcept {
        const auto& img = images.front().art;
        if (!img.width || !img.height) {
            return 1.0;
        }
        return (std::min)({1.0, 640. / img.width, 480. / img.height}) * (1.0 + 0.5 * zoom);
    }

    void fit(int& w, int& h) const noexcept {
        const auto& img = images.front().art;
        const double factor = scale();
        w = (std::max)(1, int(factor * img.width + 0.5));
        h = (std::max)(1, int(factor * img.height + 0.5));
    }

    static void pan(int& offset, float& remainder, int excess, float direction,
                    float ratio) noexcept {
        // Keep the inspected source point under the viewport centre across
        // zoom steps. Clamp the fractional position too, to avoid edge lag.
        const int range = (std::max)(0, excess);
        const float p = (std::clamp)((float(offset) + remainder) * ratio - 8.f * direction,
                                     -float((range + 1) / 2), float(range / 2));
        offset = int(std::round(p));
        remainder = p - float(offset);
    }

    void control(expui::Input in) noexcept {
        using namespace expui;
        if (images.empty() || !in.focused) {
            return;
        }
        if (in.edge & ToggleHud) {
            hud = !hud;
        }
        if (in.edge & Aux) {
            background = (background + 1) % 3;
        }
        if (in.edge & Ok) {
            return reset();
        }
        const int prior = zoom;
        zoom = (std::clamp)(zoom + int(!!(in.edge & ZoomIn)) - int(!!(in.edge & ZoomOut)), 0, 12);
        if (!zoom) {
            return reset();
        }
        const float ratio = float(zoom + 2) / float(prior + 2);
        float horizontal = float(!!(in.held & Right)) - float(!!(in.held & Left));
        float vertical = float(!!(in.held & Down)) - float(!!(in.held & Up));
        if (!horizontal && !vertical) {
            horizontal = in.stick.x;
            vertical = in.stick.y;
        } else if (horizontal && vertical) {
            horizontal *= .70710678f;
            vertical *= .70710678f;
        }
        int w, h;
        fit(w, h);
        pan(x, fractionX, w - 640, horizontal, ratio);
        pan(y, fractionY, h - 480, vertical, ratio);
    }

    template <class Draw> void queue(Draw draw) const {
        if (images.empty() || current != images.front().key) {
            return;
        }
        const auto& img = images.front();
        if (!img.art.width || !img.art.height) {
            return;
        }
        expui::detail::NativeTexture native{};
        native.texture = img.texture();
        if (!native.texture) {
            return;
        }
        native.w = img.art.width;
        native.h = img.art.height;
        auto handle = &native;
        i18n::ScopedSpriteState state(i18n::image, D3DTEXF_POINT, 1);
        const mbaa::Quad fill = {
            0, 0, 640, 480, 0, 0, 0, 0, int(background == 0 ? 0xff151b2a : 0xfff4f4f4), 0, 0x300};
        draw(nullptr, fill);
        if (background == 2) {
            for (int j = 0; j < 15; ++j) {
                for (int i = j % 2; i < 20; i += 2) {
                    const mbaa::Quad tile = {i * 32, j * 32,          32, 32,   0, 0, 0,
                                             0,      int(0xffb6bbc0), 0,  0x301};
                    draw(nullptr, tile);
                }
            }
        }
        int w, h;
        fit(w, h);
        const bool exact = w == int(native.w) && h == int(native.h);
        {
            i18n::ScopedSpriteState filter(i18n::image,
                                           BYTE(exact ? D3DTEXF_POINT : D3DTEXF_LINEAR));
            const mbaa::Quad box = {(640 - w) / 2 + x, (480 - h) / 2 + y, w,  h, 0,    0,
                                    int(native.w),     int(native.h),     -1, 0, 0x302};
            draw(&handle, box);
        }
        if (hud) {
            Guide guide;
            if (guide.layout(int(scale() * 100 + .5))) {
                guide.queue(draw);
            }
        }
    }

    void draw() const noexcept {
        try {
            queue(i18n::menuQuad);
        } catch (...) {
            i18n::report("Cannot queue Special gallery");
        }
    }
};

inline Viewer viewer;
} // namespace special::gallery
