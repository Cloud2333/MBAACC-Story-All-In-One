#pragma once
#include "../../platform/process.h"

namespace giant_attack {
// 0CA7C6 skips the reaction animation for a living GiantFlag 1. As a
// result 0CAE9B skips 0CB090 and 0CEEA0 closes the native combo on the
// same frame. Keeping that combo open would change 0CFEA6 damage scaling.
// Join the closed records for the result only, using the reaction duration
// that the hit resolver picked before the animation was skipped.
struct ResultCombo {
    DWORD hits{}, damage{}, bestHits{}, bestDamage{};
    int remaining{}, pending{};
    bool held{};

    // 0CB139..172, first vector step in data/vector.txt. Air reactions
    // use a negative duration until landing. A grounded giant never lands,
    // so use the actual untech time calculated by 0C91A0 for that hit.
    static int duration(unsigned id, int untech) noexcept {
        if (!gameImage) {
            return 0;
        }
        const auto* table = gameRef<const DWORD*>(0x3E9C74);
        if (!table || !table[1] || id >= table[3] || (!table[0] && table[2] < 0x44u)) {
            return 0;
        }
        const auto* rows = reinterpret_cast<const BYTE*>(table[1]);
        const auto* row =
            table[0] ? reinterpret_cast<const BYTE* const*>(rows)[id] : rows + id * table[2];
        if (!row || !*reinterpret_cast<const int*>(row + 0x38)) {
            return 0;
        }
        const int frames = *reinterpret_cast<const int*>(row + 0x40);
        return frames < 0 ? (std::max)(0, untech) : frames;
    }

    void observe(const BYTE* stats, bool closed, bool advanced) noexcept {
        // 0CF2F4 selects one of eight 2Ch records. Both damage paths
        // have updated it by now. The score callback only sees raw power.
        const unsigned index = stats[0xA1];
        if (index >= 8) {
            return;
        }
        const BYTE* record = stats + 0xA4 + index * 0x2C;
        const int count = *reinterpret_cast<const short*>(record);
        const int scaled = *reinterpret_cast<const int*>(record + 4);
        // 0B8A43 releases positive hitstun at one remaining tick. A
        // native hold (e.g. a throw) can outlast the preceding reaction.
        if (advanced && remaining > 0 && --remaining <= 1) {
            remaining = 0;
            if (!held) {
                hits = damage = 0;
            }
        }
        held = !closed;
        if (pending > 0 && count > 0) {
            remaining = pending;
        }
        pending = 0;
        // A held native entry is cumulative. Add it to the prefix just
        // once, on the frame 0CF3D8 is about to clear or rotate it.
        const DWORD totalHits = hits + (std::max)(0, count);
        const DWORD totalDamage = damage + (std::max)(0, scaled);
        bestHits = (std::max)(bestHits, totalHits);
        bestDamage = (std::max)(bestDamage, totalDamage);
        if (closed) {
            hits = remaining ? totalHits : 0;
            damage = remaining ? totalDamage : 0;
        }
    }
};
} // namespace giant_attack
