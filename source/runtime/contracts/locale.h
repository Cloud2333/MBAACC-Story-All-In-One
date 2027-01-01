#pragma once
// Supported UI language identifiers, code-page/slot helpers, asset mode names, and locale snapshots.
#include <cstdint>
#include <memory>
#include <utility>

namespace i18n {
enum class AppLang : int { Jpn = 0, Eng = 1, Zh = 2, Kor = 3, Rus = 4, Fra = 5, Spa = 6 };

constexpr bool isExtendedBitmapLang(AppLang lang) noexcept {
    return lang == AppLang::Rus || lang == AppLang::Fra || lang == AppLang::Spa;
}

constexpr bool isWesternLang(AppLang lang) noexcept {
    return lang == AppLang::Eng || isExtendedBitmapLang(lang);
}

constexpr int nativeSlot(AppLang lang) noexcept {
    return isWesternLang(lang) ? 1 : 0;
}

constexpr unsigned codePage(AppLang lang) noexcept {
    switch (lang) {
    case AppLang::Zh:
        return 936u;
    case AppLang::Kor:
        return 949u;
    case AppLang::Rus:
        return 1251u;
    case AppLang::Fra:
    case AppLang::Spa:
        return 1252u;
    default:
        return 932u;
    }
}

inline constexpr const char* locales[] = {"jpn", "eng", "zh", "kor", "rus", "fra", "spa"};

constexpr bool isLocalizedSpriteLang(AppLang lang) noexcept {
    return lang == AppLang::Zh || lang == AppLang::Kor || isExtendedBitmapLang(lang);
}

constexpr const char* modes[] = {"base",  "vn",        "react", "mbac",   "boss_rush",
                                 "drama", "heroine12", "vs",    "special"};

class Catalog;
struct MenuCatalog;

struct LocaleSnapshot {
    const AppLang lang;
    const int nativeSlot;
    const uint64_t epoch, deviceEpoch;
    const std::shared_ptr<const Catalog> catalog;
    const std::shared_ptr<const MenuCatalog> menu;

    explicit LocaleSnapshot(AppLang l, uint64_t generation = 0, uint64_t device = 0,
                            std::shared_ptr<const Catalog> files = {},
                            std::shared_ptr<const MenuCatalog> atlas = {})
        : lang(l), nativeSlot(i18n::nativeSlot(l)), epoch(generation), deviceEpoch(device),
          catalog(std::move(files)), menu(std::move(atlas)) {}
};

using Snapshot = std::shared_ptr<const LocaleSnapshot>;
} // namespace i18n
