#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <unknwn.h>
#include <d3d9.h>
#include <mmsystem.h>
#include <dsound.h>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <optional>
#include <atomic>
#include <mutex>
#include <unordered_map>
#include "boss_rush.h"
#include "../../vn_ingame/runtime/overlay.h"
#undef C
#undef L
#undef R
#include "drama_player.h"
#include "heroine12_player.h"
#include "i18n/api.h"
#include "i18n/catalog.h"
#include "i18n/language.h"
#include "i18n/overlay.h"
#include "i18n/options.h"
#include "i18n/resources.h"
#include "i18n/info.h"
#include "i18n/gametext.h"
#include "i18n/gdi.h"
#include "i18n/d3dx.h"
#include "i18n/menu.h"
#include "i18n/windows_text.h"
#include "i18n/install.h"
#include "work/base_ui/trilang_tables.inc"
#include "prebattle_intros.h"
#include "tag/tag_config.h"
#include "tag/tag_replay.h"

namespace {

namespace ui = i18n::base_ui;
static_assert(ui::count == 354 && std::size(ui::strings[0].value) == std::size(i18n::locales) &&
              std::size(ui::sprites) == std::size(i18n::locales), "Regenerate the five-language UI tables");
using i18n::AppLang;
using i18n::Snapshot;
using i18n::LocaleSnapshot;
namespace fs = std::filesystem;
constexpr DWORD kTimeStamp = 0x586E1804, kImageSize = 0xF3E000, kEntryPoint = 0x130982;

constexpr const auto& menuItem(unsigned id) {
    return ui::items[2 + id-ui::MENU_STORYId];
}
constexpr drama::Album makeAlbum(size_t i) {
    const auto& a = ui::albums[i];
    return {i18n::menuTokens[a.id].data(), menuItem(a.id).action, a.first, a.count};
}
constexpr drama::Chapter makeChapter(size_t i) {
    const auto& c = ui::chapters[i];
    return {i18n::menuTokens[c.id].data(), menuItem(c.id).action, c.path, c.album,
            ui::albums[c.album].video};
}
constexpr drama::Album kDramaAlbums[] = {makeAlbum(0),makeAlbum(1)};
constexpr auto kRadioAlbum = makeAlbum(2);
constexpr drama::Chapter kDramaChapters[] = {
    makeChapter(0),makeChapter(1),makeChapter(2),makeChapter(3),makeChapter(4),
    makeChapter(5),makeChapter(6),makeChapter(7),makeChapter(8),makeChapter(9),
    makeChapter(10),makeChapter(11),makeChapter(12),makeChapter(13),makeChapter(14),
    makeChapter(15),makeChapter(16),makeChapter(17),makeChapter(18),makeChapter(19),makeChapter(20)
};
static_assert(_countof(kDramaChapters) == std::size(ui::chapters));

// The manual stage cursor uses separate exclusions for training and other modes.
constexpr DWORD kStageCursorFilter = 0x0E2968;
constexpr BYTE kStockStageCursorFilter[] = {0x75, 0x1F, 0x83, 0xFF, 0xFF, 0x74, 0x3C};
constexpr DWORD kStageTitleCheck = 0x0E2E30;
// Validate the CMP and the following JE together. Only the seven-byte CMP is replaced.
constexpr BYTE kStockStageTitleCheck[] = {0x83, 0xB8, 0x7C, 0x01, 0x00, 0x00, 0x01, 0x74, 0x4E};
constexpr DWORD kRandomStageLimit = 0x104C0D;
constexpr BYTE kStockRandomStageLimit[] = {0x42, 0x83, 0xFA, 0x64, 0x7C, 0xBD};

constexpr DWORD kDialogueBloom = 0x118950;
constexpr DWORD kDrawQuad = 0x06C160;
constexpr DWORD kDialogueMaskTexture = 0x3CDCA8;
constexpr DWORD kEndingMaskTexture = 0x1CB5DC;
constexpr DWORD kQueuedEffect = 0x3CDB14;
constexpr DWORD kDialogueBloomCalls[] = {
    0x114283, 0x1142A5, 0x1142DC, 0x1142FE, 0x11433A,
    0x11435C, 0x114385, 0x1143A8, 0x1144AF, 0x1144D2,
};
constexpr DWORD kVictoryBloomCalls[] = {0x0DF186, 0x0DF1AD};
constexpr DWORD kEndingBloomCalls[] = {0x08BD50, 0x08BD7D, 0x08BDAA, 0x08BDD2, 0x08BE02};
const BYTE kContinueNoiseDraw[] = {0xE8, 0x03, 0x5C, 0xF7, 0xFF};
constexpr DWORD kContinueNoiseDrawSite = 0x0F6558;
constexpr DWORD kContinueMonoCalls[] = {0x0F6142};
constexpr DWORD kContinueMonoTarget = 0x118580;
// These quads are always textured. A missing resource would draw a solid quad.
constexpr DWORD kVsTextureCalls[] = {0x100D7A, 0x102D9F, 0x102F57, 0x10358F, 0x1036D1, 0x1037BF};
constexpr DWORD kNextStageTextureCalls[] = {0x0FA40A, 0x0FA49D, 0x0FA52A, 0x0FA594};
constexpr DWORD kGiantBossKoHook = 0x0CA80B;
const BYTE kStockGiantBossKo[] = {0x89, 0x4C, 0x24, 0x3C, 0xE9, 0x1C, 0x01, 0x00, 0x00};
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
constexpr DWORD kStoryBgmCall = 0x115D5D;
constexpr DWORD kStoryBgmCalls[] = {kStoryBgmCall};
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
const BYTE kStockPackOpen[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10};
const BYTE kStockPackFindTex[] = {0x55, 0x8B, 0xEC, 0x83, 0xE4, 0xF8};
const BYTE kStockCssGridPostInit[] = {0x5F, 0x5E, 0x5B, 0x8B, 0xE5, 0x5D, 0xC2, 0x0C, 0x00};
const BYTE kStockCssPickRandom[] = {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};
const BYTE kStockExRoute[] = {
    0x8B, 0x17, 0x83, 0xFA, 0x14, 0x74, 0x09, 0x83,
    0xFA, 0x1E, 0x74, 0x04, 0x33, 0xC0, 0xEB, 0x65,
};
const BYTE kStockPresent[] = {0x8B, 0x08, 0x6A, 0x00, 0x50, 0xFF, 0x51, 0x44};
const BYTE kStockReset[] = {0x8B, 0x11, 0xFF, 0x52, 0x40};
const BYTE kStockDialogueAutoWait[] = {0xFF, 0x46, 0x08, 0xB9, 0x02, 0x00, 0x00, 0x00, 0x83, 0x7E, 0x08, 0x78, 0x0F, 0x4F, 0xF9};
const BYTE kStockDialogueVoiceCall[] = {0xE8, 0x57, 0xB3, 0x00, 0x00};
const BYTE kStockDialogueGlyph[] = {0x8B, 0x44, 0x24, 0x14, 0x83, 0x78, 0x04, 0x00};
const BYTE kStockKorCommandListStep[] = {0x0F, 0xB7, 0x44, 0x24, 0x2A, 0x01, 0x44, 0x24, 0x10};
const BYTE kStockKorWinStep[] = {0x8B, 0x44, 0x24, 0x2C, 0x03, 0xF7};
const BYTE kStockKorStoryX[] = {
    0x8B, 0x47, 0xE0, 0x8B, 0xFB, 0x8B, 0x4D, 0xE8,
    0x0F, 0xAF, 0xF9, 0x89, 0x45, 0xC0, 0x03, 0xF8,
};
const BYTE kStockKorStoryBreak[] = {0xC7, 0x45, 0xE8, 0x00, 0x00, 0x00, 0x00};
const BYTE kStockKorStoryStep[] = {0xFF, 0x45, 0xE8, 0x8B, 0x55, 0xEC};
const BYTE kStockKorStoryTriangle[] = {0x0F, 0xAF, 0xDE, 0x03, 0x5F, 0xE0};
const BYTE kStockEndingLineSlotCall[] = {0xE8, 0x9E, 0xEC, 0xFF, 0xFF};
const BYTE kStockCssDraw[] = {0xE8, 0x56, 0x6B, 0x06, 0x00};
constexpr DWORD kOpMovieOperand = 0x00589148;
constexpr size_t kOpMoviePatchSize = 11;
const BYTE kStockStoryMenuItem[] = {0x6A, 0x50, 0xC6, 0x45, 0xFC, 0x01, 0xE8, 0x19, 0x8B, 0x0A, 0x00};
const BYTE kStockStoryPageAppend[] = {0xC7, 0x86, 0xD4, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
const BYTE kStockStoryDispatchHead[] = {0x8B, 0x35};
const BYTE kStockStoryDispatchTail[] = {0x83, 0xC6, 0x1C};
constexpr DWORD kStoryDispatchCtxOperand = 0x005CB5B0;
constexpr size_t kStoryDispatchPatchSize = 9;
constexpr DWORD kVnMenuTickCalls[] = {0x08B41C};
constexpr DWORD kVnMenuTickTarget = 0x085760;
constexpr DWORD kVnBeforeDispatchCalls[] = {0x08B3EE};
constexpr DWORD kVnBeforeDispatchTarget = 0x08BB30;
constexpr DWORD kVnMenuInitFlag = 0x1C9C96;
constexpr DWORD kVnCurrentScreen = 0x1CA9B4;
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
constexpr DWORD kPauseCharaSelectHook = 0x0A2F8D;
constexpr size_t kPauseCharaSelectSize = 7;
constexpr DWORD kFighterOptionCalls[] = {0x0E688E};
constexpr DWORD kFighterOption = 0x028770;
// Native effective rank, reaction delay and reaction chance each test the arcade mode.
constexpr DWORD kCpuArcadeModeChecks[] = {0x0A7160, 0x0A71B0, 0x0A8DF0};
constexpr DWORD kCpuModeField = 0x1CA794;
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
constexpr DWORD kVnMenuPoll = 0x076200;
constexpr DWORD kVnMenuMap = 0x076240;
constexpr char kVnAction[] = "VISUAL_NOVEL";
constexpr char kDramaMenuPage[] = "MENU_DRAMA";
constexpr char kHeroine12Action[] = "HEROINE12";
constexpr DWORD kSelectMenuPage = 0x035CF0;
constexpr DWORD kBgmStart = 0x121610;
constexpr DWORD kBgmStop = 0x121680;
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
// Display integration RVAs and call tables.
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
constexpr DWORD kHostHwnd = 0x3B456C;
constexpr DWORD kHostMainHwnd = 0x1BB5AC;
constexpr DWORD kHostRequestChangeScreen = 0x1BB5A8;
constexpr DWORD kHostResetPending = 0x1BB5B7;
constexpr DWORD kHostKeepWindowedFlag = 0x3B4568;
constexpr DWORD kHostSettingsPtr = 0x1BB170;

BYTE* gameImage = nullptr;
DWORD gameDrawQuad = 0;
DWORD stageAccept = 0;
DWORD stageSkip = 0;
DWORD storyRootResume = 0;
DWORD storyPageResume = 0;
DWORD storyDispatchResume = 0;
DWORD storyLaunchResume = 0;
DWORD storyVecPushAddr = 0;
DWORD storyCtxGlobalAddr = 0;
DWORD cssPickRandomResume = 0;
DWORD exRouteRollResume = 0;
DWORD exRouteSkipResume = 0;
DWORD pauseCharaSelectResume = 0;
DWORD presentResume = 0;
DWORD resetResume = 0;
DWORD dialogueAutoWaitResume = 0;
DWORD dialogueVoiceStart = 0;
DWORD dialogueVoiceResume = 0;
DWORD dialogueGlyphResume = 0;
DWORD endingLineSlot = 0;
DWORD endingLineResume = 0;
DWORD endingTimedWaitResume = 0;
DWORD storyBgmStart = 0;
DWORD storyWaitAddress = 0;
DWORD storyWaitResume = 0;
DWORD storyWaitActive = 0;
int reactEndingLineMarker = 0;
DWORD opMoviePlayFunc = 0;
DWORD opMovieResume = 0;
DWORD cssOrigBgDrawFunc = 0;
DWORD cssDrawResume = 0;
DWORD cssBgSkipResume = 0;
DWORD giantBossKoResume = 0;
int g_storyEdition = 0;
bool vsSelected = false;
// The legacy VS routing bit also covers network and auto spectate. Only these
// specific local menu actions can authorize an expanded native selection.
enum class LocalBossOwner { None, Player, Cpu, CpuPair, Training, Replay };
std::atomic<LocalBossOwner> g_localBossOwner{LocalBossOwner::None};
using IntroMode = prebattle::IntroModeKind;
using IntroId = prebattle::IntroVariantId;
prebattle::IntroSession g_prebattle; // Owns the independent selector across matches.
void resetPrebattle() noexcept;
boss_rush::BossRushRun g_bossRush;
boss_rush::GAkihaIntroState g_bossIntro;
boss_rush::Progress g_bossProgress{};
uint32_t g_bossRoundStamp = 0;
bool g_bossOwnsIntrusion = false;
bool g_bossAbortPending = false;
void resetBossRush() noexcept;
void beginBossSelection();
void captureBossResult(unsigned winner, int result) noexcept;
void commitBossResult(DWORD screen) noexcept;
void applyBossRoundRules() noexcept;
bool earthEncounter() noexcept;
void checkBossStage() noexcept;
bool g_resetArcadeRouteOnNextSelect = false;
wchar_t g_opMoviePath[MAX_PATH]{};
DWORD g_rngState = 0;
std::unordered_map<uint32_t, int> g_lastArcadeTable;
struct DialogueBloomDraw {
    int pass;
    int x, y, width, height;
    float blurRadius, opacity;
    void* texture;
    int sourceX, sourceY, sourceWidth, sourceHeight;
    DWORD color;
    void* drawContext;
    int layer;
};
static_assert(sizeof(DialogueBloomDraw) == 0x3C && offsetof(DialogueBloomDraw, texture) == 0x1C
              && offsetof(DialogueBloomDraw, drawContext) == 0x34
              && offsetof(DialogueBloomDraw, layer) == 0x38);
using DialogueBloom = int (__fastcall*)(const DialogueBloomDraw*);
DialogueBloom originalDialogueBloom = nullptr;
wchar_t gameDirectory[MAX_PATH]{};
wchar_t modDirectory[MAX_PATH]{};
std::atomic<bool> deviceLost{false};
// Lock discipline: localeDeviceMutex and overlayDeviceMutex are NEVER nested inside each other.
std::mutex localeDeviceMutex;
std::mutex overlayDeviceMutex;
bool dialogueMaskLogged = false;
bool victoryMaskLogged = false;
bool endingMaskLogged = false;
bool continueMaskLogged = false;

template <size_t N>
bool checkCalls(const BYTE* base, const DWORD (&calls)[N], DWORD target) {
    for (DWORD rva : calls) {
        DWORD displacement;
        memcpy(&displacement, base + rva + 1, sizeof(displacement));
        if (base[rva] != 0xE8 || rva + 5 + displacement != target) return false;
    }
    return true;
}

template <size_t N>
bool appendPath(wchar_t (&out)[N], const wchar_t* directory, const wchar_t* suffix) {
    if (wcslen(directory) + wcslen(suffix) >= N) return false;
    return wcscpy_s(out, directory) == 0 && wcscat_s(out, suffix) == 0;
}

void logLine(const char* line) {
    wchar_t path[MAX_PATH];
    if (!appendPath(path, modDirectory, L"hook.log")) return;
    HANDLE file = CreateFileW(path, FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
    CloseHandle(file);
}

__declspec(noinline) void drawQuad(void* texture, const int* arguments) {
    i18n::drawHostQuad(gameImage, texture, arguments);
}

void* mbaaNew(size_t size) {
    return reinterpret_cast<void*(__cdecl*)(size_t)>(gameImage + 0x12CD13)(size);
}

void mbaaStringAssign(void* dst, const char* text) {
    reinterpret_cast<void(__thiscall*)(void*, const char*, size_t)>(gameImage + 0x003F50)(
        dst, text, strlen(text));
}

struct PlayerRoots {
    fs::path common, localized;
    const char* localeCode;
};
PlayerRoots playerRoots(const Snapshot& s, const char* mode) {
    const auto code = i18n::locales[int(s->lang)];
    const auto root = fs::path(s->catalog->gameDirectory + s->catalog->release);
    return {root / "common" / mode, root / code / mode, code};
}
bool hasAsset(const Snapshot& s, std::string_view key) {
    return s->catalog && s->catalog->listed(key) != nullptr;
}
bool hasLocalized(const Snapshot& s, const std::string& key) {
    return hasAsset(s, std::string(i18n::locales[int(s->lang)]) + "/" + key);
}
bool bossAvailable(const Snapshot& s) {
    if (!hasAsset(s, "common/boss_rush/routes/boss_rash_table.txt") ||
        !hasAsset(s, "common/boss_rush/routes/shiki_boss_table.txt")) return false;
    for (auto code : i18n::locales) {
        for (auto key : {"boss_rash_start00", "boss_rash_start01", "boss_rash_start02", "shiki_boss_start",
                         "shiki_boss_rash01", "shiki_boss_rash03", "shiki_boss_rash05", "shiki_boss_rash07",
                         "shiki_boss_rash08", "shiki_boss_end", "shiki_win"})
            if (!hasAsset(s, std::string(code) + "/boss_rush/scripts/" + key + ".txt")) return false;
    }
    return true;
}

unsigned arcadePlayerSide() {
    return gameImage[kVnMenuInitFlag + 1] == 1 ? 1 : 0;
}

DWORD* arcadeFighter(unsigned side) {
    return reinterpret_cast<DWORD*>(gameImage + 0x3B4370) + side * 11;
}

const DWORD* arcadeRoute(unsigned side) {
    return reinterpret_cast<const DWORD*>(gameImage + kArcadeRouteOffset + side * kArcadeRouteStride);
}

bool endsWith(std::string_view path, std::string_view suffix) {
    return path.size() >= suffix.size() && path.substr(path.size() - suffix.size()) == suffix;
}

void setBgmLoopEntry(int trackId, DWORD isLoop, double loopPos) {
    if (!gameImage || trackId < 0 || trackId >= 128) return;
    BYTE* entry = gameImage + 0x3CF220 + static_cast<size_t>(trackId) * 0x30;
    *reinterpret_cast<DWORD*>(entry + 0x04) = isLoop;
    *reinterpret_cast<double*>(entry + 0x08) = loopPos;
}

void setSharedBgmLoop(int track, int edition) {
    if (track == 28) {
        setBgmLoopEntry(track, 1, edition == 1 ? 10.194 : 8.020);
    } else if (track == 98) {
        setBgmLoopEntry(track, 1, edition == 1 ? 2.776 : edition == 2 ? 0.0 : 1.776);
    } else if (track == 99) {
        setBgmLoopEntry(track, 1, edition == 1 ? 1.610 : edition == 2 ? 0.0 : 5.481);
    }
}

void setStoryEdition(int edition) {
    resetPrebattle();
    g_localBossOwner = LocalBossOwner::None;
    resetBossRush();
    // The native loader caches the previous DAT path, but two editions can
    // now resolve that same relative path to different archives.
    if (gameImage && g_storyEdition != edition) gameImage[0x3B63D0] = '\0';
    g_storyEdition = edition;
    vsSelected = false;
    g_resetArcadeRouteOnNextSelect = false;
}

bool queueNativeStage(unsigned stage) {
    const auto queue = gameImage + kQueueStageLoad;
    int queued;
    __asm {
        mov ecx, stage
        push 0
        call queue
        add esp, 4
        mov queued, eax
    }
    return queued != 0;
}

IDirectSoundBuffer* hostBgmBuffer() {
    const auto* stream = *reinterpret_cast<const BYTE* const*>(gameImage + kBgmStream);
    if (!stream || *reinterpret_cast<const int*>(stream + 0x54) != 2) return nullptr;
    auto* buffers = *reinterpret_cast<IDirectSoundBuffer* const* const*>(stream + 4);
    return buffers ? buffers[0] : nullptr;
}

struct BgmCursor {
    IDirectSoundBuffer* buffer = nullptr;
    DWORD bufferBytes = 0, bytesPerSecond = 0, previous = 0;
    uint64_t playedBytes = 0;

    bool sample(DWORD gapTicks = 0) {
        auto* playing = hostBgmBuffer();
        DWORD status = 0, cursor = 0;
        if (!playing || FAILED(playing->GetStatus(&status)) || !(status & DSBSTATUS_PLAYING) ||
            FAILED(playing->GetCurrentPosition(&cursor, nullptr))) return false;
        if (buffer != playing) {
            DSBCAPS caps{};
            caps.dwSize = sizeof(caps);
            WAVEFORMATEX format{};
            if (FAILED(playing->GetCaps(&caps)) ||
                FAILED(playing->GetFormat(&format, sizeof(format), nullptr)) ||
                cursor >= caps.dwBufferBytes || !format.nAvgBytesPerSec) return false;
            buffer = playing;
            bufferBytes = caps.dwBufferBytes;
            bytesPerSecond = format.nAvgBytesPerSec;
            // The first poll can follow an entire XH transition. The play
            // cursor already includes those samples, even on a fresh BP.
            previous = cursor;
            playedBytes = cursor;
            return true;
        }
        if (cursor >= bufferBytes) return false;
        const uint64_t expected = uint64_t(gapTicks) * bytesPerSecond / 60;
        if (expected >= bufferBytes / 2) {
            // More than half a ring between successful ED polls. Unwrap
            // the measured delta to the lap nearest the elapsed frame count.
            uint64_t delta = (uint64_t(bufferBytes) + cursor - previous) % bufferBytes;
            if (expected > delta)
                delta += ((expected - delta + bufferBytes / 2) / bufferBytes) * bufferBytes;
            playedBytes += delta;
        } else if (cursor >= previous) playedBytes += cursor - previous;
        else if (previous - cursor > bufferBytes / 2) playedBytes += bufferBytes - previous + cursor;
        else cursor = previous;
        previous = cursor;
        return true;
    }

    DWORD time(unsigned unitsPerSecond) const {
        return bytesPerSecond ? static_cast<DWORD>(playedBytes * unitsPerSecond / bytesPerSecond) : 0;
    }
};

// Forward declarations across cohesive internal partitions.
bool isArcadeMode();
bool inBossRush();
bool shikiBossRushGAkihaPreFightDialogue();
bool isHeroine12Active() noexcept;
bool isSurvivalActive() noexcept;
bool isSurvivalBattleActive() noexcept;
bool isSurvivalRankingActive() noexcept;
void recordSurvivalDraw() noexcept;
void applySurvivalBattleRules() noexcept;
bool handleSurvivalCpuStyle(unsigned port) noexcept;
bool handleSurvivalCommitFight() noexcept;
void abortSurvivalSession() noexcept;
void releaseSurvivalTextures() noexcept;
void beginSurvivalCss(unsigned side) noexcept;
void beginSurvivalRanking() noexcept;
void setSurvivalCssSide(unsigned side) noexcept;
void onSurvivalPauseCharaSelect() noexcept;
void appendSurvivalSubmenuPage(void* pagesVec, void* menuRoot);
// Shared hook contracts. Only TEAM publishes these POD mirrors to naked thunks.
alignas(4) volatile LONG g_teamCircuit = 0, g_teamCss = 0, g_teamPlayback = 0;
DWORD g_teamFrozenMask = 0, g_teamOriginalInput = 0;
BYTE* g_teamDirections[4]{};
int8_t g_teamSlotPort[4]{-1,-1,-1,-1};
bool isTeamActive() noexcept;
bool isTeamCssActive() noexcept;
bool isTeamBattleActive() noexcept;
bool isTeamReplayOwned() noexcept;
bool isTeamReplayPlayback() noexcept;
bool isTeamMenuPageActive() noexcept;
void abortTeamSession(bool returnToMenu) noexcept;
void beginTeamFromMenu(unsigned port, bool replay) noexcept;
void appendTeamSubmenuPage(void* pagesVec, void* menuRoot);
void teamDeviceLost() noexcept;
void teamDeviceReset() noexcept;
void configureTeamCss(bool stageCancel) noexcept;
int teamGridUpdate(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD) noexcept;
void teamCssLock(DWORD, DWORD) noexcept;
void teamCssUnlock(DWORD) noexcept;
void teamCssDraw(const BYTE*) noexcept;
void teamCommitCss() noexcept;
void teamExitCss() noexcept;
void teamDescriptor(unsigned, DWORD*) noexcept;
void teamLoadCpf(DWORD) noexcept;
void teamInitMatch() noexcept;
void teamRoundInit() noexcept;
void teamClearLinks() noexcept;
void teamHumanInput();
void teamAfterRoundCheck(int) noexcept;
uint8_t teamTimeOver() noexcept;
void teamBattleDraw() noexcept;
void teamDrawFighters() noexcept;
int teamCommandList(DWORD) noexcept;
void teamWinDemoSetup(void*) noexcept;
void teamWinDemoInit(void*) noexcept;
void teamReplaySync() noexcept;
void* teamSaveDir(void*) noexcept;
int teamSaveFile(void*, const char*) noexcept;
void* teamBrowserRoot(void*) noexcept;
int teamValidateReplay(const char*, DWORD) noexcept;
int teamLoadReplay(void*, const char*) noexcept;
void teamInitPlayback() noexcept;
void teamReplayPortraits(BYTE*, const BYTE*, int) noexcept;
void teamReplayMatchup(const BYTE*, const char**) noexcept;
void teamReturnToBrowser() noexcept;
void teamReplayExhausted() noexcept;
bool isTagActive() noexcept;
bool isTagCssActive() noexcept;
bool isTagBattleActive() noexcept;
bool isTagReplayBrowserOwned() noexcept;
void abortTagSession() noexcept;
void cleanupMenuOwnership(DWORD screen) noexcept;
void releaseTagBezels() noexcept;
void releaseTagBindSprites() noexcept;
void appendTagSubmenuPage(void* pagesVec, void* menuRoot);
bool tickTagMenuCapturePre() noexcept;
void tickTagMenuSyncPost() noexcept;
void beginTagBattleCss(uint32_t side) noexcept;
bool isTagMenuPageActive() noexcept;
void beginTagReplayBrowser(uint32_t side) noexcept;
void onTagPauseCharaSelect() noexcept;
void onTagCssEnter() noexcept;
bool handleTagCssCommit() noexcept;
bool handleTagCssExit() noexcept;
void onTagRoundInitBefore() noexcept;
void onTagRoundInitAfter() noexcept;
void applyTagBattleRules() noexcept;
void loadTagSideBezels() noexcept;
bool handleTagWinDemoSetup(void* winDemo) noexcept;
void onTagWinDemoInit(BYTE* winDemo) noexcept;
bool handleTagCircuitUpdate(BYTE* body) noexcept;
i18n::Route routeScene(const Snapshot& s, const std::wstring& raw, i18n::Operation op);

#include "edition_ui.h"
#include "runtime_crash.h"
#include "runtime_vn.h"

bool isArcadeMode() {
    if (!gameImage || g_vn.menuPaused || g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive()) return false;
    const DWORD mode = *reinterpret_cast<const DWORD*>(gameImage + 0x1CA794);
    if (mode == 0x10) return true;
    // Arcade Mode with Story=OFF in Options sets mode=1 (0x5CA794), but keeps 0x5C444E==0xFF
    // and 0x7E9B94==0, whereas VS_PLAYER sets 0x7E9B94==1.
    return mode == 1
        && gameImage[0x1C444E] == 0xFF
        && *reinterpret_cast<const DWORD*>(gameImage + 0x3E9B94) == 0;
}

bool inBossRush() {
    return g_storyEdition == boss_rush::edition && isArcadeMode();
}

#include "runtime_drama.h"
#include "runtime_display.h"
#include "runtime_heroine12.h"
#include "runtime_locale.h"

__declspec(naked) void extendedStageCursor() {
    __asm {
        cmp ecx, 99
        je skipStage
        cmp ecx, 60
        jl allowStage

        mov edx, dword ptr [gameImage]
        cmp dword ptr [edx + 0F1EE00h], 0
        jne allowStage
        cmp dword ptr [edx + 0F1EE04h], 0
        jne allowStage
        cmp dword ptr [edx + 0F1EDDCh], 0
        jne skipStage

    allowStage:
        jmp dword ptr [stageAccept]
    skipStage:
        jmp dword ptr [stageSkip]
    }
}

// Russian uses the English font slot but draws the localized stsel_jp title.
// The original JE skips the draw on ZF. ESI holds the texture with no native null check.
DWORD __fastcall stageTitleFlags(const void* texture, DWORD flags) {
    constexpr DWORD zeroFlag = 1u << 6;
    if (!texture || i18n::active()->lang == AppLang::Eng) return flags | zeroFlag;
    return flags & ~zeroFlag;
}

__declspec(naked) void stageTitleCheck() {
    __asm {
        push eax
        push ecx
        push edx
        pushfd
        pop edx
        mov ecx, esi
        call stageTitleFlags
        push eax
        popfd
        pop edx
        pop ecx
        pop eax
        ret
    }
}

void __cdecl commitExtendedStage() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kCommitStageTarget)();
    auto& stage = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
    checkBossStage();
    if (stage == 58 && shikiBossRushGAkihaPreFightDialogue()) {
        // Keep stage 44 from Stage 7 through pre-fight loading and shiki_boss_rash08's
        // opening GB 44 so stage 58 never flashes before dialogue switches it back.
        stage = 44;
        logLine("Boss Rush: keeping stage 44 before Shiki vs G-Akiha dialogue\r\n");
        return;
    }
    static constexpr BYTE tracks[] = {
        2, 3, 5, 9, 16, 17, 26, 1, 7, 12, 16, 18, 11, 15, 33
    };
    if (stage >= 70 && stage <= 84) {
        gameImage[kStageMusic] = tracks[stage - 70];
    }
}

void drawDirectMask(void* texture, const int* box, bool& logged, const char* message) {
    {
        i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
        drawQuad(texture, box);
    }
    if (!logged && modDirectory[0]) {
        logged = true;
        logLine(message);
    }
}

void __stdcall drawContinueMask(DWORD tint) {
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    const DWORD alpha = 0xFF - (tint & 0xFF);
    const int box[] = {0, 0, 640, 480, 0, 0, 0, 0, static_cast<int>(alpha << 24), 0, 0x320};
    drawDirectMask(nullptr, box, continueMaskLogged, "Direct continue background shade drawn\r\n");
}

__declspec(naked) void continueMaskHook() {
    __asm {
        push dword ptr [esp + 24h]
        call drawContinueMask
        ret
    }
}

int __fastcall drawDialogueMask(const DialogueBloomDraw* draw) {
    auto* texture = *reinterpret_cast<void**>(gameImage + kDialogueMaskTexture);
    constexpr int prepareBlur = 1;
    constexpr int compositeBlur = 2;
    if (!draw || !texture || draw->layer != 0x2CC || draw->drawContext
        || (draw->pass == compositeBlur && draw->texture != texture)) {
        return originalDialogueBloom(draw);
    }
    if (draw->pass != prepareBlur && draw->pass != compositeBlur) return originalDialogueBloom(draw);
    // The original bloom call returns with the queued shader selector cleared.
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    if (draw->pass == prepareBlur) return 1;
    if (!(draw->opacity > 0.0f)) return 1;

    // Use the authored frame alpha directly, without the dialogue blur targets.
    // The negative source width flips the speech-tail segment in the stock layout.
    const bool mirrored = draw->sourceWidth < 0;
    const int sourceX = draw->sourceX - (mirrored ? 1 : 0);
    const int sourceWidth = draw->sourceWidth + (mirrored ? 1 : 0);
    const float opacity = draw->opacity < 1.0f ? draw->opacity : 1.0f;
    const DWORD alpha = static_cast<DWORD>((draw->color >> 24) * opacity + 0.5f);
    const DWORD color = (alpha << 24) | (draw->color & 0x00FFFFFF);
    const int box[] = {draw->x, draw->y, draw->width, draw->height,
                       sourceX, draw->sourceY, sourceWidth, draw->sourceHeight,
                       static_cast<int>(color), 0, draw->layer};
    drawDirectMask(texture, box, dialogueMaskLogged, "Direct story dialogue mask drawn\r\n");
    return 1;
}

int __fastcall drawVictoryMask(const DialogueBloomDraw* draw) {
    constexpr int prepareBlur = 1;
    constexpr int tintBlur = 3;
    constexpr DWORD tint = 0xFF808080;
    if (!draw || draw->layer != 0x23C || draw->drawContext || draw->texture
        || draw->color != tint || (draw->pass != prepareBlur && draw->pass != tintBlur)) {
        return originalDialogueBloom(draw);
    }
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    if (draw->pass == prepareBlur) return 1;
    if (!(draw->opacity > 0.0f)) return 1;
    // Alpha-blended black leaves the same RGB gain as the stock gray tint while preserving fade opacity.
    const float opacity = draw->opacity < 1.0f ? draw->opacity : 1.0f;
    const DWORD alpha = static_cast<DWORD>((0xFF - (tint & 0xFF)) * opacity + 0.5f);
    const int shade = static_cast<int>(alpha << 24);
    const int box[] = {draw->x, draw->y, draw->width, draw->height, 0, 0, 0, 0, shade, 0, draw->layer};
    drawDirectMask(nullptr, box, victoryMaskLogged, "Direct victory dialogue mask drawn\r\n");
    return 1;
}

int __fastcall drawEndingMask(const DialogueBloomDraw* draw) {
    auto* texture = *reinterpret_cast<void**>(gameImage + kEndingMaskTexture);
    constexpr int prepareBlur = 1;
    constexpr int compositeBlur = 2;
    constexpr int fillBlur = 3;
    if (!draw || !texture || draw->layer != 1 || draw->drawContext
        || (draw->pass == compositeBlur && draw->texture != texture)) {
        return originalDialogueBloom(draw);
    }
    if (draw->pass != prepareBlur && draw->pass != compositeBlur && draw->pass != fillBlur) {
        return originalDialogueBloom(draw);
    }
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    if (draw->pass == prepareBlur || draw->pass == fillBlur) return 1;
    if (!(draw->opacity > 0.0f)) return 1;
    const float opacity = draw->opacity < 1.0f ? draw->opacity : 1.0f;
    const DWORD alpha = static_cast<DWORD>((draw->color >> 24) * opacity + 0.5f);
    const DWORD color = (alpha << 24) | (draw->color & 0x00FFFFFF);
    const int box[] = {draw->x, draw->y, draw->width, draw->height,
                       draw->sourceX, draw->sourceY, draw->sourceWidth, draw->sourceHeight,
                       static_cast<int>(color), 0, draw->layer};
    drawDirectMask(texture, box, endingMaskLogged, "Direct ending dialogue mask drawn\r\n");
    return 1;
}

void* createMenuPageLink(const char* label, const char* target) {
    void* item = mbaaNew(0x68);
    if (!item) return nullptr;
    struct Dummy12 { DWORD raw[3]; } unused{};
    reinterpret_cast<void(__thiscall*)(void*, Dummy12)>(gameImage + 0x083870)(item, unused);
    auto* bytes = static_cast<BYTE*>(item);
    const DWORD vtable = reinterpret_cast<DWORD>(gameImage + 0x186A20);
    memcpy(bytes, &vtable, sizeof(vtable));
    mbaaStringAssign(bytes + 0x20, label);
    mbaaStringAssign(bytes + 0x38, target);
    mbaaStringAssign(bytes + 0x50, target);
    return item;
}

void* __stdcall createStoryRootButton() {
    if (!i18n::current()->catalog) {
        void* item = mbaaNew(0x50);
        if (!item) return nullptr;
        i18n::host<void*(__thiscall*)(void*, const char*, const char*, int)>(0x035100)(
            item, "ARCADE", "ARCADE_MODE", 0);
        auto* bytes = static_cast<BYTE*>(item);
        const DWORD one = 1;
        const DWORD vtable = reinterpret_cast<DWORD>(gameImage + 0x183600);
        memcpy(bytes + 0x0C, &one, sizeof(one));
        memcpy(bytes + 0x04, &one, sizeof(one));
        memcpy(bytes, &vtable, sizeof(vtable));
        return item;
    }
    const char* storyLabel = ui::display(i18n::current()->lang, ui::MENU_STORYId);
    return createMenuPageLink(storyLabel, "MENU_STORY");
}

void pushMenuItem(void* vec, void* item) {
    if (item) reinterpret_cast<void(__thiscall*)(void*, void**)>(storyVecPushAddr)(vec, &item);
}

void addStorySubmenuItem(void* vec, const char* label, const char* action) {
    void* item = mbaaNew(0x50);
    if (!item) return;
    reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
        gameImage + 0x035100)(item, label, action, 0);
    auto* bytes = static_cast<BYTE*>(item);
    const DWORD one = 1;
    const DWORD vtable = reinterpret_cast<DWORD>(gameImage + 0x183600);
    memcpy(bytes + 0x0C, &one, sizeof(one));
    memcpy(bytes + 0x04, &one, sizeof(one));
    memcpy(bytes, &vtable, sizeof(vtable));
    pushMenuItem(vec, item);
}

BYTE* createSubmenu(void* menuRoot, void* parent, const char* title) {
    auto* page = static_cast<BYTE*>(mbaaNew(0x68));
    if (!page) return nullptr;
    reinterpret_cast<void(__thiscall*)(void*, void*, void*, DWORD)>(gameImage + 0x0839B0)(
        page, menuRoot, parent, 0);
    const DWORD vtable = reinterpret_cast<DWORD>(gameImage + 0x186A04);
    memcpy(page, &vtable, sizeof(vtable));
    mbaaStringAssign(page + 0x08, title);
    return page;
}

void addMenuAllowed(void* page, const char* action) {
    reinterpret_cast<void(__thiscall*)(void*, const char*)>(gameImage + 0x035030)(page, action);
}

void appendSubmenuReturn(void* page) {
    addMenuAllowed(page, "VS_RETURN");
    void* itemsVec = static_cast<BYTE*>(page) + 0x40;
    if (void* sep = mbaaNew(0x50)) {
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(sep, "", "", 0);
        auto* sepBytes = static_cast<BYTE*>(sep);
        const DWORD zero = 0, two = 2;
        const DWORD sepVt = reinterpret_cast<DWORD>(gameImage + 0x184820);
        memcpy(sepBytes + 0x0C, &zero, sizeof(zero));
        memcpy(sepBytes + 0x04, &two, sizeof(two));
        memcpy(sepBytes, &sepVt, sizeof(sepVt));
        pushMenuItem(itemsVec, sep);
    }
    if (void* ret = mbaaNew(0x50)) {
        const char* retLabel = i18n::readUnaligned<const char*>(gameImage + 0x08478F);
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(ret, retLabel, "VS_RETURN", 4);
        auto* retBytes = static_cast<BYTE*>(ret);
        const DWORD one = 1;
        const DWORD retVt = reinterpret_cast<DWORD>(gameImage + 0x186AB0);
        memcpy(retBytes + 0x0C, &one, sizeof(one));
        memcpy(retBytes, &retVt, sizeof(retVt));
        pushMenuItem(itemsVec, ret);
    }
}

void appendDramaAlbumSubmenu(void* pages, void* root, BYTE* albumPage, const drama::Album& album) {
    auto* chapterPage = createSubmenu(root, albumPage, album.menuPage);
    if (!chapterPage) return;
    pushMenuItem(albumPage + 0x40, createMenuPageLink(
        ui::display(i18n::current()->lang, ui::albums[kDramaChapters[album.first].album].id), album.menuPage));
    for (size_t index = album.first; index < album.first + album.count; ++index) {
        const auto& chapter = kDramaChapters[index];
        addMenuAllowed(chapterPage, chapter.action);
        addStorySubmenuItem(chapterPage + 0x40, ui::display(i18n::current()->lang, ui::chapters[index].id), chapter.action);
    }
    appendSubmenuReturn(chapterPage);
    pushMenuItem(pages, chapterPage);
}

void appendDramaMenu(void* pages, void* root, BYTE* albumPage) {
    for (const auto& album : kDramaAlbums)
        appendDramaAlbumSubmenu(pages, root, albumPage, album);
    appendDramaAlbumSubmenu(pages, root, albumPage, kRadioAlbum);
    appendSubmenuReturn(albumPage);
    pushMenuItem(pages, albumPage);
}

void __stdcall appendStorySubmenuPage(void* pagesVec, void* menuRoot) {
    const auto s = i18n::current();
    void** pages = *reinterpret_cast<void***>(pagesVec);
    if (!pages || !s->catalog) return;
    auto* page = createSubmenu(menuRoot, pages[0], "MENU_STORY");
    if (!page) return;

    addMenuAllowed(page, "ARCADE_REACT");
    addMenuAllowed(page, "ARCADE_MBAC");
    addMenuAllowed(page, "ARCADE_MODE");

    void* itemsVec = page + 0x40;
    if (hasAsset(s,"common/vn/nodes.json") && hasLocalized(s,"vn/story.json")) {
        addMenuAllowed(page, kVnAction);
        addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_MELTYId), kVnAction);
    }
    addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_REACTId), "ARCADE_REACT");
    addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_MBACId), "ARCADE_MBAC");
    if (bossAvailable(s)) {
        addMenuAllowed(page, boss_rush::action);
        addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::ARCADE_BOSS_RUSHId), boss_rush::action);
    }
    addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_AACCId), "ARCADE_MODE");

    BYTE* albumPage = nullptr;
    if (hasLocalized(s,"drama/library.json")) {
        albumPage = createSubmenu(menuRoot, page, kDramaMenuPage);
        if (albumPage) pushMenuItem(itemsVec, createMenuPageLink(ui::display(s->lang,ui::STORY_DRAMAId), kDramaMenuPage));
    }
    if (hasLocalized(s,"heroine12/manifest.json")) {
        addMenuAllowed(page, kHeroine12Action);
        addStorySubmenuItem(itemsVec, ui::display(s->lang,ui::STORY_HEROINE12Id), kHeroine12Action);
    }
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
    if (albumPage) appendDramaMenu(pagesVec, menuRoot, albumPage);
    appendSurvivalSubmenuPage(pagesVec, menuRoot);
    appendTagSubmenuPage(pagesVec, menuRoot);
    appendTeamSubmenuPage(pagesVec, menuRoot);
}

int __stdcall handleStoryDispatchAction() {
    const BYTE* ctx = *reinterpret_cast<const BYTE* const*>(storyCtxGlobalAddr);
    if (!ctx) return 0;
    const BYTE* s = ctx + 0x1C;
    const DWORD len = *reinterpret_cast<const DWORD*>(s + 0x10);
    const DWORD cap = *reinterpret_cast<const DWORD*>(s + 0x14);
    const char* text = cap >= 0x10 ? *reinterpret_cast<const char* const*>(s)
                                   : reinterpret_cast<const char*>(s);
    if (!text) return 0;
    if (isTeamMenuPageActive()) {
        const bool replay = len == 9 && !memcmp(text, "VS_REPLAY", 9);
        if (replay || (len == 10 && !memcmp(text, "TEAM_START", 10))) {
            beginTeamFromMenu(arcadePlayerSide(), replay);
            return 2;
        }
    }
    if (isTeamActive() || isTeamReplayOwned()) abortTeamSession(false);
    if (len == sizeof("TAG_START") - 1 && memcmp(text, "TAG_START", len) == 0) {
        setStoryEdition(0);
        beginTagBattleCss(arcadePlayerSide());
        return 2;
    }
    if (len == 9 && memcmp(text, "VS_REPLAY", 9) == 0 && isTagMenuPageActive()) {
        setStoryEdition(0);
        beginTagReplayBrowser(arcadePlayerSide());
        return 2;
    }
    abortTagSession();
    if (len == sizeof("SURVIVAL_START") - 1 && memcmp(text, "SURVIVAL_START", len) == 0) {
        setStoryEdition(0);
        beginSurvivalCss(arcadePlayerSide());
        return 1;
    }
    if (len == sizeof("SURVIVAL_RANKING") - 1 && memcmp(text, "SURVIVAL_RANKING", len) == 0) {
        setStoryEdition(0);
        beginSurvivalRanking();
        return 2;
    }
    abortSurvivalSession();
    for (size_t i = 0; i < _countof(kDramaChapters); ++i) {
        const auto* action = kDramaChapters[i].action;
        if (len != strlen(action) || memcmp(text, action, len) != 0) continue;
        setStoryEdition(0);
        g_drama.requested = static_cast<int>(i);
        g_drama.waitForRelease = true;
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (len == sizeof(kHeroine12Action) - 1 && memcmp(text, kHeroine12Action, len) == 0) {
        setStoryEdition(0);
        g_heroine12.active.store(true, std::memory_order_release);
        g_heroine12.openRequested = true;
        g_heroine12.waitForRelease = true;
        g_heroine12.resetInput();
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (len == sizeof(kVnAction) - 1 && memcmp(text, kVnAction, len) == 0) {
        setStoryEdition(0);
        g_vn.menuPaused = g_vn.openRequested = true;
        g_vn.waitForPadRelease = true;
        g_vn.resetInput();
        // The caller disposes its menu context; let its normal initialization run on return.
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (len == 11 && memcmp(text, "ARCADE_MODE", 11) == 0) {
        setStoryEdition(0);
        return 1;
    }
    if (len == 11 && memcmp(text, "ARCADE_MBAC", 11) == 0) {
        setStoryEdition(1);
        return 1;
    }
    if (len == sizeof(boss_rush::action) - 1 && memcmp(text, boss_rush::action, len) == 0) {
        setStoryEdition(boss_rush::edition);
        beginBossSelection();
        return 1;
    }
    if (len == 12 && memcmp(text, "ARCADE_REACT", 12) == 0) {
        setStoryEdition(2);
        return 1;
    }
    // Reset edition whenever entering a non-Arcade mode (VS, Training, Network, Replay, etc.)
    // so g_storyEdition never leaks into non-Story screens.
    const char* const nonArcadeModes[] = {
        "VS_PLAYER", "VS_CPU", "VS_CvC", "VS_CvC_Auto", "VS_TEAM", "VS_REPLAY", "TRAINING_MODE", "TRAINING",
        "NETWORK_MODE", "REPLAY", "TIME_ATTACK", "SCORE_ATTACK", "SURVIVAL",
    };
    for (const char* m : nonArcadeModes) {
        const size_t mlen = strlen(m);
        if (len == mlen && memcmp(text, m, mlen) == 0) {
            setStoryEdition(0);
            const std::string_view action(m);
            if (action == "VS_PLAYER") g_localBossOwner = LocalBossOwner::Player;
            else if (action == "VS_CPU") g_localBossOwner = LocalBossOwner::Cpu;
            else if (action == "VS_CvC") g_localBossOwner = LocalBossOwner::CpuPair;
            else if (action == "TRAINING_MODE" || action == "TRAINING") g_localBossOwner = LocalBossOwner::Training;
            else if (action == "VS_REPLAY" || action == "REPLAY") g_localBossOwner = LocalBossOwner::Replay;
            vsSelected = !strcmp(m, "VS_PLAYER") || !strcmp(m, "VS_CPU") || !strcmp(m, "VS_CvC") ||
                         !strcmp(m, "VS_CvC_Auto") || !strcmp(m, "VS_TEAM") || !strcmp(m, "NETWORK_MODE");
            break;
        }
    }
    return 0;
}

void __stdcall launchStoryArcade(DWORD side) {
    const auto launch = reinterpret_cast<void (__stdcall*)(DWORD)>(gameImage + kArcadeMenuLaunch);
    auto* settings = *reinterpret_cast<BYTE**>(gameImage + 0x1BB170);
    const bool needStoryOn = (g_storyEdition == boss_rush::edition) || isSurvivalActive();
    if (isSurvivalActive()) setSurvivalCssSide(side);
    if (!needStoryOn || !settings) {
        launch(side);
        return;
    }
    // Boss Rush and Survival CSS need the story-capable 1P arcade state even when Story is off.
    auto& storyOff = *reinterpret_cast<DWORD*>(settings + 0x14C);
    const auto previous = storyOff;
    storyOff = 0;
    launch(side);
    storyOff = previous;
}

void initPrebattleRound() noexcept;
void preparePrebattleLoad() noexcept;
void prebattleDescriptor(void* loader, DWORD side, const DWORD* partner) noexcept;
void prebattleCpf(DWORD slot) noexcept;
void commitPrebattlePlayback() noexcept;
void loadPrebattleReplay(const char* path, const tag::TagReplayFooter* meta) noexcept;
struct ReplayFileStamp {
    BY_HANDLE_FILE_INFORMATION info{};
    bool valid = false, missing = false;
    explicit ReplayFileStamp(const char* path) noexcept;
    bool changed(const BY_HANDLE_FILE_INFORMATION& now) const noexcept;
};
void savePrebattleReplay(const char* path, const ReplayFileStamp& before, IntroMode mode) noexcept;
#include "runtime_survival.h"
#include "runtime_tag.h"
#include "runtime_team.h"

// Reuse the HUD's GDI and managed D3D9 upload path for the two TAG words.
// Keep the handle addresses stable for the host's deferred quad queue.
struct TagBindSprite {
    TeamHudState::Plate plate{TeamHudState::Scene::Battle, false};
    TeamSpriteHandle* handle = &plate.sprite;
    i18n::SpritePlacement placement{};

    bool prepare(IDirect3DDevice9* device, AppLang lang, bool pad) {
        if (plate.sprite.tex) {
            if (plate.device == device) return true;
            plate.releaseTexture();
        }
        using namespace team_hud_detail;
        const auto word = i18n::wideText(tagBindWord(lang, pad), -1, CP_UTF8);
        plate.width = 128;
        // Measure the full GDI line (including external leading) on a taller
        // canvas, then center the actual ink in the 48-texel menu cell.
        plate.height = 32;
        constexpr int cellHeight = 48;
        NameDc dc;
        if (word.empty() || !dc.init(plate)) return false;
        Ink ink{};
        for (int size = 36; size >= 24; --size) {
            NameDc::Font font(dc, lang, size);
            if (!font.ok() || !dc.scan(word, ink)) return false;
            if (ink.w && ink.w + 2 * Plate::inset <= dc.width &&
                ink.h + 2 * Plate::inset <= cellHeight) break;
            ink = {};
        }
        if (!ink.w) return false;
        plate.pixels.assign(dc.width * dc.height, 0);
        dc.paint(ink, plate, (dc.height - ink.h) / 2, plate.pixels.data());
        for (auto& pixel : plate.pixels) pixel = (pixel << 24) | 0x00FFFFFFu;
        const bool uploaded = upload(plate, device);
        std::vector<uint32_t>{}.swap(plate.pixels);
        if (!uploaded) return false;
        plate.device = device;
        const int width = ink.w + 2 * Plate::inset;
        placement = {0, 0, (dc.height - cellHeight) / 2, width, cellHeight, 0, (width + 2) / 3};
        return true;
    }
};
TagBindSprite tagBindSprites[std::size(i18n::locales)][2];
void releaseTagBindSprites() noexcept {
    for (auto& language : tagBindSprites)
        for (auto& word : language) word.plate.releaseTexture();
}
i18n::LabelResult resolveTagBindSprite(AppLang lang, bool pad) noexcept {
    using namespace i18n;
    constexpr LabelResult missing{LabelKind::Missing, nullptr};
    if (static_cast<unsigned>(lang) >= std::size(tagBindSprites)) return missing;
    try {
        // Never wait for Reset or a locale switch while resolving a menu label.
        std::unique_lock<std::mutex> lock(localeDeviceMutex, std::try_to_lock);
        if (!lock || !fontsLive || deviceLost) return missing;
        auto& word = tagBindSprites[int(lang)][int(pad)];
        auto* device = teamHudDevice();
        if (device && word.prepare(device, lang, pad))
            return {LabelKind::SpritePlacement, nullptr, &word.placement, &word.handle};
    } catch (...) { report("TAG binding sprite unavailable"); }
    return missing;
}

__declspec(naked) void storyRootItemHook() {
    __asm {
        call createStoryRootButton
        mov dword ptr [ebp - 190h], eax
        add ebx, 40h
        lea eax, [ebp - 190h]
        push eax
        mov ecx, ebx
        call dword ptr [storyVecPushAddr]
        push ebx
        call pushSurvivalRootButton
        mov byte ptr [ebp - 4], 1
        jmp dword ptr [storyRootResume]
    }
}

__declspec(naked) void storySubmenuPageHook() {
    __asm {
        push esi
        push edi
        call appendStorySubmenuPage
        mov dword ptr [esi + 0D4h], 0
        jmp dword ptr [storyPageResume]
    }
}

__declspec(naked) void storyDispatchHook() {
    __asm {
        call handleStoryDispatchAction
        cmp eax, 2
        je vn_consumed
        test eax, eax
        jz fallback
        push edi
        jmp dword ptr [storyLaunchResume]
    fallback:
        mov eax, dword ptr [storyCtxGlobalAddr]
        mov esi, dword ptr [eax]
        add esi, 1Ch
        jmp dword ptr [storyDispatchResume]
    vn_consumed:
        mov eax, 1
        pop esi
        mov esp, ebp
        pop ebp
        ret
    }
}

inline DWORD& battleWord(DWORD rva) noexcept {
    return *reinterpret_cast<DWORD*>(gameImage + rva);
}

bool offlineBattleContext() noexcept {
    return gameImage && !battleWord(0x1CA98C) && !battleWord(0x3E9C50) &&
        battleWord(0x3E9C4C) != 1 && !g_vn.menuPaused && !g_vn.battleQueued &&
        !g_vn.battle.active() && !isHeroine12Active() && g_drama.requested < 0 &&
        g_drama.playing < 0 && !g_drama.stageLoading;
}

// The game thread owns the decision and the verified playback. A character
// loader receives only a frozen roster and a revocable generation, never the
// live session or a pointer into the replay browser.
struct IntroPlayback {
    prebattle::IntroReplaySidecar record{};
    DWORD first = 0, last = 0, footerCrc = 0;
    bool committed = false;
} g_introPlayback;

struct IntroLoad {
    DWORD generation = 0, mode = 0, recording = 0, cid[4]{};
    uint64_t locale = 0;
    bool tag = false;
} g_introLoad;
SRWLOCK g_introLoadLock = SRWLOCK_INIT;
std::atomic<DWORD> g_introLoading{}, g_introLoaded{};
DWORD g_introLoadSerial = 0;
struct IntroMatch {
    IntroLoad load{};
    DWORD stage = 0, generation = 0, initializing = 0;
    bool consumed = false;
} g_introMatch;
BYTE g_introHot = 0;

void finishPrebattleIntro(bool skipped) noexcept;

void resetPrebattleMatch() noexcept {
    g_introLoading.store(0, std::memory_order_release);
    if (g_prebattle.active) finishPrebattleIntro(true);
    g_prebattle.resetAll();
    g_introMatch = {};
}

void resetPrebattle() noexcept {
    resetPrebattleMatch();
    g_introPlayback = {};
}

bool prebattleRoster(const IntroLoad& load) noexcept {
    for (unsigned slot = 0; slot < (load.tag ? 4u : 2u); ++slot) {
        const auto* cfg = tagSlotCfg(slot);
        if (cfg[2] != load.cid[slot] || cfg[4] != (slot & 1) || cfg[9] != 0 ||
            !tag::isAllowedMoonForChar(cfg[2], cfg[5]) || cfg[1] >= tag::kColorCount) return false;
        if (load.tag) {
            const auto& p = g_tag.session.picks[slot & 1][slot >> 1];
            if (!p.valid || p.charId != cfg[2] || p.color != cfg[1] || p.moon != cfg[5]) return false;
            if (load.recording == 2) {
                const auto& f = g_tag.replay.activeMeta.slots[slot];
                if (f.charId != cfg[2] || f.moon != cfg[5] || f.color != cfg[1] || f.isCpu != cfg[0]) return false;
            }
        } else if (load.recording == 2) {
            const auto* h = reinterpret_cast<const DWORD*>(gameImage + 0x3E9BDC) + slot * 4;
            if (cfg[0] != h[0] || cfg[2] != h[1] || cfg[5] != h[2] || cfg[1] != h[3]) return false;
        }
    }
    return true;
}

bool authorizedPrebattle(const IntroLoad& load, bool loading) noexcept {
    using Owner = prebattle::IntroOwner;
    const DWORD screen = battleWord(kVnCurrentScreen);
    if (screen != (loading ? 8u : 1u) || load.mode != battleWord(0x1CA794) ||
        load.recording != battleWord(0x3E9B94) || load.tag != isTagBattleActive() ||
        isTagActive() != load.tag || !prebattleRoster(load)) return false;
    prebattle::IntroModeContext ctx{};
    ctx.mode = load.mode;
    ctx.recording = load.recording;
    ctx.storyEdition = static_cast<uint32_t>(g_storyEdition);
    ctx.storyOffFlag = gameImage[0x1C444E];
    ctx.autoCvcFlag = battleWord(0x1BF840);
    // The old round counter is live until 4737F0, after the worker has joined.
    ctx.roundIndex = loading ? 0u : battleWord(0x1BC324);
    ctx.tag = load.tag;
    ctx.survival = isSurvivalActive();
    ctx.team = isTeamActive() || isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire);
    ctx.net = !offlineBattleContext();
    ctx.arcade = isArcadeMode();
    ctx.bossRush = inBossRush();
    ctx.vn = g_vn.menuPaused || g_vn.battleQueued || g_vn.battle.active();
    ctx.drama = g_drama.requested >= 0 || g_drama.stageLoading || g_drama.playing >= 0;
    ctx.heroine12 = isHeroine12Active();
    ctx.replayBrowser = g_tag.replay.browserOwned && !g_tag.replay.playbackOwned;
    prebattle::IntroReplayBinding replayBinding{};
    const auto owner = g_localBossOwner.load();
    if (ctx.recording == 2) {
        const auto& p = g_introPlayback;
        if (!p.committed || p.first != battleWord(0x3E9BFC) || p.last != battleWord(0x3E9C00) ||
            ctx.tag != g_tag.replay.playbackOwned ||
            (ctx.tag ? !g_tag.replay.hasLoadedMeta || p.footerCrc != g_tag.replay.activeMeta.crc32
                     : owner != LocalBossOwner::Replay)) return false;
        ctx.owner = Owner::Replay;
        replayBinding = {&p.record, p.record.replayFileSize, p.record.nativePayloadCrc32,
                         load.cid[0], load.cid[1], battleWord(0x3E9BC8)};
    } else {
        if (g_tag.replay.playbackOwned || g_introPlayback.record.magic) return false;
        if (ctx.tag) ctx.owner = Owner::TagBattle;
        else if (owner == LocalBossOwner::Player) ctx.owner = Owner::Player;
        else if (owner == LocalBossOwner::Cpu) ctx.owner = Owner::Cpu;
        else if (owner == LocalBossOwner::CpuPair) ctx.owner = Owner::CpuPair;
    }
    return prebattle::isAuthorizedIntroMode(ctx, replayBinding);
}

IntroLoad currentPrebattleLoad() noexcept {
    IntroLoad load{};
    load.mode = battleWord(0x1CA794);
    load.recording = battleWord(0x3E9B94);
    load.tag = isTagBattleActive();
    for (unsigned i = 0; i < (load.tag ? 4u : 2u); ++i) load.cid[i] = tagSlotCfg(i)[2];
    load.locale = i18n::active()->epoch;
    return load;
}

// 49CE10 serializes the 5C-byte header, then 49DFE4 writes the round count.
// Compare the actual file with the controller, including the ordered fighters.
bool prebattleReplayHeader(const prebattle::detail::ReplayInput& file, DWORD stage, DWORD left, DWORD right) noexcept {
    DWORD header[24]{};
    const DWORD first = battleWord(0x3E9BFC), last = battleWord(0x3E9C00);
    if (!first || last <= first || file.size() <= sizeof(header) || !file.read(header, sizeof(header)) ||
        std::memcmp(header, "MBAAReplayFile", sizeof("MBAAReplayFile")) || header[4] != 0xC0000004u ||
        header[10] != stage || header[16] != left || header[20] != right ||
        std::memcmp(header + 10, gameImage + 0x3E9BC8, 0x34) ||
        uint64_t(header[23]) * 0x138 != last - first) return false;
    for (const auto i : {15, 19})
        if (header[i] > 1 || !tag::isAllowedMoonForChar(header[i + 1], header[i + 2]) ||
            header[i + 3] >= tag::kColorCount) return false;
    return true;
}

ReplayFileStamp::ReplayFileStamp(const char* path) noexcept {
    if (!path || !*path) return;
    const prebattle::detail::ReplayInput file(path);
    if (file.handle == INVALID_HANDLE_VALUE) missing = GetLastError() == ERROR_FILE_NOT_FOUND;
    else valid = GetFileInformationByHandle(file.handle, &info) != FALSE;
}

bool ReplayFileStamp::changed(const BY_HANDLE_FILE_INFORMATION& now) const noexcept {
    return missing || (valid && (info.dwVolumeSerialNumber != now.dwVolumeSerialNumber ||
        info.nFileIndexLow != now.nFileIndexLow || info.nFileIndexHigh != now.nFileIndexHigh ||
        info.nFileSizeLow != now.nFileSizeLow || info.nFileSizeHigh != now.nFileSizeHigh ||
        CompareFileTime(&info.ftLastWriteTime, &now.ftLastWriteTime) != 0));
}

void savePrebattleReplay(const char* path, const ReplayFileStamp& before, IntroMode mode) noexcept {
    const auto& r = g_prebattle.lastMatchRecord;
    const auto& m = g_introMatch;
    if (!path || !g_prebattle.hasLastMatchRecord || !m.generation || m.generation != g_prebattle.matchGeneration ||
        m.load.recording != 1 || m.load.tag != (mode == IntroMode::TagLocal) || m.load.tag != isTagBattleActive() ||
        r.modeKind != static_cast<BYTE>(mode) || r.stageId != m.stage || r.stageId != battleWord(kLoadedStage) ||
        r.p1StarterCid != m.load.cid[0] || r.p2StarterCid != m.load.cid[1] ||
        !offlineBattleContext() || isTeamActive() || isSurvivalActive() || g_storyEdition ||
        g_tag.replay.playbackOwned || battleWord(0x3E9B94) != 1 || gameImage[0x1C444E]) return;
    const prebattle::detail::ReplayInput file(path);
    BY_HANDLE_FILE_INFORMATION now{};
    if (!GetFileInformationByHandle(file.handle, &now) || !before.changed(now) ||
        !prebattleReplayHeader(file, r.stageId, r.p1StarterCid, r.p2StarterCid)) return;
    if (m.load.tag) {
        tag::TagReplayFooter footer{};
        if (!readTagReplay(path, footer) || footer.stageId != m.stage) return;
        for (unsigned i = 0; i < 4; ++i)
            if (footer.slots[i].charId != m.load.cid[i]) return;
    }
    // The read handle pins the completed native bytes (including MBTG) until publication.
    if (!prebattle::writeSidecarForReplay(path, r)) {
        DeleteFileA(prebattle::sidecarPathForReplay(path).c_str());
        logLine("Intro replay sidecar unavailable\r\n");
    }
}

void loadPrebattleReplay(const char* path, const tag::TagReplayFooter* meta) noexcept {
    if (!path || isTeamReplayOwned()) return;
    const auto expectedMode = meta ? IntroMode::TagLocal : IntroMode::VsLocal;
    const DWORD p1Cid = meta ? meta->slots[0].charId : battleWord(0x3E9BE0);
    const DWORD p2Cid = meta ? meta->slots[1].charId : battleWord(0x3E9BF0);
    const prebattle::detail::ReplayInput file(path);
    prebattle::IntroReplaySidecar sidecar{};
    if (!prebattleReplayHeader(file, battleWord(0x3E9BC8), p1Cid, p2Cid) ||
        !prebattle::readAndVerifySidecarForReplay(path, expectedMode, p1Cid, p2Cid, sidecar) ||
        !sidecar.introSubSeed || sidecar.stageId != battleWord(0x3E9BC8)) return;
    if (meta) {
        tag::TagReplayFooter disk{};
        if (!readTagReplay(path, disk) || std::memcmp(meta, &disk, sizeof(disk))) return;
    }
    g_introPlayback = {sidecar, battleWord(0x3E9BFC), battleWord(0x3E9C00), meta ? meta->crc32 : 0u, false};
}

// 4943AC retries the existing replay without another file read.
void commitPrebattlePlayback() noexcept {
    resetPrebattleMatch();
    if (!g_introPlayback.record.magic) return;
    g_introPlayback.committed = true;
    if (!authorizedPrebattle(currentPrebattleLoad(), true)) g_introPlayback = {};
}


// 4918E6 calls the existing rule wrapper on the game thread before creating
// the worker. 47A44B calls it again on screen 1 and must not issue a new ticket.
void preparePrebattleLoad() noexcept {
    if (battleWord(kVnCurrentScreen) != 8) return;
    if (battleWord(0x3E9B94) == 2) resetPrebattleMatch();
    else resetPrebattle();
    auto load = currentPrebattleLoad();
    if (!authorizedPrebattle(load, true) ||
        !prebattle::listMatchIntros(load.tag ? IntroMode::TagLocal : IntroMode::VsLocal,
                                   load.cid[0], load.cid[1]).count) return;
    if (!++g_introLoadSerial) ++g_introLoadSerial;
    load.generation = g_introLoadSerial;
    AcquireSRWLockExclusive(&g_introLoadLock);
    g_introLoad = load;
    ReleaseSRWLockExclusive(&g_introLoadLock);
    g_introLoading.store(load.generation, std::memory_order_release);
}

struct IntroWorker {
    IntroLoad load{};
    DWORD stage = 0, nextSlot = 0, depth = 0;
    bool described = false, cpf = false;
};
thread_local IntroWorker g_introWorker;

bool prebattleWorkerValid() noexcept {
    const auto& w = g_introWorker;
    const auto& l = w.load;
    return l.generation && l.generation == g_introLoading.load(std::memory_order_acquire) &&
        battleWord(kVnCurrentScreen) == 8 && battleWord(0x1CA794) == l.mode &&
        battleWord(0x3E9B94) == l.recording && !battleWord(0x1CA98C) && !battleWord(0x3E9C50) &&
        battleWord(0x3E9C4C) != 1 && !gameImage[0x1C444E] && !battleWord(0x1BF840) &&
        !battleWord(0x1B57E4) && battleWord(kLoadedStage) == w.stage &&
        (l.recording != 2 || w.stage == battleWord(0x3E9BC8)) &&
        tagSlotCfg(0)[2] == l.cid[0] && tagSlotCfg(1)[2] == l.cid[1];
}

void prebattleDescriptor(void* loader, DWORD side, const DWORD* partner) noexcept {
    auto& w = g_introWorker;
    if (!side) {
        w = {};
        if (!g_introLoading.load(std::memory_order_acquire)) return;
        AcquireSRWLockShared(&g_introLoadLock);
        w.load = g_introLoad;
        ReleaseSRWLockShared(&g_introLoadLock);
        w.stage = battleWord(kLoadedStage);
    }
    if (!w.load.generation) return;
    // File1 is two 2C-byte descriptors before File2 in the array at 4A0176.
    if (side >= 2 || loader != gameImage + 0x1B57DC || !partner || !prebattleWorkerValid() || w.stage >= 99) {
        w = {};
        return;
    }
    const auto* main = partner - 22;
    const auto cid = w.load.cid[side];
    if (main[2] != cid || main[3] || main[4] != side || main[9] ||
        (w.load.tag && (partner[2] != w.load.cid[side + 2] || partner[3] || partner[4] != side)) ||
        (!w.load.tag && (cid == 34 || cid == 35) && (partner[2] != cid || partner[3] != 1))) {
        w = {};
        return;
    }
    w.described = side == 1;
}

// Character tables are read in slot order before CPF. Never authorize
// a reserve with the same CID as a starter or a File2 partner's solo list.
void prebattleCpf(DWORD slot) noexcept {
    auto& w = g_introWorker;
    if (!w.load.generation || slot >= 2) return;
    if (!w.described || !prebattleWorkerValid() || slot != w.nextSlot ||
        tagFighterBody(slot)[0] != slot || tagFighterBody(slot)[1] != w.load.cid[slot]) {
        w = {};
        return;
    }
    w.cpf = true;
}

int __stdcall enterPrebattleSound(DWORD slot, DWORD cid, DWORD fileIndex) noexcept {
    auto& w = g_introWorker;
    if (!w.load.generation) return 0;
    if (w.depth) { ++w.depth; return 1; } // Nested scopes cannot inherit an outer bank.
    if (!prebattleWorkerValid() || !w.cpf || slot != w.nextSlot || slot >= 2 || fileIndex ||
        cid != w.load.cid[slot]) {
        w = {};
        return 0;
    }
    w.depth = 1;
    return 1;
}

void __cdecl leavePrebattleSound() noexcept {
    auto& w = g_introWorker;
    if (!w.depth || --w.depth) return;
    w.cpf = false;
    if (++w.nextSlot == 2) {
        if (prebattleWorkerValid()) g_introLoaded.store(w.load.generation, std::memory_order_release);
        w = {};
    }
}

bool isAuthorizedPrebattleAssetRoute() noexcept {
    const auto& w = g_introWorker;
    return w.described && w.nextSlot < 2 && w.depth <= 1 && prebattleWorkerValid();
}

bool prebattleAssetForSlot(std::string_view path) noexcept {
    const auto& w = g_introWorker;
    const auto cid = w.load.cid[w.nextSlot];
    if (!w.depth) return !w.cpf && ((cid == 8 && path == "data/miyako.ha6") ||
                                   (cid == 14 && path == "data/m_hisui.ha6"));
    // Only stems with a private SeList. The manifest is the final allowlist.
    const char* stem = nullptr;
    switch (cid) {
    case 1: stem = "arc"; break;
    case 2: stem = "ciel"; break;
    case 3: stem = "akiha"; break;
    case 5: stem = "hisui"; break;
    case 6: stem = "kohaku"; break;
    case 7: stem = "shiki"; break;
    case 8: stem = "miyako"; break;
    case 13: stem = "akaakiha"; break;
    case 14: stem = "m_hisui"; break;
    case 16: stem = "g_akiha"; break;
    case 34: stem = "m_hisui_m"; break;
    default: return false;
    }
    if (path.substr(0, 5) == "data/") {
        const auto len = std::strlen(stem);
        return path.substr(5, len) == stem && path.substr(5 + len) == "_selist.txt";
    }
    constexpr std::string_view prefix = "se/battle_se/pb_";
    if (path.substr(0, prefix.size()) != prefix) return false;
    const auto key = path.substr(prefix.size());
    return cid == 16 ? (key == "gakiha95.wav" || key == "gakiha95.ogg") :
           key.substr(0, std::strlen(stem)) == stem;
}

void completePrebattleLoad() noexcept {
    const DWORD generation = g_introLoading.exchange(0, std::memory_order_acq_rel);
    if (!generation || generation != g_introLoaded.load(std::memory_order_acquire) ||
        generation != g_introLoad.generation || !authorizedPrebattle(g_introLoad, true) ||
        battleWord(0x1BC324) || battleWord(kLoadedStage) >= 99 ||
        battleWord(kLoadedStage) != battleWord(0x3E9BC8) || i18n::active()->epoch != g_introLoad.locale) {
        resetPrebattle();
        return;
    }
    g_introMatch.load = g_introLoad;
    g_introMatch.stage = battleWord(kLoadedStage);
}


// Boss Rush owns the normal eight rows. The native challenger reuses row 7.
// Validate the player, edition and route before and after the native handoff.
using RushPhase = boss_rush::Phase;
constexpr DWORD kRushIntrusion = 0x120C / 4;
constexpr DWORD kRushActor = 0x1230 / 4;
constexpr DWORD kRushGameOver = 0x092B60;
constexpr DWORD kIntroSetPattern = 0x0B6700;
constexpr DWORD kIntroSetFrame = 0x0B6890;
DWORD g_previousRushRounds = 0;
bool g_ownsRushRounds = false;

bool localRushSide(unsigned side) noexcept {
    return side < 2 && inBossRush() && offlineBattleContext() &&
        gameImage[kVnMenuInitFlag + 1] == side && battleWord(0x1CA794) == 0x10 &&
        !battleWord(0x3E9B94) && !isTeamReplayOwned() && !g_tag.replay.browserOwned &&
        !g_tag.replay.playbackOwned && !g_resetArcadeRouteOnNextSelect;
}

bool retailRushRoute(unsigned side, unsigned actor) noexcept {
    const auto* r = arcadeRoute(side);
    if (r[1] != boss_rush::retailRouteCount || r[2] || r[kRushActor] != actor) return false;
    constexpr DWORD ids[] = {59, 58, 73, 72, 85, 32, 53, 16};
    constexpr DWORD stages[] = {9, 9, 22, 22, 44, 44, 44, 58};
    for (unsigned i = 0; i < _countof(ids); ++i) {
        const DWORD* row = r + 3 + 9*i;
        const DWORD script = actor == boss_rush::shikiId && (!(i & 1u) || i == 7) ? 0 : ~0u;
        if (row[0] != ids[i] || row[4] != stages[i] || row[5] || row[6] || row[7] != script) return false;
    }
    return true;
}

bool ownsRushRun() noexcept {
    const auto side = g_bossRush.side;
    return g_bossRush.generation && localRushSide(side) && arcadeFighter(side)[2] == g_bossRush.playerActor &&
        retailRushRoute(side, g_bossRush.playerActor);
}

DWORD& rushIntrusion(unsigned side) noexcept {
    return battleWord(kArcadeRouteOffset + kArcadeRouteStride * side + 0x120C);
}

int& rushHpCeiling() noexcept { return *reinterpret_cast<int*>(gameImage + 0x1C5108); }

void resetBossRush() noexcept {
    if (g_bossRush.phase == RushPhase::Idle) return;
    if (gameImage) {
        g_bossRush.restoreHpCeiling(rushHpCeiling());
        if (g_ownsRushRounds && battleWord(0x1BEF6C) == 2) battleWord(0x1BEF6C) = g_previousRushRounds;
        if (g_bossOwnsIntrusion && retailRushRoute(g_bossRush.side, g_bossRush.playerActor) &&
            rushIntrusion(g_bossRush.side) == 1) rushIntrusion(g_bossRush.side) = 0;
    }
    g_ownsRushRounds = g_bossOwnsIntrusion = g_bossAbortPending = false;
    g_bossIntro.reset();
    g_bossRush.reset();
}

void beginBossSelection() {
    boss_rush::ProgressStatus status;
    const auto saved = boss_rush::loadProgress(modDirectory, status);
    if (status == boss_rush::ProgressStatus::Malformed || status == boss_rush::ProgressStatus::IoError)
        logLine("Boss Rush: cannot read progress; preserving existing save\r\n");
    g_bossProgress = boss_rush::promoteProgress(g_bossProgress, saved);
    g_bossRush.beginSelection();
}

void bindBossSelection() noexcept {
    const unsigned side = gameImage[kVnMenuInitFlag + 1];
    if (!localRushSide(side)) return;
    const unsigned actor = arcadeFighter(side)[2];
    if (arcadeFighter(side)[0] || !retailRushRoute(side, actor) ||
        arcadeRoute(side)[0] >= boss_rush::retailRouteCount) {
        g_bossAbortPending = true;
        return;
    }
    // Native Continue can rebuild the table, including after choosing a different
    // actor. The accepted Continue is still a miss for this entire run.
    const bool retry = g_bossRush.regularMatchActive();
    if (retry && actor == g_bossRush.playerActor && side == g_bossRush.side) return;
    if (retry) {
        resetBossRush();
        g_bossRush.beginSelection();
    }
    if (g_bossRush.phase == RushPhase::Selecting && g_bossRush.beginRun(side, actor, g_bossProgress) && retry)
        g_bossRush.onContinueAccepted();
}

bool earthEncounter() noexcept {
    if (!g_bossOwnsIntrusion || !ownsRushRun()) return false;
    const DWORD* r = arcadeRoute(g_bossRush.side);
    const auto* cpu = arcadeFighter(g_bossRush.side ^ 1u);
    // usesBArcCpu is the encounter latch in BossRushRun. The Steam registry
    // must keep P_ARC + P_ARC_D together, including their own CPFs and SE lists.
    return r[0] == boss_rush::gAkihaRouteIndex && r[kRushIntrusion] == 1 &&
        g_bossRush.usesBArcCpu(g_bossRush.side ^ 1u, cpu[2]) && cpu[0] == 1 && !cpu[1] &&
        cpu[5] == boss_rush::archetypeEarthStyle && battleWord(kLoadedStage) == boss_rush::archetypeEarthStage &&
        gameImage[kStageMusic] == boss_rush::archetypeEarthBgm;
}

void checkBossStage() noexcept {
    if (g_bossRush.phase == RushPhase::RequestedEarth && !earthEncounter()) {
        logLine("Boss Rush: native challenger selection failed validation\r\n");
        g_bossAbortPending = true;
    }
}

bool earthResourcesReady() noexcept {
    constexpr DWORD type9 = 0x3D4E00 + boss_rush::archetypeEarthStyle * 0xA4;
    if (battleWord(type9 + 4) != 30000) return false;
    for (const DWORD cue : {18u, 81u, 83u}) {
        const BYTE* row = gameImage + kBgmTable + cue * 0x30;
        char stem[16]{};
        sprintf_s(stem, "bgmme%lu", cue);
        if (!*reinterpret_cast<const DWORD*>(row) || _strnicmp(reinterpret_cast<const char*>(row+16),
                                                               stem, strlen(stem) + 1)) return false;
    }
    // Same pack manager and override precedence as the native project probe.
    for (const char* path : {
        ".\\data\\p_arc_9.txt", ".\\data\\p_arc_9_c.txt", ".\\data\\p_arc.ha6",
        ".\\data\\p_arc_0.ha6", ".\\data\\p_arc_9.ha6", ".\\data\\p_arc.cg",
        ".\\data\\p_arc.pat", ".\\data\\p_arc.pal", ".\\data\\p_arc_9.cpf",
        ".\\data\\p_arc_d_9.txt", ".\\data\\p_arc_d_9_c.txt", ".\\data\\p_arc_d.ha6",
        ".\\data\\p_arc_d.cg", ".\\data\\p_arc_d.pal", ".\\data\\p_arc_d.cpf",
        ".\\bg\\bg18.dat", ".\\bgm\\bgmme18.ogg", ".\\bgm\\bgmme81.ogg", ".\\bgm\\bgmme83.ogg"}) {
        if (!i18n::packFindTexHook(gameImage + 0x3D5EA4, nullptr, path)) {
            logLine("Boss Rush: missing challenger dependency, using ordinary clear\r\n");
            return false;
        }
    }
    return true;
}

void captureBossResult(unsigned winner, int result) noexcept {
    if (!ownsRushRun() || battleWord(kVnCurrentScreen) != 1) return;
    g_bossRush.onRoundResult(winner, result, g_bossRoundStamp);
}

int requestBossIntrusion() {
    if (!g_bossRush.regularMatchActive() || !ownsRushRun()) return 0;
    const unsigned side = g_bossRush.side;
    const auto* r = arcadeRoute(side);
    const auto* score = reinterpret_cast<const DWORD*>(gameImage + 0x1C07A8 + side * 0x30);
    boss_rush::IntrusionQuery q{};
    q.inBossRush = true;
    q.alreadyIntruded = g_bossOwnsIntrusion;
    q.routeIndex = r[0];
    q.routeCount = r[1];
    q.exFlag = r[2] != 0;
    q.actor = arcadeFighter(side)[2];
    q.missed = g_bossRush.missed;
    q.terminalHumanWin = g_bossRush.roundTerminal && g_bossRush.lastOutcome == boss_rush::Outcome::HumanWin &&
        g_bossRush.resultStamp == g_bossRoundStamp && gameImage[kVnBattleWinner] == side;
    q.scoreReachedTarget = score[1] != 0 && score[0] >= score[1];
    q.exitingOrReselecting = battleWord(kVnCurrentScreen) != 1 || g_bossAbortPending;
    q.nativeIntrusionFlag = r[kRushIntrusion];
    if (boss_rush::isRegularClear(q) && arcadeFighter(side ^ 1u)[2] == boss_rush::gAkihaId)
        q.resourcesReady = earthResourcesReady();
    if (!g_bossRush.tryRequestEarth(q, g_bossRoundStamp)) return 0;
    g_bossOwnsIntrusion = true;
    rushIntrusion(side) = 1;
    return 1; // C9 -> stock challenger controller -> screen 8 with index still 7.
}

void commitBossResult(DWORD screen) noexcept {
    if (!ownsRushRun()) return;
    if (g_bossRush.phase == RushPhase::FightingEarth && screen == 5 &&
        (!earthEncounter() || !g_bossRush.roundTerminal || g_bossRush.resultStamp != g_bossRoundStamp)) {
        g_bossAbortPending = true;
        return;
    }
    if (g_bossRush.onMatchCommitted(screen)) {
        g_bossIntro.reset();
        g_bossRush.restoreHpCeiling(rushHpCeiling());
    }
}

void applyBossRoundRules() noexcept {
    if (!ownsRushRun()) return;
    auto& rounds = battleWord(0x1BEF6C);
    if (!g_ownsRushRounds || rounds != 2) g_previousRushRounds = rounds;
    g_ownsRushRounds = true;
    rounds = 2;
}

void __cdecl initLocalMatch() {
    applyBossRoundRules();
    tagInitMatchHook();
    completePrebattleLoad();
}

void __cdecl initLocalRound() {
    if (!ownsRushRun()) return survivalRoundInitHook();
    g_bossIntro.reset();
    ++g_bossRoundStamp;
    const bool earth = earthEncounter();
    if (earth) {
        if (g_bossRush.phase == RushPhase::RequestedEarth) g_bossRush.onEarthBattleEntered();
        g_bossRush.applyEarthHpCeiling(rushHpCeiling());
    }
    g_bossRush.onRoundStarted();
    survivalRoundInitHook();
    if (!earth) return;
    const BYTE* body = tagFighterBody(g_bossRush.side ^ 1u);
    if (!body[-4] || body[1] != boss_rush::archetypeEarthId ||
        *reinterpret_cast<const WORD*>(body+8) != boss_rush::archetypeEarthStyle) {
        g_bossAbortPending = true;
        return;
    }
    // The ordinary round initializer seeds 100% on round 1 and carries meter
    // thereafter. Both HP colors and the HUD use the saved global ceiling.
    if (!battleWord(0x1BC324)) {
        for (unsigned slot = 0; slot < 4; ++slot) {
            BYTE* b = tagFighterBody(slot);
            if (!b[-4]) continue;
            *reinterpret_cast<int*>(b + 0xB8) = *reinterpret_cast<int*>(b + 0xBC) = boss_rush::archetypeEarthHp;
            *reinterpret_cast<int*>(b + 0xDC) = 10000;
        }
    }
}

void __fastcall rushParticipation(DWORD actor, DWORD style) {
    if (!earthEncounter()) reinterpret_cast<void(__fastcall*)(DWORD,DWORD)>(gameImage + 0x029310)(actor, style);
}

void __fastcall rushStageVisit(DWORD stage) {
    if (!earthEncounter()) reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0293F0)(stage);
}

int __cdecl rushEventCheck() {
    return earthEncounter() ? 0 : reinterpret_cast<int(__cdecl*)()>(gameImage + 0x09F630)();
}

void __fastcall rushContinue(void* demo, void*, DWORD* finished) {
    if (battleWord(0x3B47A4) && ownsRushRun()) {
        g_bossRush.onContinueAccepted();
        g_bossIntro.reset();
    }
    reinterpret_cast<void(__thiscall*)(void*, DWORD*)>(gameImage + 0x093E20)(demo, finished);
}

// This replaces the existing 0CFCC4 call target, with no additional detour.
const bool* const rushBypass = &g_bossRush.damageBypassActive;
__declspec(naked) void localDamageScaleMode() {
    __asm {
        cmp dword ptr [g_survivalBattleFlag], 0
        jne original
        mov eax, dword ptr [rushBypass]
        cmp byte ptr [eax], 0
        je original
        xor eax, eax
        ret
    original:
        jmp survivalDamageScaleModeHook
    }
}

void queueBossGameOver() noexcept {
    // The dialogue caller will release its own resources. Enter CWinDemo on
    // the next dispatch so its normal constructor and cleanup both run.
    battleWord(kVnCurrentScreen) = 5;
    gameImage[kVnMenuInitFlag] = 1;
}

void __fastcall setupLocalWinDemo(void* demo) {
    if (!g_bossRush.forceGameOver || battleWord(kVnCurrentScreen) != 5 ||
        !ownsRushRun() || !g_bossRush.consumeGameOver()) return survivalWinDemoSetupHook(demo);
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kRushGameOver)(demo);
    // 4921AB zeroed these pending Arcade accounting fields before dispatch.
    std::fill_n(reinterpret_cast<DWORD*>(gameImage + 0x3E9F04), 5, 0u);
    gameImage[kVnBattleWinner] = 0xFF; // skip 4922F6, including win voices and Continue
    if (g_bossOwnsIntrusion && rushIntrusion(g_bossRush.side) == 1) {
        rushIntrusion(g_bossRush.side) = 0xFF;
        g_bossOwnsIntrusion = false;
    }
    const BYTE* self = static_cast<const BYTE*>(demo);
    if (*reinterpret_cast<const DWORD*>(self + 0x40) != 2 ||
        *reinterpret_cast<const DWORD*>(self + 0x54) != 0x10 || battleWord(0x3B47B8) != 2) {
        g_bossAbortPending = true;
        return;
    }
    const auto progress = boss_rush::promoteProgress(g_bossProgress, g_bossRush.progressToSave);
    if (progress != g_bossProgress) {
        g_bossProgress = progress;
        if (!boss_rush::saveProgress(modDirectory, progress))
            logLine("Boss Rush: progress retained for this session only\r\n");
    }
}

void dispatchBossExit(DWORD screen) noexcept {
    if (g_bossRush.phase == RushPhase::Idle) return;
    // Native 493FD8 -> 494120 finishes the presentation and requests screen
    // 0x0B. Divert only this owned transition, after CWinDemo cleanup.
    if (screen == 2 || screen == 25 || !inBossRush() || !offlineBattleContext() ||
        battleWord(0x1CA794) != 0x10 || battleWord(0x3E9B94) ||
        (g_bossRush.generation && gameImage[kVnMenuInitFlag + 1] != g_bossRush.side)) {
        resetBossRush();
        return;
    }
    if ((g_bossRush.phase == RushPhase::FightingEarth && !earthEncounter()) ||
        g_bossAbortPending || (screen == 0x0B && g_bossRush.onGameOverFinished())) {
        resetBossRush();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
    }
}

bool expandedVsReplay() noexcept {
    if (g_localBossOwner != LocalBossOwner::Replay || battleWord(0x3E9B94) != 2 ||
        battleWord(0x1CA794) != 1 || battleWord(0x3E9BC8) >= 99) return false;
    bool expanded = false;
    for (unsigned side = 0; side < 2; ++side) {
        const DWORD* header = reinterpret_cast<const DWORD*>(gameImage + 0x3E9BDC) + side * 4;
        const auto* f = arcadeFighter(side);
        if (header[0] > 1 || !tag::isAllowedMoonForChar(header[1], header[2]) ||
            header[3] >= tag::kColorCount || (tag::isGiantBossChar(header[1]) && header[3]) ||
            f[2] != header[1] || f[5] != header[2] || f[1] != header[3]) return false;
        expanded |= tag::isGiantBossChar(header[1]) || header[2] == tag::kEclipseRawMoon;
    }
    return expanded;
}

bool authorizedLocalBattle(bool css) noexcept {
    if (!offlineBattleContext() || g_storyEdition != 0 || isSurvivalActive() ||
        gameImage[0x1C444E] != 0) return false;
    const DWORD mode = battleWord(0x1CA794);
    const DWORD recording = battleWord(0x3E9B94);
    if (recording == 2) {
        if (css) return false;
        if (isTeamReplayOwned()) return isTeamReplayPlayback() && (mode == team::kTeamBattleMode || mode == 1);
        if (g_tag.replay.browserOwned || g_tag.replay.playbackOwned)
            return g_tag.replay.playbackOwned && (mode == 0x101 || mode == 1);
        return expandedVsReplay();
    }
    if (isTeamReplayOwned() || g_tag.replay.browserOwned || g_tag.replay.playbackOwned) return false;
    // A WinDemo reselect can rebuild the grid before the session changes phase.
    if (isTagActive()) return recording == 1 && (mode == 0x101 || (mode == 1 && isTagBattleActive())) &&
        (css || isTagBattleActive());
    if (isTeamActive()) return recording == 1 &&
        (mode == team::kTeamBattleMode || (mode == 1 && g_team.vsRoute.load(std::memory_order_acquire))) &&
        ((css && isTeamCssActive()) || isTeamBattleActive() || g_team.vsRoute.load(std::memory_order_acquire));
    switch (g_localBossOwner.load()) {
    case LocalBossOwner::Player: return mode == 1 && recording == 1;
    case LocalBossOwner::Cpu: return mode == 0x11 && recording == 1;
    case LocalBossOwner::CpuPair: return mode == 0x12 && recording == 1 && !battleWord(0x1BF840);
    case LocalBossOwner::Training: return mode == 0x1010 && !recording;
    default: return false;
    }
}

bool isAuthorizedBossCssMode() noexcept {
    return gameImage && battleWord(kVnCurrentScreen) == 20 && authorizedLocalBattle(true);
}

bool isAuthorizedBossPlayMode() noexcept {
    if (!gameImage) return false;
    const DWORD screen = battleWord(kVnCurrentScreen);
    return (screen == 1 || screen == 8 || screen == 5) && authorizedLocalBattle(false);
}

bool isAuthorizedBossAssetRoute() noexcept {
    return isAuthorizedBossCssMode() || isAuthorizedBossPlayMode();
}

bool isG666Asset(std::string_view key) noexcept {
    // These are the only MBAC dependencies outside the private selection bank.
    const auto prefix = [key](std::string_view s) { return key.substr(0, s.size()) == s; };
    if (prefix("data/g_chaos.") || prefix("data/g_chaos_") ||
        prefix("se/battle_se/mbac_g_chaos") || prefix("se/windemo_se/mbac_g_chaos_v")) return true;
    static constexpr std::string_view kG666ExactAssets[] = {
        "grp/c_sel_aa/palette/color_c27.png",
        "grp/cut/cut_2700.dds",
        "grp/cut/cut_2700.png",
        "grp/cut/cut_2701.dds",
        "grp/cut/cut_2701.png",
        "grp/cut/cut_2702.dds",
        "grp/cut/cut_2703.dds",
        "grp/cut/cut_2704.dds",
        "grp/gauge_aa/face/face27_00.png",
        "grp/gauge_aa/face/face27_01.png",
        "grp/vsdemo_aa/vs_color/vs_chcolor27.png",
        "grp/vsdemo_aa/vs_cut/vs_cut27.dds",
        "grp/vsdemo_aa/vs_cut/vs_cut27.png",
        "grp/vsdemo_aa/vs_flash/vs_fl27.dds",
        "grp/vsdemo_aa/vs_flash/vs_fl27.png",
        "grp/vsdemo_aa/vs_name00/vs_name00_27.png",
        "grp/vsdemo_aa/vs_name01/vs_name01_27.png",
        "grp/vsdemo_aa/vs_prf/vs_prf1p_27.png",
        "grp/vsdemo_aa/vs_prf/vs_prf2p_27.png",
        "grp/win_aa/win_chara/win_chara_2700.png",
        "grp/win_aa/win_name/win_name27.dds",
        "se/windemo_se/mbac_nechaos_v08.ogg",
        "story/st_face/st_face27_00.dds",
    };
    return std::binary_search(std::begin(kG666ExactAssets), std::end(kG666ExactAssets), key);
}

struct CssMusic { unsigned track; const char* mode; const char* stem; };

CssMusic selectCssMusic() noexcept {
    static constexpr CssMusic choices[] = {
        {99, "base", "bgmme99"}, {99, "mbac", "bgmme99"}, {99, "react", "bgmme99"},
        {122, "base", "mb02_css"}, {123, "base", "mbaa_css"}, {124, "base", "uni_css"}
    };
    // Separate from gameplay/replay RNG. Xorshift32 covers 1..UINT32_MAX.
    static thread_local uint32_t state = 0, last = 6;
    if (!state) {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        state = t.LowPart ^ GetCurrentProcessId() ^ GetTickCount();
        if (!state) state = 0x9E3779B9u;
    }
    const uint32_t count = last == 6 ? 6 : 5;
    do {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
    } while (state > UINT32_MAX - UINT32_MAX % count);
    const uint32_t index = (state - 1) % count;
    last = index + (index >= last ? 1u : 0u);
    return choices[last];
}

bool ownsCssMusic() noexcept {
    if (!offlineBattleContext() || battleWord(kVnCurrentScreen) != 20 || gameImage[kVnMenuInitFlag] != 1 ||
        g_storyEdition || i18n::resolveContext.forceStock || battleWord(0x3E9B94) == 2 ||
        isTeamReplayOwned() || g_tag.replay.browserOwned || g_tag.replay.playbackOwned) return false;
    const DWORD mode = battleWord(0x1CA794);
    return (mode == 0x10 && isSurvivalCssActive()) ||
        (mode == 0x101 && isTagCssActive()) || (mode == team::kTeamBattleMode && isTeamCssActive());
}

int __fastcall cssBgmLoadHook(unsigned track) {
    const auto load = reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kStoryBgmTarget);
    if (track != 99 || !ownsCssMusic()) return load(track);
    const auto snap = i18n::current();
    if (!snap || !snap->catalog) return load(track);
    const auto pick = selectCssMusic();
    const auto play = [&](const CssMusic& entry) {
        const BYTE* row = gameImage + kBgmTable + entry.track * 0x30;
        if (entry.track != 99 && (!*reinterpret_cast<const DWORD*>(row) ||
            _strnicmp(reinterpret_cast<const char*>(row + 16), entry.stem, strlen(entry.stem)+1))) return 0;
        // base #99 has no OGG override. Keep mediaWasOpened enabled so the
        // decoder sees the AACC loop even immediately after a legacy track.
        i18n::ScopedResolveMode scope(snap, entry.mode);
        return load(entry.track);
    };
    BYTE* loop = gameImage + kBgmTable + 99 * 0x30 + 4;
    BYTE saved[12];
    memcpy(saved, loop, sizeof(saved));
    int loaded = play(pick);
    if (!loaded && (pick.track != 99 || strcmp(pick.mode, "base"))) loaded = play({99, "base", "bgmme99"});
    memcpy(loop, saved, sizeof(saved));
    return loaded;
}

const char* sceneMode() {
    if (i18n::resolveContext.snapshot && ownsCssMusic()) return i18n::resolveContext.mode;
    if (isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire)) return "vs";
    if (i18n::resolveContext.snapshot) return i18n::resolveContext.mode;
    if (g_vn.menuPaused || g_vn.battle.active()) return "vn";
    if (g_drama.stageLoading || g_drama.playing >= 0 || g_drama.audioPath[0]) return "drama";
    if (isHeroine12Active()) return "heroine12";
    if (isArcadeMode()) {
        if (g_storyEdition == boss_rush::edition) return "boss_rush";
        if (g_storyEdition == 1) return "mbac";
        if (g_storyEdition == 2) return "react";
    }
    return (vsSelected || isTagBattleActive()) ? "vs" : "base";
}

template <size_t N, class... Parts>
std::string_view joinKey(char (&buf)[N], Parts... parts) noexcept {
    size_t len = 0;
    bool ok = true;
    const auto append = [&](std::string_view sv) noexcept {
        if (!ok || sv.size() >= N - len) { ok = false; return; }
        if (!sv.empty()) memcpy(buf + len, sv.data(), sv.size());
        len += sv.size();
    };
    (append(std::string_view(parts)), ...);
    if (!ok) {
        buf[0] = '\0';
        return {};
    }
    buf[len] = '\0';
    return {buf, len};
}

i18n::Route routeScene(const Snapshot& s, const std::wstring& raw, i18n::Operation op) {
    using namespace i18n;
    if (resolveContext.forceStock || !s->catalog) return {};
    const auto& catalog = *s->catalog;
    const auto path = normalize(raw, catalog.normalizedGameDir, true);
    const std::string_view pview(path);
    const auto starts = [&](std::string_view prefix) noexcept {
        return pview.size() >= prefix.size() && pview.compare(0, prefix.size(), prefix) == 0;
    };
    if (pview.empty() || stockArchive(pview) || starts("system/") || starts("saves/") || starts("mbaacc_cn/"))
        return {};
    const std::string_view mode = sceneMode();
    if (!known(modes, mode) || static_cast<unsigned>(s->lang) >= std::size(locales)) return {Action::Error};
    const char* lang = locales[int(s->lang)];
    char keyBuf[MAX_PATH * 2];
    const auto file = [&](std::string_view key) {
        return key.empty() ? Route{Action::Absent} : checkedFile(catalog, catalog.listed(key), op);
    };
    const auto declared = [&](std::string_view key) {
        return key.empty() ? nullptr : matchNormalized(catalog, mode, lang, key);
    };
    // Only the owner may synthesize an eboss key. Never resolve a literal one.
    if (starts("eboss/") || starts("prebattle/") || starts("common/base/prebattle/")) return {Action::Absent};
    if (g_drama.stageLoading && starts("bg/")) return {};
    static const auto dramaVirtualPath = normalize(kDramaVirtualMusic);
    if (pview == dramaVirtualPath) {
        if (!g_drama.audioPath[0] || !g_drama.audioRecord || g_drama.audioRecord->physical != g_drama.audioPath)
            return {Action::Absent};
        return checkedFile(catalog, g_drama.audioRecord, op);
    }
    if (mode == "vn") {
        if (starts("story/battle/") || starts("se/story_se/") || starts("se/windemo_se/")) return {};
        if (g_vn.battle.active()) {
            if (g_vn.gakihaBattle && (pview == "data/g_akiha_selist.txt" || starts("se/battle_se/vn_gakiha")))
                return file(joinKey(keyBuf, "common/vn/battle/", pview));
            if ((g_vn.stageOverride && pview == g_vn.battleStageNorm) ||
                (g_vn.musicOverride && pview == g_vn.battleMusicNorm))
                return file(joinKey(keyBuf, "common/vn/battle/", pview));
        }
        if (starts("bg/") || starts("bgm/") || starts("se/battle_se/vn_gakiha") ||
            pview == "data/g_akiha_selist.txt") return {};
    }
    if (isTagBattleActive() && starts("data/")) {
        const bool giant = pview == "data/g_akiha.ha6" || pview == "data/g_chaos.ha6" ||
                           pview == "data/hermes.ha6";
        if (giant && !isAuthorizedBossPlayMode()) return {};
        if (const auto* f = catalog.listed(joinKey(keyBuf, "common/base/tag/", pview))) {
            return checkedFile(catalog, f, op);
        }
    }
    const bool privateVoice = starts("se/battle_se/pb_");
    if ((mode == "base" || mode == "vs") && (privateVoice || starts("data/")) &&
        isAuthorizedPrebattleAssetRoute() && s->epoch == g_introWorker.load.locale && prebattleAssetForSlot(pview)) {
        if (pview == "se/battle_se/pb_gakiha95.ogg" || pview == "se/battle_se/pb_gakiha95.wav") {
            // 52100B and 52104B choose different decoders by extension. A
            // legacy WAV-only package must miss the actual Vorbis open.
            const auto* ogg = catalog.listed("common/vn/battle/se/battle_se/vn_gakiha95.ogg");
            if (ogg && (op == Operation::Probe || endsWith(pview, ".ogg"))) return checkedFile(catalog, ogg, op);
            if (op == Operation::Probe || endsWith(pview, ".wav"))
                return checkedFile(catalog, catalog.listed("common/vn/battle/se/battle_se/vn_gakiha95.wav"), op);
            return {Action::Absent};
        }
        const auto pbKey = joinKey(keyBuf, "prebattle/", pview);
        if (!pbKey.empty()) {
            if (const auto* match = declared(pbKey)) return resolveMatch(catalog, match, op);
            if (const auto* match = matchNormalized(catalog, mode, lang, pbKey, true))
                return resolveMatch(catalog, match, op);
        }
    }
    if (privateVoice) return {Action::Absent};
    if ((mode == "base" || mode == "vs") && isAuthorizedBossAssetRoute()) {
        // Private keys are declared under base with allowed_modes {base, vs}.
        // A VS lookup must inherit them before trying any public or blank DDS.
        const auto privateKey = joinKey(keyBuf, "eboss/", pview);
        if (!privateKey.empty()) {
            if (const auto* match = declared(privateKey)) return resolveMatch(catalog, match, op);
            if (const auto* match = matchNormalized(catalog, mode, lang, privateKey, true))
                return resolveMatch(catalog, match, op);
        }
        if (isG666Asset(pview)) {
            if (pview == "data/g_chaos.pat") return file(joinKey(keyBuf, lang, "/mbac/", pview));
            if (const auto* f = catalog.listed(joinKey(keyBuf, "common/mbac/", pview)))
                return checkedFile(catalog, f, op);
        }
        if (pview == "story/battle/eng/g_chaos_win.txt" || pview == "story/battle/jpn/g_chaos_win.txt" ||
            pview == "story/battle/vs/g_chaos_win.txt")
            return file(joinKey(keyBuf, lang, "/mbac/scripts/g_chaos_win.txt"));
    }
    if (starts("story/battle/")) {
        const auto slash = pview.find('/', 13);
        if (slash == std::string_view::npos || pview.find('/', slash + 1) != std::string_view::npos) return {};
        const auto origin = pview.substr(13, slash - 13);
        const bool native = origin == "jpn" || origin == "eng";
        if (!native && origin != mode) return {Action::Absent};
        if (mode == "base") return native ? resolveMatch(catalog, declared(pview), op) : Route{Action::Absent};
        const auto leaf = pview.substr(slash + 1);
        const bool victory = endsWith(leaf, "_win.txt");
        if (mode == "vs" && !victory) return {};
        if (mode != "vs" && mode != "mbac" && mode != "react" && mode != "boss_rush") return {};
        std::string_view name = leaf;
        if (mode == "boss_rush" && !victory) {
            name = boss_rush::script(leaf, arcadeFighter(arcadePlayerSide())[2]);
            if (name.empty()) return {Action::Absent};
        }
        const auto scriptFile = [&](std::string_view target) {
            if (endsWith(target, "_table.txt"))
                return file(joinKey(keyBuf, "common/", mode, "/routes/", target));
            return file(joinKey(keyBuf, lang, "/", mode, mode == "vs" ? "/" : "/scripts/", target));
        };
        if (mode == "vs" && victory && (isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire))) {
            const auto* row = catalog.listed(joinKey(keyBuf, lang, "/vs/", name));
            if (!row || row->bytes <= 5) name = "common_win.txt";
            return scriptFile(name);
        }
        if (mode != "boss_rush" && native) {
            if (const auto* match = declared(pview)) return resolveMatch(catalog, match, op);
        }
        if (const auto* match = declared(joinKey(keyBuf, "story/battle/", mode, "/", name)))
            return resolveMatch(catalog, match, op);
        auto r = scriptFile(name);
        if (r.action != Action::Absent || mode == "boss_rush") return r;
        const char* fallback = victory ? "common_win.txt" :
            endsWith(leaf, "_table.txt") ? "common_table.txt" : nullptr;
        if (!fallback || name == fallback) return r;
        if (const auto* match = declared(joinKey(keyBuf, "story/battle/", mode, "/", fallback)))
            return resolveMatch(catalog, match, op);
        return scriptFile(fallback);
    }
    if (starts("grp/menu_atlas_") &&
        (mode != "base" || pview != joinKey(keyBuf, "grp/menu_atlas_", lang, ".dds")))
        return {Action::Absent};
    if (const auto* match = declared(pview)) return resolveMatch(catalog, match, op);
    if (starts("grp/menu_atlas_")) {
        if (const auto* f = catalog.listed(joinKey(keyBuf, lang, "/base/menu_atlas_", lang, ".dds")))
            return checkedFile(catalog, f, op);
        return file(joinKey(keyBuf, lang, "/base/menu_atlas_", lang, ".png"));
    }
    if (mode == "base" && starts("information/") && (endsWith(pview, "/gamemenuinfo.ini") ||
        endsWith(pview, "/system_info.ini") || endsWith(pview, "/optioninfo.ini"))) {
        const auto leaf = pview.substr(pview.rfind('/') + 1);
        if (const auto* f = catalog.listed(joinKey(keyBuf, lang, "/base/information/", leaf)))
            return checkedFile(catalog, f, op);
        if (endsWith(pview, "/optioninfo.ini")) {
            if (const auto* f = catalog.listed(joinKey(keyBuf, lang, "/base/information/system_info.ini")))
                return checkedFile(catalog, f, op);
        }
    }
    if ((starts("ui_mbac/") && mode != "mbac") || (starts("ui_react/") && mode != "react") ||
        (starts("bgm/mbac_") && mode != "mbac") || (starts("bgm/react_") && mode != "react"))
        return {Action::Absent};
    // An edition-local name can never select another mode implicitly. The shared
    // stage slots use their AC/RE prefixes only for explicitly authorized records.
    if (starts("bg/ac") || starts("bg/re") || pview == "bgm/bgac28.ogg") {
        const bool music = starts("bgm/");
        const char* owner = starts("bg/re") ? "react" : "mbac";
        const auto key = music ? joinKey(keyBuf, "common/", owner, "/bgm/bgmme28.ogg")
                               : joinKey(keyBuf, "common/", owner, "/bg/bg", pview.substr(5));
        const auto* f = catalog.listed(key);
        if (f && f->allowed_modes.find(mode) != f->allowed_modes.end()) return checkedFile(catalog, f, op);
    }
    if (mode == "mbac" || mode == "react") {
        if (pview == "bgm/bgmme98.ogg" || pview == "bgm/bgmme99.ogg") {
            if (const auto* f = catalog.listed(
                    joinKey(keyBuf, "common/", mode, "/bgm/", mode, "_special/", pview.substr(4))))
                return checkedFile(catalog, f, op);
        }
        if (starts("bg/") || starts("bgm/") || starts("se/") || starts("grp/") || starts("ui_")) {
            if (const auto* f = catalog.listed(joinKey(keyBuf, "common/", mode, "/", pview)))
                return checkedFile(catalog, f, op);
        }
    }
    // Graphics generated by the edition builders have a separate art directory.
    if ((mode == "mbac" || mode == "react") && (starts("grp/") || starts("ui_"))) {
        if (const auto* f = catalog.listed(joinKey(keyBuf, lang, "/", mode, "/art/", pview)))
            return checkedFile(catalog, f, op);
    }
    if (mode == "boss_rush" && (starts("grp/") || starts("story/st_name/") ||
            starts("data/") || starts("se/") || starts("bgm/"))) {
        std::string_view localHead = pview;
        std::string_view localTail;
        for (std::string_view prefix : {"story/st_name/", "grp/nextstage_aa/c_name/"}) {
            if (!starts(prefix)) continue;
            const auto offset = prefix.size();
            if (pview.size() >= offset + 4 &&
                (pview.compare(offset, 4, "jpn/") == 0 || pview.compare(offset, 4, "eng/") == 0)) {
                localHead = prefix;
                localTail = pview.substr(offset + 4);
            }
            break;
        }
        const auto locKey = localTail.empty()
            ? joinKey(keyBuf, lang, "/", mode, "/", localHead)
            : joinKey(keyBuf, lang, "/", mode, "/", localHead, localTail);
        if (const auto* f = catalog.listed(locKey)) return checkedFile(catalog, f, op);
        if (const auto* f = catalog.listed(joinKey(keyBuf, "common/", mode, "/", pview)))
            return checkedFile(catalog, f, op);
    }
    return resolveMatch(catalog, matchNormalized(catalog, mode, lang, pview, true), op);
}

void mediaWasOpened(const Snapshot& s, const std::wstring& raw, const i18n::FileRecord* record) {
    if (!s->catalog) return;
    const auto path = i18n::normalize(raw, s->catalog->normalizedGameDir, true);
    if (path.compare(0, 9, "bgm/bgmme")) return;
    if (g_vn.battle.active() && g_vn.musicOverride && path == g_vn.battleMusicNorm &&
        record && record->rel_path.size() == 17 + path.size() &&
        record->rel_path.compare(0, 17, "common/vn/battle/") == 0 &&
        record->rel_path.compare(17, path.size(), path) == 0) {
        setVnBattleLoop();
        return;
    }
    const int track = path == "bgm/bgmme28.ogg" ? 28 : path == "bgm/bgmme98.ogg" ? 98 :
                      path == "bgm/bgmme99.ogg" ? 99 : 0;
    if (!track) return;
    const int edition = !record ? 0 : record->mode == "mbac" ? 1 : record->mode == "react" ? 2 : 0;
    setSharedBgmLoop(track, edition);
}

constexpr int kMbacRoster[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 20, 22, 23, 25, 28,
};
constexpr int kReactRoster[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18,
};

constexpr int kMbacGrid[63] = {
    -1, -1, 22,  7,  0, 15, 28, -1, -1,
    -1, -1,  8,  2,  1, 11,  9, -1, -1,
    -1, -1,  4,  3, 12, 13, 14, -1, -1,
    -1, -1, 17, 18, 23, 10, 25, -1, -1,
    -1, -1, -1,  5, 20,  6, -1, -1, -1,
    -1, -1, -1, -1, 99, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
};
constexpr int kReactGrid[63] = {
    -1, -1, -1,  7,  0, 15, -1, -1, -1,
    -1, -1,  8,  2,  1, 11,  9, -1, -1,
    -1, -1,  4,  3, 12, 13, 14, -1, -1,
    -1, -1, 17,  5, 18,  6, 10, -1, -1,
    -1, -1, -1, -1, 99, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
};

BOOL __stdcall shouldDrawEditionCss() {
    return (isArcadeMode() && (g_storyEdition == 1 || g_storyEdition == 2)) ? TRUE : FALSE;
}

__declspec(naked) void cssDrawHook() {
    __asm {
        pushad
        sub esp, 10h
        movups [esp], xmm0
        call shouldDrawEditionCss
        movups xmm0, [esp]
        add esp, 10h
        test eax, eax
        popad
        jz original
        // Native fade conversion and RGB packing at 4E0DC5..4E0DF7.
        call dword ptr [cssOrigBgDrawFunc]
        mov edi, eax
        mov ecx, edi
        or ecx, 0FFFFFF00h
        shl ecx, 8
        or ecx, edi
        shl ecx, 8
        or edi, ecx
        // 4E0DFC stores at +1C after three pushes. 4E127C reads +10.
        mov dword ptr [esp + 10h], edi
        call edition_ui::drawEditionCss
        jmp dword ptr [cssBgSkipResume]
    original:
        call dword ptr [cssOrigBgDrawFunc]
        jmp dword ptr [cssDrawResume]
    }
}

// The stock selector and confirmation renderer already map wheel index 3
// to raw 9 and draw its own description and badge. Never index them with 9.
struct LocalMoonWheel {
    DWORD pending, phase, display, ticks;
    float angle, delta;
};
static_assert(offsetof(LocalMoonWheel, display) == 8 && offsetof(LocalMoonWheel, delta) == 0x14);

bool randomCell(DWORD side) noexcept {
    const auto* slots = tagCssCells();
    const auto* cur = tagCssCursor(side);
    return slots && cur[4] < 63u && slots[cur[4]].charId == 99;
}

bool validWheelChoice(DWORD side, DWORD display) noexcept {
    return (!randomCell(side) || display < tag::kMoonCount) &&
        tag::isAllowedMoonForChar(tagCssCursor(side)[5], tag::displayIndexToRawMoon(display));
}

void __stdcall initLocalWheel(DWORD side, LocalMoonWheel* wheel) {
    if (!isAuthorizedBossCssMode() || side > 1)
        return reinterpret_cast<void(__stdcall*)(DWORD, LocalMoonWheel*)>(gameImage + 0x0E7ED0)(side, wheel);
    DWORD* cur = tagCssCursor(side);
    wheel->display = tag::moonDisplayIndex(tag::defaultMoonForChar(cur[5]));
    wheel->angle = wheel->delta = 0;
    if (tag::isGiantBossChar(cur[5])) cur[7] = 0;
    // 4E7E64 writes [0,1,2,9][display] to the live cursor after this call.
}

void __stdcall cycleLocalWheel(DWORD side, LocalMoonWheel* wheel, int direction) {
    if (!isAuthorizedBossCssMode() || side > 1)
        return reinterpret_cast<void(__stdcall*)(DWORD, LocalMoonWheel*, int)>(gameImage + 0x0E8070)(
            side, wheel, direction);
    DWORD candidate = wheel->display;
    for (unsigned i = 0; i < tag::kDisplayMoonCount; ++i) {
        candidate = (candidate + (direction > 0 ? 1u : 3u)) % tag::kDisplayMoonCount;
        if (!validWheelChoice(side, candidate)) continue;
        if (candidate == wheel->display) return; // G-Akiha has only Eclipse.
        wheel->display = candidate;
        wheel->delta = direction > 0 ? 1.f : -1.f;
        wheel->angle += wheel->delta * 60.f;
        tagCssCursor(side)[6] = tag::displayIndexToRawMoon(candidate);
        gameImage[0x3D4848] = 1;
        return;
    }
}

int __stdcall confirmLocalWheel(DWORD side, LocalMoonWheel* wheel, DWORD buttons) {
    if (side < 2 && isAuthorizedBossCssMode()) {
        if (!validWheelChoice(side, wheel->display)) {
            wheel->phase = 0;
            wheel->display = 0;
            return -1;
        }
        auto* cur = tagCssCursor(side);
        cur[6] = tag::displayIndexToRawMoon(wheel->display);
        if (tag::isGiantBossChar(cur[5])) cur[7] = 0;
    }
    return reinterpret_cast<int(__stdcall*)(DWORD, LocalMoonWheel*, DWORD)>(gameImage + 0x0E8220)(
        side, wheel, buttons);
}

int __stdcall drawLocalWheels(void* cursor, void* part) {
    if (isAuthorizedBossCssMode()) {
        auto* base = *reinterpret_cast<BYTE**>(gameImage + 0x3D8C80);
        for (unsigned side = 0; base && side < 2; ++side) {
            auto* wheel = reinterpret_cast<LocalMoonWheel*>(base + side*0x38);
            const DWORD* cur = tagCssCursor(side);
            if (wheel->phase && tag::isAllowedMoonForChar(cur[5], cur[6]))
                wheel->display = tag::moonDisplayIndex(cur[6]);
            if (wheel->display >= tag::kDisplayMoonCount) wheel->display = 0;
        }
    }
    return reinterpret_cast<int(__stdcall*)(void*, void*)>(gameImage + 0x0E7090)(cursor, part);
}

void repairLocalCursors() noexcept {
    if (!isAuthorizedBossCssMode() || !tagCssCells() || isTeamCssActive() || isTagActive()) return;
    for (unsigned side = 0; side < 2; ++side) {
        DWORD* cur = tagCssCursor(side);
        if (randomCell(side) && cur[1] && tag::isAllowedMoonForChar(cur[5], 0) &&
            !tag::isGiantBossChar(cur[5])) {
            if (cur[6] >= tag::kMoonCount) cur[6] = 0;
            continue;
        }
        // VS also admits the three built-in duos that TAG excludes.
        const auto* grid = tag::kVsBossGrid;
        const auto* cell = std::find(grid, grid + 63, static_cast<int>(cur[5]));
        if (cell == grid + 63 || cur[5] == ~0u) {
            cur[4] = side ? 14 : 12;
            cur[5] = side ? 11 : 0;
            cur[6] = cur[7] = 0;
            resetTagMoonWheel(side, true);
            continue;
        }
        cur[4] = static_cast<DWORD>(cell - grid);
        if (!tag::isAllowedMoonForChar(cur[5], cur[6])) cur[6] = tag::defaultMoonForChar(cur[5]);
        if (tag::isGiantBossChar(cur[5]) || cur[7] >= tag::kColorCount) cur[7] = 0;
    }
}

void __fastcall localStageCancel(int flag) {
    tagCssStageCancelHook(flag);
    repairLocalCursors();
}

int __stdcall localPaletteInput(DWORD side, DWORD direction, DWORD buttons) {
    if (side < 2 && isAuthorizedBossCssMode() && tag::isGiantBossChar(tagCssCursor(side)[5])) {
        tagCssCursor(side)[7] = 0;
        // A single legal color skips the palette picker, including mirror
        // collision resolution. Keep the native cancel result available.
        return (buttons & 2) && !(buttons & 1) ? -1 : 0xFF;
    }
    return reinterpret_cast<int(__stdcall*)(DWORD,DWORD,DWORD)>(gameImage + 0x0E49E0)(side, direction, buttons);
}

void __stdcall localPaletteDraw(DWORD side, DWORD active, void* part) {
    if (side < 2 && isAuthorizedBossCssMode() && tag::isGiantBossChar(tagCssCursor(side)[5])) return;
    reinterpret_cast<void(__stdcall*)(DWORD,DWORD,void*)>(gameImage + 0x0E4FE0)(side, active, part);
}

void __fastcall commitLocalSelection(void* css) {
    if (isAuthorizedBossCssMode() && !isTeamCssActive() && !isTagActive()) {
        for (unsigned side = 0; side < 2; ++side) {
            auto* cur = tagCssCursor(side);
            if (tag::isGiantBossChar(cur[5])) cur[7] = 0;
            if (randomCell(side) && cur[6] >= tag::kMoonCount) cur[6] = 0;
            if (!tag::isAllowedMoonForChar(cur[5], cur[6])) cur[6] = tag::defaultMoonForChar(cur[5]);
        }
    }
    survivalCssCommitHook(css);
    if (inBossRush()) bindBossSelection();
}

int __fastcall localTile(DWORD cid) noexcept {
    if (cid == 27 && isAuthorizedBossCssMode()) return 36;
    return cid <= 100 ? reinterpret_cast<const int*>(gameImage + 0x1897E8)[cid] : -1;
}

int __fastcall localName(DWORD cid) noexcept {
    if ((cid == 16 || cid == 27) && isAuthorizedBossCssMode()) return cid == 16 ? 32 : 33;
    return cid <= 100 ? reinterpret_cast<const int*>(gameImage + 0x189980)[cid] : -1;
}

int __fastcall localGridEntry(DWORD index) noexcept {
    if (isAuthorizedBossCssMode() && tagCssCells()) return tagCssCells()[index].charId;
    return reinterpret_cast<const int*>(gameImage + 0x1895F0)[index];
}

// Each original MOV is replaced by a call. The saved register offsets refer
// to PUSHAD's EDI, EDX and EAX, respectively. Keep the live XMM animation state.
__declspec(naked) void cssTileLookup() {
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, eax
        call localTile
        mov [ebp], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

__declspec(naked) void cssCursorTileLookup() {
    MBAACC_SAVE_STATE
    __asm {
        call localTile
        mov [ebp + 28], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

__declspec(naked) void cssNameLookup() {
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, eax
        call localName
        mov [ebp + 20], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

__declspec(naked) void cssGridLookup() {
    MBAACC_SAVE_STATE
    __asm {
        call localGridEntry
        mov [ebp + 28], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

// The three giants ship without data/_csel projects. Keep the real portrait
// texture, leave the animation inactive, and retain the FF "ready" sentinel
// required by 4DFA90 to notice the next cursor change.
bool __fastcall staticGiantPreview(BYTE* record) noexcept {
    if (!record || !tag::isGiantBossChar(*reinterpret_cast<DWORD*>(record + 4)) ||
        !isAuthorizedBossCssMode()) return false;
    *reinterpret_cast<DWORD*>(record + 0x160) = 0;
    *reinterpret_cast<DWORD*>(record + 0x170) = 0xFF;
    return true;
}

DWORD previewProjectStart{}, previewProjectDone{}, nativePreviewDraw{};
__declspec(naked) void loadLocalPreview() {
    MBAACC_SAVE_STATE
    __asm {
        add ecx, edi
        call staticGiantPreview
        test al, al
        jnz ready
    }
    MBAACC_RESTORE_STATE
    __asm {
        xor esi, esi
        mov dword ptr [ebp - 208h], 0
        jmp dword ptr [previewProjectStart]
    ready:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [previewProjectDone]
}

void __fastcall refreshLocalPreview(DWORD side) {
    auto* art = *reinterpret_cast<BYTE**>(gameImage + 0x3B433C);
    if (art && side < 2 && staticGiantPreview(art + side * 0x1DC)) return;
    reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E36C0)(side);
}

bool __fastcall drawGiantPreview(BYTE* preview, DWORD side) noexcept {
    BYTE* record = preview - 0x160;
    if (!tag::isGiantBossChar(*reinterpret_cast<DWORD*>(record + 4)) || !isAuthorizedBossCssMode()) return false;
    void* portrait = *reinterpret_cast<void**>(record + 0x1C4);
    if (!portrait) return true;
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagUiQuad(portrait, side ? 512 : 0, 320, 128, 128, 0, 0, 512, 512, 0xFFFFFFFFu, 0xBE);
    return true;
}

// The host passes ECX/EDX plus three caller-cleaned stack arguments.
__declspec(naked) void drawLocalPreview() {
    MBAACC_SAVE_STATE
    __asm {
        call drawGiantPreview
        test al, al
        jnz done
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [nativePreviewDraw]
    done:
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

int __fastcall loadLocalCommandList(const char* path) {
    const auto load = reinterpret_cast<int(__fastcall*)(const char*)>(gameImage + 0x0A6390);
    const DWORD cid = battleWord(0x1CB6B8);
    if (!path || !isAuthorizedBossPlayMode() || battleWord(0x1CB6BC) != tag::kEclipseRawMoon ||
        tag::isGiantBossChar(cid) || cid == 30) return load(path);
    // Generated profiles inherit Crescent inputs. P_ARC's native 9 has the
    // same 34 input strings as 0. Keep RIES separate (no 624A/B/C on 9).
    // Substitute before the native pack lookup, also for stock JPN/ENG files.
    char alias[MAX_PATH]{};
    const size_t n = strnlen_s(path, sizeof(alias));
    if (n < 6 || n >= sizeof(alias) || _stricmp(path+n-6, "_9.txt")) return load(path);
    memcpy(alias, path, n);
    alias[n-5] = '0';
    return load(alias);
}

void __cdecl drawLocalScrollBar() {
    if (isAuthorizedBossPlayMode() && !battleWord(0x1CB694)) {
        // There is no native _cl_ries_9. Show the special inputs present in
        // ries_9_c.txt, without populating a fake row or invoking 4A5F83.
        if (battleWord(0x1CB6B8) == 30 && battleWord(0x1CB6BC) == tag::kEclipseRawMoon) {
            const int layer = static_cast<int>(battleWord(0x1CB6B0)) + 0x100;
            i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
            int y = 132;
            for (auto input : {"236 + A / B / C", "623 + A / B / C", "214 + A / B / C", "41236 + C"}) {
                tagDrawGauge01Text(64, y, input, 16, 22, 13, 0xFFFFFFFFu, layer);
                y += 48;
            }
        }
        return;
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + 0x0A5F60)();
}

bool __cdecl drawEclipseHeader() noexcept {
    if (battleWord(0x1CB6BC) != tag::kEclipseRawMoon || !isAuthorizedBossPlayMode()) return false;
    // Even display slot 3 lies beyond sys_com00's 512x256 surface.
    const int layer = static_cast<int>(battleWord(0x1CB6B0)) + 0x100;
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagDrawGauge01Text(402, 64, "ECLIPSE STYLE", 14, 22, 12, 0xFFFFFFFFu, layer);
    tagUiQuad(*reinterpret_cast<void**>(gameImage + 0x1BC348), 560, 24, 64, 64,
              144, 0, 48, 48, 0xFFFFFFFFu, layer);
    return true;
}

DWORD commandHeaderOriginal{}, commandHeaderDone{};
__declspec(naked) void localCommandHeader() {
    MBAACC_SAVE_STATE
    __asm {
        call drawEclipseHeader
        test al, al
        jnz drawn
    }
    MBAACC_RESTORE_STATE
    __asm {
        mov eax, dword ptr [gameImage]
        mov eax, dword ptr [eax + 1CB6BCh]
        jmp dword ptr [commandHeaderOriginal]
    drawn:
    }
    MBAACC_RESTORE_STATE
    // Both continuations pop one outstanding 11-argument draw.
    __asm jmp dword ptr [commandHeaderDone]
}

// Native replay strings are consumed by the active Windows text bridge.
const char* giantReplayName(AppLang lang, DWORD cid) noexcept {
    static constexpr const char* names[][3] = {
        {"\x47\x8F\x48\x97\x74", "\x8D\x95\x47\x36\x36\x36", "\x83\x49\x83\x56\x83\x8A\x83\x58\x82\xCC\x8D\xBB"}, // jpn
        {"G-Akiha", "Black G666", "Dust of Osiris"}, // eng
        {"\x47\xC7\xEF\xD2\xB6", "\xBA\xDA\x47\x36\x36\x36", "\xB0\xC2\xCE\xF7\xC0\xEF\xCB\xB9\xD6\xAE\xC9\xB0"}, // zh
        {"\x47\x20\xBE\xC6\xC5\xB0\xC7\xCF", "\xBA\xED\xB7\xA2\x20\x47\x36\x36\x36", "\xBF\xC0\xBD\xC3\xB8\xAE\xBD\xBA\xC0\xC7\x20\xB8\xF0\xB7\xA1"}, // kor
        {"\x47\x2D\xC0\xEA\xE8\xF5\xE0", "\xD7\xB8\xF0\xED\xFB\xE9\x20\x47\x36\x36\x36", "\xCF\xF0\xE0\xF5\x20\xCE\xF1\xE8\xF0\xE8\xF1\xE0"}, // rus
    };
    static_assert(std::size(names) == std::size(i18n::locales));
    return names[int(lang)][cid == 16 ? 0 : cid == 27 ? 1 : 2];
}

void* __fastcall localReplayName(void* dst, DWORD cid) {
    void* result = reinterpret_cast<void*(__fastcall*)(void*,DWORD)>(gameImage + 0x096A80)(dst, cid);
    // Native 497A40 appends [E] for raw 9. Only the three missing names need
    // replacements. Browsing never authorizes gameplay or private assets.
    if (tag::isGiantBossChar(cid) && battleWord(kVnCurrentScreen) == 26 &&
        offlineBattleContext() && (g_localBossOwner == LocalBossOwner::Replay ||
                                   isTeamReplayOwned() || g_tag.replay.browserOwned)) {
        mbaaStringAssign(result, giantReplayName(i18n::currentLang(), cid));
    }
    return result;
}

bool g_expandedGrid = false;

void applyLocalGrid(TagCssCell* slots, const int* layout) noexcept {
    // Icons and both cursors read the same Y. Only VS/Training needs all seven rows.
    static_assert(offsetof(TagCssCell, y) == 0x10);
    const bool sevenRows = layout == tag::kVsBossGrid;
    for (int i = 0; i < 63; ++i) {
        slots[i].charId = layout[i];
        slots[i].y = sevenRows ? 30 + (i / 9) * 42 : 38 + (i / 9) * 45;
    }
}

void __fastcall resetLocalSelection(int flag) {
    // 47F02B has switched to Story-OFF Arcade without rebuilding the grid.
    if (auto* slots = g_expandedGrid ? tagCssCells() : nullptr) {
        const auto* stock = reinterpret_cast<const int*>(gameImage + 0x1895F0);
        applyLocalGrid(slots, stock);
        // The preserve flag keeps the human cursor, including its previous
        // index. Rebase it before 4E6800 searches the original 63 cells.
        for (unsigned side = 0; side < 2; ++side) {
            auto* cur = tagCssCursor(side);
            if (tag::isGiantBossChar(cur[5])) {
                cur[5] = side ? 11 : 0;
                cur[7] = 0;
            }
            if (cur[6] >= tag::kMoonCount) cur[6] = 0;
            resetTagMoonWheel(side, true);
        }
        g_expandedGrid = false;
        g_localBossOwner = LocalBossOwner::None;
    }
    reinterpret_cast<void(__fastcall*)(int)>(gameImage + kCssRouteInitTarget)(flag);
}

void __stdcall filterCssGrid() {
    auto* slots = tagCssCells();
    if (!slots) return;
    g_expandedGrid = isAuthorizedBossCssMode();
    if (g_expandedGrid) {
        applyLocalGrid(slots, isTagActive() || isTeamCssActive() ? tag::kTagTeamBossGrid : tag::kVsBossGrid);
    } else if (isArcadeMode() && (g_storyEdition == 1 || g_storyEdition == 2)) {
        const int* layout = g_storyEdition == 1 ? kMbacGrid : kReactGrid;
        for (int i = 0; i < 63; ++i) slots[i].charId = layout[i];
    }
}

__declspec(naked) void cssGridPostInitHook() {
    __asm {
        pushad
        call filterCssGrid
        popad
        pop edi
        pop esi
        pop ebx
        mov esp, ebp
        pop ebp
        ret 0Ch
    }
}

DWORD nextRandom() {
    if (g_rngState == 0) {
        g_rngState = GetTickCount() ^ GetCurrentProcessId() ^ 0x9E3779B9u;
    }
    g_rngState = g_rngState * 1664525u + 1013904223u;
    return g_rngState;
}

int __stdcall pickEditionRandomCid() {
    // Use high LCG bits so even-sized rosters do not alternate parity.
    const auto randomIndex = [](size_t count) noexcept -> size_t {
        return static_cast<size_t>((uint64_t(nextRandom()) * count) >> 32);
    };
    if (isAuthorizedBossCssMode()) {
        if (isTeamCssActive())
            return static_cast<int>(team::kTeamRandomRoster[randomIndex(team::kTeamRandomRoster.size())].charId);
        if (isTagCssActive())
            return static_cast<int>(tag::kSoloRandomRoster[randomIndex(tag::kSoloRandomRoster.size())]);
        static_assert(survival::kPlayableRoster.size() == 31);
        return static_cast<int>(survival::kPlayableRoster[randomIndex(survival::kPlayableRoster.size())]);
    }
    if (!isArcadeMode() || (g_storyEdition != 1 && g_storyEdition != 2)) return -1;
    if (g_storyEdition == 1) {
        return kMbacRoster[randomIndex(_countof(kMbacRoster))];
    }
    return kReactRoster[randomIndex(_countof(kReactRoster))];
}

__declspec(naked) void cssPickRandomHook() {
    __asm {
        call pickEditionRandomCid
        test eax, eax
        js original
        ret
    original:
        push ebp
        mov ebp, esp
        sub esp, 100h
        jmp dword ptr [cssPickRandomResume]
    }
}

BOOL __stdcall shouldRollExRoute(int cid) {
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive()) return FALSE;
    if (isArcadeMode()) {
        if (g_storyEdition == boss_rush::edition) return FALSE;
        if (g_storyEdition == 1) {
            // MBAC Ver.B: only Neco-Arc Chaos (cid 25) has an Ex route (nechaosex -> DAMIEN / G_CHAOS).
            return (cid == 25) ? TRUE : FALSE;
        }
        if (g_storyEdition == 2) {
            // Re-ACT: strictly isolated — no Ex routes exist in Re-ACT.
            return FALSE;
        }
    }
    // AACC (g_storyEdition == 0) and non-Arcade modes preserve stock AACC Ex routes (NECO=20, RIES=30).
    return (cid == 20 || cid == 30) ? TRUE : FALSE;
}

int __cdecl tryArcadeIntrusion() {
    if (inBossRush()) return requestBossIntrusion();
    // Preserve the AACC-only challenger, including its native qualification.
    // AC's EX table and Re-ACT's Aoko finale are part of their own routes.
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive() || g_storyEdition != 0) return 0;
    return reinterpret_cast<int (__cdecl*)()>(gameImage + kArcadeIntrusionTarget)();
}

__declspec(naked) void exRouteHook() {
    __asm {
        push dword ptr [edi]
        call shouldRollExRoute
        // Both native continuations receive the character ID in EDX.
        mov edx, dword ptr [edi]
        test eax, eax
        jnz roll_ex
        xor eax, eax
        jmp dword ptr [exRouteSkipResume]
    roll_ex:
        jmp dword ptr [exRouteRollResume]
    }
}

void __stdcall onPauseCharacterSelect() {
    resetPrebattle();
    if (isTeamBattleActive() && !isTeamReplayPlayback()) teamBeginCssPhase();
    onSurvivalPauseCharaSelect();
    onTagPauseCharaSelect();
    if (inBossRush()) {
        resetBossRush();
        g_bossRush.beginSelection();
    }
    if (isArcadeMode()) g_resetArcadeRouteOnNextSelect = true;
    gameImage[kVnMenuInitFlag] = 1;
}

__declspec(naked) void pauseCharaSelectHook() {
    __asm {
        pushad
        pushfd
        call onPauseCharacterSelect
        popfd
        popad
        jmp dword ptr [pauseCharaSelectResume]
    }
}

void __fastcall initCssArcadeState(int flag) {
    edition_ui::beginCssVisit();
    // Pause -> Character Select leaves [0x7D7110] set to the previous fighter,
    // causing 0x482EB1 to skip reloading *_table.txt when re-picking that fighter.
    // Reset only when entering CSS from the Pause Menu so Continue preserves stage.
    if (g_resetArcadeRouteOnNextSelect) {
        g_resetArcadeRouteOnNextSelect = false;
        if (isArcadeMode()) {
            reinterpret_cast<void (__fastcall*)(int)>(gameImage + kArcadeRouteStateReset)(-1);
        }
    }
    reinterpret_cast<void (__fastcall*)(int)>(gameImage + kCssRouteInitTarget)(flag);
    if (isTeamCssActive()) configureTeamCss(false);
    else onTagCssEnter();
    repairLocalCursors();
}

int __stdcall rollArcadeRouteTableIndex(int tableCount, DWORD sideOffset) {
    const int nativeRoll = reinterpret_cast<int (__cdecl*)()>(gameImage + kArcadeRouteRngTarget)();
    if (!isArcadeMode() || tableCount <= 1) return nativeRoll;
    // Preserve native RNG determinism during replay playback and netplay.
    if (!offlineBattleContext()) return nativeRoll;
    const unsigned side = (sideOffset == kArcadeRouteStride) ? 1u : 0u;
    const DWORD cid = arcadeFighter(side)[2];
    const DWORD isEx = arcadeRoute(side)[2] == 1 ? 1u : 0u;
    const uint32_t key = (static_cast<uint32_t>(g_storyEdition) << 16)
        | ((cid & 0xFFu) << 1) | isEx;

    uint32_t entropy = static_cast<uint32_t>(nativeRoll) ^ nextRandom();
    LARGE_INTEGER qpc{};
    if (QueryPerformanceCounter(&qpc)) {
        entropy ^= static_cast<uint32_t>(qpc.LowPart)
            ^ (static_cast<uint32_t>(qpc.HighPart) * 2654435761u);
    }
    entropy ^= entropy >> 16;
    entropy *= 0x85EBCA6Bu;
    entropy ^= entropy >> 13;
    entropy *= 0xC2B2AE35u;
    entropy ^= entropy >> 16;

    int pick = 0;
    auto& previous = g_lastArcadeTable.try_emplace(key, -1).first->second;
    if (previous >= 0 && previous < tableCount) {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount - 1));
        if (pick >= previous) ++pick;
    } else {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount));
    }
    previous = pick;
    return pick;
}

__declspec(naked) int __cdecl routeTableRngHook() {
    __asm {
        push ebx
        push edi
        call rollArcadeRouteTableIndex
        ret
    }
}

struct DialogueVoiceDuration {
    const char* cue;
    DWORD frames;
};

__declspec(naked) void drawTexturedQuad() {
    __asm {
        test edx, edx
        jz empty_texture
        mov eax, dword ptr [edx]
        test eax, eax
        jz empty_texture
        cmp dword ptr [eax + 8], 0
        jne draw_texture
        cmp dword ptr [eax + 0Ch], 0
        je empty_texture
    draw_texture:
        jmp dword ptr [gameDrawQuad]
    empty_texture:
        xor eax, eax
        ret
    }
}
constexpr DialogueVoiceDuration dialogueDurations[] = {
#include "dialogue_audio.inc"
};

struct DialogueVoicePage {
    DWORD duration = 0;
    const DWORD* slot = nullptr;
    const void* sound = nullptr;
};

DialogueVoicePage dialoguePage;

void __stdcall beginDialogueVoice(const char* path) {
    dialoguePage = {};
    constexpr char prefix[] = ".\\se\\story_se\\";
    if (!path || _strnicmp(path, prefix, sizeof(prefix) - 1) != 0) return;
    char cue[80];
    const char* leaf = path + sizeof(prefix) - 1;
    const size_t len = strnlen_s(leaf, sizeof(cue));
    if (len == sizeof(cue)) return;
    memcpy(cue, leaf, len + 1);
    if (char* ext = strrchr(cue, '.')) *ext = '\0';
    size_t low = 0, high = _countof(dialogueDurations);
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        const int order = _stricmp(cue, dialogueDurations[mid].cue);
        if (order == 0) {
            dialoguePage.duration = dialogueDurations[mid].frames;
            return;
        }
        if (order < 0) high = mid;
        else low = mid + 1;
    }
}

__declspec(naked) void dialogueVoiceHook() {
    __asm {
        push ecx
        push ecx
        call beginDialogueVoice
        pop ecx
        push dword ptr [dialogueVoiceResume]
        jmp dword ptr [dialogueVoiceStart]
    }
}

const void* dialogueSound() {
    return *reinterpret_cast<const void* const*>(gameImage + 0x3D4500);
}

constexpr int kEndingTimeMarker = 10000;
constexpr int kLastEndingCue = 7200;

struct EndingAudioClock {
    BgmCursor cursor;
    DWORD sampledTick = 0, audioTick = 0;
    DWORD lastGoodTick = 0;
    int track = 0;
};

EndingAudioClock endingClock;

DWORD storyTick() {
    return *reinterpret_cast<const DWORD*>(gameImage + 0x3CF17C);
}

void __stdcall beginStoryBgm(int track) {
    reactEndingLineMarker = 0;
    endingClock = {};
    if (g_storyEdition != 2 || track < 103 || track > 120 || !isArcadeMode()) return;
    endingClock.sampledTick = storyTick();
    endingClock.lastGoodTick = endingClock.sampledTick;
    endingClock.track = track;
}

__declspec(naked) void storyBgmHook() {
    __asm {
        push ecx
        push ecx
        call beginStoryBgm
        pop ecx
        jmp dword ptr [storyBgmStart]
    }
}

DWORD endingPlaybackTick() {
    auto& clock = endingClock;
    const DWORD tick = storyTick();
    const DWORD elapsed = tick - clock.sampledTick;
    clock.sampledTick = tick;
    // Story frame counters may reset. Never turn a backwards step into a
    // multi-billion-frame wait skip. Use frames only while sound is absent.
    const DWORD fallback = clock.audioTick + (elapsed <= kLastEndingCue ? elapsed : 0);
    auto& cursor = clock.cursor;
    auto* previous = cursor.buffer;
    const DWORD gap = tick - clock.lastGoodTick;
    if (*reinterpret_cast<const int*>(gameImage + 0x3CF218) != clock.track ||
        !cursor.sample(gap <= kLastEndingCue ? gap : 0)) {
        clock.audioTick = fallback;
        return fallback;
    }
    if (previous && previous != cursor.buffer) {
        // A replacement ring's position has no relation to the old origin.
        // Keep the current timestamp and count subsequent play-cursor deltas.
        cursor.playedBytes = (uint64_t(fallback) * cursor.bytesPerSecond + 59) / 60;
    }
    clock.lastGoodTick = tick;
    const DWORD played = cursor.time(60);
    if (played > clock.audioTick) clock.audioTick = played;
    return clock.audioTick;
}

bool hasEndingTime(int marker) {
    return marker <= -kEndingTimeMarker && marker >= -kEndingTimeMarker - kLastEndingCue;
}

BOOL __stdcall waitForEndingTimestamp(int marker) {
    if (!endingClock.track || g_storyEdition != 2 || !hasEndingTime(marker)) return FALSE;
    if (endingPlaybackTick() < static_cast<DWORD>(-marker - kEndingTimeMarker)) return TRUE;
    *reinterpret_cast<int*>(gameImage + kStoryWaitRva) = 0;
    return FALSE;
}

__declspec(naked) void storyWaitHook() {
    __asm {
        mov eax, dword ptr [storyWaitAddress]
        mov eax, dword ptr [eax]
        test eax, eax
        jns resume_wait
    }
    MBAACC_SAVE_STATE
    __asm {
        push eax
        call waitForEndingTimestamp
        test eax, eax
        jnz audio_wait
    }
    MBAACC_RESTORE_STATE
    __asm {
        mov eax, dword ptr [storyWaitAddress]
        mov eax, dword ptr [eax]
        test eax, eax
    resume_wait:
        jmp dword ptr [storyWaitResume]
    audio_wait:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [storyWaitActive]
    }
}

bool timedReactEndingLine(const DWORD* slot) {
    return gameImage && reactEndingLineMarker && g_storyEdition == 2
        && *reinterpret_cast<const DWORD*>(gameImage + 0x3CDD04) == 4
        && reinterpret_cast<const BYTE*>(slot) == gameImage + 0x3CDDC4 + 4 * 0x58;
}

BOOL __stdcall prepareEndingLine(int slot, int marker) {
    reactEndingLineMarker = 0;
    if (slot != 4 || g_storyEdition != 2 || !isArcadeMode() ||
        !(hasEndingTime(marker) || (marker < 0 && marker >= -900)))
        return FALSE;
    const int track = *reinterpret_cast<const int*>(gameImage + 0x3CF218);
    if (track < 103 || track > 120 || (hasEndingTime(marker) && endingClock.track != track)) return FALSE;
    reactEndingLineMarker = marker;
    return TRUE;
}

__declspec(naked) void endingLineHook() {
    __asm {
        mov edx, dword ptr [esp + 44h]
        push ecx
        push edx
        push ecx
        call prepareEndingLine
        pop ecx
        test eax, eax
        jz native_line
        mov dword ptr [esp + 44h], 0
    native_line:
        push dword ptr [endingLineResume]
        jmp dword ptr [endingLineSlot]
    }
}

// Big-endian carrier words in bitmap-kor.json. Keep the native texture grid
// at 24 px for Win/Story screens; the screen-space pens and Korean command-list
// texture cursor use these advances.
constexpr int korProportionalAdvance(uint16_t sjisCode) noexcept {
    switch (sjisCode) {
    case 0x8140: case 0x8143: case 0x8144: case 0x8146: case 0x8147:
    case 0x8165: case 0x8166: case 0xEEFB:
        return 9;
    case 0x8149: case 0x8169: case 0x816A: case 0x816D: case 0x816E:
    case 0x8167: case 0x8168: case 0xEEFC: case 0xF040: case 0x8145:
        return 12;
    case 0x8148: case 0x815D: case 0x815E: case 0x8160:
        return 14;
    case 0x8250: case 0x8268: case 0x8289: case 0x828C:
    case 0x828A: case 0x8294: case 0x8286: case 0x8292:
        return 11;
    case 0x8276: case 0x826C: case 0x8297: case 0x828D: case 0x8193:
        return 18;
    case 0x81DD: case 0x8740: case 0x8741: case 0x8742: case 0x8743: case 0x8744:
        return 24;
    default:
        return (sjisCode >= 0x824F && sjisCode <= 0x8258) ||
               (sjisCode >= 0x8260 && sjisCode <= 0x8279) ||
               (sjisCode >= 0x8281 && sjisCode <= 0x829A) ? 15 : 22;
    }
}

int __fastcall korCommandListAdvance(int height, int consumed, const BYTE* text, int stockAdvance) noexcept {
    if (i18n::activeLang() == AppLang::Kor && height == 0x20 && consumed == 2 && text) {
        const uint16_t code = static_cast<uint16_t>((static_cast<uint16_t>(text[0]) << 8) | text[1]);
        return korProportionalAdvance(code);
    }
    return stockAdvance;
}

// RVA 0x06FF6F (9 bytes): movzx eax, word ptr [esp+0x2A]; add [esp+0x10], eax.
// Gated strictly on Korean Command List (height=0x20, 2-byte glyph); all other
// languages and callers (Win Screen height=0x200) keep stock advance untouched.
__declspec(naked) void korCommandListStepHook() {
    __asm {
        pushfd
        pushad
        mov ebx, esp
        mov ecx, dword ptr [ebp + 0x0C]
        mov edx, edi
        movzx eax, word ptr [ebx + 0x52]
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        cld
        push eax
        push esi
        call korCommandListAdvance
        add dword ptr [ebx + 0x38], eax
        fxrstor [esp]
        mov esp, ebx
        popad
        popfd
        ret
    }
}

// activeLang() is the published language mirror. Keep these per-glyph
// callbacks integer-only, without taking a reference to the locale snapshot.
int __fastcall winScreenStep(uint16_t code, int drawWidth) noexcept {
    return i18n::activeLang() == AppLang::Kor
        ? (korProportionalAdvance(code) * drawWidth + 12) / 24 : drawWidth;
}

__declspec(naked) void korWinStepHook() {
    __asm {
        push ecx
        push edx
        movzx ecx, word ptr [esp + 48h]  // original +3C, return PC and two pushes
        mov edx, edi
        call winScreenStep
        pop edx
        pop ecx
        add esi, eax                     // preserve EDI for the next quad
        mov eax, dword ptr [esp + 30h]   // original +2C, stock source step
        ret
    }
}

// Slot 0 leaves the English width accumulator at [ebp-1C] unused. The
// native loop initializes it per page. Column [ebp-18] still selects UVs.
void __fastcall updateKorStoryX(int* x, uint16_t code) noexcept {
    if (i18n::activeLang() == AppLang::Kor)
        *x = code == 0x0D0A ? 0 : *x + korProportionalAdvance(code);
}

__declspec(naked) void korStoryBreakHook() {
    __asm {
        pushfd
        pushad
        lea ecx, [ebp - 1Ch]
        mov edx, 0D0Ah
        call updateKorStoryX
        popad
        popfd
        mov dword ptr [ebp - 18h], 0
        ret
    }
}

__declspec(naked) void korStoryStepHook() {
    __asm {
        pushfd
        pushad
        lea ecx, [ebp - 1Ch]
        movzx edx, word ptr [ebp - 4Ch]
        call updateKorStoryX
        popad
        popfd
        inc dword ptr [ebp - 18h]        // INC preserves the incoming CF
        mov edx, dword ptr [ebp - 14h]
        ret
    }
}

int __fastcall storyScreenOffset(int drawWidth, int column, int x) noexcept {
    return i18n::activeLang() == AppLang::Kor
        ? (x * drawWidth + 12) / 24 : column * drawWidth;
}

__declspec(naked) void korStoryXHook() {
    __asm {
        push edx
        push dword ptr [ebp - 1Ch]
        mov edx, dword ptr [ebp - 18h]
        mov ecx, ebx
        call storyScreenOffset
        mov edx, dword ptr [edi - 20h]
        mov ecx, dword ptr [ebp - 18h]
        mov edi, eax
        mov eax, edx
        pop edx
        mov dword ptr [ebp - 40h], eax
        add edi, eax                     // stock 00515004 adds the screen offset
        ret
    }
}

__declspec(naked) void korStoryTriangleHook() {
    __asm {
        push eax
        push ecx
        push edx
        push dword ptr [ebp - 1Ch]
        mov edx, esi
        mov ecx, ebx
        call storyScreenOffset
        mov ebx, eax
        pop edx
        pop ecx
        pop eax
        add ebx, dword ptr [edi - 20h]   // stock 005153D2 adds [ebp-20]
        ret
    }
}

void __stdcall bindDialogueVoice(const DWORD* slot) {
    if (!dialoguePage.duration || dialoguePage.slot || !slot[4] || !gameImage) return;
    const DWORD side = *reinterpret_cast<const DWORD*>(gameImage + 0x3CDD04);
    if (side > 1 || reinterpret_cast<const BYTE*>(slot) != gameImage + 0x3CDDC4 + side * 0x58)
        return;
    const void* sound = dialogueSound();
    if (sound) {
        dialoguePage.slot = slot;
        dialoguePage.sound = sound;
    }
}

__declspec(naked) void dialogueGlyphHook() {
    __asm {
        mov eax, dword ptr [esp + 14h]
        cmp dword ptr [eax + 4], 0
        je native_step
        pushad
        push esi
        call bindDialogueVoice
        popad
    native_step:
        mov eax, dword ptr [esp + 14h]
        cmp dword ptr [eax + 4], 0
        jmp dword ptr [dialogueGlyphResume]
    }
}

DWORD __stdcall computeDialogueWaitLimit(const DWORD* slotState) {
    if (timedReactEndingLine(slotState)) {
        const DWORD end = static_cast<DWORD>(-reactEndingLineMarker);
        const DWORD wait = hasEndingTime(reactEndingLineMarker)
            ? (endingPlaybackTick() >= end - kEndingTimeMarker ? 0 : 0x7FFFFFFF)
            : end;
        return 0x80000000u | wait;
    }
    if (gameImage && dialoguePage.slot == slotState && dialoguePage.sound
        && dialoguePage.sound == dialogueSound()) return 30;
    // Stock waits only 120 frames (2.0s) when a line has no voice; scale cleanly with text length.
    const DWORD chars = slotState ? slotState[4] : 0;
    DWORD limit = 120 + chars * 9;
    if (limit < 270) limit = 270;
    if (limit > 480) limit = 480;
    return limit;
}

__declspec(naked) void dialogueAutoWaitHook() {
    __asm {
        inc dword ptr [esi + 8]
        push esi
        call computeDialogueWaitLimit
        test eax, eax
        js timed_ending
        mov ecx, 2
        cmp dword ptr [esi + 8], eax
        cmovg edi, ecx
        jmp dword ptr [dialogueAutoWaitResume]
    timed_ending:
        and eax, 7FFFFFFFh
        mov ecx, 2
        cmp dword ptr [esi + 8], eax
        jb waiting
        mov edi, ecx
        mov dword ptr [esi - 14h], 0
    waiting:
        jmp dword ptr [endingTimedWaitResume]
    }
}

constexpr char virtualOp[] = ".\\Movie\\mbaacc_selected.mpeg";
const wchar_t* opMovieAlias(const char* path) noexcept {
    return !strcmp(path, virtualOp) && g_opMoviePath[0] ? g_opMoviePath : nullptr;
}
const char* __stdcall selectRandomOpMovie() noexcept {
    constexpr auto stock = ".\\Movie\\MBAA_OP.mpeg";
    try {
        const auto s = i18n::current();
        if (!s->catalog) return stock;
        const auto& c = *s->catalog;
        const auto& movies = c.opMovies();
        std::vector<const wchar_t*> available;
        available.reserve(movies.size() + 1);
        bool previousAvailable = false;
        const auto consider = [&](const std::wstring& relative, const std::wstring& path, uint64_t expected) {
            if (path.size() >= MAX_PATH || !i18n::regularFile(c.gameDirectory, relative)) return;
            i18n::FileHandle check{CreateFileW(path.c_str(), GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
            LARGE_INTEGER size{};
            if (check.value == INVALID_HANDLE_VALUE || !GetFileSizeEx(check.value, &size) ||
                size.QuadPart <= 0 || (expected && uint64_t(size.QuadPart) != expected)) return;
            // Indices shift when files disappear. Exclude the previous path before drawing.
            if (path == g_opMoviePath) previousAvailable = true;
            else available.push_back(path.c_str());
        };
        constexpr auto stockRelative = L"Movie\\MBAA_OP.mpeg";
        const auto stockPath = c.gameDirectory + stockRelative;
        consider(stockRelative, stockPath, 0);
        for (const auto* record : movies) consider(record->relative, record->physical, record->bytes);
        if (available.empty()) return previousAvailable ? virtualOp : stock;
        // The low bit of nextRandom alternates, so scale with the high bits.
        const size_t index = size_t((uint64_t(nextRandom()) * available.size()) >> 32);
        const auto* path = available[index];
        if (!wcscpy_s(g_opMoviePath, path)) return virtualOp;
    } catch (...) { i18n::report("Using stock OP"); }
    return stock;
}

__declspec(naked) void opMoviePlayHook() {
    __asm {
        push ecx
        call selectRandomOpMovie
        pop ecx
        push ecx
        push eax
        call dword ptr [opMoviePlayFunc]
        jmp dword ptr [opMovieResume]
    }
}

void cleanupMenuOwnership(DWORD screen) noexcept {
    dispatchBossExit(screen);
    screen = battleWord(kVnCurrentScreen);
    const bool mainMenu = screen == 25;
    if (screen == 20 || screen == 26 || mainMenu || screen == 2) resetPrebattle();
    teamScreenChanged(screen);
    if (g_tag.menuPage && (!mainMenu || !storyCtxGlobalAddr || !*reinterpret_cast<void**>(storyCtxGlobalAddr)))
        g_tag.clearMenuPointers();
    if (screen == 26 && g_tag.replay.playbackOwned) endTagReplayPlaybackToBrowser();
    if (!mainMenu && screen != 2) return;

    g_expandedGrid = false;
    // Only a direct return to Main Menu should restore the originating submenu.
    setStoryEdition(0);
    const bool survival = isSurvivalActive();
    const bool tagBattle = isTagActive();
    if (survival) abortSurvivalSession();
    if (survival || !mainMenu) g_survival.returnToSurvival = mainMenu;
    if (!mainMenu) abortTagReplayAll(false);
    else if (tagBattle || g_tag.replay.browserOwned) abortTagReplayAll(true);
}

void __cdecl tickMenuWithVn() {
    ensureThreadStackGuarantee();
    const bool h12Active = isHeroine12Active();
    if (!g_vn.menuPaused && !g_vn.waitForPadRelease &&
        g_drama.requested < 0 && g_drama.playing < 0 && !h12Active && !g_heroine12.waitForRelease) {
        g_vn.clearPadEdges();
        if (tickTagMenuCapturePre()) return;
        reinterpret_cast<void (__cdecl*)()>(gameImage + kVnMenuTickTarget)();
        auto* context = *reinterpret_cast<void**>(storyCtxGlobalAddr);
        if (!context || *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) != 25) {
            if (g_tag.menuPage) g_tag.clearMenuPointers();
            g_team.page = nullptr;
            return;
        }
        const auto selectPage = reinterpret_cast<void(__thiscall*)(void*, const char*, int)>(
            gameImage + kSelectMenuPage);
        if (g_drama.returnToStory || g_heroine12.returnToStory) {
            selectPage(context, "MENU_STORY", 1);
            g_drama.returnToStory = false;
            g_heroine12.returnToStory = false;
        } else if (g_survival.returnToSurvival) {
            selectPage(context, kSurvivalMenuPage, 1);
            g_survival.returnToSurvival = false;
        } else if (g_team.returnToMenu) {
            selectPage(context, kTeamMenuPage, 1);
            g_team.returnToMenu = false;
        } else if (g_tag.session.returnToTagMenu) {
            selectPage(context, kTagMenuPage, 1);
            g_tag.session.returnToTagMenu = false;
        }
        tickTagMenuSyncPost();
        tickTeamMenu();
        return;
    }
    if (g_drama.playing >= 0) drawDramaStage();
    auto* input = *reinterpret_cast<BYTE**>(gameImage + 0x1CA9B8);
    const auto* provider = *reinterpret_cast<const void* const*>(gameImage + 0x3D4DF4);
    if (!input || !provider) {
        g_vn.waitForPadRelease = false;
        g_vn.clearPadEdges();
        g_heroine12.waitForRelease = false;
        g_heroine12.clearPadEdges();
        if (g_drama.requested >= 0 || g_drama.playing >= 0) {
            const BYTE* empty[] = {nullptr, nullptr};
            tickDramaControls(empty);
        }
        return;
    }
    // Run the same poll and mapping as the stock menu, without updating its selection.
    using PollInput = void (__thiscall*)(void*);
    reinterpret_cast<PollInput>(gameImage + kVnMenuPoll)(input);
    reinterpret_cast<PollInput>(gameImage + kVnMenuMap)(input);
    const BYTE* ports[] = {input + 0x518, input + 0x544};
    if (g_drama.requested >= 0 || g_drama.playing >= 0) {
        tickDramaControls(ports);
        return;
    }
    constexpr unsigned kDirBits = vn_ingame::menuInputBit(vn_ingame::PadInput::Up) |
                                  vn_ingame::menuInputBit(vn_ingame::PadInput::Down) |
                                  vn_ingame::menuInputBit(vn_ingame::PadInput::Left) |
                                  vn_ingame::menuInputBit(vn_ingame::PadInput::Right);
    if (h12Active || g_heroine12.waitForRelease) {
        const bool enterHeld = GetAsyncKeyState(VK_RETURN) < 0;
        unsigned held0 = vn_ingame::padMenuHeld(ports[0], g_heroine12.padPrevPortDirs[0], false);
        unsigned held1 = vn_ingame::padMenuHeld(ports[1], g_heroine12.padPrevPortDirs[1], false);
        g_heroine12.padPrevPortDirs[0] = held0 & kDirBits;
        g_heroine12.padPrevPortDirs[1] = held1 & kDirBits;
        // Map START (port[3]) to Back/Pause, except while Enter (default 2P START = DIK_RETURN)
        // is held or still releasing from DirectInput.
        for (unsigned p = 0; p < 2; ++p) {
            const bool startHeld = (ports[p][3] & 1) != 0;
            if (!startHeld) g_heroine12.suppressStartOnEnter[p] = false;
            else if (enterHeld) g_heroine12.suppressStartOnEnter[p] = true;
            if (startHeld && !enterHeld && !g_heroine12.suppressStartOnEnter[p]) {
                (p == 0 ? held0 : held1) |= vn_ingame::menuInputBit(vn_ingame::PadInput::Back);
            }
        }
        g_heroine12.padHeld = held0 | held1;
        if (g_heroine12.waitForRelease) {
            const bool padHeld = vn_ingame::menuPadHeld(ports[0]) || vn_ingame::menuPadHeld(ports[1]) ||
                                 ((ports[0][3] | ports[1][3]) & 1) != 0;
            const bool keyNavHeld = enterHeld || (GetAsyncKeyState(VK_ESCAPE) < 0) ||
                                    (GetAsyncKeyState(VK_SPACE) < 0) || (GetAsyncKeyState('Z') < 0) ||
                                    (GetAsyncKeyState('X') < 0) || (GetAsyncKeyState(VK_BACK) < 0) ||
                                    (GetAsyncKeyState(VK_UP) < 0) || (GetAsyncKeyState(VK_DOWN) < 0) ||
                                    (GetAsyncKeyState(VK_LEFT) < 0) || (GetAsyncKeyState(VK_RIGHT) < 0) ||
                                    (GetAsyncKeyState('W') < 0) || (GetAsyncKeyState('A') < 0) ||
                                    (GetAsyncKeyState('S') < 0) || (GetAsyncKeyState('D') < 0);
            g_heroine12.waitForRelease = padHeld || keyNavHeld;
            g_heroine12.padFreshEdges = 0;
            return;
        }
        if (g_heroine12.openRequested) {
            g_heroine12.padFreshEdges = 0;
            return;
        }
        unsigned edges = vn_ingame::menuFreshEdges(ports[0], false) |
                         vn_ingame::menuFreshEdges(ports[1], false);
        for (unsigned p = 0; p < 2; ++p) {
            if ((ports[p][3] & 2) && !enterHeld && !g_heroine12.suppressStartOnEnter[p])
                edges |= vn_ingame::menuInputBit(vn_ingame::PadInput::Back);
        }
        g_heroine12.padFreshEdges |= edges;
        return;
    }
    const bool horizontalOnly = g_vn.overlay && g_vn.overlay->titleMenuOpen();
    const unsigned held0 = vn_ingame::padMenuHeld(ports[0], g_vn.padPrevPortDirs[0], horizontalOnly);
    const unsigned held1 = vn_ingame::padMenuHeld(ports[1], g_vn.padPrevPortDirs[1], horizontalOnly);
    g_vn.padPrevPortDirs[0] = held0 & kDirBits;
    g_vn.padPrevPortDirs[1] = held1 & kDirBits;
    g_vn.padHeld = held0 | held1;
    if (g_vn.waitForPadRelease) {
        const bool keyNavHeld = (GetAsyncKeyState(VK_RETURN) < 0) || (GetAsyncKeyState(VK_ESCAPE) < 0) ||
                                (GetAsyncKeyState(VK_UP) < 0) || (GetAsyncKeyState(VK_DOWN) < 0) ||
                                (GetAsyncKeyState(VK_LEFT) < 0) || (GetAsyncKeyState(VK_RIGHT) < 0);
        g_vn.waitForPadRelease = vn_ingame::menuPadHeld(ports[0]) || vn_ingame::menuPadHeld(ports[1]) || keyNavHeld;
        g_vn.padFreshEdges = 0;
        return;
    }
    if (g_vn.openRequested) {
        g_vn.padFreshEdges = 0;
        return;
    }
    g_vn.padFreshEdges |= vn_ingame::menuFreshEdges(ports[0], horizontalOnly) |
                          vn_ingame::menuFreshEdges(ports[1], horizontalOnly);
}

void __stdcall onD3dBeforeReset() {
    lostLocaleDevice();
    {
        std::lock_guard<std::mutex> overlayLock(overlayDeviceMutex);
        if (g_drama.presentation) g_drama.presentation->releaseTexture();
        if (g_vn.overlay) g_vn.overlay->releaseTexture();
        if (g_heroine12.player) g_heroine12.player->releaseTexture();
    }
}

bool shikiBossRushGAkihaPreFightDialogue() {
    if (!g_bossRush.regularMatchActive() || !ownsRushRun() || g_bossRush.playerActor != boss_rush::shikiId)
        return false;
    const auto* r = arcadeRoute(g_bossRush.side);
    return r[0] == boss_rush::gAkihaRouteIndex && !r[kRushIntrusion] &&
        arcadeFighter(g_bossRush.side ^ 1u)[2] == boss_rush::gAkihaId;
}

struct IntroPair {
    BYTE* shiki = nullptr;
    BYTE* akiha = nullptr;
    bool valid() const noexcept { return shiki && akiha; }
};

IntroPair introPair() noexcept {
    IntroPair pair;
    if (!shikiBossRushGAkihaPreFightDialogue() || battleWord(0x1BC324) || battleWord(kVnCurrentScreen) != 1)
        return pair;
    for (unsigned slot = 0; slot < 4; ++slot) {
        BYTE* body = tagFighterBody(slot);
        if (!body[-4] || body[0x174]) continue;
        if (body[1] == boss_rush::shikiId && body[0x2F0] == g_bossRush.side) pair.shiki = body;
        if (body[1] == boss_rush::gAkihaId && body[0x2F0] == (g_bossRush.side ^ 1u)) pair.akiha = body;
    }
    return pair;
}

boss_rush::GAkihaIntroContext introContext(const IntroPair& pair) noexcept {
    const auto* r = arcadeRoute(g_bossRush.side);
    const auto* row = r + 3 + 9 * boss_rush::gAkihaRouteIndex;
    return {g_bossRush, g_bossRush.side, r[0], r[1], row[4], battleWord(0x1BC324),
            pair.valid() ? pair.akiha[1] : ~0u, static_cast<int>(row[7])};
}

// Native pattern and frame arrays can be strided records or pointer tables.
namespace intro {
using Cmd = const int*;
template<class T> T at(const BYTE* b, unsigned off) noexcept {
    return i18n::readUnaligned<T>(b + off);
}
const BYTE* element(const DWORD* t, DWORD i) noexcept {
    if (!t || !t[1] || i >= t[3] || (!t[0] && !t[2])) return nullptr;
    return t[0] ? reinterpret_cast<const BYTE* const*>(t[1])[i] :
                  reinterpret_cast<const BYTE*>(t[1]) + i * t[2];
}
const DWORD* frames(const BYTE* b, DWORD pat) noexcept {
    const auto* ref = at<const DWORD* const*>(b, 0x32C);
    const BYTE* p = ref && *ref ? element(reinterpret_cast<const DWORD*>((*ref)[1]), pat) : nullptr;
    return p ? at<const DWORD*>(p, 0x34) : nullptr;
}
const BYTE* frame(const BYTE* b, DWORD pat, DWORD f) noexcept { return element(frames(b, pat), f); }
bool on(const BYTE* b, DWORD pat, DWORD f) noexcept {
    return at<DWORD>(b, 0x0C) == pat && at<DWORD>(b, 0x10) == f;
}
Cmd command(const BYTE* f, unsigned index, bool ef = true) noexcept {
    if (!f || index >= f[ef ? 0x41 : 0x40]) return nullptr;
    const auto* v = at<Cmd const*>(f, ef ? 0x48 : 0x44);
    return v ? v[index] : nullptr;
}
int commandIndex(const BYTE* b, Cmd cmd, bool ef) noexcept {
    const auto* f = at<const BYTE*>(b, 0x31C);
    if (!f || !cmd || f != frame(b, at<DWORD>(b, 0x0C), at<DWORD>(b, 0x10))) return -1;
    for (unsigned i = 0; i < f[ef ? 0x41 : 0x40]; ++i)
        if (command(f, i, ef) == cmd) return static_cast<int>(i);
    return -1;
}
bool matches(Cmd c, std::initializer_list<int> signature) noexcept {
    return c && std::equal(signature.begin(), signature.end(), c);
}
bool ends(const BYTE* b, DWORD pat, DWORD f) noexcept {
    return matches(command(frame(b, pat, f), 0), {6, 254});
}
bool fighter(unsigned slot, DWORD cid) noexcept {
    if (slot >= 4) return false;
    const auto* b = tagFighterBody(slot);
    return b[-4] && b[0] == slot && b[1] == cid && b[0x2F0] == (slot & 1) &&
           b[5] < 0xF0 && at<DWORD>(b, 0x32C) != 0;
}
bool starter(unsigned side) noexcept {
    const unsigned s = g_prebattle.starterSlot[side];
    return fighter(s, g_prebattle.starterCid[side]) && tagTeamInfo(side)[0] == s &&
           !tagFighterBody(s)[0x174];
}
bool poolObject(const BYTE* b) noexcept {
    const DWORD delta = reinterpret_cast<DWORD>(b) - reinterpret_cast<DWORD>(gameImage + 0x2E28F4);
    return delta < 1000 * 0x33Cu && !(delta % 0x33C) && b[-4] && b[5] >= 0xF0 && !b[0x2F1];
}
bool ownedChild(const BYTE* b, const BYTE* root) noexcept {
    if (!poolObject(b) || at<const BYTE*>(b, 0x2C8) != root || b[0] != root[0] ||
        b[0x2F0] != root[0x2F0] || at<DWORD>(b, 0x32C) != at<DWORD>(root, 0x32C)) return false;
    const auto* parent = at<const BYTE*>(b, 0x2CC);
    return parent == root || (poolObject(parent) && at<const BYTE*>(parent, 0x2C8) == root &&
                              at<DWORD>(parent, 0x32C) == at<DWORD>(root, 0x32C));
}
bool inRound() noexcept {
    const auto& m = g_introMatch;
    const auto phase = gameImage[0x1CA79A];
    return g_introHot && g_prebattle.active && m.generation == g_prebattle.matchGeneration &&
           !battleWord(0x1BC324) && (phase == 2 || (phase < 2 && m.initializing == m.generation)) &&
           battleWord(kVnCurrentScreen) == 1 && battleWord(0x1CA794) == m.load.mode &&
           battleWord(0x3E9B94) == m.load.recording && !gameImage[0x1C444E] && !battleWord(0x1BF840) &&
           m.load.tag == isTagBattleActive() && !isTeamActive() && !isTeamReplayOwned() &&
           !isSurvivalActive() && !g_storyEdition && offlineBattleContext();
}
int owner(const BYTE* b) noexcept {
    if (!inRound() || !b || b[0x2F0] > 1) return -1;
    const auto side = b[0x2F0];
    if (!starter(side)) return -1;
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    return b == root || ownedChild(b, root) ? side : -1;
}
bool opponent(unsigned side, DWORD cid) noexcept {
    const auto slot = g_prebattle.opponentStarterSlot(side);
    return slot < 4 && cid == g_prebattle.opponentStarterCid(side) &&
           fighter(slot, cid) && starter(side ^ 1u);
}

struct Child {
    BYTE* body = nullptr;
    DWORD pat = 0;
    BYTE stamp = 0;
};
struct Voice { DWORD index = 0; void* sound = nullptr; };
struct Events {
    Child children[3]{};
    Voice voices[8]{};
    unsigned count = 0;
    bool partnerCue = false, mainCue = false, ended = false;
};
Events events[2];
void releaseChildren(unsigned side) noexcept {
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    for (auto& saved : events[side].children) {
        BYTE* b = saved.body;
        saved.body = nullptr;
        if (b && ownedChild(b, root) && b[-3] == saved.stamp && at<DWORD>(b, 0x0C) == saved.pat &&
            at<const BYTE*>(b, 0x2CC) == root)
            reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + 0x0AA1F0)(b);
    }
}
void* voice(unsigned slot, unsigned v) noexcept {
    if (slot >= 4 || v >= 250) return nullptr;
    return at<void*>(gameImage, 0x3D2D90 + 4 * (400 + slot * 250 + v));
}
void remember(unsigned slot, unsigned v) noexcept {
    void* sound = voice(slot, v);
    if (!sound) return;
    auto& e = events[slot & 1];
    const DWORD index = 400 + slot * 250 + v;
    for (unsigned i = 0; i < e.count; ++i) if (e.voices[i].index == index) return;
    if (e.count < std::size(e.voices)) e.voices[e.count++] = {index, sound};
}
void stopVoices(unsigned side) noexcept {
    const auto& e = events[side];
    for (unsigned i = 0; i < e.count; ++i) {
        const auto& v = e.voices[i];
        if (at<void*>(gameImage, 0x3D2D90 + 4 * v.index) != v.sound) continue;
        gameImage[0x3D47B0 + v.index] = 0;
        // Same stop method as 4B64C8, restricted to this intro's own cues.
        const auto* methods = *reinterpret_cast<const DWORD* const*>(v.sound);
        reinterpret_cast<void(__thiscall*)(void*)>(methods[1])(v.sound);
    }
}

bool hasPoolSpace(unsigned needed) noexcept {
    const auto* p = gameImage + 0x2E28F0;
    for (unsigned i = 0; i < 1000; ++i, p += 0x33C) if (!*p && !--needed) return true;
    return false;
}
bool duo(unsigned side, unsigned cid) noexcept {
    return g_prebattle.modeKind == IntroMode::VsLocal && (cid == 34 || cid == 35) &&
           fighter(side + 2, cid) && tagTeamInfo(side)[3] == 1 &&
           at<DWORD>(tagFighterBody(side), 0x32C) != at<DWORD>(tagFighterBody(side + 2), 0x32C);
}

// Admit a coupled choice only if both scripts and all required banks exist.
bool available(unsigned side) noexcept {
    const unsigned slot = g_prebattle.starterSlot[side], cid = g_prebattle.starterCid[side];
    const auto id = g_prebattle.sideVariant[side];
    const auto* b = tagFighterBody(slot);
    const auto* partner = tagFighterBody(side + 2);
    switch (id) {
    case IntroId::AkihaKohaku_ReactMbac:
    case IntroId::AkihaKohaku_Mb2002: {
        const bool react = id == IntroId::AkihaKohaku_ReactMbac;
        if (cid == 3) return voice(slot, react ? 52 : 248) && frame(b, 50, 8) && ends(b, 50, 26) &&
            matches(command(frame(b, 50, 0), 0, false), {8,0,256,0,0,0,0,0,1});
        return cid == 6 && voice(slot, react ? 226 : 225) && frame(b, 49, 1) && ends(b, 50, 11);
    }
    case IntroId::AkaAkihaShiki_Mb2002: return voice(slot, 248) && frame(b, 50, 1);
    case IntroId::ShikiArc_Mb2002:
    case IntroId::ShikiArc_ReactMbac: {
        const bool mb = id == IntroId::ShikiArc_Mb2002;
        if (cid == 7) return voice(slot, mb ? 248 : 237) && frame(b, 49, 1);
        return cid == 1 && voice(slot, mb ? 46 : 248) && frame(b, 50, 44);
    }
    case IntroId::ShikiNanaya_Mb2002:
    case IntroId::ShikiNanaya_ReactMbac:
        if (cid == 15) return voice(slot, 240) && voice(slot, 241) && ends(b, 51, 13);
        return cid == 7 && voice(slot, id == IntroId::ShikiNanaya_Mb2002 ? 249 : 236) && frame(b, 49, 10);
    case IntroId::HisuiShiki_Legacy: return voice(slot, 248) && frame(b, 50, 10);
    case IntroId::GAkihaShiki_React:
        return cid == 16 ? voice(slot, 95) && frame(b, 50, 1) : cid == 7 && ends(b, 48, 7);
    case IntroId::NeroG666_Mbac: return voice(slot, 52) && frame(b, 50, 17) && ends(b, 46, 10);
    case IntroId::MiyakoRare_Mb2002: {
        const auto* start = frame(b, 992, 0);
        return voice(slot, 41) && start && start[0x41] == 3 && ends(b, 992, 16) &&
            matches(command(start, 0), {1,80,0,0,0,1}) && matches(command(start, 1), {1,81}) &&
            matches(command(start, 2), {1,82,-128,0,0,1}) && frame(b, 80, 11) && frame(b, 81, 2) &&
            matches(command(frame(b, 82, 13), 0), {9,1,41}) && frame(b, 82, 22);
    }
    case IntroId::MechHisuiRare_Legacy:
        return voice(slot, 45) && voice(slot, 46) && ends(b, 992, 3) &&
            matches(command(frame(b, 992, 0), 1), {1,993,29,0,0,1}) &&
            matches(command(frame(b, 992, 2), 0, false), {33,3,255}) &&
            matches(command(frame(b, 993, 2), 0), {9,1,45,0,2});
    case IntroId::DuoMechNeco_Ps2Aa:
        return duo(side, cid) && voice(slot, 222) && voice(side + 2, 200) &&
            ends(b, 50, 4) && ends(partner, 50, 4);
    case IntroId::DuoKohakuMech_Ps2Aa:
        return duo(side, cid) && voice(slot, 200) && voice(side + 2, 216) &&
            matches(command(frame(b, 50, 1), 0), {6,150,50}) && ends(b, 50, 19) &&
            ends(partner, 50, 4) && matches(command(frame(partner, 50, 4), 1), {6,105,1,1});
    case IntroId::ArchetypeEarthMirror_Unlock:
        return voice(slot, 152) && voice(slot, 153) && frame(b, 55, 14) && frame(b, 50, 1) &&
            matches(command(frame(b, 55, 0), 3, false), {21,12,51});
    case IntroId::ArchetypeEarth_Ps2BArc: return voice(slot, 0) && frame(b, 55, 1);
    case IntroId::CielSerious_Mb2002:
    case IntroId::CielSerious_ReactMbac:
        return voice(slot, id == IntroId::CielSerious_Mb2002 ? 48 : 49) && voice(slot, 56) &&
            frame(b, 49, 3) && frame(b, 50, 32) && ends(b, 50, 38);
    default: return true;
    }
}
} // namespace intro

void finishPrebattleIntro(bool skipped) noexcept {
    g_introHot = 0;
    if (g_prebattle.active) {
        for (unsigned s = 0; s < 2; ++s) {
            intro::releaseChildren(s);
            if (skipped) intro::stopVoices(s);
            intro::events[s] = {};
        }
    }
    g_prebattle.clearRoundIntro(); // Keep the live record through later rounds and Save Replay.
}

void initPrebattleRound() noexcept {
    auto& m = g_introMatch;
    if (battleWord(0x1BC324) || m.consumed) {
        finishPrebattleIntro(false);
    } else if (m.load.generation && authorizedPrebattle(m.load, false) && m.stage == battleWord(kLoadedStage) &&
               m.stage == battleWord(0x3E9BC8) && m.load.locale == i18n::active()->epoch &&
               intro::fighter(0, m.load.cid[0]) && intro::fighter(1, m.load.cid[1])) {
        m.consumed = true;
        const auto mode = m.load.tag ? IntroMode::TagLocal : IntroMode::VsLocal;
        const bool started = m.load.recording == 2 ?
            g_prebattle.beginReplayMatch(g_introPlayback.record, 0, 1) :
            g_prebattle.beginLiveMatch(mode, 0, m.load.cid[0], 1, m.load.cid[1], m.stage);
        if (started && intro::available(0) && intro::available(1)) {
            m.generation = g_prebattle.matchGeneration;
            m.initializing = m.generation;
            g_introHot = 1;
        } else resetPrebattleMatch();
    } else resetPrebattle();
    g_prebattle.duringRoundInit([]() noexcept {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRoundInitTarget)();
    });
    m.initializing = 0;
    if (g_prebattle.active && (!intro::inRound() || !intro::starter(0) || !intro::starter(1)))
        resetPrebattleMatch();
}


namespace intro {
// pushfd / pushad layout at EBP after MBAACC_SAVE_STATE. H is the original
// host EBP, not the address of this save area. Each nested dispatch gets its own.
struct Saved {
    BYTE* edi;
    Cmd esi;
    DWORD* host;
    DWORD esp, ebx, edx, ecx, eax, flags;
};
static_assert(sizeof(Saved) == 0x24 && offsetof(Saved, edx) == 0x14 && offsetof(Saved, eax) == 0x1C);
enum IfPath { Native, Miss, Hit, Force };

bool ps2EarthCondition(int index, Cmd c) noexcept {
    switch (index) {
    case 0: return matches(c, {21,2,9,10,11,13,-1,0,1});
    case 1: return matches(c, {21,2,17,31,-1,0,0,0,1});
    case 2: return matches(c, {21,4,1});
    case 3: return matches(c, {21,12,51});
    case 4: return matches(c, {21,7,12});
    default: return false;
    }
}

int __stdcall condition(Saved* regs) noexcept {
    auto* b = regs->edi;
    const auto c = regs->esi;
    const int s = owner(b);
    if (s < 0 || regs->host[1] != reinterpret_cast<DWORD>(gameImage + 0x0BFB4C)) return Native;
    const int index = commandIndex(b, c, false);
    if (index < 0) return Native;
    const unsigned slot = g_prebattle.starterSlot[s];
    const auto id = g_prebattle.sideVariant[s];
    const auto cid = g_prebattle.starterCid[s];
    const bool tagIntro = g_prebattle.shouldAllowTagIf21(slot, battleWord(0x1BC324), gameImage[0x1CA79A]);
    if (g_introMatch.load.tag && (!tagIntro || !starter(s ^ 1))) return Miss;
    if (index == 0 && b == tagFighterBody(slot) && on(b, 50, 0) && !g_prebattle.sideApplied[s]) {
        DWORD target = UINT32_MAX;
        if (cid == 3 && (id == IntroId::AkihaKohaku_ReactMbac || id == IntroId::AkihaKohaku_Mb2002) &&
            matches(c, {8,0,256,0,0,0,0,0,1})) target = 8;
        if (id == IntroId::NeroG666_Mbac && matches(c, {21,17,20})) target = 17;
        if ((id == IntroId::CielSerious_Mb2002 || id == IntroId::CielSerious_ReactMbac) &&
            matches(c, {21,32,9,10,11,12,15,17,1})) target = 32;
        const bool rare = (id == IntroId::MiyakoRare_Mb2002 && matches(c, {21,17,20})) ||
                          (id == IntroId::MechHisuiRare_Legacy && matches(c, {8,5,3,0,0,0,0,0,1}));
        if (rare && hasPoolSpace(8) && frame(b, 992, 0)) target = 0;
        if (target != UINT32_MAX && frame(b, rare ? 992 : 50, target) &&
            g_prebattle.markSideApplied(slot, g_introMatch.generation)) {
            if (rare) {
                // 992 is a PAT, never a frame of the stock 50. Initialize the
                // new table once, then 4C27FA refreshes its frame 0 and runs E1.
                *reinterpret_cast<DWORD*>(b + 0x0C) = 992;
                reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetPattern)(b);
            }
            regs->eax = target;
            return Force;
        }
    }
    if (c[0] != 21) return Native;
    if (id == IntroId::ArchetypeEarth_Ps2BArc && cid == 51 && poolObject(b) && on(b, 55, 0) &&
        ps2EarthCondition(index, c)) return Miss; // Retain the natural fallthrough to 55.1.
    if (!tagIntro) return Native;
    if (c[1] < 0 || !frame(b, at<DWORD>(b, 0x0C), static_cast<DWORD>(c[1]))) return Miss;
    for (int i = 2; i <= (c[8] ? 7 : 2) && c[i] >= 0; ++i)
        if (opponent(s, static_cast<DWORD>(c[i]))) return Hit;
    return Miss;
}

void __stdcall mirror(Saved* regs) noexcept {
    // 4C203C writes ECX (the root). Never authorize a child IF32 there.
    // Both 55.0 children already branch directly to 55.12 via IF21.
    auto* b = reinterpret_cast<BYTE*>(regs->host[-8]);
    if (regs->host[1] != reinterpret_cast<DWORD>(gameImage + 0x0BFB4C) ||
        b != reinterpret_cast<BYTE*>(regs->ecx) || !inRound() || !b || b[0] >= 2 ||
        b != tagFighterBody(b[0]) || !on(b, 50, 0) || !matches(regs->esi, {32,1,0,0}) ||
        commandIndex(b, regs->esi, false) != 0) return;
    const unsigned side = b[0];
    if (g_prebattle.sideVariant[side] == IntroId::ArchetypeEarthMirror_Unlock &&
        g_prebattle.sideVariant[side ^ 1] == IntroId::ArchetypeEarthMirror_Unlock &&
        starter(side) && opponent(side, 51) && (g_prebattle.introSubSeed & 1) == side &&
        g_prebattle.markSideApplied(side, g_introMatch.generation))
        regs->edi = reinterpret_cast<BYTE*>(1); // Boolean at this site, test edi,edi follows.
}

bool efCaller(const Saved* regs) noexcept {
    const auto ret = regs->host[1];
    return ret == reinterpret_cast<DWORD>(gameImage + 0x0A9BAA) ||
           ret == reinterpret_cast<DWORD>(gameImage + 0x0C639A);
}

int __stdcall directedSound(Saved* regs) noexcept {
    if (!efCaller(regs) || !g_introMatch.load.tag) return 0;
    const int s = owner(regs->edi);
    if (s < 0 || !g_prebattle.shouldRestrictE9ToStarter(g_prebattle.starterSlot[s],
        battleWord(0x1BC324), gameImage[0x1CA79A])) return 0;
    // Once the starter is known, a bad target must never fall back to a scan.
    const auto ef = regs->esi;
    regs->eax = commandIndex(regs->edi, ef, true) >= 0 && ef[0] == 9 && ef[8] != 0 &&
                static_cast<DWORD>(ef[7]) == regs->edx && opponent(s, regs->edx) ? 1u : 0u;
    return 1;
}

int voiceSlot(unsigned side, const BYTE* b, Cmd ef, int index, DWORD v) noexcept {
    const auto id = g_prebattle.sideVariant[side];
    const unsigned cid = g_prebattle.starterCid[side];
    const bool main = b == tagFighterBody(g_prebattle.starterSlot[side]);
    const auto f = at<DWORD>(b, 0x10);
    const auto p = at<DWORD>(b, 0x0C);
    switch (id) {
    case IntroId::AkihaKohaku_ReactMbac:
    case IntroId::AkihaKohaku_Mb2002: {
        const bool react = id == IntroId::AkihaKohaku_ReactMbac;
        if (cid == 3 && main && p == 50 && f == 17 && !index && v == 52) return react ? 52 : 248;
        // The wildcard V242 can lock the frame before the fallback V57..60.
        if (cid == 6 && !main && p == 49 && f == 1 &&
            ((index == 4 && v == 242 && ef[7] == 255 && ef[8] == 2) ||
             (index == 5 && v >= 57 && v <= 60) || (index == 1 && v == 239 && ef[7] == 3)))
            return react ? 226 : 225;
        break;
    }
    case IntroId::AkaAkihaShiki_Mb2002:
        if (main && p == 50 && f == 1 && !index && v >= 1 && v <= 4) return 248;
        break;
    case IntroId::ShikiArc_Mb2002:
    case IntroId::ShikiArc_ReactMbac: {
        const bool mb = id == IntroId::ShikiArc_Mb2002;
        if (cid == 7 && !main && p == 49 && f == 1 && !index && v == 240 && ef[7] == 1) return mb ? 248 : 237;
        if (cid == 1 && main && p == 50 && (f == 44 || f == 7) && !index && v == 5 && ef[7] == 7)
            return mb ? 46 : 248;
        break;
    }
    case IntroId::ShikiNanaya_Mb2002:
    case IntroId::ShikiNanaya_ReactMbac:
        if (cid == 7 && !main && p == 49 && !index && ((f == 9 && v == 138) || (f == 10 && v == 139)))
            return id == IntroId::ShikiNanaya_Mb2002 ? 249 : 236;
        break;
    case IntroId::HisuiShiki_Legacy:
        if (main && p == 50 && f == 10 && !index && v == 46) return 248;
        break;
    case IntroId::GAkihaShiki_React:
        if (cid == 16 && main && p == 50 && f == 1 && !index && v == 4 && ef[7] == 7) return 95;
        break;
    case IntroId::NeroG666_Mbac:
        if (main && p == 46 && f == 3 && !index && v == 52) return 52;
        break;
    case IntroId::MiyakoRare_Mb2002:
        if (!main && p == 82 && f == 13 && !index && v == 41 && events[side].children[2].body == b) return 41;
        break;
    case IntroId::MechHisuiRare_Legacy:
        if (!main && p == 993 && f == 2 && !index && (v == 45 || v == 46) &&
            events[side].children[0].body == b) return 45 + ((g_prebattle.introSubSeed >> side) & 1);
        break;
    case IntroId::ArchetypeEarthMirror_Unlock:
        if (!main && p == 55 && !index && ((f == 13 && v == 152) || (f == 14 && v == 153)))
            return static_cast<int>(v);
        break;
    case IntroId::ArchetypeEarth_Ps2BArc:
        if (!main && p == 55 && f == 1 && !index && v <= 5) return 0;
        break;
    case IntroId::CielSerious_Mb2002:
    case IntroId::CielSerious_ReactMbac:
        if (main && p == 50 && f == 36 && !index && v == 56) return 56;
        if (!main && p == 49 && !index && ((f == 2 && v >= 238 && v <= 240) || (f == 3 && v >= 241 && v <= 243)))
            return id == IntroId::CielSerious_Mb2002 ? 48 : 49;
        break;
    default: break;
    }
    return -1;
}

void __stdcall remapSound(Saved* regs) noexcept {
    if (!efCaller(regs)) return;
    const BYTE* b = regs->edi;
    const auto ef = regs->esi;
    const int s = owner(b);
    if (s < 0 || !matches(ef, {9,1}) || regs->ecx != 250u * b[0] ||
        regs->eax != static_cast<DWORD>(ef[2])) return;
    const int index = commandIndex(b, ef, true);
    if (index < 0) return;
    const int v = voiceSlot(s, b, ef, index, regs->eax + regs->edx);
    if (v < 0 || v >= 250 || !voice(b[0], v)) return;
    remember(b[0], v);
    // Both the queue and 4294A0 add this post-draw offset to the unmodified base.
    regs->edx = static_cast<DWORD>(v) - regs->eax;
}

using Effect = int(__fastcall*)(BYTE*, Cmd);
void cue(BYTE* b, int v) noexcept {
    if (!voice(b[0], v)) return;
    alignas(16) const int ef[14] = {9, 1, v};
    remember(b[0], v);
    reinterpret_cast<Effect>(gameImage + 0x0B6370)(b, ef);
}

bool duoEffects(BYTE* b, const BYTE* f) noexcept {
    const unsigned side = b[0x2F0];
    if (side > 1 || !starter(side) || at<DWORD>(b, 0x0C) != 50) return false;
    const unsigned cid = g_prebattle.starterCid[side];
    if (!duo(side, cid)) return false;
    auto* main = tagFighterBody(side);
    auto* partner = tagFighterBody(side + 2);
    if ((b != main && b != partner) || at<BYTE*>(main, 0x328) != partner) return false;
    const auto id = g_prebattle.sideVariant[side];
    const bool ps2 = id == IntroId::DuoMechNeco_Ps2Aa || id == IntroId::DuoKohakuMech_Ps2Aa;
    auto& e = events[side];
    if (b == main && on(b, 50, cid == 34 ? 1 : 0)) {
        const unsigned n = cid == 34 ? 1u : 0u;
        const auto skit = command(f, n);
        if (f[0x41] != n + 1 || !matches(skit, {11,111,0,0,0,0,5,1}) ||
            (n && !matches(command(f, 0), {9,1,32}))) return false;
        if (g_prebattle.sideApplied[side]) return true;
        if (n && ps2) {
            // The same readiness gate as E6.150 at 4B5EEA.
            const auto* pf = at<const BYTE*>(partner, 0x31C);
            const auto* state = pf ? at<const BYTE*>(pf, 0x38) : nullptr;
            if (!state || !state[0x11]) return false;
        }
        if (!g_prebattle.markSideApplied(side, g_introMatch.generation)) return false;
        if (n) reinterpret_cast<Effect>(gameImage + 0x0B6370)(main, command(f, 0)); // original V32 first
        alignas(16) int ef[14]{};
        if (!ps2) {
            std::memcpy(ef, skit, sizeof(ef));
            ef[1] = 111 + static_cast<int>(prebattle::nativeDuoSkit(g_prebattle.introSubSeed, side));
            ef[6] = ef[7] = 1; // Keep E11's selection and position draws in the native streams.
            reinterpret_cast<Effect>(gameImage + 0x0AB7F0)(main, ef);
        } else if (cid == 34) {
            ef[0] = 6; ef[1] = 150; ef[2] = 50;
            reinterpret_cast<Effect>(gameImage + 0x0B47B0)(main, ef);
        } else {
            cue(main, 200); // 35 retains its own 50.1 E6.150(50).
        }
        return true; // All original events for this frame have been accounted for.
    }
    if (!ps2 || !g_prebattle.sideApplied[side]) return false;
    if (cid == 34 && b == main && on(b, 50, 3) && !f[0x41] && !e.mainCue) {
        e.mainCue = true;
        cue(main, 222);
    }
    if (b == partner && !e.partnerCue && at<BYTE*>(partner, 0x328) == main) {
        if (cid == 34 && on(b, 50, 1) && !f[0x41]) {
            e.partnerCue = true;
            cue(partner, 200);
        }
        if (cid == 35 && on(b, 50, 4) && f[0x41] == 2 &&
            matches(command(f, 0), {6,254}) && matches(command(f, 1), {6,105,1,1})) {
            e.partnerCue = true;
            cue(partner, 216);
        }
    }
    return false; // Preserve both END and the partner counter used by 35's 50.18.
}

int __stdcall effects(BYTE* b, const BYTE* f) noexcept {
    if (!inRound() || !f || f != at<const BYTE*>(b, 0x31C) || b[0x2F0] > 1) return 0;
    const unsigned side = b[0x2F0];
    const auto cid = g_prebattle.starterCid[side];
    if (cid == 34 || cid == 35) return duoEffects(b, f) ? 1 : 0;
    const auto id = g_prebattle.sideVariant[side];
    if ((id != IntroId::MiyakoRare_Mb2002 && id != IntroId::MechHisuiRare_Legacy) ||
        !g_prebattle.sideApplied[side] || !starter(side)) return 0;
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    auto& e = events[side];
    const bool miyako = id == IntroId::MiyakoRare_Mb2002;
    if (b == root && on(root, 992, miyako ? 16 : 3) && matches(command(f, 0), {6,254})) {
        e.ended = true;
        releaseChildren(side);
    } else if (!e.ended && on(root, 992, 0) && ownedChild(b, root) &&
               at<const BYTE*>(b, 0x2CC) == root && at<DWORD>(b, 0x10) == 0) {
        // E1 refreshes the new child synchronously, including empty EF frames.
        const auto pat = at<DWORD>(b, 0x0C);
        if (miyako ? pat >= 80 && pat <= 82 : pat == 993) {
            auto& child = e.children[miyako ? pat - 80 : 0];
            if (!child.body) child = {b, pat, b[-3]};
        }
    }
    return 0;
}

DWORD if21Next, ifExit, ifHit, ifForce, if8Next, if32Next;
DWORD stockOpponent, voiceNext, efSingle, efSingleEnd, efFour, efFourEnd;
DWORD curtainNext, curtainSkip, stockSeList;

__declspec(naked) void if21Hook() {
    __asm {
        pushfd
        cmp byte ptr [g_introHot], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call condition
        cmp eax, Miss
        je missPath
        cmp eax, Hit
        je hitPath
        cmp eax, Force
        je forcePath
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp original
    inactive:
        popfd
    original:
        jnz rejected
        jmp dword ptr [if21Next]
    missPath:
    }
    MBAACC_RESTORE_STATE
    __asm {
    rejected:
        jmp dword ptr [ifExit]
    hitPath:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [ifHit]
    forcePath:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [ifForce]
}

__declspec(naked) void if8Hook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call condition
        cmp eax, Force
        je forcePath
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        mov ecx, [esi+8]
        cmp ecx, eax
        jmp dword ptr [if8Next]
    forcePath:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [ifForce]
}

__declspec(naked) void if32Hook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call mirror
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        test edi, edi
        jz rejected
        jmp dword ptr [if32Next]
    rejected:
        jmp dword ptr [ifExit]
    }
}

__declspec(naked) void opponentHook() {
    __asm {
        pushfd
        cmp byte ptr [g_introHot], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call directedSound
        test eax, eax
        jz passthrough
    }
    MBAACC_RESTORE_STATE
    __asm {
        ret
    passthrough:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [stockOpponent]
    inactive:
        popfd
        jmp dword ptr [stockOpponent]
    }
}

__declspec(naked) void voiceHook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call remapSound
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        add eax, 190h
        jmp dword ptr [voiceNext]
    }
}

#define INTRO_EFFECT_HOOK(Name, ContAddr, EndAddr) \
__declspec(naked) void Name() { \
    __asm cmp byte ptr [g_introHot], 0 \
    __asm je original \
    MBAACC_SAVE_STATE \
    __asm push eax \
    __asm push esi \
    __asm call effects \
    __asm test eax, eax \
    __asm jnz replaced \
    MBAACC_RESTORE_STATE \
    __asm original: \
    __asm cmp byte ptr [eax+41h], 0 \
    __asm jbe done \
    __asm jmp dword ptr [ContAddr] \
    __asm replaced: \
    MBAACC_RESTORE_STATE \
    __asm done: \
    __asm jmp dword ptr [EndAddr] \
}

INTRO_EFFECT_HOOK(singleEffectHook, efSingle, efSingleEnd)
INTRO_EFFECT_HOOK(fourEffectHook, efFour, efFourEnd)
#undef INTRO_EFFECT_HOOK

void __stdcall closeCurtain(DWORD skip) noexcept { finishPrebattleIntro(skip != 0); }

__declspec(naked) void exitHook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
        test eax, eax
        jnz finish
        cmp esi, 4
        jne original
    finish:
    }
    MBAACC_SAVE_STATE
    __asm {
        push eax
        call closeCurtain
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        test eax, eax
        jnz skipped
        cmp esi, 4
        jmp dword ptr [curtainNext]
    skipped:
        jmp dword ptr [curtainSkip]
    }
}

__declspec(naked) void seListHook() {
    __asm {
        pushfd
        cmp dword ptr [g_introLoading], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push dword ptr [ebp+2Ch]
        push dword ptr [ebp+28h]
        push ecx
        call enterPrebattleSound
        test eax, eax
        jz passthrough
    }
    MBAACC_RESTORE_STATE
    __asm {
        // 473030 takes ECX plus two caller-cleaned arguments and a pad.
        push dword ptr [esp+0Ch]
        push dword ptr [esp+0Ch]
        push dword ptr [esp+0Ch]
        call dword ptr [stockSeList]
        add esp, 0Ch
    }
    MBAACC_SAVE_STATE
    __asm call leavePrebattleSound
    MBAACC_RESTORE_STATE
    __asm {
        ret
    passthrough:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [stockSeList]
    inactive:
        popfd
        jmp dword ptr [stockSeList]
    }
}

void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    const auto va = [base](DWORD rva) { return reinterpret_cast<DWORD>(base + rva); };
    if21Next = va(0x0C1BC7);
    ifExit = va(0x0C28B9);
    ifHit = va(0x0C27F7);
    ifForce = va(0x0C27FA);
    if8Next = va(0x0C0FA0);
    if32Next = va(0x0C203C);
    stockOpponent = va(0x0BFA40);
    voiceNext = va(0x0B646F);
    efSingle = va(0x0A9B04);
    efSingleEnd = va(0x0A9BD8);
    efFour = va(0x0C62F4);
    efFourEnd = va(0x0C63C8);
    curtainNext = va(0x0CB659);
    curtainSkip = va(0x0CB6BD);
    stockSeList = va(0x073030);
    const auto add = [&](Hook h, std::initializer_list<BYTE> bytes) {
        require(bytes.size() == h.span && !std::memcmp(bytes.begin(), base + h.rva, h.span),
                "Prebattle instruction check failed");
        hooks.push_back(h);
    };
    (void)stock;
    add(jump(0x0C1BC1, 6, if21Hook), {0x0F,0x85,0xF2,0x0C,0x00,0x00});
    add(jump(0x0C0F9B, 5, if8Hook), {0x8B,0x4E,0x08,0x3B,0xC8});
    add(call(0x0B63E3, 0x0BFA40, opponentHook), {0xE8,0x58,0x96,0x00,0x00});
    add(jump(0x0B646A, 5, voiceHook), {0x05,0x90,0x01,0x00,0x00});
    add(jump(0x0C2034, 8, if32Hook), {0x85,0xFF,0x0F,0x84,0x7D,0x08,0x00,0x00});
    add(jump(0x0A9AFA, 10, singleEffectHook), {0x80,0x78,0x41,0,0x0F,0x86,0xD4,0,0,0});
    add(jump(0x0C62EA, 10, fourEffectHook), {0x80,0x78,0x41,0,0x0F,0x86,0xD4,0,0,0});
    add(jump(0x0CB652, 7, exitHook), {0x85,0xC0,0x75,0x67,0x83,0xFE,0x04});
    add(call(0x09FEBD, 0x073030, seListHook), {0xE8,0x6E,0x31,0xFD,0xFF});
}
} // namespace intro


bool hasIntroPattern(const BYTE* body, DWORD pat) noexcept {
    const auto* f = intro::frames(body, pat);
    return f && f[3] != 0;
}

bool startSiblingIntro(const IntroPair& pair) noexcept {
    if (!pair.valid() || !hasIntroPattern(pair.shiki, 48) || !hasIntroPattern(pair.shiki, 50) ||
        !hasIntroPattern(pair.akiha, 50)) return false;
    // Replay the local initializers from 47DFD0..47E065 only. Never restart
    // the entire round or reissue the dialogue. PAT 48 owns the reply RNG.
    const auto start = [](BYTE* body, DWORD pat) {
        body[0x1B0] = pat ? 0 : 1;
        auto& action = *reinterpret_cast<DWORD*>(body + 0x0C);
        action = pat;
        *reinterpret_cast<DWORD*>(body + 0x10) = 0;
        *reinterpret_cast<WORD*>(body + 0x308) = 0xFFFF;
        reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetPattern)(body);
        if (battleWord(0xF1EE00) || battleWord(0xF1EE04) || !battleWord(0xF1EDDC))
            reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetFrame)(body);
        return action == pat;
    };
    if (start(pair.shiki, 50) && start(pair.akiha, 50)) return true;
    start(pair.shiki, 0);
    start(pair.akiha, 0);
    logLine("Boss Rush: PAT 50 unavailable, restored ordinary round start\r\n");
    return false;
}

bool restoreBossRushGAkihaStage() {
    if (!shikiBossRushGAkihaPreFightDialogue()) return true;
    const unsigned side = g_bossRush.side;
    const auto* route = arcadeRoute(side);
    if (arcadeFighter(side)[2] != boss_rush::shikiId || route[0] >= route[1]) return true;
    const DWORD* encounter = route + 3 + route[0] * 9;
    const DWORD stage = encounter[4];
    auto& loadedStage = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
    if (encounter[0] != boss_rush::gAkihaId || loadedStage == stage) return true;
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
    const bool alreadyActive = stageActivated != 0
        && *reinterpret_cast<const DWORD*>(gameImage + kActiveStageData) != 0
        && *reinterpret_cast<const DWORD*>(gameImage + 0x3B63C8) != 0
        && queuedId == stage;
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
        reinterpret_cast<void (__cdecl*)()>(gameImage + kActivateQueuedStage)();
    }
    if (!*reinterpret_cast<const DWORD*>(gameImage + kActiveStageData)
        || !*reinterpret_cast<const DWORD*>(gameImage + 0x3B63C8)
        || queuedId != stage) {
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

int __fastcall loadArcadeBattleDialogue(const char* path) {
    // The native caller treats zero as an encounter without a dialogue and proceeds into the match.
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive()) {
        if (g_vn.battle.active()) logLine("VN battle: using native encounter without dialogue\r\n");
        return 0;
    }
    g_bossIntro.reset();
    if (g_bossOwnsIntrusion && inBossRush()) return 0;
    const auto pair = introPair();
    const char* leaf = path;
    if (path) for (const char* p = path; *p; ++p) if (*p == '\\' || *p == '/') leaf = p + 1;
    const bool script08 = pair.valid() && leaf && !_stricmp(leaf, "shiki08.txt");
    const int loaded = reinterpret_cast<int (__fastcall*)(const char*)>(gameImage + kArcadeBattleDialogue)(path);
    if (script08) g_bossIntro.onDialogueLoaded(introContext(pair), loaded != 0);
    if (!loaded && shikiBossRushGAkihaPreFightDialogue()) {
        restoreBossRushGAkihaStage();
    }
    return loaded;
}

int __fastcall stepArcadeBattleDialogue(void* input) {
    const int result = reinterpret_cast<int (__fastcall*)(void*)>(gameImage + kArcadeBattleDialogueStep)(input);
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
        i18n::ScopedSpriteState spriteState(gameImage, 2);
        drawQuad(nullptr, kBlackCover);
        return 0x100;
    }
    return result;
}

void __cdecl resumeArcadeFight() {
    const bool restored = restoreBossRushGAkihaStage();
    if (g_bossIntro.phase == boss_rush::IntroPhase::AwaitingResume) {
        const auto pair = introPair();
        const bool ready = restored && battleWord(kLoadedStage) == boss_rush::gAkihaStage &&
            battleWord(0x1B4E18) == boss_rush::gAkihaStage && battleWord(kActiveStageData) && battleWord(0x3B63C8);
        g_bossIntro.onResume(introContext(pair), battleWord(0x3B40A4), ready,
                             [&]() noexcept { return startSiblingIntro(pair); });
    }
    reinterpret_cast<void (__cdecl*)()>(gameImage + kArcadeResumeFight)();
}

void __cdecl finishRoundCurtain() {
    if (g_prebattle.active) finishPrebattleIntro(false);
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

bool bossRushCleared() {
    return g_bossRush.shikiEndingPending && ownsRushRun() &&
        arcadeRoute(g_bossRush.side)[0] == boss_rush::retailRouteCount;
}

int __cdecl loadArcadeEnding() {
    const auto load = reinterpret_cast<int (__cdecl*)()>(gameImage + kArcadeEndingLoad);
    if (!inBossRush()) return load();
    if (g_bossRush.phase == RushPhase::TerminalGameOver) return 0;
    if (!bossRushCleared()) {
        // An abort or an unconfirmed result never grants an ending or credit.
        reinterpret_cast<void (__cdecl*)()>(gameImage + kArcadeDialogueReset)();
        reinterpret_cast<void (__cdecl*)()>(gameImage + kVnReturnToMenu)();
        return 0;
    }
    const int loaded = load();
    if (!loaded && g_bossRush.onShikiEndingLoadFailed()) queueBossGameOver();
    return loaded;
}

int __stdcall finishArcadeDialogue(int result) {
    if (battleWord(kVnCurrentScreen) == 9 && battleWord(kArcadeDialoguePhase) == 1 &&
        bossRushCleared() && g_bossRush.onShikiEndingFinished(result)) {
        // 490820 phase 1 submits normal Arcade unlocks. This route has only
        // the private save. Return 1 so 490655 still calls the native cleanup.
        queueBossGameOver();
        return 1;
    }
    return reinterpret_cast<int (__stdcall*)(int)>(gameImage + kArcadeDialogueResult)(result);
}

void __fastcall submitStageSprite(DWORD* sprite) {
    // Keep the native camera, tile alpha and effects. G-Akiha's giant body
    // sorts at 0x10D (269), AFPR=25 background skill effects at 0x10F (271),
    // normal-stage skill cut-ins at 0x132 (306), and fighters at 0x171..0x180.
    // Bucket 0x10E (270) places the floor strictly after the giant body and
    // strictly before all skill effects, cut-ins, shadows, dust, and fighters.
    const bool reactFloor = g_vn.gakihaBattle && sprite[6] == 0x700E0001 && sprite[14] == 1;
    // Keep stage 58's floor ahead of G-Akiha in Boss Rush and authorized local boss modes
    // (VS, Training, TAG, TEAM), including during Boss Rush dialogue transitions.
    bool bossRushFloor = false;
    if (sprite[6] == 0x703A0000 && sprite[14] == 0) {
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
    }
    if (reactFloor || bossRushFloor) sprite[1] = 270;
    reinterpret_cast<void (__thiscall*)(DWORD*)>(gameImage + kSubmitSprite)(sprite);
}

bool __cdecl useMbacGiantKo() {
    return (g_storyEdition == 1 && isArcadeMode()) || isAuthorizedBossPlayMode();
}

__declspec(naked) void giantBossKoHook() {
    __asm {
        // Restore original MBAC Ver.B Black G666 (CharaNo_027) KO melt-down +
        // 10-burst explosion sequence (PAT 33 -> PAT 109 -> PAT 110) instead of
        // GiantFlag=1 PAT 44/45 (which are Backdash / Air Forward Dash in g_chaos.ha6).
        pushfd
        cmp byte ptr [edi + 1], 27
        jne native_giant_ko
        pushad
        call useMbacGiantKo
        test al, al
        popad
        jz native_giant_ko
        mov ecx, 33
    native_giant_ko:
        popfd
        mov dword ptr [esp + 3Ch], ecx
        jmp dword ptr [giantBossKoResume]
    }
}

void __stdcall onD3dPresent(IDirect3DDevice9* dev) {
    ensureThreadStackGuarantee();
    if (!dev || !gameImage || deviceLost) return;
    g_team.device = dev;
    if (isHeroine12Active()) {
        updateHeroine12(dev);
        return;
    }
    if (g_drama.requested >= 0 || g_drama.playing >= 0) {
        updateDramaPlayback(dev);
        return;
    }
    updateVnPreview(dev);
    if (g_storyEdition != 1 || !isArcadeMode()) return;
    // AC waits on the ending song after its staff roll. The host starts its own fade
    // six seconds into the logo. A skip moves the logo clock straight to six seconds.
    const int track = *reinterpret_cast<int*>(gameImage + 0x3CF218);
    if ((track != 95 && track != 97) || !*reinterpret_cast<int*>(gameImage + 0x3D2748) ||
        !*reinterpret_cast<int*>(gameImage + 0x3B5070) || *reinterpret_cast<int*>(gameImage + 0x3B5078) != 100)
        return;
    const int ticks = *reinterpret_cast<int*>(gameImage + 0x3CF17C);
    const float now = *reinterpret_cast<float*>(gameImage + 0x3B6048);
    auto& logoStart = *reinterpret_cast<float*>(gameImage + 0x3B6050);
    const float age = now - logoStart;
    // Both source recordings begin on the first script tick, including time spent reading.
    const int songTicks = track == 95 ? 6872 : 7191;
    if (age >= 5.0f && age < 5.9f && ticks < songTicks)
        logoStart = now - 5.0f;
}

__declspec(naked) void presentHook() {
    __asm {
        pushad
        push eax
        call onD3dPresent
        popad
        mov ecx, dword ptr [eax]
        push 0
        push eax
        call dword ptr [ecx + 44h]
        pushad
        push dword ptr [edi+4]
        push eax
        call afterPresent
        popad
        jmp dword ptr [presentResume]
    }
}

__declspec(naked) void resetHook() {
    __asm {
        pushad
        call onD3dBeforeReset
        popad
        mov edx, dword ptr [ecx]
        call dword ptr [edx + 40h]
        pushad
        push eax
        call afterReset
        popad
        jmp dword ptr [resetResume]
    }
}

bool checkPatch(const BYTE* base) {
    // The loader relocates the absolute operands of both inline display hooks.
    const auto readDword = [](const BYTE* at) {
        DWORD value;
        memcpy(&value, at, sizeof(value));
        return value;
    };
    const BYTE* size = base + kLiveBackBufferHook;
    const BYTE* alt = base + kAltEnterHook;
    if (size[0] != 0xA1 || readDword(size + 1) != reinterpret_cast<DWORD>(base + kHostScreenW)
        || size[5] != 0x89 || size[6] != 0x45 || size[7] != 0xB0
        || size[8] != 0xA1 || readDword(size + 9) != reinterpret_cast<DWORD>(base + kHostScreenH)
        || size[13] != 0x89 || size[14] != 0x45 || size[15] != 0xB4
        || alt[0] != 0xC7 || alt[1] != 0x05
        || readDword(alt + 2) != reinterpret_cast<DWORD>(base + kHostRequestChangeScreen)
        || readDword(alt + 6) != 1) return false;
    if (memcmp(base + kStageCursorFilter, kStockStageCursorFilter,
               sizeof(kStockStageCursorFilter)) != 0) return false;
    if (memcmp(base + kStageTitleCheck, kStockStageTitleCheck,
               sizeof(kStockStageTitleCheck)) != 0) return false;
    if (memcmp(base + kRandomStageLimit, kStockRandomStageLimit,
               sizeof(kStockRandomStageLimit)) != 0) return false;
    const auto delta = reinterpret_cast<DWORD>(base) - 0x400000;
    for (DWORD rva : kCpuArcadeModeChecks) {
        const BYTE* at = base + rva;
        DWORD field;
        memcpy(&field, at + 2, sizeof(field));
        if (at[0] != 0x83 || at[1] != 0x3D || field != reinterpret_cast<DWORD>(base + kCpuModeField)
            || at[6] != 0x10 || at[13] != 0x75) return false;
    }
    DWORD dispatchCtx = 0;
    memcpy(&dispatchCtx, base + kStoryDispatchHook + 2, sizeof(dispatchCtx));
    DWORD opOperand = 0;
    memcpy(&opOperand, base + kOpMoviePlayHook + 2, sizeof(opOperand));
    DWORD waitOperand = 0;
    memcpy(&waitOperand, base + kStoryWaitHook + 1, sizeof(waitOperand));
    DWORD pauseFlagOperand = 0;
    memcpy(&pauseFlagOperand, base + kPauseCharaSelectHook + 2, sizeof(pauseFlagOperand));
    if (memcmp(base + kStoryMenuItemHook, kStockStoryMenuItem, sizeof(kStockStoryMenuItem)) != 0
        || memcmp(base + kStoryPageAppendHook, kStockStoryPageAppend, sizeof(kStockStoryPageAppend)) != 0
        || memcmp(base + kStoryDispatchHook, kStockStoryDispatchHead, sizeof(kStockStoryDispatchHead)) != 0
        || dispatchCtx != kStoryDispatchCtxOperand + delta
        || memcmp(base + kStoryDispatchHook + 6, kStockStoryDispatchTail, sizeof(kStockStoryDispatchTail)) != 0
        || memcmp(base + kPackOpenHook, kStockPackOpen, sizeof(kStockPackOpen)) != 0
        || memcmp(base + kPackFindTexHook, kStockPackFindTex, sizeof(kStockPackFindTex)) != 0
        || memcmp(base + kCssGridPostInitHook, kStockCssGridPostInit, sizeof(kStockCssGridPostInit)) != 0
        || memcmp(base + kCssPickRandomHook, kStockCssPickRandom, sizeof(kStockCssPickRandom)) != 0
        || memcmp(base + kExRouteHook, kStockExRoute, sizeof(kStockExRoute)) != 0
        || base[kPauseCharaSelectHook] != 0xC6 || base[kPauseCharaSelectHook + 1] != 0x05
        || pauseFlagOperand != reinterpret_cast<DWORD>(base + kVnMenuInitFlag)
        || base[kPauseCharaSelectHook + 6] != 0x01
        || memcmp(base + kPresentHook, kStockPresent, sizeof(kStockPresent)) != 0
        || memcmp(base + kResetHook, kStockReset, sizeof(kStockReset)) != 0
        || memcmp(base + kDialogueAutoWaitHook, kStockDialogueAutoWait, sizeof(kStockDialogueAutoWait)) != 0
        || memcmp(base + kDialogueVoiceCall, kStockDialogueVoiceCall, sizeof(kStockDialogueVoiceCall)) != 0
        || memcmp(base + kDialogueGlyphHook, kStockDialogueGlyph, sizeof(kStockDialogueGlyph)) != 0
        || memcmp(base + kKorCommandListStep, kStockKorCommandListStep, sizeof(kStockKorCommandListStep)) != 0
        || memcmp(base + kKorWinStep, kStockKorWinStep, sizeof(kStockKorWinStep)) != 0
        || memcmp(base + kKorStoryX, kStockKorStoryX, sizeof(kStockKorStoryX)) != 0
        || memcmp(base + kKorStoryBreak, kStockKorStoryBreak, sizeof(kStockKorStoryBreak)) != 0
        || memcmp(base + kKorStoryStep, kStockKorStoryStep, sizeof(kStockKorStoryStep)) != 0
        || memcmp(base + kKorStoryTriangle, kStockKorStoryTriangle, sizeof(kStockKorStoryTriangle)) != 0
        || memcmp(base + kEndingLineSlotCall, kStockEndingLineSlotCall, sizeof(kStockEndingLineSlotCall)) != 0
        || base[kStoryWaitHook] != 0xA1 || waitOperand != reinterpret_cast<DWORD>(base + kStoryWaitRva)
        || base[kStoryWaitHook + 5] != 0x85 || base[kStoryWaitHook + 6] != 0xC0
        || memcmp(base + kCssDrawHook, kStockCssDraw, sizeof(kStockCssDraw)) != 0
        || memcmp(base + kGiantBossKoHook, kStockGiantBossKo, sizeof(kStockGiantBossKo)) != 0
        || base[kOpMoviePlayHook] != 0x51 || base[kOpMoviePlayHook + 1] != 0x68
        || opOperand != kOpMovieOperand + delta || base[kOpMoviePlayHook + 6] != 0xE8) {
        return false;
    }
    return checkCalls(base, kPauseConstructCalls, kPauseConstructor)
        && checkCalls(base, kLoadAppIniCalls, kLoadAppIni)
        && checkCalls(base, kSaveAppIniCalls, kSaveAppIni)
        && checkCalls(base, kFillD3dParamsCalls, kFillD3dParams)
        && checkCalls(base, kAppendScreenModeCalls, kAppendScreenMode)
        && checkCalls(base, kInitScreenModeCalls, kInitScreenMode)
        && checkCalls(base, kReadScreenCfgCalls, kReadScreenCfg)
        && checkCalls(base, kConfirmScreenCfgCalls, kReadScreenCfg)
        && checkCalls(base, kOnModeChangedCalls, kOnModeChanged)
        && checkCalls(base, kApplyWindowStyleCalls, kApplyWindowStyle)
        && checkCalls(base, kStopBgmCalls, kBgmStop)
        && *reinterpret_cast<const DWORD*>(base + kPauseVtable + 8) == reinterpret_cast<DWORD>(base + 0x0A3D20)
        && *reinterpret_cast<const DWORD*>(base + kPauseVtable + 0x14) == reinterpret_cast<DWORD>(base + 0x0A3F10)
        && checkCalls(base, kStageSpriteCalls, kSubmitSprite)
        && checkCalls(base, kArcadeMenuLaunchCalls, kArcadeMenuLaunch)
        && checkCalls(base, kVnMenuTickCalls, kVnMenuTickTarget)
        && checkCalls(base, kVnBeforeDispatchCalls, kVnBeforeDispatchTarget)
        && checkCalls(base, kVnMenuPollCalls, kVnMenuPoll)
        && checkCalls(base, kVnMenuMapCalls, kVnMenuMap)
        && checkCalls(base, kVnVsCpuStartCalls, kVnVsCpuStart)
        && checkCalls(base, kVnCommitFightCalls, kVnCommitFight)
        && checkCalls(base, kVnArcadeResultCalls, kVnArcadeResult)
        && checkCalls(base, kArcadeBattleDialogueCalls, kArcadeBattleDialogue)
        && checkCalls(base, kArcadeBattleDialogueStepCalls, kArcadeBattleDialogueStep)
        && checkCalls(base, kArcadeResumeFightCalls, kArcadeResumeFight)
        && checkCalls(base, kVnReturnToMenuCalls, kVnReturnToMenu)
        && checkCalls(base, kArcadeEndingLoadCalls, kArcadeEndingLoad)
        && checkCalls(base, kArcadeDialogueResultCalls, kArcadeDialogueResult)
        && checkCalls(base, kVnArcadeSoundSetupCalls, kVnArcadeSoundSetup)
        && checkCalls(base, kVnArcadeResetCalls, kVnArcadeReset)
        && checkCalls(base, kVnArcadeInputSetupCalls, kVnArcadeInputSetup)
        && checkCalls(base, kVnArcadeRouteResetCalls, kVnArcadeRouteReset)
        && checkCalls(base, kArcadeRouteStateResetCalls, kArcadeRouteStateReset)
        && checkCalls(base, kCssRouteInitCalls, kCssRouteInitTarget)
        && checkCalls(base, kArcadeRouteRngCalls, kArcadeRouteRngTarget)
        && checkCalls(base, kFighterOptionCalls, kFighterOption)
        && checkCalls(base, kVnArcadeRulesCalls, kVnArcadeRules)
        && checkCalls(base, kArcadeCpuStyleCalls, kArcadeCpuStyle)
        && checkCalls(base, kVnCircuitUpdateCalls, kVnCircuitUpdate)
        && checkCalls(base, kDialogueBloomCalls, kDialogueBloom)
        && checkCalls(base, kVictoryBloomCalls, kDialogueBloom)
        && checkCalls(base, kEndingBloomCalls, kDialogueBloom)
        && checkCalls(base, kContinueMonoCalls, kContinueMonoTarget)
        && memcmp(base + kContinueNoiseDrawSite, kContinueNoiseDraw, sizeof(kContinueNoiseDraw)) == 0
        && checkCalls(base, kVsTextureCalls, kDrawQuad)
        && checkCalls(base, kNextStageTextureCalls, kDrawQuad)
        && checkCalls(base, kArcadeIntrusionCalls, kArcadeIntrusionTarget)
        && checkCalls(base, kStoryBgmCalls, kStoryBgmTarget)
        && checkCalls(base, kCssBgmCalls, kStoryBgmTarget)
        && checkCalls(base, kRushCurtainCalls, 0x0CB1C0)
        && checkCalls(base, kRushParticipationCalls, 0x029310)
        && checkCalls(base, kRushStageVisitCalls, 0x0293F0)
        && checkCalls(base, kRushEventCalls, 0x09F630)
        && checkCalls(base, kRushContinueCalls, 0x093E20)
        && checkCalls(base, kLocalWheelInitCalls, 0x0E7ED0)
        && checkCalls(base, kLocalWheelCycleCalls, 0x0E8070)
        && checkCalls(base, kLocalWheelConfirmCalls, 0x0E8220)
        && checkCalls(base, kLocalWheelDrawCalls, 0x0E7090)
        && checkCalls(base, kLocalPaletteInputCalls, 0x0E49E0)
        && checkCalls(base, kLocalPaletteDrawCalls, 0x0E4FE0)
        && checkCalls(base, kLocalPreviewRefreshCalls, 0x0E36C0)
        && checkCalls(base, kLocalPreviewDrawCalls, 0x0DFC60)
        && checkCalls(base, kLocalCommandListCalls, 0x0A6390)
        && checkCalls(base, kLocalScrollBarCalls, 0x0A5F60)
        && checkCalls(base, kLocalReplayNameCalls, 0x096A80)
        && checkCalls(base, kCssArcadeResetCalls, kCssRouteInitTarget)
        && checkCalls(base, kCommitStageCalls, kCommitStageTarget)
        && checkCalls(base, kSurvivalCssCommitCalls, kSurvivalCssCommitTarget)
        && checkCalls(base, kSurvivalCssExitCalls, kSurvivalCssExitTarget)
        && checkCalls(base, kSurvivalRoundInitCalls, kSurvivalRoundInitTarget)
        && checkCalls(base, kSurvivalCpuStyleMirrorCalls, kArcadeCpuStyle)
        && checkCalls(base, kApmBezelLoadCalls, kApmBezelLoadTarget)
        && memcmp(base + kSurvivalStageHudIndexSite, kStockSurvivalStageHudIndexOp, sizeof(kStockSurvivalStageHudIndexOp)) == 0
        && memcmp(base + kSurvivalDamageScaleModeSite, kStockSurvivalDamageScaleModeOp, sizeof(kStockSurvivalDamageScaleModeOp)) == 0
        && memcmp(base + kSurvivalDamageScaleWinsSite, kStockSurvivalDamageScaleWinsOp, sizeof(kStockSurvivalDamageScaleWinsOp)) == 0
        && checkCalls(base, kSurvivalWinBannerCalls, kSurvivalWinBannerTarget)
        && checkCalls(base, kSurvivalWinDemoSetupCalls, kSurvivalWinDemoSetupTarget)
        && checkCalls(base, kSurvivalWinDemoInitCalls, kSurvivalWinDemoInitTarget)
        && checkCalls(base, kSurvivalWinDemoRenderCalls, kSurvivalWinDemoRenderTarget)
        && checkCalls(base, kSurvivalWinHeaderSuppressCalls, kDrawQuad)
        && checkCalls(base, kSurvivalWinDemoWaitCalls, kSurvivalWinDemoWaitTarget)
        && checkCalls(base, kSurvivalWinDemoAdvanceCalls, kSurvivalWinDemoAdvanceTarget)
        && checkCalls(base, kSurvivalNameCommitCalls, kSurvivalNameCommitTarget)
        && checkCalls(base, kSurvivalRankSceneCalls, kSurvivalRankSceneTarget)
        && checkCalls(base, kSurvivalRankLoadCalls, kSurvivalRankLoadTarget)
        && checkCalls(base, kSurvivalRankRenderCalls, kSurvivalRankRenderTarget)
        && checkCalls(base, kSurvivalRankTop1ScoreCalls, kSurvivalRankTop1ScoreTarget)
        && checkCalls(base, kSurvivalRankSubScoreCalls, kSurvivalRankSubScoreTarget)
        && memcmp(base + kSurvivalRankModePush, kSurvivalRankModePushOp, sizeof(kSurvivalRankModePushOp)) == 0
        && checkCalls(base, kTagReplayRuleSyncCalls, kTagReplayRuleSyncTarget)
        && checkCalls(base, kTagReplaySaveDirCalls, kTagReplaySaveDirTarget)
        && checkCalls(base, kTagReplaySaveFileCalls, kTagReplaySaveFileTarget)
        && checkCalls(base, kTagReplayBrowserRootCalls, kTagReplayBrowserRootTarget)
        && checkCalls(base, kTagReplayValidateCalls, kTagReplayValidateTarget)
        && checkCalls(base, kTagReplayLoadFileCalls, kTagReplayLoadFileTarget)
        && checkCalls(base, kTagReplayInitPlaybackCalls, kTagReplayInitPlaybackTarget)
        && checkCalls(base, kTagReplayRowPortraitsCalls, kTagReplayRowPortraitsTarget)
        && checkCalls(base, kTagReplayMatchupCalls, kTagReplayMatchupTarget)
        && checkCalls(base, kTagReplayReturnToMenuCalls, kVnReturnToMenu)
        && checkCalls(base, kTagReplayReturnToBrowserCalls, kTagReplayReturnToBrowserTarget)
        && checkCalls(base, kTagReplayExhaustionCalls, kTagReplayExhaustionTarget)
        && checkCalls(base, kTagLoadPartnerSlotCalls, kTagLoadPartnerSlotTarget)
        && checkCalls(base, kTagLoadCpfCalls, kTagLoadCpfTarget)
        && checkCalls(base, kTagInitMatchCalls, kTagInitMatchTarget)
        && checkCalls(base, kTagCssStageCancelCalls, kTagCssStageCancelTarget)
        && checkCalls(base, kTagCssGridUpdateCalls, kTagCssGridUpdateTarget)
        && checkCalls(base, kTagCssState4LockCalls, kTagCssState4LockTarget)
        && checkCalls(base, kTagCssState5UnlockCalls, kTagCssState5UnlockTarget)
        && checkCalls(base, kTagCssDrawSceneCalls, kTagCssDrawSceneTarget)
        && checkCalls(base, kTagBattleInputCalls, kTagBattleInputTarget)
        && checkCalls(base, kTagDetectCalls, kTagDetectTarget)
        && checkCalls(base, kTagAiTagTypeCalls, kTagAiTagTypeTarget)
        && checkCalls(base, kTagAiTrySwitchCalls, kTagTrySwitchTarget)
        && checkCalls(base, kTagSwapCalls, kTagSwapTarget)
        && checkCalls(base, kTagInactiveCalls, kTagInactiveTarget)
        && checkCalls(base, kTagRetreatWallCalls, kTagRetreatWallTarget)
        && checkCalls(base, kTagHeatHealCalls, kTagHeatHealTarget)
        && checkCalls(base, kTagFullMoonChargeCalls, kTagFullMoonChargeTarget)
        && checkCalls(base, kTagPrincessKoCalls, kTagPrincessKoTarget)
        && checkCalls(base, kTagCheckRoundEndCalls, kTagCheckRoundEndTarget)
        && checkCalls(base, kTagTimeOverCalls, kTagTimeOverTarget)
        && checkCalls(base, kTagGaugeRatioCalls, kTagGaugeRatioTarget)
        && checkCalls(base, kTagDrawBattleGaugesCalls, kTagDrawBattleGaugesTarget)
        && checkCalls(base, kTagDrawFightersCalls, kTagDrawFightersTarget)
        && checkCalls(base, kGiantBossSpriteDispatchCalls, kGiantBossSpriteDispatchTarget)
        && checkCalls(base, kTagBezelDrawCalls, kTagBezelDrawTarget)
        && checkCalls(base, kTagCmdListOpenCalls, kTagCmdListOpenTarget)
        && memcmp(base + kTagPauseStartSite, kStockTagPauseStart, sizeof(kStockTagPauseStart)) == 0
        && memcmp(base + kTagPauseCharaSelSite, kStockTagPauseCharaSelOp, sizeof(kStockTagPauseCharaSelOp)) == 0
        && memcmp(base + kTagDrawGameSite, kStockTagDrawGameOp, sizeof(kStockTagDrawGameOp)) == 0
        && memcmp(base + kTagLastArcSite, kStockTagLastArc, sizeof(kStockTagLastArc)) == 0;
}

std::vector<i18n::Write> buildBatch(BYTE* base, const i18n::StockImage& stock) {
    using namespace i18n;
    require(image == base && checkPatch(base), "Host instruction check failed");
    require(checkTeamPatch(base, stock), "TEAM instruction check failed");
    std::vector<Hook> hooks;
    const auto append = [&](const auto& entries) {
        hooks.insert(hooks.end(), std::begin(entries), std::end(entries));
    };
    const auto calls = [&](const auto& sites, DWORD target, auto function) {
        for (DWORD site : sites) hooks.push_back(call(site, target, function));
    };
    append(overlayHooks);
    append(optionsHooks);
    append(resourceHooks);
    append(gameTextHooks);
    append(menuHooks);
    append(labelHooks());
    append(gdiHooks);
    append(d3dxHooks);
    append(windowsTextHooks);
    for (const auto& label : kLabels) {
        require(base[label.operand - 1] == 0x68, "Menu operand is not push imm32");
        stock.operand(label.operand, label.literal);
        stock.match(label.literal, DWORD(strlen(label.stock) + 1));
    }
    for (const auto& text : textSites) {
        stock.operand(text.operand, text.literal);
        stock.match(text.literal, DWORD(strlen(reinterpret_cast<const char*>(stock.mapped.data() + text.literal)) + 1));
    }
    for (auto operand : {0x065572u, 0x119715u}) {
        stock.match(operand - 2, 6);
        require(stock.hasRelocation(operand), "Missing LOGFONT loop relocation");
    }
    stock.operand(0x1835B4 + 0x44, 0x034FA0);
    for (DWORD fieldRva : kStoryBaseDirRefs) stock.operand(fieldRva, 0x185FA8);
    for (DWORD fieldRva : {0x06E55Bu, 0x06E58Eu, 0x06E5DBu, 0x06E60Eu, 0x06E65Bu, 0x06E68Eu, 0x06E6DBu,
        0x06E70Eu, 0x06E75Du, 0x06E790u, 0x073AB7u, 0x073AC1u, 0x0DA86Eu, 0x0DA878u, 0x0DD288u})
        stock.operand(fieldRva, 0x185FD0);
    DWORD failedOperand{};
    require(buildTextHooks(hooks, failedOperand), "Text operand decoder rejected host");
    for (const auto& binding : ui::countedSites) {
        require(textBindings.returns[binding.index] == binding.callRva + 5 &&
                rel32Target(binding.callRva) == binding.targetRva,
                "Generated text call map mismatch");
        stock.match(binding.operand - 3, 7);
    }
    gameImage = base;
    originalFillD3dParams = reinterpret_cast<DWORD>(base + kFillD3dParams);
    liveBackBufferResume = reinterpret_cast<DWORD>(base + kLiveBackBufferHook + 16);
    altEnterResume = reinterpret_cast<DWORD>(base + kAltEnterHook + 10);
    hooks.push_back(jump(kLiveBackBufferHook, 16, liveBackBufferHook));
    hooks.push_back(jump(kAltEnterHook, 10, altEnterHook));
    calls(kLoadAppIniCalls, kLoadAppIni, loadAppIniHook);
    calls(kSaveAppIniCalls, kSaveAppIni, saveAppIniHook);
    calls(kFillD3dParamsCalls, kFillD3dParams, fillD3dParamsHook);
    calls(kAppendScreenModeCalls, kAppendScreenMode, appendScreenModeHook);
    calls(kInitScreenModeCalls, kInitScreenMode, initScreenModeHook);
    calls(kReadScreenCfgCalls, kReadScreenCfg, readScreenCfgHook);
    calls(kConfirmScreenCfgCalls, kReadScreenCfg, confirmScreenCfgHook);
    calls(kOnModeChangedCalls, kOnModeChanged, onModeChangedHook);
    calls(kApplyWindowStyleCalls, kApplyWindowStyle, applyWindowStyleHook);
    static constexpr BYTE limit = 0x3C;
    hooks.push_back({kRandomStageLimit + 3, PatchKind::Bytes, 1, 0x64, &limit});
    stageAccept = reinterpret_cast<DWORD>(base + 0x0E29AB);
    stageSkip = reinterpret_cast<DWORD>(base + 0x0E2948);
    hooks.push_back(jump(kStageCursorFilter, sizeof(kStockStageCursorFilter), extendedStageCursor));
    hooks.push_back({kStageTitleCheck, PatchKind::InlineCall, 7, 0, reinterpret_cast<const void*>(stageTitleCheck)});
    calls(kCommitStageCalls, kCommitStageTarget, commitExtendedStage);
    gameDrawQuad = reinterpret_cast<DWORD>(base + kDrawQuad);
    originalDialogueBloom = reinterpret_cast<DialogueBloom>(base + kDialogueBloom);
    calls(kDialogueBloomCalls, kDialogueBloom, drawDialogueMask);
    calls(kVictoryBloomCalls, kDialogueBloom, drawVictoryMask);
    calls(kEndingBloomCalls, kDialogueBloom, drawEndingMask);
    calls(kContinueMonoCalls, kContinueMonoTarget, continueMaskHook);
    // Suppress only the randomly sampled continue_noise00 strips.
    static constexpr BYTE skipNoise[] = {0x90, 0x90, 0x90, 0x90, 0x90};
    hooks.push_back({kContinueNoiseDrawSite, PatchKind::Bytes, sizeof(skipNoise), kDrawQuad, skipNoise});
    calls(kVsTextureCalls, kDrawQuad, drawTexturedQuad);
    calls(kNextStageTextureCalls, kDrawQuad, drawTexturedQuad);
    storyVecPushAddr = reinterpret_cast<DWORD>(base + 0x01F960);
    storyCtxGlobalAddr = reinterpret_cast<DWORD>(base + 0x1CB5B0);
    storyRootResume = reinterpret_cast<DWORD>(base + 0x084253);
    storyPageResume = reinterpret_cast<DWORD>(base + 0x0847E8);
    storyDispatchResume = reinterpret_cast<DWORD>(base + 0x0852BE);
    storyLaunchResume = reinterpret_cast<DWORD>(base + 0x0852F9);
    hooks.push_back(jump(kStoryMenuItemHook, sizeof(kStockStoryMenuItem), storyRootItemHook));
    hooks.push_back(jump(kStoryPageAppendHook, sizeof(kStockStoryPageAppend), storySubmenuPageHook));
    hooks.push_back(jump(kStoryDispatchHook, kStoryDispatchPatchSize, storyDispatchHook));
    calls(kArcadeMenuLaunchCalls, kArcadeMenuLaunch, launchStoryArcade);
    calls(kStageSpriteCalls, kSubmitSprite, submitStageSprite);
    giantBossKoResume = reinterpret_cast<DWORD>(base + 0x0CA930);
    hooks.push_back(jump(kGiantBossKoHook, sizeof(kStockGiantBossKo), giantBossKoHook));
    calls(kArcadeEndingLoadCalls, kArcadeEndingLoad, loadArcadeEnding);
    calls(kArcadeDialogueResultCalls, kArcadeDialogueResult, finishArcadeDialogue);
    calls(kVnMenuTickCalls, kVnMenuTickTarget, tickMenuWithVn);
    calls(kVnBeforeDispatchCalls, kVnBeforeDispatchTarget, dispatchQueuedVnBattle);
    calls(kVnCommitFightCalls, kVnCommitFight, commitVnFight);
    calls(kVnArcadeResultCalls, kVnArcadeResult, captureVnArcadeResult);
    calls(kVnArcadeRulesCalls, kVnArcadeRules, loadVnArcadeRules);
    calls(kArcadeCpuStyleCalls, kArcadeCpuStyle, selectVnCpuStyle);
    calls(kSurvivalCpuStyleMirrorCalls, kArcadeCpuStyle, selectVnCpuStyle);
    calls(kSurvivalCssCommitCalls, kSurvivalCssCommitTarget, commitLocalSelection);
    calls(kSurvivalCssExitCalls, kSurvivalCssExitTarget, survivalCssExitHook);
    calls(kSurvivalRoundInitCalls, kSurvivalRoundInitTarget, initLocalRound);
    calls(kApmBezelLoadCalls, kApmBezelLoadTarget, apmBezelLoadHook);
    hooks.push_back({kSurvivalStageHudIndexSite, PatchKind::InlineCall, 6, 0x3D5EE0, reinterpret_cast<const void*>(survivalStageHudIndexHook)});
    hooks.push_back({kSurvivalDamageScaleModeSite, PatchKind::InlineCall, 5, 0x1CA794, reinterpret_cast<const void*>(localDamageScaleMode)});
    hooks.push_back({kSurvivalDamageScaleWinsSite, PatchKind::InlineCall, 6, 0x3D5EE0, reinterpret_cast<const void*>(survivalDamageScaleWinsHook)});
    calls(kSurvivalWinBannerCalls, kSurvivalWinBannerTarget, survivalWinBannerHook);
    calls(kSurvivalWinDemoSetupCalls, kSurvivalWinDemoSetupTarget, setupLocalWinDemo);
    calls(kSurvivalWinDemoInitCalls, kSurvivalWinDemoInitTarget, survivalWinDemoInitHook);
    calls(kSurvivalWinDemoRenderCalls, kSurvivalWinDemoRenderTarget, survivalWinDemoRenderHook);
    calls(kSurvivalWinHeaderSuppressCalls, kDrawQuad, survivalSuppressWinHeaderQuad);
    calls(kSurvivalWinDemoWaitCalls, kSurvivalWinDemoWaitTarget, survivalWinDemoWaitHook);
    calls(kSurvivalWinDemoAdvanceCalls, kSurvivalWinDemoAdvanceTarget, survivalWinDemoAdvanceHook);
    calls(kSurvivalNameCommitCalls, kSurvivalNameCommitTarget, survivalNameCommitHook);
    calls(kSurvivalRankSceneCalls, kSurvivalRankSceneTarget, survivalRankSceneHook);
    calls(kSurvivalRankLoadCalls, kSurvivalRankLoadTarget, survivalRankLoadHook);
    calls(kSurvivalRankRenderCalls, kSurvivalRankRenderTarget, survivalRankRenderHook);
    calls(kSurvivalRankTop1ScoreCalls, kSurvivalRankTop1ScoreTarget, survivalRankTop1ScoreHook);
    calls(kSurvivalRankSubScoreCalls, kSurvivalRankSubScoreTarget, survivalRankSubScoreHook);
    stock.operand(kSurvivalRankModeOperand, kSurvivalRankModeOrigLiteral);
    hooks.push_back(pointer(kSurvivalRankModeOperand, kSurvivalRankModeFmt, kSurvivalRankModeOrigLiteral));
    // Isolated AACC-native TAG BATTLE (Mode 0x101) hooks
    calls(kTagReplayRuleSyncCalls, kTagReplayRuleSyncTarget, tagReplayRuleSyncHook);
    calls(kTagReplaySaveDirCalls, kTagReplaySaveDirTarget, tagReplaySaveDirHook);
    calls(kTagReplaySaveFileCalls, kTagReplaySaveFileTarget, tagReplaySaveFileHook);
    calls(kTagReplayBrowserRootCalls, kTagReplayBrowserRootTarget, tagReplayBrowserRootHook);
    calls(kTagReplayValidateCalls, kTagReplayValidateTarget, tagReplayValidateHook);
    calls(kTagReplayLoadFileCalls, kTagReplayLoadFileTarget, tagReplayLoadFileHook);
    calls(kTagReplayInitPlaybackCalls, kTagReplayInitPlaybackTarget, tagReplayInitPlaybackHook);
    calls(kTagReplayRowPortraitsCalls, kTagReplayRowPortraitsTarget, tagReplayRowPortraitsHook);
    calls(kTagReplayMatchupCalls, kTagReplayMatchupTarget, tagReplayMatchupHook);
    calls(kTagReplayReturnToMenuCalls, kVnReturnToMenu, tagReplayReturnToMenuHook);
    calls(kTagReplayReturnToBrowserCalls, kTagReplayReturnToBrowserTarget, tagReplayReturnToBrowserHook);
    calls(kTagReplayExhaustionCalls, kTagReplayExhaustionTarget, tagReplayExhaustionHook);
    calls(kVnReturnToMenuCalls, kVnReturnToMenu, tagReplayReturnToMenuHook);
    calls(kTagLoadPartnerSlotCalls, kTagLoadPartnerSlotTarget, tagLoadPartnerSlotHook);
    calls(kTagLoadCpfCalls, kTagLoadCpfTarget, tagLoadCpfHook);
    calls(kTagInitMatchCalls, kTagInitMatchTarget, initLocalMatch);
    calls(kTagCssStageCancelCalls, kTagCssStageCancelTarget, localStageCancel);
    calls(kTagCssGridUpdateCalls, kTagCssGridUpdateTarget, tagCssGridUpdateHook);
    calls(kTagCssState4LockCalls, kTagCssState4LockTarget, tagCssState4LockHook);
    calls(kTagCssState5UnlockCalls, kTagCssState5UnlockTarget, tagCssState5UnlockHook);
    calls(kTagCssDrawSceneCalls, kTagCssDrawSceneTarget, tagCssDrawSceneHook);
    calls(kTagBattleInputCalls, kTagBattleInputTarget, tagBattleInputHook);
    calls(kTagDetectCalls, kTagDetectTarget, tagDetectHook);
    calls(kTagAiTagTypeCalls, kTagAiTagTypeTarget, tagAiTagTypeHook);
    calls(kTagAiTrySwitchCalls, kTagTrySwitchTarget, tagAiTrySwitchHook);
    calls(kTagSwapCalls, kTagSwapTarget, tagSwapHook);
    calls(kTagInactiveCalls, kTagInactiveTarget, tagInactiveHook);
    calls(kTagRetreatWallCalls, kTagRetreatWallTarget, tagRetreatWallHook);
    calls(kTagHeatHealCalls, kTagHeatHealTarget, tagHeatHealHook);
    calls(kTagFullMoonChargeCalls, kTagFullMoonChargeTarget, tagFullMoonChargeHook);
    calls(kTagPrincessKoCalls, kTagPrincessKoTarget, tagPrincessKoHook);
    calls(kTagCheckRoundEndCalls, kTagCheckRoundEndTarget, tagCheckRoundEndHook);
    calls(kTagTimeOverCalls, kTagTimeOverTarget, tagTimeOverHook);
    calls(kTagGaugeRatioCalls, kTagGaugeRatioTarget, tagGaugeRatioHook);
    calls(kTagDrawBattleGaugesCalls, kTagDrawBattleGaugesTarget, tagDrawBattleGaugesHook);
    calls(kTagDrawFightersCalls, kTagDrawFightersTarget, tagDrawFightersHook);
    calls(kGiantBossSpriteDispatchCalls, kGiantBossSpriteDispatchTarget, giantBossSpriteDispatchHook);
    calls(kTagBezelDrawCalls, kTagBezelDrawTarget, tagBezelDrawHook);
    calls(kTagCmdListOpenCalls, kTagCmdListOpenTarget, tagCmdListOpenHook);
    g_tagPauseStartAllow = reinterpret_cast<DWORD>(base + 0x0A2AF8);
    g_tagPauseStartAbove = reinterpret_cast<DWORD>(base + 0x0A2B01);
    g_tagPauseStartNext = reinterpret_cast<DWORD>(base + 0x0A2AF0);
    hooks.push_back(jump(kTagPauseStartSite, sizeof(kStockTagPauseStart), tagPauseStartHook));
    hooks.push_back({kTagPauseCharaSelSite, PatchKind::InlineCall, 5, 0x1CA794, reinterpret_cast<const void*>(tagPauseCharaSelModeHook)});
    hooks.push_back({kTagDrawGameSite, PatchKind::InlineCall, 7, 0x1CA794, reinterpret_cast<const void*>(tagDrawGameModeHook)});
    hooks.push_back({kTagLastArcSite, PatchKind::InlineCall, sizeof(kStockTagLastArc), 0, reinterpret_cast<const void*>(tagLastArcCheckHook)});
    for (DWORD rva : kCpuArcadeModeChecks)
        hooks.push_back({rva, PatchKind::InlineCall, 7, kCpuModeField, reinterpret_cast<const void*>(compareCpuArcadeMode)});
    calls(kVnCircuitUpdateCalls, kVnCircuitUpdate, updateVnCircuit);
    calls(kArcadeBattleDialogueCalls, kArcadeBattleDialogue, loadArcadeBattleDialogue);
    calls(kArcadeBattleDialogueStepCalls, kArcadeBattleDialogueStep, stepArcadeBattleDialogue);
    calls(kArcadeResumeFightCalls, kArcadeResumeFight, resumeArcadeFight);
    cssPickRandomResume = reinterpret_cast<DWORD>(base + kCssPickRandomHook + sizeof(kStockCssPickRandom));
    exRouteRollResume = reinterpret_cast<DWORD>(base + 0x082F01);
    exRouteSkipResume = reinterpret_cast<DWORD>(base + 0x082F66);
    pauseCharaSelectResume = reinterpret_cast<DWORD>(base + kPauseCharaSelectHook + kPauseCharaSelectSize);
    presentResume = reinterpret_cast<DWORD>(base + kPresentHook + sizeof(kStockPresent));
    resetResume = reinterpret_cast<DWORD>(base + kResetHook + sizeof(kStockReset));
    dialogueAutoWaitResume = reinterpret_cast<DWORD>(base + kDialogueAutoWaitHook + sizeof(kStockDialogueAutoWait));
    dialogueVoiceStart = reinterpret_cast<DWORD>(base + 0x1219D0);
    dialogueVoiceResume = reinterpret_cast<DWORD>(base + kDialogueVoiceCall + sizeof(kStockDialogueVoiceCall));
    dialogueGlyphResume = reinterpret_cast<DWORD>(base + kDialogueGlyphHook + sizeof(kStockDialogueGlyph));
    endingLineSlot = reinterpret_cast<DWORD>(base + 0x1154E0);
    endingLineResume = reinterpret_cast<DWORD>(base + kEndingLineSlotCall + sizeof(kStockEndingLineSlotCall));
    endingTimedWaitResume = reinterpret_cast<DWORD>(base + 0x117514);
    storyBgmStart = reinterpret_cast<DWORD>(base + kStoryBgmTarget);
    storyWaitAddress = reinterpret_cast<DWORD>(base + kStoryWaitRva);
    storyWaitResume = reinterpret_cast<DWORD>(base + kStoryWaitHook + kStoryWaitSize);
    storyWaitActive = reinterpret_cast<DWORD>(base + 0x1173A0);
    opMoviePlayFunc = reinterpret_cast<DWORD>(base + 0x119960);
    opMovieResume = reinterpret_cast<DWORD>(base + kOpMoviePlayHook + kOpMoviePatchSize);
    cssOrigBgDrawFunc = reinterpret_cast<DWORD>(base + 0x147920);
    cssDrawResume = reinterpret_cast<DWORD>(base + 0x0E0DCA);
    cssBgSkipResume = reinterpret_cast<DWORD>(base + 0x0E0E55);
    hooks.push_back(jump(kCssGridPostInitHook, sizeof(kStockCssGridPostInit), cssGridPostInitHook));
    hooks.push_back(jump(kCssPickRandomHook, sizeof(kStockCssPickRandom), cssPickRandomHook));
    hooks.push_back(jump(kExRouteHook, kExRoutePatchSize, exRouteHook));
    hooks.push_back(jump(kPauseCharaSelectHook, kPauseCharaSelectSize, pauseCharaSelectHook));
    calls(kCssRouteInitCalls, kCssRouteInitTarget, initCssArcadeState);
    calls(kArcadeRouteRngCalls, kArcadeRouteRngTarget, routeTableRngHook);
    calls(kArcadeIntrusionCalls, kArcadeIntrusionTarget, tryArcadeIntrusion);
    hooks.push_back(jump(kPresentHook, sizeof(kStockPresent), presentHook));
    hooks.push_back(jump(kResetHook, sizeof(kStockReset), resetHook));
    hooks.push_back(jump(kDialogueAutoWaitHook, sizeof(kStockDialogueAutoWait), dialogueAutoWaitHook));
    hooks.push_back(jump(kDialogueVoiceCall, sizeof(kStockDialogueVoiceCall), dialogueVoiceHook));
    hooks.push_back(jump(kDialogueGlyphHook, sizeof(kStockDialogueGlyph), dialogueGlyphHook));
    hooks.push_back({kKorCommandListStep, PatchKind::InlineCall, sizeof(kStockKorCommandListStep), 0, reinterpret_cast<const void*>(korCommandListStepHook)});
    hooks.push_back({kKorWinStep, PatchKind::InlineCall, sizeof(kStockKorWinStep), 0, reinterpret_cast<const void*>(korWinStepHook)});
    hooks.push_back({kKorStoryX, PatchKind::InlineCall, sizeof(kStockKorStoryX), 0, reinterpret_cast<const void*>(korStoryXHook)});
    hooks.push_back({kKorStoryBreak, PatchKind::InlineCall, sizeof(kStockKorStoryBreak), 0, reinterpret_cast<const void*>(korStoryBreakHook)});
    hooks.push_back({kKorStoryStep, PatchKind::InlineCall, sizeof(kStockKorStoryStep), 0, reinterpret_cast<const void*>(korStoryStepHook)});
    hooks.push_back({kKorStoryTriangle, PatchKind::InlineCall, sizeof(kStockKorStoryTriangle), 0, reinterpret_cast<const void*>(korStoryTriangleHook)});
    hooks.push_back(jump(kEndingLineSlotCall, sizeof(kStockEndingLineSlotCall), endingLineHook));
    hooks.push_back(jump(kStoryWaitHook, kStoryWaitSize, storyWaitHook));
    calls(kStoryBgmCalls, kStoryBgmTarget, storyBgmHook);
    calls(kCssBgmCalls, kStoryBgmTarget, cssBgmLoadHook);
    calls(kRushCurtainCalls, 0x0CB1C0, finishRoundCurtain);
    calls(kRushParticipationCalls, 0x029310, rushParticipation);
    calls(kRushStageVisitCalls, 0x0293F0, rushStageVisit);
    calls(kRushEventCalls, 0x09F630, rushEventCheck);
    calls(kRushContinueCalls, 0x093E20, rushContinue);
    calls(kLocalWheelInitCalls, 0x0E7ED0, initLocalWheel);
    calls(kLocalWheelCycleCalls, 0x0E8070, cycleLocalWheel);
    calls(kLocalWheelConfirmCalls, 0x0E8220, confirmLocalWheel);
    calls(kLocalWheelDrawCalls, 0x0E7090, drawLocalWheels);
    calls(kLocalPaletteInputCalls, 0x0E49E0, localPaletteInput);
    calls(kLocalPaletteDrawCalls, 0x0E4FE0, localPaletteDraw);
    calls(kLocalPreviewRefreshCalls, 0x0E36C0, refreshLocalPreview);
    calls(kLocalPreviewDrawCalls, 0x0DFC60, drawLocalPreview);
    calls(kLocalCommandListCalls, 0x0A6390, loadLocalCommandList);
    calls(kLocalScrollBarCalls, 0x0A5F60, drawLocalScrollBar);
    calls(kLocalReplayNameCalls, 0x096A80, localReplayName);
    calls(kCssArcadeResetCalls, kCssRouteInitTarget, resetLocalSelection);
    // Validate direct entries and the relocated operands of the six inline sites.
    stock.match(kRushGameOver, 0x38);
    stock.match(kIntroSetPattern, 16);
    stock.match(kIntroSetFrame, 16);
    stock.match(0x07E950, 15);
    stock.match(0x172C28, 4 * sizeof(DWORD)); // wheel display -> raw moon
    stock.match(0x0B6B30, 0x59); // pattern and frame lookup used above
    stock.match(0x0E3A7D, 12);
    stock.match(0x0E3B77, 14);
    stock.match(0x0A6083, 0x73);
    stock.operand(0x0A6084, 0x1CB6BC);
    stock.operand(0x0E5985, 0x1897E8);
    stock.operand(0x0E5B29, 0x1897E8);
    stock.operand(0x0E487B, 0x189980);
    stock.operand(0x081586, 0x1895F0);
    hooks.push_back({0x0E5982, PatchKind::InlineCall, 7, 0x1897E8, reinterpret_cast<const void*>(cssTileLookup)});
    hooks.push_back({0x0E5B26, PatchKind::InlineCall, 7, 0x1897E8, reinterpret_cast<const void*>(cssCursorTileLookup)});
    hooks.push_back({0x0E4878, PatchKind::InlineCall, 7, 0x189980, reinterpret_cast<const void*>(cssNameLookup)});
    hooks.push_back({0x081583, PatchKind::InlineCall, 7, 0x1895F0, reinterpret_cast<const void*>(cssGridLookup)});
    previewProjectStart = reinterpret_cast<DWORD>(base + 0x0E3A89);
    previewProjectDone = reinterpret_cast<DWORD>(base + 0x0E3B77);
    nativePreviewDraw = reinterpret_cast<DWORD>(base + 0x0DFC60);
    commandHeaderOriginal = reinterpret_cast<DWORD>(base + 0x0A6088);
    commandHeaderDone = reinterpret_cast<DWORD>(base + 0x0A60F3);
    hooks.push_back(jump(0x0E3A7D, 12, loadLocalPreview));
    hooks.push_back(jump(0x0A6083, 5, localCommandHeader));
    hooks.push_back(jump(kOpMoviePlayHook, kOpMoviePatchSize, opMoviePlayHook));
    hooks.push_back(jump(kCssDrawHook, sizeof(kStockCssDraw), cssDrawHook));
    intro::install(base, stock, hooks);
    installTeamHooks(base, hooks);
    return validateBatch(stock, std::move(hooks));
}

void validateRelease(const Snapshot& s) {
    using namespace i18n;
    const auto& catalog = *s->catalog;
    for (size_t i = 0; i < std::size(locales); ++i) {
        auto target = std::make_shared<LocaleSnapshot>(AppLang(i), 1, 0, s->catalog);
        ScopedResolveMode scope(target, "base");
        if (isLocalizedSpriteLang(target->lang)) {
            FontFiles fonts;
            require(fonts.resolveFor(*target), "Missing localized font bank or FontEx texture");
            for (size_t j = 0; j < fonts.count; ++j) {
                const auto raw = readDocument(catalog.gameDirectory, fonts.slots[j]->relative);
                require(fonts.validate(raw.data(), raw.size()), "Invalid bitmap bank");
            }
            for (const auto& item : catalog.records()) if (item.second.encoding == fonts.encoding)
                require(item.second.font_set_id == fonts.slots[0]->font_set_id, "Incompatible bitmap font set");
        }
        auto atlas = routeScene(target, wideAscii(std::string(menuStems[i]) + ".dds"), Operation::PackCheck);
        require(atlas.action == Action::Override && atlas.file && atlas.file->lang == locales[i], "Missing menu atlas");
        auto info = routeScene(target, target->nativeSlot == 1 ? L"information/eng/gamemenuinfo.ini"
                                                               : L"information/jpn/gamemenuinfo.ini", Operation::PackCheck);
        require(info.action == Action::Override && info.file && info.file->lang == locales[i], "Missing menu information");
    }
}

void initialize() noexcept {
    using namespace i18n;
    try {
        const DWORD length = GetModuleFileNameW(nullptr, gameDirectory, MAX_PATH);
        if (!length || length >= MAX_PATH) return;
        wchar_t* name = wcsrchr(gameDirectory, L'\\');
        if (!name || _wcsicmp(name + 1, L"MBAA.exe")) return;
        name[1] = 0;
        if (!appendPath(modDirectory, gameDirectory, L"MBAACC_CN\\")) return;
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + dos->e_lfanew);
        require(dos->e_magic == IMAGE_DOS_SIGNATURE &&
                pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
                pe->FileHeader.TimeDateStamp == kTimeStamp && pe->OptionalHeader.SizeOfImage == kImageSize &&
                pe->OptionalHeader.AddressOfEntryPoint == kEntryPoint, "Unsupported PE");
        ensureThreadStackGuarantee();
        AddVectoredExceptionHandler(1, onStackOverflow);
        std::string error;
        auto catalog = Catalog::load(gameDirectory, error);
        if (!catalog) { report(error.c_str()); return; }
        const StockImage stock(readDocument(gameDirectory, L"MBAA.exe"), image);
        auto first = std::make_shared<LocaleSnapshot>(languageIni.read(gameDirectory, AppLang::Jpn), 1, 0, catalog);
        validateRelease(first);
        auto writes = buildBatch(image, stock);
        sceneRoute = routeScene;
        tagBindSprite = resolveTagBindSprite;
        mediaOpened = mediaWasOpened;
        mediaAlias = opMovieAlias;
        afterFonts = startupBanks;
        beforeFontsReleased = shutdownTeamRuntime;
        options.initialize(first, {beginSwitch, prepareSwitch, validateSwitch, nullptr, finishSwitch,
                                   setLanguageControl, applySwitch});
        if (!commitBatch(writes)) {
            sceneRoute = nullptr;
            tagBindSprite = nullptr;
            mediaOpened = nullptr;
            mediaAlias = nullptr;
            afterFonts = nullptr;
            beforeFontsReleased = nullptr;
            throw std::runtime_error("Cannot install validated hooks");
        }
        localeLog = [](const char* message) noexcept { logLine(message); };
        report("v2 catalog active");
        report(catalog->rev.c_str());
    } catch (const std::exception& e) { report(e.what()); }
      catch (...) { report("Unexpected startup failure"); }
}

using DirectInputCreate = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

DirectInputCreate loadSystemDirectInput() {
    constexpr wchar_t kSuffix[] = L"\\dinput8.dll";
    wchar_t path[MAX_PATH];
    const UINT length = GetSystemDirectoryW(path, MAX_PATH);
    if (!length || length + _countof(kSuffix) > MAX_PATH || wcscat_s(path, kSuffix) != 0) return nullptr;
    const HMODULE library = LoadLibraryW(path);
    if (!library) return nullptr;
    const auto create = reinterpret_cast<DirectInputCreate>(GetProcAddress(library, "DirectInput8Create"));
    if (!create) FreeLibrary(library);
    return create;
}

}  // namespace

extern "C" HRESULT WINAPI ForwardDirectInput8Create(HINSTANCE instance, DWORD version,
                                                       REFIID interfaceId, LPVOID* out,
                                                       LPUNKNOWN outer) {
    // 1194B7 -> [189FF8] -> 0EFEFC precedes archive registration and settings.
    static const bool initialized = (initialize(), true);
    (void)initialized;
    static const auto create = loadSystemDirectInput();
    return create ? create(instance, version, interfaceId, out, outer)
                  : HRESULT_FROM_WIN32(ERROR_MOD_NOT_FOUND);
}
