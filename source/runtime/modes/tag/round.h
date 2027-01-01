#pragma once
// Circuit/bench regen updates, Full-Moon/Heat-heal/Princess-KO guards,
// forced KO partner tag-in, and combined-HP Time Over resolution.
#include "swap.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Circuit Regen, Heat Heal & Mode Guards
// ---------------------------------------------------------------------------
// Called from updateVnCircuit (0x0B8F00 -> 0x0B7590): returns true if TAG handled a benched fighter.
bool handleTagCircuitUpdate(BYTE* body) noexcept {
    if (!isTagFighterBody(body)) {
        return false; // ignore non-TAG and effect objects!
    }
    const uint32_t slot = body[0] & 3u;
    const uint32_t teamIdx = body[0x2F0] & 1u;
    const uint32_t activeSlot = tagTeamInfo(teamIdx)[0] & 3u;

    if (slot == activeSlot) {
        const uint32_t moon = tagBodyMoon(body);
        observeTagHeat(g_tag.session.meter[teamIdx], moon, body[0xE4]);
        return false;
    }

    // Benched fighter: suppress stock 0x4B7590 active Heat regen & tick +1 HP/frame RedHP recovery.
    const BYTE* activeBody = tagFighterBody(activeSlot);
    const bool paused = body[0x1B2] != 0u || gameImage[0x1CA79A] != 0u || tagSuperFrozen() ||
                        body[0x16E] || activeBody[0x16E] ||
                        *reinterpret_cast<const int32_t*>(activeBody + 0x1A8) != 0;
    if (!paused) {
        int32_t& hp = *reinterpret_cast<int32_t*>(body + 0xB8);
        if (hp > 0 && hp < *reinterpret_cast<const int32_t*>(body + 0xBC)) {
            hp += 1;
        }
    }
    return true;
}

int __fastcall tagHeatHealImpl(BYTE* body, DWORD state) {
    if (isTagFighterBody(body) && g_tag.session.meter[body[0x2F0] & 1u].heatInstantHealUsed) {
        return 0; // F-Moon already claimed instant RedHP heal for this Heat/BH activation
    }
    return reinterpret_cast<int(__fastcall*)(BYTE*, DWORD)>(gameImage + kTagHeatHealTarget)(body,
                                                                                            state);
}

// Host callers (0x0B76D4/E8, 0x0B77E2/F6) expect ECX preserved across 0x0B7530!
void __fastcall tagFullMoonChargeHook(BYTE* body, void*) {
    if (isTagFighterBody(body)) {
        const uint32_t slot = body[0] & 3u;
        if (slot != (tagTeamInfo(body[0x2F0] & 1u)[0] & 3u)) {
            *reinterpret_cast<int32_t*>(body + 0xA0) = 0;
            return; // block F-Moon offscreen charge exploit
        }
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagFullMoonChargeTarget)(body);
}

int __fastcall tagPrincessKoHook(BYTE* body, void*) {
    if (isTagBattleActive()) {
        return 0;
    }
    return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagPrincessKoTarget)(body);
}

// ---------------------------------------------------------------------------
// KO Settle Detection & Forced Partner Tag-In
// ---------------------------------------------------------------------------
// G666 stays on PAT 33. Its fourth frame spawns effect 109, which emits
// the ten PAT 110 bursts. Waiting for a body PAT 110 would always time out.
// Keep the entire first pass of PAT 33 before counting the settled beat.
constexpr unsigned kG666KoTicks = 22 + 2 + 2 + 60 + 60;
static_assert(kG666KoTicks + tag::kForcedKoSettleBeat < tag::kForcedKoMaxWaitFrames);

inline bool soloKoSettled(const BYTE* body, unsigned elapsed, const BYTE* info) noexcept {
    if (!body[0x1B2]) {
        return false;
    }
    if (body[1] == 27u) {
        return elapsed >= kG666KoTicks;
    }
    return (body[0x1B1] & 0x10u) || (info && info[0x11]);
}

namespace tag_round_detail {
inline BYTE*& linkPtr(BYTE* b, unsigned off) noexcept {
    return *reinterpret_cast<BYTE**>(b + off);
}

inline void clearThrowHold(BYTE* attacker, BYTE* victim) noexcept {
    if (attacker && linkPtr(attacker, 0x2C0) == victim) {
        linkPtr(attacker, 0x2C0) = nullptr;
        attacker[0x2C4] = 0u;
    }
}

inline void releaseStrandedVictim(BYTE* victim) noexcept {
    if (BYTE* attacker = linkPtr(victim, 0x2CC)) {
        clearThrowHold(attacker, victim);
        clearThrowHold(linkPtr(attacker, 0x2C8), victim);
    }
    // While held, rendering adds +154/+158 (0x071296). Fold them into the
    // world position like 0x0C58A1 before removing the hold, even at a wall.
    auto pos = [victim](unsigned off) noexcept -> int32_t& {
        return *reinterpret_cast<int32_t*>(victim + off);
    };
    pos(0x104) = std::clamp(pos(0x104) + pos(0x154), -0x10000, 0x10000);
    pos(0x108) = (std::min)(pos(0x108) + pos(0x158), 0);
    pos(0x154) = pos(0x158) = 0;
    pos(0x110) = pos(0x104);
    pos(0x114) = pos(0x108);
    std::memset(victim + 0x2F4, 0, 12); // Throw transform reset at 0x0B3AAC..0x0B3AC0.
    victim[0x172] = 0u;
    linkPtr(victim, 0x2CC) = nullptr;
}
} // namespace tag_round_detail

int __cdecl tagCheckRoundEndHook() {
    if (g_teamCircuit) {
        teamReplenishRaidBoss();
    }
    const int res = reinterpret_cast<int(__cdecl*)()>(gameImage + kTagCheckRoundEndTarget)();
    // 0CCDD2 stores C7 and dispatches irreversible work. Veto the entire
    // transaction here, before the caller can branch to that store.
    if (res && netplay::rollback::blockRoundEnd()) {
        return 0;
    }
    if (g_teamCircuit) {
        teamAfterRoundCheck(res);
    }
    if (!isTagBattleActive() || res != 0) {
        return res;
    }
    if (isTagSuddenDeathEnabled() || tagRoundNotActive()) {
        return res; // SD ON or round not active
    }

    using namespace tag_round_detail;
    const BYTE* koCasters[2]{};
    for (uint32_t t = 0; t < 2u; ++t) {
        DWORD* team = tagTeamInfo(t);
        const uint32_t activeSlot = team[0] & 3u;
        const uint32_t partnerSlot = activeSlot ^ 2u;
        if (!tagFighterSlot(partnerSlot)[0]) {
            continue;
        }
        BYTE* activeBody = tagFighterBody(activeSlot);
        if (activeBody[0x1B2] == 0u || tagFighterBody(partnerSlot)[0x1B2] != 0u) {
            continue;
        }

        auto& bank = g_tag.session.meter[t];
        if (!bank.forcedKoTagArmed) {
            // A pre-KO request must not inherit the death-swap bypass at 0x0BD5C4.
            if (tagSwapPending(team[1])) {
                tagCancelPendingSwap(team, tagFighterBody(partnerSlot), bank);
            }
            bank.forcedKoTagArmed = true;
            bank.forcedKoTagTimer = 0;
            bank.koSettledTicks = 0;
            // A dead thrower cannot finish its script. A live one still owns
            // movement (0x0B9B69), wall correction (0x0A1D2D) and release.
            if (BYTE* victim = linkPtr(activeBody, 0x2C0)) {
                BYTE* attacker = linkPtr(victim, 0x2CC);
                if (victim[0x172] && (!attacker || attacker == activeBody ||
                                      linkPtr(attacker, 0x2C8) == activeBody)) {
                    releaseStrandedVictim(victim);
                }
                clearThrowHold(activeBody, victim);
            }
            koCasters[t] = activeBody;
        }

        // Wait until the defeated fighter completely lands & settles on the floor (stock 0x0CC430 semantics!)
        // before spawning the living partner — NEVER teleport the fallen body while still visible!
        if (tagSuperFrozen()) {
            continue;
        }
        if (team[1] == 0u || team[1] == 0x65u) {
            ++bank.forcedKoTagTimer;
            const bool timedOut = bank.forcedKoTagTimer >= tag::kForcedKoMaxWaitFrames;
            BYTE* opponent = tagFighterBody(tagTeamInfo(t ^ 1u)[0]);
            if (activeBody[0x172] || linkPtr(opponent, 0x2C0) == activeBody) {
                bank.koSettledTicks = 0;
                const BYTE* attacker = activeBody[0x172] ? linkPtr(activeBody, 0x2CC) : opponent;
                const bool holdTimedOut = bank.forcedKoTagTimer >= tag::kForcedKoMaxWaitFrames * 2;
                if (!holdTimedOut && (!attacker || !attacker[0x1B2])) {
                    continue;
                }
                if (activeBody[0x172]) {
                    releaseStrandedVictim(activeBody);
                }
                // A missing +2CC on timeout must not leave the other side blocking every retry.
                clearThrowHold(opponent, activeBody);
            }
            const BYTE* anim = *reinterpret_cast<const BYTE* const*>(activeBody + 0x31C);
            const BYTE* fi = anim ? *reinterpret_cast<const BYTE* const*>(anim + 0x38) : nullptr;
            const bool settled = (*reinterpret_cast<const int32_t*>(activeBody + 0x108) >= 0) &&
                                 soloKoSettled(activeBody, bank.forcedKoTagTimer, fi);
            if (settled) {
                ++bank.koSettledTicks;
            } else {
                bank.koSettledTicks = 0; // A bounce interrupts the grounded beat.
            }

            if (bank.koSettledTicks >= tag::kForcedKoSettleBeat || timedOut) {
                *reinterpret_cast<uint16_t*>(activeBody + 0x181) = 0x0202u;
                team[1] =
                    0xC8u; // native 0x4BD2C0 -> 0x4BD41D spawns partner -> 0xFF -> tagSwapHook swaps!
                team[2] = 0u;
                bank.forcedKoTagTimer = 0;
                bank.koSettledTicks = 0;
            }
        }
    }
    if (koCasters[0] || koCasters[1]) {
        cleanupCasterSummons(koCasters[0], koCasters[1]);
    }
    return res;
}

// ---------------------------------------------------------------------------
// Time Over Resolution & Gauge Clamp
// ---------------------------------------------------------------------------

uint8_t __cdecl tagTimeOverHook() {
    const uint8_t stockRes =
        reinterpret_cast<uint8_t(__cdecl*)()>(gameImage + kTagTimeOverTarget)();
    if (g_teamCircuit) {
        return teamTimeOver();
    }
    if (!isTagBattleActive()) {
        return stockRes;
    }
    if (isTagSuddenDeathEnabled()) {
        return stockRes; // SD ON = stock active HP!
    }

    int32_t activeHp[2]{}, partnerHp[2]{};
    bool activeAlive[2]{}, partnerAlive[2]{};
    for (uint32_t t = 0; t < 2u; ++t) {
        const uint32_t a = tagTeamInfo(t)[0] & 3u;
        const uint32_t p = a ^ 2u;
        const BYTE* ab = tagFighterBody(a);
        const BYTE* pb = tagFighterBody(p);
        activeAlive[t] = (tagFighterSlot(a)[0] != 0u) && (ab[0x1B2] == 0u);
        partnerAlive[t] = (tagFighterSlot(p)[0] != 0u) && (pb[0x1B2] == 0u);
        activeHp[t] = *reinterpret_cast<const int32_t*>(ab + 0xB8);
        partnerHp[t] = *reinterpret_cast<const int32_t*>(pb + 0xB8);
    }
    return tag::computeTimeOverWinner(false, activeHp, activeAlive, partnerHp, partnerAlive);
}

// Defense-in-depth clamp GaugeRatio (0x0B70B0, float xmm0) <= 1.0f across Moon transitions.
alignas(4) static constexpr float kTagOneFloat = 1.0f;
} // namespace mbaacc
