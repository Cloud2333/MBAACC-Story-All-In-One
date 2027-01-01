#pragma once
// Native inline-jump, inline-call, byte, and pointer hook installation for all
// host sites preflight-checked by checks.h (plus direct-entry stock matches).
#include "checks.h"

inline namespace mbaacc {
void installNativeSites(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    const auto va = [base](DWORD rva) noexcept {
        return reinterpret_cast<DWORD>(base + rva);
    };
    const auto inlineCall = [&](DWORD site, DWORD span, void (*fn)(), DWORD target = 0) {
        hooks.push_back(
            {site, PatchKind::InlineCall, span, target, reinterpret_cast<const void*>(fn)});
    };
    const auto addJump = [&](DWORD site, DWORD span, void (*fn)(), DWORD* resume = nullptr) {
        if (resume) {
            *resume = va(site + span);
        }
        hooks.push_back(jump(site, span, fn));
    };

    // --- Display, backbuffer, and Alt+Enter hooks ---
    originalFillD3dParams = va(kFillD3dParams);
    addJump(kLiveBackBufferHook, 16, liveBackBufferHook, &liveBackBufferResume);
    addJump(kAltEnterHook, 10, altEnterHook, &altEnterResume);

    // --- Stage cursor filter, title check, and random-stage limit ---
    static constexpr BYTE limit = 0x3C;
    hooks.push_back({kRandomStageLimit + 3, PatchKind::Bytes, 1, 0x64, &limit});
    stageAccept = va(0x0E29AB);
    stageSkip = va(0x0E2948);
    addJump(kStageCursorFilter, sizeof(kStockStageCursorFilter), extendedStageCursor);
    inlineCall(kStageTitleCheck, 7, stageTitleCheck);

    // --- Quad drawing, bloom masks, and continue-noise suppression ---
    gameDrawQuad = va(kDrawQuad);
    originalDialogueBloom = reinterpret_cast<DialogueBloom>(base + kDialogueBloom);
    // Suppress only the randomly sampled continue_noise00 strips.
    static constexpr BYTE skipNoise[] = {0x90, 0x90, 0x90, 0x90, 0x90};
    hooks.push_back(
        {kContinueNoiseDrawSite, PatchKind::Bytes, sizeof(skipNoise), kDrawQuad, skipNoise});

    // --- Story hub root menu, submenu page append, and dispatch ---
    storyVecPushAddr = va(0x01F960);
    storyCtxGlobalAddr = va(mbaa::rva::menu::kManager);
    storyRootResume = va(0x084253);
    storyLaunchResume = va(0x0852F9);
    addJump(kStoryMenuItemHook, sizeof(kStockStoryMenuItem), storyRootItemHook);
    addJump(kStoryPageAppendHook, sizeof(kStockStoryPageAppend), storySubmenuPageHook,
            &storyPageResume);
    addJump(kStoryDispatchHook, kStoryDispatchPatchSize, storyDispatchHook, &storyDispatchResume);

    // --- Giant Boss KO and Survival battle/ranking sites ---
    giantBossKoResume = va(0x0CA930);
    addJump(kGiantBossKoHook, sizeof(kStockGiantBossKo), giantBossKoHook);
    inlineCall(kSurvivalStageHudIndexSite, 6, survivalStageHudIndexHook, 0x3D5EE0);
    inlineCall(kSurvivalDamageScaleModeSite, 5, localDamageScaleMode, mbaa::rva::battle::kMode);
    inlineCall(kSurvivalDamageScaleWinsSite, 6, survivalDamageScaleWinsHook, 0x3D5EE0);
    stock.operand(kSurvivalRankModeOperand, kSurvivalRankModeOrigLiteral);
    hooks.push_back(
        pointer(kSurvivalRankModeOperand, kSurvivalRankModeFmt, kSurvivalRankModeOrigLiteral));

    // --- Isolated AACC-native TAG BATTLE (Mode 0x101) hooks ---
    g_tagPauseStartAllow = va(0x0A2AF8);
    g_tagPauseStartAbove = va(0x0A2B01);
    addJump(kTagPauseStartSite, sizeof(kStockTagPauseStart), tagPauseStartHook,
            &g_tagPauseStartNext);
    inlineCall(kTagPauseCharaSelSite, 5, tagPauseCharaSelModeHook, mbaa::rva::battle::kMode);
    inlineCall(kTagDrawGameSite, 7, tagDrawGameModeHook, mbaa::rva::battle::kMode);
    inlineCall(kTagLastArcSite, sizeof(kStockTagLastArc), tagLastArcCheckHook);

    // --- CPU arcade mode checks ---
    for (DWORD rva : kCpuArcadeModeChecks) {
        inlineCall(rva, 7, compareCpuArcadeMode, kCpuModeField);
    }

    // --- CSS selection, EX route, and pause character-select ---
    cssOrigBgDrawFunc = va(0x147920);
    cssBgSkipResume = va(0x0E0E55);
    exRouteSkipResume = va(0x082F66);
    addJump(kCssGridPostInitHook, sizeof(kStockCssGridPostInit), cssGridPostInitHook);
    addJump(kCssPickRandomHook, sizeof(kStockCssPickRandom), cssPickRandomHook,
            &cssPickRandomResume);
    addJump(kExRouteHook, kExRoutePatchSize, exRouteHook, &exRouteRollResume);
    addJump(kPauseCharaSelectHook, kPauseCharaSelectSize, pauseCharaSelectHook,
            &pauseCharaSelectResume);
    addJump(kCssDrawHook, sizeof(kStockCssDraw), cssDrawHook, &cssDrawResume);

    // --- D3D9 Present and Reset hooks ---
    addJump(kPresentHook, sizeof(kStockPresent), presentHook, &presentResume);
    addJump(kResetHook, sizeof(kStockReset), resetHook, &resetResume);

    // --- Dialogue, ending, story wait, and Korean text-layout hooks ---
    dialogueVoiceStart = va(0x1219D0);
    endingLineSlot = va(0x1154E0);
    endingTimedWaitResume = va(0x117514);
    storyBgmStart = va(kStoryBgmTarget);
    storyWaitAddress = va(kStoryWaitRva);
    storyWaitActive = va(0x1173A0);
    addJump(kDialogueAutoWaitHook, sizeof(kStockDialogueAutoWait), dialogueAutoWaitHook,
            &dialogueAutoWaitResume);
    addJump(kDialogueVoiceCall, sizeof(kStockDialogueVoiceCall), dialogueVoiceHook,
            &dialogueVoiceResume);
    addJump(kDialogueGlyphHook, sizeof(kStockDialogueGlyph), dialogueGlyphHook,
            &dialogueGlyphResume);
    addJump(kEndingLineSlotCall, sizeof(kStockEndingLineSlotCall), endingLineHook,
            &endingLineResume);
    addJump(kStoryWaitHook, kStoryWaitSize, storyWaitHook, &storyWaitResume);
    inlineCall(kKorCommandListStep, sizeof(kStockKorCommandListStep), korCommandListStepHook);
    inlineCall(kKorWinStep, sizeof(kStockKorWinStep), korWinStepHook);
    inlineCall(kKorStoryX, sizeof(kStockKorStoryX), korStoryXHook);
    inlineCall(kKorStoryBreak, sizeof(kStockKorStoryBreak), korStoryBreakHook);
    inlineCall(kKorStoryStep, sizeof(kStockKorStoryStep), korStoryStepHook);
    inlineCall(kKorStoryTriangle, sizeof(kStockKorStoryTriangle), korStoryTriangleHook);

    // --- Opening movie selection hook ---
    opMoviePlayFunc = va(0x119960);
    addJump(kOpMoviePlayHook, kOpMoviePatchSize, opMoviePlayHook, &opMovieResume);

    // --- Direct entry validation and local CSS/preview/command-header hooks ---
    static constexpr struct {
        DWORD rva, size;
    } kDirectMatches[] = {
        {kRushGameOver, 0x38},
        {kIntroSetPattern, 16},
        {kIntroSetFrame, 16},
        {0x07E950, 15},
        {0x172C28, 4 * sizeof(DWORD)}, // wheel display -> raw moon
        {0x0B6B30, 0x59},              // pattern and frame lookup used above
        {0x0E3A7D, 12},
        {0x0E3B77, 14},
        {0x0A6083, 0x73},
    };
    for (const auto& m : kDirectMatches) {
        stock.match(m.rva, m.size);
    }
    static constexpr struct {
        DWORD rva, target;
    } kDirectOperands[] = {
        {0x0A6084, 0x1CB6BC},
        {0x0E5985, 0x1897E8},
        {0x0E5B29, 0x1897E8},
        {0x0E487B, 0x189980},
        {0x081586, 0x1895F0},
    };
    for (const auto& op : kDirectOperands) {
        stock.operand(op.rva, op.target);
    }
    inlineCall(0x0E5982, 7, cssTileLookup, 0x1897E8);
    inlineCall(0x0E5B26, 7, cssCursorTileLookup, 0x1897E8);
    inlineCall(0x0E4878, 7, cssNameLookup, 0x189980);
    inlineCall(0x081583, 7, cssGridLookup, 0x1895F0);
    previewProjectDone = va(0x0E3B77);
    nativePreviewDraw = va(0x0DFC60);
    commandHeaderDone = va(0x0A60F3);
    addJump(0x0E3A7D, 12, loadLocalPreview, &previewProjectStart);
    addJump(0x0A6083, 5, localCommandHeader, &commandHeaderOriginal);
}
} // namespace mbaacc
