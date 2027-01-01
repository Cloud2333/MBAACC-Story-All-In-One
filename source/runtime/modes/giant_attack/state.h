#pragma once
// Giant Attack 666 mode constants, battle track pool, and phase/player types.
#include <array>
#include <cstdint>

namespace giant_attack {

// XNECHAOS_TABLE.TXT, all four final rows. BP 71 in XNECHAOS09 is dialogue.
// common/base/bg/bglist.ini [Bg_033]=bg33, bgm/bgm.txt [BGM_033]=bgmme33.
constexpr uint32_t kBoss = 27, kStage = 33, kCpuMoon = 0;

// One slot per recording from Survival's stage mappings and the base BGM table.
// 48/49/52/57/68 reuse 16/9/37/43/15. Slot 69 is the separate MBAC version of 28.
constexpr std::array<uint8_t, 56> kBattleTracks = {
     1,  2,  3,  4,  5,  6,  7,  8,  9, 10,
    11, 12, 13, 14, 15, 16, 17, 18, 19, 20,
    21, 22, 23, 24, 25, 26, 27, 28, 29, 30,
    31, 32, 33, 34, 35, 36, 37, 38, 39, 40,
    41, 42, 43, 44, 45, 46, 47, 50, 51, 53,
    54, 55, 56, 58, 59, 69,
};

constexpr uint32_t kTimerSpeed = 3, kDifficulty = 2;
constexpr int kLife = 11400;
enum class Phase { Idle, Css, Loading, Fighting, Result, Ranking };

struct Player {
    uint32_t cid{}, moon{}, color{};
};
} // namespace giant_attack
