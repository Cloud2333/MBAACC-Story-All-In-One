#pragma once
// Native menu widget and submenu builders (page links, buttons, separators, return rows, drama albums).
#include "ports.h"
#include "../modes/drama/catalog.h"

inline namespace mbaacc {
void* createNativeMenuWidget(const char* label, const char* action, int kind, DWORD vtableRva,
                             DWORD flag0C, const DWORD* flag04 = nullptr) {
    void* item = mbaaNew(0x50);
    if (!item) {
        return nullptr;
    }
    i18n::host<void*(__thiscall*)(void*, const char*, const char*, int)>(0x035100)(item, label,
                                                                                   action, kind);
    mbaa::store<DWORD>(item, 0x0C, flag0C);
    if (flag04) {
        mbaa::store<DWORD>(item, 0x04, *flag04);
    }
    mbaa::store<DWORD>(item, 0, reinterpret_cast<DWORD>(gameImage + vtableRva));
    return item;
}

void* createMenuPageLink(const char* label, const char* target) {
    void* item = mbaaNew(0x68);
    if (!item) {
        return nullptr;
    }

    struct Dummy12 {
        DWORD raw[3];
    } unused{};

    reinterpret_cast<void(__thiscall*)(void*, Dummy12)>(gameImage + 0x083870)(item, unused);
    auto* bytes = static_cast<BYTE*>(item);
    mbaa::store<DWORD>(bytes, 0, reinterpret_cast<DWORD>(gameImage + 0x186A20));
    mbaaStringAssign(bytes + 0x20, label);
    mbaaStringAssign(bytes + 0x38, target);
    mbaaStringAssign(bytes + 0x50, target);
    return item;
}

void* createStoryButton(const char* label, const char* action) {
    const DWORD one = 1;
    return createNativeMenuWidget(label, action, 0, 0x183600, 1, &one);
}

void* __stdcall createStoryRootButton() {
    const auto s = i18n::current();
    if (!s || !s->catalog) {
        return createStoryButton("ARCADE", "ARCADE_MODE");
    }
    const char* storyLabel = ui::display(s->lang, ui::MENU_STORYId);
    return createMenuPageLink(storyLabel, "MENU_STORY");
}

void pushMenuItem(void* vec, void* item) {
    if (item) {
        reinterpret_cast<void(__thiscall*)(void*, void**)>(storyVecPushAddr)(vec, &item);
    }
}

void addStorySubmenuItem(void* vec, const char* label, const char* action) {
    pushMenuItem(vec, createStoryButton(label, action));
}

BYTE* createSubmenu(void* menuRoot, void* parent, const char* title) {
    auto* page = static_cast<BYTE*>(mbaaNew(0x68));
    if (!page) {
        return nullptr;
    }
    reinterpret_cast<void(__thiscall*)(void*, void*, void*, DWORD)>(gameImage + 0x0839B0)(
        page, menuRoot, parent, 0);
    mbaa::store<DWORD>(page, 0, reinterpret_cast<DWORD>(gameImage + 0x186A04));
    mbaaStringAssign(page + 0x08, title);
    return page;
}

void addMenuAllowed(void* page, const char* action) {
    reinterpret_cast<void(__thiscall*)(void*, const char*)>(gameImage + 0x035030)(page, action);
}

void appendSubmenuReturn(void* page, bool separator) {
    addMenuAllowed(page, "VS_RETURN");
    void* itemsVec = static_cast<BYTE*>(page) + 0x40;
    if (separator) {
        const DWORD two = 2;
        pushMenuItem(itemsVec, createNativeMenuWidget("", "", 0, 0x184820, 0, &two));
    }
    const char* retLabel = i18n::readUnaligned<const char*>(gameImage + 0x08478F);
    pushMenuItem(itemsVec, createNativeMenuWidget(retLabel, "VS_RETURN", 4, 0x186AB0, 1));
}

void appendDramaAlbumSubmenu(void* pages, void* root, BYTE* albumPage, const drama::Album& album) {
    auto* chapterPage = createSubmenu(root, albumPage, album.menuPage);
    if (!chapterPage) {
        return;
    }
    const auto lang = i18n::currentLang();
    pushMenuItem(
        albumPage + 0x40,
        createMenuPageLink(ui::display(lang, ui::albums[kDramaChapters[album.first].album].id),
                           album.menuPage));
    for (size_t index = album.first; index < album.first + album.count; ++index) {
        const auto& chapter = kDramaChapters[index];
        addMenuAllowed(chapterPage, chapter.action);
        addStorySubmenuItem(chapterPage + 0x40, ui::display(lang, ui::chapters[index].id),
                            chapter.action);
    }
    appendSubmenuReturn(chapterPage);
    pushMenuItem(pages, chapterPage);
}

void appendDramaMenu(void* pages, void* root, BYTE* albumPage) {
    for (const auto& album : kDramaAlbums) {
        appendDramaAlbumSubmenu(pages, root, albumPage, album);
    }
    appendDramaAlbumSubmenu(pages, root, albumPage, kRadioAlbum);
    appendSubmenuReturn(albumPage);
    pushMenuItem(pages, albumPage);
}

void* createTagOptionRow(const char*, const char*, uint32_t, DWORD);
void appendTagOptionChoice(void*, const char*, const char*, int);
} // namespace mbaacc
