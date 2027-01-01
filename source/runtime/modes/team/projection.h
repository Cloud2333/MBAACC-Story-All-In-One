#pragma once
// Native host memory accessors and TeamHostBackup snapshot/restore for TEAM BATTLE.
#include "sites.h"
#include "config.h"
#include "replay.h"
#include "hud.h"
#include "outline.h"

inline namespace mbaacc {
// All TEAM addresses below are RVAs. The original two-side selector and four
// physical bodies are shared with TAG, but none of its session or meter state is.
template <class T = DWORD> inline T& teamAt(BYTE* p, DWORD off) noexcept {
    return mbaa::ref<T>(p, off);
}

struct TeamPadMap {
    int device;
    char name[256];
    int val[24];
};

static_assert(sizeof(TeamPadMap) == 0x164);

inline TeamPadMap* teamPads() noexcept {
    return reinterpret_cast<TeamPadMap*>(gameImage + mbaa::rva::input::kProfiles);
}

struct TeamHostBackup {
    bool valid = false;
    DWORD timer{}, wins{}, difficulty{}, damage{}, sudden{}, mode{}, replay{}, training{};
    DWORD autoCpu{}, replayPort{}, stage{}, cursor[2]{}, teamInfo[2][4]{}, slots[4][11]{};
    DWORD playerReady[2]{}, pauseOwner{}, inputMode{}, replayHeader[13]{}, recordingEnabled{};
    BYTE cameraMask[4]{};
    BYTE side{}, offline{}, special{}, stageByte{};
    TeamPadMap extra[2]{};

    void save() noexcept {
        if (valid) {
            return;
        }
        timer = gameRef(0x1C9C64);
        wins = gameRef(0x1BEF6C);
        difficulty = gameRef(0x1CA980);
        damage = gameRef(0x1C5148);
        sudden = gameRef(0x1C9C78);
        mode = gameRef(mbaa::rva::battle::kMode);
        replay = gameRef(mbaa::rva::battle::kRecording);
        training = gameRef(0x3E9B90);
        autoCpu = gameRef(0x1BF840);
        replayPort = gameRef(0x3E9C54);
        recordingEnabled = gameRef(0x3E9C40);
        playerReady[0] = gameRef(0x3B4508);
        playerReady[1] = gameRef(0x3B4524);
        pauseOwner = gameRef(0x1CB658);
        inputMode = gameRef(0x1BF844);
        memcpy(replayHeader, gameImage + 0x3E9BC8, sizeof(replayHeader));
        memcpy(cameraMask, gameImage + 0x1BEFFC, sizeof(cameraMask));
        stage = gameRef(0x3B6228);
        stageByte = gameImage[0x1CB64A];
        side = gameImage[0x1C9C97];
        offline = gameImage[0x1C444E];
        special = gameImage[0x1BB6A3];
        memcpy(extra, teamPads() + 2, sizeof(extra));
        memcpy(slots, tagSlotCfg(0), sizeof(slots));
        for (unsigned t = 0; t != 2; ++t) {
            memcpy(teamInfo[t], tagTeamInfo(t), sizeof(teamInfo[t]));
            cursor[t] = gameRef(0x3B44B0 + t * 4);
        }
        valid = true;
    }

    void restoreRules() const noexcept {
        if (!valid) {
            return;
        }
        gameRef(0x1C9C64) = timer;
        gameRef(0x1BEF6C) = wins;
        gameRef(0x1CA980) = difficulty;
        gameRef(0x1C5148) = damage;
        gameRef(0x1C9C78) = sudden;
        // Even an aborted load or an inherited stale 110% maximum must exit at stock HP.
        gameRef(0x1C5108) = team::kStockBaseHp;
    }

    void restore() noexcept {
        if (!valid) {
            return;
        }
        restoreRules();
        gameRef(mbaa::rva::battle::kMode) = mode;
        gameRef(mbaa::rva::battle::kRecording) = replay;
        gameRef(0x3E9B90) = training;
        gameRef(0x1BF840) = autoCpu;
        gameRef(0x3E9C54) = replayPort;
        gameRef(0x3E9C40) = recordingEnabled;
        gameRef(0x3B4508) = playerReady[0];
        gameRef(0x3B4524) = playerReady[1];
        gameRef(0x1CB658) = pauseOwner;
        gameRef(0x1BF844) = inputMode;
        memcpy(gameImage + 0x3E9BC8, replayHeader, sizeof(replayHeader));
        memcpy(gameImage + 0x1BEFFC, cameraMask, sizeof(cameraMask));
        gameRef(0x3B6228) = stage;
        gameImage[0x1CB64A] = stageByte;
        gameImage[0x1C9C97] = side;
        gameImage[0x1C444E] = offline;
        gameImage[0x1BB6A3] = special;
        memcpy(teamPads() + 2, extra, sizeof(extra));
        memcpy(tagSlotCfg(0), slots, sizeof(slots));
        for (unsigned t = 0; t != 2; ++t) {
            memcpy(tagTeamInfo(t), teamInfo[t], sizeof(teamInfo[t]));
            gameRef(0x3B44B0 + t * 4) = cursor[t];
        }
        valid = false;
    }
};
} // namespace mbaacc
