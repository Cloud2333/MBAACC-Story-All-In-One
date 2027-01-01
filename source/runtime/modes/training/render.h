#pragma once
// Training Mode HUD rendering: hitbox viewer, unified 1P/2P input display, SF6 frame meter,
// and 7-locale menu label sprites.

#include "sites.h"
#include "locale.h"
#include "collision.h"
#include "timeline.h"
#include "../../core/d3d_quad.h"
#include "../../i18n/menu.h"
#include "../../ui/menu_font.h"
#include "../tag/css.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <list>
#include <string>
#include <string_view>
#include <vector>

namespace training {

// ============================================================================
// Render Cache: 7-Locale Menu Labels & Native-Style E/QA Button Icon
// All in-battle HUD icons & text use stock monitor.png, DBGFNT02 & GAUGE01.
// ============================================================================

struct RenderCache {
    struct Glyph {
        std::wstring text;
        int maxWidth{};
        int px{};
        int height{};
        int width{};
        i18n::AppLang lang{};
        mbaa::Texture tex;
        mbaa::NativeTexture native{};
        mbaa::NativeTexture* handle = nullptr;
        i18n::SpritePlacement placement{};
    };

    struct IconTex {
        mbaa::Texture tex;
        mbaa::NativeTexture native{};
        mbaa::NativeTexture* handle = nullptr;
    };

    mbaa::DeviceView device{};
    mbaa::ComPtr<IDWriteFactory> dwrite;
    std::list<Glyph> glyphs;
    std::list<Glyph> retired;
    std::list<IconTex> icons;
    std::list<IconTex> retiredIcons;
    bool eButtonBuilt = false;

    void onDeviceLost() noexcept {
        retired.splice(retired.end(), glyphs);
        retiredIcons.splice(retiredIcons.end(), icons);
        eButtonBuilt = false;
        dwrite.Reset();
        device = {};
    }

    void onPresentUnlocked() noexcept {
        retired.clear();
        retiredIcons.clear();
    }

    void onPresent() noexcept {
        std::unique_lock<std::mutex> lock(mbaacc::localeDeviceMutex, std::try_to_lock);
        if (lock) {
            onPresentUnlocked();
        }
    }

    bool bind(IDirect3DDevice9* dev, uint64_t epoch) noexcept {
        if (!dev || mbaacc::deviceLost) {
            return false;
        }
        const mbaa::DeviceView next{dev, epoch};
        if (!device.matches(next)) {
            onDeviceLost();
            device = next;
        }
        return device.dev != nullptr;
    }

    // Build a 25x25 glossy purple circular E/QA icon matching stock monitor.png's A/B/C/D style
    // (fixed stack array -> zero heap allocations inside noexcept render path).
    mbaa::NativeTexture** ensureEButton() noexcept {
        if (eButtonBuilt) {
            return icons.empty() ? nullptr : &icons.front().handle;
        }
        if (!device.dev) {
            return nullptr;
        }
        constexpr int S = 25;
        constexpr UINT kSu = 25u;
        constexpr float cx = 11.5f;
        constexpr float cy = 11.5f;
        std::array<uint32_t, static_cast<size_t>(kSu) * kSu> px{};

        // 1. Soft drop shadow + white outer rim + black ring + purple glossy interior.
        for (int y = 0; y < S; ++y) {
            for (int x = 0; x < S; ++x) {
                const float sdx = static_cast<float>(x) - (cx + 1.5f);
                const float sdy = static_cast<float>(y) - (cy + 1.5f);
                const float sd = std::sqrt(sdx * sdx + sdy * sdy);
                if (sd <= 10.2f) {
                    px[static_cast<size_t>(y) * S + x] = 0x88000000u;
                }
                const float dx = static_cast<float>(x) - cx;
                const float dy = static_cast<float>(y) - cy;
                const float d = std::sqrt(dx * dx + dy * dy);
                if (d <= 10.4f) {
                    DWORD c = 0xFFE8ECF4u; // outer silver-white rim
                    if (d <= 8.8f) {
                        c = 0xFF14161Cu; // dark bezel ring
                    }
                    if (d <= 6.8f) {
                        // Glossy purple core matching monitor.png A/B/C/D lighting.
                        const bool hi = (dy < -1.0f);
                        c = hi ? 0xFFC878F8u : 0xFF8A3CD0u;
                    }
                    px[static_cast<size_t>(y) * S + x] = c;
                }
            }
        }
        // 2. Crisp bold italic 'E' bitmap centered in the 25x25 circle.
        static constexpr const char* kGlyphE[9] = {
            "..XXXXX.",
            "..XXXXX.",
            ".XX.....",
            ".XXXXX..",
            ".XXXXX..",
            ".XX.....",
            "XX......",
            "XXXXXX..",
            "XXXXXX..",
        };
        static_assert(8 + 8 < S && 7 + 9 < S);
        for (int gy = 0; gy < 9; ++gy) {
            for (int gx = 0; gx < 8; ++gx) {
                if (kGlyphE[gy][gx] == 'X') {
                    const int tx = 8 + gx;
                    const int ty = 7 + gy;
                    px[static_cast<size_t>(ty + 1) * S + (tx + 1)] = 0xE0100818u;
                    px[static_cast<size_t>(ty) * S + tx] = 0xFFFFFFFFu;
                }
            }
        }

        auto tex = mbaa::uploadBgra(device.dev, {reinterpret_cast<const BYTE*>(px.data()), kSu, kSu,
                                                 kSu * 4u, 0, px.size() * sizeof(uint32_t)});
        if (tex) {
            try {
                icons.emplace_front();
                auto& node = icons.front();
                node.tex = std::move(tex);
                node.native.texture = node.tex.Get();
                node.native.w = kSu;
                node.native.h = kSu;
                node.handle = &node.native;
            } catch (...) {
            }
        }
        eButtonBuilt = true;
        return icons.empty() ? nullptr : &icons.front().handle;
    }

    Glyph* lookup(std::wstring_view text, int maxWidth, int pxSize, int height,
                  i18n::AppLang lang) noexcept {
        if (!device.dev || text.empty() || text.size() > 256 || maxWidth < 8 || maxWidth > 1024 ||
            pxSize < 6 || pxSize > 100 || height < 6 || height > 128) {
            return nullptr;
        }
        try {
            for (auto it = glyphs.begin(); it != glyphs.end(); ++it) {
                if (it->lang == lang && it->maxWidth == maxWidth && it->px == pxSize &&
                    it->height == height && it->text == text) {
                    return &(*it);
                }
            }
            std::vector<uint32_t> pixels;
            int outWidth = 0;
            if (!mbaa::menu_font::rasterize(dwrite, lang, text, maxWidth, pxSize, height,
                                            mbaa::menu_font::Style::Menu, pixels, outWidth) ||
                outWidth <= 0) {
                return nullptr;
            }
            Glyph g{};
            g.text.assign(text);
            g.maxWidth = maxWidth;
            g.px = pxSize;
            g.height = height;
            g.width = outWidth;
            g.lang = lang;
            g.tex = mbaa::uploadBgra(
                device.dev, {reinterpret_cast<const BYTE*>(pixels.data()),
                             static_cast<UINT>(g.width), static_cast<UINT>(g.height),
                             static_cast<UINT>(g.width * 4), 0, pixels.size() * sizeof(uint32_t)});
            if (!g.tex) {
                return nullptr;
            }
            g.native.texture = g.tex.Get();
            g.native.w = static_cast<DWORD>(g.width);
            g.native.h = static_cast<DWORD>(g.height);
            g.placement = {0, 0, 0, g.width, g.height, 0, (g.width + 2) / 3};
            if (glyphs.size() >= 32) {
                retired.splice(retired.end(), glyphs, std::prev(glyphs.end()));
            }
            glyphs.push_front(std::move(g));
            glyphs.front().handle = &glyphs.front().native;
            return &glyphs.front();
        } catch (...) {
            return nullptr;
        }
    }
};

inline RenderCache g_renderCache{};

inline void onDeviceLost() noexcept {
    g_renderCache.onDeviceLost();
}

inline void onPresent() noexcept {
    g_renderCache.onPresent();
}

// ============================================================================
// Dynamic 7-Locale Label Resolver for TRAINING DISPLAY Submenu Rows
// ============================================================================

inline i18n::LabelResult resolveLabel(const i18n::LocaleSnapshot& snap, const char* key) noexcept {
    const int rowIdx = tokenToRow(key);
    if (rowIdx < 0) {
        return {i18n::LabelKind::NativeBytes, ""};
    }
    const auto row = static_cast<MenuRow>(rowIdx);
    // English and Japanese menus use stock DBGFNT02 natively for all TRAINING DISPLAY rows.
    if (!i18n::isLocalizedSpriteLang(snap.lang)) {
        return {i18n::LabelKind::NativeBytes, asciiFallback(row)};
    }
    const unsigned langIdx = static_cast<unsigned>(snap.lang);
    const wchar_t* text = menuLabel(langIdx, row);
    std::unique_lock<std::mutex> lock(mbaacc::localeDeviceMutex, std::try_to_lock);
    if (lock && mbaacc::fontsLive && !mbaacc::deviceLost &&
        g_renderCache.bind(mbaacc::teamHudDevice(), snap.deviceEpoch)) {
        // TRAINING DISPLAY uses valueOffsetX = 0xA0 (160 px) and size = 14.
        // At 3x supersampling (height 48), maxWidth 400 => scaledAdvance(14) <= 118 px.
        if (auto* g = g_renderCache.lookup(text, 400, 38, 48, snap.lang)) {
            return {i18n::LabelKind::SpritePlacement, nullptr, &g->placement, &g->handle};
        }
    }
    return {i18n::LabelKind::NativeBytes, asciiFallback(row)};
}

// ============================================================================
// Native Drawing Primitives (640x480 Logical Space)
// ============================================================================

namespace draw_detail {

// Z-layer plan (below Pause Menu 0x2F1, aligned with stock INPUT DISPLAY 0x2CB..0x2CC)
inline constexpr int kZBoxFill = 0x2A8;
inline constexpr int kZBoxEdge = 0x2A9;
inline constexpr int kZBoxMark = 0x2AA;
inline constexpr int kZInputBg = 0x2CB;
inline constexpr int kZInputIcon = 0x2CC;
inline constexpr int kZMeterBg = 0x2D0;
inline constexpr int kZMeterCell = 0x2D1;
inline constexpr int kZMeterMark = 0x2D2;
inline constexpr int kZMeterText = 0x2D3;

inline void solidRect(int x, int y, int w, int h, DWORD argb, int z) noexcept {
    mbaacc::tagSolidRect(x, y, w, h, argb, z);
}

inline void outlineRect(int x, int y, int w, int h, DWORD argb, int z) noexcept {
    if (w <= 0 || h <= 0) {
        return;
    }
    solidRect(x, y, w, 1, argb, z);
    if (h > 1) {
        solidRect(x, y + h - 1, w, 1, argb, z);
    }
    if (h > 2) {
        solidRect(x, y + 1, 1, h - 2, argb, z);
        if (w > 1) {
            solidRect(x + w - 1, y + 1, 1, h - 2, argb, z);
        }
    }
}

inline void dashedOutlineRect(int x, int y, int w, int h, DWORD argb, int z) noexcept {
    if (w <= 0 || h <= 0) {
        return;
    }
    constexpr int kDash = 4;
    constexpr int kStep = 7;
    for (int dx = 0; dx < w; dx += kStep) {
        const int seg = (std::min)(kDash, w - dx);
        solidRect(x + dx, y, seg, 1, argb, z);
        if (h > 1) {
            solidRect(x + dx, y + h - 1, seg, 1, argb, z);
        }
    }
    for (int dy = 0; dy < h; dy += kStep) {
        const int seg = (std::min)(kDash, h - dy);
        solidRect(x, y + dy, 1, seg, argb, z);
        if (w > 1) {
            solidRect(x + w - 1, y + dy, 1, seg, argb, z);
        }
    }
}

// Stock MBAACC DBGFNT02 text renderer (exact call used by native 0x0D1F90 INPUT DISPLAY).
inline void drawNativeDbgText(int x, int y, const char* text, int size, int height,
                              int layerMinus100, DWORD brightness = 255u,
                              DWORD alpha = 255u) noexcept {
    if (!text || !text[0] || !mbaacc::gameImage) {
        return;
    }
    const DWORD args[10] = {
        reinterpret_cast<DWORD>(text),
        0u,
        brightness & 0xFFu,
        alpha & 0xFFu,
        static_cast<DWORD>(layerMinus100),
        reinterpret_cast<DWORD>(mbaacc::gameImage + rva::kDbgFontObj),
        static_cast<DWORD>(size),
        static_cast<DWORD>(height),
        0u,
        0u,
    };
    i18n::drawNativeLabel(x, y, text, args);
}

// Stock MBAACC GAUGE01 arcade battle font (0x1BC334) — bold italic with built-in black shadow
// and arbitrary ARGB tinting.
inline void drawGaugeText(int x, int y, std::string_view text, int glyphW, int glyphH, int stride,
                          DWORD argb, int z, bool rightAlign = false) noexcept {
    mbaacc::tagDrawGauge01Text(x, y, text, glyphW, glyphH, stride, argb, z, rightAlign);
}

inline int measureGaugeW(std::string_view text, int glyphW, int stride) noexcept {
    if (text.empty()) {
        return 0;
    }
    return (static_cast<int>(text.size()) - 1) * stride + glyphW;
}

// --- 1. Hitbox / Hurtbox / Pushbox Viewer (Classic Mizuumi/MBAACC Palette) ---

struct BoxColors {
    DWORD fill;
    DWORD edge;
    bool dashed;
};

inline BoxColors boxPalette(BoxKind kind, bool dim, bool contact) noexcept {
    switch (kind) {
    case BoxKind::Push:
        return {dim ? 0x1AFFFFFFu : 0x34FFFFFFu, dim ? 0x88CCCCCCu : 0xEEFFFFFFu, dim};
    case BoxKind::Hurt:
        return {0x3832E064u, 0xF044F274u, false};
    case BoxKind::HurtStrikeInvuln:
        return {0x2260B8FFu, 0xEC82D0FFu, true};
    case BoxKind::HurtThrowInvuln:
        return {0x2270F0E0u, 0xEC70F2E4u, true};
    case BoxKind::HurtFullInvuln:
        return {0x1EB8DCFFu, 0xF0D2EAFFu, true};
    case BoxKind::HurtArmor:
        return {0x38FFB830u, 0xF5FFD055u, false};
    case BoxKind::Shield:
        return {0x42A868FFu, 0xF5C490FFu, false};
    case BoxKind::Clash:
        return {0x3E38DCF5u, 0xF56CF0FFu, false};
    case BoxKind::ProjectileStrike:
        return {contact ? 0x62FF60C8u : 0x46FF40B4u, 0xFFFF66CCu, false};
    case BoxKind::ProjectileThrow:
        return {contact ? 0x62FF80A0u : 0x46FF6690u, 0xFFFF88AAu, false};
    case BoxKind::Strike:
        return {contact ? 0x66FF5560u : 0x46FF3040u, 0xFFFF4654u, false};
    case BoxKind::Throw:
        return {contact ? 0x66FFA040u : 0x46FF8822u, 0xFFFFA038u, false};
    }
    return {0x30FFFFFFu, 0xE0FFFFFFu, false};
}

inline void renderHitboxes(const CollisionSnapshot& snap, const CameraState& liveCam) noexcept {
    if (snap.count == 0) {
        return;
    }
    // Hoist camera zoom sanitization & 1/128 fixed-point conversion once for all boxes.
    const CameraProjection proj = makeCameraProjection(liveCam);
    for (size_t i = 0; i < snap.count; ++i) {
        const auto& db = snap.boxes[i];
        // Project world-space geometry using the live render camera updated at 0x07AA2C.
        const ScreenRect projected =
            projectScreenRect(db.geom, db.scaleFlag, db.localBox, proj);
        const auto r = clipToLogicalScreen(projected);
        if (!r.valid) {
            continue;
        }
        const auto c = boxPalette(db.kind, db.dim, db.contact);
        solidRect(r.x, r.y, r.w, r.h, c.fill, kZBoxFill);
        if (c.dashed) {
            dashedOutlineRect(r.x, r.y, r.w, r.h, c.edge, kZBoxEdge);
        } else {
            outlineRect(r.x, r.y, r.w, r.h, c.edge, kZBoxEdge);
        }
        if (db.contact && r.w >= 6 && r.h >= 6) {
            const int len = (std::min)(5, (std::min)(r.w, r.h) / 2);
            solidRect(r.x + 1, r.y + 1, len, 1, 0xFFFFFFFFu, kZBoxMark);
            solidRect(r.x + 1, r.y + 1, 1, len, 0xFFFFFFFFu, kZBoxMark);
            solidRect(r.x + r.w - 1 - len, r.y + r.h - 2, len, 1, 0xFFFFFFFFu, kZBoxMark);
            solidRect(r.x + r.w - 2, r.y + r.h - 1 - len, 1, len, 0xFFFFFFFFu, kZBoxMark);
        }
    }
}

// --- 2. Unified Single & Dual Input Display (90px Fixed Width, 45% Backdrop, 16 Rows) ---
// Uses stock grp/system/monitor.png (0x3B4104) arrows & A/B/C/D buttons and stock DBGFNT02
// ("%3u") frame counts in a fixed aligned column after the full icon zone.
//   Left 1P:  [Dir][A][B][C][D]  [%3u]   (x = 8..98, width 90px)
//   Right 2P: [%3u]  [D][C][B][A][Dir]   (x = 542..632, width 90px)

inline void formatFrames3(char (&buf)[4], unsigned frames) noexcept {
    const unsigned n = (std::min)(frames, static_cast<unsigned>(InputHistory::kMaxFrames));
    buf[0] = n >= 100u ? static_cast<char>('0' + (n / 100u)) : ' ';
    buf[1] = n >= 10u ? static_cast<char>('0' + ((n / 10u) % 10u)) : ' ';
    buf[2] = static_cast<char>('0' + (n % 10u));
    buf[3] = '\0';
}

inline void renderInputDisplay(const InputHistory history[2], bool bothSides) noexcept {
    void* monitorTex = mbaa::load<void*>(mbaacc::gameImage, rva::kMonitorTex);
    if (!monitorTex) {
        return;
    }

    constexpr int startY = 124; // exact native 0x7C (0x0D2017)
    constexpr int rowPitch = 13;
    constexpr int boxW = 90;               // Left 8..98, Right 542..632 (20px clear of shifted ATTACK DISPLAY)
    constexpr size_t kMaxVisibleRows = 16; // 124..332, cleanly above full-width Frame Meter at Y=340
    const unsigned sideBegin = bothSides ? 0u : (mbaacc::gameImage[rva::kControlSide] ? 1u : 0u);
    const unsigned sideEnd = bothSides ? 2u : (sideBegin + 1u);

    for (unsigned side = sideBegin; side < sideEnd; ++side) {
        const auto& h = history[side];
        if (h.count == 0) {
            continue;
        }
        const size_t rows = (std::min)(h.count, kMaxVisibleRows);
        const bool isRight = (side == 1u);
        const int boxX = isRight ? 542 : 8;
        const int boxH = static_cast<int>(rows) * rowPitch + 2;
        const int baseIx = isRight ? 618 : 10;
        const int numX = isRight ? 544 : 72;

        // Clean single 45% opacity (0x73) translucent black backdrop matching the Frame Meter.
        solidRect(boxX, startY - 1, boxW, boxH, 0x73000000u, kZInputBg);

        for (size_t r = 0; r < rows; ++r) {
            const auto& e = h.rows[r];
            const int ry = startY + static_cast<int>(r) * rowPitch;

            // Fit 1 Dir + 4 buttons at native 12px pitch (60px); tighten to 10px only if all 5 held.
            const int iconStep = ((e.buttons & 0x1Fu) == 0x1Fu) ? 10 : 12;
            const int stepDir = isRight ? -iconStep : iconStep;
            int ix = baseIx;

            // 1) Stock monitor.png direction arrow (neutral 0/5 renders blank like stock 0x0D1F90).
            if (e.dir >= 1u && e.dir <= 9u && e.dir != 5u) {
                mbaacc::tagUiQuad(monitorTex, ix, ry, 12, 12, static_cast<int>(e.dir) * 25, 0, 25,
                                  25, 0xFFFFFFFFu, kZInputIcon);
            }
            ix += stepDir;

            // 2) Stock monitor.png glossy A/B/C/D icons (+ matching glossy purple E/QA if pressed).
            if (e.buttons != 0) {
                const uint8_t abcd = static_cast<uint8_t>(e.buttons & 0x0Fu);
                if (abcd != 0) {
                    for (unsigned b = 0; b < 4u; ++b) {
                        if ((abcd & (1u << b)) == 0) {
                            continue;
                        }
                        mbaacc::tagUiQuad(monitorTex, ix, ry, 12, 12, static_cast<int>(b) * 25, 25,
                                          25, 25, 0xFFFFFFFFu, kZInputIcon);
                        ix += stepDir;
                    }
                }
                if (e.buttons & 0x10u) {
                    if (auto* eHandle = g_renderCache.ensureEButton()) {
                        mbaacc::tagUiQuad(eHandle, ix, ry, 12, 12, 0, 0, 25, 25, 0xFFFFFFFFu,
                                          kZInputIcon);
                    }
                }
            }

            // 3) Fixed-column native DBGFNT02 "%3u" frame counter after the full icon zone.
            char fbuf[4];
            formatFrames3(fbuf, e.frames);
            drawNativeDbgText(numX, ry - 1, fbuf, 8, 13, 0x1CC, 255u, 255u);
        }
    }
}

// --- 3. SF6-Layout Frame Meter in Native MBAACC Style (GAUGE01 Pixel Font) ---
// Clean translucent backing, 60-frame SF6 color bar with contiguous segment counts inside
// blocks, 10..60 scale ruler & ADV gap callout.

struct PhaseStyle {
    DWORD fill;
    DWORD topShade;
};

inline PhaseStyle phaseStyle(Phase p) noexcept {
    static constexpr PhaseStyle kStyles[] = {
        {0x78101620u, 0u},          // Neutral
        {0xFF34BC68u, 0xFF6CE69Au}, // Startup (SF6 emerald green)
        {0xFFE6424Eu, 0xFFFF8690u}, // Active (SF6 crimson red)
        {0xFF3882E6u, 0xFF7CB4FFu}, // Recovery (SF6 cobalt blue)
        {0xFFEEC83Cu, 0xFFFFE682u}, // Blockstun (SF6 yellow)
        {0xFFFF9230u, 0xFFFFC074u}, // Hitstun (SF6 orange)
        {0xFFC26A26u, 0xFFE49A5Eu}, // Knockdown (burnt amber)
        {0xFF34C4CCu, 0xFF7CE8EEu}, // Movement (SF6 cyan-teal)
        {0xFFAE6CF0u, 0xFFD4A8FFu}, // Shield (violet)
    };
    const size_t idx = static_cast<size_t>(p);
    return idx < std::size(kStyles) ? kStyles[idx] : PhaseStyle{0xFF566070u, 0u};
}

inline void drawCellMarkers(int cx, int cy, int cellW, int cellH, uint16_t markers) noexcept {
    if (markers & (MarkerStrikeInvuln | MarkerThrowInvuln)) {
        solidRect(cx, cy, cellW, 2, 0xFFFFFFFFu, kZMeterMark);
    } else if (markers & MarkerArmor) {
        solidRect(cx, cy, cellW, 2, 0xFFFFD458u, kZMeterMark);
    }
    if (markers & MarkerProjectile) {
        solidRect(cx + 2, cy + 6, 4, 2, 0xFFFF66CCu, kZMeterMark);
    }
    if (markers & MarkerClash) {
        solidRect(cx + 3, cy, 2, cellH, 0xFF6CF0FFu, kZMeterMark);
    }
    if (markers & (MarkerNormalCancel | MarkerSpecialCancel)) {
        solidRect(cx, cy + cellH - 2, cellW, 2, 0xFFF8E878u, kZMeterMark);
    }
    if (markers & (MarkerHitstop | MarkerSuperFreeze)) {
        solidRect(cx, cy, 1, cellH, 0xF0FFFFFFu, kZMeterMark);
    }
}

inline const char* liveStatusAscii(uint16_t m, DWORD& outColor) noexcept {
    if ((m & (MarkerStrikeInvuln | MarkerThrowInvuln)) ==
        (MarkerStrikeInvuln | MarkerThrowInvuln)) {
        outColor = 0xFFB8DCFFu;
        return "INVULN";
    }
    if (m & MarkerStrikeInvuln) {
        outColor = 0xFF82D0FFu;
        return "S-INV";
    }
    if (m & MarkerThrowInvuln) {
        outColor = 0xFF70F2E4u;
        return "T-INV";
    }
    if (m & MarkerArmor) {
        outColor = 0xFFFFD055u;
        return "ARMOR";
    }
    if (m & MarkerShield) {
        outColor = 0xFFC490FFu;
        return "SHIELD";
    }
    if (m & MarkerClash) {
        outColor = 0xFF6CF0FFu;
        return "CLASH";
    }
    if (m & MarkerSuperFreeze) {
        outColor = 0xFFFFFFFFu;
        return "FREEZE";
    }
    if (m & (MarkerNormalCancel | MarkerSpecialCancel)) {
        outColor = 0xFFF4E06Au;
        return "CANCEL";
    }
    return nullptr;
}

inline std::string_view formatUInt(char (&buf)[16], uint32_t value, char prefix = '\0',
                                   char suffix = '\0') noexcept {
    char* const end = buf + sizeof(buf);
    char* p = end;
    if (suffix != '\0') {
        *--p = suffix;
    }
    do {
        *--p = static_cast<char>('0' + (value % 10u));
        value /= 10u;
    } while (value != 0u);
    if (prefix != '\0') {
        *--p = prefix;
    }
    return std::string_view(p, static_cast<size_t>(end - p));
}

inline std::string_view formatSignedFrames(char (&buf)[16], int value) noexcept {
    const uint32_t mag =
        value < 0 ? (0u - static_cast<uint32_t>(value)) : static_cast<uint32_t>(value);
    const char sign = value > 0 ? '+' : (value < 0 ? '-' : '\0');
    return formatUInt(buf, mag, sign, 'F');
}

inline void drawSf6StatsRow(const FrameTimeline& tl, unsigned side, int x, int y,
                            int rightEdgeX) noexcept {
    const auto& st = tl.action[side];
    const DWORD sideCol = (side == 0u) ? 0xFF68B8FFu : 0xFFFF6E78u;
    const DWORD lblCol = 0xFFD0DCECu;
    const DWORD dimCol = 0xFFA0ACC0u;

    drawGaugeText(x, y, side == 0u ? "1P" : "2P", 11, 13, 9, sideCol, kZMeterText);

    auto drawField = [&](const char* lbl, int fx, bool hasVal, uint32_t val, DWORD valCol) {
        drawGaugeText(fx, y + 1, lbl, 10, 12, 8, lblCol, kZMeterText);
        if (hasVal) {
            char buf[16];
            drawGaugeText(fx + 14, y, formatUInt(buf, val), 11, 13, 9, valCol, kZMeterText);
        } else {
            drawGaugeText(fx + 14, y, "-", 11, 13, 9, dimCol, kZMeterText);
        }
    };

    const bool hasAtk = st.hasDisplay && st.displayConfirmedAttack;
    drawField("S", x + 38, hasAtk && st.dispStartup > 0, st.dispStartup, 0xFF52E888u);
    drawField("A", x + 106, hasAtk && st.dispActive > 0, st.dispActive, 0xFFFF646Eu);
    drawField("R", x + 174, hasAtk, st.dispRecovery, 0xFF68B2FFu);
    drawField("T", x + 242, st.hasDisplay && st.dispTotal > 0, st.dispTotal, 0xFFF4F8FFu);

    // SF6 Advantage readout (green for +, red for -, white for 0)
    drawGaugeText(x + 324, y + 1, "ADV", 10, 12, 8, lblCol, kZMeterText);
    if (tl.hasAdvantage[side]) {
        const int adv = tl.advantage[side];
        char abuf[16];
        const DWORD advCol =
            adv > 0 ? 0xFF52EE88u : (adv < 0 ? 0xFFFF606Au : 0xFFFFFFFFu);
        drawGaugeText(x + 362, y, formatSignedFrames(abuf, adv), 12, 14, 9, advCol, kZMeterText);
    } else {
        drawGaugeText(x + 362, y, "-", 11, 13, 9, dimCol, kZMeterText);
    }

    // Live state indicator on right end of stats line.
    DWORD badgeCol = 0xFFFFFFFFu;
    if (const char* tag = liveStatusAscii(tl.liveMarkers[side], badgeCol)) {
        drawGaugeText(rightEdgeX, y + 1, tag, 10, 12, 8, badgeCol, kZMeterText, true);
    }
}

inline void renderFrameMeter(const FrameTimeline& tl) noexcept {
    // Full-width bottom strip (14..626, Y=340..430) cleanly below 16-row Dual Input (124..332)
    // and right above native Magic Circuit (Y>=438), with ~45% translucent backdrop.
    constexpr int panelX = 14;
    constexpr int panelY = 340;
    constexpr int panelW = 612;
    constexpr int panelH = 90;

    // Lightweight ~45% opacity (0x73) translucent strip matching native aesthetic.
    solidRect(panelX, panelY, panelW, panelH, 0x73000000u, kZMeterBg);
    solidRect(panelX, panelY, panelW, 1, 0x38FFFFFFu, kZMeterBg);
    solidRect(panelX, panelY + panelH - 1, panelW, 1, 0x38FFFFFFu, kZMeterBg);

    // 1P top telemetry & 2P bottom telemetry.
    drawSf6StatsRow(tl, 0u, panelX + 6, panelY + 4, panelX + panelW - 8);
    drawSf6StatsRow(tl, 1u, panelX + 6, panelY + 71, panelX + panelW - 8);

    // Synchronized 60-frame SF6 dual bar geometry (x = 44..583 -> 540 px, 8x14 chunky blocks).
    constexpr int barX = 44;
    constexpr int scaleY = panelY + 20;
    constexpr int barY1 = panelY + 32;
    constexpr int barY2 = panelY + 50;
    constexpr int cellW = 8;
    constexpr int cellH = 14;
    constexpr int pitch = 9;
    constexpr size_t visCols = FrameTimeline::kVisibleColumns;

    // Left P1/P2 row labels.
    drawGaugeText(panelX + 6, barY1 + 1, "1P", 10, 12, 8, 0xFF68B8FFu, kZMeterText);
    drawGaugeText(panelX + 6, barY2 + 1, "2P", 10, 12, 8, 0xFFFF6E78u, kZMeterText);

    // SF6 10 / 20 / 30 / 40 / 50 / 60 frame scale ruler above the bar (every 5th column).
    static constexpr const char* kRulerLabels[6] = {"10", "20", "30", "40", "50", "60"};
    static_assert(visCols == 60u);
    for (size_t step = 0; step < visCols / 5u; ++step) {
        const int cx = barX + static_cast<int>(step * 5u + 4u) * pitch;
        if ((step & 1u) != 0u) {
            drawGaugeText(cx + 6, scaleY, kRulerLabels[step >> 1], 8, 10, 6, 0xC8D4E0EEu,
                          kZMeterText, true);
            solidRect(cx + 3, barY1 - 2, 2, 2, 0xCCE8F0F8u, kZMeterMark);
        } else {
            solidRect(cx + 3, barY1 - 2, 1, 2, 0x77A8B8CCu, kZMeterMark);
        }
    }

    static_assert(visCols <= FrameTimeline::kHistoryCapacity);
    const uint64_t total = tl.totalCols;
    const uint64_t startCol = total > visCols ? (total - visCols) : 0;
    const size_t activeVis = static_cast<size_t>(total - startCol);

    // Unified single pass over active columns:
    //  1) Draw cells & non-zero markers for both players (kZMeterCell / kZMeterMark)
    //  2) Track & flush contiguous non-neutral run counts inside blocks (kZMeterText)
    //  3) Track visible [firstVis, lastVis] span for the frozen advantage gap callout
    const bool checkAdvGap = tl.state == MeterState::Frozen && tl.hasAdvantage[0] &&
                             tl.advEndTick > tl.advStartTick && activeVis > 0;
    size_t firstVis = activeVis;
    size_t lastVis = 0;
    Phase runPhase[2]{Phase::Neutral, Phase::Neutral};
    size_t runStart[2]{0, 0};

    const auto flushRun = [&](unsigned s, size_t endIdx) noexcept {
        if (runPhase[s] == Phase::Neutral) {
            return;
        }
        const size_t runLen = endIdx - runStart[s];
        // Inside 8x14 blocks (9px pitch): 2 cols=17px fits 1 digit (10px); >=10 cols fits 2 digits.
        if (runLen >= 2u) {
            char rbuf[16];
            const std::string_view label = formatUInt(rbuf, static_cast<uint32_t>(runLen));
            const int segX = barX + static_cast<int>(runStart[s]) * pitch;
            const int segW = static_cast<int>(runLen) * pitch - 1;
            const int cy = (s == 0u) ? barY1 : barY2;
            const int tw = measureGaugeW(label, 10, 7);
            const int tx = segX + (std::max)(0, (segW - tw) / 2);
            drawGaugeText(tx, cy + 1, label, 10, 12, 7, 0xFFFFFFFFu, kZMeterText);
        }
    };

    size_t ringIdx = static_cast<size_t>(startCol % FrameTimeline::kHistoryCapacity);
    for (size_t i = 0; i < activeVis; ++i) {
        const int cx = barX + static_cast<int>(i) * pitch;
        const Column& col = tl.ring[ringIdx];
        if (++ringIdx == FrameTimeline::kHistoryCapacity) {
            ringIdx = 0;
        }
        if (checkAdvGap && col.tick >= tl.advStartTick && col.tick < tl.advEndTick) {
            if (firstVis == activeVis) {
                firstVis = i;
            }
            lastVis = i;
        }
        for (unsigned s = 0; s < 2u; ++s) {
            const int cy = (s == 0u) ? barY1 : barY2;
            const auto& cell = col.player[s];
            const PhaseStyle style = phaseStyle(cell.phase);
            solidRect(cx, cy, cellW, cellH, style.fill, kZMeterCell);
            if (style.topShade != 0u) {
                solidRect(cx, cy, cellW, 2, style.topShade, kZMeterCell);
            }
            if (cell.markers != MarkerNone) {
                drawCellMarkers(cx, cy, cellW, cellH, cell.markers);
            }
            if (cell.phase != runPhase[s]) {
                flushRun(s, i);
                runPhase[s] = cell.phase;
                runStart[s] = i;
            }
        }
    }
    flushRun(0u, activeVis);
    flushRun(1u, activeVis);

    // Draw trailing empty timeline slots.
    for (size_t i = activeVis; i < visCols; ++i) {
        const int cx = barX + static_cast<int>(i) * pitch;
        solidRect(cx, barY1, cellW, cellH, 0x55101620u, kZMeterCell);
        solidRect(cx, barY2, cellW, cellH, 0x55101620u, kZMeterCell);
    }

    // SF6 Advantage Gap Callout over the exact recorded [advStartTick, advEndTick) interval.
    if (firstVis < activeVis) {
        const int gx = barX + static_cast<int>(firstVis) * pitch;
        const int gw = static_cast<int>(lastVis - firstVis + 1) * pitch - 1;
        const int gy = (tl.advFasterSide == 0u) ? barY1 : barY2;
        const bool p1Plus = tl.advantage[0] > 0;
        const DWORD fillC = p1Plus ? 0x3A44E882u : 0x3AFF5462u;
        const DWORD edgeC = p1Plus ? 0xD058F292u : 0xD0FF6672u;
        solidRect(gx, gy + 1, gw, cellH - 2, fillC, kZMeterMark);
        outlineRect(gx, gy + 1, gw, cellH - 2, edgeC, kZMeterMark);
    }

    // Total interaction frames on the right of the dual bars (e.g. "22F").
    if (total > 0) {
        char tbuf[16];
        const std::string_view label =
            formatUInt(tbuf, static_cast<uint32_t>(std::min<uint64_t>(total, 999u)), '\0', 'F');
        drawGaugeText(panelX + panelW - 6, barY1 + 10, label, 10, 12, 7,
                      tl.state == MeterState::Frozen ? 0xFFC0D4ECu : 0xFFFFFFFFu, kZMeterText, true);
    }
}

} // namespace draw_detail

// ============================================================================
// Top-Level Overlay Entry Point
// ============================================================================

inline void renderOverlay() noexcept {
    if (!drawable()) {
        return;
    }
    ensureConfigLoaded();
    const bool showBoxes = g_config.hitboxViewer && g_session.collision.count > 0;
    const bool showInput = customInputActive();
    const bool showMeter = g_config.frameMeter;
    if (!showBoxes && !showInput && !showMeter) {
        return;
    }
    std::unique_lock<std::mutex> lock(mbaacc::localeDeviceMutex, std::try_to_lock);
    if (!lock || mbaacc::deviceLost ||
        !g_renderCache.bind(mbaacc::teamHudDevice(), i18n::currentDeviceEpoch())) {
        return;
    }
    i18n::ScopedSpriteState spriteState(mbaacc::gameImage, 2, 1);
    if (showBoxes) {
        draw_detail::renderHitboxes(g_session.collision, readCameraState());
    }
    if (showInput) {
        draw_detail::renderInputDisplay(g_session.input, g_config.dualInput);
    }
    if (showMeter) {
        draw_detail::renderFrameMeter(g_session.timeline);
    }
}

} // namespace training
