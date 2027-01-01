#pragma once
// TEAM BATTLE main-menu submenu construction, hint remapping, and live config persistence.
#include "session.h"
#include "../tag/menu.h"

inline namespace mbaacc {
// Native menu rows keep their action string at +38. The replay hint is remapped
// only when 084DD4 copies the primary key into the main menu's info object.
bool isTeamMenuPageActive() noexcept {
    if (!g_team.page.ptr || !storyCtxGlobalAddr || gameRef(kVnCurrentScreen) != 25) {
        return false;
    }
    auto* mgr = *reinterpret_cast<BYTE**>(storyCtxGlobalAddr);
    return expui::activePage(mgr) == g_team.page.ptr;
}

void* __fastcall teamMenuHintHook(void* self, void*, const char* key, DWORD len) {
    if (len == 9 && key && !memcmp(key, "VS_REPLAY", 9) && isTeamMenuPageActive()) {
        key = "TEAM_REPLAY";
        len = sizeof("TEAM_REPLAY") - 1;
    }
    return reinterpret_cast<void*(__thiscall*)(void*, const char*, DWORD)>(
        gameImage + kTeamMenuHintTarget)(self, key, len);
}

void appendTeamSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent) {
    const auto s = i18n::current();
    if (!parent || !s->catalog) {
        return;
    }
    if (!g_team.configLoaded) {
        g_team.session.config = team::loadConfig(modDirectory);
        g_team.configLoaded = true;
    }
    const auto label = [&](unsigned id) {
        return ui::display(s->lang, id);
    };
    auto* page = createSubmenu(menuRoot, parent, kTeamMenuPage);
    if (!page) {
        return;
    }
    pushMenuItem(parent + 0x40, createMenuPageLink(label(ui::MENU_TEAMId), kTeamMenuPage));
    TeamMenuRefs refs{page};
    addMenuAllowed(page, "TEAM_START");
    addMenuAllowed(page, "VS_REPLAY");
    auto* items = page + 0x40;
    team::normalizeTeamConfig(g_team.session.config);
    const auto& cfg = g_team.session.config;
    const auto row = [&](unsigned idx, unsigned id, const char* hint, uint32_t current,
                         std::initializer_list<unsigned> tokens) {
        auto* r = static_cast<BYTE*>(createTagOptionRow(label(id), hint, current));
        refs.rows[idx] = r;
        if (!r) {
            return;
        }
        int n = 0;
        for (unsigned token : tokens) {
            // Only the primary info key carries the hint. A matching secondary
            // key adds a second line and pushes the bottom of the panel down.
            const char key[] = {"MTWDLSPG"[idx], static_cast<char>('0' + n), 0};
            const char wins[] = {static_cast<char>('1' + n), 0};
            appendTagOptionChoice(r, idx == 2 ? wins : label(token), key, idx == 2 ? n + 1 : n);
            ++n;
        }
        pushMenuItem(items, r);
    };
    row(0, ui::TEAM_MATCHUPId, kTeamMatchHints[cfg.matchup], cfg.matchup,
        {340, 341, 342, 343, 344, 345});
    row(1, 51, "TEAM_TIMER_SPEED", cfg.timerSpeed, {52, 207, 179, 170, 171});
    row(2, 50, "TEAM_WIN_COUNT", cfg.winCount - 1, {0, 0, 0});
    row(3, 38, "TEAM_DIFFICULTY", cfg.difficulty, {39, 40, 41, 42, 43});
    row(4, 44, "TEAM_DAMAGE_LEVEL", cfg.damageLevel, {45, 46, 179, 47, 48});
    row(5, ui::TEAM_SUDDEN_DEATHId, "TEAM_SUDDEN_DEATH", cfg.suddenDeath, {196, 197});
    row(6, ui::TEAM_TAKEOVERId, "TEAM_TAKEOVER", !cfg.takeoverOnKo, {197, 196});
    row(7, ui::TEAM_MARKERSId, "TEAM_MARKERS", team::teamOutlineModeToUiIndex(cfg.playerMarkers),
        {196, 349, 197});
    auto* sep = static_cast<BYTE*>(mbaaNew(0x50));
    if (sep) {
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(sep, "", "", 0);
        teamAt(sep, 0) = reinterpret_cast<DWORD>(gameImage + 0x184820);
        teamAt(sep, 4) = 2;
        teamAt(sep, 0x0C) = 0;
        pushMenuItem(items, sep);
    }
    addStorySubmenuItem(items, label(ui::TEAM_STARTId), "TEAM_START");
    addStorySubmenuItem(items, label(35), "VS_REPLAY");
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
    refs.syncedMarkers = cfg.playerMarkers;
    g_team.page = refs;
}

void tickTeamMenu(bool active) noexcept {
    if (!active) {
        if (g_team.session.phase == team::TeamPhase::Menu) {
            g_team.session.resetSession();
        }
        return;
    }
    auto& s = g_team.session;
    if (!g_team.host.valid) {
        s.phase = team::TeamPhase::Menu;
    }
    for (BYTE* row : g_team.page.rows) {
        if (!row) {
            return;
        }
    }
    if (s.config.playerMarkers != g_team.page.syncedMarkers) {
        teamAt(g_team.page.rows[7], 0x50) = team::teamOutlineModeToUiIndex(s.config.playerMarkers);
        g_team.page.syncedMarkers = s.config.playerMarkers;
    }
    const auto idx = [](unsigned i) {
        return static_cast<uint32_t>(teamAt(g_team.page.rows[i], 0x50));
    };
    team::TeamConfig next{
        idx(0), idx(1),      idx(2) + 1,  idx(3),
        idx(4), idx(5) != 0, idx(6) == 0, team::teamOutlineUiIndexToMode((std::min)(idx(7), 2u))};
    team::normalizeTeamConfig(next);
    const auto& c = s.config;
    if (next == c) {
        return;
    }
    if (next.matchup != c.matchup) {
        mbaaStringAssign(g_team.page.rows[0] + 0x38, kTeamMatchHints[next.matchup]);
    }
    s.config = next;
    g_team.page.syncedMarkers = s.config.playerMarkers;
    gameImage[0x3D4848] = 1;
    if (!team::saveConfig(modDirectory, s.config)) {
        logLine("TEAM settings write failed\r\n");
    }
}
} // namespace mbaacc
