#pragma once
// Compile-time Drama CD & Radio album/chapter tables derived from generated UI metadata.
#include "../session.h"

inline namespace mbaacc {
constexpr drama::Album makeAlbum(size_t i) {
    const auto& a = ui::albums[i];
    return {menuItem(a.id).action, a.first, a.count};
}
constexpr drama::Chapter makeChapter(size_t i) {
    const auto& c = ui::chapters[i];
    return {menuItem(c.id).action, c.path, c.album, ui::albums[c.album].video};
}
constexpr drama::Album kDramaAlbums[] = {makeAlbum(0), makeAlbum(1)};
constexpr auto kRadioAlbum = makeAlbum(2);
constexpr drama::Chapter kDramaChapters[] = {
    makeChapter(0),  makeChapter(1),  makeChapter(2),  makeChapter(3),  makeChapter(4),
    makeChapter(5),  makeChapter(6),  makeChapter(7),  makeChapter(8),  makeChapter(9),
    makeChapter(10), makeChapter(11), makeChapter(12), makeChapter(13), makeChapter(14),
    makeChapter(15), makeChapter(16), makeChapter(17), makeChapter(18), makeChapter(19),
    makeChapter(20)
};
static_assert(_countof(kDramaChapters) == std::size(ui::chapters));
static_assert([] {
    const auto validAlbum = [](const drama::Album& a) {
        return a.count != 0 && a.first <= std::size(kDramaChapters) &&
               a.count <= std::size(kDramaChapters) - a.first;
    };
    for (const auto& a : kDramaAlbums) {
        if (!validAlbum(a)) {
            return false;
        }
    }
    if (!validAlbum(kRadioAlbum)) {
        return false;
    }
    for (const auto& c : kDramaChapters) {
        if (!c.video && c.album >= std::size(kDramaAlbums)) {
            return false;
        }
    }
    return true;
}());
} // namespace mbaacc
