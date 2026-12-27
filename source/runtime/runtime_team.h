#pragma once
// Included once by hook.cpp, after the native menu, shared TAG and Survival dispatchers.
#include "team/team_state.h"
#include "team/team_config.h"
#include "team/team_names.h"
#include "team/team_replay.h"
#include "team/team_hud.h"
#include "team/team_outline.h"

// Whole-instruction signatures for the verified Steam PE32 image.
constexpr DWORD kTeamMenuHintCalls[] = {0x084DD4};
constexpr DWORD kTeamMenuHintTarget = 0x003F50;
constexpr DWORD kTeamVsDrawCalls[] = {0x0919E0};
constexpr DWORD kTeamVsDrawTarget = 0x104A50;
constexpr DWORD kTeamHeatTimerCalls[] = {0x0CCD27};
constexpr DWORD kTeamHeatTimerTarget = 0x072E70;
constexpr DWORD kTeamPollCalls[] = {0x0EFF93};
constexpr DWORD kTeamPollTarget = 0x0683E0;
constexpr DWORD kTeamInputFrameCalls[] = {0x0C5AE5};
constexpr DWORD kTeamInputFrameTarget = 0x0C5600;
constexpr DWORD kTeamPauseCalls[] = {0x0A2A57};
constexpr DWORD kTeamPauseTarget = 0x0A2AB0;
constexpr DWORD kTeamPushboxCalls[] = {0x07A942};
constexpr DWORD kTeamPushboxTarget = 0x0C5D20;
constexpr DWORD kTeamCameraCalls[] = {0x07AA2C};
constexpr DWORD kTeamCameraTarget = 0x0A1C90;
constexpr DWORD kTeamScriptCalls[] = {0x0C614B, 0x0C6562};
constexpr DWORD kTeamScriptTarget = 0x0BFAD0;
constexpr DWORD kTeamTargetCalls[] = {0x0AB5E8, 0x0B52E9, 0x0C11E0};
constexpr DWORD kTeamTargetTarget = 0x0BA430;
constexpr DWORD kTeamCommandTargetCalls[] = {0x0BFFA8};
constexpr DWORD kTeamCommandTargetTarget = 0x0BFED0;
constexpr DWORD kTeamDisposeCalls[] = {0x08B6F5};
constexpr DWORD kTeamDisposeTarget = 0x06F0E0;
constexpr DWORD kTeamVsPostInitCalls[] = {0x0922F6};
constexpr DWORD kTeamVsPostInitTarget = 0x092DD0;
constexpr DWORD kTeamMaskHeatQuerySite = 0x072EAD;
constexpr BYTE kStockTeamMaskHeatQuery[] = {0xF7, 0xC3, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskHudSite = 0x07B966;
constexpr BYTE kStockTeamMaskHud[] = {0x81, 0xE1, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskAiSite = 0x0A7CB4;
constexpr BYTE kStockTeamMaskAi[] = {0x81, 0xE6, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskScriptSite = 0x0AC126;
constexpr BYTE kStockTeamMaskScript[] = {0x81, 0xE2, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskTickSite = 0x0B75A3;
constexpr BYTE kStockTeamMaskTick[] = {0x81, 0xE1, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskBreakOwnerSite = 0x0C7F30;
constexpr BYTE kStockTeamMaskBreakOwner[] = {0x25, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskBreakWriteSite = 0x0C809A;
constexpr BYTE kStockTeamMaskBreakWrite[] = {0x81, 0xE1, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskGainSite = 0x0CF563;
constexpr BYTE kStockTeamMaskGain[] = {0x81, 0xE3, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskOwnerSite = 0x0B6FE1;
constexpr BYTE kStockTeamMaskOwner[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskActivateSite = 0x0B7140;
constexpr BYTE kStockTeamMaskActivate[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskSetStateSite = 0x0B7393;
constexpr BYTE kStockTeamMaskSetState[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskGetStateSite = 0x0B74E0;
constexpr BYTE kStockTeamMaskGetState[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskSparkSite = 0x0BBB49;
constexpr BYTE kStockTeamMaskSpark[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskCanActivateSite = 0x0BBD5C;
constexpr BYTE kStockTeamMaskCanActivate[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskCanHeatSite = 0x0BBDBF;
constexpr BYTE kStockTeamMaskCanHeat[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskAltSparkSite = 0x0BC2D6;
constexpr BYTE kStockTeamMaskAltSpark[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskCanSpendSite = 0x0BE160;
constexpr BYTE kStockTeamMaskCanSpend[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskQueueSpendSite = 0x0BE1E0;
constexpr BYTE kStockTeamMaskQueueSpend[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskCommitSpendSite = 0x0BE2B2;
constexpr BYTE kStockTeamMaskCommitSpend[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskBreakStateSite = 0x0BE478;
constexpr BYTE kStockTeamMaskBreakState[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskMultiplierSite = 0x0BE4D0;
constexpr BYTE kStockTeamMaskMultiplier[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskBreakLockSite = 0x0BE520;
constexpr BYTE kStockTeamMaskBreakLock[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskSetBreakSite = 0x0BE573;
constexpr BYTE kStockTeamMaskSetBreak[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskFullChargeSite = 0x0BEC6B;
constexpr BYTE kStockTeamMaskFullCharge[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamMaskLastArcSite = 0x0BF568;
constexpr BYTE kStockTeamMaskLastArc[] = {0xF7, 0x05, 0x94, 0xA7, 0x5C, 0x00, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamScriptOwnerSite = 0x0B4853;
constexpr BYTE kStockTeamScriptOwner[] = {0x89, 0x95, 0x40, 0xFF, 0xFF, 0xFF};
constexpr DWORD kTeamScriptSideSite = 0x0B5542;
constexpr BYTE kStockTeamScriptSide[] = {0x83, 0xBD, 0x40, 0xFF, 0xFF, 0xFF, 0x00};
constexpr DWORD kTeamLocalHeatSite = 0x0C2139;
constexpr BYTE kStockTeamLocalHeat[] = {0x8B, 0x45, 0xD8, 0x0F, 0xB6, 0x80, 0xE4, 0x00, 0x00, 0x00};
constexpr DWORD kTeamMoonSite = 0x073488;
constexpr BYTE kStockTeamMoon[] = {0x8B, 0x45, 0x08, 0x89, 0x86, 0x04, 0x01, 0x00, 0x00};
constexpr DWORD kTeamCssInputSite = 0x07F210;
constexpr BYTE kStockTeamCssInput[] = {0x8D, 0x72, 0x04, 0x85, 0xD2};
constexpr DWORD kTeamPadStatusSite = 0x068453;
constexpr BYTE kStockTeamPadStatus[] = {0xFF, 0x50, 0x24, 0x8B, 0x44, 0x24, 0x10};
constexpr DWORD kTeamPadMapSite = 0x0EFFA5;
constexpr BYTE kStockTeamPadMap[] = {0xE9, 0x36, 0x00, 0x00, 0x00};
constexpr DWORD kTeamXInputSite = 0x068026;
constexpr BYTE kStockTeamXInput[] = {0x8B, 0x1D, 0xA4, 0xB3, 0x56, 0x00};
constexpr DWORD kTeamKoHitSite = 0x0C9E1A;
constexpr BYTE kStockTeamKoHit[] = {0x88, 0x87, 0xB2, 0x01, 0x00, 0x00};
constexpr DWORD kTeamKoScriptSite = 0x0B3D8A;
constexpr BYTE kStockTeamKoScript[] = {0x88, 0x86, 0xB2, 0x01, 0x00, 0x00};
constexpr DWORD kTeamRevivalSite = 0x0C2828;
constexpr BYTE kStockTeamRevival[] = {0xC6, 0x87, 0xB2, 0x01, 0x00, 0x00, 0x00};
constexpr DWORD kTeamFaceSite = 0x0C5A39;
constexpr BYTE kStockTeamFace[] = {0x80, 0x3E, 0x00, 0x0F, 0x84, 0x99, 0x00, 0x00, 0x00};
constexpr DWORD kTeamUpdateSite = 0x0C5B01;
constexpr BYTE kStockTeamUpdate[] = {0x80, 0x3F, 0x00, 0x0F, 0x84, 0x03, 0x02, 0x00, 0x00};
constexpr DWORD kTeamActionSite = 0x0C64A5;
constexpr BYTE kStockTeamAction[] = {0x80, 0xBF, 0xE0, 0xFC, 0xFF, 0xFF, 0x00};
constexpr DWORD kTeamHitSideSite = 0x0C776B;
constexpr BYTE kStockTeamHitSide[] = {0xF7, 0x47, 0x3C, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamThrowSideSite = 0x0C7BF2;
constexpr BYTE kStockTeamThrowSide[] = {0xF7, 0x47, 0x3C, 0x00, 0x02, 0x00, 0x00};
constexpr DWORD kTeamEffectASite = 0x0AB780;
constexpr BYTE kStockTeamEffectA[] = {0x7C, 0xEE, 0x33, 0xF6, 0xEB, 0x0C};
constexpr DWORD kTeamEffectBSite = 0x0ABBE0;
constexpr BYTE kStockTeamEffectB[] = {0x7C, 0xEE, 0x33, 0xC0, 0xEB, 0x0B};
constexpr DWORD kTeamEffectCSite = 0x0ABC53;
constexpr BYTE kStockTeamEffectC[] = {0x7C, 0xEE, 0x33, 0xDB, 0xEB, 0x0C};
constexpr DWORD kTeamImpactSite = 0x0C9A61;
constexpr BYTE kStockTeamImpact[] = {0x7C, 0xEE, 0x33, 0xC0, 0xEB, 0x0B};
constexpr DWORD kTeamVisualSite = 0x0AC076;
constexpr BYTE kStockTeamVisual[] = {0x7C, 0xF0, 0x33, 0xC0, 0x5E, 0xC3};
constexpr DWORD kTeamVisualASite = 0x0ACF75;
constexpr BYTE kStockTeamVisualA[] = {0x7C, 0xF0, 0x33, 0xF6, 0xEB, 0x0D};
constexpr DWORD kTeamVisualBSite = 0x0AD0C5;
constexpr BYTE kStockTeamVisualB[] = {0x7C, 0xF0, 0x33, 0xFF, 0xEB, 0x0D};
constexpr DWORD kTeamVisualCSite = 0x0AD66E;
constexpr BYTE kStockTeamVisualC[] = {0x7C, 0xF0, 0x33, 0xF6, 0xEB, 0x0D};
constexpr DWORD kTeamVisualDSite = 0x0AD6DE;
constexpr BYTE kStockTeamVisualD[] = {0x7C, 0xF0, 0x33, 0xF6, 0xEB, 0x0D};
constexpr DWORD kTeamVisualESite = 0x0AD775;
constexpr BYTE kStockTeamVisualE[] = {0x7C, 0xF0, 0x33, 0xFF, 0xEB, 0x0D};
constexpr DWORD kTeamVisualFSite = 0x0AEA36;
constexpr BYTE kStockTeamVisualF[] = {0x7C, 0xF0, 0x33, 0xFF, 0xEB, 0x0D};

constexpr DWORD kTeamRingCalls[] = {0x07D4C1, 0x07D567};
constexpr DWORD kTeamRingTarget = 0x06C370;
constexpr DWORD kTeamCssSubmitCalls[] = {0x06D4DD};
constexpr DWORD kTeamCssSubmitTarget = 0x1114B0;
constexpr DWORD kTeamRngCalls[] = {0x099D24};
constexpr DWORD kTeamRecorderCalls[] = {0x09185B};
constexpr DWORD kTeamResizeCalls[] = {0x09DEB5};
constexpr DWORD kTeamReaderCalls[] = {0x09DF20};
constexpr DWORD kTeamFilerCalls[] = {0x095C36};
constexpr DWORD kTeamLockedTextureCalls[] = {0x0969A2, 0x097D82, 0x10E6E2, 0x10E742, 0x10E7A2, 0x10E887};
constexpr DWORD kTeamLockedTextureTarget = 0x1104D0;

// Unmodified producers/consumers whose ABI or return address is used below.
constexpr DWORD kTeamFlatSubmitCalls[] = {0x06C24A};
constexpr DWORD kTeamFlatSubmitTarget = 0x06D420;
constexpr DWORD kTeamChargedVisualCalls[] = {0x0ACE31, 0x0AD370, 0x0AD490, 0x0AD5B0, 0x0ADBF7};
constexpr DWORD kTeamChargedVisualTarget = 0x0AC060;
constexpr DWORD kTeamWrapTarget = 0x10E600;
constexpr DWORD kTeamReplayRowCalls[] = {0x098895};
constexpr DWORD kTeamReplayRowTarget = 0x10E6C0;
constexpr DWORD kTeamFreeShellCalls[] = {0x10E5E8};
constexpr DWORD kTeamFreeShellTarget = 0x12CF2D;
constexpr DWORD kTeamRngStepCalls[] = {0x099D02};
constexpr DWORD kTeamRngStepTarget = 0x079990;

constexpr DWORD kTeamAcquirePadSite = 0x068432;
constexpr BYTE kStockTeamAcquirePad[] = {0x8B, 0x06, 0x56, 0xFF, 0x50, 0x1C, 0x3D, 0x1E, 0x00, 0x07, 0x80, 0x74, 0xF3};
constexpr DWORD kTeamAcquireKeyboardSite = 0x068510;
constexpr BYTE kStockTeamAcquireKeyboard[] = {0x8B, 0x03, 0x53, 0xFF, 0x50, 0x1C, 0x3D, 0x1E, 0x00, 0x07, 0x80, 0x74, 0xF3};
constexpr DWORD kTeamAcquireMouseSite = 0x068600;
constexpr BYTE kStockTeamAcquireMouse[] = {0x8B, 0x06, 0x56, 0xFF, 0x50, 0x1C, 0x3D, 0x1E, 0x00, 0x07, 0x80, 0x74, 0xF3};
constexpr DWORD kTeamVisualChargeSite = 0x0ADC5F;
constexpr BYTE kStockTeamVisualCharge[] = {0xFF, 0x05, 0xB4, 0x4C, 0x68, 0x00};
constexpr DWORD kTeamTextureShellSite = 0x10E614;
constexpr BYTE kStockTeamTextureShell[] = {0x83, 0xC4, 0x04, 0x85, 0xF6};
constexpr DWORD kTeamTextureInnerSite = 0x10E63F;
constexpr BYTE kStockTeamTextureInner[] = {0x83, 0xC4, 0x10, 0x85, 0xC0};
constexpr DWORD kTeamHeaderTextureSite = 0x0969D5;
constexpr BYTE kStockTeamHeaderTexture[] = {0x8B, 0x0B, 0xFF, 0x71, 0x08};
constexpr DWORD kTeamDetailTextureSite = 0x097DBE;
constexpr BYTE kStockTeamDetailTexture[] = {0x8B, 0x0B, 0xFF, 0x71, 0x08};
constexpr DWORD kTeamRowTextureSite = 0x09889A;
constexpr BYTE kStockTeamRowTexture[] = {0x8B, 0xF0, 0x83, 0xC4, 0x04};
constexpr DWORD kTeamReplaySeekSite = 0x0A2FA9;
constexpr BYTE kStockTeamReplaySeek[] = {0xA3, 0x08, 0x9C, 0x7E, 0x00};
constexpr DWORD kTeamBatchCountSite = 0x0ACD8D;
constexpr BYTE kStockTeamBatchCount[] = {0x89, 0x4D, 0x08};
constexpr DWORD kTeamBatchChargeSite = 0x0AD9BC;
constexpr BYTE kStockTeamBatchCharge[] = {0x8B, 0x4D, 0x08, 0xA1, 0xB4, 0x4C, 0x68, 0x00, 0x03, 0xC1, 0xA3, 0xB4, 0x4C, 0x68, 0x00};
constexpr DWORD kTeamRoundDestroySite = 0x09E310;
constexpr BYTE kStockTeamRoundDestroy[] = {0x56, 0x57, 0x8B, 0xF9, 0x8B, 0x37};
constexpr DWORD kTeamRngRetASite = 0x09E2DF;
constexpr BYTE kStockTeamRngRetA[] = {0xC2, 0x04, 0x00};
constexpr DWORD kTeamRngRetBSite = 0x09E302;
constexpr BYTE kStockTeamRngRetB[] = {0xC2, 0x04, 0x00};

constexpr char kTeamMenuPage[] = "MENU_TEAM";
constexpr char kTeamSaveDir[] = "./MBAACC_CN/Replays/Team/";
constexpr const char* kTeamMatchHints[] = {
    "TEAM_MATCHUP_0", "TEAM_MATCHUP_1", "TEAM_MATCHUP_2",
    "TEAM_MATCHUP_3", "TEAM_MATCHUP_4", "TEAM_MATCHUP_5"
};

// All TEAM addresses below are RVAs. The original two-side selector and four
// physical bodies are shared with TAG, but none of its session or meter state is.
template<class T = DWORD> inline T& teamMem(DWORD rva) noexcept {
    return *reinterpret_cast<T*>(gameImage + rva);
}
template<class T = DWORD> inline T& teamAt(BYTE* p, DWORD off) noexcept {
    return *reinterpret_cast<T*>(p + off);
}
struct TeamPadMap {
    int device;
    char name[256];
    int val[24];
};
static_assert(sizeof(TeamPadMap) == 0x164);
inline TeamPadMap* teamPads() noexcept { return reinterpret_cast<TeamPadMap*>(gameImage + 0x3D5490); }

struct TeamHostBackup {
    bool valid = false;
    DWORD timer{}, wins{}, difficulty{}, damage{}, sudden{}, mode{}, replay{}, training{}, maxHp{};
    DWORD autoCpu{}, replayPort{}, stage{}, cursor[2]{}, teamInfo[2][4]{}, slots[4][11]{};
    DWORD playerReady[2]{}, pauseOwner{}, inputMode{}, replayHeader[13]{}, recordingEnabled{};
    BYTE cameraMask[4]{};
    BYTE side{}, offline{}, special{}, stageByte{};
    TeamPadMap extra[2]{};

    void save() noexcept {
        if (valid) return;
        timer = teamMem(0x1C9C64);
        wins = teamMem(0x1BEF6C);
        difficulty = teamMem(0x1CA980);
        damage = teamMem(0x1C5148);
        sudden = teamMem(0x1C9C78);
        maxHp = teamMem(0x1C5108);
        mode = teamMem(0x1CA794);
        replay = teamMem(0x3E9B94);
        training = teamMem(0x3E9B90);
        autoCpu = teamMem(0x1BF840);
        replayPort = teamMem(0x3E9C54);
        recordingEnabled = teamMem(0x3E9C40);
        playerReady[0] = teamMem(0x3B4508);
        playerReady[1] = teamMem(0x3B4524);
        pauseOwner = teamMem(0x1CB658);
        inputMode = teamMem(0x1BF844);
        memcpy(replayHeader, gameImage + 0x3E9BC8, sizeof(replayHeader));
        memcpy(cameraMask, gameImage + 0x1BEFFC, sizeof(cameraMask));
        stage = teamMem(0x3B6228);
        stageByte = gameImage[0x1CB64A];
        side = gameImage[0x1C9C97];
        offline = gameImage[0x1C444E];
        special = gameImage[0x1BB6A3];
        memcpy(extra, teamPads() + 2, sizeof(extra));
        memcpy(slots, tagSlotCfg(0), sizeof(slots));
        for (unsigned t = 0; t != 2; ++t) {
            memcpy(teamInfo[t], tagTeamInfo(t), sizeof(teamInfo[t]));
            cursor[t] = teamMem(0x3B44B0 + t * 4);
        }
        valid = true;
    }
    void restoreRules() const noexcept {
        if (!valid) return;
        teamMem(0x1C9C64) = timer;
        teamMem(0x1BEF6C) = wins;
        teamMem(0x1CA980) = difficulty;
        teamMem(0x1C5148) = damage;
        teamMem(0x1C9C78) = sudden;
        // Even an aborted load or an inherited stale 110% maximum must exit at stock HP.
        teamMem(0x1C5108) = maxHp == team::kStockBaseHp ? maxHp : team::kStockBaseHp;
    }
    void restore() noexcept {
        if (!valid) return;
        restoreRules();
        teamMem(0x1CA794) = mode;
        teamMem(0x3E9B94) = replay;
        teamMem(0x3E9B90) = training;
        teamMem(0x1BF840) = autoCpu;
        teamMem(0x3E9C54) = replayPort;
        teamMem(0x3E9C40) = recordingEnabled;
        teamMem(0x3B4508) = playerReady[0];
        teamMem(0x3B4524) = playerReady[1];
        teamMem(0x1CB658) = pauseOwner;
        teamMem(0x1BF844) = inputMode;
        memcpy(gameImage + 0x3E9BC8, replayHeader, sizeof(replayHeader));
        memcpy(gameImage + 0x1BEFFC, cameraMask, sizeof(cameraMask));
        teamMem(0x3B6228) = stage;
        gameImage[0x1CB64A] = stageByte;
        gameImage[0x1C9C97] = side;
        gameImage[0x1C444E] = offline;
        gameImage[0x1BB6A3] = special;
        memcpy(teamPads() + 2, extra, sizeof(extra));
        memcpy(tagSlotCfg(0), slots, sizeof(slots));
        for (unsigned t = 0; t != 2; ++t) {
            memcpy(tagTeamInfo(t), teamInfo[t], sizeof(teamInfo[t]));
            teamMem(0x3B44B0 + t * 4) = cursor[t];
        }
        valid = false;
    }
};

struct TeamRound {
    struct Member {
        DWORD koOrder{};
        unsigned attacker = 4;
        int x{}, y{};
        DWORD action{}, stable{}, age{};
        BYTE camera{};
        bool frozen{};
    } slot[4]{};
    DWORD koSerial{}, tick{};
    bool timeout{}, ended{};
};
// Present and the native menu dispatcher publish / revoke these borrowed
// references directly. Keep their dependent state on the same lifetime.
bool g_teamOutlineEnabled{};
struct TeamRenderDevice {
    IDirect3DDevice9* ptr{};
    void operator=(IDirect3DDevice9* dev) noexcept {
        ptr = dev;
        if (dev && g_teamOutlineEnabled)
            team_outline::onDeviceReady(dev, static_cast<uint32_t>(i18n::current()->deviceEpoch));
    }
};
struct TeamMenuRefs {
    BYTE* ptr{};
    BYTE* rows[8]{};
    void operator=(std::nullptr_t) noexcept { ptr = nullptr; std::fill_n(rows, 8, nullptr); }
};
struct TeamRuntime {
    team::TeamSession session;
    TeamHostBackup host;
    TeamRound round;
    TeamHudState hud{};
    TeamRenderDevice device;
    uint32_t matchId{}, menuPort{}, hpMax = team::kTeamMaxHp;
    TeamMenuRefs page;
    bool configLoaded{}, returnToMenu{}, result{}, winnerCpu{}, committed{};
    bool waitRelease[2]{};
    int assigned[4]{}, xUsers[16]{};
    DWORD xUsed{}, xReserved{};
    team::TeamReplayFooter loaded{};
    bool loadedValid{}, ownsRounds{};
    std::atomic<uint32_t> cacheGeneration{0};
    std::atomic<bool> replayOwned{false}, vsRoute{false};
    std::mutex cacheMutex;
    std::unordered_map<std::string, team::TeamReplayFooter> cache;
} g_team;

TeamHudState g_tagNameHud;
void tagNameHudReleaseAll() noexcept { teamHudReleaseAll(g_tagNameHud); }

bool isTeamActive() noexcept { return g_team.session.isActive(); }
bool isTeamCssActive() noexcept { return g_team.session.isCssActive(); }
bool isTeamBattleActive() noexcept {
    return g_team.session.isBattleActive() && gameImage && teamMem(0x1CA794) == team::kTeamBattleMode;
}
bool isTeamReplayOwned() noexcept { return g_team.replayOwned.load(std::memory_order_acquire); }
bool isTeamReplayPlayback() noexcept { return g_team.session.phase == team::TeamPhase::ReplayPlayback; }
inline const team::TeamPick& teamPick(unsigned slot) noexcept {
    return g_team.session.picks[slot & 1][slot >> 1];
}
inline unsigned teamSlotOf(const BYTE* f) noexcept {
    const auto base = reinterpret_cast<uintptr_t>(tagFighterBody(0));
    const auto addr = reinterpret_cast<uintptr_t>(f);
    if (addr < base) return 4;
    const uintptr_t diff = addr - base;
    return diff <= 3u * 0xAFCu && diff % 0xAFCu == 0 ? static_cast<unsigned>(diff / 0xAFCu) : 4u;
}
inline bool teamLiving(unsigned i) noexcept {
    return i < 4 && *tagFighterSlot(i) && !tagFighterBody(i)[0x1B2];
}
void publishTeamControls() noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        const auto& c = g_team.session.roundControls[i];
        g_teamSlotPort[i] = c.cpu ? int8_t(-1) : c.humanPort;
    }
}
void publishTeamFlags() noexcept {
    publishTeamControls();
    g_team.vsRoute.store(g_team.session.isBattleActive(), std::memory_order_release);
    InterlockedExchange(&g_teamPlayback, isTeamReplayPlayback());
    InterlockedExchange(&g_teamCss, isTeamCssActive());
    InterlockedExchange(&g_teamCircuit, isTeamBattleActive() && !g_team.result);
}
void applyTeamBattleRules() noexcept {
    if (!isTeamBattleActive() || g_team.result) return;
    const auto& c = g_team.session.activeBattleConfig;
    teamMem(0x1C9C64) = c.timerSpeed;
    teamMem(0x1BEF6C) = c.winCount;
    teamMem(0x1CA980) = c.difficulty;
    teamMem(0x1C5148) = c.damageLevel;
    teamMem(0x1C9C78) = c.suddenDeath;
    teamMem(0x1C5108) = g_team.hpMax;
}
void teamDeviceLost() noexcept {
    team_outline::onDeviceLost();
    g_team.device = nullptr;
    teamHudOnDeviceLost(g_team.hud);
    teamHudOnDeviceLost(g_tagNameHud);
}
void teamDeviceReset() noexcept {
    if (isTeamCssActive() || isTeamBattleActive()) teamHudEnsureIcons(g_team.hud);
    else if (g_tagBattleFlag) teamHudEnsureIcons(g_tagNameHud);
}
TeamHudRenderContext teamHudContext() noexcept {
    const auto s = i18n::current();
    return {g_team.device.ptr, static_cast<int>(s->lang), static_cast<uint32_t>(s->deviceEpoch)};
}

// TAG clears the entire cache on session exit. It has no TEAM takeover clock.
void drawTagCssTeamNameOverlay(const BYTE* css) noexcept {
    using namespace team_hud_detail;
    if (!gameImage || !css || !isTagCssActive() || deviceLost || !g_team.device.ptr ||
        !atlas(0x3D8CB0) || !(read<float>(gameImage, 0x41E954) >= 1.f)) return;
    const auto ctx = teamHudContext();
    if (!beginNameDraw(g_tagNameHud, ctx)) return;
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (unsigned side = 0; side < 2; ++side) {
        const auto step = g_tag.session.cssStep[side];
        const auto& pair = g_tag.session.picks[side];
        if (!step || !pair[0].isReady()) continue;
        uint32_t second;
        if (step == 1) {
            const auto live = hover(side);
            if (!live.valid || !tag::isTagPlayableChar(live.charId)) continue;
            second = live.charId;
        } else {
            if (!pair[1].isReady()) continue;
            second = pair[1].charId;
        }
        team_hud::drawTeamNameCssBanner(g_tagNameHud, ctx, side, pair[0].charId, second,
                                         step == 1 ? 224 : 255);
    }
}

void drawTagVsTeamNameOverlay() noexcept {
    using namespace team_hud_detail;
    int slide = 0;
    const auto alpha = vsAlpha(read<float>(gameImage, 0x3B60D4), read<float>(gameImage, 0x3B60E0),
                               read<float>(gameImage, 0x3B61E8), &slide);
    const auto ctx = teamHudContext();
    if (!alpha || !beginDraw(g_tagNameHud, ctx)) return;
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (unsigned side = 0; side < 2; ++side) {
        const auto& pair = g_tag.session.picks[side];
        const auto& partner = pair[1];
        if (!pair[0].isReady() || !partner.isReady()) continue;
        const team::SlotControl control{activeTagSideIsCpu(side), static_cast<int8_t>(side)};
        const int dx = side ? slide : -slide;
        drawVsPartner(g_tagNameHud, side != 0, partner.charId, partner.moon, alpha, control, dx);
        team_hud::drawTeamNameVsBanner(g_tagNameHud, ctx, side, pair[0].charId, partner.charId,
                                        static_cast<uint8_t>(alpha), dx);
    }
}

bool beginTagBattleHud() noexcept {
    return !deviceLost && !g_teamCircuit && team_hud_detail::beginDraw(g_tagNameHud, teamHudContext());
}
void drawTagBattleTeamName(uint32_t side, uint32_t first, uint32_t second, int dx) noexcept {
    team_hud::drawTeamNameBattleTop(g_tagNameHud, teamHudContext(), side, first, second, dx);
}

void drawTagPartnerVitals(const BYTE* body, unsigned side, int dx, int cap, bool ready) noexcept {
    team_hud_detail::drawPartnerVitals(g_tagNameHud, body, side, dx, cap, ready, 0);
}

void teamCssDraw(const BYTE* css) noexcept {
    if (deviceLost || !g_team.device.ptr) return;
    teamHudEnsureIcons(g_team.hud);
    drawTeamCssOrderOverlay(g_team.hud, g_team.session, teamHudContext(), css);
}
void teamBattleDraw() noexcept {
    if (deviceLost || !g_team.device.ptr || !g_teamCircuit) return;
    drawTeamBattleHud(g_team.hud, g_team.session, teamHudContext());
}
void __cdecl teamVsDrawHook() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamVsDrawTarget)();
    if (teamMem(kVnCurrentScreen) != 8 || deviceLost || !g_team.device.ptr) return;
    if (g_teamCircuit) drawTeamVsScreenOverlay(g_team.hud, g_team.session, teamHudContext());
    else if (g_tagBattleFlag) drawTagVsTeamNameOverlay();
}

void clearTeamReplayCache() noexcept {
    std::lock_guard<std::mutex> lock(g_team.cacheMutex);
    ++g_team.cacheGeneration;
    // MSVC unordered_map::clear keeps the high-water bucket array.
    try { decltype(g_team.cache){}.swap(g_team.cache); }
    catch (...) { g_team.cache.clear(); }
}
void resetTeamRound() noexcept {
    // Also reached by CSS entry, rematch, replay start/restart and browser return.
    team_outline::invalidateGeneration();
    std::fill_n(g_team.hud.takeoverStart, 2, 0u);
    g_team.round = {};
    g_team.session.beginRound();
    g_team.winnerCpu = false;
    g_teamFrozenMask = 0;
    publishTeamControls();
}
constexpr DWORD kTeamRoundVector = 0x3E9BFC;
constexpr DWORD kTeamResetRecorder = 0x0993A0;
constexpr DWORD kTeamResizeRounds = 0x09E360;
constexpr DWORD kTeamCloseReader = 0x06B5A0;
constexpr DWORD kTeamRngAppend = 0x09E2A0;
constexpr DWORD kTeamClearFiler = 0x096200;

void __fastcall teamRecorderResetHook(void* ctrl) {
    i18n::host<void(__thiscall*)(void*)>(kTeamResetRecorder)(ctrl);
    // 09185B has just destroyed all previous tracks. Opening a menu or
    // browsing someone else's file never transfers ownership.
    g_team.ownsRounds = ctrl == gameImage + 0x3E9B90 && isTeamBattleActive() && !isTeamReplayPlayback();
}
void releaseTeamRounds() noexcept {
    if (!g_team.ownsRounds) return;
    g_team.ownsRounds = false;
    // Only after leaving playback / the save UI or discarding a failed load.
    // 09E310 takes the vector, destroys live 138h records, frees the backing
    // store and zeroes all three pointers. Do not reset the shared controller.
    i18n::host<void(__thiscall*)(void*)>(kTeamRoundDestroySite)(gameImage + kTeamRoundVector);
    teamMem(0x3E9C08) = teamMem(0x3E9B98) = 0;
}
void __fastcall teamRngAppendHook(void* vec, void*, const DWORD* sample) {
    // 099D02 already advanced RNG. The original and this shim both pop 4.
    // Stock 099D07..099D24 indexes [3E9BFC] + [3E9C08]*138h + 12Ch without checking
    // whether the round vector is allocated or in bounds (unlike 099D36 and 099D93).
    // Guard against an empty/released vector during Pause -> Menu/CSS teardown ticks.
    const DWORD begin = teamMem(kTeamRoundVector), end = teamMem(kTeamRoundVector + 4);
    const DWORD roundIdx = teamMem(0x3E9C08);
    if (!begin || end <= begin || roundIdx >= (end - begin) / 0x138u ||
        reinterpret_cast<uintptr_t>(vec) != uintptr_t(begin) + uintptr_t(roundIdx) * 0x138u + 0x12Cu) return;
    if (g_teamCircuit && g_team.ownsRounds && isTeamBattleActive() && !isTeamReplayPlayback() &&
        teamMem(0x3E9B94) == 1 && !teamMem(0x3E9B90) && !teamMem(0x3E9C40)) return;
    i18n::host<void(__thiscall*)(void*, const DWORD*)>(kTeamRngAppend)(vec, sample);
}
void __fastcall teamFilerRescanHook(void* filer) {
    if (isTeamReplayOwned()) clearTeamReplayCache();
    i18n::host<void(__thiscall*)(void*)>(kTeamClearFiler)(filer);
}
void abortTeamSession(bool returnToMenu) noexcept {
    if (!isTeamActive() && !g_team.host.valid && !isTeamReplayOwned()) return;
    const bool owned = g_team.host.valid;
    g_team.replayOwned = false;
    g_team.session.resetSession();
    g_team.result = g_team.committed = g_team.loadedValid = false;
    resetTeamRound();
    publishTeamFlags();
    clearTeamReplayCache();
    if (!owned) return;
    const bool hadOwnedRounds = g_team.ownsRounds;
    releaseTeamRounds();
    teamHudReleaseAll(g_team.hud);
    g_team.host.restore();
    // Never restore a stale recording/playback flag (e.g. host.replay == 1 from an earlier
    // TAG/VS match) onto a released/empty round vector while the exiting battle finishes teardown.
    if (hadOwnedRounds || !teamMem(kTeamRoundVector)) {
        teamMem(0x3E9B94) = 0;
        teamMem(0x3E9C40) = 0;
    }
    g_team.returnToMenu = returnToMenu;
}
void shutdownTeamRuntime() noexcept {
    tagNameHudReleaseAll();
    if (g_team.host.valid) abortTeamSession(false);
    else teamHudReleaseAll(g_team.hud);
    team_outline::releaseAll();
    g_team.page = nullptr;
    g_team.device = nullptr;
    shutdownBanks();
}

// Native menu rows keep their action string at +38. The replay hint is remapped
// only when 084DD4 copies the primary key into the main menu's info object.
bool isTeamMenuPageActive() noexcept {
    if (!g_team.page.ptr || !storyCtxGlobalAddr || teamMem(kVnCurrentScreen) != 25) return false;
    auto* mgr = *reinterpret_cast<BYTE**>(storyCtxGlobalAddr);
    if (!mgr) return false;
    auto** pages = teamAt<BYTE**>(mgr, 0x0C);
    auto** last = teamAt<BYTE**>(mgr, 0x10);
    const DWORD idx = teamAt(mgr, 4);
    return pages && last > pages && idx < static_cast<DWORD>(last - pages) && pages[idx] == g_team.page.ptr;
}
void* __fastcall teamMenuHintHook(void* self, void*, const char* key, DWORD len) {
    if (len == 9 && key && !memcmp(key, "VS_REPLAY", 9) && isTeamMenuPageActive()) {
        key = "TEAM_REPLAY";
        len = sizeof("TEAM_REPLAY") - 1;
    }
    return reinterpret_cast<void*(__thiscall*)(void*, const char*, DWORD)>(
        gameImage + kTeamMenuHintTarget)(self, key, len);
}
void appendTeamSubmenuPage(void* pagesVec, void* menuRoot) {
    const auto s = i18n::current();
    auto** pages = *reinterpret_cast<BYTE***>(pagesVec);
    if (!pages || !s->catalog) return;
    if (!g_team.configLoaded) {
        g_team.session.config = team::loadConfig(modDirectory);
        g_team.configLoaded = true;
    }
    const auto label = [&](unsigned id) { return ui::display(s->lang, id); };
    auto* page = createSubmenu(menuRoot, pages[0], kTeamMenuPage);
    if (!page) return;
    auto* root = pages[0] + 0x40;
    auto* link = createMenuPageLink(label(ui::MENU_TEAMId), kTeamMenuPage);
    pushMenuItem(root, link);
    auto** first = teamAt<void**>(root, 0);
    auto** last = teamAt<void**>(root, 4);
    if (link && last - first > 5) std::rotate(first + 4, last - 1, last);
    TeamMenuRefs refs{page};
    addMenuAllowed(page, "TEAM_START");
    addMenuAllowed(page, "VS_REPLAY");
    auto* items = page + 0x40;
    const auto& cfg = g_team.session.config;
    const auto row = [&](unsigned idx, unsigned id, const char* hint, uint32_t current,
                         std::initializer_list<unsigned> tokens) {
        auto* r = static_cast<BYTE*>(createTagOptionRow(label(id), hint, current));
        refs.rows[idx] = r;
        int n = 0;
        for (unsigned token : tokens) {
            // Only the primary info key carries the hint. A matching secondary
            // key adds a second line and pushes the bottom of the panel down.
            const char key[] = {"MTWDLSPG"[idx], static_cast<char>('0' + n), 0};
            const char wins[] = {static_cast<char>('1' + n), 0};
            appendTagOptionChoice(r, idx == 2 ? wins : label(token), key, idx == 2 ? n + 1 : n);
            ++n;
        }
        pushMenuItem(items, r);
    };
    row(0, ui::TEAM_MATCHUPId, kTeamMatchHints[cfg.matchup], cfg.matchup, {340,341,342,343,344,345});
    row(1, 51, "TEAM_TIMER_SPEED", cfg.timerSpeed, {52,207,179,170,171});
    row(2, 50, "TEAM_WIN_COUNT", cfg.winCount - 1, {0,0,0});
    row(3, 38, "TEAM_DIFFICULTY", cfg.difficulty, {39,40,41,42,43});
    row(4, 44, "TEAM_DAMAGE_LEVEL", cfg.damageLevel, {45,46,179,47,48});
    row(5, ui::TEAM_SUDDEN_DEATHId, "TEAM_SUDDEN_DEATH", cfg.suddenDeath, {196,197});
    row(6, ui::TEAM_TAKEOVERId, "TEAM_TAKEOVER", !cfg.takeoverOnKo, {197,196});
    const uint32_t outlineUi = team::teamOutlineModeToUiIndex(cfg.playerMarkers);
    row(7, ui::TEAM_MARKERSId, "TEAM_MARKERS", outlineUi > 2u ? 2u : outlineUi, {196, 349, 197});
    auto* sep = static_cast<BYTE*>(mbaaNew(0x50));
    if (sep) {
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(sep, "", "", 0);
        teamAt(sep, 0) = reinterpret_cast<DWORD>(gameImage + 0x184820);
        teamAt(sep, 4) = 2;
        teamAt(sep, 0x0C) = 0;
        pushMenuItem(items, sep);
    }
    addStorySubmenuItem(items, label(ui::TEAM_STARTId), "TEAM_START");
    addStorySubmenuItem(items, label(35), "VS_REPLAY");
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
    g_team.page = refs;
}
void tickTeamMenu() noexcept {
    if (!isTeamMenuPageActive()) {
        if (g_team.session.phase == team::TeamPhase::Menu) g_team.session.resetSession();
        return;
    }
    auto& s = g_team.session;
    if (!g_team.host.valid) s.phase = team::TeamPhase::Menu;
    const auto idx = [](unsigned i) { return static_cast<uint32_t>(teamAt(g_team.page.rows[i], 0x50)); };
    team::TeamConfig next{idx(0), idx(1), idx(2) + 1, idx(3), idx(4), idx(5) != 0, idx(6) == 0,
                          team::teamOutlineUiIndexToMode((std::min)(idx(7), 2u))};
    team::normalizeTeamConfig(next);
    const auto& c = s.config;
    if (next.matchup == c.matchup && next.timerSpeed == c.timerSpeed && next.winCount == c.winCount &&
        next.difficulty == c.difficulty && next.damageLevel == c.damageLevel && next.suddenDeath == c.suddenDeath &&
        next.takeoverOnKo == c.takeoverOnKo && next.playerMarkers == c.playerMarkers) return;
    if (next.matchup != c.matchup) mbaaStringAssign(g_team.page.rows[0] + 0x38, kTeamMatchHints[next.matchup]);
    s.config = next;
    gameImage[0x3D4848] = 1;
    if (!team::saveConfig(modDirectory, s.config)) logLine("TEAM settings write failed\r\n");
}

// One cache per side for simultaneous choices. When the other team is CPU-only,
// the native 081FD0 handoff reuses cache zero, with its own physical owner.
bool teamSerialCss() noexcept { return g_team.session.baseControls[1].cpu; }
void teamBeginCssPhase() noexcept {
    releaseTeamRounds();
    teamMem(0x3E9C40) = 0;
    g_team.host.restoreRules();
    g_team.result = g_team.committed = false;
    g_team.session.beginCss(g_team.menuPort);
    g_team.session.activeBattleConfig = g_team.session.config;
    resetTeamRound();
    teamMem(0x1CA794) = team::kTeamBattleMode;
    teamMem(0x3E9B94) = 1;
    teamMem(0x3E9B90) = 0;
    g_team.waitRelease[0] = g_team.waitRelease[1] = true;
    publishTeamFlags();
}
void beginTeamFromMenu(unsigned port, bool replay) noexcept {
    if (g_vn.menuPaused || g_vn.battle.active() || g_vn.battleQueued || isHeroine12Active() ||
        g_drama.requested >= 0 || g_drama.playing >= 0 || teamMem(0x3E9C50) == 1) return;
    tickTeamMenu();
    abortSurvivalSession();
    abortTagReplayAll(false);
    abortTeamSession(false);
    setStoryEdition(0);
    vsSelected = false;
    g_team.returnToMenu = false;
    g_team.menuPort = port & 1;
    g_team.host.save();
    std::fill_n(g_team.assigned, 4, 0);
    std::fill_n(g_team.xUsers, 16, -1);
    if (replay) {
        g_team.session.phase = team::TeamPhase::ReplayBrowser;
        g_team.session.replayOwned = true;
        g_team.replayOwned = true;
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x0840E0)(g_team.menuPort);
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        return;
    }
    const auto matchup = static_cast<team::TeamMatchup>(g_team.session.config.matchup);
    if (matchup == team::TeamMatchup::CpuVsCpu)
        reinterpret_cast<void(__stdcall*)(DWORD,DWORD)>(gameImage + 0x084020)(g_team.menuPort, 0);
    else if (matchup == team::TeamMatchup::OnePvsCpu || matchup == team::TeamMatchup::CoopVsCpu)
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083FC0)(g_team.menuPort);
    else
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083F60)(g_team.menuPort);
    teamBeginCssPhase();
    teamMem(kVnCurrentScreen) = 20;
    gameImage[kVnMenuInitFlag] = 1;
}
void configureTeamCss(bool stageCancel) noexcept {
    auto& s = g_team.session;
    if (!stageCancel) teamBeginCssPhase();
    else team_outline::invalidateGeneration();
    g_team.committed = false;
    const bool serial = teamSerialCss();
    for (unsigned t = 0; t != 2; ++t) {
        DWORD* cur = tagCssCursor(t);
        DWORD* cfg = tagSlotCfg(t);
        const bool keep = stageCancel && serial && !t && s.cssStep[0] == 2;
        cfg[0] = s.baseControls[t].cpu;
        cfg[4] = t;
        cfg[6] = keep;
        cfg[7] = 100;
        cur[1] = keep ? 5 : 0;
        cur[2] = !serial ? t : (!t || stageCancel ? 0 : MAXDWORD);
        cur[3] = serial && stageCancel && t ? 0 : MAXDWORD;
        teamMem(0x3B44B0 + 4*t) = !serial || !t;
        if (stageCancel && !keep && s.cssStep[t] == 2) s.cancelCssPick(t);
        resetTagMoonWheel(t, !stageCancel);
        repairTagCssCursor(t);
        g_team.waitRelease[t] = true;
    }
}
const BYTE* __fastcall teamCssRepeat(unsigned cache) noexcept {
    static constexpr BYTE neutral[0x2C]{};
    const auto* input = teamMem<BYTE*>(0x1CA9B8);
    if (!input || cache > 1) return neutral + 0x22;
    const auto& s = g_team.session;
    const unsigned side = teamSerialCss() && s.cssStep[0] == 2 ? 1 : cache;
    if ((teamSerialCss() && cache) || s.cssOwnerPort[side] > 3) return neutral + 0x22;
    const BYTE* rec = input + 0x518 + s.cssOwnerPort[side] * 0x2C;
    if (g_team.waitRelease[side]) {
        if ((rec[1] | rec[2]) & 3) return neutral + 0x22;
        g_team.waitRelease[side] = false;
    }
    return rec + 0x22;
}
int teamGridUpdate(void* css, DWORD side, DWORD pad, DWORD a3, DWORD a4, DWORD a5, DWORD a6) noexcept {
    const auto orig = reinterpret_cast<int(__thiscall*)(void*,DWORD,DWORD,DWORD,DWORD,DWORD,DWORD)>(
        gameImage + kTagCssGridUpdateTarget);
    if (side > 1 || pad > 1 || !prepareSoloGridInput(side, a3)) return 1;
    auto& s = g_team.session;
    auto* cur = tagCssCursor(side);
    const auto prev = cur[3];
    const bool partner = s.cssStep[side] == 1;
    if (partner) cur[3] = MAXDWORD;
    const int ret = orig(css, side, pad, a3, a4, a5, a6);
    if (ret) checkSoloGridRoll(side, a3, a5, a6);
    if (partner) {
        cur[3] = prev;
        if (!ret) {
            const auto main = s.picks[side][0];
            s.cancelCssPick(side);
            restoreSoloMainCursor(side, main.charId, main.moon, main.color, a3, a5, a6);
            g_team.waitRelease[side] = true;
            return 1;
        }
    } else if (prev < 2 && cur[2] == MAXDWORD) {
        if (s.cssStep[prev] == 2) s.cancelCssPick(prev);
        resetTagMoonWheel(prev, false);
        repairTagCssCursor(prev);
        memset(static_cast<BYTE*>(css) + 0x18 + pad * 16, 0, 12);
        g_team.waitRelease[prev] = true;
    }
    return ret;
}
void teamCssLock(DWORD side, DWORD pad) noexcept {
    auto& s = g_team.session;
    if (side > 1 || s.cssStep[side] >= 2) return;
    auto* cur = tagCssCursor(side);
    const auto pick = soloCssLockPick(side);
    if (!pick.isReady() || !s.lockCssPick(side, pick.charId, pick.moon, pick.color)) {
        tagSlotCfg(side)[6] = cur[1] = cur[6] = cur[7] = 0;
        resetTagMoonWheel(side, true);
        repairTagCssCursor(side);
        return;
    }
    if (s.cssStep[side] == 1) {
        tagSlotCfg(side)[6] = cur[1] = cur[7] = 0;
        cur[6] = team::defaultMoonForChar(pick.charId);
        resetTagMoonWheel(side, true);
        reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
        g_team.waitRelease[side] = true;
        return;
    }
    reinterpret_cast<void(__stdcall*)(DWORD,DWORD)>(gameImage + kTagCssState4LockTarget)(side, pad);
    if (teamSerialCss() && !side) {
        g_team.waitRelease[1] = true;
        // Do not deliver the last confirm twice when both cursors share one cache.
        if (pad < 2) memset(gameImage + 0x3DAA20 + 0x18 + pad * 16, 0, 12);
    }
}
void teamCssUnlock(DWORD side) noexcept {
    auto& s = g_team.session;
    if (side < 2 && s.cssStep[side] == 2 && !tagCssCursor(side)[1]) {
        s.cancelCssPick(side);
        resetTagMoonWheel(side, false);
        repairTagCssCursor(side);
        g_team.waitRelease[side] = true;
    }
}
void teamDescriptor(unsigned i, DWORD* out) noexcept {
    const auto& p = teamPick(i);
    out[0] = g_team.session.baseControls[i].cpu;
    out[1] = p.color;
    out[2] = p.charId;
    out[3] = 0;
    out[4] = i & 1;
    out[5] = p.moon;
    out[7] = 100;
}
void writeTeamSlots() noexcept {
    const DWORD option = reinterpret_cast<DWORD(__cdecl*)()>(gameImage + kFighterOption)();
    for (unsigned i = 0; i < 4; ++i) {
        DWORD* cfg = tagSlotCfg(i);
        teamDescriptor(i, cfg);
        cfg[6] = 1;
        cfg[8] = option;
        cfg[9] = cfg[10] = 0;
    }
    for (unsigned t = 0; t != 2; ++t) {
        auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + t * 0x12A0);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnArcadeRouteReset)(route);
        resetNativeRunStats(t);
        route[1] = 1;
        route[0x1230 / 4] = teamPick(t).charId;
        route[0x1234 / 4] = teamPick(t).color;
        route[0x1238 / 4] = teamPick(t).moon;
    }
    gameImage[0x1C444E] = gameImage[0x1BB6A3] = 0;
    gameImage[0x1C9C97] = static_cast<BYTE>(g_team.menuPort);
    teamMem(0x1CA794) = team::kTeamBattleMode;
    teamMem(0x3E9B94) = isTeamReplayPlayback() ? 2 : 1;
    teamMem(0x3E9B90) = 0;
}
void startTeamMatch() noexcept {
    g_team.result = false;
    ++g_team.matchId;
    auto& s = g_team.session;
    s.beginBattle();
    g_team.hpMax = team::kTeamMaxHp;
    if (isTeamReplayPlayback()) {
        g_team.hpMax = g_team.loaded.hpMax;
        for (unsigned i = 0; i < 4; ++i) {
            const auto& p = g_team.loaded.slots[i];
            s.baseControls[i] = {p.cpu != 0, p.humanPort};
        }
    }
    resetTeamRound();
    writeTeamSlots();
    applyTeamBattleRules();
    publishTeamFlags();
}
void teamCommitCss() noexcept {
    // commitPicksToSlots resolves all four palettes via team::resolveFourWayTeamColors.
    team::TeamPick slots[4]{};
    g_team.committed = g_team.session.commitPicksToSlots(slots) && tag::validCommittedSoloSlots(slots);
    if (g_team.committed) writeTeamSlots();
}
void teamExitCss() noexcept {
    if (!g_team.committed) teamCommitCss();
    if (!g_team.committed || !g_team.session.isReadyToCommit()) {
        configureTeamCss(false);
        return;
    }
    startTeamMatch();
    teamMem(kVnCurrentScreen) = 8;
    gameImage[kVnMenuInitFlag] = 1;
}
void teamLoadCpf(DWORD slot) noexcept {
    const auto orig = reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + kTagLoadCpfTarget);
    if (slot >= 4) return orig(slot);
    auto* f = tagFighterBody(slot);
    const auto& p = teamPick(slot);
    teamAt<WORD>(f, 8) = static_cast<WORD>(p.moon);
    struct CharaTable { DWORD indirect; BYTE* records; DWORD stride, count; };
    auto* table = teamMem<CharaTable*>(0x1C5144);
    BYTE* second = nullptr;
    if (p.charId == 51 && table && table->records && p.charId < table->count) {
        auto* rec = table->indirect ? reinterpret_cast<BYTE**>(table->records)[p.charId]
                                    : table->records + p.charId * table->stride;
        if (rec) second = rec + 0x54;
    }
    const BYTE saved = second ? *second : 0;
    if (second) *second = '0'; // prevent File2 from replacing a partner's independent CPF
    orig(slot);
    if (second) *second = saved;
}
void teamClearLinks() noexcept {
    for (unsigned i = 0; i != 4; ++i)
        if (*tagFighterSlot(i)) teamAt<BYTE*>(tagFighterBody(i), 0x328) = nullptr;
}
void teamPrepareBodies(bool initialized) noexcept {
    bool complete = true;
    for (unsigned i = 0; i != 4; ++i) {
        auto* f = tagFighterBody(i);
        if (!*tagFighterSlot(i)) { complete = false; continue; }
        const auto& p = teamPick(i);
        if (f[0] != i || f[1] != p.charId || f[0x2F0] != (i & 1)) complete = false;
        f[3] = g_team.session.baseControls[i].cpu;
        teamAt<WORD>(f, 8) = static_cast<WORD>(p.moon);
        teamAt<BYTE*>(f, 0x328) = nullptr;
        if (!initialized) continue;
        teamAt(f, 0xB8) = teamAt(f, 0xBC) = g_team.hpMax;
        teamAt<float>(f, 0xC0) = tagMoonGuardMax(p.moon);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080)(f);
        if (p.charId == 51 && f[3]) {
            auto& guard = teamMem(0x1CBA50 + i * 0x2E3CC);
            if (guard == 100) guard = 40;
        }
    }
    if (!complete && initialized) {
        logLine("TEAM invalid physical slot layout, leaving battle\r\n");
        reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
    }
}
void teamInitMatch() noexcept {
    applyTeamBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagInitMatchTarget)();
    teamPrepareBodies(false);
}
void teamRoundInit() noexcept {
    resetTeamRound();
    applyTeamBattleRules();
    teamPrepareBodies(false);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRoundInitTarget)();
    applyTeamBattleRules();
    teamPrepareBodies(true);
}
void __fastcall teamInitMoon(BYTE* f) noexcept {
    const unsigned i = teamSlotOf(f); // 073522 restores the physical ID later
    if (i >= 4) return;
    const auto moon = g_teamCircuit ? teamPick(i).moon : tagSlotMoon(i);
    teamAt<WORD>(f, 8) = static_cast<WORD>(moon);
}
int __fastcall teamHeatTimerHook(int arg) {
    if (!g_teamCircuit) return reinterpret_cast<int(__fastcall*)(int)>(gameImage + kTeamHeatTimerTarget)(arg);
    if (gameImage[0x1C513F]) return 0;
    for (unsigned i = 0; i < 4; ++i) {
        auto* f = tagFighterBody(i);
        if (teamLiving(i) && teamAt<int>(f, 0xB8) > 0 && (f[0xE4] == 1 || f[0xE4] == 3)) return 1;
    }
    return 0;
}

struct TeamRotationArgs {
    int x, y, z, w, h;
    float pivotX, pivotY;
    int u, v, uw, vh;
    float rx, ry, rz;
    DWORD diffuse, specular, bucket;
};
static_assert(sizeof(TeamRotationArgs) == 0x44);
void __fastcall teamClampRing(TeamRotationArgs* a) noexcept {
    if (!g_tagBattleFlag && (!g_teamCircuit || !isTeamBattleActive())) return;
    // Both sources are square. The unscaled UV span is the resting diameter.
    a->w = a->h = a->uw;
    a->pivotX = a->pivotY = static_cast<float>(a->uw) * .5f;
}
DWORD g_tmRotate{}, g_tmSubmit{};
__declspec(naked) void teamRingHook() {
    MBAACC_SAVE_STATE
    __asm {
        lea ecx, [ebp + 40]
        call teamClampRing
    }
    MBAACC_RESTORE_STATE
    __asm { jmp dword ptr [g_tmRotate] }
}

// 102BC4 uses x=160 instead of 256 in English. The bottom of the 2P
// name then crosses the 1P ribbon. Keep the native right-hand anchor
// for the VS header only, leaving command text and the locale untouched.
using TeamCssNode = team_outline::detail::Node;
void __fastcall teamFitOverlayGeometry(TeamCssNode* node, DWORD /*bucket*/) noexcept {
    if ((!g_teamCircuit && !g_tagBattleFlag) || deviceLost || !g_team.device.ptr ||
        teamMem(kVnCurrentScreen) != 8 || node->v[0].y >= 84.f) return;
    const auto* settings = teamMem<const BYTE*>(0x1BB170);
    if (settings && i18n::readUnaligned<DWORD>(settings + 0x17C) == 1)
        for (auto& p : node->v) p.x += 96.f;
}
__declspec(naked) void teamCssSubmitHook() {
    // Only installed on 06D4DD (flat path through frameless 06D420).
    // Fast-exit unless TAG/TEAM is active and bucket is 0x32 or 0x33.
    __asm {
        pushfd
        push eax
        mov eax, [g_teamCircuit]
        or eax, [g_tagBattleFlag]
        jz pass
        lea eax, [edx - 32h]
        cmp eax, 1
        ja pass
        mov eax, [esp + 30h]
        sub eax, gameImage
        cmp eax, 06C24Fh
        jne pass
        mov eax, [ebp + 4]
        sub eax, gameImage
        // 102B60's name, color and Moon quads, excluding the command list.
        cmp eax, 102C47h
        jb pass
        cmp eax, 102E94h
        ja pass
        pop eax
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, [ebp + 40]
        call teamFitOverlayGeometry
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [g_tmSubmit]
    pass:
        pop eax
        popfd
        jmp dword ptr [g_tmSubmit]
    }
}

// The stock keyboard mapper has exactly two layouts. Only the four native
// DirectInput records are overlaid, and only for the duration of 0EFFE0.
DWORD g_teamValidPads{};
DWORD g_teamXConnected{};
alignas(16) BYTE g_teamXStates[4][16]{};
inline bool teamUsesPads() noexcept {
    return (g_teamCss || g_teamCircuit) && !g_teamPlayback;
}
// Both 0EFF93 and 12815F enter the joystick loop. Budget failed Poll
// recovery by device and host frame; even successful reacquisition does
// not provide a fresh sample until the next Poll.
struct TeamAcquireBudget {
    uintptr_t device{};
    DWORD frame{};
    unsigned attempts{};
};
TeamAcquireBudget g_teamAcquire[18]{}; // sixteen mapped pads, keyboard, mouse
void teamRetryAcquire(void* device) noexcept {
    using Acquire = HRESULT(WINAPI*)(void*);
    const auto id = reinterpret_cast<uintptr_t>(device);
    const DWORD frame = teamMem(0x3DC208); // incremented at 08B26D
    // A re-enumeration can move a device to a different slot within the
    // same frame. Never grant it a second budget or evict a current one.
    TeamAcquireBudget* budget = nullptr;
    for (auto& entry : g_teamAcquire) {
        if (!entry.device || entry.frame != frame) budget = &entry;
        else if (entry.device == id) { budget = &entry; break; }
    }
    if (!budget) return;
    if (budget->device != id || budget->frame != frame) *budget = {id, frame, 0};
    auto* table = *static_cast<Acquire**>(device);
    while (budget->attempts < 2) {
        ++budget->attempts;
        if (table[7](device) != static_cast<HRESULT>(0x8007001Eu)) break;
    }
}
void __fastcall teamNeutralPad(BYTE* state, unsigned raw) noexcept {
    std::memset(state, 0, 0x110);
    std::fill_n(reinterpret_cast<DWORD*>(state + 0x20), 4, 0xFFFFu); // stock neutral POV
    if (raw >= 16) return;
    g_teamValidPads &= ~(1u << raw);
    auto* mapped = gameImage + 0x1BB800 + raw * 0x38;
    std::memset(mapped, 0, 0x20);
    teamAt(mapped, 0x18) = 0xFFFF;
    std::memset(mapped + 0x24, 0, 0x11); // buttons, edges, valid; keep +35 XInput flag
}
void __fastcall teamAcquirePad(void* device, BYTE* state, unsigned raw) noexcept {
    teamRetryAcquire(device);
    teamNeutralPad(state, raw);
}
void __fastcall teamAcquireKeyboard(void* device) noexcept {
    teamRetryAcquire(device);
    std::memset(gameImage + 0x1BB6F0, 0, 0x101); // keys and +100 valid
}
void __fastcall teamAcquireMouse(void* device) noexcept {
    teamRetryAcquire(device);
    std::memset(gameImage + 0x1BBB80, 0, 0x1D); // XYZ, buttons, edges and +1C valid
}
DWORD g_tmPadNext{}, g_tmKeysExit{}, g_tmMouseExit{};
__declspec(naked) void teamAcquirePadHook() {
    __asm {
        mov ecx, esi
        mov edx, [esp + 10h]
        lea edx, [edx + ebx + 38h]
        push edi
        call teamAcquirePad
        jmp dword ptr [g_tmPadNext]
    }
}
__declspec(naked) void teamAcquireKeyboardHook() {
    __asm {
        mov ecx, ebx
        call teamAcquireKeyboard
        jmp dword ptr [g_tmKeysExit]
    }
}
__declspec(naked) void teamAcquireMouseHook() {
    __asm {
        mov ecx, esi
        call teamAcquireMouse
        jmp dword ptr [g_tmMouseExit]
    }
}
void __cdecl teamPollHook() {
    g_teamValidPads = 0;
    if (teamUsesPads()) {
        g_team.xUsed = g_team.xReserved = g_teamXConnected = 0;
        const auto read = teamMem<DWORD(WINAPI*)(DWORD,void*)>(0x16B3A4);
        for (unsigned u = 0; u < 4; ++u)
            if (read && !read(u, g_teamXStates[u])) g_teamXConnected |= 1u << u;
        for (int& u : g_team.xUsers) {
            if (u < 0 || !(g_teamXConnected & (1u << u))) u = -1;
            else g_team.xReserved |= 1u << u;
        }
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamPollTarget)();
}
void __fastcall teamPollXInput(unsigned raw, BYTE* state) noexcept {
    memset(state, 0, 16);
    if (raw >= 16) return;
    int& user = g_team.xUsers[raw];
    if (user < 0) {
        for (int u = 0; u < 4; ++u) {
            if (g_teamXConnected & ~(g_team.xUsed | g_team.xReserved) & (1u << u)) {
                user = u;
                break;
            }
        }
    }
    if (user < 0 || (g_team.xUsed & (1u << user))) {
        g_teamValidPads &= ~(1u << raw);
        return;
    }
    g_team.xUsed |= 1u << user;
    g_teamValidPads |= 1u << raw;
    memcpy(state, g_teamXStates[user], 16);
}
void __fastcall teamMapPadsHook(void* self) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0EFFE0);
    if (!teamUsesPads()) return orig(self);
    constexpr int defaults[] = {24,23,22,21,10,0,2,3,1,4,0,6,0,0,2,3,17,18,19,20,0,0,0,0};
    auto* pads = teamPads();
    TeamPadMap saved[4];
    memcpy(saved, pads, sizeof(saved));
    DWORD freePads = g_teamValidPads;
    const auto claim = [&](unsigned port, int device) {
        if (device < 1 || device > 16 || !(freePads & (1u << (device - 1)))) return false;
        pads[port].device = device;
        freePads &= ~(1u << (device - 1));
        return true;
    };
    bool required[4]{};
    for (const auto& c : g_team.session.baseControls)
        if (!c.cpu && c.humanPort >= 0 && c.humanPort < 4) required[c.humanPort] = true;
    required[g_team.menuPort] = true;
    for (unsigned p = 0; p < 4; ++p) {
        pads[p].device = 0;
        claim(p, saved[p].device);
        if (p < 2 && !saved[p].device) required[p] = false; // intentional keyboard-only
    }
    for (unsigned p = 0; p < 4; ++p)
        if (required[p] && !pads[p].device) claim(p, g_team.assigned[p]);
    for (unsigned p = 0; p < 4; ++p) {
        if (required[p] && !pads[p].device)
            for (int d = 1; d <= 16; ++d) if (claim(p, d)) break;
        if (!pads[p].device) continue;
        g_team.assigned[p] = pads[p].device;
        if (saved[p].device < 1 || saved[p].device > 16 || (pads[p].val[8] <= 0 && pads[p].val[14] <= 0))
            memcpy(pads[p].val, defaults, sizeof(defaults));
    }
    orig(self);
    memcpy(pads, saved, sizeof(saved));
}

void clearTeamInput(unsigned i) noexcept {
    auto* slot = tagFighterSlot(i);
    auto* f = slot + 4;
    f[0x2E6] = f[0x2E7] = f[0x5C] = 0;
    teamAt(f, 0x2E8) = teamAt(f, 0x2EC) = teamAt(slot, 0xAF8) = 0;
    memset(slot + 0x348, 0, 12);
    memset(slot + 0x3E8, 0, 0x70E);
}
void processTeamTakeover() noexcept {
    auto& s = g_team.session;
    if (!s.activeBattleConfig.takeoverOnKo || s.activeBattleConfig.suddenDeath || g_team.round.ended ||
        gameImage[0x1CA79A] || gameImage[0x1C513F] || teamMem(0x1C9C60)) return;
    std::array<bool,4> alive{};
    for (unsigned i = 0; i != 4; ++i) {
        const auto* f = tagFighterBody(i);
        if (!*tagFighterSlot(i) || f[0x2F0] != (i & 1)) return;
        // Only a native KO can retire the human. A CPU must actually be
        // playable before the transfer, including the zero-HP boundary.
        alive[i] = !f[0x1B2];
        if (s.roundControls[i].cpu)
            alive[i] = alive[i] && f[3] == 1 && !f[0x173] && teamAt<int>(tagFighterBody(i), 0xB8) > 0;
        else if (f[3]) return;
    }
    for (;;) {
        const auto ev = team::evaluateTeamTakeover(alive, true, s.roundControls, s.roundTookOver);
        if (!ev.happened) break;
        clearTeamInput(ev.fromSlot);
        clearTeamInput(ev.toSlot);
        tagFighterBody(ev.toSlot)[3] = 0;
        // The defeated human remains on its original native human track, now neutral.
        s.takeoverBannerTicks[ev.toSlot & 1] = team::kTakeoverBannerTicks;
        publishTeamControls();
    }
}
void appendTeamNeutral(unsigned slot) noexcept {
    DWORD zero = 0;
    const auto recorder = gameImage + 0x099B90;
    __asm {
        lea edx, zero
        push edx
        push edx
        mov ecx, slot
        call recorder
        add esp, 8
    }
}
void __cdecl teamInputFrameHook() {
    const auto orig = i18n::host<void(__cdecl*)()>(kTeamInputFrameTarget);
    if (!g_teamCircuit || !teamMem(0x3B40A4) || gameImage[0x1C441F]) return orig();
    if (!gameImage[0x1CA79A] && !teamMem(0x1C9C60)) {
        ++g_team.round.tick;
        for (auto& n : g_team.session.takeoverBannerTicks) if (n) --n;
    }
    // Both recording and playback run the same KO test before AI consumes RNG.
    // MBTM v1 has no event extension. 0C5AEA remains the only playback clock.
    processTeamTakeover();
    const bool recording = !isTeamReplayPlayback() && teamMem(0x3E9B94) == 1 &&
        teamMem<int>(0x3E9C40) > 0 && gameImage[0x1CA79A] != 2;
    DWORD skipped = 0;
    if (recording) {
        for (unsigned i = 0; i < 4; ++i) {
            const auto* slot = teamMem<BYTE*>(0x3ACB50 + 4*i);
            if (slot && slot[0] && slot[7] && slot[4] < 4 && slot == tagFighterSlot(slot[4]))
                skipped |= 1u << slot[4];
        }
    }
    orig();
    for (unsigned i = 0; i < 4; ++i) if (skipped & (1u << i)) appendTeamNeutral(i);
}
void __fastcall teamPauseHook(DWORD* start, DWORD* activity) {
    const auto orig = reinterpret_cast<void(__fastcall*)(DWORD*,DWORD*)>(gameImage + kTeamPauseTarget);
    if (!g_teamCircuit || isTeamReplayPlayback()) return orig(start, activity);
    const DWORD owner = teamMem(0x1CB658);
    orig(start, activity);
    *start = 0; // native 0A2C52 assumes port == fighter, which fails after takeover
    teamMem(0x1CB658) = owner;
    if (gameImage[0x1C444E] == 1 || teamMem(0x1CA98C) || gameImage[0x1CA79A] == 2 ||
        gameImage[0x1C513F] || teamMem(0x3E9C50) == 1) return;
    DWORD ports = 0;
    for (int p : g_teamSlotPort) if (p >= 0 && p < 4) ports |= 1u << p;
    if (!ports) ports = 1u << g_team.menuPort; // CPU exhibition
    for (unsigned p = 0; p < 4; ++p) {
        if (!(ports & (1u << p))) continue;
        if (!reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + 0x0A2CA0)(p)) continue;
        teamMem(0x1CB658) = p;
        *start = 1;
        *activity |= 1;
        break;
    }
}
int teamCommandList(DWORD port) noexcept {
    unsigned rep[] = {0,1};
    for (unsigned side = 0; side < 2; ++side)
        if (!teamLiving(side) && teamLiving(side + 2)) rep[side] += 2;
    for (unsigned i = 0; i < 4; ++i) {
        if (g_teamSlotPort[i] < 0 || static_cast<DWORD>(g_teamSlotPort[i]) != port || !teamLiving(i)) continue;
        rep[i & 1] = i;
        if (teamMem(0x3B4100) == 1) {
            teamMem(0x3B40FC) = i & 1;
            teamMem(0x3B4100) = 2;
        }
    }
    DWORD cid[2], moon[2];
    for (unsigned t = 0; t != 2; ++t) {
        auto* cfg = tagSlotCfg(t);
        cid[t] = cfg[2]; moon[t] = cfg[5];
        cfg[2] = teamPick(rep[t]).charId;
        cfg[5] = teamPick(rep[t]).moon;
    }
    const int ret = reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + kTagCmdListOpenTarget)(port);
    for (unsigned t = 0; t != 2; ++t) {
        tagSlotCfg(t)[2] = cid[t];
        tagSlotCfg(t)[5] = moon[t];
    }
    return ret;
}

// KO events are physical indices, never pointers retained across destruction.
void __fastcall teamRememberKo(BYTE* victim, BYTE* source) noexcept {
    const unsigned i = teamSlotOf(victim);
    if (i == 4 || !victim[0x1B2]) return;
    auto& m = g_team.round.slot[i];
    if (m.koOrder) return;
    const auto start = reinterpret_cast<uintptr_t>(gameImage + 0x2E28F4);
    const auto ptr = reinterpret_cast<uintptr_t>(source);
    if (ptr >= start && ptr < start + 1000 * 0x33C && (ptr - start) % 0x33C == 0 &&
        source[-4] && source[5] >= 0xF0) source = teamAt<BYTE*>(source, 0x2C8);
    const unsigned a = teamSlotOf(source);
    m.attacker = a < 4 && ((a ^ i) & 1) ? a : 4;
    m.koOrder = ++g_team.round.koSerial;
}
void __fastcall teamRevive(BYTE* f) noexcept {
    const unsigned i = teamSlotOf(f);
    if (i == 4) return;
    auto& m = g_team.round.slot[i];
    if (m.frozen) {
        f[0x174] = f[0x175] = 0;
        teamAt<WORD>(f, 0x181) = 0;
        gameImage[0x1BEFFC + i] = m.camera;
        g_teamFrozenMask &= ~(1u << i);
    }
    m = {};
    auto& s = g_team.session;
    if (s.roundTookOver[i & 1] && !s.baseControls[i].cpu) {
        // Resurrection returns the original human to their original body.
        for (unsigned slot : {i, i ^ 2u}) {
            s.roundControls[slot] = s.baseControls[slot];
            tagFighterBody(slot)[3] = s.baseControls[slot].cpu;
            clearTeamInput(slot);
        }
        s.roundTookOver[i & 1] = false;
        s.takeoverBannerTicks[i & 1] = 0;
        publishTeamControls();
    }
}
bool teamFrozen(const BYTE* f) noexcept {
    if (!g_teamFrozenMask) return false;
    const auto i = teamSlotOf(f);
    return i < 4 && g_team.round.slot[i].frozen && f[0x1B2];
}
uint32_t teamHeldMask(uint32_t candidateMask) noexcept {
    if (!candidateMask) return 0;
    uint32_t held = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (!(candidateMask & (1u << i))) continue;
        const auto* f = tagFighterBody(i);
        if (f[0x172] || teamAt<BYTE*>(const_cast<BYTE*>(f), 0x2C0) || f[0x2C4]) held |= 1u << i;
    }
    if ((candidateMask & ~held) == 0) return held;
    for (unsigned i = 0; i < 4; ++i) {
        if (!*tagFighterSlot(i)) continue;
        const unsigned victim = teamSlotOf(teamAt<BYTE*>(tagFighterBody(i), 0x2C0));
        if (victim < 4) held |= 1u << victim;
    }
    if ((candidateMask & ~held) == 0) return held;
    for (BYTE* slot = gameImage + 0x2E28F0; slot < gameImage + 0x3ACB50; slot += 0x33C) {
        if (!*slot) continue;
        const unsigned victim = teamSlotOf(teamAt<BYTE*>(slot + 4, 0x2C0));
        if (victim < 4) {
            held |= 1u << victim;
            if ((candidateMask & ~held) == 0) break;
        }
    }
    return held;
}
void teamExcludeCorpse(unsigned i) noexcept {
    auto* f = tagFighterBody(i);
    f[0x174] = f[0x175] = 1;
    f[0x176] = f[0x1A1] = f[0x1D] = 0;
    teamAt<WORD>(f, 0x181) = 0xC8C8;
    gameImage[0x1BEFFC + i] = 0;
    if (gameImage[0x1BEF6B] == i) gameImage[0x1BEF6B] = 0xFF;
}
void teamRefreshCorpses() noexcept {
    if (!g_teamFrozenMask) return;
    for (unsigned i = 0; i < 4; ++i)
        if ((g_teamFrozenMask & (1u << i)) && teamFrozen(tagFighterBody(i))) teamExcludeCorpse(i);
}
void teamAfterRoundCheck(int result) noexcept {
    auto& r = g_team.round;
    if (result) r.ended = true;
    if (result == 0x63) r.timeout = true;
    teamRefreshCorpses();
    if (r.ended || g_team.session.activeBattleConfig.suddenDeath || gameImage[0x1C441F] ||
        gameImage[0x1CA79A] || gameImage[0x1C513F] || teamMem(0x1C9C60)) return;
    uint32_t settleMask = 0;
    for (unsigned i = 0; i < 4; ++i) {
        auto* f = tagFighterBody(i);
        auto& m = r.slot[i];
        if (!*tagFighterSlot(i)) continue;
        if (!f[0x1B2]) {
            if (m.koOrder || m.age || m.frozen) teamRevive(f);
            continue;
        }
        if (m.frozen || !teamLiving(i ^ 2)) continue;
        if (teamAt<int>(f, 0x1A8) > 0) {
            m.stable = m.age = 0;
            continue;
        }
        settleMask |= 1u << i;
    }
    if (!settleMask) return;
    const uint32_t heldMask = teamHeldMask(settleMask);
    for (unsigned i = 0; i < 4; ++i) {
        if (!(settleMask & (1u << i))) continue;
        auto* f = tagFighterBody(i);
        auto& m = r.slot[i];
        if (heldMask & (1u << i)) {
            m.stable = m.age = 0;
            continue;
        }
        ++m.age;
        BYTE* anim = teamAt<BYTE*>(f, 0x31C);
        BYTE* info = anim ? teamAt<BYTE*>(anim, 0x38) : nullptr;
        const bool settled = soloKoSettled(f, m.age, info);
        const int x = teamAt<int>(f, 0x104), y = teamAt<int>(f, 0x108);
        const DWORD action = teamAt(f, 0x0C);
        if (settled && y >= 0 && m.x == x && m.y == y && m.action == action) ++m.stable;
        else m.stable = 0;
        m.x = x; m.y = y; m.action = action;
        // Never snap a held victim or a bouncing fighter out of the air.
        if (m.stable < tag::kForcedKoSettleBeat &&
            (m.age < tag::kForcedKoMaxWaitFrames || y < 0)) continue;
        m.camera = gameImage[0x1BEFFC + i];
        m.frozen = true;
        g_teamFrozenMask |= 1u << i;
        teamExcludeCorpse(i);
        for (unsigned j = 0; j != 4; ++j) {
            auto& target = teamAt<BYTE*>(tagFighterBody(j), 0x2BC);
            if (target == f) target = nullptr;
        }
    }
}
void __cdecl teamPushboxHook() {
    if (g_teamCircuit) teamRefreshCorpses();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamPushboxTarget)();
}
void __cdecl teamCameraHook() {
    if (g_teamCircuit) teamRefreshCorpses();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamCameraTarget)();
}
void __fastcall teamScriptHook(BYTE* f, int pass) {
    if (g_teamCircuit && teamFrozen(f)) return;
    reinterpret_cast<void(__fastcall*)(BYTE*,int)>(gameImage + kTeamScriptTarget)(f, pass);
}
BYTE* __fastcall teamTargetHook(BYTE* source, int* distance) {
    if (g_teamCircuit && teamFrozen(teamAt<BYTE*>(source, 0x2BC))) teamAt<BYTE*>(source, 0x2BC) = nullptr;
    return reinterpret_cast<BYTE*(__fastcall*)(BYTE*,int*)>(gameImage + kTeamTargetTarget)(source, distance);
}
BYTE* __fastcall teamCommandTargetHook(BYTE* source) {
    auto* f = reinterpret_cast<BYTE*(__thiscall*)(BYTE*)>(gameImage + kTeamCommandTargetTarget)(source);
    if (!g_teamCircuit || !teamFrozen(f) || teamAt<BYTE*>(source, 0x2C0) == f) return f;
    int distance = 0;
    return reinterpret_cast<BYTE*(__fastcall*)(BYTE*,int*)>(gameImage + 0x0BA4A0)(source, &distance);
}
bool teamOutlineBattleGate(uint32_t match, uint32_t tick) noexcept {
    return g_teamCircuit && !g_team.result && !deviceLost && g_team.device.ptr && isTeamBattleActive() &&
           g_team.matchId == match && g_team.round.tick == tick;
}
void teamDrawFighters() noexcept {
    uint32_t origVis[4];
    auto* visibility = reinterpret_cast<uint32_t*>(gameImage + 0x3CDD90);
    std::memcpy(origVis, visibility, sizeof origVis);
    const DWORD mask = g_teamFrozenMask;
    for (unsigned i = 0; i < 4; ++i) if (mask & (1u << i)) visibility[i] = 1;
    const auto& s = g_team.session;
    {
        ScopedGiantBossLayering giantLayers(visibility);
        if (g_teamOutlineEnabled)
            team_outline::beginFightersCapture(gameImage, g_team.matchId, g_team.round.tick, s.config.playerMarkers,
                isTeamReplayPlayback() ? s.activeBattleConfig.matchup : s.config.matchup,
                s.takeoverBannerTicks.data(), mask, origVis);
        i18n::host<void(__cdecl*)()>(kTagDrawFightersTarget)();
        if (g_teamOutlineEnabled) team_outline::endFightersCapture();
    }
    for (unsigned i = 0; i < 4; ++i) if (mask & (1u << i)) visibility[i] = origVis[i];
}
uint8_t teamTimeOver() noexcept {
    int32_t hp[4]{};
    bool ko[4]{};
    g_team.round.timeout = true;
    for (unsigned i = 0; i != 4; ++i) {
        hp[i] = teamAt<int>(tagFighterBody(i), 0xB8);
        ko[i] = !teamLiving(i);
    }
    return team::computeTeamTimeOverWinner(hp, ko, g_team.session.activeBattleConfig.suddenDeath);
}
unsigned teamRepresentative(unsigned side) noexcept {
    const auto other = side + 2;
    return teamLiving(other) && (!teamLiving(side) ||
        teamAt<int>(tagFighterBody(other), 0xB8) > teamAt<int>(tagFighterBody(side), 0xB8)) ? other : side;
}
void teamPublishWinner() noexcept {
    const auto& s = g_team.session;
    if (s.winnerTeam >= 2) return;
    gameImage[0x1C441C] = static_cast<BYTE>(s.winnerCharId);
    gameImage[0x1C5106] = static_cast<BYTE>(s.loserCharId);
}
void teamCaptureResult() noexcept {
    auto& s = g_team.session;
    const unsigned side = gameImage[kVnBattleWinner];
    s.winnerTeam = side;
    if (side >= 2) return;
    unsigned win = teamRepresentative(side), loss = teamRepresentative(side ^ 1);
    DWORD last = 0;
    for (unsigned i = side ^ 1; i < 4; i += 2) {
        const auto& m = g_team.round.slot[i];
        if (m.koOrder <= last || teamLiving(i)) continue;
        last = m.koOrder;
        loss = i;
    }
    const unsigned killer = g_team.round.slot[loss].attacker;
    if (!g_team.round.timeout && last && killer < 4 && teamLiving(killer) && (killer & 1) == side) win = killer;
    s.winnerCharId = teamPick(win).charId;
    s.loserCharId = teamPick(loss).charId;
    g_team.winnerCpu = tagFighterBody(win)[3] != 0;
    teamPublishWinner();
}
void __cdecl teamDisposeHook() {
    // Leave 0CDD6A's RNG advancement intact. Both identities are replaced before
    // the first resource is destroyed, not by dereferencing slot 4 in WinDemo.
    if (g_teamCircuit) {
        team_outline::invalidateGeneration();
        if (teamMem(kVnCurrentScreen) == 5) {
            teamCaptureResult();
            g_team.result = true;
        }
        InterlockedExchange(&g_teamCircuit, 0);
        g_teamFrozenMask = 0;
        g_team.host.restoreRules();
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamDisposeTarget)();
}
struct TeamScopedVs {
    DWORD mode = teamMem(0x1CA794);
    i18n::ScopedResolveMode route{i18n::current(), "vs"};
    TeamScopedVs() noexcept { teamMem(0x1CA794) = 1; }
    ~TeamScopedVs() { teamMem(0x1CA794) = mode; }
};
void teamWinDemoSetup(void* self) noexcept {
    if (!g_team.result) {
        team_outline::invalidateGeneration();
        teamCaptureResult();
        g_team.result = true;
        publishTeamFlags();
        g_team.host.restoreRules();
    }
    auto* demo = static_cast<BYTE*>(self);
    teamPublishWinner();
    if (g_team.session.winnerTeam < 2) teamAt(demo, 0x48) = g_team.session.winnerCharId;
    teamAt(demo, 0x4C) = teamAt(demo, 0x5C) = 0;
    gameImage[0x1C444E] = gameImage[0x1BB6A3] = 0;
    gameImage[0x1C9C97] = static_cast<BYTE>(g_team.menuPort);
    auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + g_team.menuPort * 0x12A0);
    if (route[0] >= route[1]) { route[0] = 0; route[1] = 1; }
    TeamScopedVs vs;
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoSetupTarget)(self);
}
void teamWinDemoInit(void* self) noexcept {
    const auto& s = g_team.session;
    if (s.winnerTeam < 2) {
        auto& idx = teamAt(static_cast<BYTE*>(self), 0x5C);
        teamMem(0x3DC310) = g_team.winnerCpu ? 2 : s.winnerTeam;
        teamMem(0x3DC314) = s.winnerCharId;
        teamMem(0x3DC318) = soloWinExpression(s.winnerCharId, idx);
    }
    // 092D2E must see 0x200 to retain our CPU identity and expression.
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoInitTarget)(self);
}
void __fastcall teamVsPostInitHook(void* self) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTeamVsPostInitTarget);
    if (!isTeamBattleActive() || gameImage[0x1C444E]) return orig(self);
    TeamScopedVs vs;
    orig(self);
}

// Native replay data and clocks are unchanged. Metadata remains outside the
// payload in the versioned 80-byte MBTM trailer, including the initial ports.
void teamReplaySync() noexcept {
    applyTeamBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayRuleSyncTarget)();
    applyTeamBattleRules();
}
bool ensureTeamDirectory() noexcept {
    try {
        const auto dir = fs::path(modDirectory) / L"Replays" / L"Team";
        std::error_code ec;
        fs::create_directories(dir, ec);
        return !ec && fs::is_directory(dir, ec) && !ec;
    } catch (...) { return false; }
}
bool teamReplayPath(const char* path) noexcept {
    if (!path || !*path) return false;
    char absolute[MAX_PATH]{}, root[MAX_PATH]{};
    char* name = nullptr;
    const DWORD n = GetFullPathNameA(path, MAX_PATH, absolute, &name);
    const DWORD r = GetFullPathNameA(kTeamSaveDir, MAX_PATH, root, nullptr);
    return n && n < MAX_PATH && r && r < MAX_PATH && name && name >= absolute + r && *name &&
           !_strnicmp(absolute, root, r) && !strchr(name, ':') &&
           strlen(name) > 4 && !_stricmp(name + strlen(name) - 4, ".rep");
}
void* teamSaveDir(void* self) noexcept {
    ensureTeamDirectory();
    return reinterpret_cast<void*(__thiscall*)(void*,const char*)>(gameImage + kTagReplaySaveDirTarget)(
        self, kTeamSaveDir);
}
team::TeamReplayFooter teamReplayMetadata() noexcept {
    team::TeamReplayFooter f{};
    const auto& s = g_team.session;
    const auto& c = s.activeBattleConfig;
    f.stageId = teamMem(0x3B6228);
    f.hpMax = static_cast<uint16_t>(g_team.hpMax);
    f.matchup = static_cast<BYTE>(c.matchup);
    f.timerSpeed = static_cast<BYTE>(c.timerSpeed);
    f.winCount = static_cast<BYTE>(c.winCount);
    f.difficulty = static_cast<BYTE>(c.difficulty);
    f.damageLevel = static_cast<BYTE>(c.damageLevel);
    if (c.suddenDeath) f.flags |= team::kTeamReplayFlagSuddenDeath;
    if (c.takeoverOnKo) f.flags |= team::kTeamReplayFlagTakeoverOnKo;
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = teamPick(i);
        const auto& ctl = s.baseControls[i];
        f.slots[i] = {static_cast<BYTE>(p.charId), static_cast<BYTE>(p.moon), static_cast<BYTE>(p.color),
                      static_cast<BYTE>(ctl.cpu), ctl.humanPort, {}};
    }
    team::finalizeTeamReplayFooter(f);
    return f;
}
int teamSaveFile(void* self, const char* path) noexcept {
    if (isTeamReplayPlayback() || !teamMem(0x3E9C40) || !teamReplayPath(path) || !ensureTeamDirectory()) return 0;
    auto f = teamReplayMetadata();
    if (!team::validateTeamReplayFooter(f) || !validSoloReplaySlots(f)) return 0;
    teamMem(0x3E9BC8) = f.stageId;
    teamMem(0x3E9BCC) = f.difficulty;
    teamMem(0x3E9BD0) = f.damageLevel;
    teamMem(0x3E9BD4) = f.winCount;
    teamMem(0x3E9BD8) = f.timerSpeed;
    // 09DFA0 uses CREATE_ALWAYS and may report success on failure. Write a
    // fresh sibling, never append a trailer to a stale native file.
    char temp[MAX_PATH]{};
    if (!GetTempFileNameA(kTeamSaveDir, "mbt", 0, temp)) return 0;
    // Stock caches the filename at this+8C even when CreateFile fails.
    auto* filename = static_cast<BYTE*>(self) + 0x8C;
    const auto write = reinterpret_cast<int(__thiscall*)(void*, const char*)>(gameImage + kTagReplaySaveFileTarget);
    team::TeamReplayFooter check{};
    if (!write(self, temp) || !team::appendTeamReplayFooterToFile(temp, f) ||
        !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        mbaaStringAssign(filename, "");
        DeleteFileA(temp);
        return 0;
    }
    const bool verified = team::readTeamReplayFooterFromFile(path, check);
    if (verified) {
        f.nativePayloadEnd = check.nativePayloadEnd;
        team::finalizeTeamReplayFooter(f);
    }
    const bool ok = verified && memcmp(&check, &f, sizeof(f)) == 0;
    mbaaStringAssign(filename, ok ? path : "");
    return ok;
}
void teamReturnToBrowser() noexcept {
    if (!isTeamReplayOwned()) return;
    g_team.session.resetSession();
    g_team.session.replayOwned = true;
    g_team.session.phase = team::TeamPhase::ReplayBrowser;
    g_team.result = g_team.loadedValid = false;
    resetTeamRound();
    publishTeamFlags();
    g_team.host.restoreRules();
    // 07ADBC and 0943E7 still run on the playback stack. Defer freeing
    // rounds until browser dispatch or construction confirms the handoff.
    teamHudReleaseAll(g_team.hud);
    teamMem(0x1CA794) = 1;
    teamMem(0x3E9B94) = 2;
    teamMem(0x3E9B90) = 0;
}
void* teamBrowserRoot(void* self) noexcept {
    if (isTeamReplayPlayback()) teamReturnToBrowser();
    if (!g_team.loadedValid) releaseTeamRounds();
    ensureTeamDirectory();
    clearTeamReplayCache();
    return reinterpret_cast<void*(__thiscall*)(void*,const char*,DWORD)>(gameImage + kTagReplayBrowserRootTarget)(
        self, team::kTeamReplayDirRelative, sizeof(team::kTeamReplayDirRelative) - 1);
}
bool readTeamReplay(const char* path, team::TeamReplayFooter& out) noexcept {
    return teamReplayPath(path) && team::readTeamReplayFooterFromFile(path, out) && validSoloReplaySlots(out);
}
int teamValidateReplay(const char* path, DWORD unused) noexcept {
    const auto generation = g_team.cacheGeneration.load();
    team::TeamReplayFooter f{};
    if (!readTeamReplay(path, f)) return -1;
    if (reinterpret_cast<int(__stdcall*)(const char*, DWORD)>(gameImage + kTagReplayValidateTarget)(path, unused) != 1)
        return -1;
    try {
        const auto key = team::normalizeTeamReplayPathKey(path);
        std::lock_guard<std::mutex> lock(g_team.cacheMutex);
        if (key.empty() || !isTeamReplayOwned() || generation != g_team.cacheGeneration.load()) return -1;
        g_team.cache[key] = f;
    } catch (...) { return -1; }
    return 1;
}
// 09DCEE presets success even on the 09DD39 open-failure edge. Require
// this invocation to create fresh rounds AND consume exactly this payload.
struct TeamReplayLoad {
    const team::TeamReplayFooter& footer;
    DWORD rounds{};
    bool complete{};
};
thread_local TeamReplayLoad* g_teamLoad{};
void __fastcall teamResizeRoundsHook(void* vec, void*, DWORD count) {
    const auto resize = i18n::host<void(__thiscall*)(void*, DWORD)>(kTeamResizeRounds);
    if (g_teamLoad && vec == gameImage + kTeamRoundVector) {
        // The stock reader skips resize for zero RNG length at 09D279.
        // Do not let an overlapping old round survive a new selection.
        resize(vec, 0);
        g_teamLoad->rounds = count;
        g_team.ownsRounds = true;
    }
    resize(vec, count);
}
void __fastcall teamReaderCloseHook(BYTE* reader) {
    if (auto* load = g_teamLoad) {
        const auto& f = load->footer;
        const auto* bytes = teamAt<const BYTE*>(reader, 4);
        // 06B6F0 advances +10 on the memory reader (mode 2). +28 is
        // the reopened file's length, including the unchanged MBTM footer.
        load->complete = load->rounds && bytes && teamAt(reader, 0x1C) == 2 &&
            teamAt(reader, 0x28) == f.nativePayloadEnd + sizeof f && teamAt(reader, 0x10) == f.nativePayloadEnd &&
            !std::memcmp(bytes + f.nativePayloadEnd, &f, sizeof f);
    }
    i18n::host<void(__thiscall*)(void*)>(kTeamCloseReader)(reader);
}
int teamLoadReplay(void* self, const char* path) noexcept {
    team_outline::invalidateGeneration();
    g_team.loadedValid = false;
    g_team.loaded = {};
    team::TeamReplayFooter f{};
    if (g_teamLoad || self != gameImage + 0x3E9B9C || !isTeamReplayOwned() || !readTeamReplay(path, f)) return 0;
    TeamReplayLoad load{f};
    g_teamLoad = &load;
    const int ok = i18n::host<int(__thiscall*)(void*, const char*)>(kTagReplayLoadFileTarget)(self, path);
    g_teamLoad = nullptr;
    const DWORD begin = teamMem(kTeamRoundVector), end = teamMem(kTeamRoundVector + 4);
    if (!ok || !load.complete || !begin || end <= begin ||
        end - begin != uint64_t(load.rounds) * 0x138 || teamMem(0x3E9BC8) != f.stageId) {
        if (g_team.ownsRounds) releaseTeamRounds();
        return 0;
    }
    g_team.loaded = f;
    g_team.loadedValid = true;
    return 1;
}
void teamInitPlayback() noexcept {
    if (!g_team.loadedValid) {
        teamReturnToBrowser();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        return;
    }
    const auto& f = g_team.loaded;
    auto& s = g_team.session;
    s.replayOwned = true;
    s.activeBattleConfig = {f.matchup, f.timerSpeed, f.winCount, f.difficulty, f.damageLevel,
        (f.flags & team::kTeamReplayFlagSuddenDeath) != 0, (f.flags & team::kTeamReplayFlagTakeoverOnKo) != 0,
        s.config.playerMarkers};
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = f.slots[i];
        s.picks[i & 1][i >> 1] = {p.charId, p.moon, p.color, true};
    }
    teamMem(0x3E9BC8) = teamMem(0x3B6228) = f.stageId;
    gameImage[0x1CB64A] = static_cast<BYTE>(f.stageId);
    teamMem(0x3B4508) = teamMem(0x3B4524) = 1;
    startTeamMatch();
}
bool teamReplayEntry(const BYTE* entry, team::TeamReplayFooter& f) noexcept {
    if (!entry || !isTeamReplayOwned()) return false;
    try {
        const char* path = i18n::stringData(const_cast<BYTE*>(entry) + 0x20);
        const auto key = team::normalizeTeamReplayPathKey(path);
        std::lock_guard<std::mutex> lock(g_team.cacheMutex);
        const auto it = g_team.cache.find(key);
        if (it == g_team.cache.end()) return false;
        f = it->second;
        return true;
    } catch (...) {
        return false;
    }
}
void teamReplayPortraits(BYTE* filer, const BYTE* entry, int y) noexcept {
    team::TeamReplayFooter f{};
    if (teamReplayEntry(entry, f)) drawSoloReplayPartners(filer, y, f.slots[2].charId, f.slots[3].charId);
}
void teamReplayMatchup(const BYTE* entry, const char** text) noexcept {
    team::TeamReplayFooter f{};
    if (!teamReplayEntry(entry, f)) return;
    try {
        static thread_local std::string line;
        line = team::buildTeamReplayMatchupLine(f);
        *text = line.c_str();
    } catch (...) {}
}
void teamReplayExhausted() noexcept {
    teamReturnToBrowser();
    teamMem(0x1CB610) = 0;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}
void teamScreenChanged(DWORD screen) noexcept {
    if (screen != 25 || !storyCtxGlobalAddr || !*reinterpret_cast<void**>(storyCtxGlobalAddr)) g_team.page = nullptr;
    if (screen == 2) g_team.returnToMenu = false;
    if (!g_team.host.valid) {
        if (screen != 25 && g_team.session.phase == team::TeamPhase::Menu) abortTeamSession(false);
        return;
    }
    if (screen == 26 && isTeamReplayOwned()) {
        if (isTeamReplayPlayback()) teamReturnToBrowser();
        if (!g_team.loadedValid) releaseTeamRounds();
        return;
    }
    if (screen == 20 && !isTeamReplayOwned()) {
        if (!isTeamCssActive()) teamBeginCssPhase();
        return;
    }
    if (screen == 8 && g_team.session.isBattleActive() && g_team.result) startTeamMatch();
    if ((screen == 8 || screen == 1 || screen == 5) && isTeamBattleActive()) return;
    abortTeamSession(screen == 25);
}

DWORD g_tmMode{};
DWORD g_tmXRead{};
DWORD g_tmXNormalized{};
DWORD g_tmHitReject{};
DWORD g_tmThrowReject{};
DWORD g_tmFaceSkip{};
DWORD g_tmUpdateSkip{};
DWORD g_tmActionSkip{};
DWORD g_tmVisualChecked1{};
DWORD g_tmVisualChecked2{};
DWORD g_tmVisualChecked3{};
DWORD g_tmMaskHeatQueryNext{};
DWORD g_tmMaskHudNext{};
DWORD g_tmMaskAiNext{};
DWORD g_tmMaskScriptNext{};
DWORD g_tmMaskTickNext{};
DWORD g_tmMaskBreakOwnerNext{};
DWORD g_tmMaskBreakWriteNext{};
DWORD g_tmMaskGainNext{};
DWORD g_tmMaskOwnerNext{};
DWORD g_tmMaskActivateNext{};
DWORD g_tmMaskSetStateNext{};
DWORD g_tmMaskGetStateNext{};
DWORD g_tmMaskSparkNext{};
DWORD g_tmMaskCanActivateNext{};
DWORD g_tmMaskCanHeatNext{};
DWORD g_tmMaskAltSparkNext{};
DWORD g_tmMaskCanSpendNext{};
DWORD g_tmMaskQueueSpendNext{};
DWORD g_tmMaskCommitSpendNext{};
DWORD g_tmMaskBreakStateNext{};
DWORD g_tmMaskMultiplierNext{};
DWORD g_tmMaskBreakLockNext{};
DWORD g_tmMaskSetBreakNext{};
DWORD g_tmMaskFullChargeNext{};
DWORD g_tmMaskLastArcNext{};
DWORD g_tmScriptOwnerNext{};
DWORD g_tmScriptSideNext{};
DWORD g_tmLocalHeatNext{};
DWORD g_tmMoonNext{};
DWORD g_tmCssInputNext{};
DWORD g_tmPadStatusNext{};
DWORD g_tmXInputNext{};
DWORD g_tmKoHitNext{};
DWORD g_tmKoScriptNext{};
DWORD g_tmRevivalNext{};
DWORD g_tmFaceNext{};
DWORD g_tmUpdateNext{};
DWORD g_tmActionNext{};
DWORD g_tmHitSideNext{};
DWORD g_tmThrowSideNext{};
DWORD g_tmEffectALoop{};
DWORD g_tmEffectAStock{};
DWORD g_tmEffectADrop{};
DWORD g_tmEffectBLoop{};
DWORD g_tmEffectBStock{};
DWORD g_tmEffectBDrop{};
DWORD g_tmEffectCLoop{};
DWORD g_tmEffectCStock{};
DWORD g_tmEffectCDrop{};
DWORD g_tmImpactLoop{};
DWORD g_tmImpactStock{};
DWORD g_tmImpactDrop{};
DWORD g_tmVisualLoop{};
DWORD g_tmVisualDrop{};
DWORD g_tmVisualALoop{};
DWORD g_tmVisualAStock{};
DWORD g_tmVisualADrop{};
DWORD g_tmVisualBLoop{};
DWORD g_tmVisualBStock{};
DWORD g_tmVisualBDrop{};
DWORD g_tmVisualCLoop{};
DWORD g_tmVisualCStock{};
DWORD g_tmVisualCDrop{};
DWORD g_tmVisualDLoop{};
DWORD g_tmVisualDStock{};
DWORD g_tmVisualDDrop{};
DWORD g_tmVisualELoop{};
DWORD g_tmVisualEStock{};
DWORD g_tmVisualEDrop{};
DWORD g_tmVisualFLoop{};
DWORD g_tmVisualFStock{};
DWORD g_tmVisualFDrop{};

// The arithmetic flags from the displaced AND/TEST are live. Do not branch
// around their consumers or clear the mode globally. The masks used by native
// positioning, multi-fighter initialization, facing and victory remain intact.
#define TEAM_REG_MASK(name, op, reg) \
    __declspec(naked) void teamMask##name##Hook() { \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { jne independent } \
        __asm { op reg, 200h } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
        __asm { independent: } \
        __asm { op reg, 0 } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
    }
#define TEAM_MODE_TEST(name) \
    __declspec(naked) void teamMask##name##Hook() { \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { jne independent } \
        __asm { push eax } \
        __asm { mov eax, g_tmMode } \
        __asm { test dword ptr [eax], 200h } \
        __asm { pop eax } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
        __asm { independent: } \
        __asm { test eax, 0 } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
    }
TEAM_REG_MASK(HeatQuery, test, ebx)
TEAM_REG_MASK(Hud, and, ecx)
TEAM_REG_MASK(Ai, and, esi)
TEAM_REG_MASK(Script, and, edx)
TEAM_REG_MASK(Tick, and, ecx)
TEAM_REG_MASK(BreakOwner, and, eax)
TEAM_REG_MASK(BreakWrite, and, ecx)
TEAM_REG_MASK(Gain, and, ebx)
TEAM_MODE_TEST(Owner)
TEAM_MODE_TEST(Activate)
TEAM_MODE_TEST(SetState)
TEAM_MODE_TEST(GetState)
TEAM_MODE_TEST(Spark)
TEAM_MODE_TEST(CanActivate)
TEAM_MODE_TEST(CanHeat)
TEAM_MODE_TEST(AltSpark)
TEAM_MODE_TEST(CanSpend)
TEAM_MODE_TEST(QueueSpend)
TEAM_MODE_TEST(CommitSpend)
TEAM_MODE_TEST(BreakState)
TEAM_MODE_TEST(Multiplier)
TEAM_MODE_TEST(BreakLock)
TEAM_MODE_TEST(SetBreak)
TEAM_MODE_TEST(FullCharge)
TEAM_MODE_TEST(LastArc)
#undef TEAM_REG_MASK
#undef TEAM_MODE_TEST

__declspec(naked) void teamScriptOwnerHook() {
    __asm {
        mov [ebp - 0C0h], edx  // keep the original flag for 0B5376 positioning
        cmp dword ptr [g_teamCircuit], 0
        je stock
        xor edx, edx
    stock:
        test edx, edx
        jmp dword ptr [g_tmScriptOwnerNext]
    }
}
__declspec(naked) void teamScriptSideHook() {
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        je stock
        cmp eax, eax
        jmp dword ptr [g_tmScriptSideNext]
    stock:
        cmp dword ptr [ebp - 0C0h], 0
        jmp dword ptr [g_tmScriptSideNext]
    }
}
__declspec(naked) void teamLocalHeatHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je stock
        mov eax, [ebp - 1Ch]
        jmp read_heat
    stock:
        mov eax, [ebp - 28h]
    read_heat:
        movzx eax, byte ptr [eax + 0E4h]
        popfd
        jmp dword ptr [g_tmLocalHeatNext]
    }
}

// Save x87/SSE around callbacks at non-call boundaries. PUSHAD is performed
// by the caller so register and original ESP operands can be captured first.
#define TEAM_PRESERVED_CALL(fn) \
    __asm { mov ebx, esp } \
    __asm { sub esp, 210h } \
    __asm { and esp, -16 } \
    __asm { fxsave [esp] } \
    __asm { call fn } \
    __asm { fxrstor [esp] } \
    __asm { mov esp, ebx }

__declspec(naked) void teamMoonHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        jne restore_moon
        cmp dword ptr [g_tagBattleFlag], 0
        je stock
    restore_moon:
        pushad
        mov ecx, esi
    }
    TEAM_PRESERVED_CALL(teamInitMoon)
    __asm {
        popad
    stock:
        popfd
        mov eax, [ebp + 8]
        mov [esi + 104h], eax
        jmp dword ptr [g_tmMoonNext]
    }
}
__declspec(naked) void teamCssInputHook() {
    __asm {
        cmp dword ptr [g_teamCss], 0
        je stock
        pushad
        mov ecx, 2
        sub ecx, edi
    }
    TEAM_PRESERVED_CALL(teamCssRepeat)
    __asm {
        mov [esp + 10h], eax  // saved EBX
        mov [ebp - 10h], eax
        popad
    stock:
        lea esi, [edx + 4]
        test edx, edx
        jmp dword ptr [g_tmCssInputNext]
    }
}
__declspec(naked) void teamPadStatusHook() {
    __asm {
        call dword ptr [eax + 24h]
        pushfd
        test eax, eax
        jns got_state
        mov ecx, edi
        mov edx, [esp + 18h]
        call teamNeutralPad
        popfd
        mov edi, [esp + 14h]
        jmp dword ptr [g_tmPadNext]
    got_state:
        mov eax, [esp + 18h]
        cmp eax, 16
        jae done_poll
        bts dword ptr [g_teamValidPads], eax
    done_poll:
        popfd
        mov eax, [esp + 10h]
        jmp dword ptr [g_tmPadStatusNext]
    }
}
__declspec(naked) void teamXInputHook() {
    __asm {
        cmp dword ptr [g_teamPlayback], 0
        jne stock
        cmp dword ptr [g_teamCss], 0
        jne use_mapping
        cmp dword ptr [g_teamCircuit], 0
        je stock
    use_mapping:
        pushad
        lea edx, [ebp - 3Ch]
    }
    TEAM_PRESERVED_CALL(teamPollXInput)
    __asm {
        popad
        jmp dword ptr [g_tmXNormalized]
    stock:
        mov ebx, dword ptr [g_tmXRead]
        mov ebx, dword ptr [ebx]
        jmp dword ptr [g_tmXInputNext]
    }
}
__declspec(naked) void teamKoHitHook() {
    __asm {
        mov [edi + 1B2h], al
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_ko
        pushad
        mov ecx, edi
        mov edx, [esp + 38h]  // original ESP + 14h before PUSHFD/PUSHAD
    }
    TEAM_PRESERVED_CALL(teamRememberKo)
    __asm {
        popad
    done_ko:
        popfd
        jmp dword ptr [g_tmKoHitNext]
    }
}
__declspec(naked) void teamKoScriptHook() {
    __asm {
        mov [esi + 1B2h], al
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_ko
        pushad
        mov ecx, esi
        mov edx, ebx
    }
    TEAM_PRESERVED_CALL(teamRememberKo)
    __asm {
        popad
    done_ko:
        popfd
        jmp dword ptr [g_tmKoScriptNext]
    }
}
__declspec(naked) void teamRevivalHook() {
    __asm {
        mov byte ptr [edi + 1B2h], 0
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_revive
        pushad
        mov ecx, edi
    }
    TEAM_PRESERVED_CALL(teamRevive)
    __asm {
        popad
    done_revive:
        popfd
        jmp dword ptr [g_tmRevivalNext]
    }
}
#undef TEAM_PRESERVED_CALL

__declspec(naked) void teamFaceHook() {
    __asm {
        cmp byte ptr [esi], 0
        je frozen_skip
        cmp dword ptr [g_teamFrozenMask], 0
        je keep
        push eax
        movzx eax, byte ptr [esi + 4]
        cmp eax, 4
        jae keep_pop
        bt dword ptr [g_teamFrozenMask], eax
        pop eax
        jc frozen_skip
    keep:
        jmp dword ptr [g_tmFaceNext]
    keep_pop:
        pop eax
        jmp dword ptr [g_tmFaceNext]
    frozen_skip:
        jmp dword ptr [g_tmFaceSkip]
    }
}
__declspec(naked) void teamUpdateHook() {
    __asm {
        cmp byte ptr [edi], 0
        je frozen_skip
        cmp dword ptr [g_teamFrozenMask], 0
        je keep
        push eax
        movzx eax, byte ptr [edi + 4]
        cmp eax, 4
        jae keep_pop
        bt dword ptr [g_teamFrozenMask], eax
        pop eax
        jc frozen_skip
    keep:
        jmp dword ptr [g_tmUpdateNext]
    keep_pop:
        pop eax
        jmp dword ptr [g_tmUpdateNext]
    frozen_skip:
        jmp dword ptr [g_tmUpdateSkip]
    }
}
__declspec(naked) void teamActionHook() {
    __asm {
        cmp dword ptr [g_teamFrozenMask], 0
        je stock
        cmp byte ptr [edi - 320h], 0
        je stock
        push eax
        movzx eax, byte ptr [edi - 31Ch]
        cmp eax, 4
        jae stock_pop
        bt dword ptr [g_teamFrozenMask], eax
        pop eax
        jc frozen_skip
    stock:
        cmp byte ptr [edi - 320h], 0
        jmp dword ptr [g_tmActionNext]
    stock_pop:
        pop eax
        jmp stock
    frozen_skip:
        jmp dword ptr [g_tmActionSkip]
    }
}
__declspec(naked) void teamHitSideHook() {
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne enforce
        test dword ptr [edi + 3Ch], 200h
        jmp dword ptr [g_tmHitSideNext]
    enforce:
        jmp dword ptr [g_tmHitReject]
    }
}
__declspec(naked) void teamThrowSideHook() {
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne enforce
        test dword ptr [edi + 3Ch], 200h
        jmp dword ptr [g_tmThrowSideNext]
    enforce:
        jmp dword ptr [g_tmThrowReject]
    }
}

// 0AB730 already returns null to its sole, checked caller (0AB836). The four
// inlined scans instead need native failure exits. Never recycle live objects.
// The first JL in each guard consumes the comparison flags from the scan.
DWORD g_teamPoolDrops[11]{};
#define TEAM_EFFECT_GUARD(name, reg, counter) \
    __declspec(naked) void team##name##Hook() { \
        __asm { jl scan_more } \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { je stock_null } \
        __asm { inc dword ptr [g_teamPoolDrops + counter * 4] } \
        __asm { xor reg, reg } \
        __asm { jmp dword ptr [g_tm##name##Drop] } \
        __asm { stock_null: } \
        __asm { xor reg, reg } \
        __asm { jmp dword ptr [g_tm##name##Stock] } \
        __asm { scan_more: } \
        __asm { jmp dword ptr [g_tm##name##Loop] } \
    }
TEAM_EFFECT_GUARD(EffectA, esi, 0)
TEAM_EFFECT_GUARD(EffectB, eax, 1)
TEAM_EFFECT_GUARD(EffectC, ebx, 2)
TEAM_EFFECT_GUARD(Impact, eax, 3)
#undef TEAM_EFFECT_GUARD

// Transient visual descriptors only. Each scan has separate storage, while
// the central allocator rotates its scratch descriptors for nested emissions.
alignas(16) BYTE g_teamVisualScratch[64 + 6][0x60]{};
DWORD g_tmVisualChargeNext{};
// 0ACD8D replaces the stack argument with this emission's requested count.
// The 04E9 loops copy it to [ebp-18h] BEFORE allocating. From there until
// the 0AD9BC reload, [ebp+8] is exclusively the pending charge. Deduct a
// drop there without shortening the loop or skipping RNG. No debt survives
// a nested call, another batch, a pool clear or a changed round.
#define TEAM_VISUAL_DEFERRED \
    __asm { cmp dword ptr [ebp + 8], 0 } \
    __asm { jle quota_done } \
    __asm { dec dword ptr [ebp + 8] }
// 0101 at 0ACE31 and A has already been charged at 0ACE2B / 0ACF5B.
#define TEAM_VISUAL_PREPAID \
    __asm { mov eax, gameImage } \
    __asm { cmp dword ptr [eax + 284CB4h], 0 } \
    __asm { jle quota_done } \
    __asm { dec dword ptr [eax + 284CB4h] }
#define TEAM_VISUAL_PAY_NOW \
    __asm { push eax } \
    TEAM_VISUAL_PREPAID \
    __asm { quota_done: } \
    __asm { pop eax }
#define TEAM_VISUAL_PAY_LATER \
    TEAM_VISUAL_DEFERRED \
    __asm { quota_done: }
#define TEAM_VISUAL_FREE
// The last 0101 emitter charges individually *after* initialization. EDI
// is still the exact 0ADBF7 result here. Never charge a scratch descriptor.
__declspec(naked) void teamVisualChargeHook() {
    __asm {
        push eax
        cmp dword ptr [g_teamCircuit], 0
        je charge
        lea eax, [g_teamVisualScratch]
        cmp edi, eax
        jb charge
        add eax, 1800h
        cmp edi, eax
        jb done
    charge:
        mov eax, gameImage
        inc dword ptr [eax + 284CB4h]
    done:
        pop eax
        jmp dword ptr [g_tmVisualChargeNext]
    }
}
__declspec(naked) void teamVisualHook() {
    __asm {
        jl scan_more
        cmp dword ptr [g_teamCircuit], 0
        je stock_null
        mov eax, [esp + 4]
        cmp eax, g_tmVisualChecked1
        je stock_null
        cmp eax, g_tmVisualChecked2
        je stock_null
        cmp eax, g_tmVisualChecked3
        je stock_null
        sub eax, gameImage
        cmp eax, 0ACE36h
        je prepaid
        cmp eax, 0AD375h
        je deferred
        cmp eax, 0AD495h
        je deferred
        cmp eax, 0AD5B5h
        jne quota_done
    deferred:
    }
    TEAM_VISUAL_DEFERRED
    __asm {
        jmp quota_done
    prepaid:
    }
    TEAM_VISUAL_PREPAID
    __asm {
    quota_done:
        mov eax, [g_teamPoolDrops + 16]
        inc dword ptr [g_teamPoolDrops + 16]
        and eax, 63
        imul eax, eax, 60h
        lea esi, [g_teamVisualScratch + eax]
        jmp dword ptr [g_tmVisualDrop]
    stock_null:
        xor eax, eax
        pop esi
        ret
    scan_more:
        jmp dword ptr [g_tmVisualLoop]
    }
}
#define TEAM_VISUAL_GUARD(name, reg, index, quota) \
    __declspec(naked) void team##name##Hook() { \
        __asm { jl scan_more } \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { je stock_null } \
        quota \
        __asm { inc dword ptr [g_teamPoolDrops + 20 + index * 4] } \
        __asm { lea reg, [g_teamVisualScratch + 1800h + index * 60h] } \
        __asm { jmp dword ptr [g_tm##name##Drop] } \
        __asm { stock_null: } \
        __asm { xor reg, reg } \
        __asm { jmp dword ptr [g_tm##name##Stock] } \
        __asm { scan_more: } \
        __asm { jmp dword ptr [g_tm##name##Loop] } \
    }
TEAM_VISUAL_GUARD(VisualA, esi, 0, TEAM_VISUAL_PAY_NOW)
TEAM_VISUAL_GUARD(VisualB, edi, 1, TEAM_VISUAL_PAY_LATER)
TEAM_VISUAL_GUARD(VisualC, esi, 2, TEAM_VISUAL_FREE)
TEAM_VISUAL_GUARD(VisualD, esi, 3, TEAM_VISUAL_FREE)
TEAM_VISUAL_GUARD(VisualE, edi, 4, TEAM_VISUAL_PAY_LATER)
TEAM_VISUAL_GUARD(VisualF, edi, 5, TEAM_VISUAL_FREE)
#undef TEAM_VISUAL_GUARD
#undef TEAM_VISUAL_FREE
#undef TEAM_VISUAL_PAY_LATER
#undef TEAM_VISUAL_PAY_NOW
#undef TEAM_VISUAL_PREPAID
#undef TEAM_VISUAL_DEFERRED

__declspec(naked) void teamHumanInput() {
    // ECX is the logical port only for the duration of 0C2F10. The caller
    // reloads physical slot EDX at 0C571A before reading/writing its track.
    __asm {
        movzx eax, byte ptr [edx - 2E6h]
        cmp eax, 3
        ja neutral
        cmp edx, dword ptr [g_teamDirections + eax * 4]
        jne neutral
        cmp dword ptr [g_teamPlayback], 0
        jne neutral
        movsx ecx, byte ptr [g_teamSlotPort + eax]
        cmp ecx, 3
        ja neutral
        jmp dword ptr [g_teamOriginalInput]
    neutral:
        mov byte ptr [edx], 0
        mov eax, [esp + 4]
        mov dword ptr [eax], 0
        mov eax, [esp + 8]
        mov dword ptr [eax], 0
        ret
    }
}

// Only the six verified callers enter manager+60h before 1104D0 and
// omit Leave on a null result. The Reset/rebuild caller is deliberately
// excluded. Preserve EDX=width, the four caller-popped arguments and EAX.
DWORD g_tmCreateTexture{}, g_tmFreeShell{}, g_tmWrapperReturn{}, g_tmShellOK{}, g_tmInnerOK{};
DWORD g_tmHeaderOK{}, g_tmHeaderFail{}, g_tmDetailOK{}, g_tmDetailFail{}, g_tmRowOK{}, g_tmRowFail{};
__declspec(naked) void teamLockedTextureHook() {
    __asm {
        mov eax, gameImage
        push dword ptr [eax + 3CDABCh]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        call dword ptr [g_tmCreateTexture]
        add esp, 10h
        pop ecx
        test eax, eax
        jnz created
        add ecx, 60h
        push ecx
        call LeaveCriticalSection
        xor eax, eax
    created:
        ret
    }
}
// These paths transfer a freshly created COM reference at 10E139. On
// either failed allocation in 10E600 the reference has not been adopted.
// Return through the stock null epilogue, leaving the single unlock to the
// original caller. Never free a borrowed reference from a different caller.
constexpr DWORD kTeamWrapCalls[] = {0x0969BB, 0x097DA1, 0x10E6F7, 0x10E757, 0x10E7B7, 0x10E8A0};
void __fastcall teamReleaseUnwrapped(DWORD caller, IDirect3DTexture9* texture) noexcept {
    for (const DWORD site : kTeamWrapCalls) {
        if (caller == reinterpret_cast<DWORD>(gameImage + site + 5)) {
            if (texture) texture->Release();
            break;
        }
    }
}
__declspec(naked) void teamTextureShellHook() {
    __asm {
        add esp, 4
        test esi, esi
        jnz success
        mov ecx, [ebp + 4]
        mov edx, edi
        call teamReleaseUnwrapped
        xor eax, eax
        jmp dword ptr [g_tmWrapperReturn]
    success:
        jmp dword ptr [g_tmShellOK]
    }
}
__declspec(naked) void teamTextureInnerHook() {
    __asm {
        add esp, 10h
        test eax, eax
        jnz success
        push esi
        call dword ptr [g_tmFreeShell]
        add esp, 4
        mov ecx, [ebp + 4]
        mov edx, edi
        call teamReleaseUnwrapped
        xor eax, eax
        jmp dword ptr [g_tmWrapperReturn]
    success:
        jmp dword ptr [g_tmInnerOK]
    }
}
// Both the raw-creation and wrapped-creation failures arrive unlocked.
// Retain the host's string destructors, SEH state and stack-cookie checks.
#define TEAM_FILER_GUARD(name) \
    __declspec(naked) void team##name##TextureHook() { \
        __asm { test ebx, ebx } \
        __asm { jz failed } \
        __asm { mov ecx, [ebx] } \
        __asm { test ecx, ecx } \
        __asm { jz failed } \
        __asm { push dword ptr [ecx + 8] } \
        __asm { jmp dword ptr [g_tm##name##OK] } \
        __asm { failed: } \
        __asm { jmp dword ptr [g_tm##name##Fail] } \
    }
TEAM_FILER_GUARD(Header)
TEAM_FILER_GUARD(Detail)
#undef TEAM_FILER_GUARD
__declspec(naked) void teamRowTextureHook() {
    __asm {
        mov esi, eax
        add esp, 4
        test esi, esi
        jz failed
        cmp dword ptr [esi], 0
        je failed
        jmp dword ptr [g_tmRowOK]
    failed:
        jmp dword ptr [g_tmRowFail]
    }
}

DWORD g_tmSeekNext{};
__declspec(naked) void teamReplaySeekHook() {
    using team_outline::invalidateGeneration;
    __asm {
        pushfd
        cmp dword ptr [g_teamPlayback], 0
        je store_round
    }
    MBAACC_SAVE_STATE
    __asm { call invalidateGeneration }
    MBAACC_RESTORE_STATE
    __asm {
    store_round:
        popfd
        push ecx
        mov ecx, gameImage
        mov [ecx + 3E9C08h], eax
        pop ecx
        jmp dword ptr [g_tmSeekNext]
    }
}

bool checkTeamPatch(const BYTE* base, const i18n::StockImage& stock) {
    // The five optional probes are all-or-none. Their absence must not
    // cause the mandatory TEAM and other game-mode patches to be rejected.
    g_teamOutlineEnabled = team_outline::checkOutlinePatch(base);
    // Compare complete preferred-image signatures even under ASLR. validateBatch
    // separately matches every live, relocated instruction against StockImage.
    std::vector<BYTE> preferred;
    const DWORD delta = reinterpret_cast<DWORD>(base) - 0x400000u;
    if (delta) {
        preferred.assign(base, base + stock.codeEnd);
        for (DWORD rva : stock.relocations) {
            if (rva + 4 > preferred.size()) break;
            const DWORD value = i18n::readUnaligned<DWORD>(base + rva) - delta;
            memcpy(preferred.data() + rva, &value, 4);
        }
        base = preferred.data();
    }
    const bool ok = checkCalls(base, kTeamMenuHintCalls, kTeamMenuHintTarget)
        && checkCalls(base, kTeamVsDrawCalls, kTeamVsDrawTarget)
        && checkCalls(base, kTeamHeatTimerCalls, kTeamHeatTimerTarget)
        && checkCalls(base, kTeamPollCalls, kTeamPollTarget)
        && checkCalls(base, kTeamInputFrameCalls, kTeamInputFrameTarget)
        && checkCalls(base, kTeamPauseCalls, kTeamPauseTarget)
        && checkCalls(base, kTeamPushboxCalls, kTeamPushboxTarget)
        && checkCalls(base, kTeamCameraCalls, kTeamCameraTarget)
        && checkCalls(base, kTeamScriptCalls, kTeamScriptTarget)
        && checkCalls(base, kTeamTargetCalls, kTeamTargetTarget)
        && checkCalls(base, kTeamCommandTargetCalls, kTeamCommandTargetTarget)
        && checkCalls(base, kTeamDisposeCalls, kTeamDisposeTarget)
        && checkCalls(base, kTeamVsPostInitCalls, kTeamVsPostInitTarget)
        && checkCalls(base, kTeamRingCalls, kTeamRingTarget)
        && checkCalls(base, kTeamCssSubmitCalls, kTeamCssSubmitTarget)
        && checkCalls(base, kTeamRngCalls, kTeamRngAppend)
        && checkCalls(base, kTeamRecorderCalls, kTeamResetRecorder)
        && checkCalls(base, kTeamResizeCalls, kTeamResizeRounds)
        && checkCalls(base, kTeamReaderCalls, kTeamCloseReader)
        && checkCalls(base, kTeamFilerCalls, kTeamClearFiler)
        && checkCalls(base, kTeamLockedTextureCalls, kTeamLockedTextureTarget)
        && checkCalls(base, kTeamFlatSubmitCalls, kTeamFlatSubmitTarget)
        && checkCalls(base, kTeamChargedVisualCalls, kTeamChargedVisualTarget)
        && checkCalls(base, kTeamWrapCalls, kTeamWrapTarget)
        && checkCalls(base, kTeamReplayRowCalls, kTeamReplayRowTarget)
        && checkCalls(base, kTeamFreeShellCalls, kTeamFreeShellTarget)
        && checkCalls(base, kTeamRngStepCalls, kTeamRngStepTarget)
        && memcmp(base + kTeamAcquirePadSite, kStockTeamAcquirePad, sizeof(kStockTeamAcquirePad)) == 0
        && memcmp(base + kTeamAcquireKeyboardSite, kStockTeamAcquireKeyboard, sizeof(kStockTeamAcquireKeyboard)) == 0
        && memcmp(base + kTeamAcquireMouseSite, kStockTeamAcquireMouse, sizeof(kStockTeamAcquireMouse)) == 0
        && memcmp(base + kTeamVisualChargeSite, kStockTeamVisualCharge, sizeof(kStockTeamVisualCharge)) == 0
        && memcmp(base + kTeamTextureShellSite, kStockTeamTextureShell, sizeof(kStockTeamTextureShell)) == 0
        && memcmp(base + kTeamTextureInnerSite, kStockTeamTextureInner, sizeof(kStockTeamTextureInner)) == 0
        && memcmp(base + kTeamHeaderTextureSite, kStockTeamHeaderTexture, sizeof(kStockTeamHeaderTexture)) == 0
        && memcmp(base + kTeamDetailTextureSite, kStockTeamDetailTexture, sizeof(kStockTeamDetailTexture)) == 0
        && memcmp(base + kTeamRowTextureSite, kStockTeamRowTexture, sizeof(kStockTeamRowTexture)) == 0
        && memcmp(base + kTeamReplaySeekSite, kStockTeamReplaySeek, sizeof(kStockTeamReplaySeek)) == 0
        && memcmp(base + kTeamBatchCountSite, kStockTeamBatchCount, sizeof(kStockTeamBatchCount)) == 0
        && memcmp(base + kTeamBatchChargeSite, kStockTeamBatchCharge, sizeof(kStockTeamBatchCharge)) == 0
        && memcmp(base + kTeamRoundDestroySite, kStockTeamRoundDestroy, sizeof(kStockTeamRoundDestroy)) == 0
        && memcmp(base + kTeamRngRetASite, kStockTeamRngRetA, sizeof(kStockTeamRngRetA)) == 0
        && memcmp(base + kTeamRngRetBSite, kStockTeamRngRetB, sizeof(kStockTeamRngRetB)) == 0
        && memcmp(base + kTeamMaskHeatQuerySite, kStockTeamMaskHeatQuery, sizeof(kStockTeamMaskHeatQuery)) == 0
        && memcmp(base + kTeamMaskHudSite, kStockTeamMaskHud, sizeof(kStockTeamMaskHud)) == 0
        && memcmp(base + kTeamMaskAiSite, kStockTeamMaskAi, sizeof(kStockTeamMaskAi)) == 0
        && memcmp(base + kTeamMaskScriptSite, kStockTeamMaskScript, sizeof(kStockTeamMaskScript)) == 0
        && memcmp(base + kTeamMaskTickSite, kStockTeamMaskTick, sizeof(kStockTeamMaskTick)) == 0
        && memcmp(base + kTeamMaskBreakOwnerSite, kStockTeamMaskBreakOwner, sizeof(kStockTeamMaskBreakOwner)) == 0
        && memcmp(base + kTeamMaskBreakWriteSite, kStockTeamMaskBreakWrite, sizeof(kStockTeamMaskBreakWrite)) == 0
        && memcmp(base + kTeamMaskGainSite, kStockTeamMaskGain, sizeof(kStockTeamMaskGain)) == 0
        && memcmp(base + kTeamMaskOwnerSite, kStockTeamMaskOwner, sizeof(kStockTeamMaskOwner)) == 0
        && memcmp(base + kTeamMaskActivateSite, kStockTeamMaskActivate, sizeof(kStockTeamMaskActivate)) == 0
        && memcmp(base + kTeamMaskSetStateSite, kStockTeamMaskSetState, sizeof(kStockTeamMaskSetState)) == 0
        && memcmp(base + kTeamMaskGetStateSite, kStockTeamMaskGetState, sizeof(kStockTeamMaskGetState)) == 0
        && memcmp(base + kTeamMaskSparkSite, kStockTeamMaskSpark, sizeof(kStockTeamMaskSpark)) == 0
        && memcmp(base + kTeamMaskCanActivateSite, kStockTeamMaskCanActivate, sizeof(kStockTeamMaskCanActivate)) == 0
        && memcmp(base + kTeamMaskCanHeatSite, kStockTeamMaskCanHeat, sizeof(kStockTeamMaskCanHeat)) == 0
        && memcmp(base + kTeamMaskAltSparkSite, kStockTeamMaskAltSpark, sizeof(kStockTeamMaskAltSpark)) == 0
        && memcmp(base + kTeamMaskCanSpendSite, kStockTeamMaskCanSpend, sizeof(kStockTeamMaskCanSpend)) == 0
        && memcmp(base + kTeamMaskQueueSpendSite, kStockTeamMaskQueueSpend, sizeof(kStockTeamMaskQueueSpend)) == 0
        && memcmp(base + kTeamMaskCommitSpendSite, kStockTeamMaskCommitSpend, sizeof(kStockTeamMaskCommitSpend)) == 0
        && memcmp(base + kTeamMaskBreakStateSite, kStockTeamMaskBreakState, sizeof(kStockTeamMaskBreakState)) == 0
        && memcmp(base + kTeamMaskMultiplierSite, kStockTeamMaskMultiplier, sizeof(kStockTeamMaskMultiplier)) == 0
        && memcmp(base + kTeamMaskBreakLockSite, kStockTeamMaskBreakLock, sizeof(kStockTeamMaskBreakLock)) == 0
        && memcmp(base + kTeamMaskSetBreakSite, kStockTeamMaskSetBreak, sizeof(kStockTeamMaskSetBreak)) == 0
        && memcmp(base + kTeamMaskFullChargeSite, kStockTeamMaskFullCharge, sizeof(kStockTeamMaskFullCharge)) == 0
        && memcmp(base + kTeamMaskLastArcSite, kStockTeamMaskLastArc, sizeof(kStockTeamMaskLastArc)) == 0
        && memcmp(base + kTeamScriptOwnerSite, kStockTeamScriptOwner, sizeof(kStockTeamScriptOwner)) == 0
        && memcmp(base + kTeamScriptSideSite, kStockTeamScriptSide, sizeof(kStockTeamScriptSide)) == 0
        && memcmp(base + kTeamLocalHeatSite, kStockTeamLocalHeat, sizeof(kStockTeamLocalHeat)) == 0
        && memcmp(base + kTeamMoonSite, kStockTeamMoon, sizeof(kStockTeamMoon)) == 0
        && memcmp(base + kTeamCssInputSite, kStockTeamCssInput, sizeof(kStockTeamCssInput)) == 0
        && memcmp(base + kTeamPadStatusSite, kStockTeamPadStatus, sizeof(kStockTeamPadStatus)) == 0
        && memcmp(base + kTeamPadMapSite, kStockTeamPadMap, sizeof(kStockTeamPadMap)) == 0
        && memcmp(base + kTeamXInputSite, kStockTeamXInput, sizeof(kStockTeamXInput)) == 0
        && memcmp(base + kTeamKoHitSite, kStockTeamKoHit, sizeof(kStockTeamKoHit)) == 0
        && memcmp(base + kTeamKoScriptSite, kStockTeamKoScript, sizeof(kStockTeamKoScript)) == 0
        && memcmp(base + kTeamRevivalSite, kStockTeamRevival, sizeof(kStockTeamRevival)) == 0
        && memcmp(base + kTeamFaceSite, kStockTeamFace, sizeof(kStockTeamFace)) == 0
        && memcmp(base + kTeamUpdateSite, kStockTeamUpdate, sizeof(kStockTeamUpdate)) == 0
        && memcmp(base + kTeamActionSite, kStockTeamAction, sizeof(kStockTeamAction)) == 0
        && memcmp(base + kTeamHitSideSite, kStockTeamHitSide, sizeof(kStockTeamHitSide)) == 0
        && memcmp(base + kTeamThrowSideSite, kStockTeamThrowSide, sizeof(kStockTeamThrowSide)) == 0
        && memcmp(base + kTeamEffectASite, kStockTeamEffectA, sizeof(kStockTeamEffectA)) == 0
        && memcmp(base + kTeamEffectBSite, kStockTeamEffectB, sizeof(kStockTeamEffectB)) == 0
        && memcmp(base + kTeamEffectCSite, kStockTeamEffectC, sizeof(kStockTeamEffectC)) == 0
        && memcmp(base + kTeamImpactSite, kStockTeamImpact, sizeof(kStockTeamImpact)) == 0
        && memcmp(base + kTeamVisualSite, kStockTeamVisual, sizeof(kStockTeamVisual)) == 0
        && memcmp(base + kTeamVisualASite, kStockTeamVisualA, sizeof(kStockTeamVisualA)) == 0
        && memcmp(base + kTeamVisualBSite, kStockTeamVisualB, sizeof(kStockTeamVisualB)) == 0
        && memcmp(base + kTeamVisualCSite, kStockTeamVisualC, sizeof(kStockTeamVisualC)) == 0
        && memcmp(base + kTeamVisualDSite, kStockTeamVisualD, sizeof(kStockTeamVisualD)) == 0
        && memcmp(base + kTeamVisualESite, kStockTeamVisualE, sizeof(kStockTeamVisualE)) == 0
        && memcmp(base + kTeamVisualFSite, kStockTeamVisualF, sizeof(kStockTeamVisualF)) == 0;
    if (!ok) g_teamOutlineEnabled = false;
    return ok;
}

void installTeamHooks(BYTE* base, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    // checkTeamPatch has already proved all targets. Keep the batch's second
    // call-target check and global overlap check for each installed instruction.
    const auto installCalls = [&](const BYTE* imageBase, const auto& sites, auto fn) {
        const DWORD target = sites[0] + 5 + readUnaligned<DWORD>(imageBase + sites[0] + 1);
        for (DWORD rva : sites) hooks.push_back(call(rva, target, fn));
    };
    g_tmRotate = reinterpret_cast<DWORD>(base + kTeamRingTarget);
    g_tmSubmit = reinterpret_cast<DWORD>(base + kTeamCssSubmitTarget);
    g_tmPadNext = reinterpret_cast<DWORD>(base + 0x068479);
    g_tmKeysExit = reinterpret_cast<DWORD>(base + 0x06851D);
    g_tmMouseExit = reinterpret_cast<DWORD>(base + 0x06860D);
    g_tmVisualChargeNext = reinterpret_cast<DWORD>(base + 0x0ADC65);
    g_tmCreateTexture = reinterpret_cast<DWORD>(base + kTeamLockedTextureTarget);
    g_tmFreeShell = reinterpret_cast<DWORD>(base + kTeamFreeShellTarget);
    g_tmWrapperReturn = reinterpret_cast<DWORD>(base + 0x10E61B);
    g_tmShellOK = reinterpret_cast<DWORD>(base + 0x10E622);
    g_tmInnerOK = reinterpret_cast<DWORD>(base + 0x10E646);
    g_tmHeaderOK = reinterpret_cast<DWORD>(base + 0x0969DA);
    g_tmHeaderFail = reinterpret_cast<DWORD>(base + 0x096A4D);
    g_tmDetailOK = reinterpret_cast<DWORD>(base + 0x097DC3);
    g_tmDetailFail = reinterpret_cast<DWORD>(base + 0x0981AA);
    g_tmRowOK = reinterpret_cast<DWORD>(base + 0x09889F);
    g_tmRowFail = reinterpret_cast<DWORD>(base + 0x0988DE);
    g_tmSeekNext = reinterpret_cast<DWORD>(base + 0x0A2FAE);
    g_teamOriginalInput = reinterpret_cast<DWORD>(base + kTagBattleInputTarget);
    for (unsigned i = 0; i != 4; ++i) g_teamDirections[i] = tagFighterBody(i) + 0x2E6;
    g_tmMode = reinterpret_cast<DWORD>(base + 0x1CA794);
    g_tmXRead = reinterpret_cast<DWORD>(base + 0x16B3A4);
    g_tmXNormalized = reinterpret_cast<DWORD>(base + 0x068057);
    g_tmHitReject = reinterpret_cast<DWORD>(base + 0x0C7774);
    g_tmThrowReject = reinterpret_cast<DWORD>(base + 0x0C7BFB);
    g_tmFaceSkip = reinterpret_cast<DWORD>(base + 0x0C5ADB);
    g_tmUpdateSkip = reinterpret_cast<DWORD>(base + 0x0C5D0D);
    g_tmActionSkip = reinterpret_cast<DWORD>(base + 0x0C6526);
    g_tmVisualChecked1 = reinterpret_cast<DWORD>(base + 0x0AC19F);
    g_tmVisualChecked2 = reinterpret_cast<DWORD>(base + 0x0AC1F8);
    g_tmVisualChecked3 = reinterpret_cast<DWORD>(base + 0x0AC261);
    g_tmMaskHeatQueryNext = reinterpret_cast<DWORD>(base + 0x072EB3);
    g_tmMaskHudNext = reinterpret_cast<DWORD>(base + 0x07B96C);
    g_tmMaskAiNext = reinterpret_cast<DWORD>(base + 0x0A7CBA);
    g_tmMaskScriptNext = reinterpret_cast<DWORD>(base + 0x0AC12C);
    g_tmMaskTickNext = reinterpret_cast<DWORD>(base + 0x0B75A9);
    g_tmMaskBreakOwnerNext = reinterpret_cast<DWORD>(base + 0x0C7F35);
    g_tmMaskBreakWriteNext = reinterpret_cast<DWORD>(base + 0x0C80A0);
    g_tmMaskGainNext = reinterpret_cast<DWORD>(base + 0x0CF569);
    g_tmMaskOwnerNext = reinterpret_cast<DWORD>(base + 0x0B6FEB);
    g_tmMaskActivateNext = reinterpret_cast<DWORD>(base + 0x0B714A);
    g_tmMaskSetStateNext = reinterpret_cast<DWORD>(base + 0x0B739D);
    g_tmMaskGetStateNext = reinterpret_cast<DWORD>(base + 0x0B74EA);
    g_tmMaskSparkNext = reinterpret_cast<DWORD>(base + 0x0BBB53);
    g_tmMaskCanActivateNext = reinterpret_cast<DWORD>(base + 0x0BBD66);
    g_tmMaskCanHeatNext = reinterpret_cast<DWORD>(base + 0x0BBDC9);
    g_tmMaskAltSparkNext = reinterpret_cast<DWORD>(base + 0x0BC2E0);
    g_tmMaskCanSpendNext = reinterpret_cast<DWORD>(base + 0x0BE16A);
    g_tmMaskQueueSpendNext = reinterpret_cast<DWORD>(base + 0x0BE1EA);
    g_tmMaskCommitSpendNext = reinterpret_cast<DWORD>(base + 0x0BE2BC);
    g_tmMaskBreakStateNext = reinterpret_cast<DWORD>(base + 0x0BE482);
    g_tmMaskMultiplierNext = reinterpret_cast<DWORD>(base + 0x0BE4DA);
    g_tmMaskBreakLockNext = reinterpret_cast<DWORD>(base + 0x0BE52A);
    g_tmMaskSetBreakNext = reinterpret_cast<DWORD>(base + 0x0BE57D);
    g_tmMaskFullChargeNext = reinterpret_cast<DWORD>(base + 0x0BEC75);
    g_tmMaskLastArcNext = reinterpret_cast<DWORD>(base + 0x0BF572);
    g_tmScriptOwnerNext = reinterpret_cast<DWORD>(base + 0x0B4859);
    g_tmScriptSideNext = reinterpret_cast<DWORD>(base + 0x0B5549);
    g_tmLocalHeatNext = reinterpret_cast<DWORD>(base + 0x0C2143);
    g_tmMoonNext = reinterpret_cast<DWORD>(base + 0x073491);
    g_tmCssInputNext = reinterpret_cast<DWORD>(base + 0x07F215);
    g_tmPadStatusNext = reinterpret_cast<DWORD>(base + 0x06845A);
    g_tmXInputNext = reinterpret_cast<DWORD>(base + 0x06802C);
    g_tmKoHitNext = reinterpret_cast<DWORD>(base + 0x0C9E20);
    g_tmKoScriptNext = reinterpret_cast<DWORD>(base + 0x0B3D90);
    g_tmRevivalNext = reinterpret_cast<DWORD>(base + 0x0C282F);
    g_tmFaceNext = reinterpret_cast<DWORD>(base + 0x0C5A42);
    g_tmUpdateNext = reinterpret_cast<DWORD>(base + 0x0C5B0A);
    g_tmActionNext = reinterpret_cast<DWORD>(base + 0x0C64AC);
    g_tmHitSideNext = reinterpret_cast<DWORD>(base + 0x0C7772);
    g_tmThrowSideNext = reinterpret_cast<DWORD>(base + 0x0C7BF9);
    g_tmEffectALoop = reinterpret_cast<DWORD>(base + 0x0AB770);
    g_tmEffectAStock = reinterpret_cast<DWORD>(base + 0x0AB792);
    g_tmEffectADrop = reinterpret_cast<DWORD>(base + 0x0AB7AB);
    g_tmEffectBLoop = reinterpret_cast<DWORD>(base + 0x0ABBD0);
    g_tmEffectBStock = reinterpret_cast<DWORD>(base + 0x0ABBF1);
    g_tmEffectBDrop = reinterpret_cast<DWORD>(base + 0x0ABC18);
    g_tmEffectCLoop = reinterpret_cast<DWORD>(base + 0x0ABC43);
    g_tmEffectCStock = reinterpret_cast<DWORD>(base + 0x0ABC65);
    g_tmEffectCDrop = reinterpret_cast<DWORD>(base + 0x0ABD7E);
    g_tmImpactLoop = reinterpret_cast<DWORD>(base + 0x0C9A51);
    g_tmImpactStock = reinterpret_cast<DWORD>(base + 0x0C9A72);
    g_tmImpactDrop = reinterpret_cast<DWORD>(base + 0x0C9A9D);
    g_tmVisualLoop = reinterpret_cast<DWORD>(base + 0x0AC068);
    g_tmVisualDrop = reinterpret_cast<DWORD>(base + 0x0AC07C);
    g_tmVisualALoop = reinterpret_cast<DWORD>(base + 0x0ACF67);
    g_tmVisualAStock = reinterpret_cast<DWORD>(base + 0x0ACF88);
    g_tmVisualADrop = reinterpret_cast<DWORD>(base + 0x0ACF7B);
    g_tmVisualBLoop = reinterpret_cast<DWORD>(base + 0x0AD0B7);
    g_tmVisualBStock = reinterpret_cast<DWORD>(base + 0x0AD0D8);
    g_tmVisualBDrop = reinterpret_cast<DWORD>(base + 0x0AD0CB);
    g_tmVisualCLoop = reinterpret_cast<DWORD>(base + 0x0AD660);
    g_tmVisualCStock = reinterpret_cast<DWORD>(base + 0x0AD681);
    g_tmVisualCDrop = reinterpret_cast<DWORD>(base + 0x0AD674);
    g_tmVisualDLoop = reinterpret_cast<DWORD>(base + 0x0AD6D0);
    g_tmVisualDStock = reinterpret_cast<DWORD>(base + 0x0AD6F1);
    g_tmVisualDDrop = reinterpret_cast<DWORD>(base + 0x0AD6E4);
    g_tmVisualELoop = reinterpret_cast<DWORD>(base + 0x0AD767);
    g_tmVisualEStock = reinterpret_cast<DWORD>(base + 0x0AD788);
    g_tmVisualEDrop = reinterpret_cast<DWORD>(base + 0x0AD77B);
    g_tmVisualFLoop = reinterpret_cast<DWORD>(base + 0x0AEA28);
    g_tmVisualFStock = reinterpret_cast<DWORD>(base + 0x0AEA49);
    g_tmVisualFDrop = reinterpret_cast<DWORD>(base + 0x0AEA3C);
    installCalls(base, kTeamMenuHintCalls, teamMenuHintHook);
    installCalls(base, kTeamVsDrawCalls, teamVsDrawHook);
    installCalls(base, kTeamHeatTimerCalls, teamHeatTimerHook);
    installCalls(base, kTeamPollCalls, teamPollHook);
    installCalls(base, kTeamInputFrameCalls, teamInputFrameHook);
    installCalls(base, kTeamPauseCalls, teamPauseHook);
    installCalls(base, kTeamPushboxCalls, teamPushboxHook);
    installCalls(base, kTeamCameraCalls, teamCameraHook);
    installCalls(base, kTeamScriptCalls, teamScriptHook);
    installCalls(base, kTeamTargetCalls, teamTargetHook);
    installCalls(base, kTeamCommandTargetCalls, teamCommandTargetHook);
    installCalls(base, kTeamDisposeCalls, teamDisposeHook);
    installCalls(base, kTeamVsPostInitCalls, teamVsPostInitHook);
    hooks.push_back(jump(kTeamMaskHeatQuerySite, sizeof(kStockTeamMaskHeatQuery), teamMaskHeatQueryHook));
    hooks.push_back(jump(kTeamMaskHudSite, sizeof(kStockTeamMaskHud), teamMaskHudHook));
    hooks.push_back(jump(kTeamMaskAiSite, sizeof(kStockTeamMaskAi), teamMaskAiHook));
    hooks.push_back(jump(kTeamMaskScriptSite, sizeof(kStockTeamMaskScript), teamMaskScriptHook));
    hooks.push_back(jump(kTeamMaskTickSite, sizeof(kStockTeamMaskTick), teamMaskTickHook));
    hooks.push_back(jump(kTeamMaskBreakOwnerSite, sizeof(kStockTeamMaskBreakOwner), teamMaskBreakOwnerHook));
    hooks.push_back(jump(kTeamMaskBreakWriteSite, sizeof(kStockTeamMaskBreakWrite), teamMaskBreakWriteHook));
    hooks.push_back(jump(kTeamMaskGainSite, sizeof(kStockTeamMaskGain), teamMaskGainHook));
    hooks.push_back(jump(kTeamMaskOwnerSite, sizeof(kStockTeamMaskOwner), teamMaskOwnerHook));
    hooks.push_back(jump(kTeamMaskActivateSite, sizeof(kStockTeamMaskActivate), teamMaskActivateHook));
    hooks.push_back(jump(kTeamMaskSetStateSite, sizeof(kStockTeamMaskSetState), teamMaskSetStateHook));
    hooks.push_back(jump(kTeamMaskGetStateSite, sizeof(kStockTeamMaskGetState), teamMaskGetStateHook));
    hooks.push_back(jump(kTeamMaskSparkSite, sizeof(kStockTeamMaskSpark), teamMaskSparkHook));
    hooks.push_back(jump(kTeamMaskCanActivateSite, sizeof(kStockTeamMaskCanActivate), teamMaskCanActivateHook));
    hooks.push_back(jump(kTeamMaskCanHeatSite, sizeof(kStockTeamMaskCanHeat), teamMaskCanHeatHook));
    hooks.push_back(jump(kTeamMaskAltSparkSite, sizeof(kStockTeamMaskAltSpark), teamMaskAltSparkHook));
    hooks.push_back(jump(kTeamMaskCanSpendSite, sizeof(kStockTeamMaskCanSpend), teamMaskCanSpendHook));
    hooks.push_back(jump(kTeamMaskQueueSpendSite, sizeof(kStockTeamMaskQueueSpend), teamMaskQueueSpendHook));
    hooks.push_back(jump(kTeamMaskCommitSpendSite, sizeof(kStockTeamMaskCommitSpend), teamMaskCommitSpendHook));
    hooks.push_back(jump(kTeamMaskBreakStateSite, sizeof(kStockTeamMaskBreakState), teamMaskBreakStateHook));
    hooks.push_back(jump(kTeamMaskMultiplierSite, sizeof(kStockTeamMaskMultiplier), teamMaskMultiplierHook));
    hooks.push_back(jump(kTeamMaskBreakLockSite, sizeof(kStockTeamMaskBreakLock), teamMaskBreakLockHook));
    hooks.push_back(jump(kTeamMaskSetBreakSite, sizeof(kStockTeamMaskSetBreak), teamMaskSetBreakHook));
    hooks.push_back(jump(kTeamMaskFullChargeSite, sizeof(kStockTeamMaskFullCharge), teamMaskFullChargeHook));
    hooks.push_back(jump(kTeamMaskLastArcSite, sizeof(kStockTeamMaskLastArc), teamMaskLastArcHook));
    hooks.push_back(jump(kTeamScriptOwnerSite, sizeof(kStockTeamScriptOwner), teamScriptOwnerHook));
    hooks.push_back(jump(kTeamScriptSideSite, sizeof(kStockTeamScriptSide), teamScriptSideHook));
    hooks.push_back(jump(kTeamLocalHeatSite, sizeof(kStockTeamLocalHeat), teamLocalHeatHook));
    hooks.push_back(jump(kTeamMoonSite, sizeof(kStockTeamMoon), teamMoonHook));
    hooks.push_back(jump(kTeamCssInputSite, sizeof(kStockTeamCssInput), teamCssInputHook));
    hooks.push_back(jump(kTeamPadStatusSite, sizeof(kStockTeamPadStatus), teamPadStatusHook));
    hooks.push_back(jump(kTeamPadMapSite, sizeof(kStockTeamPadMap), teamMapPadsHook));
    hooks.push_back(jump(kTeamXInputSite, sizeof(kStockTeamXInput), teamXInputHook));
    hooks.push_back(jump(kTeamKoHitSite, sizeof(kStockTeamKoHit), teamKoHitHook));
    hooks.push_back(jump(kTeamKoScriptSite, sizeof(kStockTeamKoScript), teamKoScriptHook));
    hooks.push_back(jump(kTeamRevivalSite, sizeof(kStockTeamRevival), teamRevivalHook));
    hooks.push_back(jump(kTeamFaceSite, sizeof(kStockTeamFace), teamFaceHook));
    hooks.push_back(jump(kTeamUpdateSite, sizeof(kStockTeamUpdate), teamUpdateHook));
    hooks.push_back(jump(kTeamActionSite, sizeof(kStockTeamAction), teamActionHook));
    hooks.push_back(jump(kTeamHitSideSite, sizeof(kStockTeamHitSide), teamHitSideHook));
    hooks.push_back(jump(kTeamThrowSideSite, sizeof(kStockTeamThrowSide), teamThrowSideHook));
    hooks.push_back(jump(kTeamEffectASite, sizeof(kStockTeamEffectA), teamEffectAHook));
    hooks.push_back(jump(kTeamEffectBSite, sizeof(kStockTeamEffectB), teamEffectBHook));
    hooks.push_back(jump(kTeamEffectCSite, sizeof(kStockTeamEffectC), teamEffectCHook));
    hooks.push_back(jump(kTeamImpactSite, sizeof(kStockTeamImpact), teamImpactHook));
    hooks.push_back(jump(kTeamVisualSite, sizeof(kStockTeamVisual), teamVisualHook));
    hooks.push_back(jump(kTeamVisualASite, sizeof(kStockTeamVisualA), teamVisualAHook));
    hooks.push_back(jump(kTeamVisualBSite, sizeof(kStockTeamVisualB), teamVisualBHook));
    hooks.push_back(jump(kTeamVisualCSite, sizeof(kStockTeamVisualC), teamVisualCHook));
    hooks.push_back(jump(kTeamVisualDSite, sizeof(kStockTeamVisualD), teamVisualDHook));
    hooks.push_back(jump(kTeamVisualESite, sizeof(kStockTeamVisualE), teamVisualEHook));
    hooks.push_back(jump(kTeamVisualFSite, sizeof(kStockTeamVisualF), teamVisualFHook));
    installCalls(base, kTeamRingCalls, teamRingHook);
    installCalls(base, kTeamCssSubmitCalls, teamCssSubmitHook);
    installCalls(base, kTeamRngCalls, teamRngAppendHook);
    installCalls(base, kTeamRecorderCalls, teamRecorderResetHook);
    installCalls(base, kTeamResizeCalls, teamResizeRoundsHook);
    installCalls(base, kTeamReaderCalls, teamReaderCloseHook);
    installCalls(base, kTeamFilerCalls, teamFilerRescanHook);
    installCalls(base, kTeamLockedTextureCalls, teamLockedTextureHook);
    hooks.push_back(jump(kTeamAcquirePadSite, sizeof(kStockTeamAcquirePad), teamAcquirePadHook));
    hooks.push_back(jump(kTeamAcquireKeyboardSite, sizeof(kStockTeamAcquireKeyboard), teamAcquireKeyboardHook));
    hooks.push_back(jump(kTeamAcquireMouseSite, sizeof(kStockTeamAcquireMouse), teamAcquireMouseHook));
    hooks.push_back(jump(kTeamVisualChargeSite, sizeof(kStockTeamVisualCharge), teamVisualChargeHook));
    hooks.push_back(jump(kTeamTextureShellSite, sizeof(kStockTeamTextureShell), teamTextureShellHook));
    hooks.push_back(jump(kTeamTextureInnerSite, sizeof(kStockTeamTextureInner), teamTextureInnerHook));
    hooks.push_back(jump(kTeamHeaderTextureSite, sizeof(kStockTeamHeaderTexture), teamHeaderTextureHook));
    hooks.push_back(jump(kTeamDetailTextureSite, sizeof(kStockTeamDetailTexture), teamDetailTextureHook));
    hooks.push_back(jump(kTeamRowTextureSite, sizeof(kStockTeamRowTexture), teamRowTextureHook));
    hooks.push_back(jump(kTeamReplaySeekSite, sizeof(kStockTeamReplaySeek), teamReplaySeekHook));

    g_teamOutlineEnabled = g_teamOutlineEnabled && team_outline::registerOutlineHooks(base, hooks,
        [](DWORD site, DWORD target, auto proc) { return i18n::call(site, target, proc); },
        teamOutlineBattleGate);
}
