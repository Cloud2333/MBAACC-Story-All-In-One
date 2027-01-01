#pragma once
// In-game Visual Novel overlay session, input coalescing, and VN arcade battle handoff/rules.
#include "../session.h"
#include "../arcade/audio_clock.h"

inline namespace mbaacc {
// --- VN Session State & Menu BGM ---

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
    if (g_vn.mutedMenuMusic) {
        return;
    }
    auto* buffer = hostBgmBuffer();
    LONG current = DSBVOLUME_MAX;
    if (buffer && SUCCEEDED(buffer->GetVolume(&current)) &&
        SUCCEEDED(buffer->SetVolume(DSBVOLUME_MIN))) {
        buffer->AddRef();
        g_vn.mutedMenuMusic = buffer;
        g_vn.menuMusicVolume = current;
    }
}

void restoreVnMenuMusic(bool restoreVolume = true) {
    if (!g_vn.mutedMenuMusic) {
        return;
    }
    if (restoreVolume) {
        g_vn.mutedMenuMusic->SetVolume(g_vn.menuMusicVolume);
    }
    g_vn.mutedMenuMusic->Release();
    g_vn.mutedMenuMusic = nullptr;
}

void setVnBattleLoop() {
    if (!gameImage || g_vn.battleMusicSlot < 0 || g_vn.battleMusicSlot >= 128 ||
        g_vn.battleLoopOverridden) {
        return;
    }
    const BYTE* entry = gameImage + 0x3CF220 + static_cast<size_t>(g_vn.battleMusicSlot) * 0x30;
    memcpy(&g_vn.battlePreviousLoop, entry + 0x04, sizeof(g_vn.battlePreviousLoop));
    memcpy(&g_vn.battlePreviousLoopPos, entry + 0x08, sizeof(g_vn.battlePreviousLoopPos));
    setBgmLoopEntry(g_vn.battleMusicSlot, 1, 0.0);
    g_vn.battleLoopOverridden = true;
}

void clearVnBattleMedia() {
    if (g_vn.battleLoopOverridden) {
        setBgmLoopEntry(g_vn.battleMusicSlot, g_vn.battlePreviousLoop, g_vn.battlePreviousLoopPos);
    }
    if (gameImage && g_vn.stageOverride) {
        gameImage[0x3B63D0] = '\0';
    }
    g_vn.arcadeDraw = false;
    g_vn.roundTarget = 0;
    g_vn.permanentMaxPorts = 0;
    g_vn.clearBattleMedia();
}

// --- Arcade Battle Handoff ---

bool isVnArcadePresetAvailable(const vn_ingame::BattlePreset& preset) {
    struct ActorTable {
        DWORD indirect;
        const BYTE* records;
        DWORD stride, count;
    };

    if (!gameImage || preset.stage >= 100) {
        return false;
    }
    const auto* table = *reinterpret_cast<const ActorTable* const*>(gameImage + 0x1C5144);
    if (!table || !table->records ||
        !reinterpret_cast<void* const*>(gameImage + 0x3B6230)[preset.stage]) {
        return false;
    }
    const auto available = [&](unsigned actor) {
        if (actor >= table->count) {
            return false;
        }
        const BYTE* record = table->indirect
                                 ? reinterpret_cast<const BYTE* const*>(table->records)[actor]
                             : table->stride > 4 ? table->records + actor * table->stride
                                                 : nullptr;
        return record && record[4] != 0;
    };
    return available(preset.player) && available(preset.opponent);
}

void startVnArcadeBattle(unsigned side, const vn_ingame::BattlePreset& preset) {
    g_vn.gakihaBattle = preset.opponent == 16;
    // Run the same mode, audio and controller setup as the story-on arcade entry.
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kRecording) = 0;
    *reinterpret_cast<DWORD*>(gameImage + 0x1BF844) = 0;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnArcadeSoundSetup)();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnArcadeReset)();

    const auto s = i18n::current();
    wchar_t stageBuf[24]{}, musicBuf[24]{};
    swprintf_s(stageBuf, L"bg\\bg%02u.dat", preset.stage);
    swprintf_s(musicBuf, L"bgm\\bgmme%02u.ogg", preset.music);
    g_vn.battleStageNorm = i18n::normalize(stageBuf);
    g_vn.battleMusicNorm = i18n::normalize(musicBuf);
    g_vn.stageOverride = hasAsset(s, "common/vn/battle/" + g_vn.battleStageNorm);
    g_vn.musicOverride = hasAsset(s, "common/vn/battle/" + g_vn.battleMusicNorm);
    if (g_vn.stageOverride) {
        gameImage[0x3B63D0] = 0;
    }
    g_vn.battleMusicSlot = g_vn.musicOverride ? static_cast<int>(preset.music) : -1;
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x10;
    gameImage[kVnMenuInitFlag + 1] = static_cast<BYTE>(side);
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9C54) = side;
    reinterpret_cast<void(__stdcall*)(unsigned)>(gameImage + kVnArcadeInputSetup)(1u << side);

    constexpr DWORD routeOffset = 0x3D5EE0, routeStride = 0x12A0;
    using ResetRoute = void(__thiscall*)(void*);
    const auto reset = reinterpret_cast<ResetRoute>(gameImage + kVnArcadeRouteReset);
    reset(gameImage + routeOffset);
    reset(gameImage + routeOffset + routeStride);
    const unsigned fighterOption =
        reinterpret_cast<unsigned(__cdecl*)()>(gameImage + kFighterOption)();
    vn_ingame::setArcadeBattleParameters(
        reinterpret_cast<std::uint32_t*>(gameImage + 0x3B4370),
        reinterpret_cast<std::uint32_t*>(gameImage + routeOffset + side * routeStride), side,
        preset, fighterOption);
    *reinterpret_cast<DWORD*>(gameImage + 0x3D7110 + side * routeStride) = preset.player;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = side == 0;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = side == 1;

    // State 8 is the native match loader. It consumes the arcade route and creates the CPU fighter.
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8;
    gameImage[kVnMenuInitFlag] = 1;
}

// --- Battle Rules & Result Hooks ---

bool usingVnBattleRules() {
    return !isTeamActive() && g_vn.battle.active() &&
           mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kMode) == 0x10;
}

void __fastcall selectVnCpuStyle(unsigned port) {
    if (special::scenario::cpuStyle(port)) {
        return;
    }
    if (handleSurvivalCpuStyle(port)) {
        return;
    }
    // The regular arcade picker only tries styles 0 through 2. G-Akiha ships with boss style 9.
    auto* fighter = arcadeFighter(port);
    const int rushStyle = inBossRush() ? boss_rush::cpuStyle(fighter[2]) : -1;
    if (rushStyle >= 0) {
        fighter[5] = static_cast<DWORD>(rushStyle);
    } else if (usingVnBattleRules() && fighter[2] == 16) {
        fighter[5] = 9;
    } else {
        reinterpret_cast<void(__fastcall*)(unsigned)>(gameImage + kArcadeCpuStyle)(port);
    }
}

// Both legacy games feed the selected difficulty straight to their arcade AI.
// The novel also borrows a one-stage AACC route for every individual fight.
bool __cdecl useAaccStageHandicap() {
    return *reinterpret_cast<const DWORD*>(gameImage + kCpuModeField) == 0x10 &&
           !g_vn.battle.active() && !giant_attack::active() && !isSurvivalActive() &&
           !isTagActive() && !isTeamActive() && g_storyEdition == 0;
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
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnArcadeRules)();
    if (g_vn.roundTarget && usingVnBattleRules()) {
        *reinterpret_cast<DWORD*>(gameImage + 0x1BEF6C) = g_vn.roundTarget;
    }
    applyBossRoundRules();
    applySurvivalBattleRules();
    applyTagBattleRules();
}

void __fastcall updateVnCircuit(BYTE* fighter) {
    const auto update = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnCircuitUpdate);
    if (isTeamBattleActive()) {
        return update(fighter);
    }
    if (handleTagCircuitUpdate(fighter)) {
        return;
    }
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
            if (hold < startingHold) {
                hold = startingHold;
            }
        }
        if (state == heat || state == max) {
            remaining = duration;
        }
    }
    update(fighter);
}

int __fastcall captureVnArcadeResult(unsigned winner) {
    const int result =
        reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kVnArcadeResult)(winner);
    if (inBossRush()) {
        captureBossResult(winner, result);
    }
    // The arcade engine substitutes a CPU win when a final draw has no winner.
    if (winner == 0xFF && result == -1 &&
        mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kMode) == 0x10) {
        if (g_vn.battle.active()) {
            g_vn.arcadeDraw = true;
        }
        if (isSurvivalBattleActive()) {
            recordSurvivalDraw();
        }
    }
    return result;
}

void __fastcall commitVnFight(void* fight) {
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnCommitFight)(fight);
    if (isTeamActive()) {
        return;
    }
    if (handleSurvivalCommitFight()) {
        return;
    }
    if (inBossRush()) {
        commitBossResult(*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen));
    }
    if (!g_vn.battle.active() ||
        *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 5) {
        return;
    }
    // Commit the winner before redirecting to the stock return-to-menu path.
    // That path runs before the win/continue screen has been initialized.
    g_vn.battle.recordResult(g_vn.arcadeDraw ? 0xFF : gameImage[kVnBattleWinner]);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
}
} // namespace mbaacc
