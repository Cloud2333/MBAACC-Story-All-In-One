#pragma once
// Arcade/Boss Rush pre-fight dialogue, Shiki vs G-Akiha stage restore & sibling intro, ending dispatch, and giant-boss floor sorting.
#include "../prebattle/round.h"
#include "audio_clock.h"

inline namespace mbaacc {
// --- Shiki vs G-Akiha Boss Rush Intro & Stage Restore ---

bool hasIntroPattern(const BYTE* body, DWORD pat) noexcept {
    const auto* f = intro::frames(body, pat);
    return f && f[3] != 0;
}

bool startSiblingIntro(const IntroPair& pair) noexcept {
    if (!pair.valid() || !hasIntroPattern(pair.shiki, 48) || !hasIntroPattern(pair.shiki, 50) ||
        !hasIntroPattern(pair.akiha, 50)) {
        return false;
    }
    // Replay the local initializers from 47DFD0..47E065 only. Never restart
    // the entire round or reissue the dialogue. PAT 48 owns the reply RNG.
    const auto start = [](BYTE* body, DWORD pat) noexcept {
        intro::applyPattern(body, pat);
        return intro::at<DWORD>(body, 0x0C) == pat;
    };
    if (start(pair.shiki, 50) && start(pair.akiha, 50)) {
        return true;
    }
    start(pair.shiki, 0);
    start(pair.akiha, 0);
    logLine("Boss Rush: PAT 50 unavailable, restored ordinary round start\r\n");
    return false;
}

bool restoreBossRushGAkihaStage() {
    if (!shikiBossRushGAkihaPreFightDialogue()) {
        return true;
    }
    const unsigned side = g_bossRush.side & 1u;
    const auto* route = arcadeRoute(side);
    if (arcadeFighter(side)[2] != boss_rush::shikiId || route[0] >= route[1] ||
        route[0] >= boss_rush::retailRouteCount) {
        return true;
    }
    const DWORD* encounter = route + 3 + route[0] * 9;
    const DWORD stage = encounter[4];
    auto& loadedStage = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
    if (encounter[0] != boss_rush::gAkihaId || loadedStage == stage) {
        return true;
    }
    auto& queuedId = *reinterpret_cast<DWORD*>(gameImage + 0x1B4E18);
    auto& stageActivated = *reinterpret_cast<DWORD*>(gameImage + 0x3CC644);
    auto* queuedName = reinterpret_cast<char*>(gameImage + 0x3B63D0);
    const DWORD savedQueuedId = queuedId;
    const DWORD savedActivated = stageActivated;
    char savedQueuedName[0x100]{};
    strncpy_s(savedQueuedName, queuedName, _TRUNCATE);
    // Restore stage 58 once the pre-fight fade is black, before the actor reset.
    if (!queueNativeStage(stage)) {
        logLine("Boss Rush: failed to queue G-Akiha fight stage\r\n");
        return false;
    }
    const bool alreadyActive =
        stageActivated != 0 && *reinterpret_cast<const DWORD*>(gameImage + kActiveStageData) != 0 &&
        *reinterpret_cast<const DWORD*>(gameImage + 0x3B63C8) != 0 && queuedId == stage;
    if (!alreadyActive) {
        if (!*reinterpret_cast<const DWORD*>(gameImage + kQueuedStageData)) {
            // Native 0x5078AC returns 1 even when 0x4769C0 returns null and leaves the
            // filename/stage cache poisoned. Restore cache without freeing the active stage.
            queuedId = savedQueuedId;
            stageActivated = savedActivated;
            strncpy_s(queuedName, sizeof(savedQueuedName), savedQueuedName, _TRUNCATE);
            logLine("Boss Rush: G-Akiha fight stage read returned null, keeping active stage\r\n");
            return false;
        }
        reinterpret_cast<void(__cdecl*)()>(gameImage + kActivateQueuedStage)();
    }
    if (!*reinterpret_cast<const DWORD*>(gameImage + kActiveStageData) ||
        !*reinterpret_cast<const DWORD*>(gameImage + 0x3B63C8) || queuedId != stage) {
        queuedId = ~0u;
        stageActivated = 0;
        queuedName[0] = '\0';
        logLine("Boss Rush: G-Akiha fight stage activation failed\r\n");
        return false;
    }
    loadedStage = stage;
    gameImage[kStageMusic] = static_cast<BYTE>(encounter[5] ? encounter[5] : stage);
    logLine("Boss Rush: restored G-Akiha fight stage after dialogue\r\n");
    return true;
}

// --- Arcade Battle Dialogue & Round Curtain Hooks ---

int __fastcall loadArcadeBattleDialogue(const char* path) {
    int out;
    if (special::scenario::load(path, out)) {
        return out;
    }
    if (giant_attack::active() || special::active()) {
        return 0;
    }
    // The native caller treats zero as an encounter without a dialogue and proceeds into the match.
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive()) {
        if (g_vn.battle.active()) {
            logLine("VN battle: using native encounter without dialogue\r\n");
        }
        return 0;
    }
    g_bossIntro.reset();
    if (g_bossOwnsIntrusion && inBossRush()) {
        return 0;
    }
    const auto pair = introPair();
    bool script08 = false;
    if (pair.valid() && path) {
        const char* leaf = path;
        for (const char* p = path; *p; ++p) {
            if (*p == '\\' || *p == '/') {
                leaf = p + 1;
            }
        }
        script08 = !_stricmp(leaf, "shiki08.txt");
    }
    const int loaded =
        reinterpret_cast<int(__fastcall*)(const char*)>(gameImage + kArcadeBattleDialogue)(path);
    if (script08) {
        g_bossIntro.onDialogueLoaded(introContext(pair), loaded != 0);
    }
    if (!loaded && shikiBossRushGAkihaPreFightDialogue()) {
        restoreBossRushGAkihaStage();
    }
    return loaded;
}

int __fastcall stepArcadeBattleDialogue(void* input) {
    int out;
    if (special::scenario::step(input, out)) {
        return out;
    }
    const int result =
        reinterpret_cast<int(__fastcall*)(void*)>(gameImage + kArcadeBattleDialogueStep)(input);
    // shiki_boss_rash08 fades XH 9700 smoothly to black via EF 0 3 30 + MC 0/1 before ED.
    // Skip state 0x65's closing curtain (which otherwise runs after dialogueReset frees XH
    // and unhides un-reset fighters on bg44) and enter state 0x64 while already black.
    // On this transition frame, dialogueReset re-enables battle draw ([0x5CA984]=1) before
    // state 0x64's curtain runs on Frame N+1; cover Frame N with the same opaque black
    // layer-0x3FA quad so bg44 and un-reset fighters never flash for 1 frame.
    if ((result == 0xFF || result == 0x100) && shikiBossRushGAkihaPreFightDialogue()) {
        g_bossIntro.onDialogueResult(introContext(introPair()), result);
        static constexpr int kBlackCover[11] = {
            0, 0, 640, 480, 0, 0, 0, 0, static_cast<int>(0xFF000000u), 0, 0x3FA
        };
        i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
        drawQuad(nullptr, kBlackCover);
        return 0x100;
    }
    return result;
}

void __cdecl resumeArcadeFight() {
    if (special::scenario::blockResume()) {
        return;
    }
    const bool restored = restoreBossRushGAkihaStage();
    if (g_bossIntro.phase == boss_rush::IntroPhase::AwaitingResume) {
        const auto pair = introPair();
        const bool ready = restored && battleWord(kLoadedStage) == boss_rush::gAkihaStage &&
                           battleWord(0x1B4E18) == boss_rush::gAkihaStage &&
                           battleWord(kActiveStageData) && battleWord(0x3B63C8);
        g_bossIntro.onResume(introContext(pair), battleWord(0x3B40A4), ready, [&]() noexcept {
            return startSiblingIntro(pair);
        });
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kArcadeResumeFight)();
}

void __cdecl finishRoundCurtain() {
    if (g_prebattle.active) {
        finishPrebattleIntro(false);
    }
    if (g_bossIntro.phase == boss_rush::IntroPhase::IntroReady) {
        const auto pair = introPair();
        auto& state = battleWord(0x3B40A4);
        const bool unfinished = pair.valid() && (!pair.shiki[0x1B0] || !pair.akiha[0x1B0]);
        if (g_bossIntro.consumeIntro(introContext(pair), state, unfinished)) {
            state = 1;
            return;
        }
    }
    // Normal completion and manual skip both revisit this exact call.
    reinterpret_cast<void(__cdecl*)()>(gameImage + 0x0CB1C0)();
}

// --- Arcade Ending & Giant Boss Stage/KO Hooks ---

bool bossRushCleared() {
    return g_bossRush.shikiEndingPending && ownsRushRun() &&
           arcadeRoute(g_bossRush.side)[0] == boss_rush::retailRouteCount;
}

int __cdecl loadArcadeEnding() {
    const auto load = reinterpret_cast<int(__cdecl*)()>(gameImage + kArcadeEndingLoad);
    if (!inBossRush()) {
        return load();
    }
    if (g_bossRush.phase == RushPhase::TerminalGameOver) {
        return 0;
    }
    if (!bossRushCleared()) {
        // An abort or an unconfirmed result never grants an ending or credit.
        reinterpret_cast<void(__cdecl*)()>(gameImage + kArcadeDialogueReset)();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
        return 0;
    }
    const int loaded = load();
    if (!loaded && g_bossRush.onShikiEndingLoadFailed()) {
        queueBossGameOver();
    }
    return loaded;
}

int __stdcall finishArcadeDialogue(int result) {
    int out;
    if (special::scenario::finish(result, out)) {
        return out;
    }
    if (battleWord(kVnCurrentScreen) == 9 && battleWord(kArcadeDialoguePhase) == 1 &&
        bossRushCleared() && g_bossRush.onShikiEndingFinished(result)) {
        // 490820 phase 1 submits normal Arcade unlocks. This route has only
        // the private save. Return 1 so 490655 still calls the native cleanup.
        queueBossGameOver();
        return 1;
    }
    return reinterpret_cast<int(__stdcall*)(int)>(gameImage + kArcadeDialogueResult)(result);
}

void __fastcall submitStageSprite(DWORD* sprite) {
    if (netplay::rollback::StepScope::silent()) {
        return;
    }
    // Keep the native camera, tile alpha and effects. G-Akiha's giant body
    // sorts at 0x10D (269), AFPR=25 background skill effects at 0x10F (271),
    // normal-stage skill cut-ins at 0x132 (306), and fighters at 0x171..0x180.
    // Bucket 0x10E (270) places the floor strictly after the giant body and
    // strictly before all skill effects, cut-ins, shadows, dust, and fighters.
    const DWORD spriteId = sprite[6];
    if (g_vn.gakihaBattle && spriteId == 0x700E0001u && sprite[14] == 1u) {
        sprite[1] = 270;
    } else if (spriteId == 0x703A0000u && sprite[14] == 0u) {
        // Keep stage 58's floor ahead of G-Akiha in Boss Rush and authorized local boss modes
        // (VS, Training, TAG, TEAM), including during Boss Rush dialogue transitions.
        bool bossRushFloor = false;
        if (inBossRush()) {
            bossRushFloor = arcadeFighter(0)[2] == boss_rush::gAkihaId ||
                            arcadeFighter(1)[2] == boss_rush::gAkihaId;
        } else if (isAuthorizedBossPlayMode()) {
            for (unsigned slot = 0; slot < 4; ++slot) {
                const BYTE* body = tagFighterBody(slot);
                if (body[-4] && body[1] == boss_rush::gAkihaId) {
                    bossRushFloor = true;
                    break;
                }
            }
        }
        if (bossRushFloor) {
            sprite[1] = 270;
        }
    }
    const DWORD tick =
        intro::cross.generation && sprite[15] ? intro::crossStageTick() : UINT32_MAX;
    intro::submitCrossStage(sprite, tick,
                            reinterpret_cast<void(__thiscall*)(DWORD*)>(gameImage + kSubmitSprite));
}

bool __cdecl useMbacGiantKo() {
    return (g_storyEdition == 1 && isArcadeMode()) || isAuthorizedBossPlayMode();
}
} // namespace mbaacc
