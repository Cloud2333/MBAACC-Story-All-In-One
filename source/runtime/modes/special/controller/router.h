#pragma once
// Top-level Special Mode router: action entry table, media lifecycle, and screen observation.
#include "lists.h"
#include "../win_quotes/player.h"

namespace special {

// --- Entry Dispatch Table ---

struct Entry {
    const char* name;
    Page first;
};

inline constexpr Entry entries[] = {
    {"SPECIAL_SCENARIO", Page::Actors}, {"SPECIAL_CG", Page::Endings},
    {"SPECIAL_MOVIES", Page::Movies},   {"SPECIAL_ART", Page::Artists},
    {"SPECIAL_MUSIC", Page::Music},     {catalog::winQuotesAction, Page::WinQuotes}};

inline const Entry* findEntry(std::string_view action) noexcept {
    for (const auto& e : entries) {
        if (action == e.name) {
            return &e;
        }
    }
    return nullptr;
}

inline bool active() noexcept {
    return session.nav.page != Page::None;
}

// --- Media Lifecycle ---

namespace media {
inline void lost() noexcept {
    gallery::grid.lost();
    gallery::bars.lost();
    win_quotes::lost();
    expui::lost();
}

inline void drained() noexcept {
    gallery::grid.drained();
    gallery::bars.drained();
    win_quotes::retiredPortraits.clear();
    expui::detail::retiredLabels.clear();
    expui::detail::frame.drained();
}

inline void close() noexcept {
    win_quotes::close();
    music::player.close();
    gallery::grid.clear();
    gallery::viewer.clear();
    expui::detail::frame.clear();
    lists::model = {};
    session.nav = {};
    session.awaitingMenu = false;
}

inline void shutdown() noexcept {
    close();
    lost();
    win_quotes::shutdown();
    drained();
    catalog::library = {};
    catalog::directory.clear();
    stockpac::clear();
    session.initialized = false;
}

inline bool init(const wchar_t* modDir) noexcept {
    if (active() || movie::owns() || scenario::owns() || win_quotes::native::owns()) {
        return false;
    }
    if (session.initialized) {
        lost(); // a new catalog may reuse local content keys
    }
    session.initialized = catalog::load(modDir);
    if (session.initialized) {
        session.initialized = win_quotes::init(modDir);
        if (!session.initialized) {
            catalog::library = {};
        }
    }
    return session.initialized;
}

inline bool open(std::string_view action, unsigned lang) noexcept {
    const auto entry = findEntry(action);
    if (win_quotes::native::owns() || !entry || lang >= std::size(i18n::locales) ||
        !session.initialized || movie::owns() || scenario::owns()) {
        return false;
    }
    close();
    try {
        ++session.generation;
        session.nav.lang = lang;
        session.nav.action = entry->name;
        session.nav.enter(entry->first);
        if (entry->first == Page::WinQuotes) {
            if (!win_quotes::open(action, lang)) {
                close();
                return false;
            }
        } else {
            lists::rebuild();
        }
        return true;
    } catch (...) {
        close();
        return false;
    }
}
} // namespace media

// --- Host Dispatch & Observation ---

inline bool init(const wchar_t* modDir) noexcept {
    return media::init(modDir);
}

inline int dispatch(std::string_view action, unsigned port) noexcept {
    if (!findEntry(action)) {
        return 0;
    }
    if (!active() && port < 2 && engine::screen() == 25 && offlineBattleContext() &&
        media::open(action, unsigned(i18n::currentLang()))) {
        session.nav.port = port;
    }
    return 2;
}

inline void beforeDispatch() noexcept {
    if (win_quotes::native::owns()) {
        win_quotes::native::start();
    } else if (scenario::owns()) {
        scenario::start();
    } else if (movie::owns()) {
        movie::start();
    }
}

inline void abort() noexcept {
    scenario::reset();
    movie::reset();
    media::close();
    ++session.generation;
}

inline void observe(unsigned screen, bool ownsSelection = false) noexcept {
    if (!active()) {
        return;
    }
    const unsigned activeLang = unsigned(i18n::activeLang());
    if (session.nav.page == Page::WinQuotes && session.nav.lang != activeLang) {
        session.nav.lang = activeLang;
        if (screen == 25) {
            win_quotes::bindMenu();
        }
    }
    if (screen == 2 || screen == 100 || activeLang != session.nav.lang) {
        abort();
        return;
    }
    if (win_quotes::native::live()) {
        win_quotes::native::observe(screen);
        if (screen == 5 || screen == 25) {
            return;
        }
    }
    if (screen == 20 && ownsSelection) {
        return;
    }
    if (scenario::owns()) {
        scenario::observe(screen);
    } else if (movie::owns()) {
        movie::observe(screen);
    } else if (screen != 25) {
        abort();
    }
}

inline expui::Return takeReturn() noexcept {
    if (!session.awaitingMenu || scenario::owns() || movie::owns() || win_quotes::native::owns() ||
        engine::screen() != 25 || !engine::word(mbaa::rva::menu::kManager)) {
        return {};
    }
    session.awaitingMenu = false;
    session.nav.latch = {};
    if (session.nav.page == Page::WinQuotes) {
        win_quotes::bindMenu();
    }
    return {"MENU_SPECIAL", session.nav.action};
}

inline void lost() noexcept {
    media::lost();
}

inline void shutdown() noexcept {
    abort();
    media::shutdown();
}
} // namespace special
