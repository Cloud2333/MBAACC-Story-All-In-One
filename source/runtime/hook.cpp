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

namespace {

namespace ui = i18n::base_ui;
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
constexpr DWORD kRandomStageLimit = 0x104C0D;
constexpr BYTE kStockRandomStageLimit[] = {0x42, 0x83, 0xFA, 0x64, 0x7C, 0xBD};

constexpr DWORD kDialogueBloom = 0x118950;
constexpr DWORD kDrawQuad = 0x06C160;
constexpr DWORD kDialogueMaskTexture = 0x3CDCA8;
constexpr DWORD kEndingMaskTexture = 0x1CB5DC;
constexpr DWORD kQueuedEffect = 0x3CDB14;
constexpr DWORD kSpriteBlend = 0x1CB62E;
constexpr DWORD kSpriteFilter = 0x1CB62F;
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
constexpr DWORD kVsTextureCalls[] = {0x102F57, 0x10358F, 0x1036D1, 0x1037BF};
constexpr DWORD kNextStageTextureCalls[] = {0x0FA40A, 0x0FA49D, 0x0FA52A, 0x0FA594};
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
constexpr DWORD kEndingLineSlotCall = 0x11683D;
constexpr DWORD kStoryBgmCall = 0x115D5D;
constexpr DWORD kStoryBgmCalls[] = {kStoryBgmCall};
constexpr DWORD kStoryBgmTarget = 0x1213A0;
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
constexpr DWORD kStoryBaseDirOperand = 0x00585FA8;
constexpr DWORD kStoryBaseDirRefs[] = {
    0x06E570, 0x06E5A3, 0x06E5F0, 0x06E623, 0x06E670,
    0x06E6A3, 0x06E6F0, 0x06E723, 0x06E772, 0x06E7A5,
    0x073B02, 0x0DA8B3, 0x0DD28F,
};
// Display integration RVAs and call tables (kept here for offline_regression.py).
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
int g_storyEdition = 0;
bool vsSelected = false;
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

void logLine(const char* line, bool reset = false) {
    wchar_t path[MAX_PATH];
    if (!appendPath(path, modDirectory, L"hook.log")) return;
    HANDLE file = CreateFileW(path, reset ? GENERIC_WRITE : FILE_APPEND_DATA,
                              FILE_SHARE_READ | FILE_SHARE_WRITE,
                              nullptr, reset ? CREATE_ALWAYS : OPEN_ALWAYS,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return;
    DWORD written;
    WriteFile(file, line, static_cast<DWORD>(strlen(line)), &written, nullptr);
    CloseHandle(file);
}

void drawQuad(void* texture, const int* arguments) {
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

    bool sample() {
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
                !caps.dwBufferBytes || !format.nAvgBytesPerSec) return false;
            buffer = playing;
            bufferBytes = caps.dwBufferBytes;
            bytesPerSecond = format.nAvgBytesPerSec;
            previous = 0;
            playedBytes = 0;
        }
        if (cursor >= bufferBytes) return false;
        if (cursor >= previous) playedBytes += cursor - previous;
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
i18n::Route routeScene(const Snapshot& s, const std::wstring& raw, i18n::Operation op);

#include "edition_ui.h"
#include "runtime_crash.h"
#include "runtime_vn.h"

bool isArcadeMode() {
    if (!gameImage || g_vn.menuPaused || g_vn.battle.active()) return false;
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

void __cdecl commitExtendedStage() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kCommitStageTarget)();
    auto& stage = *reinterpret_cast<DWORD*>(gameImage + kLoadedStage);
    if (stage == 58 && shikiBossRushGAkihaPreFightDialogue()) {
        // Keep stage 44 from Stage 7 through pre-fight loading and shiki_boss_rash08's
        // opening GB 44 so stage 58 never flashes before dialogue switches it back.
        stage = 44;
        logLine("Boss Rush: keeping stage 44 before Shiki vs G-Akiha dialogue\r\n", false);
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
        logLine(message, false);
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
        return i18n::host<void*(__thiscall*)(void*, const char*, const char*, int)>(0x035100)(
            item, "ARCADE", "ARCADE_MODE", 0);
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
        return 1;
    }
    if (len == 12 && memcmp(text, "ARCADE_REACT", 12) == 0) {
        setStoryEdition(2);
        return 1;
    }
    // Reset edition whenever entering a non-Arcade mode (VS, Training, Network, Replay, etc.)
    // so g_storyEdition never leaks into non-Story screens.
    const char* const nonArcadeModes[] = {
        "VS_PLAYER", "VS_CPU", "VS_CvC", "VS_TEAM", "VS_REPLAY", "TRAINING_MODE", "TRAINING",
        "NETWORK_MODE", "REPLAY", "TIME_ATTACK", "SCORE_ATTACK", "SURVIVAL",
    };
    for (const char* m : nonArcadeModes) {
        const size_t mlen = strlen(m);
        if (len == mlen && memcmp(text, m, mlen) == 0) {
            setStoryEdition(0);
            vsSelected = !strcmp(m, "VS_PLAYER") || !strcmp(m, "VS_CPU") || !strcmp(m, "VS_CvC") ||
                         !strcmp(m, "VS_TEAM") || !strcmp(m, "NETWORK_MODE");
            break;
        }
    }
    return 0;
}

void __stdcall launchStoryArcade(DWORD side) {
    const auto launch = reinterpret_cast<void (__stdcall*)(DWORD)>(gameImage + kArcadeMenuLaunch);
    auto* settings = *reinterpret_cast<BYTE**>(gameImage + 0x1BB170);
    if (g_storyEdition != boss_rush::edition || !settings) {
        launch(side);
        return;
    }
    // Boss Rush needs the story-capable arcade state even when normal Arcade has Story off.
    auto& storyOff = *reinterpret_cast<DWORD*>(settings + 0x14C);
    const auto previous = storyOff;
    storyOff = 0;
    launch(side);
    storyOff = previous;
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

const char* sceneMode() {
    if (i18n::resolveContext.snapshot) return i18n::resolveContext.mode;
    if (g_vn.menuPaused || g_vn.battle.active()) return "vn";
    if (g_drama.stageLoading || g_drama.playing >= 0 || g_drama.audioPath[0]) return "drama";
    if (isHeroine12Active()) return "heroine12";
    if (isArcadeMode()) {
        if (g_storyEdition == boss_rush::edition) return "boss_rush";
        if (g_storyEdition == 1) return "mbac";
        if (g_storyEdition == 2) return "react";
    }
    return vsSelected ? "vs" : "base";
}

template <size_t N, class... Parts>
std::string_view joinKey(char (&buf)[N], Parts... parts) noexcept {
    size_t len = 0;
    bool ok = true;
    const auto append = [&](std::string_view sv) noexcept {
        if (!ok || sv.size() >= N - len) { ok = false; return; }
        memcpy(buf + len, sv.data(), sv.size());
        len += sv.size();
    };
    (append(std::string_view(parts)), ...);
    if (!ok) return {};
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
        char bossNameBuf[64];
        std::string_view name = leaf;
        if (mode == "boss_rush" && !victory) {
            wchar_t leafWide[64];
            if (leaf.size() >= _countof(leafWide)) return {Action::Absent};
            for (size_t i = 0; i < leaf.size(); ++i) leafWide[i] = static_cast<wchar_t>(leaf[i]);
            const auto* chosen = boss_rush::script({leafWide, leaf.size()}, arcadeFighter(arcadePlayerSide())[2]);
            if (!chosen) return {Action::Absent};
            size_t len = 0;
            while (chosen[len] && len + 1 < _countof(bossNameBuf)) {
                bossNameBuf[len] = static_cast<char>(chosen[len]);
                ++len;
            }
            if (chosen[len]) return {Action::Absent};
            bossNameBuf[len] = '\0';
            name = {bossNameBuf, len};
        }
        const auto scriptFile = [&](std::string_view target) {
            if (endsWith(target, "_table.txt"))
                return file(joinKey(keyBuf, "common/", mode, "/routes/", target));
            return file(joinKey(keyBuf, lang, "/", mode, mode == "vs" ? "/" : "/scripts/", target));
        };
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
        call shouldDrawEditionCss
        test eax, eax
        jz original
        call edition_ui::drawEditionCss
        popad
        jmp dword ptr [cssBgSkipResume]
    original:
        popad
        call dword ptr [cssOrigBgDrawFunc]
        jmp dword ptr [cssDrawResume]
    }
}

void __stdcall filterCssGrid() {
    if (!isArcadeMode() || (g_storyEdition != 1 && g_storyEdition != 2)) return;
    auto* slots = *reinterpret_cast<BYTE**>(gameImage + 0x3D8CA4);
    if (!slots) return;
    const int* layout = (g_storyEdition == 1) ? kMbacGrid : kReactGrid;
    for (int i = 0; i < 63; ++i) {
        *reinterpret_cast<int*>(slots + i * 24 + 8) = layout[i];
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
    if (!isArcadeMode() || (g_storyEdition != 1 && g_storyEdition != 2)) return -1;
    if (g_storyEdition == 1) {
        return kMbacRoster[nextRandom() % _countof(kMbacRoster)];
    }
    return kReactRoster[nextRandom() % _countof(kReactRoster)];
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
    if (g_vn.battle.active()) return FALSE;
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
    // Preserve the AACC-only challenger, including its native qualification.
    // AC's EX table and Re-ACT's Aoko finale are part of their own routes.
    if (g_vn.battle.active() || g_storyEdition != 0) return 0;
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
}

int __stdcall rollArcadeRouteTableIndex(int tableCount, DWORD sideOffset) {
    const int nativeRoll = reinterpret_cast<int (__cdecl*)()>(gameImage + kArcadeRouteRngTarget)();
    if (!isArcadeMode() || tableCount <= 1) return nativeRoll;
    // Preserve native RNG determinism during replay playback and netplay.
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x1CA98C) != 0) return nativeRoll;
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x3E9C48) == 1
        && *reinterpret_cast<const DWORD*>(gameImage + 0x3E9C4C) == 1) {
        return nativeRoll;
    }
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
    const auto it = g_lastArcadeTable.find(key);
    if (it != g_lastArcadeTable.end() && it->second >= 0 && it->second < tableCount) {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount - 1));
        if (pick >= it->second) ++pick;
    } else {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount));
    }
    g_lastArcadeTable[key] = pick;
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
    const DWORD fallback = clock.audioTick + tick - clock.sampledTick;
    if (*reinterpret_cast<const int*>(gameImage + 0x3CF218) != clock.track) return fallback;

    if (!clock.cursor.sample()) return fallback;
    clock.audioTick = clock.cursor.time(60);
    clock.sampledTick = tick;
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
        jns native_wait
        pushad
        push eax
        call waitForEndingTimestamp
        test eax, eax
        popad
        jnz audio_wait
    native_wait:
        mov eax, dword ptr [storyWaitAddress]
        mov eax, dword ptr [eax]
        test eax, eax
        jmp dword ptr [storyWaitResume]
    audio_wait:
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

void __cdecl tickMenuWithVn() {
    ensureThreadStackGuarantee();
    if (*reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) == 25)
        setStoryEdition(0);
    const bool h12Active = isHeroine12Active();
    if (!g_vn.menuPaused && !g_vn.waitForPadRelease &&
        g_drama.requested < 0 && g_drama.playing < 0 && !h12Active && !g_heroine12.waitForRelease) {
        g_vn.clearPadEdges();
        g_heroine12.clearPadEdges();
        reinterpret_cast<void (__cdecl*)()>(gameImage + kVnMenuTickTarget)();
        if (g_drama.returnToStory || g_heroine12.returnToStory) {
            if (auto* context = *reinterpret_cast<void**>(storyCtxGlobalAddr)) {
                reinterpret_cast<void(__thiscall*)(void*, const char*, int)>(
                    gameImage + kSelectMenuPage)(context, "MENU_STORY", 1);
                g_drama.returnToStory = false;
                g_heroine12.returnToStory = false;
            }
        }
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
        if (g_drama.playing >= 0) {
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
    if (!inBossRush()) return false;
    // Matches stock pre-fight dialogue gate 0x473C40 (Story=ON, non-replay, non-EX, script != -1).
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x1CA794) != 0x10) return false;
    if (*reinterpret_cast<const DWORD*>(gameImage + 0x1CA98C) != 0) return false;
    const unsigned side = arcadePlayerSide();
    if (arcadeFighter(side)[2] != boss_rush::shikiId) return false;
    const auto* route = arcadeRoute(side);
    if (route[0x120C / 4] == 1 || route[0] >= route[1]) return false;
    const DWORD* encounter = route + 3 + route[0] * 9;
    return encounter[0] == boss_rush::gAkihaId && encounter[7] != ~0u;
}

bool restoreBossRushGAkihaStage() {
    if (!inBossRush()) return true;
    const unsigned side = arcadePlayerSide();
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
    if (g_vn.battle.active()) {
        logLine("VN battle: using native encounter without dialogue\r\n");
        return 0;
    }
    const int loaded = reinterpret_cast<int (__fastcall*)(const char*)>(gameImage + kArcadeBattleDialogue)(path);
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
    restoreBossRushGAkihaStage();
    reinterpret_cast<void (__cdecl*)()>(gameImage + kArcadeResumeFight)();
}

bool bossRushCleared() {
    if (!inBossRush()) return false;
    const auto* route = arcadeRoute(arcadePlayerSide());
    return route[1] != 0 && route[0] >= route[1];
}

int __cdecl loadArcadeEnding() {
    const auto load = reinterpret_cast<int (__cdecl*)()>(gameImage + kArcadeEndingLoad);
    if (!bossRushCleared()) return load();

    // SLPM-55184 0x1D7BA8 branches around the arcade ED controller in
    // Boss Rush. Only Shiki reaches SHIKI_BOSS_END at 0x1D7D78.
    int loaded = 0;
    if (arcadeFighter(arcadePlayerSide())[2] == boss_rush::shikiId)
        loaded = load();
    else
        reinterpret_cast<void (__cdecl*)()>(gameImage + kArcadeDialogueReset)();
    if (!loaded) reinterpret_cast<void (__cdecl*)()>(gameImage + kVnReturnToMenu)();
    return loaded;
}

int __stdcall finishArcadeDialogue(int result) {
    // The Shiki epilogue returns ED, or the native skip/fade completion.
    const bool rushEndingComplete = (result == 0xFF || result == 0x100) &&
        bossRushCleared() &&
        *reinterpret_cast<const DWORD*>(gameImage + kVnCurrentScreen) == 9 &&
        *reinterpret_cast<const DWORD*>(gameImage + kArcadeDialoguePhase) == 1;
    const int nativeResult = reinterpret_cast<int (__stdcall*)(int)>(gameImage + kArcadeDialogueResult)(result);
    if (rushEndingComplete) {
        reinterpret_cast<void (__cdecl*)()>(gameImage + kVnReturnToMenu)();
        return 1; // The caller releases the dialogue, stage and voice.
    }
    return nativeResult;
}

void __fastcall submitStageSprite(DWORD* sprite) {
    // Keep the native camera, tile alpha and effects. The floor sorts after
    // the giant body and before ordinary fighters.
    const bool reactFloor = g_vn.gakihaBattle && sprite[6] == 0x700E0001 && sprite[14] == 1;
    // Keep stage 58's floor ahead of G-Akiha even while the battle actors
    // are being removed during the switch to dialogue.
    const bool bossRushFloor = sprite[6] == 0x703A0000 && sprite[14] == 0 && inBossRush()
        && (arcadeFighter(0)[2] == boss_rush::gAkihaId || arcadeFighter(1)[2] == boss_rush::gAkihaId);
    if (reactFloor || bossRushFloor) sprite[1] = 320;
    reinterpret_cast<void (__thiscall*)(DWORD*)>(gameImage + kSubmitSprite)(sprite);
}

void __stdcall onD3dPresent(IDirect3DDevice9* dev) {
    ensureThreadStackGuarantee();
    if (!dev || !gameImage || deviceLost) return;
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
    for (DWORD rva : kStoryBaseDirRefs) {
        DWORD actual;
        memcpy(&actual, base + rva, sizeof(actual));
        if (actual != kStoryBaseDirOperand + delta) return false;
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
        || memcmp(base + kEndingLineSlotCall, kStockEndingLineSlotCall, sizeof(kStockEndingLineSlotCall)) != 0
        || base[kStoryWaitHook] != 0xA1 || waitOperand != reinterpret_cast<DWORD>(base + kStoryWaitRva)
        || base[kStoryWaitHook + 5] != 0x85 || base[kStoryWaitHook + 6] != 0xC0
        || memcmp(base + kCssDrawHook, kStockCssDraw, sizeof(kStockCssDraw)) != 0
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
        && checkCalls(base, kCommitStageCalls, kCommitStageTarget);
}

std::vector<i18n::Write> buildBatch(BYTE* base, const i18n::StockImage& stock) {
    using namespace i18n;
    require(image == base && checkPatch(base), "Host instruction check failed");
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
        require(stock.relocations.count(operand) != 0, "Missing LOGFONT loop relocation");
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
    calls(kArcadeEndingLoadCalls, kArcadeEndingLoad, loadArcadeEnding);
    calls(kArcadeDialogueResultCalls, kArcadeDialogueResult, finishArcadeDialogue);
    calls(kVnMenuTickCalls, kVnMenuTickTarget, tickMenuWithVn);
    calls(kVnBeforeDispatchCalls, kVnBeforeDispatchTarget, dispatchQueuedVnBattle);
    calls(kVnCommitFightCalls, kVnCommitFight, commitVnFight);
    calls(kVnArcadeResultCalls, kVnArcadeResult, captureVnArcadeResult);
    calls(kVnArcadeRulesCalls, kVnArcadeRules, loadVnArcadeRules);
    calls(kArcadeCpuStyleCalls, kArcadeCpuStyle, selectVnCpuStyle);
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
    hooks.push_back(jump(kEndingLineSlotCall, sizeof(kStockEndingLineSlotCall), endingLineHook));
    hooks.push_back(jump(kStoryWaitHook, kStoryWaitSize, storyWaitHook));
    calls(kStoryBgmCalls, kStoryBgmTarget, storyBgmHook);
    hooks.push_back(jump(kOpMoviePlayHook, kOpMoviePatchSize, opMoviePlayHook));
    hooks.push_back(jump(kCssDrawHook, sizeof(kStockCssDraw), cssDrawHook));
    return validateBatch(stock, std::move(hooks));
}

void validateRelease(const Snapshot& s) {
    using namespace i18n;
    const auto& catalog = *s->catalog;
    std::string fontId;
    const auto zh = std::make_shared<LocaleSnapshot>(AppLang::Zh, 1, 0, s->catalog);
    for (const auto* key : fontPaths) {
        auto r = resolve(*zh, "base", key, Operation::PackCheck);
        require(r.file && r.action == Action::Override && r.file->lang == "zh" &&
                r.file->encoding == "bitmap-zh" && !r.file->font_set_id.empty(), "Missing zh font");
        if (fontId.empty()) fontId = r.file->font_set_id;
        const auto raw = readDocument(catalog.gameDirectory, r.file->relative);
        require(validBitmap(raw.data(), raw.size()), "Invalid bitmap bank");
    }
    for (const auto& item : catalog.records()) if (item.second.encoding == "bitmap-zh")
        require(item.second.font_set_id == fontId, "Incompatible bitmap font set");
    require(resolve(*zh, "base", "grp/fontex00.dds", Operation::PackCheck).action == Action::Override,
            "Missing zh FontEx00");
    for (int i = 0; i < 3; ++i) {
        auto target = std::make_shared<LocaleSnapshot>(AppLang(i), 1, 0, s->catalog);
        ScopedResolveMode scope(target, "base");
        auto atlas = routeScene(target, wideAscii(std::string(menuStems[i]) + ".dds"), Operation::PackCheck);
        require(atlas.action == Action::Override && atlas.file->lang == locales[i], "Missing menu atlas");
        auto info = routeScene(target, i == 1 ? L"information/eng/gamemenuinfo.ini"
                                              : L"information/jpn/gamemenuinfo.ini", Operation::PackCheck);
        require(info.action == Action::Override && info.file->lang == locales[i], "Missing menu information");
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
        if (wcslen(gameDirectory) + 16 >= MAX_PATH || !appendPath(modDirectory, gameDirectory, L"MBAACC_CN\\")) return;
        ensureThreadStackGuarantee();
        AddVectoredExceptionHandler(1, onStackOverflow);
        std::string error;
        auto catalog = Catalog::load(gameDirectory, error);
        if (!catalog) { report(error.c_str()); return; }
        const StockImage stock(readDocument(gameDirectory, L"MBAA.exe"), image);
        const auto dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(image);
        const auto pe = reinterpret_cast<const IMAGE_NT_HEADERS32*>(image + dos->e_lfanew);
        require(pe->Signature == IMAGE_NT_SIGNATURE && pe->FileHeader.Machine == IMAGE_FILE_MACHINE_I386 &&
                pe->FileHeader.TimeDateStamp == kTimeStamp && pe->OptionalHeader.SizeOfImage == kImageSize &&
                pe->OptionalHeader.AddressOfEntryPoint == kEntryPoint, "Unsupported PE");
        auto first = std::make_shared<LocaleSnapshot>(languageIni.read(gameDirectory, AppLang::Zh), 1, 0, catalog);
        validateRelease(first);
        auto writes = buildBatch(image, stock);
        sceneRoute = routeScene;
        mediaOpened = mediaWasOpened;
        mediaAlias = opMovieAlias;
        afterFonts = startupBanks;
        beforeFontsReleased = shutdownBanks;
        options.initialize(first, {beginSwitch, prepareSwitch, validateSwitch, nullptr, finishSwitch,
                                   setLanguageControl, applySwitch});
        require(commitBatch(writes), "Cannot install validated hooks");
        localeLog = [](const char* message) noexcept { logLine(message); };
        report("v2 catalog active");
        report(catalog->rev.c_str());
    } catch (const std::exception& e) { report(e.what()); }
      catch (...) { report("Unexpected startup failure"); }
}

using DirectInputCreate = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);

DirectInputCreate loadSystemDirectInput() {
    wchar_t path[MAX_PATH];
    const UINT length = GetSystemDirectoryW(path, MAX_PATH);
    if (!length || length >= MAX_PATH || wcscat_s(path, L"\\dinput8.dll") != 0) return nullptr;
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
