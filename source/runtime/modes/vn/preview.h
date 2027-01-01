#pragma once
// Per-frame Visual Novel overlay update, keyboard/pad routing, and battle resume handling.
#include "host.h"

inline namespace mbaacc {
void updateVnPreview(IDirect3DDevice9* device) {
    using vn_ingame::Action;
    if (!g_vn.menuPaused && !g_vn.battle.active()) {
        return;
    }
    std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
    if (deviceLost) {
        return;
    }
    const ULONGLONG now = GetTickCount64();
    auto& screen = *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen);
    if (g_vn.battle.active()) {
        const auto result = g_vn.battle.observe(screen, gameImage[kVnBattleWinner]);
        if (!result) {
            return;
        }
        clearVnBattleMedia();
        screen = 25; // Native main menu mode. The same VN session still owns the screen.
        gameImage[kVnMenuInitFlag] = 1;
        g_vn.waitForPadRelease = true;
        g_vn.resetInput();
        if (!g_vn.overlay || !g_vn.overlay->active()) {
            g_vn.menuPaused = false;
            return;
        }
        g_vn.menuPaused = true;
        g_vn.overlay->setAudioVolumes(*reinterpret_cast<const LONG*>(gameImage + kHostBgmVolume),
                                      *reinterpret_cast<const LONG*>(gameImage + kHostSeVolume));
        muteVnMenuMusic();
        g_vn.overlay->resumeBattle(*result, now);
        logLine("VN resumed after native battle\r\n");
        g_vn.overlay->draw(device);
        return;
    }
    if (g_vn.battleQueued) {
        if (g_vn.overlay) {
            g_vn.overlay->draw(device, false);
        }
        return;
    }
    static const bool simulateBattles = [] {
        wchar_t value[2]{};
        return GetEnvironmentVariableW(L"MBAACC_VN_TEST", value, 2) == 1 && value[0] == L'1';
    }();
    const bool openingStory = g_vn.openRequested;
    if (openingStory) {
        g_vn.openRequested = false;
        if (!g_vn.overlay) {
            g_vn.overlay = new vn_ingame::Overlay;
        }
        g_vn.overlay->setAudioVolumes(*reinterpret_cast<const LONG*>(gameImage + kHostBgmVolume),
                                      *reinterpret_cast<const LONG*>(gameImage + kHostSeVolume));
        const auto s = i18n::current();
        if (!s || !s->catalog) {
            g_vn.menuPaused = false;
            logLine("VN could not resolve active locale catalog\r\n");
            return;
        }
        i18n::ScopedResolveMode scope(s, "vn");
        const auto roots = playerRoots(s, "vn");
        const auto saves = std::filesystem::path(modDirectory) / L"Saves";
        if (!g_vn.overlay->open(roots.common, roots.localized, roots.localeCode, saves, now,
                                simulateBattles, "first_battle", true, true)) {
            g_vn.menuPaused = false;
            logLine("VN could not open story.json\r\n");
            return;
        }
        muteVnMenuMusic();
    }
    if (!g_vn.overlay || !g_vn.overlay->active()) {
        restoreVnMenuMusic();
        g_vn.menuPaused = false;
        return;
    }
    D3DDEVICE_CREATION_PARAMETERS params{};
    const bool focused = SUCCEEDED(device->GetCreationParameters(&params)) &&
                         params.hFocusWindow == GetForegroundWindow();
    constexpr int bindings[] = {VK_F8, VK_F9, VK_F6, VK_F7, VK_F5, VK_F4, VK_F3,
                                '1', '2', '3', '4', VK_F1, VK_F10};
    constexpr unsigned exitBinding = _countof(bindings) - 1;
    static_assert(exitBinding == static_cast<unsigned>(Action::Hint));

    // Sample the first focused frame as a baseline so alt-tabbing back with a held key never fires edges.
    const bool acceptInput = focused && g_vn.wasFocused && !openingStory && !g_vn.waitForPadRelease;
    g_vn.wasFocused = focused;

    using namespace menu_keys;
    const auto vnScreen = g_vn.overlay->inputScreen();
    unsigned allowedKeys = kBackBit;
    unsigned allowedMask = kAllBits;
    vn_ingame::MenuPadRepeat repeat{};
    switch (vnScreen) {
    case vn_ingame::Overlay::InputScreen::Title:
        allowedKeys = kConfirmBit | kBackBit | kHorizBits;
        allowedMask = kConfirmBit | kBackBit | kHorizBits;
        break;
    case vn_ingame::Overlay::InputScreen::Endings:
    case vn_ingame::Overlay::InputScreen::Credits:
        allowedKeys = kConfirmBit | kBackBit;
        allowedMask = kConfirmBit | kBackBit;
        break;
    case vn_ingame::Overlay::InputScreen::GameOver:
    case vn_ingame::Overlay::InputScreen::Choices:
        allowedKeys = kAllBits;
        break;
    case vn_ingame::Overlay::InputScreen::PadMenu:
        allowedKeys = kAllBits;
        repeat.allowedDirs = kVertBits;
        repeat.initialDelayMs = 420;
        repeat.repeatIntervalMs = 180;
        break;
    case vn_ingame::Overlay::InputScreen::SaveLoad:
        allowedKeys = kAllBits;
        repeat.allowedDirs = kVertBits | kHorizBits;
        repeat.initialDelayMs = 400;
        repeat.repeatIntervalMs = 170;
        repeat.horizIntervalMs = 240;
        break;
    case vn_ingame::Overlay::InputScreen::History:
        allowedKeys = kAllBits;
        repeat.allowedDirs = kVertBits;
        repeat.initialDelayMs = 380;
        repeat.repeatIntervalMs = 140;
        break;
    default:
        break;
    }

    unsigned keys = 0;
    unsigned navHeld = 0;
    if (focused) {
        keys = mbaa::input::heldKeys(bindings);
        navHeld = mbaa::input::heldKeys(mbaa::input::navigation, allowedKeys);
    }
    const unsigned pressed = acceptInput ? (keys & ~g_vn.bindingPrevKeys) : 0;
    g_vn.bindingPrevKeys = keys;

    const unsigned freshEdges = g_vn.padFreshEdges & allowedMask;
    g_vn.padFreshEdges = 0;
    const unsigned combinedHeld = (g_vn.padHeld | navHeld) & allowedMask;
    const auto pad = g_vn.menuInput.update(now, combinedHeld, freshEdges, acceptInput,
                                           static_cast<unsigned>(vnScreen), repeat);
    const bool padExit = focused && !pressed && pad != vn_ingame::PadInput::None &&
                         g_vn.overlay->updatePad(now, pad);
    if ((pressed & (1u << exitBinding)) || padExit) {
        g_vn.overlay->close();
        restoreVnMenuMusic();
        g_vn.menuPaused = false;
        g_vn.waitForPadRelease = true;
        g_vn.resetInput();
        return;
    }
    auto action = Action::None;
    if (pressed) {
        for (unsigned i = 0; i < exitBinding; ++i) {
            if (pressed & (1u << i)) {
                action = static_cast<Action>(i + 1);
                break;
            }
        }
    }
    if (focused && (pressed || pad == vn_ingame::PadInput::None)) {
        g_vn.overlay->update(now, action);
    }
    if (g_vn.overlay->takeBattleRequest()) {
        const auto& session = g_vn.overlay->session();
        const auto preset = session.resolvedBattlePreset();
        if (session.page().battlePreset && (!preset || !isVnArcadePresetAvailable(*preset))) {
            logLine("VN arcade preset did not resolve to loaded fighters and stage\r\n");
            g_vn.overlay->resumeBattle(vn_ingame::BattleResult::Interrupted, now);
            g_vn.overlay->draw(device);
            return;
        }
        g_vn.battleQueued = true;
    }
    // Hold the last presented story frame until the native match loader takes over.
    g_vn.overlay->draw(device, !g_vn.battleQueued);
}
} // namespace mbaacc
