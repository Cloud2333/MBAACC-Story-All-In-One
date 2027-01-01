#pragma once
// File-scope facade for the existing screen 25 dispatch and drawPage callbacks.
#include "snow.h"
#include "textures.h"

namespace seasonal_menu {
namespace detail {
inline BYTE* gameImage{};
inline Calendar calendar;
inline Snow snow;

inline void drawSnow(Sprite& sprite, const Layout& layout, unsigned alpha) noexcept {
    i18n::ScopedSpriteState state(gameImage, 2, 2);
    snow.submitted = true;
    for (const auto& f : snow.pool) {
        const int x = f.left(), y = f.top();
        // Step the full AC pool. Cull whole quads at the Information boundary
        // and over compact option rows so visible flakes retain their full UV.
        if (x >= 640 || x + f.w <= 0 || y + f.h <= 0 || y + f.h > bottom) {
            continue;
        }
        const bool underLabel = layout.intersects(x, y, f.w, f.h);
        if (underLabel && layout.compact) {
            continue;
        }
        const auto a = snowAlpha(f, alpha, underLabel);
        if (a) {
            sprite.queue({x, y, f.w, f.h}, (a << 24) | (f.gray() * 0x010101u), 0x102);
        }
    }
}
} // namespace detail

inline void releaseTextures() noexcept {
    detail::retire();
}

inline void drained() noexcept {
    detail::retired.clear();
}

inline void leave() noexcept {
    detail::calendar = {};
    detail::snow.submitted = false;
    releaseTextures();
}

inline void shutdown() noexcept {
    leave();
    drained();
    detail::gameImage = nullptr;
}

inline bool initialize(BYTE* gameImage) noexcept {
    detail::gameImage = detail::clockSites(gameImage) ? gameImage : nullptr;
    return detail::gameImage != nullptr;
}

inline bool onMenu() noexcept {
    return detail::gameImage && detail::gameImage == i18n::image &&
           i18n::global<DWORD>(mbaa::rva::menu::kScreen) == 25;
}

inline bool active() noexcept {
    return onMenu() && detail::calendar.picture != detail::Picture::None;
}

inline void tick() noexcept {
    using namespace detail;
    if (!onMenu()) {
        if (calendar.remaining || calendar.date || !live.empty()) {
            leave();
        }
        return;
    }
    if (calendar.refresh(gameImage)) {
        releaseTextures();
        if (calendar.picture == Picture::Christmas) {
            snow.start(calendar.random);
        }
    } else if (calendar.picture == Picture::Christmas) {
        snow.advance(calendar.random);
    }
}

// The host binds expui::detail::frame on a live device before this call.
// Native page geometry is measured here. maxTextRightX is for external text
// with no known vertical extent, zero if the native rows describe everything.
inline void draw(void* manager, bool rightColumnActive, bool viewingFullscreen,
                 int maxTextRightX) noexcept {
    using namespace detail;
    if (!active() || !manager || manager != i18n::global<void*>(mbaa::rva::menu::kManager) ||
        viewingFullscreen || maxTextRightX > margin || !expui::detail::frame.dev ||
        i18n::field<void*>(manager, 0xd4) || i18n::field<void*>(manager, 0xd8)) {
        return;
    }
    const auto alpha = unsigned(unit(i18n::field<float>(manager, 0x80)) * 255.f);
    if (!alpha) {
        return;
    }
    const auto brightness = unsigned(unit(i18n::field<float>(manager, 0x84)) * 255.f);
    const DWORD color = (alpha << 24) | (brightness * 0x010101u);
    try {
        const auto snap = i18n::current();
        if (!snap || !snap->catalog || snap->deviceEpoch != expui::detail::frame.epoch) {
            return;
        }
        auto& set = textures(*snap);
        const auto picture = calendar.picture;
        auto* body = set.body(picture);
        if (!body || (body->attempted && !body->handle)) {
            return;
        }
        Layout layout;
        if (!layout.resolve(*snap, manager, rightColumnActive) || !body->load(*snap->catalog)) {
            return;
        }
        const auto dest = fit(int(body->width), int(body->height), layout.safeTop);
        if (picture == Picture::Christmas && set.snowflake.load(*snap->catalog)) {
            drawSnow(set.snowflake, layout, alpha);
        }
        i18n::ScopedSpriteState state(gameImage, 1, 1);
        if (dest.w && dest.h) {
            body->queue(dest, color, 0x103);
        }
        if ((picture == Picture::NewYear00 || picture == Picture::NewYear01) &&
            set.fan.load(*snap->catalog)) {
            set.fan.queue(fanRect, color, 0x104);
        }
    } catch (...) {
        i18n::report("Seasonal menu asset unavailable");
    }
}
} // namespace seasonal_menu
