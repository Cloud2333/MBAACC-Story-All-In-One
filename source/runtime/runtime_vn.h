#pragma once
// Internal partition of source/runtime/hook.cpp (included inside hook.cpp's anonymous namespace).
// In-game Visual Novel overlay session, input coalescing, and VN arcade battle handoff/rules.

struct VnState {
    vn_ingame::Overlay* overlay = nullptr;
    IDirectSoundBuffer* mutedMenuMusic = nullptr;
    LONG menuMusicVolume = DSBVOLUME_MAX;
    bool openRequested = false;
    bool menuPaused = false;
    bool waitForPadRelease = false;
    unsigned padHeld = 0;
    unsigned padFreshEdges = 0;
    unsigned padPrevPortDirs[2]{};
    unsigned bindingPrevKeys = 0;
    bool wasFocused = false;
    vn_ingame::MenuPadController menuInput;
    vn_ingame::BattleHandoff battle;
    bool battleQueued = false;
    bool arcadeDraw = false;
    unsigned roundTarget = 0, permanentMaxPorts = 0;
    bool gakihaBattle = false, stageOverride = false, musicOverride = false;
    std::string battleStageNorm, battleMusicNorm;
    int battleMusicSlot = -1;
    bool battleLoopOverridden = false;
    DWORD battlePreviousLoop = 0;
    double battlePreviousLoopPos = 0;

    void resetInput() noexcept {
        clearPadEdges();
        bindingPrevKeys = 0;
        wasFocused = false;
        menuInput.reset();
    }

    void clearPadEdges() noexcept {
        padHeld = padFreshEdges = 0;
        padPrevPortDirs[0] = padPrevPortDirs[1] = 0;
    }

    void clearBattleMedia() noexcept {
        gakihaBattle = false;
        battleLoopOverridden = false;
        battleMusicSlot = -1;
        stageOverride = musicOverride = false;
        battleStageNorm.clear();
        battleMusicNorm.clear();
    }
} g_vn;

void muteVnMenuMusic() {
    if (g_vn.mutedMenuMusic) return;
    auto* buffer = hostBgmBuffer();
    LONG current = DSBVOLUME_MAX;
    if (buffer && SUCCEEDED(buffer->GetVolume(&current)) && SUCCEEDED(buffer->SetVolume(DSBVOLUME_MIN))) {
        buffer->AddRef();
        g_vn.mutedMenuMusic = buffer;
        g_vn.menuMusicVolume = current;
    }
}

void restoreVnMenuMusic(bool restoreVolume = true) {
    if (!g_vn.mutedMenuMusic) return;
    if (restoreVolume) g_vn.mutedMenuMusic->SetVolume(g_vn.menuMusicVolume);
    g_vn.mutedMenuMusic->Release();
    g_vn.mutedMenuMusic = nullptr;
}

void setVnBattleLoop() {
    if (!gameImage || g_vn.battleMusicSlot < 0 || g_vn.battleLoopOverridden) return;
    const BYTE* entry = gameImage + 0x3CF220 + static_cast<size_t>(g_vn.battleMusicSlot) * 0x30;
    memcpy(&g_vn.battlePreviousLoop, entry + 0x04, sizeof(g_vn.battlePreviousLoop));
    memcpy(&g_vn.battlePreviousLoopPos, entry + 0x08, sizeof(g_vn.battlePreviousLoopPos));
    setBgmLoopEntry(g_vn.battleMusicSlot, 1, 0.0);
    g_vn.battleLoopOverridden = true;
}

void clearVnBattleMedia() {
    if (g_vn.battleLoopOverridden)
        setBgmLoopEntry(g_vn.battleMusicSlot, g_vn.battlePreviousLoop, g_vn.battlePreviousLoopPos);
    if (gameImage && g_vn.stageOverride) gameImage[0x3B63D0] = '\0';
    g_vn.clearBattleMedia();
}

bool isVnArcadePresetAvailable(const vn_ingame::BattlePreset& preset) {
    struct ActorTable {
        DWORD indirect;
        const BYTE* records;
        DWORD stride, count;
    };
    const auto* table = *reinterpret_cast<const ActorTable* const*>(gameImage + 0x1C5144);
    if (!table || !table->records || !reinterpret_cast<void* const*>(gameImage + 0x3B6230)[preset.stage])
        return false;
    const auto available = [&](unsigned actor) {
        if (actor >= table->count) return false;
        const BYTE* record = table->indirect ? reinterpret_cast<const BYTE* const*>(table->records)[actor]
            : table->stride > 4 ? table->records + actor * table->stride : nullptr;
        return record && record[4] != 0;
    };
    return available(preset.player) && available(preset.opponent);
}

void startVnArcadeBattle(unsigned side, const vn_ingame::BattlePreset& preset) {
    g_vn.gakihaBattle = preset.opponent == 16;
    // Run the same mode, audio and controller setup as the story-on arcade entry.
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B94) = 0;
    *reinterpret_cast<DWORD*>(gameImage + 0x1BF844) = 0;
    reinterpret_cast<void (__cdecl*)()>(gameImage + kVnArcadeSoundSetup)();
    reinterpret_cast<void (__cdecl*)()>(gameImage + kVnArcadeReset)();

    const auto s = i18n::current();
    wchar_t stageBuf[24]{}, musicBuf[24]{};
    swprintf_s(stageBuf, L"bg\\bg%02u.dat", preset.stage);
    swprintf_s(musicBuf, L"bgm\\bgmme%02u.ogg", preset.music);
    g_vn.battleStageNorm = i18n::normalize(stageBuf);
    g_vn.battleMusicNorm = i18n::normalize(musicBuf);
    g_vn.stageOverride = hasAsset(s, "common/vn/battle/" + g_vn.battleStageNorm);
    g_vn.musicOverride = hasAsset(s, "common/vn/battle/" + g_vn.battleMusicNorm);
    if (g_vn.stageOverride) gameImage[0x3B63D0] = 0;
    if (g_vn.musicOverride) g_vn.battleMusicSlot = static_cast<int>(preset.music);
    *reinterpret_cast<DWORD*>(gameImage + 0x1CA794) = 0x10;
    gameImage[kVnMenuInitFlag + 1] = static_cast<BYTE>(side);
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9C54) = side;
    reinterpret_cast<void (__stdcall*)(unsigned)>(gameImage + kVnArcadeInputSetup)(1u << side);

    constexpr DWORD routeOffset = 0x3D5EE0, routeStride = 0x12A0;
    using ResetRoute = void (__thiscall*)(void*);
    const auto reset = reinterpret_cast<ResetRoute>(gameImage + kVnArcadeRouteReset);
    reset(gameImage + routeOffset);
    reset(gameImage + routeOffset + routeStride);
    const unsigned fighterOption = reinterpret_cast<unsigned (__cdecl*)()>(gameImage + kFighterOption)();
    vn_ingame::setArcadeBattleParameters(reinterpret_cast<std::uint32_t*>(gameImage + 0x3B4370),
        reinterpret_cast<std::uint32_t*>(gameImage + routeOffset + side * routeStride),
        side, preset, fighterOption);
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7110 + side * routeStride) = preset.player;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = side == 0;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = side == 1;

    // State 8 is the native match loader. It consumes the arcade route and creates the CPU fighter.
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8;
    gameImage[kVnMenuInitFlag] = 1;
}

void __cdecl dispatchQueuedVnBattle() {
    // Commit during the game update, before the dispatcher reads the screen.
    // The loader and VS demo render normally on this tick and subsequent ticks.
    if (g_vn.battleQueued && !isTeamActive()) {
        g_vn.battleQueued = false;
        const unsigned side = arcadePlayerSide();
        std::optional<vn_ingame::BattlePreset> preset;
        {
            std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
            if (g_vn.overlay) preset = g_vn.overlay->session().resolvedBattlePreset();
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
            reinterpret_cast<void (__stdcall*)(DWORD)>(gameImage + kVnVsCpuStart)(side);
            *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 20;
            gameImage[kVnMenuInitFlag] = 1;
            logLine("VN handed off to native VS CPU character select\r\n");
        }
    }
    reinterpret_cast<void (__cdecl*)()>(gameImage + kVnBeforeDispatchTarget)();
    // Loader completion can redirect to Title without ever ticking the main menu.
    cleanupMenuOwnership(*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen));
}

bool usingVnBattleRules() {
    return !isTeamActive() && g_vn.battle.active() && *reinterpret_cast<const DWORD*>(gameImage + 0x1CA794) == 0x10;
}

void __fastcall selectVnCpuStyle(unsigned port) {
    if (handleSurvivalCpuStyle(port)) return;
    // The regular arcade picker only tries styles 0 through 2. G-Akiha ships with boss style 9.
    auto* fighter = arcadeFighter(port);
    const int rushStyle = inBossRush() ? boss_rush::cpuStyle(fighter[2]) : -1;
    if (rushStyle >= 0)
        fighter[5] = static_cast<DWORD>(rushStyle);
    else if (usingVnBattleRules() && fighter[2] == 16)
        fighter[5] = 9;
    else
        reinterpret_cast<void (__fastcall*)(unsigned)>(gameImage + kArcadeCpuStyle)(port);
}

// Both legacy games feed the selected difficulty straight to their arcade AI.
// The novel also borrows a one-stage AACC route for every individual fight.
bool __cdecl useAaccStageHandicap() {
    return *reinterpret_cast<const DWORD*>(gameImage + kCpuModeField) == 0x10
        && !g_vn.battle.active() && !isSurvivalActive() && !isTagActive() && !isTeamActive() && g_storyEdition == 0;
}

__declspec(naked) void compareCpuArcadeMode() {
    // Replace only CMP. The native paths consume ZF, and the chance path needs its incoming ECX.
    __asm {
        push eax
        push ecx
        push edx
        call useAaccStageHandicap
        cmp al, 1
        pop edx
        pop ecx
        pop eax
        ret
    }
}

void __cdecl loadVnArcadeRules() {
    reinterpret_cast<void (__cdecl*)()>(gameImage + kVnArcadeRules)();
    if (g_vn.roundTarget && usingVnBattleRules())
        *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = g_vn.roundTarget;
    applyBossRoundRules();
    applySurvivalBattleRules();
    applyTagBattleRules();
}

void __fastcall updateVnCircuit(BYTE* fighter) {
    const auto update = reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kVnCircuitUpdate);
    if (isTeamBattleActive()) return update(fighter);
    if (handleTagCircuitUpdate(fighter)) return;
    const unsigned port = fighter[0x2F0];
    if (g_vn.permanentMaxPorts && usingVnBattleRules() && port < 2 &&
        (g_vn.permanentMaxPorts & (1u << port)) &&
        fighter == gameImage + kVnFirstFighterBody + port * kVnFighterStride) {
        // Re-ACT's BI enters MAX directly (0x42FA67) and restores the active
        // duration each tick (0x42D48B), including if the fighter enters HEAT.
        constexpr BYTE heat = 1, max = 2;
        constexpr SHORT maxDuration = 550, startingHold = 30;
        auto& state = fighter[0xE4];
        auto& remaining = *reinterpret_cast<LONG*>(fighter + 0xE0);
        auto& duration = *reinterpret_cast<SHORT*>(fighter + 0xEA);
        if (state == 0) {
            state = max;
            duration = maxDuration;
            auto& hold = *reinterpret_cast<SHORT*>(fighter + 0xEC);
            if (hold < startingHold) hold = startingHold;
        }
        if (state == heat || state == max) remaining = duration;
    }
    update(fighter);
}

int __fastcall captureVnArcadeResult(unsigned winner) {
    const int result = reinterpret_cast<int (__fastcall*)(unsigned)>(gameImage + kVnArcadeResult)(winner);
    if (inBossRush()) captureBossResult(winner, result);
    // The arcade engine substitutes a CPU win when a final draw has no winner.
    const auto mode = *reinterpret_cast<const DWORD*>(gameImage + 0x1CA794);
    if (g_vn.battle.active() && mode == 0x10 && winner == 0xFF && result == -1)
        g_vn.arcadeDraw = true;
    if (isSurvivalBattleActive() && mode == 0x10 && winner == 0xFF && result == -1)
        recordSurvivalDraw();
    return result;
}

void __fastcall commitVnFight(void* fight) {
    reinterpret_cast<void (__thiscall*)(void*)>(gameImage + kVnCommitFight)(fight);
    if (isTeamActive()) return;
    if (handleSurvivalCommitFight()) return;
    if (inBossRush()) commitBossResult(*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen));
    if (!g_vn.battle.active() || *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 5)
        return;
    // Commit the winner before redirecting to the stock return-to-menu path.
    // That path runs before the win/continue screen has been initialized.
    g_vn.battle.recordResult(g_vn.arcadeDraw ? 0xFF : gameImage[kVnBattleWinner]);
    reinterpret_cast<void (__cdecl*)()>(gameImage + kVnReturnToMenu)();
}

void updateVnPreview(IDirect3DDevice9* device) {
    using vn_ingame::Action;
    if (!g_vn.menuPaused && !g_vn.battle.active()) return;
    std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
    if (deviceLost) return;
    const ULONGLONG now = GetTickCount64();
    auto& screen = *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen);
    if (g_vn.battle.active()) {
        const auto result = g_vn.battle.observe(screen, gameImage[kVnBattleWinner]);
        if (!result) return;
        clearVnBattleMedia();
        screen = 25; // Native main menu mode. The same VN session still owns the screen.
        gameImage[kVnMenuInitFlag] = 1;
        g_vn.menuPaused = true;
        g_vn.waitForPadRelease = true;
        g_vn.resetInput();
        g_vn.overlay->setAudioVolumes(*reinterpret_cast<const LONG*>(gameImage + kHostBgmVolume),
                                      *reinterpret_cast<const LONG*>(gameImage + kHostSeVolume));
        muteVnMenuMusic();
        g_vn.overlay->resumeBattle(*result, now);
        logLine("VN resumed after native battle\r\n");
        g_vn.overlay->draw(device);
        return;
    }
    if (g_vn.battleQueued) {
        g_vn.overlay->draw(device, false);
        return;
    }
    static const bool simulateBattles = [] {
        wchar_t value[2]{};
        return GetEnvironmentVariableW(L"MBAACC_VN_TEST", value, 2) == 1 && value[0] == L'1';
    }();
    const bool openingStory = g_vn.openRequested;
    if (openingStory) {
        g_vn.openRequested = false;
        if (!g_vn.overlay) g_vn.overlay = new vn_ingame::Overlay;
        g_vn.overlay->setAudioVolumes(*reinterpret_cast<const LONG*>(gameImage + kHostBgmVolume),
                                      *reinterpret_cast<const LONG*>(gameImage + kHostSeVolume));
        const auto s = i18n::current();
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
    D3DDEVICE_CREATION_PARAMETERS params{};
    const bool focused = SUCCEEDED(device->GetCreationParameters(&params)) &&
                         params.hFocusWindow == GetForegroundWindow();
    constexpr int bindings[] = {VK_F8, VK_F9, VK_F6, VK_F7, VK_F5, VK_F4, VK_F3,
                                '1', '2', '3', '4', VK_F1, VK_F10};
    constexpr unsigned exitBinding = _countof(bindings) - 1;
    static_assert(exitBinding == static_cast<unsigned>(Action::Hint));
    constexpr int navigation[] = {VK_RETURN, VK_ESCAPE, VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT};

    // Sample the first focused frame as a baseline so alt-tabbing back with a held key never fires edges.
    const bool acceptInput = focused && g_vn.wasFocused && !openingStory && !g_vn.waitForPadRelease;
    g_vn.wasFocused = focused;

    constexpr unsigned kConfirmBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Confirm);
    constexpr unsigned kBackBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Back);
    constexpr unsigned kUpBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Up);
    constexpr unsigned kDownBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Down);
    constexpr unsigned kLeftBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Left);
    constexpr unsigned kRightBit = vn_ingame::menuInputBit(vn_ingame::PadInput::Right);
    constexpr unsigned kVertBits = kUpBit | kDownBit;
    constexpr unsigned kHorizBits = kLeftBit | kRightBit;
    constexpr unsigned kAllBits = kConfirmBit | kBackBit | kVertBits | kHorizBits;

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
        for (unsigned i = 0; i < _countof(bindings); ++i)
            if (GetAsyncKeyState(bindings[i]) < 0) keys |= 1u << i;
        for (unsigned i = 0; i < _countof(navigation); ++i)
            if ((allowedKeys & (1u << i)) && GetAsyncKeyState(navigation[i]) < 0) navHeld |= 1u << i;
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
        for (unsigned i = 0; i < exitBinding; ++i)
            if (pressed & (1u << i)) { action = static_cast<Action>(i + 1); break; }
    }
    if (focused && (pressed || pad == vn_ingame::PadInput::None)) g_vn.overlay->update(now, action);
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
