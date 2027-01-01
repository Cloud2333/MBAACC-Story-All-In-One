#pragma once
// Arcade battle handoff parameters and match-outcome observer for VN encounters.

#include <cstdint>
#include <optional>

namespace vn_ingame {

enum class BattleResult { Win, Loss, Interrupted };

struct BattlePreset {
    unsigned player = 0, opponent = 0;
    unsigned stage = 0, music = 0;
    unsigned roundsToWin = 0;
    unsigned permanentMax[2]{};

    unsigned permanentMaxPorts(unsigned playerPort) const {
        if (playerPort > 1) return 0;
        return (permanentMax[0] << playerPort) | (permanentMax[1] << (1 - playerPort));
    }
};

inline void setArcadeBattleParameters(std::uint32_t* fighters, std::uint32_t* route,
                                      unsigned side, const BattlePreset& preset, unsigned fighterOption) {
    // The arcade loader consumes one 0x24-byte stage record from the human side's route.
    route[0] = 0;
    route[1] = 1;
    auto* stage = route + 3;
    for (unsigned field = 0; field < 9; ++field) stage[field] = 0;
    stage[0] = preset.opponent;
    stage[1] = 0xFF;
    stage[4] = preset.stage;
    stage[5] = preset.music;

    for (unsigned port = 0; port < 2; ++port) {
        auto* player = fighters + port * 11;
        for (unsigned field = 0; field < 11; ++field) player[field] = 0;
        player[0] = port != side; // CPU flag.
        player[2] = port == side ? preset.player : preset.opponent;
        player[4] = port;
        player[7] = 100;
        player[8] = fighterOption;
    }
}

// Capture the final result before the host returns to the novel.
class BattleHandoff {
public:
    void begin(unsigned playerSide) {
        side_ = playerSide;
        active_ = true;
        fought_ = results_ = false;
        outcome_ = BattleResult::Interrupted;
    }

    bool active() const { return active_; }

    void recordResult(unsigned winner) {
        if (!active_ || results_) return;
        results_ = true;
        if (winner < 2) outcome_ = winner == side_ ? BattleResult::Win : BattleResult::Loss;
    }

    std::optional<BattleResult> observe(unsigned screen, unsigned winner) {
        if (!active_) return {};
        if (screen == 1) fought_ = true;
        if (screen == 5 && fought_) recordResult(winner);
        if ((results_ && screen != 5) || screen == 2 || screen == 25 || screen == 100 ||
            (fought_ && screen == 20)) {
            active_ = false;
            return outcome_;
        }
        return {};
    }

private:
    unsigned side_ = 0;
    bool active_ = false, fought_ = false, results_ = false;
    BattleResult outcome_ = BattleResult::Interrupted;
};

} // namespace vn_ingame
