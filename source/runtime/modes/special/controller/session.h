#pragma once
// Special Mode session navigation state and native engine screen/trace helpers.
#include "assets.h"
#include "../../../ui/list.h"
#include "../../../../../vn_ingame/runtime/battle.h"

namespace survival {
inline uint32_t bgmForStage(uint32_t) noexcept;
}

inline namespace mbaacc {
extern int g_storyEdition;
void setStoryEdition(int);
void __stdcall beginStoryBgm(int);
bool offlineBattleContext() noexcept;
bool isVnArcadePresetAvailable(const vn_ingame::BattlePreset&);
}

namespace special {
enum class Page {
    None,
    Editions,
    Actors,
    Scenes,
    Movies,
    Endings,
    Artists,
    Illustrations,
    Music,
    WinQuotes
};

struct Navigation {
    Page page{};
    const char* action{};
    unsigned lang{}, port{};
    expui::Cursor edition{}, actor{}, item{};
    size_t group{}, category{};
    bool failed{}, viewing{};
    expui::Latch latch;

    void enter(Page next) noexcept {
        page = next;
        latch = {};
        failed = false;
    }
};

struct Session {
    Navigation nav;
    uint64_t generation{};
    bool awaitingMenu{};
    bool initialized{};

    void requestReturn(bool failed = false) noexcept {
        awaitingMenu = true;
        nav.failed = failed;
        nav.latch = {};
    }
};

inline Session session;

namespace engine {
inline DWORD& word(DWORD rva) noexcept {
    return i18n::global<DWORD>(rva);
}

inline BYTE& byte(DWORD rva) noexcept {
    return i18n::global<BYTE>(rva);
}

inline DWORD& screen() noexcept {
    return word(mbaa::rva::menu::kScreen);
}

inline void enter(unsigned id, BYTE pulse = 1) noexcept {
    screen() = id;
    byte(0x1C9C96) = pulse;
}

inline void menu(bool failed = false) noexcept {
    session.requestReturn(failed);
    i18n::host<int(__cdecl*)()>(0x08B760)();
}

inline void trace(const char* event, const char* key, int raw = 0) noexcept {
    char line[320]{};
    _snprintf_s(line, _TRUNCATE, "Special %llu %s screen=%lu state=%lX source=%.130s result=%d\r\n",
                session.generation, event, screen(), word(0x3B40A4), key, raw);
    if (i18n::localeLog) {
        i18n::localeLog(line);
    } else {
        i18n::report(line);
    }
}
} // namespace engine
} // namespace special
