#pragma once
// Native Screen 0x0B (RANKING BOARD) hooks for Arcade, Survival, and Giant Attack 666 boards.
#include "results.h"

inline namespace mbaacc {
// --- Native Screen 0x0B (RANKING BOARD) Hooks ---

void drawSurvivalRankWinBadge(int x, int y, const SurvivalDigits& digits, BYTE alpha, int zOrder,
                              bool large) noexcept {
    if (!gameImage || alpha == 0) {
        return;
    }
    void* fontTex = *reinterpret_cast<void**>(gameImage + 0x3CD864); // rank_font00.dds
    if (!fontTex) {
        return;
    }
    const int argb = static_cast<int>((static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu);

    // Native "Win" glyph in rank_font00.dds: src=(40, 396, 38, 20), digits 0..9: src=(80+d*16, 396, 16, 20)
    const int winW = large ? 38 : 30;
    const int winH = large ? 20 : 16;
    const int digW = large ? 16 : 13;
    const int digStep = large ? 14 : 11;
    const int gap = large ? 4 : 2;

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);
    const mbaa::Quad winBox = {x, y, winW, winH, 40, 396, 38, 20, argb, 0, zOrder};
    drawQuad(fontTex, winBox);

    if (digits.length <= 0) {
        return;
    }
    mbaa::Quad dBox = {x + winW + gap, y, digW, winH, 0, 396, 16, 20, argb, 0, zOrder};
    for (int i = 0; i < digits.length; ++i) {
        const int d = digits.text[i] - '0';
        if (d < 0 || d > 9) {
            continue;
        }
        dBox[4] = 80 + d * 16;
        drawQuad(fontTex, dBox);
        dBox[0] += digStep;
    }
}

void __cdecl survivalRankSceneHook() {
    if (!gameImage) {
        return;
    }
    // Post-loss transition from GameOver -> Screen 0x0B: keep the result mode selected
    // and set return target = Main Menu (0x19).
    if (g_survival.postLossRankingPending) {
        g_survival.postLossRankingPending = false;
        g_survival.nameEntryPending = false;
        g_survival.session.reset();
        syncSurvivalAsmMirrors();
        // The selected board and the originating submenu are independent.
        g_survival.returnToSurvival = g_survival.rankMode == SurvivalRankMode::Survival;
        // Clear GameOver's attract-mode mute flags ([0x5BF844], [0x5B44B8]) & restore BGM/SFX volume!
        reinterpret_cast<void(__cdecl*)()>(gameImage + 0x083F30)();
        *reinterpret_cast<DWORD*>(gameImage + 0x1B44B8) = 0u;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3CD84C) = 1u;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3CD868) = 0x19u;
    }

    // Only the interactive board accepts Left/Right, never attract mode.
    if (gameImage[0x1C9C96] == 0 &&
        *reinterpret_cast<const uint32_t*>(gameImage + 0x3CD84C) == 1u &&
        *reinterpret_cast<const float*>(gameImage + 0x3CD848) > 0.25f) {
        BYTE dirEdge = 0;
        uint32_t btnP = 0, btnH = 0;
        reinterpret_cast<void(__stdcall*)(BYTE*, uint32_t*, uint32_t*, int)>(
            gameImage + 0x076130)(&dirEdge, &btnP, &btnH, 0);
        if (dirEdge == 4u || dirEdge == 6u) {
            g_survival.rankMode = nextRankMode(g_survival.rankMode, dirEdge);
            reinterpret_cast<void(__cdecl*)()>(gameImage + 0x10AB90)(); // Ranking_Cleanup
            gameImage[0x1C9C96] = 1u; // reload immediately this frame!
        }
    }

    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRankSceneTarget)();

    // Suppress arcade cabinet "PRESS START BUTTON" overlay while inside interactive Ranking Board
    // (0x08F74A resets [0x7B450C]=0 on init/reload; case 3 draws nothing), and reset the tab back
    // to Arcade when Screen 0x0B exits.
    const DWORD screen = *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen);
    if (screen != 0x0Bu) {
        g_survival.rankMode = SurvivalRankMode::Arcade;
    } else if (*reinterpret_cast<const uint32_t*>(gameImage + 0x3CD84C) == 1u) {
        *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 3u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 3u;
    }
}

void populateNativeRanking(NativeRankingEntry* dst) noexcept {
    const bool giant = g_survival.rankMode == SurvivalRankMode::GiantAttack;
    try {
        if (giant) {
            g_survival.rankBoard =
                modDirectory[0] ? giant_attack::loadBoard(modDirectory) : giant_attack::Board{};
        } else {
            g_survival.rankBoard =
                modDirectory[0] ? survival::loadTop10Board(survival::recordsPath(modDirectory))
                                : survival::defaultPs2Records();
            if (g_survival.rankBoard.empty()) {
                g_survival.rankBoard = survival::defaultPs2Records();
            }
        }
    } catch (...) {
        g_survival.rankBoard.clear();
        logLine("Cannot read local ranking.\r\n");
    }
    // 10A708 loads the leader and 10A8D0..10A9BC requests portraits
    // for ALL ten IDs, even zero scores. Never leave Arcade data behind.
    for (size_t i = 0; i < survival::kMaxRecords; ++i) {
        auto& slot = dst[i];
        slot = {};
        if (i >= g_survival.rankBoard.size()) {
            slot.charId = survival::kPs2DefaultSeeds[i].cid;
            std::memcpy(slot.name, "   ", 3);
            g_survival.rankDigits[i] = {};
            continue;
        }
        const auto& r = g_survival.rankBoard[i];
        g_survival.rankDigits[i].set(r.wins);
        slot.score = r.score64;
        std::memcpy(slot.name, r.name, 4);
        slot.charId = r.characterId;
        slot.moonId = r.moon;
        slot.colorId = r.color;
    }
}

void __cdecl survivalRankLoadHook() {
    if (!gameImage) {
        return;
    }
    if (g_survival.rankMode != SurvivalRankMode::Arcade) {
        populateNativeRanking(reinterpret_cast<NativeRankingEntry*>(gameImage + 0x3CD8D8));
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRankLoadTarget)();
}

void __cdecl survivalRankRenderHook() {
    if (!gameImage) {
        return;
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRankRenderTarget)();
    // Draw authentic stock rank_mode00.dds (loaded into unused slot 0x7CD860, auto-freed by 0x10AB90!):
    // row 0 (v=0..16) = "ARCADE MODE", row 1 (v=16..32) = "SURVIVAL MODE".
    void* modeTex = *reinterpret_cast<void**>(gameImage + 0x3CD860);
    const float elapsed = *reinterpret_cast<const float*>(gameImage + 0x3CD848);
    if (!modeTex || elapsed <= 0.0f) {
        return;
    }

    const float t = (std::min)(elapsed / 0.35f, 1.0f);
    const BYTE alpha = static_cast<BYTE>(t * 255.0f);
    const DWORD argb = (static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu;
    const int slideX = static_cast<int>((1.0f - t) * -28.0f);

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);
    if (g_survival.rankMode == SurvivalRankMode::GiantAttack) {
        return giant_attack::drawRankTitle(48 + slideX, argb);
    }
    const int srcV = (g_survival.rankMode == SurvivalRankMode::Survival) ? 16 : 0;
    const mbaa::Quad modeBox = {48 + slideX, 66, 160, 16, 0, srcV, 160, 16,
                                static_cast<int>(argb), 0, 0x20D};
    drawQuad(modeTex, modeBox);
}

void __stdcall afterSurvivalRankTop1Score(int baseX) noexcept {
    if (!gameImage || g_survival.rankMode == SurvivalRankMode::Arcade ||
        g_survival.rankBoard.empty()) {
        return;
    }
    const float elapsed = *reinterpret_cast<const float*>(gameImage + 0x3CD848);
    if (elapsed <= 0.0f) {
        return;
    }
    const BYTE alpha = static_cast<BYTE>((std::min)(elapsed / 0.4f, 1.0f) * 255.0f);
    drawSurvivalRankWinBadge(baseX + 428, 180, g_survival.rankDigits[0], alpha, 0x222, true);
}

void __stdcall afterSurvivalRankSubScore(const BYTE* entryNamePtr, int baseX, int baseY,
                                         uint32_t alpha, int zOrder) noexcept {
    if (g_survival.rankMode == SurvivalRankMode::Arcade || !gameImage || !entryNamePtr) {
        return;
    }
    const BYTE* baseName0 = gameImage + 0x3CD8E0;
    if (entryNamePtr < baseName0) {
        return;
    }
    const uintptr_t diff = static_cast<uintptr_t>(entryNamePtr - baseName0);
    if ((diff % 0x20u) != 0u) {
        return;
    }
    const size_t rowIdx = diff / 0x20u;
    if (rowIdx < 1u || rowIdx >= std::size(g_survival.rankDigits) ||
        rowIdx >= g_survival.rankBoard.size()) {
        return;
    }
    const BYTE a = alpha > 255u ? 255u : static_cast<BYTE>(alpha);
    drawSurvivalRankWinBadge(baseX + 278, baseY - 22, g_survival.rankDigits[rowIdx], a, zOrder,
                             false);
}
} // namespace mbaacc
