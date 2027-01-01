#pragma once
// Extended stage cursor carousel state, localized stage title flags, and variant stage BGM commit.
#include "../session.h"
#include "../survival/state.h"

inline namespace mbaacc {
BYTE onlineStages[100]{};
bool onlineCarousel{};

// Russian uses the English font slot but draws the localized stsel_jp title.
// The original JE skips the draw on ZF. ESI holds the texture with no native null check.
DWORD __fastcall stageTitleFlags(const void* texture, DWORD flags) {
    constexpr DWORD zeroFlag = 1u << 6;
    if (!texture || i18n::activeLang() == AppLang::Eng) {
        return flags | zeroFlag;
    }
    return flags & ~zeroFlag;
}

void __cdecl commitExtendedStage() {
    auto& stage = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
    if (online().ownsBattle()) {
        if (stage != online().battle().setup().stageId) {
            return online().battle().requestExit(netplay::bridge::Exit::Isolation);
        }
        customApplyRules();
    } else {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kCommitStageTarget)();
        checkBossStage();
    }
    if (online().battle().allowOfflineBehavior() && stage == 58 &&
        shikiBossRushGAkihaPreFightDialogue()) {
        // Keep stage 44 from Stage 7 through pre-fight loading and shiki_boss_rash08's
        // opening GB 44 so stage 58 never flashes before dialogue switches it back.
        stage = 44;
        logLine("Boss Rush: keeping stage 44 before Shiki vs G-Akiha dialogue\r\n");
        return;
    }
    if (stage >= 70 && stage <= 84) {
        gameImage[kStageMusic] = static_cast<BYTE>(survival::bgmForStage(stage));
    }
}
} // namespace mbaacc
