#pragma once
// On-demand GDI/D3D9 sprite cache for localized MENU_TAG "CUSTOM" and "PAD" binding words.
#include "../team/hud.h"
#include "../../ui/menu_font.h"
#include "menu.h"

inline namespace mbaacc {
// Reuse the HUD's GDI and managed D3D9 upload path for the two TAG words.
// Keep the handle addresses stable for the host's deferred quad queue.
struct TagBindSprite {
    TeamHudState::Plate plate{TeamHudState::Scene::Battle, false};
    TeamSpriteHandle* handle = &plate.sprite;
    i18n::SpritePlacement placement{};

    bool prepare(IDirect3DDevice9* device, AppLang lang, bool pad) {
        if (plate.sprite.texture) {
            if (plate.device == device) {
                return true;
            }
            plate.releaseTexture();
        }
        using namespace team_hud_detail;
        const auto word = i18n::wideText(tagBindWord(lang, pad), -1, CP_UTF8);
        plate.width = 128;
        // Measure the full GDI line (including external leading) on a taller
        // canvas, then center the actual ink in the 48-texel menu cell.
        plate.height = 32;
        constexpr int cellHeight = 48;
        NameDc dc;
        if (word.empty() || !dc.init(plate.texWidth(), plate.texHeight())) {
            return false;
        }
        Ink ink{};
        for (int size = 36; size >= 24; --size) {
            NameDc::Font font(dc, mbaa::menu_font::gdiFace(lang), -size, FW_BOLD, true);
            if (!font.ok() || !dc.scan(word, ink)) {
                return false;
            }
            if (ink.w && ink.w + 2 * Plate::inset <= dc.width &&
                ink.h + 2 * Plate::inset <= cellHeight) {
                break;
            }
            ink = {};
        }
        if (!ink.w) {
            return false;
        }
        dc.whitePlate(ink, Plate::inset, plate.pixels);
        const bool uploaded = upload(plate, device);
        std::vector<uint32_t>{}.swap(plate.pixels);
        if (!uploaded) {
            return false;
        }
        plate.device = device;
        const int width = ink.w + 2 * Plate::inset;
        placement = {0, 0, (dc.height - cellHeight) / 2, width, cellHeight, 0, (width + 2) / 3};
        return true;
    }
};

TagBindSprite tagBindSprites[std::size(i18n::locales)][2];

void releaseTagBindSprites() noexcept {
    for (auto& language : tagBindSprites) {
        for (auto& word : language) {
            word.plate.releaseTexture();
        }
    }
}

i18n::LabelResult resolveTagBindSprite(AppLang lang, bool pad) noexcept {
    using namespace i18n;
    constexpr LabelResult missing{LabelKind::Missing, nullptr};
    if (static_cast<unsigned>(lang) >= std::size(tagBindSprites)) {
        return missing;
    }
    try {
        // Never wait for Reset or a locale switch while resolving a menu label.
        std::unique_lock<std::mutex> lock(localeDeviceMutex, std::try_to_lock);
        if (!lock || !fontsLive || deviceLost) {
            return missing;
        }
        auto& word = tagBindSprites[int(lang)][int(pad)];
        auto* device = teamHudDevice();
        if (device && word.prepare(device, lang, pad)) {
            return {LabelKind::SpritePlacement, nullptr, &word.placement, &word.handle};
        }
    } catch (...) {
        report("TAG binding sprite unavailable");
    }
    return missing;
}
} // namespace mbaacc
