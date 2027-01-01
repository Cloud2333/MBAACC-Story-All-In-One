#pragma once
// Host call-site table (hostCalls) and preflight live-image instruction checks
// (checkPatch) covering display, stage, menu/VN, arcade, boss rush, selection,
// survival, tag, dialogue/text, opening/ending, and pack-hook stock signatures.
#include "../menu_graph.h"
#include "../locale_adapter.h"
#include "../battle_context.h"
#include "../../modes/session.h"
#include "../online_adapter.h"
#include "../x86/display.h"
#include "../x86/stage.h"
#include "../x86/masks.h"
#include "../x86/menu.h"
#include "../x86/survival_battle.h"
#include "../x86/survival_results.h"
#include "../x86/survival_ranking.h"
#include "../x86/tag.h"
#include "../x86/battle.h"
#include "../x86/selection.h"
#include "../x86/dialogue.h"
#include "../x86/text.h"
#include "../x86/opening.h"
#include "../x86/device.h"
#include "../x86/ending.h"
#include "team.h"
#include "prebattle.h"

inline namespace mbaacc {
const mbaa::CallSpec hostCalls[] = {
    // --- Display, INI, and window configuration ---
    {kPauseConstructCalls, kPauseConstructor, mbaa::CheckOnly{}},
    {kLoadAppIniCalls, kLoadAppIni, loadAppIniHook},
    {kSaveAppIniCalls, kSaveAppIni, saveAppIniHook},
    {kFillD3dParamsCalls, kFillD3dParams, fillD3dParamsHook},
    {kAppendScreenModeCalls, kAppendScreenMode, appendScreenModeHook},
    {kInitScreenModeCalls, kInitScreenMode, initScreenModeHook},
    {kReadScreenCfgCalls, kReadScreenCfg, readScreenCfgHook},
    {kConfirmScreenCfgCalls, kReadScreenCfg, confirmScreenCfgHook},
    {kOnModeChangedCalls, kOnModeChanged, onModeChangedHook},
    {kApplyWindowStyleCalls, kApplyWindowStyle, applyWindowStyleHook},
    {kStopBgmCalls, kBgmStop, mbaa::CheckOnly{}},

    // --- Stage, menu, VN, and arcade story/dialogue flow ---
    {kStageSpriteCalls, kSubmitSprite, submitStageSprite},
    {kArcadeMenuLaunchCalls, kArcadeMenuLaunch, launchStoryArcade},
    {kVnMenuTickCalls, kVnMenuTickTarget, tickMenuWithVn},
    {kVnBeforeDispatchCalls, kVnBeforeDispatchTarget, dispatchQueuedVnBattle},
    {kVnMenuPollCalls, kVnMenuPoll, mbaa::CheckOnly{}},
    {kVnMenuMapCalls, kVnMenuMap, mbaa::CheckOnly{}},
    {kVnVsCpuStartCalls, kVnVsCpuStart, mbaa::CheckOnly{}},
    {kVnCommitFightCalls, kVnCommitFight, customCommit},
    {kVnArcadeResultCalls, kVnArcadeResult, giant_attack::result},
    {kArcadeBattleDialogueCalls, kArcadeBattleDialogue, loadArcadeBattleDialogue},
    {kArcadeBattleDialogueStepCalls, kArcadeBattleDialogueStep, stepArcadeBattleDialogue},
    {kArcadeResumeFightCalls, kArcadeResumeFight, resumeArcadeFight},
    {kVnReturnToMenuCalls, kVnReturnToMenu, tagReplayReturnToMenuHook},
    {kArcadeEndingLoadCalls, kArcadeEndingLoad, loadArcadeEnding},
    {kArcadeDialogueResultCalls, kArcadeDialogueResult, finishArcadeDialogue},
    {kVnArcadeSoundSetupCalls, kVnArcadeSoundSetup, mbaa::CheckOnly{}},
    {kVnArcadeResetCalls, kVnArcadeReset, mbaa::CheckOnly{}},
    {kVnArcadeInputSetupCalls, kVnArcadeInputSetup, mbaa::CheckOnly{}},
    {kVnArcadeRouteResetCalls, kVnArcadeRouteReset, mbaa::CheckOnly{}},
    {kArcadeRouteStateResetCalls, kArcadeRouteStateReset, mbaa::CheckOnly{}},
    {kCssRouteInitCalls, kCssRouteInitTarget, initCssArcadeState},
    {kArcadeRouteRngCalls, kArcadeRouteRngTarget, routeTableRngHook},
    {kFighterOptionCalls, kFighterOption, mbaa::CheckOnly{}},
    {kVnArcadeRulesCalls, kVnArcadeRules, giant_attack::loadRules},
    {kArcadeCpuStyleCalls, kArcadeCpuStyle, giant_attack::cpuStyle},
    {kVnCircuitUpdateCalls, kVnCircuitUpdate, updateVnCircuit},

    // --- Bloom masks, textured quads, arcade intrusion, and BGM ---
    {kDialogueBloomCalls, kDialogueBloom, drawDialogueMask},
    {kVictoryBloomCalls, kDialogueBloom, drawVictoryMask},
    {kEndingBloomCalls, kDialogueBloom, drawEndingMask},
    {kContinueMonoCalls, kContinueMonoTarget, continueMaskHook},
    {kVsTextureCalls, kDrawQuad, drawTexturedQuad},
    {kNextStageTextureCalls, kDrawQuad, drawTexturedQuad},
    {kArcadeIntrusionCalls, kArcadeIntrusionTarget, tryArcadeIntrusion},
    {kStoryBgmCalls, kStoryBgmTarget, storyBgmHook},
    {kCssBgmCalls, kStoryBgmTarget, cssBgmLoadHook},

    // --- Boss Rush hooks ---
    {kRushCurtainCalls, 0x0CB1C0, finishRoundCurtain},
    {kRushParticipationCalls, 0x029310, rushParticipation},
    {kRushStageVisitCalls, 0x0293F0, rushStageVisit},
    {kRushEventCalls, 0x09F630, rushEventCheck},
    {kRushContinueCalls, 0x093E20, rushContinue},

    // --- Local selection, CSS wheels/palette/preview, and command list ---
    {kLocalWheelInitCalls, 0x0E7ED0, initLocalWheel},
    {kLocalWheelCycleCalls, 0x0E8070, cycleLocalWheel},
    {kLocalWheelConfirmCalls, 0x0E8220, confirmLocalWheel},
    {kLocalWheelDrawCalls, 0x0E7090, drawLocalWheels},
    {kLocalPaletteInputCalls, 0x0E49E0, localPaletteInput},
    {kLocalPaletteDrawCalls, 0x0E4FE0, localPaletteDraw},
    {kLocalPreviewRefreshCalls, 0x0E36C0, refreshLocalPreview},
    {kLocalPreviewDrawCalls, 0x0DFC60, drawLocalPreview},
    {kLocalCommandListCalls, 0x0A6390, loadLocalCommandList},
    {kLocalScrollBarCalls, 0x0A5F60, drawLocalScrollBar},
    {kLocalReplayNameCalls, 0x096A80, localReplayName},
    {kCssArcadeResetCalls, kCssRouteInitTarget, resetLocalSelection},
    {kCommitStageCalls, kCommitStageTarget, commitExtendedStage},

    // --- Survival mode CSS, round, win demo, and ranking ---
    {kSurvivalCssCommitCalls, kSurvivalCssCommitTarget, commitLocalSelection},
    {kSurvivalCssExitCalls, kSurvivalCssExitTarget, giant_attack::cssExit},
    {kSurvivalRoundInitCalls, kSurvivalRoundInitTarget, initLocalRound},
    {kSurvivalCpuStyleMirrorCalls, kArcadeCpuStyle, giant_attack::cpuStyle},
    {kApmBezelLoadCalls, kApmBezelLoadTarget, apmBezelLoadHook},
    {kSurvivalWinBannerCalls, kSurvivalWinBannerTarget, survivalWinBannerHook},
    {kSurvivalWinDemoSetupCalls, kSurvivalWinDemoSetupTarget, setupLocalWinDemo},
    {kSurvivalWinDemoInitCalls, kSurvivalWinDemoInitTarget, survivalWinDemoInitHook},
    {kSurvivalWinDemoRenderCalls, kSurvivalWinDemoRenderTarget, survivalWinDemoRenderHook},
    {kSurvivalWinHeaderSuppressCalls, kDrawQuad, survivalSuppressWinHeaderQuad},
    {kSurvivalWinDemoWaitCalls, kSurvivalWinDemoWaitTarget, survivalWinDemoWaitHook},
    {kSurvivalWinDemoAdvanceCalls, kSurvivalWinDemoAdvanceTarget, survivalWinDemoAdvanceHook},
    {kSurvivalNameCommitCalls, kSurvivalNameCommitTarget, survivalNameCommitHook},
    {kSurvivalRankSceneCalls, kSurvivalRankSceneTarget, survivalRankSceneHook},
    {kSurvivalRankLoadCalls, kSurvivalRankLoadTarget, survivalRankLoadHook},
    {kSurvivalRankRenderCalls, kSurvivalRankRenderTarget, survivalRankRenderHook},
    {kSurvivalRankTop1ScoreCalls, kSurvivalRankTop1ScoreTarget, survivalRankTop1ScoreHook},
    {kSurvivalRankSubScoreCalls, kSurvivalRankSubScoreTarget, survivalRankSubScoreHook},

    // --- Tag replay, CSS, and battle hooks ---
    {kTagReplayRuleSyncCalls, kTagReplayRuleSyncTarget, tagReplayRuleSyncHook},
    {kTagReplaySaveDirCalls, kTagReplaySaveDirTarget, tagReplaySaveDirHook},
    {kTagReplaySaveFileCalls, kTagReplaySaveFileTarget, tagReplaySaveFileHook},
    {kTagReplayBrowserRootCalls, kTagReplayBrowserRootTarget, tagReplayBrowserRootHook},
    {kTagReplayValidateCalls, kTagReplayValidateTarget, tagReplayValidateHook},
    {kTagReplayLoadFileCalls, kTagReplayLoadFileTarget, tagReplayLoadFileHook},
    {kTagReplayInitPlaybackCalls, kTagReplayInitPlaybackTarget, tagReplayInitPlaybackHook},
    {kTagReplayRowPortraitsCalls, kTagReplayRowPortraitsTarget, tagReplayRowPortraitsHook},
    {kTagReplayMatchupCalls, kTagReplayMatchupTarget, tagReplayMatchupHook},
    {kTagReplayReturnToMenuCalls, kVnReturnToMenu, tagReplayReturnToMenuHook},
    {kTagReplayReturnToBrowserCalls, kTagReplayReturnToBrowserTarget, tagReplayReturnToBrowserHook},
    {kTagReplayExhaustionCalls, kTagReplayExhaustionTarget, tagReplayExhaustionHook},
    {kTagLoadPartnerSlotCalls, kTagLoadPartnerSlotTarget, tagLoadPartnerSlotHook},
    {kTagLoadCpfCalls, kTagLoadCpfTarget, tagLoadCpfHook},
    {kTagInitMatchCalls, kTagInitMatchTarget, initLocalMatch},
    {kTagCssStageCancelCalls, kTagCssStageCancelTarget, localStageCancel},
    {kTagCssGridUpdateCalls, kTagCssGridUpdateTarget, tagCssGridUpdateHook},
    {kTagCssState4LockCalls, kTagCssState4LockTarget, tagCssState4LockHook},
    {kTagCssState5UnlockCalls, kTagCssState5UnlockTarget, tagCssState5UnlockHook},
    {kTagCssDrawSceneCalls, kTagCssDrawSceneTarget, tagCssDrawSceneHook},
    {kTagBattleInputCalls, kTagBattleInputTarget, tagBattleInputHook},
    {kTagDetectCalls, kTagDetectTarget, tagDetectHook},
    {kTagAiTagTypeCalls, kTagAiTagTypeTarget, tagAiTagTypeHook},
    {kTagAiTrySwitchCalls, kTagTrySwitchTarget, tagAiTrySwitchHook},
    {kTagSwapCalls, kTagSwapTarget, tagSwapHook},
    {kTagInactiveCalls, kTagInactiveTarget, tagInactiveHook},
    {kTagRetreatWallCalls, kTagRetreatWallTarget, tagRetreatWallHook},
    {kTagHeatHealCalls, kTagHeatHealTarget, tagHeatHealHook},
    {kTagFullMoonChargeCalls, kTagFullMoonChargeTarget, tagFullMoonChargeHook},
    {kTagPrincessKoCalls, kTagPrincessKoTarget, tagPrincessKoHook},
    {kTagCheckRoundEndCalls, kTagCheckRoundEndTarget, tagCheckRoundEndHook},
    {kTagTimeOverCalls, kTagTimeOverTarget, tagTimeOverHook},
    {kTagGaugeRatioCalls, kTagGaugeRatioTarget, tagGaugeRatioHook},
    {kTagDrawBattleGaugesCalls, kTagDrawBattleGaugesTarget, tagDrawBattleGaugesHook},
    {kTagDrawFightersCalls, kTagDrawFightersTarget, intro::drawPrebattleFighters},
    {kGiantBossSpriteDispatchCalls, kGiantBossSpriteDispatchTarget, giantBossSpriteDispatchHook},
    {kTagBezelDrawCalls, kTagBezelDrawTarget, tagBezelDrawHook},
    {kTagCmdListOpenCalls, kTagCmdListOpenTarget, tagCmdListOpenHook},
};

struct HostByteSig {
    DWORD rva;
    const BYTE* bytes;
    size_t size;

    template <size_t N>
    constexpr HostByteSig(DWORD site, const BYTE (&sig)[N]) noexcept
        : rva(site), bytes(sig), size(N) {}
};

bool checkPatch(const BYTE* base) {
    if (!base) {
        return false;
    }
    const auto hasReloc32 = [base](DWORD rva, DWORD targetRva) noexcept {
        return mbaa::load<DWORD>(base, rva) == reinterpret_cast<DWORD>(base + targetRva);
    };
    const auto delta = reinterpret_cast<DWORD>(base) - 0x400000;
    const auto hasPrefVa = [base, delta](DWORD rva, DWORD preferredVa) noexcept {
        return mbaa::load<DWORD>(base, rva) == preferredVa + delta;
    };

    // Relocated inline display hooks: live backbuffer size and Alt+Enter toggle.
    const BYTE* size = base + kLiveBackBufferHook;
    if (size[0] != 0xA1 || !hasReloc32(kLiveBackBufferHook + 1, kHostScreenW) ||
        size[5] != 0x89 || size[6] != 0x45 || size[7] != 0xB0 || size[8] != 0xA1 ||
        !hasReloc32(kLiveBackBufferHook + 9, kHostScreenH) ||
        size[13] != 0x89 || size[14] != 0x45 || size[15] != 0xB4) {
        return false;
    }
    const BYTE* alt = base + kAltEnterHook;
    if (alt[0] != 0xC7 || alt[1] != 0x05 ||
        !hasReloc32(kAltEnterHook + 2, kHostRequestChangeScreen) ||
        mbaa::load<DWORD>(alt + 6) != 1) {
        return false;
    }

    // Relocated CPU arcade mode comparison sites.
    for (DWORD rva : kCpuArcadeModeChecks) {
        const BYTE* at = base + rva;
        if (at[0] != 0x83 || at[1] != 0x3D || !hasReloc32(rva + 2, kCpuModeField) ||
            at[6] != 0x10 || at[13] != 0x75) {
            return false;
        }
    }

    // Relocated menu dispatch, pause, story wait, opening movie, and pause vtable sites.
    if (!hasPrefVa(kStoryDispatchHook + 2, kStoryDispatchCtxOperand) ||
        base[kPauseCharaSelectHook] != 0xC6 || base[kPauseCharaSelectHook + 1] != 0x05 ||
        !hasReloc32(kPauseCharaSelectHook + 2, kVnMenuInitFlag) ||
        base[kPauseCharaSelectHook + 6] != 0x01 ||
        base[kStoryWaitHook] != 0xA1 || !hasReloc32(kStoryWaitHook + 1, kStoryWaitRva) ||
        base[kStoryWaitHook + 5] != 0x85 || base[kStoryWaitHook + 6] != 0xC0 ||
        base[kOpMoviePlayHook] != 0x51 || base[kOpMoviePlayHook + 1] != 0x68 ||
        !hasPrefVa(kOpMoviePlayHook + 2, kOpMovieOperand) ||
        base[kOpMoviePlayHook + 6] != 0xE8 ||
        !hasReloc32(kPauseVtable + 8, 0x0A3D20) ||
        !hasReloc32(kPauseVtable + 0x14, 0x0A3F10)) {
        return false;
    }

    static const HostByteSig kFixedSigs[] = {
        {kStageCursorFilter, kStockStageCursorFilter},
        {kStageTitleCheck, kStockStageTitleCheck},
        {kRandomStageLimit, kStockRandomStageLimit},
        {kStoryMenuItemHook, kStockStoryMenuItem},
        {kStoryPageAppendHook, kStockStoryPageAppend},
        {kStoryDispatchHook, kStockStoryDispatchHead},
        {kStoryDispatchHook + 6, kStockStoryDispatchTail},
        {kPackOpenHook, kStockPackOpen},
        {kPackFindTexHook, kStockPackFindTex},
        {kCssGridPostInitHook, kStockCssGridPostInit},
        {kCssPickRandomHook, kStockCssPickRandom},
        {kExRouteHook, kStockExRoute},
        {kPresentHook, kStockPresent},
        {kResetHook, kStockReset},
        {kDialogueAutoWaitHook, kStockDialogueAutoWait},
        {kDialogueVoiceCall, kStockDialogueVoiceCall},
        {kDialogueGlyphHook, kStockDialogueGlyph},
        {kKorCommandListStep, kStockKorCommandListStep},
        {kKorWinStep, kStockKorWinStep},
        {kKorStoryX, kStockKorStoryX},
        {kKorStoryBreak, kStockKorStoryBreak},
        {kKorStoryStep, kStockKorStoryStep},
        {kKorStoryTriangle, kStockKorStoryTriangle},
        {kEndingLineSlotCall, kStockEndingLineSlotCall},
        {kCssDrawHook, kStockCssDraw},
        {kGiantBossKoHook, kStockGiantBossKo},
        {kContinueNoiseDrawSite, kContinueNoiseDraw},
        {kSurvivalStageHudIndexSite, kStockSurvivalStageHudIndexOp},
        {kSurvivalDamageScaleModeSite, kStockSurvivalDamageScaleModeOp},
        {kSurvivalDamageScaleWinsSite, kStockSurvivalDamageScaleWinsOp},
        {kSurvivalRankModePush, kSurvivalRankModePushOp},
        {kTagPauseStartSite, kStockTagPauseStart},
        {kTagPauseCharaSelSite, kStockTagPauseCharaSelOp},
        {kTagDrawGameSite, kStockTagDrawGameOp},
        {kTagLastArcSite, kStockTagLastArc},
    };
    for (const auto& sig : kFixedSigs) {
        if (memcmp(base + sig.rva, sig.bytes, sig.size) != 0) {
            return false;
        }
    }
    return giant_attack::check(base) && mbaa::checkCalls(base, hostCalls);
}
} // namespace mbaacc
