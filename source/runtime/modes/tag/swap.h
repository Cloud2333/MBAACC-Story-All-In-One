#pragma once
// Tag swap state machine, giant-boss entry clamping, offscreen parking, summon cleanup, and bench ticks.
#include "input.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Pushbox Geometry, Entry Clamping & Offscreen Parking
// ---------------------------------------------------------------------------

struct TagPushSpan {
    int left, right;
};

// 0C6D26 takes the first box and 0701A0 mirrors it, doubles group 0,
// then converts the coordinates to signed stage units. A pose without a
// pushbox (notably PAT 991) must never be sized from its rendered sprite.
inline TagPushSpan tagPushSpan(const BYTE* body) noexcept {
    const auto* pose = i18n::readUnaligned<const BYTE*>(body + 0x31C);
    if (!pose || !pose[0x42]) {
        return {};
    }
    const auto* boxes = i18n::readUnaligned<const BYTE*>(pose + 0x4C);
    const auto* box = boxes ? i18n::readUnaligned<const BYTE*>(boxes) : nullptr;
    if (!box) {
        return {};
    }
    const int scale = (i18n::readUnaligned<WORD>(pose) == 0 ? 256 : 128) * (body[0x310] ? -1 : 1);
    const int a = i18n::readUnaligned<int16_t>(box) * scale;
    const int b = i18n::readUnaligned<int16_t>(box + 4) * scale;
    return {(std::min)(a, b), (std::max)(a, b)};
}

inline int tagGiantEntryX(int x, int lo, int hi, const BYTE* body, const BYTE* other) noexcept {
    const auto span = tagPushSpan(body);
    const int left = lo - (std::min)(span.left, 0);
    const int right = hi - (std::max)(span.right, 0);
    if (left < right) {
        lo = left;
        hi = right;
    }
    x = std::clamp(x, lo, hi);
    if (!other || other[0x174] || other[0x1B2] || tagInThrow(other)) {
        return x;
    }
    const auto enemy = tagPushSpan(other);
    const int ox = std::clamp(i18n::readUnaligned<int>(other + 0x104), -0x10000, 0x10000);
    // Even a frame with no pushbox needs distinct origins for auto-facing.
    const int before = ox + (std::min)(-0x100, enemy.left - span.right);
    const int after = ox + (std::max)(0x100, enemy.right - span.left);
    if (x <= before || x >= after) {
        return x;
    }
    // Prefer the native entrance side. At a crowded wall use the opposite
    // edge only when the current side has no room to separate the fighters.
    if (!body[0x310] && before >= lo) {
        return (std::min)(before, hi);
    }
    if (after <= hi) {
        return (std::max)(after, lo);
    }
    if (before >= lo) {
        return (std::min)(before, hi);
    }
    return before - lo >= hi - after ? lo : hi;
}

inline void tagClampEntry(BYTE* body) noexcept {
    if (tagInThrow(body)) {
        return;
    }
    const auto edge = reinterpret_cast<int32_t(__fastcall*)(int)>(gameImage + 0x0A2770);
    int lo = (std::max)(-0x10000, edge(0));
    int hi = (std::min)(0x10000, edge(1));
    if (lo > hi) {
        lo = -0x10000;
        hi = 0x10000;
    }
    auto& x = *reinterpret_cast<int32_t*>(body + 0x104);
    const auto enemy = tagTeamInfo(body[0x2F0] ^ 1u)[0] & 3u;
    const auto* other = tagFighterSlot(enemy)[0] ? tagFighterBody(enemy) : nullptr;
    x = tag::isGiantBossChar(body[1]) || (other && tag::isGiantBossChar(other[1]))
            ? tagGiantEntryX(x, lo, hi, body, other)
            : std::clamp(x, lo, hi);
    *reinterpret_cast<int32_t*>(body + 0x110) = x;
    *reinterpret_cast<int32_t*>(body + 0x114) = i18n::readUnaligned<int32_t>(body + 0x108);
}

inline void tagParkOffscreen(BYTE* body) noexcept {
    if (!body || !body[-4] || body[0x1B2] || tagInThrow(body)) {
        return;
    }
    // Keep LIVING benched partners well outside the visible stage (native -0x10000 is visible at left corner!).
    body[0x16E] = 0u;
    body[0x174] = 1u;
    body[0x176] = 0u; // Clash checks at 0x0C737E/0x0C7486 ignore +174.
    *reinterpret_cast<uint16_t*>(body + 0x181) = 0x0202u;
    *reinterpret_cast<int32_t*>(body + 0x104) = -0x20000;
    *reinterpret_cast<int32_t*>(body + 0x110) = -0x20000;
    *reinterpret_cast<int32_t*>(body + 0x108) = 0;
    *reinterpret_cast<int32_t*>(body + 0x114) = 0;
    // Clear retreat motion only while parked, before 0x0BD442 starts the entry PAT.
    std::memset(body + 0x118, 0, 0x0E); // speeds, acceleration and limit (0x0B982E/0x0B9AA9)
    std::memset(body + 0x128, 0, 0x16); // queued impulses and inertia (0x0B9544..0x0B96BF)
    *reinterpret_cast<uint16_t*>(body + 0x140) = 0; // PAT-change impulse (0x0B9380)
    *reinterpret_cast<uint16_t*>(body + 0x142) = 0; // X/Y modulation (0x0B9848/0x0B9950)
    *reinterpret_cast<uint16_t*>(body + 0x14A) = 0;
    if (*reinterpret_cast<const int32_t*>(body + 0x0C) != 0 &&
        *reinterpret_cast<const int16_t*>(body + 0x30A) < 1000) {
        *reinterpret_cast<DWORD*>(body + 0x308) = 0x03E80000u;
        body[0x1F5] = 0u;
    }
}

// ---------------------------------------------------------------------------
// Pending-Swap Cancellation, Heat Tracking & Summon Cleanup
// ---------------------------------------------------------------------------

inline bool tagShouldCancelPendingSwap(uint32_t side, const BYTE* active, const BYTE* partner,
                                       const tag::TeamMeterBank& bank, bool sdOn) noexcept {
    return tagRoundNotActive() || !tagPairReady(active, partner) || partner[0x1B2] != 0u ||
           tagThrowBlocksSwap(side, active, partner) ||
           (active[0x1B2] != 0u ? (sdOn || !bank.forcedKoTagArmed)
                                : (active[0x177] != 0u || active[0x1AC] != 0u));
}

inline void tagCancelPendingSwap(DWORD* team, BYTE* partner, tag::TeamMeterBank& bank) noexcept {
    team[1] = 0u;
    team[2] = 0u;
    bank.pendingSwapTicks = 0;
    bank.c8WatchTicks = 0;
    tagParkOffscreen(partner);
}

inline void tagKeepFallenBodyOnStage(BYTE* body) noexcept {
    if (tagInThrow(body)) {
        return;
    }
    // Leave Y, velocity and landing PAT to 0x0B9790/0x0B8D30 even after a timeout swap.
    body[0x174] = 1u;
    body[0x176] = 0u;
    *reinterpret_cast<uint16_t*>(body + 0x181) = 0x0202u;
    auto& x = *reinterpret_cast<int32_t*>(body + 0x104);
    x = std::clamp(x, -0x10000, 0x10000);
    *reinterpret_cast<int32_t*>(body + 0x110) = x;
}

inline void observeTagHeat(tag::TeamMeterBank& bank, uint32_t moon, BYTE state) noexcept {
    if (state != 1u && state != 3u) {
        bank.heatInstantHealUsed = false;
    } else if (moon == 1u && state != bank.lastCircuitState) {
        bank.heatInstantHealUsed = true;
    }
    bank.lastCircuitState = state;
}

void cleanupCasterSummons(const BYTE* caster, const BYTE* second = nullptr) noexcept {
    if (!caster && !second) {
        return;
    }
    const auto markDead = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0AA1F0);
    BYTE* effSlot = gameImage + 0x2E28F0; // g_Effects[1000], stride 0x33C
    for (int i = 0; i < 1000; ++i, effSlot += 0x33C) {
        if (!effSlot[0]) {
            continue;
        }
        BYTE* eff = effSlot + 4;
        const BYTE* owner = *reinterpret_cast<BYTE* const*>(eff + 0x2C8);
        if (!owner || (owner != caster && owner != second)) {
            continue;
        }
        if (owner[0x1B2]) {
            if (owner[1] == 27u) {
                const auto pat = i18n::readUnaligned<DWORD>(eff + 0x0C);
                if (pat == 109u || pat == 110u) {
                    continue; // finite G666 KO effects
                }
            }
            markDead(eff);
        } else if ((eff[0x22] & 0x04u) != 0u) {
            markDead(eff);
        }
    }
}

// ---------------------------------------------------------------------------
// Tag Swap Execution Hook
// ---------------------------------------------------------------------------

void __cdecl tagSwapHook() {
    if (g_teamCircuit) {
        return teamClearLinks();
    }
    if (!isTagBattleActive()) {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagSwapTarget)();
        return;
    }

    uint32_t prevActive[2]{};
    bool pending[2]{};
    bool override194[2]{};
    uint16_t saved194[2]{};
    tag::CircuitSnapshot prevSnap[2]{};
    uint32_t prevMoon[2]{};
    bool anyPostWork = false;

    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* team = tagTeamInfo(t);
        auto& bank = g_tag.session.meter[t];
        if (team[1] == 0u || team[1] == 0x65u) {
            bank.c8WatchTicks = 0;
            bank.retreatWatchTicks = 0;
            bank.pendingSwapTicks = 0;
            continue;
        }
        const bool sdOn = isTagSuddenDeathEnabled();
        const bool frozen = tagSuperFrozen();
        prevActive[t] = team[0] & 3u;
        const uint32_t partnerSlot = prevActive[t] ^ 2u;
        BYTE* oldBody = tagFighterBody(prevActive[t]);
        BYTE* partBody = tagFighterBody(partnerSlot);

        // A grab or KO can land after command dispatch. Cancel before the C8 watchdog
        // or native FF/100 commit (0x0BD600), including a live request predating KO.
        if (tagSwapPending(team[1]) &&
            tagShouldCancelPendingSwap(t, oldBody, partBody, bank, sdOn)) {
            tagCancelPendingSwap(team, partBody, bank);
        }

        // Team-level watchdogs (advance even if 0x0C5C3C skips inactive updates,
        // but pause during superflash freeze so cut-ins never prematurely trip them).
        if (team[1] == 0xC8u) {
            if (!frozen && ++bank.c8WatchTicks >= 30) {
                bank.c8WatchTicks = 0;
                if (!oldBody[0x1B2]) {
                    tagCancelPendingSwap(team, partBody, bank);
                } else if (!partBody[0x1B2] && tagPairReady(oldBody, partBody)) {
                    reinterpret_cast<void(__thiscall*)(void*)>(gameImage +
                                                               kTagInactiveTarget)(partBody);
                    if (team[1] == 0xFFu) {
                        tagClampEntry(partBody);
                    }
                }
            }
        } else {
            bank.c8WatchTicks = 0;
        }

        if (team[1] == 0x64u) {
            if (!frozen && !tagInThrow(partBody) &&
                ++bank.retreatWatchTicks >= tag::kRetreatFailsafeFrames) {
                team[1] = 0x65u;
                team[2] = 0u;
                bank.retreatWatchTicks = 0;
                if (!partBody[0x1B2]) {
                    tagParkOffscreen(partBody);
                } else {
                    tagKeepFallenBodyOnStage(partBody);
                }
            }
        } else {
            bank.retreatWatchTicks = 0;
        }

        // Bounded FE/FF resolution (eliminates permanent vector-99 -1 death-swap & live-swap deadlocks!).
        if (team[1] == 0xFEu) {
            team[1] = 0xFFu;
        }
        if (team[1] == 0xFFu) {
            if (!frozen) {
                ++bank.pendingSwapTicks;
                auto& w194 = *reinterpret_cast<uint16_t*>(oldBody + 0x194);
                const int32_t a1A8 = *reinterpret_cast<const int32_t*>(oldBody + 0x1A8);
                const bool nativeBlocked = (w194 == 0u && a1A8 != 0);

                if (!sdOn && oldBody[0x1B2] != 0u && team[3] != 0u &&
                    tagFighterSlot(partnerSlot)[0] && partBody[0x1B2] == 0u) {
                    // Death swap: vector 99 sets +1A8=-1 and +194=0 permanently -> bypass native block cleanly!
                    if (nativeBlocked) {
                        saved194[t] = w194;
                        w194 = 1u;
                        override194[t] = true;
                    }
                } else if (oldBody[0x1B2] == 0u) {
                    if (bank.pendingSwapTicks >= 20) {
                        // Uncommitted live swap stuck: abort & re-park partner.
                        tagCancelPendingSwap(team, partBody, bank);
                    } else if (nativeBlocked && bank.pendingSwapTicks >= 4) {
                        saved194[t] = w194;
                        w194 = 1u;
                        override194[t] = true;
                    }
                }
            }
        } else if (team[1] != 0x100u) {
            bank.pendingSwapTicks = 0;
        }

        pending[t] = (team[1] == 0xFFu || team[1] == 0x100u);
        if (override194[t] || pending[t]) {
            anyPostWork = true;
        }
        if (!pending[t]) {
            continue;
        }
        prevMoon[t] = tagBodyMoon(oldBody);
        prevSnap[t] = {*reinterpret_cast<const int32_t*>(oldBody + 0xDC),
                       *reinterpret_cast<const int32_t*>(oldBody + 0xE0), oldBody[0xE4],
                       *reinterpret_cast<const int16_t*>(oldBody + 0xEA)};
    }

    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagSwapTarget)();
    if (anyPostWork) {
        const auto clearReverseBeat =
            reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0B8080);
        const BYTE* outgoing[2]{};
        const auto clearCmd = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0C3FB0);
        for (uint32_t t = 0; t < 2u; ++t) {
            if (override194[t]) {
                *reinterpret_cast<uint16_t*>(tagFighterBody(prevActive[t]) + 0x194) = saved194[t];
            }
            if (!pending[t]) {
                continue;
            }
            const uint32_t newActive = tagTeamInfo(t)[0] & 3u;
            if (newActive == prevActive[t]) {
                continue;
            }

            BYTE* oldSlot = tagFighterSlot(prevActive[t]);
            BYTE* oldBody = oldSlot + 4;
            BYTE* newSlot = tagFighterSlot(newActive);
            BYTE* newBody = newSlot + 4;
            const uint32_t newMoon = tagBodyMoon(newBody);

            // 0. Guarantee incoming fighter stays strictly inside both stage walls & camera bounds.
            tagClampEntry(newBody);

            // 1. Apply AACC four-Moon shared-reserve & state conversion math!
            auto& bank = g_tag.session.meter[t];
            observeTagHeat(bank, prevMoon[t], prevSnap[t].circuitState);
            const auto nextSnap =
                tag::computeMoonTagTransfer(prevMoon[t], newMoon, prevSnap[t], bank);
            *reinterpret_cast<int32_t*>(newBody + 0xDC) = nextSnap.circuit;
            *reinterpret_cast<int32_t*>(newBody + 0xE0) = nextSnap.heatTimer;
            newBody[0xE4] = nextSnap.circuitState;
            *reinterpret_cast<int16_t*>(newBody + 0xEA) = nextSnap.heatMax;
            bank.lastCircuitState = nextSnap.circuitState;

            // 2. Transfer Circuit Break (+FC..100), 10% gain penalty (+D8), and circuit hold timers (+E8/+EC/+EE).
            memcpy(newBody + 0xFC, oldBody + 0xFC, 6);
            *reinterpret_cast<uint16_t*>(newBody + 0xD8) =
                *reinterpret_cast<const uint16_t*>(oldBody + 0xD8);
            *reinterpret_cast<uint16_t*>(newBody + 0xE8) =
                *reinterpret_cast<const uint16_t*>(oldBody + 0xE8);
            *reinterpret_cast<uint16_t*>(newBody + 0xEC) =
                *reinterpret_cast<const uint16_t*>(oldBody + 0xEC);
            *reinterpret_cast<uint16_t*>(newBody + 0xEE) =
                *reinterpret_cast<const uint16_t*>(oldBody + 0xEE);
            std::memset(oldBody + 0xFC, 0, 6);
            *reinterpret_cast<uint16_t*>(oldBody + 0xD8) = 0u;

            // 3. Clear F-Moon offscreen charge, ExGuard state, full Reverse Beat mask (0x0B8080), & command buffers.
            *reinterpret_cast<int32_t*>(oldBody + 0xA0) = 0;
            std::memset(oldSlot + 0x348, 0, 12);
            std::memset(newSlot + 0x348, 0, 12);
            clearReverseBeat(newBody);
            clearCmd(oldSlot + 0x3E8);
            clearCmd(newSlot + 0x3E8);

            // 4. Clean owner-follow summons (or all summons if outgoing is dead).
            //    Keep defeated fighters lying where they fell (untouchable, behind living fighters, stage-clamped)!
            outgoing[t] = oldBody;
            if (oldBody[0x1B2] != 0u) {
                tagKeepFallenBodyOnStage(oldBody);
            }

            // 5. Reset cooldown timer, confirm swap, and snap HUD bars to incoming fighter.
            tagTeamInfo(t)[2] = 0u;
            bank.lastActiveSlot = newActive;
            bank.forcedKoTagArmed = false;
            bank.forcedKoTagTimer = 0;
            bank.koSettledTicks = 0;
            bank.pendingSwapTicks = 0;
            bank.c8WatchTicks = 0;
            bank.retreatWatchTicks = 0;
            snapTagHudSlot(t);
        }
        // Simultaneous swaps share one scan of the 1,000 effect slots.
        if (outgoing[0] || outgoing[1]) {
            cleanupCasterSummons(outgoing[0], outgoing[1]);
            if (online().ownsBattle()) {
                auto& bridge = online().battle();
                for (unsigned slot = 0; slot < 4; ++slot) {
                    tagFighterBody(slot)[3] = BYTE(bridge.ports().slotPort[slot] < 0);
                }
                if (bridge.inStep()) {
                    bridge.afterTagSwap();
                }
            }
        }
    }
    // Always pump virtualF for CPU-controlled active fighters in online TAG so deliveredF_
    // stays synchronized across cooldown/stun/airborne frames and benched human tag-ins are
    // never dropped or gated by native CPU AI RNG.
    if (online().ownsBattle()) {
        auto& bridge = online().battle();
        if (bridge.inStep()) {
            for (unsigned t = 0; t < 2u; ++t) {
                BYTE* activeBody = tagFighterBody(tagTeamInfo(t)[0] & 3u);
                if (!activeBody || !activeBody[3]) {
                    continue;
                }
                DWORD buttons{}, released{};
                if (bridge.virtualF(t, buttons, released) && (buttons & 0x20u) &&
                    canFighterExecuteTagNow(activeBody)) {
                    tryCommitTagSwitch(activeBody);
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Retreat Wall & Inactive Bench Tick Hooks
// ---------------------------------------------------------------------------

int __fastcall tagRetreatWallHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagRetreatWallTarget)(body);
    }
    if (tag::isGiantBossChar(body[1])) {
        if (tagInThrow(body)) {
            return 0;
        }
        const auto edge = reinterpret_cast<int32_t(__fastcall*)(int)>(gameImage + 0x0A2770);
        const auto span = tagPushSpan(body);
        const int64_t x = i18n::readUnaligned<int>(body + 0x104);
        // 0A2770 insets the camera by 0x800. Test the trailing edge in
        // the retreat direction until native parking or the 65-tick limit.
        const bool clear = body[0x310] ? x + span.left >= int64_t(edge(1)) + 0x800
                                       : x + span.right <= int64_t(edge(0)) - 0x800;
        return clear || x <= -0x10000 || x >= 0x10000 ? 0x100 : 0;
    }
    const int64_t cam = *reinterpret_cast<const int32_t*>(gameImage + 0x1BC35C);
    const int64_t x = *reinterpret_cast<const int32_t*>(body + 0x104);
    return (x <= -0x10000 || x >= 0x10000 || x - cam > 0x9000 || cam - x > 0x9000) ? 0x100 : 0;
}

void __fastcall tagInactiveHook(BYTE* body, void*) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagInactiveTarget);
    if (!isTagBattleActive()) {
        orig(body);
        return;
    }
    if (!body || !tagPairReady(body, tagFighterBody(body[0] ^ 2u))) {
        return;
    }
    const uint32_t side = body[0x2F0] & 1u;
    DWORD* team = tagTeamInfo(side);
    const DWORD before = team[1];
    if (tagInThrow(body)) {
        return; // Native park and entry both overwrite X.
    }
    if (before == 0x64u) {
        const auto* pose = i18n::readUnaligned<const BYTE*>(body + 0x31C);
        // 0BD38A dereferences the movement record. The team watchdog
        // continues independently when a transitional pose lacks one.
        if (!i18n::readUnaligned<const BYTE*>(pose + 0x38)) {
            return;
        }
    }
    if (before == 0xC8u) {
        BYTE* active = tagFighterBody(team[0]);
        auto& bank = g_tag.session.meter[side];
        if (tagShouldCancelPendingSwap(side, active, body, bank, isTagSuddenDeathEnabled())) {
            tagCancelPendingSwap(team, body, bank);
            return;
        }
    }
    // State 0 parks at -0x10000 and queues PAT 0 (0x0BD349/36B). Use the
    // KO-aware 0x65 branch for this tick, preserving native meter sync and timer.
    const bool parkedKo = before == 0u && body[0x1B2] && (team[0] & 3u) != (body[0] & 3u);
    if (parkedKo) {
        team[1] = 0x65u;
    }
    orig(body);
    if (parkedKo) {
        team[1] = before;
    }
    if ((team[0] & 3u) == (body[0] & 3u)) {
        return;
    }

    if (before == 0xC8u && team[1] == 0xFFu) {
        tagClampEntry(body);
    }
    if (team[1] == 0x64u && team[2] >= static_cast<DWORD>(tag::kRetreatFailsafeFrames)) {
        team[1] = 0x65u;
        team[2] = 0u;
    }
    if (team[1] == 0u || team[1] == 0x65u) {
        if (!body[0x1B2]) {
            tagParkOffscreen(body);
        } else {
            tagKeepFallenBodyOnStage(body);
        }
    }
}
} // namespace mbaacc
