#pragma once
// Cross-module forward declarations connecting host dispatch, menu hooks, and game mode controllers.
#include "frame.h"
#include <string_view>

// --- Giant Attack Port ---
namespace giant_attack {
bool active() noexcept;
bool cssActive() noexcept;
int dispatch(std::string_view) noexcept;
void appendPage(void*, void*, BYTE*, unsigned, unsigned, unsigned);
void releaseTextures() noexcept;
void setSide(unsigned) noexcept;
} // namespace giant_attack

inline namespace mbaacc {
// --- Expansion Port ---
namespace expansion {
int dispatch(std::string_view) noexcept;
bool cssOwned() noexcept;
int gridUpdate(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
void beforeDispatch() noexcept;
void observe() noexcept;
void shutdown() noexcept;
} // namespace expansion

// --- Host Dispatch, Shared Menu Builders & Mode Queries ---
DWORD nextRandom();
bool localBattleContext(bool allowOnlineCss) noexcept;
bool isAuthorizedBossPlayMode() noexcept;
void* createMenuPageLink(const char* label, const char* target);
void pushMenuItem(void* vec, void* item);
void addStorySubmenuItem(void* vec, const char* label, const char* action);
BYTE* createSubmenu(void* menuRoot, void* parent, const char* title);
void addMenuAllowed(void* page, const char* action);
void appendSubmenuReturn(void* page, bool separator = true);
bool isArcadeMode();
bool inBossRush();
bool shikiBossRushGAkihaPreFightDialogue();
bool isHeroine12Active() noexcept;
void resetNativeRunStats(unsigned side) noexcept;
void shutdownBanks() noexcept;
void cleanupMenuOwnership(DWORD screen) noexcept;
void releaseMenuSprites() noexcept;

// --- Survival Mode Ports ---
bool isSurvivalActive() noexcept;
bool isSurvivalCssActive() noexcept;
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
void appendSurvivalSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent);

// --- 2v2 TEAM Mode Ports ---
bool isTeamActive() noexcept;
bool isTeamCssActive() noexcept;
bool isTeamBattleActive() noexcept;
bool isTeamReplayOwned() noexcept;
bool isTeamReplayPlayback() noexcept;
bool isTeamMenuPageActive() noexcept;
void abortTeamSession(bool returnToMenu) noexcept;
void beginTeamFromMenu(unsigned port, bool replay) noexcept;
void appendTeamSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent);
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
void teamReplenishRaidBoss() noexcept;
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

// --- 2v2 TAG Mode Ports ---
bool isTagActive() noexcept;
bool isTagCssActive() noexcept;
bool isTagBattleActive() noexcept;
bool isTagReplayOwned() noexcept;
void abortTagSession() noexcept;
void releaseTagBezels() noexcept;
void appendTagSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent);
bool tickTagMenuCapturePre() noexcept;
void tickTagMenuSyncPost(void* curRow) noexcept;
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
} // namespace mbaacc
