#pragma once
// Steam x86 MBAA.exe hook sites, call tables, stock instruction signatures, and display RVAs.
#include "pe.h"

inline namespace mbaacc {
// --- Host PE Metadata & Stage Selection ---
constexpr DWORD kTimeStamp = 0x586E1804;
constexpr DWORD kImageSize = mbaa::rva::image::kSize;
constexpr DWORD kEntryPoint = mbaa::rva::image::kEntry;
// The manual stage cursor uses separate exclusions for training and other modes.
constexpr DWORD kStageCursorFilter = 0x0E2968;
constexpr BYTE kStockStageCursorFilter[] = {0x75, 0x1F, 0x83, 0xFF, 0xFF, 0x74, 0x3C};
constexpr DWORD kStageTitleCheck = 0x0E2E30;
// Validate the CMP and the following JE together. Only the seven-byte CMP is replaced.
constexpr BYTE kStockStageTitleCheck[] = {0x83, 0xB8, 0x7C, 0x01, 0x00, 0x00, 0x01, 0x74, 0x4E};
constexpr DWORD kRandomStageLimit = 0x104C0D;
constexpr BYTE kStockRandomStageLimit[] = {0x42, 0x83, 0xFA, 0x64, 0x7C, 0xBD};

// --- Dialogue, Ending, Victory & Continue Rendering ---
constexpr DWORD kDialogueBloom = 0x118950;
constexpr DWORD kDrawQuad = mbaa::rva::d3d::kDrawQuad;
constexpr DWORD kDialogueMaskTexture = 0x3CDCA8;
constexpr DWORD kEndingMaskTexture = 0x1CB5DC;
constexpr DWORD kQueuedEffect = 0x3CDB14;
constexpr DWORD kDialogueBloomCalls[] = {
    0x114283, 0x1142A5, 0x1142DC, 0x1142FE, 0x11433A,
    0x11435C, 0x114385, 0x1143A8, 0x1144AF, 0x1144D2,
};
constexpr DWORD kVictoryBloomCalls[] = {0x0DF186, 0x0DF1AD};
constexpr DWORD kEndingBloomCalls[] = {0x08BD50, 0x08BD7D, 0x08BDAA, 0x08BDD2, 0x08BE02};
constexpr BYTE kContinueNoiseDraw[] = {0xE8, 0x03, 0x5C, 0xF7, 0xFF};
constexpr DWORD kContinueNoiseDrawSite = 0x0F6558;
constexpr DWORD kContinueMonoCalls[] = {0x0F6142};
constexpr DWORD kContinueMonoTarget = 0x118580;
// These quads are always textured. A missing resource would draw a solid quad.
constexpr DWORD kVsTextureCalls[] = {0x100D7A, 0x102D9F, 0x102F57, 0x10358F, 0x1036D1, 0x1037BF};
constexpr DWORD kNextStageTextureCalls[] = {0x0FA40A, 0x0FA49D, 0x0FA52A, 0x0FA594};

// --- Story Menu, Pack, CSS, D3D & Text Hook Sites ---
constexpr DWORD kGiantBossKoHook = 0x0CA80B;
constexpr BYTE kStockGiantBossKo[] = {0x89, 0x4C, 0x24, 0x3C, 0xE9, 0x1C, 0x01, 0x00, 0x00};
constexpr DWORD kStoryMenuItemHook = 0x0841EF;
constexpr DWORD kStoryPageAppendHook = 0x0847DE;
constexpr DWORD kStoryDispatchHook = 0x0852B5;
constexpr DWORD kPackOpenHook = 0x11F410;
constexpr DWORD kPackFindTexHook = 0x11F5E0;
constexpr DWORD kCssGridPostInitHook = 0x0E5649;
constexpr DWORD kCssPickRandomHook = 0x0E6300;
constexpr DWORD kExRouteHook = 0x082EF1;
constexpr size_t kExRoutePatchSize = 16;
constexpr DWORD kArcadeIntrusionCalls[] = {0x0CDE5D};
constexpr DWORD kArcadeIntrusionTarget = 0x09F650;
constexpr DWORD kStageSpriteCalls[] = {0x108A2C};
constexpr DWORD kSubmitSprite = 0x02EA90;
constexpr DWORD kPresentHook = 0x10F2E4;
constexpr DWORD kResetHook = 0x10F47E;
constexpr DWORD kDialogueAutoWaitHook = 0x1174DF;
constexpr DWORD kDialogueVoiceCall = 0x116674;
constexpr DWORD kDialogueGlyphHook = 0x117440;
constexpr DWORD kKorCommandListStep = 0x06FF6F;
constexpr DWORD kKorWinStep = 0x0DD0A4;
constexpr DWORD kKorStoryX = 0x114FF4;
constexpr DWORD kKorStoryBreak = 0x115140;
constexpr DWORD kKorStoryStep = 0x1151F4;
constexpr DWORD kKorStoryTriangle = 0x1153B2;
constexpr DWORD kEndingLineSlotCall = 0x11683D;

// --- BGM, Boss Rush & Local Selection Call Sites ---
constexpr DWORD kStoryBgmCalls[] = {0x115D5D};
constexpr DWORD kStoryBgmTarget = 0x1213A0;
constexpr DWORD kCssBgmCalls[] = {0x07E955};
constexpr DWORD kRushCurtainCalls[] = {0x0CB9DD};
constexpr DWORD kRushParticipationCalls[] = {0x0CB582};
constexpr DWORD kRushStageVisitCalls[] = {0x0CB58D};
constexpr DWORD kRushEventCalls[] = {0x0CB59B};
constexpr DWORD kRushContinueCalls[] = {0x093E07};
constexpr DWORD kLocalWheelInitCalls[] = {0x0E7E5C};
constexpr DWORD kLocalWheelCycleCalls[] = {0x0E7E9C};
constexpr DWORD kLocalWheelConfirmCalls[] = {0x0E7EA6};
constexpr DWORD kLocalWheelDrawCalls[] = {0x08262B};
constexpr DWORD kLocalPaletteInputCalls[] = {0x081D52, 0x081F46};
constexpr DWORD kLocalPaletteDrawCalls[] = {0x0825BC};
constexpr DWORD kLocalPreviewRefreshCalls[] = {0x0E4559};
constexpr DWORD kLocalPreviewDrawCalls[] = {0x0E49B1};
constexpr DWORD kLocalCommandListCalls[] = {0x0A4CAD};
constexpr DWORD kLocalScrollBarCalls[] = {0x0A620D};
constexpr DWORD kLocalReplayNameCalls[] = {0x097F21, 0x097F91};
constexpr DWORD kCssArcadeResetCalls[] = {0x07F03C};
constexpr DWORD kStoryWaitHook = 0x115A98;
constexpr DWORD kStoryWaitRva = 0x3CDD60;
constexpr size_t kStoryWaitSize = 7;
constexpr DWORD kOpMoviePlayHook = 0x0DAF70;
constexpr DWORD kCssDrawHook = 0x0E0DC5;

// --- Stock Instruction Signatures ---
constexpr BYTE kStockPackOpen[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10};
constexpr BYTE kStockPackFindTex[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
constexpr BYTE kStockCssGridPostInit[] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x0C, 0x00};
constexpr BYTE kStockCssPickRandom[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};
constexpr BYTE kStockExRoute[] = {
    0x8B, 0x17, 0x83, 0xFA, 0x14, 0x74, 0x09, 0x83,
    0xFA, 0x1E, 0x74, 0x04, 0x33, 0xC0, 0xEB, 0x65,
};
constexpr BYTE kStockPresent[] = {0x8B, 0x08, 0x6A, 0x00, 0x50, 0xFF, 0x51, 0x44};
constexpr BYTE kStockReset[] = {0x8B, 0x11, 0xFF, 0x52, 0x40};
constexpr BYTE kStockDialogueAutoWait[] = {0xFF, 0x46, 0x08, 0xB9, 0x02, 0x00, 0x00, 0x00, 0x83, 0x7E, 0x08, 0x78, 0x0F, 0x4F, 0xF9};
constexpr BYTE kStockDialogueVoiceCall[] = {0xE8, 0x57, 0xB3, 0x00, 0x00};
constexpr BYTE kStockDialogueGlyph[] = {0x8B, 0x44, 0x24, 0x14, 0x83, 0x78, 0x04, 0x00};
constexpr BYTE kStockKorCommandListStep[] = {0x0F, 0xB7, 0x44, 0x24, 0x2A, 0x01, 0x44, 0x24, 0x10};
constexpr BYTE kStockKorWinStep[] = {0x8B, 0x44, 0x24, 0x2C, 0x03, 0xF7};
constexpr BYTE kStockKorStoryX[] = {
    0x8B, 0x47, 0xE0, 0x8B, 0xFB, 0x8B, 0x4D, 0xE8,
    0x0F, 0xAF, 0xF9, 0x89, 0x45, 0xC0, 0x03, 0xF8,
};
constexpr BYTE kStockKorStoryBreak[] = {0xC7, 0x45, 0xE8, 0x00, 0x00, 0x00, 0x00};
constexpr BYTE kStockKorStoryStep[] = {0xFF, 0x45, 0xE8, 0x8B, 0x55, 0xEC};
constexpr BYTE kStockKorStoryTriangle[] = {0x0F, 0xAF, 0xDE, 0x03, 0x5F, 0xE0};
constexpr BYTE kStockEndingLineSlotCall[] = {0xE8, 0x9E, 0xEC, 0xFF, 0xFF};
constexpr BYTE kStockCssDraw[] = {0xE8, 0x56, 0x6B, 0x06, 0x00};
constexpr DWORD kOpMovieOperand = 0x00589148;
constexpr size_t kOpMoviePatchSize = 11;
constexpr BYTE kStockStoryMenuItem[] = {0x6A, 0x50, 0xC6, 0x45, 0xFC, 0x01, 0xE8, 0x19, 0x8B, 0x0A, 0x00};
constexpr BYTE kStockStoryPageAppend[] = {0xC7, 0x86, 0xD4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
constexpr BYTE kStockStoryDispatchHead[] = {0x8B, 0x35};
constexpr BYTE kStockStoryDispatchTail[] = {0x83, 0xC6, 0x1C};
constexpr DWORD kStoryDispatchCtxOperand = 0x005CB5B0;
constexpr size_t kStoryDispatchPatchSize = 9;

// --- Visual Novel, Arcade Route & Stage Loading ---
constexpr DWORD kVnMenuTickCalls[] = {0x08B41C};
constexpr DWORD kVnMenuTickTarget = 0x085760;
constexpr DWORD kVnBeforeDispatchCalls[] = {0x08B3EE};
constexpr DWORD kVnBeforeDispatchTarget = 0x08BB30;
constexpr DWORD kVnMenuInitFlag = 0x1C9C96;
constexpr DWORD kVnCurrentScreen = mbaa::rva::menu::kScreen;
constexpr DWORD kVnBattleWinner = 0x1BB6A1;
constexpr DWORD kVnCommitFightCalls[] = {0x07AD89, 0x07ADE4};
constexpr DWORD kVnCommitFight = 0x07AFA0;
constexpr DWORD kVnArcadeResultCalls[] = {0x0CDCBA};
constexpr DWORD kVnArcadeResult = 0x0CE120;
constexpr DWORD kArcadeBattleDialogueCalls[] = {0x0CB9F2};
constexpr DWORD kArcadeBattleDialogue = 0x113730;
constexpr DWORD kArcadeBattleDialogueStepCalls[] = {0x0CBACC};
constexpr DWORD kArcadeBattleDialogueStep = 0x115990;
constexpr DWORD kArcadeResumeFightCalls[] = {0x0CB92D};
constexpr DWORD kArcadeResumeFight = 0x074E00;
constexpr DWORD kQueueStageLoad = 0x1077D0;
constexpr DWORD kActivateQueuedStage = 0x107750;
constexpr DWORD kLoadedStage = 0x3B6228;
constexpr DWORD kStageMusic = 0x1CB64A;
constexpr DWORD kCommitStageCalls[] = {0x0860F8};
constexpr DWORD kCommitStageTarget = 0x099800;
constexpr DWORD kReleaseQueuedStage = 0x107560;
constexpr DWORD kQueuedStageData = 0x3CD7E4;
constexpr DWORD kActiveStageData = 0x3B6E60;
constexpr DWORD kStageCameraX = 0x1C9C84, kStageCameraY = 0x1C9C88;
constexpr DWORD kStageLayerMode = 0x3B6E64;
constexpr DWORD kStoryStageCamera = 0x0A1F20;
constexpr DWORD kStoryStageIdentity = 0x1123F0, kStoryStageOrigin = 0x1124A0;
constexpr DWORD kStoryStageDraw = 0x10A070;
constexpr DWORD kVnReturnToMenuCalls[] = {0x0943D2};
constexpr DWORD kVnReturnToMenu = 0x08B760;
constexpr DWORD kArcadeEndingLoadCalls[] = {0x07B10B, 0x083144, 0x0944CA};
constexpr DWORD kArcadeEndingLoad = 0x117CE0;
constexpr DWORD kArcadeDialogueReset = 0x1137E0;
constexpr DWORD kArcadeDialogueResultCalls[] = {0x090649};
constexpr DWORD kArcadeDialogueResult = 0x090820;
constexpr DWORD kArcadeDialoguePhase = 0x1BF848;
constexpr DWORD kArcadeRouteOffset = 0x3D5EE0;
constexpr DWORD kArcadeRouteStride = 0x12A0;
constexpr DWORD kVnVsCpuStartCalls[] = {0x0853AC};
constexpr DWORD kVnVsCpuStart = 0x083FC0;
constexpr DWORD kVnArcadeSoundSetupCalls[] = {0x083CC0};
constexpr DWORD kVnArcadeSoundSetup = 0x06EB20;
// DirectSound attenuation written by the host's BGM and SE settings handlers.
constexpr DWORD kHostBgmVolume = 0x3CF214;
constexpr DWORD kHostSeVolume = 0x3D4DF0;
constexpr DWORD kVnArcadeResetCalls[] = {0x083E82};
constexpr DWORD kVnArcadeReset = 0x09F280;
constexpr DWORD kVnArcadeInputSetupCalls[] = {0x083EAC};
constexpr DWORD kVnArcadeInputSetup = 0x079650;
constexpr DWORD kVnArcadeRouteResetCalls[] = {0x082EEC};
constexpr DWORD kVnArcadeRouteReset = 0x06E420;
constexpr DWORD kArcadeRouteStateResetCalls[] = {0x09F2B9};
constexpr DWORD kArcadeRouteStateReset = 0x073290;
constexpr DWORD kCssRouteInitCalls[] = {0x07EC0A};
constexpr DWORD kCssRouteInitTarget = 0x0E6800;
constexpr DWORD kArcadeRouteRngCalls[] = {0x06F9FA};
constexpr DWORD kArcadeRouteRngTarget = 0x079990;
// --- Pause Menu, CPU AI, Audio & Story Action Identifiers ---
constexpr DWORD kPauseCharaSelectHook = 0x0A2F8D;
constexpr size_t kPauseCharaSelectSize = 7;
constexpr DWORD kFighterOptionCalls[] = {0x0E688E};
constexpr DWORD kFighterOption = 0x028770;
// Native effective rank, reaction delay and reaction chance each test the arcade mode.
constexpr DWORD kCpuArcadeModeChecks[] = {0x0A7160, 0x0A71B0, 0x0A8DF0};
constexpr DWORD kCpuModeField = mbaa::rva::battle::kMode;
constexpr DWORD kVnArcadeRulesCalls[] = {0x09F6F8};
constexpr DWORD kVnArcadeRules = 0x09F810;
constexpr DWORD kArcadeCpuStyleCalls[] = {0x0861F4};
constexpr DWORD kArcadeCpuStyle = 0x085D50;
constexpr DWORD kVnCircuitUpdateCalls[] = {0x0B8F00};
constexpr DWORD kVnCircuitUpdate = 0x0B7590;
constexpr DWORD kVnFirstFighterBody = 0x1BC374;
constexpr DWORD kVnFighterStride = 0xAFC;
constexpr DWORD kVnMenuPollCalls[] = {0x0857B9};
constexpr DWORD kVnMenuMapCalls[] = {0x0857C0};
constexpr DWORD kVnMenuPoll = mbaa::rva::input::kPoll;
constexpr DWORD kVnMenuMap = mbaa::rva::input::kMap;
constexpr char kVnAction[] = "VISUAL_NOVEL";
constexpr char kDramaMenuPage[] = "MENU_DRAMA";
constexpr char kHeroine12Action[] = "HEROINE12";
constexpr DWORD kSelectMenuPage = 0x035CF0;
constexpr DWORD kBgmStart = 0x121610;
constexpr DWORD kBgmStop = mbaa::rva::audio::kStopBgm;
constexpr DWORD kPauseConstructor = 0x0A32F0;
constexpr DWORD kPauseConstructCalls[] = {0x0A475F};
constexpr DWORD kStopBgmCalls[] = {0x085AC8};
constexpr DWORD kPauseVtable = 0x187E58;
constexpr DWORD kBgmTable = 0x3CF220;
constexpr DWORD kBgmStream = 0x3D4690;
constexpr unsigned kDramaMusicSlot = 121;
constexpr wchar_t kDramaVirtualMusic[] = L"bgm\\mbaacc_drama.ogg";
constexpr DWORD kArcadeMenuLaunchCalls[] = {0x085301};
constexpr DWORD kArcadeMenuLaunch = 0x083CA0;
constexpr DWORD kStoryBaseDirRefs[] = {
    0x06E570, 0x06E5A3, 0x06E5F0, 0x06E623, 0x06E670,
    0x06E6A3, 0x06E6F0, 0x06E723, 0x06E772, 0x06E7A5,
    0x073B02, 0x0DA8B3, 0x0DD28F,
};
// --- Display & Window Mode Integration ---
constexpr DWORD kLoadAppIni = 0x0F2B20;
constexpr DWORD kLoadAppIniCalls[] = {0x0F309D};
constexpr DWORD kSaveAppIni = 0x0F2DB0;
constexpr DWORD kSaveAppIniCalls[] = {0x02977E, 0x0F30D5, 0x0F3168};
constexpr DWORD kFillD3dParams = 0x0F3180;
constexpr DWORD kFillD3dParamsCalls[] = {0x11952B};
constexpr DWORD kAppendScreenMode = 0x01F960;
constexpr DWORD kAppendScreenModeCalls[] = {0x0887E8};
constexpr DWORD kInitScreenMode = 0x04C9B0;
constexpr DWORD kInitScreenModeCalls[] = {0x08902C};
constexpr DWORD kReadScreenCfg = 0x089630;
constexpr DWORD kReadScreenCfgCalls[] = {0x08991D, 0x089B8C, 0x089C85};
constexpr DWORD kConfirmScreenCfgCalls[] = {0x08A097};
constexpr DWORD kOnModeChanged = 0x0F3100;
constexpr DWORD kOnModeChangedCalls[] = {0x039F52};
constexpr DWORD kApplyWindowStyle = 0x0392B0;
constexpr DWORD kApplyWindowStyleCalls[] = {0x0F30E5, 0x0F3148};
constexpr DWORD kLiveBackBufferHook = 0x039D5B;
constexpr DWORD kAltEnterHook = 0x03904B;
constexpr DWORD kHostScreenW = 0x1B4D34;
constexpr DWORD kHostScreenH = 0x1B4D54;
constexpr DWORD kHostWindowed = 0x1B4D38;
constexpr DWORD kHostPosX = 0x3B4574;
constexpr DWORD kHostPosY = 0x3B4570;
constexpr DWORD kHostHwnd = mbaa::rva::input::kWindow;
constexpr DWORD kHostMainHwnd = 0x1BB5AC;
constexpr DWORD kHostRequestChangeScreen = 0x1BB5A8;
constexpr DWORD kHostResetPending = 0x1BB5B7;
constexpr DWORD kHostKeepWindowedFlag = 0x3B4568;
constexpr DWORD kHostSettingsPtr = 0x1BB170;
} // namespace mbaacc
