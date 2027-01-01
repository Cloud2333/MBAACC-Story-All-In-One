#pragma once
// Special/Expansion mode lifecycle adapter: availability, private asset resolution, dispatch, and gallery loop.
#include "battle_state.h"
#include "menu_render.h"

namespace training {
void onDeviceLost() noexcept;
void shutdown() noexcept;
} // namespace training

namespace rollback_host {
void cancel() noexcept;
} // namespace rollback_host

inline namespace mbaacc {
namespace expansion {
// --- Mode Availability, Lifecycle Reset & Shutdown ---
// 09F280 also clears both route/stat banks during world scene setup.
HostState scenarioState;

bool modesIdle() noexcept {
    return !isSurvivalActive() && !isSurvivalRankingActive() && !isTeamActive() &&
           !isTeamReplayOwned() && !isTagActive() && !g_tag.replay.browserOwned &&
           !g_tag.replay.playbackOwned && !inBossRush() && !i18n::options.open();
}

bool available() noexcept {
    return offlineBattleContext() && modesIdle();
}

void reset() noexcept {
    releaseGrid();
    discardPreview();
    css = {};
    information.reset();
    galleryInfoCache.reset();
    clearSuppressedInfo();
    menu = {};
    galleryPages = {};
    skin::menu = {};
    if (special::movie::owns()) {
        g_opMoviePath[0] = 0;
    }
    special::abort();
    bgm::background.end();
    scenarioState.restore();
}

void shutdown() noexcept {
    rollback_host::cancel();
    training::shutdown();
    shutdownCustomOnline();
    seasonal_menu::shutdown();
    reset();
    special::shutdown();
    retireInfo(UINT64_MAX);
    giant_attack::state.stop(false);
    system_voice::onExit(false);
    system_voice::restoreStock();
}

void localeChanged() noexcept {
    if (css.priming && engine::screen() != 20) {
        releaseGrid();
    }
    discardPreview();
    seasonal_menu::releaseTextures();
    releaseMenuSprites();
    special::lost();
    training::onDeviceLost();
    css.infoCache.valid = false;
    galleryInfoCache.reset();
    skin::menu = {};
}

// --- Private Asset Resolution & Menu Action Dispatch ---

std::optional<i18n::Route> resolve(const LocaleSnapshot& snap, std::string_view key,
                                   i18n::Operation op) {
    if (auto route = special::music::resolve(snap, key, op)) {
        return route;
    }
    if (online().ownsNativeCss() && key.size() >= 13 && key.compare(0, 13, "grp/c_sel_aa/") == 0 &&
        snap.catalog && unsigned(snap.lang) < std::size(i18n::locales)) {
        // Prefer the extended sheet (tile 36), including during asynchronous teardown.
        const auto& cat = *snap.catalog;
        char ebossKey[MAX_PATH * 2];
        constexpr std::string_view kPrefix = "eboss/";
        if (key.size() < sizeof(ebossKey) - kPrefix.size()) {
            memcpy(ebossKey, kPrefix.data(), kPrefix.size());
            memcpy(ebossKey + kPrefix.size(), key.data(), key.size());
            ebossKey[kPrefix.size() + key.size()] = '\0';
            if (auto match = i18n::matchNormalizedIndexed(
                    cat, i18n::Catalog::kBaseMode, int(snap.lang),
                    {ebossKey, kPrefix.size() + key.size()})) {
                return i18n::resolveMatch(cat, match, op);
            }
        }
    }
    if (cssOwned()) {
        if (auto resource = skin::cssRoute(snap, key, op)) {
            return resource;
        }
    }
    i18n::Route result;
    if (special::scenario::resolve(key, op, result) || quotes::native::resolve(key, op, result)) {
        return result;
    }
    return {};
}

bool playing() noexcept {
    return special::scenario::owns() || special::movie::owns() || quotes::native::owns();
}

int dispatch(std::string_view action) noexcept {
    const auto* entry = special::findEntry(action);
    const bool giant = action == giant_attack::kStart || action == giant_attack::kRanking;
    if (!entry && !giant && action != playAction && action != gridAction && action != closeAction) {
        return 0;
    }
    information.reset();
    clearSuppressedInfo();
    vsSelected = false;
    g_localBossOwner = LocalBossOwner::None;
    try {
        if (!available() || giant_attack::active() || engine::screen() != 25 || playing()) {
            if (special::active()) {
                reset();
            }
        } else if (giant && !special::active()) {
            return giant_attack::dispatch(action);
        } else if (entry && !special::active()) {
            setStoryEdition(0);
            special::dispatch(action, arcadePlayerSide());
            if (special::active()) {
                menu = {};
                menu.root = size_t(entry - special::entries);
                galleryPages = {};
                bgm::background.begin();
                if (!selecting()) {
                    menu.rebind = true;
                    engine::menu();
                    return 2;
                }
                if (enterGrid()) {
                    return 2;
                }
                reset();
            }
        } else if (special::active() && menu.leaving && action == menu.leaving) {
            menu.leaving = nullptr;
            if (action == gridAction && returnToActors() && enterGrid()) {
                return 2;
            }
            if (action == closeAction) {
                css.outcome = grid::Outcome::Back;
                engine::menu();
                return 2;
            }
            if (action == playAction && playbackPage()) {
                if (victory() ? quotes::choose(quotes::selection().index)
                              : lists::confirm(long(engine::word(0x3CF214)))) {
                    bgm::background.yield();
                    return 2;
                }
                engine::menu(true);
                return 2;
            }
            reset();
        }
    } catch (...) {
        reset();
    }
    engine::menu(true);
    session.awaitingMenu = false;
    return 2;
}

// --- Frame Dispatch, Observation & Gallery Exclusive Loop ---

void stopMenuBgmIfIdle() noexcept {
    if (bgm::background.active &&
        (engine::screen() != 25 || !available() || giant_attack::active() ||
         online().ownsScreen25())) {
        bgm::background.end();
    }
}

void beforeDispatch() noexcept {
    const DWORD screen = engine::screen();
    // Native texture wrappers survive a same-device Reset. Drop a parked
    // visit on the game thread before any dispatch can reuse an old epoch.
    if (suspended.owner && (!canResumeGrid() || !special::active() ||
                            (screen != 25 && !(screen == 20 && cssOwned())))) {
        if (css.priming && screen != 20) {
            releaseGrid();
        }
        discardPreview();
    }
    seasonal_menu::tick();
    system_voice::suspend(system_voice::requiresStock());
    // Screen 12 dispatches 08A150. On an interrupted exit the page and
    // its rows may already have been destroyed by the native controller.
    if (screen != 12 && i18n::options.open()) {
        system_voice::onExit(false);
        i18n::optionsControl = i18n::languageRow = nullptr;
        i18n::options.abandon();
    }
    if (!special::active()) {
        stopMenuBgmIfIdle();
        return;
    }
    if (screen == 2 || screen == 100 || !available() || giant_attack::active()) {
        reset();
        return;
    }
    const bool pending = playing();
    if (special::scenario::world()) {
        scenarioState.save();
    }
    special::beforeDispatch();
    if (!special::scenario::world()) {
        scenarioState.restore();
    }
    if (pending && !playing() && engine::screen() == 25 &&
        !engine::word(mbaa::rva::menu::kManager)) {
        engine::menu(true);
    }
}

void observe() noexcept {
    if (!special::active()) {
        stopMenuBgmIfIdle();
        return;
    }
    const DWORD screen = engine::screen();
    const bool movie = special::movie::owns();
    if (cssOwned() && screen != 20 && !(css.priming && screen == 25)) {
        releaseGrid();
    }
    special::observe(screen, cssOwned() && css.generation == session.generation);
    if (!special::scenario::world()) {
        scenarioState.restore();
    }
    if (movie && !special::movie::owns()) {
        g_opMoviePath[0] = 0;
    }
    if (!special::active()) {
        reset();
    } else if (!playing() && (screen == 20 || screen == 25)) {
        bgm::background.resume();
    }
}

bool screenChanged(DWORD screen) noexcept {
    if (screen != 25) {
        seasonal_menu::leave();
    }
    if (screen != 25 || !engine::word(mbaa::rva::menu::kManager)) {
        information.reset();
        clearSuppressedInfo();
        if (g_tag.menuPage) {
            g_tag.clearMenuPointers();
        }
        g_team.page = nullptr;
    }
    if (screen == 2 || screen == 100) {
        if (special::active() || cssOwned()) {
            reset();
        }
        if (system_voice::optionRow) {
            system_voice::onExit(false);
        }
    }
    if (screen != 25 && !special::active() && bgm::background.active) {
        bgm::background.end();
    }
    if (giant_attack::screenChanged(screen)) {
        return true;
    }
    return special::active();
}

void syncMenuBgm(void* manager) noexcept {
    const bool onSpecial = !special::active() && available() && !giant_attack::active() &&
                           !online().ownsScreen25() && engine::screen() == 25 &&
                           onPage(manager, specialPage);
    if (onSpecial) {
        bgm::background.begin();
    } else if (!special::active() && bgm::background.active) {
        bgm::background.end();
    }
}

bool tickExclusive() noexcept {
    if (!galleryCanvas()) {
        return false;
    }
    try {
        const auto in = expui::sample(session.nav.port, true);
        if (session.nav.viewing) {
            const auto mouse = special::gallery::grid.sampleMouse(in.focused);
            if (((in.edge & expui::Cancel) || mouse.rightClick) && !session.nav.latch.blocked) {
                galleryPages.up();
            } else {
                lists::tick(in, long(engine::word(0x3CF214)));
            }
        } else {
            const auto action = lists::tickGrid(in);
            if (action == lists::GridAction::Move) {
                skin::signal(gameImage, skin::Cue::Move);
            } else if (action == lists::GridAction::Back) {
                // Draw one clean exit frame before restoreMenu() activates Categories/Editions.
                drawGallery();
                galleryPages.up();
                menu.shortcuts = expui::Prev | expui::Next | expui::Aux;
                menu.rebind = true;
                return true;
            }
        }
        drawGallery();
    } catch (...) {
        session.nav.viewing = false;
        galleryPages.level = lists::GalleryPages::Level::Editions;
        session.nav.failed = menu.rebind = true;
    }
    return true;
}

void __cdecl battleTick() {
    if (!special::scenario::beforeBattleTick()) {
        host<void(__cdecl*)()>(0x0CB3D0)();
    }
}
} // namespace expansion
} // namespace mbaacc
