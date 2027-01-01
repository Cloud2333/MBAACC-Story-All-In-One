#pragma once
// Giant Attack 666 Ranking Board and Result Screen title renderers (rank_font00 & GDI plate).
#include "../team/hud.h"

namespace giant_attack {
constexpr std::wstring_view kTitle = L"GIANT ATTACK 666";

// rank_mode00 contains only ARCADE and SURVIVAL. Use the same screen's
// native italic rank_font00 alphabet, including its baked black edges.
// The scene already owns, caches and releases this atlas at 10AB90.
inline void drawRankTitle(int x, DWORD argb) noexcept {
    auto* font = gameRef<void*>(0x3CD864);
    if (!font) {
        return;
    }
    mbaa::Quad box = {0, 66, 16, 16, 0, 0, 32, 32, static_cast<int>(argb), 0, 0x20D};
    x += 2;
    for (const wchar_t c : kTitle) {
        if (c == L' ') {
            x += 6;
            continue;
        }
        const int index = c - L' ';
        const int advance = c == L'I' ? 6 : c == L'6' ? 11 : c == L'T' ? 12 : 13;
        box[0] = x - (16 - advance) / 2;
        box[4] = (index % 16) * 32;
        box[5] = 60 + (index / 16) * 48;
        drawQuad(font, box);
        x += advance;
    }
}

// Only the first 160px of the PS2 header change. The literal RESULT at
// u=160..239 stays on survival00.dds, with its original baseline and UVs.
struct ResultTitle {
    TeamHudState::Plate plate{TeamHudState::Scene::Battle, false};
    int width{}, height{};

    bool rasterize() {
        plate.width = 256;
        plate.height = 32;
        team_hud_detail::NameDc dc;
        if (!dc.init(plate.texWidth(), plate.texHeight())) {
            return false;
        }
        const mbaa::font::Face face{L"Times New Roman", ANSI_CHARSET, L"en-US"};
        mbaa::font::NameDc::Font font(dc, face, -42, FW_BOLD, true, OUT_TT_PRECIS);
        mbaa::font::Ink ink{};
        const bool ok = font.ok() && dc.scan(kTitle, ink);
        constexpr int inset = TeamHudState::Plate::inset;
        if (!ok || !ink.w || !ink.h || ink.w + 2 * inset > dc.width ||
            ink.h + 2 * inset > dc.height) {
            return false;
        }
        std::vector<uint32_t> mask(dc.width * dc.height);
        dc.paint(ink, inset, inset, mask.data());
        team_hud_detail::outline(plate, mask);
        width = ink.w + 2 * inset;
        height = ink.h + 2 * inset;
        return true;
    }

    bool ready() noexcept {
        auto* device = teamHudDevice();
        if (!device || deviceLost) {
            return false;
        }
        if (plate.sprite.texture && plate.device == device) {
            return true;
        }
        plate.releaseTexture();
        try {
            if (plate.pixels.empty() && !rasterize()) {
                return false;
            }
            if (!team_hud_detail::upload(plate, device)) {
                return false;
            }
            plate.device = device;
            return true;
        } catch (...) {
            return false;
        }
    }
} resultTitle;

inline void releaseTextures() noexcept {
    resultTitle.plate.releaseTexture();
}

inline void drawResultTitle(void* atlas, int x) noexcept {
    if (resultTitle.ready()) {
        auto* handle = &resultTitle.plate.sprite;
        tagUiQuad(&handle, x + 3, 24, 157, 19, 0, 0, resultTitle.width, resultTitle.height,
                  0xFFE0E0E0u, 0x23F);
    }
    tagUiQuad(atlas, x + 160, 17, 80, 32, 160, 224, 80, 32, 0xFFFFFFFFu, 0x23F);
}
} // namespace giant_attack
