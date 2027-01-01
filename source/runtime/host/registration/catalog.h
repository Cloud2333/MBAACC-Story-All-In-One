#pragma once
// Startup v2 catalog validation: verifies consistent bitmap font_set_id across
// all catalog records and confirms per-locale font banks, menu atlases, and
// gamemenuinfo.ini overrides resolve cleanly before installing host hooks.
#include "../../i18n/lifecycle.h"
#include "../scene_router.h"

inline namespace mbaacc {
void validateRelease(const Snapshot& s) {
    using namespace i18n;
    require(s && s->catalog, "Missing release catalog");
    const auto isBitmapEncoding = [](std::string_view enc) noexcept {
        return enc == "bitmap-zh" || enc == "bitmap-kor" || enc == "bitmap-rus" ||
               enc == "bitmap-fra" || enc == "bitmap-spa";
    };
    const auto& catalog = *s->catalog;
    std::map<std::string_view, std::string_view> fontSets;
    for (const auto& item : catalog.records()) {
        const auto& file = item.second;
        if (isBitmapEncoding(file.encoding)) {
            const auto [entry, inserted] = fontSets.try_emplace(file.encoding, file.font_set_id);
            require(inserted || entry->second == file.font_set_id, "Incompatible bitmap font set");
        }
    }
    for (size_t i = 0; i < std::size(locales); ++i) {
        auto target = std::make_shared<LocaleSnapshot>(AppLang(i), 1, 0, s->catalog);
        ScopedResolveMode scope(target, "base");
        if (isLocalizedSpriteLang(target->lang)) {
            FontFiles fonts;
            require(fonts.resolveFor(*target), "Missing localized font bank or FontEx texture");
            for (size_t j = 0; j < fonts.count; ++j) {
                const auto raw = readDocument(catalog.gameDirectory, fonts.slots[j]->relative);
                require(fonts.validate(raw.data(), raw.size()), "Invalid bitmap bank");
            }
        }
        auto atlas =
            routeScene(target, wideAscii(std::string(menuStems[i]) + ".dds"), Operation::PackCheck);
        require(atlas.action == Action::Override && atlas.file && atlas.file->lang == locales[i],
                "Missing menu atlas");
        auto info = routeScene(target,
                               target->nativeSlot == 1 ? L"information/eng/gamemenuinfo.ini"
                                                       : L"information/jpn/gamemenuinfo.ini",
                               Operation::PackCheck);
        require(info.action == Action::Override && info.file && info.file->lang == locales[i],
                "Missing menu information");
    }
}
} // namespace mbaacc
