#pragma once
// Outer frame dispatch, menu tick orchestration, and D3D9 Reset/Present hooks.
#include "online_adapter.h"
#include "special_adapter.h"
#include "local_selection.h"
#include "../modes/tag/bind_sprite.h"

inline namespace mbaacc {
namespace intro {
void crossDeviceLost() noexcept;
}

void releaseMenuSprites() noexcept {
    mbaa::releaseOwners(intro::crossDeviceLost, system_voice::releaseSprite,
                        giant_attack::releaseTextures, releaseTagBindSprites,
                        custom_online::ui::releaseMatchHud);
}

void __cdecl dispatchQueuedVnBattle() {
    mbaa::diagnostics::snapshotScene(battleWord(kVnCurrentScreen), g_storyEdition);
    // Commit during the game update, before the dispatcher reads the screen.
    // The loader and VS demo render normally on this tick and subsequent ticks.
    if (g_vn.battleQueued && !isTeamActive()) {
        g_vn.battleQueued = false;
        const unsigned side = arcadePlayerSide();
        std::optional<vn_ingame::BattlePreset> preset;
        {
            std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
            if (g_vn.overlay) {
                preset = g_vn.overlay->session().resolvedBattlePreset();
            }
        }
        restoreVnMenuMusic(false);
        g_vn.battle.begin(side);
        g_vn.arcadeDraw = false;
        g_vn.roundTarget = preset ? preset->roundsToWin : 0;
        g_vn.permanentMaxPorts = preset ? preset->permanentMaxPorts(side) : 0;
        g_vn.menuPaused = false;
        if (preset) {
            startVnArcadeBattle(side, *preset);
            char message[160];
            sprintf_s(message, "VN arcade fight: P%u actor %u, CPU %u, stage %u, music %u\r\n",
                      side + 1, preset->player, preset->opponent, preset->stage, preset->music);
            logLine(message);
        } else {
            reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + kVnVsCpuStart)(side);
            *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 20;
            gameImage[kVnMenuInitFlag] = 1;
            logLine("VN handed off to native VS CPU character select\r\n");
        }
    }
    tickCustomOnline();
    expansion::beforeDispatch();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnBeforeDispatchTarget)();
    expansion::observe();
    // Loader completion can redirect to Title without ever ticking the main menu.
    const auto current = battleWord(kVnCurrentScreen);
    mbaa::diagnostics::snapshotScene(current, g_storyEdition);
    cleanupMenuOwnership(current);
}

void cleanupMenuOwnership(DWORD screen) noexcept {
    if (online().active()) {
        return; // retain the native 25 manager across private CSS and battle
    }
    if (expansion::screenChanged(screen)) {
        return;
    }
    dispatchBossExit(screen);
    screen = battleWord(kVnCurrentScreen);
    const bool mainMenu = screen == 25;
    if (screen == 20 || screen == 26 || mainMenu || screen == 2) {
        resetPrebattle();
    }
    teamScreenChanged(screen);
    if (screen == 26 && g_tag.replay.playbackOwned) {
        endTagReplayPlaybackToBrowser();
    }
    if (!mainMenu && screen != 2) {
        return;
    }

    indexedCells = nullptr;
    g_expandedGrid = false;
    vsSelected = false;
    g_localBossOwner = LocalBossOwner::None;
    // Only a direct return to Main Menu should restore the originating submenu.
    setStoryEdition(0);
    const bool survival = isSurvivalActive();
    const bool tagBattle = isTagActive();
    if (survival) {
        abortSurvivalSession();
    }
    if (survival || !mainMenu) {
        g_survival.returnToSurvival = mainMenu;
    }
    if (!mainMenu) {
        g_drama.returnToStory = false;
        g_heroine12.returnToStory = false;
        abortTagReplayAll(false);
    } else if (tagBattle || isTagReplayOwned()) {
        abortTagReplayAll(true);
    }
}

mbaa::MenuView menuView(const BYTE* manager) noexcept {
    auto* page = expui::activePage(manager);
    const bool capture = page && page == g_tag.menuPage && g_tag.capturingPort < 0;
    return {page, capture ? expui::activeRow(page) : nullptr};
}

void __cdecl tickMenuWithVn() {
    ensureThreadStackGuarantee();
    if (online().ownsScreen25() && i18n::global<void*>(mbaa::rva::menu::kManager)) {
        gameImage[kVnMenuInitFlag] = 0; // 085788 would allocate a second menu over the parked one
    }
    if (expansion::tickExclusive()) {
        return;
    }
    const bool h12Active = isHeroine12Active();
    const bool dramaActive = g_drama.requested >= 0 || g_drama.playing >= 0;
    if (!g_vn.menuPaused && !g_vn.waitForPadRelease && !dramaActive && !h12Active &&
        !g_heroine12.waitForRelease) {
        g_vn.clearPadEdges();
        if (!online().ownsScreen25() && tickTagMenuCapturePre()) {
            return;
        }
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnMenuTickTarget)();
        auto* context = *reinterpret_cast<void**>(storyCtxGlobalAddr);
        expansion::restoreOnlineInfo(context);
        if (!context || *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 25) {
            if (g_tag.menuPage) {
                g_tag.clearMenuPointers();
            }
            g_team.page = nullptr;
            return;
        }
        const auto selectPage = reinterpret_cast<void(__thiscall*)(void*, const char*, int)>(
            gameImage + kSelectMenuPage);
        if (expansion::syncOnlinePage(context)) {
            return;
        }
        if (expansion::restoreMenu(context)) {
            return;
        }
        expansion::syncMenuBgm(context);
        if (g_drama.returnToStory || g_heroine12.returnToStory) {
            selectPage(context, "MENU_STORY", 1);
            g_drama.returnToStory = false;
            g_heroine12.returnToStory = false;
        } else if (giant_attack::consumeReturn()) {
            selectPage(context, giant_attack::kPage, 1);
        } else if (g_survival.returnToSurvival) {
            selectPage(context, kSurvivalMenuPage, 1);
            g_survival.returnToSurvival = false;
        } else if (g_team.returnToMenu) {
            selectPage(context, kTeamMenuPage, 1);
            g_team.returnToMenu = false;
        } else if (g_tag.session.returnToTagMenu) {
            selectPage(context, kTagMenuPage, 1);
            g_tag.session.returnToTagMenu = false;
        }
        // selectPage and online restoration can replace the entire page vector.
        // Read only the active owner. An inactive TEAM menu still ends its session.
        if (g_tag.menuPage || g_team.page.ptr) {
            const auto* manager = *reinterpret_cast<BYTE**>(storyCtxGlobalAddr);
            const auto screen = mbaa::load<DWORD>(gameImage, kVnCurrentScreen);
            const auto view = menuView(manager);
            if (view.row) {
                tickTagMenuSyncPost(view.row);
            }
            tickTeamMenu(screen == 25 && view.page && view.page == g_team.page.ptr);
        } else {
            tickTeamMenu(false);
        }
        return;
    }
    if (g_drama.playing >= 0) {
        drawDramaStage();
    }
    const mbaa::input::MenuDevices devices(gameImage);
    if (!devices.poll(i18n::hostAddress)) {
        g_vn.waitForPadRelease = false;
        g_vn.clearPadEdges();
        g_heroine12.waitForRelease = false;
        g_heroine12.clearPadEdges();
        if (dramaActive) {
            const BYTE* empty[] = {nullptr, nullptr};
            tickDramaControls(empty);
        }
        return;
    }
    const BYTE* ports[] = {mbaa::input::record(devices.manager, 0),
                           mbaa::input::record(devices.manager, 1)};
    if (dramaActive) {
        tickDramaControls(ports);
        return;
    }
    constexpr unsigned kDirBits = menu_keys::kVertBits | menu_keys::kHorizBits;
    const bool heroine = h12Active || g_heroine12.waitForRelease;
    const bool waiting = heroine ? g_heroine12.waitForRelease : g_vn.waitForPadRelease;
    const bool opening = heroine ? g_heroine12.openRequested : g_vn.openRequested;
    bool horizontal = false;
    if (!heroine) {
        std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
        horizontal = g_vn.overlay && g_vn.overlay->titleMenuOpen();
    }
    const bool enter = heroine && GetAsyncKeyState(VK_RETURN) < 0;
    auto& history = heroine ? g_heroine12.padPrevPortDirs : g_vn.padPrevPortDirs;
    const auto sample = mbaa::input::samplePorts(
        ports, history, kDirBits, horizontal, waiting, opening, vn_ingame::padMenuHeld,
        vn_ingame::menuFreshEdges, vn_ingame::menuPadHeld, enter,
        heroine ? g_heroine12.suppressStartOnEnter : nullptr, menu_keys::kBackBit);
    auto& held = heroine ? g_heroine12.padHeld : g_vn.padHeld;
    auto& edges = heroine ? g_heroine12.padFreshEdges : g_vn.padFreshEdges;
    held = sample.held;
    if (waiting) {
        if (heroine) {
            constexpr int extra[] = {VK_SPACE, 'Z', 'X', VK_BACK, 'W', 'A', 'S', 'D'};
            g_heroine12.waitForRelease = sample.waiting || enter ||
                                         mbaa::input::heldKeys(mbaa::input::navigation, ~1u) ||
                                         mbaa::input::heldKeys(extra);
        } else {
            g_vn.waitForPadRelease =
                sample.waiting || mbaa::input::heldKeys(mbaa::input::navigation);
        }
    }
    edges = waiting || opening ? 0 : edges | sample.edges;
}

void __stdcall onD3dBeforeReset() {
    lostLocaleDevice();
    if (rollback_host::diagnostic) {
        rollback_host::cancel();
    }
    {
        std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
        if (g_drama.presentation) {
            g_drama.presentation->releaseTexture();
        }
        if (g_vn.overlay) {
            g_vn.overlay->releaseTexture();
        }
        if (g_heroine12.player) {
            g_heroine12.player->releaseTexture();
        }
    }
}

void holdAcEndingLogo() noexcept {
    // AC waits on the ending song after its staff roll. The host starts its own fade
    // six seconds into the logo. A skip moves the logo clock straight to six seconds.
    const int track = mbaa::load<int>(gameImage, 0x3CF218);
    if ((track != 95 && track != 97) || !mbaa::load<int>(gameImage, 0x3D2748) ||
        !mbaa::load<int>(gameImage, 0x3B5070) || mbaa::load<int>(gameImage, 0x3B5078) != 100) {
        return;
    }
    const int ticks = mbaa::load<int>(gameImage, 0x3CF17C);
    const float now = mbaa::load<float>(gameImage, 0x3B6048);
    auto& logoStart = *reinterpret_cast<float*>(gameImage + 0x3B6050);
    const float age = now - logoStart;
    // Both source recordings begin on the first script tick, including time spent reading.
    const int songTicks = track == 95 ? 6872 : 7191;
    if (age >= 5.0f && age < 5.9f && ticks < songTicks) {
        logoStart = now - 5.0f;
    }
}

void __stdcall onD3dPresent(IDirect3DDevice9* dev) {
    ensureThreadStackGuarantee();
    const bool canPresent = dev && gameImage && !deviceLost;
    if (rollback_host::diagnostic) {
        if (canPresent) {
            rollback_host::present();
        } else {
            rollback_host::cancel();
        }
    }
    if (!canPresent) {
        return;
    }
    const HWND window = gameRef<HWND>(kHostHwnd);
    game_ime::detach(window ? window : gameRef<HWND>(kHostMainHwnd));
    const mbaa::DeviceView frame{dev, g_teamOutlineEnabled ? i18n::currentDeviceEpoch() : 0};
    g_team.device = frame.dev;
    if (g_teamOutlineEnabled) {
        team_outline::onDeviceReady(frame.dev, static_cast<uint32_t>(frame.epoch));
    }
    // Presentation capture/hold failure (e.g. driver-forced MSAA) is cosmetic, never fatal.
    (void)online().onD3dPresent(frame.dev);
    if (std::exchange(online_host::releaseCss, false)) {
        teamHudReleaseAll(onlineNameHud);
    }
    expansion::present(frame.dev);
    if (isHeroine12Active()) {
        updateHeroine12(frame.dev);
        return;
    }
    if (g_drama.requested >= 0 || g_drama.playing >= 0) {
        updateDramaPlayback(frame.dev);
        return;
    }
    updateVnPreview(frame.dev);
    if (g_storyEdition == 1 && isArcadeMode()) {
        holdAcEndingLogo();
    }
}
} // namespace mbaacc
