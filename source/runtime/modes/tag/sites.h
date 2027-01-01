#pragma once
// Verified Stock Steam MBAA.exe RVA call-site and inline-patch declarations for TAG BATTLE (Mode 0x101).
#include "../../core/host_sites.h"

inline namespace mbaacc {

// TAG replay recording, browser, playback and exit transitions.
constexpr DWORD kTagReplayRuleSyncCalls[] = {0x09F7EA};
constexpr DWORD kTagReplayRuleSyncTarget = 0x099790;
constexpr DWORD kTagReplaySaveDirCalls[] = {0x0DC1B8};
constexpr DWORD kTagReplaySaveDirTarget = 0x003D90;
constexpr DWORD kTagReplaySaveFileCalls[] = {0x0DC2E5};
constexpr DWORD kTagReplaySaveFileTarget = 0x09DFA0;
constexpr DWORD kTagReplayBrowserRootCalls[] = {0x0904A4};
constexpr DWORD kTagReplayBrowserRootTarget = 0x003F50;
constexpr DWORD kTagReplayValidateCalls[] = {0x0960FF};
constexpr DWORD kTagReplayValidateTarget = 0x09DB10;
constexpr DWORD kTagReplayLoadFileCalls[] = {0x090547};
constexpr DWORD kTagReplayLoadFileTarget = 0x09DCA0;
constexpr DWORD kTagReplayInitPlaybackCalls[] = {0x090552, 0x0943AC};
constexpr DWORD kTagReplayInitPlaybackTarget = 0x0998B0;
constexpr DWORD kTagReplayRowPortraitsCalls[] = {0x098B1F};
constexpr DWORD kTagReplayRowPortraitsTarget = 0x098540;
constexpr DWORD kTagReplayMatchupCalls[] = {0x097FF4};
constexpr DWORD kTagReplayMatchupTarget = 0x0EEFE0;
constexpr DWORD kTagReplayReturnToMenuCalls[] = {0x0904EE, 0x0A2F83};
constexpr DWORD kTagReplayReturnToBrowserCalls[] = {0x0943E7};
constexpr DWORD kTagReplayReturnToBrowserTarget = 0x08B740;
constexpr DWORD kTagReplayExhaustionCalls[] = {0x07ADBC};
constexpr DWORD kTagReplayExhaustionTarget = 0x07AE00;

// Screen 8 loader & 4-slot initialization
constexpr DWORD kTagLoadPartnerSlotCalls[] = {0x0A0184};
constexpr DWORD kTagLoadPartnerSlotTarget = 0x0A0230;
constexpr DWORD kTagLoadCpfCalls[] = {0x09FE99};
constexpr DWORD kTagLoadCpfTarget = 0x0A7400;
constexpr DWORD kTagInitMatchCalls[] = {0x091B39};
constexpr DWORD kTagInitMatchTarget = 0x0737F0;

// In-place 2-step AACC CSS hooks
constexpr DWORD kTagCssStageCancelCalls[] = {0x080007};
constexpr DWORD kTagCssStageCancelTarget = 0x0E6800;
constexpr DWORD kTagCssGridUpdateCalls[] = {0x08051D};
constexpr DWORD kTagCssGridUpdateTarget = 0x080FF0;
constexpr DWORD kTagCssState4LockCalls[] = {0x0807FC};
constexpr DWORD kTagCssState4LockTarget = 0x081FD0;
constexpr DWORD kTagCssState5UnlockCalls[] = {0x08080A};
constexpr DWORD kTagCssState5UnlockTarget = 0x082070;
constexpr DWORD kTagCssDrawSceneCalls[] = {0x07F048};
constexpr DWORD kTagCssDrawSceneTarget = 0x0825E0;

// Battle input, Tag detection, CPU AI
constexpr DWORD kTagBattleInputCalls[] = {0x0C5715};
constexpr DWORD kTagBattleInputTarget = 0x0C2F10;
constexpr DWORD kTagDetectCalls[] = {0x0BC424};
constexpr DWORD kTagDetectTarget = 0x0BAAB0;
constexpr DWORD kTagAiTagTypeCalls[] = {0x0A9704};
constexpr DWORD kTagAiTagTypeTarget = 0x06F280;
constexpr DWORD kTagAiTrySwitchCalls[] = {0x0A9794};
constexpr DWORD kTagTrySwitchTarget = 0x0BA850;

// Tag swap, retreat wall, bench tick, four-Moon heat/charge/ratio, P_ARC KO, Round End & Time Over
constexpr DWORD kTagSwapCalls[] = {0x07A818};
constexpr DWORD kTagSwapTarget = 0x0BD570;
constexpr DWORD kTagInactiveCalls[] = {0x0C5C3C};
constexpr DWORD kTagInactiveTarget = 0x0BD2C0;
constexpr DWORD kTagRetreatWallCalls[] = {0x0BD3A0};
constexpr DWORD kTagRetreatWallTarget = 0x0A2700;
constexpr DWORD kTagHeatHealCalls[] = {0x0B76D4, 0x0B76E8, 0x0B77E2, 0x0B77F6};
constexpr DWORD kTagHeatHealTarget = 0x0B7530;
constexpr DWORD kTagFullMoonChargeCalls[] = {0x0B8F5D};
constexpr DWORD kTagFullMoonChargeTarget = 0x0BEBE0;
constexpr DWORD kTagPrincessKoCalls[] = {0x0B3C2A, 0x0CB0A0, 0x0CC17F};
constexpr DWORD kTagPrincessKoTarget = 0x0CAFD0;
constexpr DWORD kTagCheckRoundEndCalls[] = {0x0CCDC5};
constexpr DWORD kTagCheckRoundEndTarget = 0x0CBFD0;
constexpr DWORD kTagTimeOverCalls[] = {0x0CCE5B};
constexpr DWORD kTagTimeOverTarget = 0x0CC3B0;
constexpr DWORD kTagGaugeRatioCalls[] = {0x0AC4CA, 0x0AC557, 0x0B7071, 0x0B73E6, 0x0BF5C2};
constexpr DWORD kTagGaugeRatioTarget = 0x0B70B0;

// Preserved stock Battle HUD + Partner Mini-HP Bar, Benched Render Filter, 4-slot 16:9 Bezels, Command List
constexpr DWORD kTagDrawBattleGaugesCalls[] = {0x07BBE8};
constexpr DWORD kTagDrawBattleGaugesTarget = 0x07C3A0;
constexpr DWORD kTagDrawFightersCalls[] = {0x07AA50};
constexpr DWORD kTagDrawFightersTarget = 0x0C6570;
constexpr DWORD kGiantBossSpriteDispatchCalls[] = {0x0713F2};
constexpr DWORD kGiantBossSpriteDispatchTarget = 0x02F3E0;
constexpr DWORD kTagBezelDrawCalls[] = {0x08AC04};
constexpr DWORD kTagBezelDrawTarget = 0x08AC80;
constexpr DWORD kTagCmdListOpenCalls[] = {0x0A4057, 0x0D7F74};
constexpr DWORD kTagCmdListOpenTarget = 0x0D1C80;

// 4 verified InlineCall / Jump sites for Pause, Draw Game, and Half-Moon Last Arc safety
constexpr DWORD kTagPauseStartSite = 0x0A2AEB;
constexpr BYTE kStockTagPauseStart[] = {0x83, 0xF8, 0x12, 0x77, 0x11};
constexpr DWORD kTagPauseCharaSelSite = 0x0A35C6;
constexpr BYTE kStockTagPauseCharaSelOp[] = {0xA1};
constexpr DWORD kTagDrawGameSite = 0x07B15C;
constexpr BYTE kStockTagDrawGameOp[] = {0x83, 0x3D};
constexpr DWORD kTagLastArcSite = 0x0BF3EE;
constexpr BYTE kStockTagLastArc[] = {0x80, 0xBF, 0xE4, 0x00, 0x00, 0x00, 0x03};
} // namespace mbaacc
