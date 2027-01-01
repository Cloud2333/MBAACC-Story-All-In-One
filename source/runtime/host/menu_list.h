#pragma once
// Special list navigation, pagination, and custom-online screen-25 menu synchronization.
#include "online_invites.h"
#include "menu_graph.h"
#include "selection.h"

inline namespace mbaacc {
namespace expansion {
// --- Menu State & Page Predicates ---
lists::GalleryPages galleryPages;
constexpr char closeAction[] = "SPECIAL_CLOSE";

struct MenuState {
    const char* leaving{};
    bool rebind{}, musicTracks{};
    unsigned shortcuts{};
    size_t root{}, count{}, used{};
};

MenuState menu;

bool gallery() noexcept {
    return session.nav.page == Page::Illustrations || session.nav.page == Page::Endings;
}

bool galleryCanvas() noexcept {
    return gallery() &&
           (session.nav.viewing || galleryPages.level == lists::GalleryPages::Level::Items);
}

bool albums() noexcept {
    return session.nav.page == Page::Music && !menu.musicTracks;
}

bool playbackPage() noexcept {
    return !css.form && (session.nav.page == Page::Movies || session.nav.page == Page::Scenes ||
                         (victory() && quotes::cursor().level == quotes::Level::Quotes));
}

BYTE* activePage(void* manager) noexcept {
    return static_cast<BYTE*>(expui::activePage(static_cast<const BYTE*>(manager)));
}

BYTE* pageIfNamed(void* manager, const char* name) noexcept {
    auto* page = activePage(manager);
    return page && !strcmp(i18n::stringData(page + 8), name) ? page : nullptr;
}

bool onPage(void* manager, const char* name) noexcept {
    return pageIfNamed(manager, name) != nullptr;
}

void select(void* manager, const char* page, int direction = 1) {
    host<void(__thiscall*)(void*, const char*, int)>(kSelectMenuPage)(manager, page, direction);
}

// --- Window Binding & List Activation ---

void closeList(void* manager) {
    const size_t root = menu.root;
    menu = {};
    galleryPages = {};
    if (css.priming) {
        releaseGrid();
    }
    discardPreview();
    retireGridInfo();
    css = {};
    special::media::close();
    skin::menu = {};
    auto* page = pageIfNamed(manager, specialPage);
    if (!page) {
        select(manager, specialPage, -1);
        page = pageIfNamed(manager, specialPage);
    }
    if (page) {
        skin::restoreRow(page, root);
        bgm::background.begin();
    } else {
        bgm::background.end();
    }
}

void bindWindow() {
    if (css.form) {
        bindForms();
        menu.count = 2;
    } else if (victory()) {
        quotes::bindMenu();
        menu.count = quotes::count();
    } else if (albums()) {
        const auto& works = special::catalog::library.albums;
        std::vector<expui::Row> rows;
        rows.reserve(works.size());
        for (const auto& work : works) {
            rows.push_back({work.labels[session.nav.lang], {}, !work.tracks.empty()});
        }
        expui::bindList({L"BGM", {}, rows.data(), rows.size(), 0, session.nav.group}, false);
        menu.count = rows.size();
    } else if (gallery()) {
        galleryPages.bind();
        menu.count = galleryPages.level == lists::GalleryPages::Level::Items
                         ? lists::model.art.size()
                         : skin::menu.used;
    } else {
        lists::bindMenu();
        menu.count = lists::model.rows.size();
    }
}

bool activate(void* manager) {
    if (menu.leaving || (selecting() && !css.form)) {
        return false;
    }
    bindWindow();
    auto* page = pageIfNamed(manager, listPage);
    if (!page) {
        select(manager, listPage);
        page = pageIfNamed(manager, listPage);
    }
    if (!page) {
        return false;
    }
    auto rows = field<BYTE**>(page, 0x40);
    auto end = field<BYTE**>(page, 0x44);
    if (!rows || end <= rows || size_t(end - rows) != backRow + 1) {
        return false;
    }
    for (size_t i = 0; i <= backRow; ++i) {
        if (!rows[i]) {
            return false;
        }
    }
    const auto& win = skin::menu;
    // 1290B0 sums +18 of preceding widgets. A new window must never
    // expose additional labels over the zero steps of a shorter page.
    menu.used = win.used;
    for (size_t i = 0; i < expui::visible; ++i) {
        field<int>(rows[i], 0x0c) = i < win.used && win.lines[i].enabled;
        field<int>(rows[i], 0x18) = i < win.used ? 24 : 0;
    }
    const bool paging = menu.count > expui::visible;
    for (size_t i : {prevRow, nextRow}) {
        field<int>(rows[i], 0x0c) = paging;
        field<int>(rows[i], 0x18) = paging ? 17 : 0;
        i18n::assign(rows[i] + 0x20, !paging ? "" : i == prevRow ? "<<" : ">>", paging ? 2 : 0);
    }
    return skin::restoreRow(page, win.selected) || skin::restoreRow(page, backRow);
}

bool restoreMenu(void* manager) noexcept {
    if (!special::active()) {
        return false;
    }
    if (!session.awaitingMenu && !menu.rebind) {
        return true;
    }
    try {
        if (session.awaitingMenu && !special::takeReturn().action) {
            return true;
        }
        menu.leaving = nullptr;
        menu.rebind = false;
        const auto outcome = std::exchange(css.outcome, grid::Outcome::None);
        if (outcome == grid::Outcome::Back) {
            closeList(manager);
            return true;
        }
        if (outcome == grid::Outcome::Chosen) {
            css.form = css.choice.alternate >= 0;
            if (css.form && css.cursor != size_t(css.choice.alternate)) {
                css.cursor = css.choice.index;
            }
            if (!css.form && !chooseActor(false)) {
                closeList(manager);
                return true;
            }
            primeReturn();
        }
        if (!activate(manager)) {
            closeList(manager);
        }
    } catch (...) {
        closeList(manager);
    }
    return true;
}

// --- Navigation Actions (Focus, Paginate, Back, Choose, Shortcuts) ---

void focus(size_t index) {
    if (css.form) {
        css.cursor = index ? css.choice.alternate : css.choice.index;
        return;
    }
    if (victory()) {
        if (quotes::highlight(index)) {
            quotes::bindMenu();
        }
    } else if (!albums() &&
               (!gallery() || galleryPages.level == lists::GalleryPages::Level::Items)) {
        lists::cursor().index = index;
    }
}

void paginate(bool forward) {
    if (menu.count <= expui::visible) {
        return;
    }
    auto& cursor = victory() ? quotes::selection() : lists::cursor();
    expui::pageList(cursor, menu.count, skin::menu.first, forward);
}

// Use the same action slot as 0357F4..035812. 0858DA owns dispatch and
// destruction. Never tear down a page, open a scene or start audio in Draw.
void requestExit(void* manager, const char* action) {
    i18n::assign(static_cast<BYTE*>(manager) + 0x1C, action, strlen(action));
    field<int>(manager, 0x18) = 1;
    menu.leaving = action;
    if (action == gridAction) {
        primeReturn();
    } else {
        if (css.priming) {
            releaseGrid();
        }
        if (suspended.owner) {
            discardPreview();
        }
    }
}

bool actorChild() noexcept {
    return victory() ? quotes::cursor().level == quotes::Level::Editions
                     : (session.nav.page == Page::Editions && lists::actorFirst()) ||
                           (session.nav.page == Page::Illustrations &&
                            galleryPages.level == lists::GalleryPages::Level::Editions);
}

// Rebuild the private roster only after the last draw, or immediately
// before publishing a two-row form selector on the very same menu tick.
bool returnToActors() {
    if (css.form) {
        if (victory()) {
            if (!quotes::highlight(css.cursor)) {
                return false;
            }
        } else {
            session.nav.actor.index = css.cursor;
        }
        css.form = false;
    } else if (!actorChild() || !(victory() ? quotes::back() : lists::back())) {
        return false;
    }
    return selecting();
}

void back(void* manager) {
    if (css.form || (actorChild() && css.choice.alternate < 0)) {
        return requestExit(manager, gridAction);
    }
    if (actorChild()) {
        if (!returnToActors()) {
            return closeList(manager);
        }
        css.form = true;
    } else if (menu.musicTracks) {
        special::music::player.close();
        menu.musicTracks = false;
    } else if (victory() && quotes::cursor().level == quotes::Level::Quotes) {
        if (!quotes::back()) {
            return closeList(manager);
        }
    } else if (gallery() && galleryPages.level != lists::GalleryPages::Level::Editions) {
        if (!galleryPages.up()) {
            return closeList(manager);
        }
    } else if (session.nav.page == Page::Scenes) {
        if (!lists::back()) {
            return closeList(manager);
        }
    } else {
        return requestExit(manager, closeAction);
    }
    if (!activate(manager)) {
        closeList(manager);
    }
}

void choose(void* manager, size_t index) {
    if (playbackPage()) {
        return requestExit(manager, playAction);
    }
    bool ok;
    if (css.form) {
        ok = chooseActor(index == 1);
    } else if (victory()) {
        ok = quotes::choose(index);
    } else if (albums()) {
        auto& n = session.nav;
        if (n.group != index) {
            n.item = {};
        }
        n.group = index;
        menu.musicTracks = true;
        lists::rebuild();
        ok = true;
    } else if (gallery()) {
        ok = galleryPages.choose(index);
    } else {
        ok = lists::confirm(long(engine::word(0x3CF214)));
    }
    session.nav.failed = !ok;
    if (!galleryCanvas() && !activate(manager)) {
        closeList(manager);
    }
}

void shortcuts(void* manager, unsigned edge) {
    if (css.form) {
        return;
    }
    if (victory() && (edge & expui::Aux) && quotes::cursor().level == quotes::Level::Quotes) {
        auto next = (unsigned(quotes::cursor().quote.filter) + 1) % unsigned(quotes::Filter::Count);
        quotes::player.filter(quotes::Filter(next));
    } else if (menu.count > expui::visible && (edge & expui::pageKeys)) {
        paginate((edge & expui::forwardKeys) != 0);
    } else {
        return;
    }
    if (activate(manager)) {
        skin::signal(gameImage, skin::Cue::Move);
    } else {
        closeList(manager);
    }
}

// --- Custom Online Page Synchronization & Move Dispatch ---

bool available() noexcept;
unsigned onlinePort{};
DWORD onlineRootRow{};

bool syncOnlinePage(void* manager) {
    using namespace custom_online::ui;
    auto& coord = online();
    const auto back = [&] {
        select(manager, "MENU_ROOT", -1);
        if (auto* root = pageIfNamed(manager, "MENU_ROOT")) {
            skin::restoreRow(root, onlineRootRow);
        }
    };
    if (coord.takeBack()) {
        back();
        return true;
    }
    const auto availableForOnline = [] {
        return available() && !special::active() && !cssOwned() && !suspended.owner &&
               !giant_attack::active() && netplay::bridge::detail::isolated(gameImage) &&
               !engine::word(0x3E9B90) && !engine::word(mbaa::rva::battle::kRecording);
    };
    // Only an idle live menu manager can consume a classified invite. Other
    // scenes, child menus, transitions, and private matches retain ownership.
    const auto invite = lobbyInvites.target();
    const bool ready = invite && manager && engine::screen() == 25 && !gameImage[kVnMenuInitFlag] &&
                       manager == i18n::global<void*>(mbaa::rva::menu::kManager) &&
                       field<int>(manager, 0x78) == 2 && field<int>(manager, 0xC4) &&
                       !field<int>(manager, 0x18) && !field<int>(manager, 0x48) &&
                       availableForOnline();
    if (ready && !coord.active()) {
        if (auto* root = pageIfNamed(manager, "MENU_ROOT")) {
            onlineRootRow = field<DWORD>(root, 0x38);
            onlinePort = 0;
            select(manager, entryPage);
            if (!onPage(manager, entryPage)) {
                lobbyInvites.clear();
                i18n::report("Custom online invite page unavailable");
                return true;
            }
        }
    }
    if (!coord.active() && onPage(manager, entryPage)) {
        if (!availableForOnline() ||
            !coord.openFromMenu(onlinePort, i18n::global<HWND>(mbaa::rva::input::kWindow))) {
            if (ready) {
                lobbyInvites.clear();
            }
            i18n::report("Cannot enter custom online");
            back();
            return true;
        }
    }
    if (!coord.ownsScreen25()) {
        return false;
    }
    if (!special::active() && bgm::background.active) {
        bgm::background.end();
    }
    if (ready) {
        if (auto* cur = activePage(manager)) {
            const char* curName = i18n::stringData(cur + 8);
            if ((!strcmp(curName, entryPage) || !strcmp(curName, roomPage)) &&
                coord.acceptInvite(invite)) {
                lobbyInvites.clear();
            }
        }
    }
    if (const auto page = coord.page(); page && !onPage(manager, page)) {
        select(manager, page);
        if (auto* target = pageIfNamed(manager, page)) {
            skin::restoreRow(target, 0);
        }
    }
    return true;
}

int __fastcall moveMenu(void* manager, void*, int direction, int button) {
    const auto original = host<int(__thiscall*)(void*, int, int)>(0x035BC0);
    if (syncOnlinePage(manager)) {
        using Phase = custom_online::Phase;
        auto& coord = online();
        const auto phase = coord.session().phase;
        const bool enabled = coord.ownsScreen25() && field<int>(manager, 0xC4);
        const auto focus = mbaa::input::Focus::current();
        const bool vertical = enabled && focus.local &&
                              (phase == Phase::EntryMenu || phase == Phase::InLobby ||
                               phase == Phase::PostMatchMenu) &&
                              !button && (direction == 2 || direction == 8);
        const int result = original(manager, vertical ? direction : 0, 0);
        if (auto* page = activePage(manager);
            enabled && page && coord.onMenuMove(field<DWORD>(page, 0x38), focus)) {
            skin::signal(gameImage, skin::Cue::Pick);
        }
        return result;
    }
    if (!special::active()) {
        if (button == 1) {
            if (auto* page = pageIfNamed(manager, "MENU_ROOT")) {
                const auto rows = field<BYTE**>(page, 0x40);
                const auto end = field<BYTE**>(page, 0x44);
                const auto row = field<DWORD>(page, 0x38);
                if (rows && end > rows && row < size_t(end - rows) && rows[row] &&
                    i18n::menuTokenId(i18n::stringData(rows[row] + 0x20)) ==
                        ui::MENU_CUSTOM_ONLINEId) {
                    onlineRootRow = row;
                    onlinePort = !(expui::passive(0, true).edge & expui::Ok) &&
                                         (expui::passive(1, true).edge & expui::Ok)
                                     ? 1u
                                     : 0u;
                }
            }
        }
        const int result = original(manager, direction, button);
        if (button == 1) {
            syncOnlinePage(manager);
        }
        return result;
    }
    finishPriming();
    if (menu.leaving) {
        // 035860 refreshes the active action even during the native fade.
        // Keep the requested action until 0858DA dispatches it, without
        // raising the one-shot +18 confirmation flag a second time.
        const int result = original(manager, 0, 0);
        i18n::assign(static_cast<BYTE*>(manager) + 0x1C, menu.leaving, strlen(menu.leaving));
        return result;
    }
    if (session.awaitingMenu || menu.rebind) {
        restoreMenu(manager);
        return original(manager, 0, 0);
    }
    auto* page = pageIfNamed(manager, listPage);
    if (!page) {
        return original(manager, direction, button);
    }
    try {
        const auto in = expui::sample(session.nav.port, false);
        auto& player = special::music::player;
        if (menu.musicTracks) {
            const auto prior = player.track;
            lists::updateMusic(long(engine::word(0x3CF214)), in.focused);
            if (prior != player.track) {
                lists::bindMenu();
            }
        }
        const unsigned keys = (GetAsyncKeyState(VK_TAB) < 0 ? expui::Aux : 0u) |
                              (GetAsyncKeyState(VK_PRIOR) < 0 ? expui::Prev : 0u) |
                              (GetAsyncKeyState(VK_NEXT) < 0 ? expui::Next : 0u);
        const unsigned edge = in.edge | (keys & ~menu.shortcuts);
        menu.shortcuts = keys;
        // 085809/085841 consume the first active port's *edges*, never a
        // held button. A held stick or shortcut on the original port must
        // not latch the entire menu, including fresh presses on the other.
        if (!in.focused || !field<int>(manager, 0xC4)) {
            return original(manager, 0, 0);
        }
        if (!button && direction != 2 && direction != 8 &&
            (edge & (expui::pageKeys | expui::Aux))) {
            const int result = original(manager, 0, 0);
            shortcuts(manager, edge);
            return result;
        }
        const size_t prior = field<DWORD>(page, 0x38);
        // Keep 0358F0's cursor/animation tick. Its A path re-selects this
        // type-3 page (03575E), and B sets +64 for an immediate parent pop.
        const int result = original(manager, button ? 0 : direction, 0);
        const size_t row = field<DWORD>(page, 0x38);
        // Like 0359D9/0359F1, return only movement to 084E29 (SE152).
        size_t index;
        if (button == 2 || (button == 1 && row == backRow)) {
            back(manager);
        } else if (button == 1 && (row == prevRow || row == nextRow)) {
            paginate(row == nextRow);
            if (!activate(manager)) {
                closeList(manager);
            }
        } else if (skin::menu.index(row, index)) {
            if (prior != row || button == 1) {
                focus(index);
            }
            skin::menu.selected = row;
            if (button == 1) {
                choose(manager, index);
            }
        }
        return result;
    } catch (...) {
        i18n::report("Special menu update failed");
        closeList(manager);
        return 0;
    }
}
} // namespace expansion
} // namespace mbaacc
