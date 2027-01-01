#pragma once
// 4x3 Special Gallery thumbnail grid: stock chrome cache, info ribbon, downsampler, and UI input.
#include "viewer.h"

namespace special::gallery {

// --- Stock Chrome Texture Cache ---

// Dedicated cache for the 5 authentic stock MBAACC UI sheets used by the gallery grid,
// isolated from expui::detail::frame's 6-slot LRU so they never evict each other mid-frame.
struct StockChrome {
    enum Sheet : unsigned { MenuBg, Cursor, Ranking, Beam, Rule, Count };

    using Entry = NativeTextureSlot;

    EpochTexturePool<Entry> pool;
    std::array<Entry*, Count> slots{};

    void lost() noexcept {
        pool.lost();
        slots.fill(nullptr);
    }

    void drained() noexcept {
        pool.drained();
    }

    void clear() noexcept {
        lost();
    }

    Entry* ensure(Sheet sheet) {
        if (unsigned(sheet) >= unsigned(Count)) {
            return nullptr;
        }
        if (pool.syncEpoch()) {
            slots.fill(nullptr);
        }
        if (auto* existing = slots[sheet]) {
            return existing->failed ? nullptr : existing;
        }
        if (!expui::detail::frame.dev) {
            return nullptr;
        }
        static constexpr const char* paths[Count] = {
            "grp/MainMenu/Menu_BG.dds", "grp/c_sel_AA/csel_Cursor00.png",
            "grp/net_vs_select/net_ranking01.png", "grp/system/menu_sel.png",
            "grp/vsdemo_AA/vs_ber00.png"};
        auto& entry = pool.live.emplace_front();
        const auto raw = stockpac::readShared(3, paths[sheet]);
        Bitmap b;
        if (raw && decode(*raw, b) && b.width && b.height) {
            if (b.premultiplied) {
                mbaa::image::unpremultiply(b.pixels.data(), b.size() / 4u,
                                           mbaa::image::ZeroAlpha::Clear);
                b.premultiplied = false;
            }
            auto tex = mbaa::uploadBgra(
                expui::detail::frame.dev,
                {b.pixels.data(), b.width, b.height, b.width * 4u, 0, b.pixels.size()});
            if (tex) {
                entry.bind(std::move(tex), b.width, b.height);
            } else {
                entry.failed = true;
            }
        } else {
            entry.failed = true;
        }
        slots[sheet] = &entry;
        return entry.failed ? nullptr : &entry;
    }
};

// --- Top Info Ribbon (RedBanner) ---

// Centered crimson info ribbon above the 4:3 thumbnail grid, styled with stock MBAACC
// menu_sel light beam and vs_ber00 metallic edge rules.
struct RedBanner {
    using Glyph = expui::detail::Glyph;
    static constexpr int height = 26, padX = 20, fade = 44, minWidth = 220, maxWidth = 520;
    Glyph* label{};
    int bodyWidth{};

    static IDirect3DTexture9* bar() {
        return bars.ensure(BarCache::Banner, 256, 32, [](Bytes& pixels) {
            constexpr size_t rowBytes = 256u * 4u;
            pixels.assign(rowBytes * 32u, 255);
            for (unsigned x = 0; x < 48; ++x) {
                const float t = float(x) / 48.f;
                const BYTE alpha = BYTE(0.5f * (1.f - std::cos(t * 3.14159265f)) * 255.f + 0.5f);
                pixels[size_t(x) * 4u + 3u] = alpha;
                pixels[size_t(255u - x) * 4u + 3u] = alpha;
            }
            for (unsigned y = 1; y < 32; ++y) {
                memcpy(pixels.data() + size_t(y) * rowBytes, pixels.data(), rowBytes);
            }
            return true;
        });
    }

    bool layout(std::wstring_view text) {
        if (text.empty()) {
            return false;
        }
        struct Metrics {
            i18n::AppLang language{};
            uint64_t textEpoch{}, deviceEpoch{};
            std::wstring text;
            int px{}, width{};
        };

        static Metrics cache;
        const auto snap = i18n::current();
        if (!snap || unsigned(snap->lang) >= std::size(i18n::locales)) {
            return false;
        }
        const auto& frame = expui::detail::frame;
        const int maxTextW = maxWidth - 2 * padX;
        if (cache.language != snap->lang || cache.textEpoch != snap->epoch ||
            cache.deviceEpoch != frame.epoch || cache.text != text) {
            cache = {snap->lang, snap->epoch, frame.epoch, std::wstring(text)};
            int chosenPx = 10;
            int measuredW = maxTextW;
            for (int px = 14; px >= 10; --px) {
                // Probe with an unclamped budget (1024) because Layout::measure clamps to maxWidth.
                const int w = expui::detail::measure(text, 1024, px, 22, snap->lang);
                if (w > 0 && w <= maxTextW) {
                    chosenPx = px;
                    measuredW = w;
                    break;
                }
                if (px == 10 && w > 0) {
                    chosenPx = 10;
                    measuredW = (std::min)(w, maxTextW);
                }
            }
            cache.px = chosenPx;
            cache.width = measuredW;
        }
        label = expui::detail::lookupCell(text, maxTextW, cache.px, 22,
                                          mbaa::menu_font::defaultStyle(22), snap->lang);
        if (!label) {
            return false;
        }
        bodyWidth = (std::clamp)((std::max)(cache.width, label->width) + 2 * padX, minWidth, maxWidth);
        return true;
    }

    template <class Draw>
    void queue(Draw draw, int top, StockChrome::Entry* beam, StockChrome::Entry* ruleTex) const {
        if (!label) {
            return;
        }
        expui::detail::NativeTexture native{};
        native.texture = bar();
        if (!native.texture) {
            return;
        }
        native.w = 256;
        native.h = 32;
        auto handle = &native;
        const int bodyX = (640 - bodyWidth) / 2;
        {
            constexpr int tint = int(0xd46a141a);
            i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
            const mbaa::Quad leftWing = {bodyX - fade, top, fade, height, 0, 0, 48, 32, tint, 0, 0x307};
            const mbaa::Quad center = {bodyX, top, bodyWidth, height, 48, 0, 160, 32, tint, 0, 0x307};
            const mbaa::Quad rightWing = {
                bodyX + bodyWidth, top, fade, height, 208, 0, 48, 32, tint, 0, 0x307};
            draw(&handle, leftWing);
            draw(&handle, center);
            draw(&handle, rightWing);
            if (beam && beam->w >= 352 && beam->h >= 32) {
                const mbaa::Quad glow = {bodyX - fade,    top,
                                         bodyWidth + 2 * fade, height,
                                         0,               0,
                                         int(beam->w),    int(beam->h),
                                         int(0x90ffffff), 0,
                                         0x308};
                draw(&beam->handle, glow);
            }
            if (ruleTex && ruleTex->w >= 512 && ruleTex->h >= 8) {
                const mbaa::Quad topLine = {bodyX,         top,
                                            bodyWidth,     3,
                                            0,             0,
                                            int(ruleTex->w), int(ruleTex->h),
                                            int(0xc8ffffff), 0,
                                            0x309};
                const mbaa::Quad botLine = {bodyX,         top + height - 3,
                                            bodyWidth,     3,
                                            0,             0,
                                            int(ruleTex->w), int(ruleTex->h),
                                            int(0xc8ffffff), 0,
                                            0x309};
                draw(&ruleTex->handle, topLine);
                draw(&ruleTex->handle, botLine);
            } else {
                constexpr int rule = int(0x98d85a64);
                const mbaa::Quad topLine = {bodyX, top, bodyWidth, 1, 48, 0, 160, 32, rule, 0, 0x309};
                const mbaa::Quad botLine = {
                    bodyX, top + height - 1, bodyWidth, 1, 48, 0, 160, 32, rule, 0, 0x309};
                draw(&handle, topLine);
                draw(&handle, botLine);
            }
        }
        queueGlyph(draw, label, (640 - label->width) / 2, top + (height - label->height) / 2,
                   0x30A);
    }
};

// --- Thumbnail Cache & Downsampler ---

// Dedicated 4:3 thumbnail cache (128x96 max per tile) isolated from expui's 6-slot full-size LRU.
struct ThumbCache {
    struct Entry : NativeTextureSlot {
        uint64_t key{};
    };

    static constexpr size_t maxEntries = 48;
    EpochTexturePool<Entry> pool;

    void lost() noexcept {
        pool.lost();
    }

    void drained() noexcept {
        pool.drained();
    }

    void clear() noexcept {
        pool.clear();
    }

    Entry* find(uint64_t key) noexcept {
        for (auto it = pool.live.begin(); it != pool.live.end(); ++it) {
            if (it->key == key) {
                pool.live.splice(pool.live.begin(), pool.live, it);
                return &pool.live.front();
            }
        }
        return nullptr;
    }

    static Bytes downsampleStraight(const Bitmap& src, const Cached::Bounds& art, unsigned dstW,
                                    unsigned dstH) {
        if (!art.width || !art.height || !dstW || !dstH) {
            return {};
        }
        if (dstW == art.width && dstH == art.height) {
            return Cached::extractStraight(src, art);
        }
        const size_t srcStride = size_t(src.width) * 4u;
        const size_t dstRowBytes = size_t(dstW) * 4u;
        const BYTE* const artBase = src.pixels.data() + art.offset;
        Bytes out(size_t(dstH) * dstRowBytes);
        // Precompute source column spans once so each scanline avoids repeating 64-bit divisions.
        std::vector<unsigned> colSpan(size_t(dstW) * 2u);
        for (unsigned x = 0; x < dstW; ++x) {
            const unsigned sx0 =
                (std::min)(unsigned((uint64_t(x) * art.width) / dstW), art.width - 1u);
            const unsigned sx1 = (std::min)(
                art.width, (std::max)(sx0 + 1u, unsigned((uint64_t(x + 1u) * art.width) / dstW)));
            colSpan[size_t(x) * 2u] = sx0;
            colSpan[size_t(x) * 2u + 1u] = sx1;
        }
        // Bitmap::allocate caps decoded dimensions to <= 8M pixels, so 255*count + half < UINT32_MAX.
        for (unsigned y = 0; y < dstH; ++y) {
                const unsigned sy0 =
                    (std::min)(unsigned((uint64_t(y) * art.height) / dstH), art.height - 1u);
                const unsigned sy1 = (std::min)(
                    art.height,
                    (std::max)(sy0 + 1u, unsigned((uint64_t(y + 1u) * art.height) / dstH)));
                BYTE* const dstRow = out.data() + size_t(y) * dstRowBytes;
                for (unsigned x = 0; x < dstW; ++x) {
                    const unsigned sx0 = colSpan[size_t(x) * 2u];
                    const unsigned sx1 = colSpan[size_t(x) * 2u + 1u];
                    const uint32_t count = uint32_t(sy1 - sy0) * uint32_t(sx1 - sx0);
                    uint32_t sb = 0, sg = 0, sr = 0, sa = 0;
                    for (unsigned sy = sy0; sy < sy1; ++sy) {
                        const BYTE* p = artBase + size_t(sy) * srcStride + size_t(sx0) * 4u;
                        const BYTE* const end = p + size_t(sx1 - sx0) * 4u;
                        for (; p < end; p += 4) {
                            sb += p[0];
                            sg += p[1];
                            sr += p[2];
                            sa += p[3];
                        }
                    }
                    const uint32_t half = count / 2u;
                    BYTE* const dst = dstRow + size_t(x) * 4u;
                    dst[0] = BYTE((sb + half) / count);
                    dst[1] = BYTE((sg + half) / count);
                    dst[2] = BYTE((sr + half) / count);
                    dst[3] = BYTE((sa + half) / count);
                }
            }
        mbaa::image::unpremultiply(out.data(), size_t(dstW) * dstH, mbaa::image::ZeroAlpha::Preserve);
        return out;
    }

    Entry* ensure(const catalog::Art& a, unsigned maxW, unsigned maxH, int& decodeBudget) {
        pool.syncEpoch();
        if (auto* existing = find(a.key)) {
            return existing->failed ? nullptr : existing;
        }
        if (decodeBudget <= 0 || !expui::detail::frame.dev) {
            return nullptr;
        }
        --decodeBudget;
        if (pool.live.size() >= maxEntries) {
            pool.retired.splice(pool.retired.end(), pool.live, std::prev(pool.live.end()));
        }
        auto& entry = pool.live.emplace_front();
        entry.key = a.key;
        Bitmap image;
        if (loadArt(a, image)) {
            const auto art = Cached::visible(image);
            if (!art.width || !art.height) {
                entry.failed = true;
            } else {
                const double scale =
                    (std::min)({1.0, double(maxW) / art.width, double(maxH) / art.height});
                const unsigned tw = (std::clamp)(unsigned(art.width * scale + 0.5), 1u, maxW);
                const unsigned th = (std::clamp)(unsigned(art.height * scale + 0.5), 1u, maxH);
                const auto straight = downsampleStraight(image, art, tw, th);
                auto tex = mbaa::uploadBgra(
                    expui::detail::frame.dev,
                    {straight.data(), tw, th, tw * 4u, a.key, straight.size()});
                if (tex) {
                    entry.bind(std::move(tex), tw, th);
                } else {
                    entry.failed = true;
                }
            }
        } else {
            entry.failed = true;
        }
        return entry.failed ? nullptr : &entry;
    }
};

// --- Bottom Controls Guide (GridGuide) ---

struct GridGuide {
    using Glyph = expui::detail::Glyph;
    static constexpr int height = 22, top = 480 - height, margin = 12, fade = 64;
    Glyph* labels[5]{};
    int width{}, gap{};

    bool layout() {
        static constexpr const wchar_t* hints[][5] = {
            {L"方向キー 選択", L"決定/クリック 拡大", L"PgUp/Dn · LT/RT ページ", L"Tab/Start 背景",
             L"キャンセル 戻る"},
            {L"Arrows Select", L"OK/Click Zoom", L"PgUp/Dn · LT/RT Page", L"Tab/Start BG",
             L"Back Return"},
            {L"方向键 选择", L"确认/点击 放大", L"PgUp/Dn · LT/RT 翻页", L"Tab/Start 背景",
             L"取消 返回"},
            {L"방향키 선택", L"확인/클릭 확대", L"PgUp/Dn · LT/RT 페이지", L"Tab/Start 배경",
             L"취소 뒤로"},
            {L"Стрелки Выбор", L"ОК/Клик Увеличить", L"PgUp/Dn · LT/RT Стр.", L"Tab/Start Фон",
             L"Назад"},
            {L"Flèches Choisir", L"OK/Clic Agrandir", L"PgUp/Dn · LT/RT Page", L"Tab/Start Fond",
             L"Retour"},
            {L"Flechas Elegir", L"OK/Clic Ampliar", L"PgUp/Dn · LT/RT Pág.", L"Tab/Start Fondo",
             L"Atrás"}};
        static_assert(std::size(hints) == std::size(i18n::locales));

        struct Metrics {
            i18n::AppLang language{};
            uint64_t textEpoch{}, deviceEpoch{};
            int px{}, width{}, gap{};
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
        if (!cache.px) {
            for (int px = 13; px >= 10; --px) {
                int sum = 2 * margin;
                bool ok = true;
                for (auto hint : text) {
                    const int w = expui::detail::measure(hint, 480, px, 20, snap->lang);
                    if (!w || w >= 480) {
                        ok = false;
                        break;
                    }
                    sum += w;
                }
                if (!ok) {
                    continue;
                }
                const int spacing = (std::min)(16, (632 - fade - sum) / 4);
                if (spacing >= 8) {
                    cache.px = px;
                    cache.width = sum + 4 * spacing;
                    cache.gap = spacing;
                    break;
                }
            }
            if (!cache.px) {
                return false;
            }
        }
        width = cache.width;
        gap = cache.gap;
        const auto style = mbaa::menu_font::defaultStyle(20);
        for (int i = 0; i < 5; ++i) {
            labels[i] = expui::detail::lookupCell(text[i], 480, cache.px, 20, style, snap->lang);
            if (!labels[i]) {
                return false;
            }
        }
        return true;
    }

    template <class Draw> void queue(Draw draw) const {
        queueGuideStrip(draw, Guide::bar(), top, height, margin, fade, width, gap, labels,
                        std::size(labels), 0x308, 0x30A);
    }
};

// --- 4x3 Gallery Grid State, Hit Testing & Rendering ---

struct MouseState {
    bool moved{}, leftClick{}, rightClick{}, inViewport{};
    float vx{}, vy{};
};

struct Grid {
    static constexpr size_t cols = 4, rows = 3, perPage = cols * rows;
    static constexpr int thumbW = 128, thumbH = 96; // exact 4:3 thumbnail icon
    static constexpr int pad = 3, cardW = thumbW + 2 * pad, cardH = thumbH + 2 * pad;
    static constexpr int gapX = 14, gapY = 16;
    static constexpr int gridW = int(cols) * cardW + int(cols - 1) * gapX; // 578
    static constexpr int startX = (640 - gridW) / 2;                       // 31
    static constexpr int startY = 60;
    static constexpr int bannerTop = 12;
    static constexpr int pagerY = 413, pagerH = 26;
    static constexpr int prevBtnX = 232, prevBtnW = 42, nextBtnX = 366, nextBtnW = 42;

    struct Viewport {
        float x{}, y{}, w{}, h{}, bufW{}, bufH{};
        bool valid{};
    };

    StockChrome chrome;
    ThumbCache thumbs;
    Viewport viewport{};
    bool prevLeft{}, prevRight{}, hasPrevPt{};
    POINT prevPt{};
    bool prevPgUp{}, prevPgDn{};
    int hoverArrow{}; // -1 prev, 0 none, +1 next

    void resetInput() noexcept {
        prevLeft = GetAsyncKeyState(VK_LBUTTON) < 0;
        prevRight = GetAsyncKeyState(VK_RBUTTON) < 0;
        prevPgUp = GetAsyncKeyState(VK_PRIOR) < 0;
        prevPgDn = GetAsyncKeyState(VK_NEXT) < 0;
        hasPrevPt = false;
        hoverArrow = 0;
    }

    void lost() noexcept {
        chrome.lost();
        thumbs.lost();
        viewport = {};
    }

    void drained() noexcept {
        chrome.drained();
        thumbs.drained();
    }

    void clear() noexcept {
        chrome.clear();
        thumbs.clear();
        resetInput();
    }

    void observeViewport(IDirect3DDevice9* dev) noexcept {
        if (!dev) {
            return;
        }
        D3DVIEWPORT9 v{};
        IDirect3DSurface9* rt = nullptr;
        if (FAILED(dev->GetViewport(&v)) || !v.Width || !v.Height ||
            FAILED(dev->GetRenderTarget(0, &rt)) || !rt) {
            return;
        }
        D3DSURFACE_DESC desc{};
        const bool ok = SUCCEEDED(rt->GetDesc(&desc)) && desc.Width && desc.Height;
        rt->Release();
        if (ok) {
            viewport = {float(v.X), float(v.Y), float(v.Width), float(v.Height),
                        float(desc.Width), float(desc.Height), true};
        }
    }

    bool mapPoint(float cx, float cy, float clientW, float clientH, float& vx,
                  float& vy) const noexcept {
        if (clientW <= 1.f || clientH <= 1.f) {
            return false;
        }
        float areaX = 0.f, areaY = 0.f, areaW = clientW, areaH = clientH;
        if (viewport.valid) {
            cx = cx * viewport.bufW / clientW;
            cy = cy * viewport.bufH / clientH;
            areaX = viewport.x;
            areaY = viewport.y;
            areaW = viewport.w;
            areaH = viewport.h;
        }
        const float scale = (std::min)(areaW / 640.f, areaH / 480.f);
        const float width = 640.f * scale;
        const float height = 480.f * scale;
        const float left = areaX + (areaW - width) * 0.5f;
        const float top = areaY + (areaH - height) * 0.5f;
        if (width <= 0.f || height <= 0.f || cx < left || cx >= left + width || cy < top ||
            cy >= top + height) {
            return false;
        }
        vx = (cx - left) * 640.f / width;
        vy = (cy - top) * 480.f / height;
        return true;
    }

    MouseState sampleMouse(bool focused) noexcept {
        MouseState out{};
        const HWND hwnd = focused && i18n::image ? i18n::global<HWND>(mbaa::rva::input::kWindow)
                                                 : nullptr;
        if (!focused || !hwnd) {
            // Treat buttons as held until a clean release after refocus so clicking
            // the window to foreground it never triggers a spurious click edge.
            prevLeft = prevRight = true;
            hasPrevPt = false;
            hoverArrow = 0;
            return out;
        }
        const bool left = GetAsyncKeyState(VK_LBUTTON) < 0;
        const bool right = GetAsyncKeyState(VK_RBUTTON) < 0;
        const bool leftEdge = left && !prevLeft;
        const bool rightEdge = right && !prevRight;
        prevLeft = left;
        prevRight = right;
        POINT pt{};
        RECT client{};
        if (!GetCursorPos(&pt) || !ScreenToClient(hwnd, &pt) || !GetClientRect(hwnd, &client)) {
            hasPrevPt = false;
            return out;
        }
        const bool inClient = pt.x >= client.left && pt.x < client.right && pt.y >= client.top &&
                              pt.y < client.bottom;
        if (inClient) {
            out.rightClick = rightEdge;
            if (mapPoint(float(pt.x), float(pt.y), float(client.right - client.left),
                         float(client.bottom - client.top), out.vx, out.vy)) {
                out.inViewport = true;
                out.moved = hasPrevPt && (pt.x != prevPt.x || pt.y != prevPt.y);
                out.leftClick = leftEdge;
            }
        }
        prevPt = pt;
        hasPrevPt = true;
        return out;
    }

    void pageKeyEdges(bool focused, bool& pgUpEdge, bool& pgDnEdge) noexcept {
        if (!focused) {
            prevPgUp = prevPgDn = true;
            pgUpEdge = pgDnEdge = false;
            return;
        }
        const bool up = GetAsyncKeyState(VK_PRIOR) < 0;
        const bool dn = GetAsyncKeyState(VK_NEXT) < 0;
        pgUpEdge = up && !prevPgUp;
        pgDnEdge = dn && !prevPgDn;
        prevPgUp = up;
        prevPgDn = dn;
    }

    static int hitCard(float vx, float vy, size_t pageItems) noexcept {
        constexpr int stepX = cardW + gapX;
        constexpr int stepY = cardH + gapY;
        constexpr int gridH = int(rows) * cardH + int(rows - 1) * gapY;
        const float relX = vx - float(startX);
        const float relY = vy - float(startY);
        if (relX < 0.f || relY < 0.f || relX >= float(gridW) || relY >= float(gridH)) {
            return -1;
        }
        const int col = int(relX) / stepX;
        const int row = int(relY) / stepY;
        if (relX - float(col * stepX) >= float(cardW) ||
            relY - float(row * stepY) >= float(cardH)) {
            return -1;
        }
        const size_t slot = size_t(row) * cols + size_t(col);
        return slot < pageItems && slot < perPage ? int(slot) : -1;
    }

    static int hitArrow(float vx, float vy, bool multiPage) noexcept {
        if (!multiPage || vy < pagerY || vy >= pagerY + pagerH) {
            return 0;
        }
        if (vx >= prevBtnX && vx < prevBtnX + prevBtnW) {
            return -1;
        }
        if (vx >= nextBtnX && vx < nextBtnX + nextBtnW) {
            return 1;
        }
        return 0;
    }

    // 9-slice the stock 64x64 rotating crimson cursor cell (tight bbox 8..57 x 4..61)
    // so corners keep native stroke weight while edges stretch smoothly to 4:3.
    template <class Draw>
    static void drawStockCursor(Draw draw, StockChrome::Entry* cursor, int x, int y, int w, int h,
                                unsigned frameIdx, int layer) {
        if (!cursor || cursor->w < 512 || cursor->h < 512) {
            return;
        }
        constexpr int sw = 49, sh = 57, c = 16;
        const int u0 = int(frameIdx % 8u) * 64 + 8;
        const int v0 = int(frameIdx / 8u) * 64 + 4;
        const int mw = w - 2 * c, mh = h - 2 * c;
        const int smw = sw - 2 * c, smh = sh - 2 * c;
        i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
        const mbaa::Quad pieces[8] = {
            {x, y, c, c, u0, v0, c, c, -1, 0, layer},
            {x + w - c, y, c, c, u0 + sw - c, v0, c, c, -1, 0, layer},
            {x, y + h - c, c, c, u0, v0 + sh - c, c, c, -1, 0, layer},
            {x + w - c, y + h - c, c, c, u0 + sw - c, v0 + sh - c, c, c, -1, 0, layer},
            {x + c, y, mw, c, u0 + c, v0, smw, c, -1, 0, layer},
            {x + c, y + h - c, mw, c, u0 + c, v0 + sh - c, smw, c, -1, 0, layer},
            {x, y + c, c, mh, u0, v0 + c, c, smh, -1, 0, layer},
            {x + w - c, y + c, c, mh, u0 + sw - c, v0 + c, c, smh, -1, 0, layer}};
        for (const auto& q : pieces) {
            draw(&cursor->handle, q);
        }
    }

    template <class Draw>
    void queue(Draw draw, const std::vector<const catalog::Art*>& items, size_t selected,
               std::wstring_view infoText) {
        const ULONGLONG now = GetTickCount64();
        auto* bgTex = chrome.ensure(StockChrome::MenuBg);
        auto* cursorTex = chrome.ensure(StockChrome::Cursor);
        auto* rankingTex = chrome.ensure(StockChrome::Ranking);
        auto* beamTex = chrome.ensure(StockChrome::Beam);
        auto* ruleTex = chrome.ensure(StockChrome::Rule);

        i18n::ScopedSpriteState state(i18n::image, D3DTEXF_POINT, 1);
        const mbaa::Quad fill = {0, 0, 640, 480, 0, 0, 0, 0, int(0xff0e121e), 0, 0x300};
        draw(nullptr, fill);
        if (bgTex && bgTex->w >= 640 && bgTex->h >= 480) {
            i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
            const mbaa::Quad menuBg = {
                0, 0, 640, 480, 0, 0, 640, 480, int(0x46ffffff), 0, 0x301};
            draw(&bgTex->handle, menuBg);
        }

        RedBanner banner;
        if (!infoText.empty() && banner.layout(infoText)) {
            banner.queue(draw, bannerTop, beamTex, ruleTex);
        }

        const size_t total = items.size();
        const size_t activeIdx = total ? (std::min)(selected, total - 1) : 0;
        const size_t page = total ? activeIdx / perPage : 0;
        const size_t pageCount = total ? (total + perPage - 1) / perPage : 1;
        const size_t first = page * perPage;
        const size_t pageItems = total > first ? (std::min)(perPage, total - first) : 0;

        // Decode at most 2 thumbnails per frame (prioritizing the selected card) to stay 60fps.
        int decodeBudget = 2;
        if (total) {
            thumbs.ensure(*items[activeIdx], thumbW, thumbH, decodeBudget);
        }

        const unsigned cursorFrame = unsigned((now / 80u) % 10u);
        const int bgColor = viewer.background == 0 ? int(0xff141a2a) : int(0xffeaecef);
        const bool checker = viewer.background == 2;
        for (size_t slot = 0; slot < pageItems; ++slot) {
            const size_t idx = first + slot;
            const bool active = idx == activeIdx;
            const int cx = startX + int(slot % cols) * (cardW + gapX);
            const int cy = startY + int(slot / cols) * (cardH + gapY);
            const int ix = cx + pad;
            const int iy = cy + pad;

            // Authentic MBAACC metallic silver-indigo double bezel (csel_icon00 / net_ranking01).
            // Strictly ascending layers: 111505 prepends within the same layer.
            const int outerColor = active ? int(0xffe4ecfa) : int(0xdc56668a);
            const int midColor = active ? int(0xffb02430) : int(0xaaa6b8da);
            const mbaa::Quad outer = {cx, cy, cardW, cardH, 0, 0, 0, 0, outerColor, 0, 0x302};
            const mbaa::Quad mid = {
                cx + 1, cy + 1, cardW - 2, cardH - 2, 0, 0, 0, 0, midColor, 0, 0x303};
            draw(nullptr, outer);
            draw(nullptr, mid);

            const mbaa::Quad backdrop = {ix, iy, thumbW, thumbH, 0, 0, 0, 0, bgColor, 0, 0x304};
            draw(nullptr, backdrop);
            if (checker) {
                for (int r = 0; r < thumbH; r += 16) {
                    for (int c = (r / 16) % 2 * 16; c < thumbW; c += 32) {
                        const mbaa::Quad tile = {
                            ix + c, iy + r, 16, 16, 0, 0, 0, 0, int(0xffb6bbc0), 0, 0x305};
                        draw(nullptr, tile);
                    }
                }
            }

            if (auto* entry = thumbs.ensure(*items[idx], thumbW, thumbH, decodeBudget)) {
                i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
                const int dw = int(entry->w);
                const int dh = int(entry->h);
                const mbaa::Quad artBox = {ix + (thumbW - dw) / 2,
                                           iy + (thumbH - dh) / 2,
                                           dw,
                                           dh,
                                           0,
                                           0,
                                           dw,
                                           dh,
                                           -1,
                                           0,
                                           0x306};
                draw(&entry->handle, artBox);
            }

            if (active) {
                drawStockCursor(draw, cursorTex, cx - 5, cy - 5, cardW + 10, cardH + 10,
                                cursorFrame, 0x307);
            }
        }

        // Authentic MBAACC metallic gold double-chevron pagination (net_ranking01.png).
        if (pageCount > 1) {
            wchar_t pageBuf[32]{};
            swprintf_s(pageBuf, L"%zu / %zu", page + 1, pageCount);
            if (auto* g = expui::detail::lookupCell(pageBuf, 120, 14, 20,
                                                    mbaa::menu_font::Style::Menu)) {
                queueGlyph(draw, g, (640 - g->width) / 2, pagerY + (pagerH - g->height) / 2, 0x30A);
            }
            if (ruleTex && ruleTex->w >= 512 && ruleTex->h >= 8) {
                i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
                const mbaa::Quad underline = {286,             pagerY + pagerH - 2,
                                              68,              2,
                                              0,               0,
                                              int(ruleTex->w), int(ruleTex->h),
                                              int(0xa8ffffff), 0,
                                              0x309};
                draw(&ruleTex->handle, underline);
            }
            static constexpr int kPulse[4] = {0, 1, 2, 1};
            const int pulse = kPulse[unsigned((now / 120u) % 4u)];
            for (int dir : {-1, 1}) {
                const int bx = dir < 0 ? prevBtnX : nextBtnX;
                const int bw = dir < 0 ? prevBtnW : nextBtnW;
                const bool hovered = hoverArrow == dir;
                const int nudge = hovered ? dir * pulse : 0;
                const int ax = bx + (bw - 21) / 2 + nudge;
                const int ay = pagerY + (pagerH - 25) / 2;
                if (hovered && beamTex && beamTex->w >= 352 && beamTex->h >= 32) {
                    i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
                    const mbaa::Quad glow = {bx - 6,           pagerY + 2,
                                             bw + 12,          pagerH - 4,
                                             0,                0,
                                             int(beamTex->w),  int(beamTex->h),
                                             int(0xd0ffffff),  0,
                                             0x307};
                    draw(&beamTex->handle, glow);
                }
                if (rankingTex && rankingTex->w >= 512 && rankingTex->h >= 512) {
                    i18n::ScopedSpriteState filter(i18n::image, D3DTEXF_LINEAR);
                    const int u = dir < 0 ? 153 : 175;
                    const int tint = hovered ? -1 : int(0xdce8e8f0);
                    const mbaa::Quad chev = {ax, ay, 21, 25, u, 201, 21, 25, tint, 0, 0x308};
                    draw(&rankingTex->handle, chev);
                } else if (auto* arrow = expui::detail::lookupCell(
                               dir < 0 ? L"<<" : L">>", 44, 13, 20,
                               mbaa::menu_font::Style::Menu)) {
                    queueGlyph(draw, arrow, bx + (bw - arrow->width) / 2 + nudge,
                               pagerY + (pagerH - arrow->height) / 2, 0x30A);
                }
            }
        }

        GridGuide guide;
        if (guide.layout()) {
            guide.queue(draw);
        }
    }

    void draw(const std::vector<const catalog::Art*>& items, size_t selected,
              std::wstring_view infoText) noexcept {
        try {
            queue(i18n::menuQuad, items, selected, infoText);
        } catch (...) {
            i18n::report("Cannot queue Special gallery grid");
        }
    }
};

inline Grid grid;
} // namespace special::gallery
