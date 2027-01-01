#pragma once
// Device-scoped D3D9 sprite cache and deferred retirement for seasonal menu art assets.
#include <list>

#include "../../i18n/catalog.h"
#include "../../ui/gallery_image.h"
#include "../../ui/glyph.h"
#include "calendar.h"
#include "layout.h"

namespace seasonal_menu::detail {
using expui::detail::NativeTexture;
static_assert(sizeof(void*) == 4 && offsetof(NativeTexture, texture) == 8 &&
              offsetof(NativeTexture, w) == 0x28 && offsetof(NativeTexture, h) == 0x2c);

struct Sprite {
    const char* path;
    unsigned width, height;
    expui::detail::Texture texture{};
    NativeTexture native{};
    NativeTexture* handle{};
    bool attempted{};

    bool load(const i18n::Catalog& catalog) {
        if (attempted) {
            return handle != nullptr;
        }
        attempted = true;
        const auto* file = catalog.listed(path);
        if (!file || !file->bytes || file->bytes > 1024u * 1024u ||
            catalog.gameDirectory.empty() || file->relative.empty()) {
            return false;
        }
        special::gallery::Bytes data;
        if (!mbaa::readExact(catalog.gameDirectory + file->relative, data, 1024u * 1024u,
                             file->bytes)) {
            return false;
        }
        special::gallery::Bitmap bitmap;
        if (!special::gallery::decode(data, bitmap) ||
            bitmap.format != special::gallery::Format::Png || bitmap.premultiplied ||
            bitmap.width != width || bitmap.height != height) {
            return false;
        }
        texture = expui::detail::upload(
            {bitmap.pixels.data(), width, height, width * 4, 0, bitmap.pixels.size()});
        if (!texture) {
            return false;
        }
        native.texture = texture.Get();
        native.w = width;
        native.h = height;
        handle = &native;
        return true;
    }

    void queue(Rect dest, DWORD color, int layer) noexcept {
        const mbaa::Quad box = {dest.x,     dest.y,      dest.w,     dest.h, 0,    0,
                                int(width), int(height), int(color), 0,      layer};
        // 06D344 dereferences EDX before reading the texture, width and height.
        NativeTexture** const slot = &handle;
        i18n::menuQuad(slot, box);
    }
};

// Stable nodes and handle addresses even across publication and device changes.
struct Textures {
    IDirect3DDevice9* device = expui::detail::frame.dev;
    uint64_t epoch{}, deviceEpoch{};
    Sprite christmas{"common/base/seasonal/christmas.png", 349, 218};
    Sprite newYear00{"common/base/seasonal/newyear00.png", 256, 193};
    Sprite newYear01{"common/base/seasonal/newyear01.png", 368, 225};
    Sprite birthday{"common/base/seasonal/birthday00.png", 355, 229};
    Sprite fan{"common/base/seasonal/fan.png", 72, 40};
    Sprite snowflake{"common/base/seasonal/snowflake.png", 32, 32};

    explicit Textures(const i18n::LocaleSnapshot& snap)
        : epoch(snap.epoch), deviceEpoch(snap.deviceEpoch) {}

    Textures(const Textures&) = delete;
    Textures& operator=(const Textures&) = delete;

    Sprite* body(Picture picture) noexcept {
        switch (picture) {
        case Picture::Christmas:
            return &christmas;
        case Picture::NewYear00:
            return &newYear00;
        case Picture::NewYear01:
            return &newYear01;
        case Picture::Birthday00:
            return &birthday;
        default:
            return nullptr;
        }
    }
};

inline std::list<Textures> live, retired;

inline void retire() noexcept {
    retired.splice(retired.end(), live);
}

inline Textures& textures(const i18n::LocaleSnapshot& snap) {
    if (!live.empty() &&
        (live.front().device != expui::detail::frame.dev || live.front().epoch != snap.epoch ||
         live.front().deviceEpoch != snap.deviceEpoch)) {
        retire();
    }
    if (live.empty()) {
        live.emplace_back(snap);
    }
    return live.front();
}
} // namespace seasonal_menu::detail
