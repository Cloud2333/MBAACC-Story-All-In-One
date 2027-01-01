#pragma once
// Deterministic SF6-style dual-row Frame Meter state machine (pure logic, no host memory).

#include "state.h"

#include <algorithm>
#include <array>
#include <cstdint>

namespace training {

// ============================================================================
// Actor State & Phase Classification
// ============================================================================

inline bool isInterruptingPhase(Phase p) noexcept {
    return p == Phase::Blockstun || p == Phase::Hitstun || p == Phase::Knockdown ||
           p == Phase::Shield;
}

inline bool isIdleOrWalkPattern(int32_t pattern) noexcept {
    // MBAACC universal standing idle (0), crouch (10), crouch transitions (11/12), walks (13/14).
    return pattern == 0 || (pattern >= 10 && pattern <= 14);
}

inline bool isActorActionable(const ActorSample& a) noexcept {
    if (!a.present) {
        return true;
    }
    if (a.ko || a.thrown || a.guardFlag || a.hitstop > 0 || a.reactionTimer != 0 ||
        a.reactionStage != 0) {
        return false;
    }
    return a.fiFree;
}

inline bool isActorNeutral(const ActorSample& a) noexcept {
    if (!isActorActionable(a)) {
        return false;
    }
    if (a.hasStrikeActive || a.hasThrowActive || a.shield) {
        return false;
    }
    // Grounded idle/crouch/walk with FI+0x11 == 1 counts as neutral (triggers auto-freeze).
    return a.stance != 1u && isIdleOrWalkPattern(a.pattern);
}

inline Phase classifyBasePhase(const ActorSample& a) noexcept {
    if (!a.present) {
        return Phase::Neutral;
    }
    if (a.ko || a.thrown) {
        return Phase::Knockdown;
    }
    if (a.guardFlag) {
        return Phase::Blockstun;
    }
    const int16_t lowTimer = static_cast<int16_t>(a.reactionTimer & 0xFFFF);
    if (a.reactionTimer < -2 || lowTimer < -2) {
        return Phase::Knockdown;
    }
    if (a.reactionTimer > 0 || a.reactionStage != 0 || (a.reactionIdx != 0xFFu && !a.fiFree)) {
        return Phase::Hitstun;
    }
    if (a.hasStrikeActive || a.hasThrowActive) {
        return Phase::Active;
    }
    if (a.shield) {
        return Phase::Shield;
    }
    if (isActorNeutral(a)) {
        return Phase::Neutral;
    }
    return Phase::Movement;
}

inline uint16_t collectMarkers(const ActorSample& a) noexcept {
    uint16_t m = MarkerNone;
    if (a.strikeInvuln) {
        m |= MarkerStrikeInvuln;
    }
    if (a.throwInvuln) {
        m |= MarkerThrowInvuln;
    }
    if (a.armor) {
        m |= MarkerArmor;
    }
    if (a.shield) {
        m |= MarkerShield;
    }
    if (a.normalCancel) {
        m |= MarkerNormalCancel;
    }
    if (a.specialCancel) {
        m |= MarkerSpecialCancel;
    }
    if (a.hitstop > 0) {
        m |= MarkerHitstop;
    }
    if (a.hasProjectileActive) {
        m |= MarkerProjectile;
    }
    if (a.clashed || (a.contactFlags & 4u)) {
        m |= MarkerClash;
    }
    return m;
}

// ============================================================================
// SF6-Style Dual-Row Frame Meter State Machine
// ============================================================================

struct FrameTimeline {
    static constexpr size_t kHistoryCapacity = 600;
    static constexpr size_t kVisibleColumns = 60;
    static constexpr uint16_t kMaxNeutralProjectileTicks = 180;

    MeterState state = MeterState::Waiting;
    uint64_t interactionTick = 0;
    uint64_t totalCols = 0;
    uint64_t actorTick[2]{};
    uint16_t neutralProjectileTicks = 0;
    uint8_t carriedClashMask = 0;

    std::array<Column, kHistoryCapacity> ring{};
    ActionStats action[2]{};
    ContactResult contact{};

    bool hasAdvantage[2]{};
    int32_t advantage[2]{};
    uint64_t advStartTick = 0;
    uint64_t advEndTick = 0;
    uint8_t advFasterSide = 0;

    uint16_t liveMarkers[2]{};

    void reset() noexcept {
        state = MeterState::Waiting;
        clearInteractionState();
        action[0] = {};
        action[1] = {};
        liveMarkers[0] = liveMarkers[1] = MarkerNone;
    }

    // Retrieve column by absolute zero-based column index if still retained in the ring.
    Column* columnAt(uint64_t colIndex) noexcept {
        if (colIndex >= totalCols || totalCols - colIndex > kHistoryCapacity) {
            return nullptr;
        }
        return &ring[static_cast<size_t>(colIndex % kHistoryCapacity)];
    }

    const Column* columnAt(uint64_t colIndex) const noexcept {
        if (colIndex >= totalCols || totalCols - colIndex > kHistoryCapacity) {
            return nullptr;
        }
        return &ring[static_cast<size_t>(colIndex % kHistoryCapacity)];
    }

    void step(const TickSample& snap) noexcept {
        // Single pass over confirmed contacts BEFORE shared-hitstop compression so contacts
        // arriving on the opening hitstop tick are never dropped and clash masks are collected.
        uint8_t clashMask = 0;
        if (snap.contactCount > 0) {
            processContacts(snap, clashMask);
        }
        for (unsigned s = 0; s < 2u; ++s) {
            const uint8_t sideBit = static_cast<uint8_t>(1u << s);
            if (snap.actor[s].clashed) {
                clashMask |= sideBit;
            }
            liveMarkers[s] = collectMarkers(snap.actor[s]);
            if (clashMask & sideBit) {
                liveMarkers[s] |= MarkerClash;
            }
            if (snap.superFreeze) {
                liveMarkers[s] |= MarkerSuperFreeze;
            }
        }

        // Shared freeze compression: global super-freeze or both actors simultaneously halted
        // in hitstop do not add timeline columns or inflate S/A/R/T/ADV.
        const bool bothFrozenHitstop =
            !snap.actor[0].advanced && !snap.actor[1].advanced &&
            (snap.actor[0].hitstop > 0 || snap.actor[1].hitstop > 0);
        if (snap.superFreeze || bothFrozenHitstop) {
            if (state == MeterState::Recording) {
                if (totalCols > 0) {
                    if (auto* prev = columnAt(totalCols - 1)) {
                        const uint16_t flag = snap.superFreeze ? MarkerSuperFreeze : MarkerHitstop;
                        for (unsigned s = 0; s < 2u; ++s) {
                            prev->player[s].markers |= flag;
                            if (clashMask & (1u << s)) {
                                prev->player[s].markers |= MarkerClash;
                            }
                        }
                    }
                } else {
                    // No retained column yet (e.g. clash on opening compressed tick): carry
                    // clash markers forward into the next emitted column.
                    carriedClashMask |= clashMask;
                }
            }
            return;
        }

        const Phase basePhase[2] = {classifyBasePhase(snap.actor[0]),
                                    classifyBasePhase(snap.actor[1])};
        const bool anyNonNeutral =
            basePhase[0] != Phase::Neutral || basePhase[1] != Phase::Neutral;
        const bool anyActiveProjectile =
            snap.actor[0].hasProjectileActive || snap.actor[1].hasProjectileActive;
        const uint8_t combinedClashMask = static_cast<uint8_t>(clashMask | carriedClashMask);
        const bool hasClashEvent = combinedClashMask != 0;

        if (state == MeterState::Waiting || state == MeterState::Frozen) {
            if (!anyNonNeutral && !hasClashEvent) {
                return;
            }
            beginFreshRecording();
        }

        const bool keepRecordingProjectile =
            anyActiveProjectile && (neutralProjectileTicks < kMaxNeutralProjectileTicks);

        // Both players returned to Neutral: handle clash-on-neutral and boundary contact cleanly.
        if (!anyNonNeutral) {
            if (contact.pending) {
                const uint64_t nextTick = interactionTick + 1;
                if (!contact.attackerReady) {
                    contact.attackerReady = true;
                    contact.attackerFreeTick = nextTick;
                }
                if (!contact.defenderReady) {
                    contact.defenderReady = true;
                    contact.defenderFreeTick = nextTick;
                }
                finalizeContactAdvantage();
            }
            if (!keepRecordingProjectile) {
                if (hasClashEvent) {
                    if (totalCols > 0) {
                        // Preserve clash markers on the closing retained column.
                        if (auto* prev = columnAt(totalCols - 1)) {
                            for (unsigned s = 0; s < 2u; ++s) {
                                if (combinedClashMask & (1u << s)) {
                                    prev->player[s].markers |= MarkerClash;
                                }
                            }
                        }
                    } else {
                        // Projectile-only clash started on neutral with no retained column:
                        // emit a dedicated 1-column clash marker before freezing.
                        ++interactionTick;
                        const uint64_t colIdx = totalCols++;
                        Column& col = ring[static_cast<size_t>(colIdx % kHistoryCapacity)];
                        col.tick = interactionTick;
                        for (unsigned s = 0; s < 2u; ++s) {
                            col.player[s].phase = Phase::Neutral;
                            col.player[s].markers = liveMarkers[s];
                            if (carriedClashMask & (1u << s)) {
                                col.player[s].markers |= MarkerClash;
                            }
                        }
                    }
                    carriedClashMask = 0;
                }
                for (unsigned s = 0; s < 2u; ++s) {
                    finalizeActionOnFree(s, actorTick[s]);
                }
                state = MeterState::Frozen;
                return;
            }
        }

        if (anyNonNeutral || contact.pending) {
            neutralProjectileTicks = 0;
        } else if (keepRecordingProjectile) {
            ++neutralProjectileTicks;
        }

        ++interactionTick;

        const uint64_t colIdx = totalCols++;
        Column& col = ring[static_cast<size_t>(colIdx % kHistoryCapacity)];
        col.tick = interactionTick;

        for (unsigned s = 0; s < 2u; ++s) {
            const auto& a = snap.actor[s];
            const bool soloHitstop = !a.advanced && a.hitstop > 0;
            FrameCell cell{};
            cell.markers = liveMarkers[s];
            if (carriedClashMask & (1u << s)) {
                cell.markers |= MarkerClash;
            }

            if (soloHitstop) {
                if (isInterruptingPhase(basePhase[s])) {
                    finalizeActionOnFree(s, actorTick[s]);
                    cell.phase = basePhase[s];
                } else if (basePhase[s] == Phase::Active) {
                    cell.phase = Phase::Active;
                } else {
                    const Column* prev = colIdx > 0 ? columnAt(colIdx - 1) : nullptr;
                    cell.phase = (prev && prev->player[s].phase != Phase::Neutral)
                                     ? prev->player[s].phase
                                     : basePhase[s];
                }
                col.player[s] = cell;
                continue;
            }

            // Per-actor advancement counter excludes solo hitstop so S/A/R/T stay exact
            // while interactionTick keeps synchronized columns and exact ADV.
            const uint64_t actIdx = actorTick[s]++;
            cell.phase = updateActorAction(s, a, basePhase[s], colIdx, actIdx);
            col.player[s] = cell;
        }
        carriedClashMask = 0;

        resolvePendingContact(snap);
    }

  private:
    // --- Interaction Lifecycle & Action Tracking Helpers ---

    void clearInteractionState() noexcept {
        interactionTick = 0;
        totalCols = 0;
        actorTick[0] = actorTick[1] = 0;
        neutralProjectileTicks = 0;
        carriedClashMask = 0;
        contact = {};
        hasAdvantage[0] = hasAdvantage[1] = false;
        advantage[0] = advantage[1] = 0;
        advStartTick = 0;
        advEndTick = 0;
        advFasterSide = 0;
    }

    void beginFreshRecording() noexcept {
        state = MeterState::Recording;
        clearInteractionState();
        for (unsigned s = 0; s < 2u; ++s) {
            action[s].tracking = false;
            action[s].confirmedAttack = false;
            action[s].lastStateIdx = -1;
        }
    }

    void syncDisplay(unsigned s) noexcept {
        auto& st = action[s];
        st.hasDisplay = true;
        st.displayConfirmedAttack = st.confirmedAttack;
        st.dispStartup = st.startup;
        st.dispActive = st.activeFrames;
        st.dispRecovery = st.recovery;
        st.dispTotal = st.total;
    }

    void backfillStartup(unsigned s, uint64_t fromCol, uint64_t beforeCol) noexcept {
        const uint64_t minRetained =
            totalCols > kHistoryCapacity ? (totalCols - kHistoryCapacity) : 0;
        const uint64_t firstCol = (std::max)(fromCol, minRetained);
        const uint64_t endCol = (std::min)(beforeCol, totalCols);
        if (firstCol >= endCol) {
            return;
        }
        size_t idx = static_cast<size_t>(firstCol % kHistoryCapacity);
        const size_t count = static_cast<size_t>(endCol - firstCol);
        for (size_t i = 0; i < count; ++i) {
            auto& cell = ring[idx].player[s];
            if (cell.phase == Phase::Movement) {
                cell.phase = Phase::Startup;
            }
            if (++idx == kHistoryCapacity) {
                idx = 0;
            }
        }
    }

    void finalizeActionOnFree(unsigned s, uint64_t freeAct) noexcept {
        auto& st = action[s];
        if (!st.tracking) {
            return;
        }
        st.total = freeAct >= st.startAct ? static_cast<uint32_t>(freeAct - st.startAct) : 0u;
        if (st.confirmedAttack) {
            st.recovery =
                freeAct > st.lastActiveAct ? static_cast<uint32_t>(freeAct - st.lastActiveAct - 1)
                                           : 0u;
        } else {
            st.recovery = 0u;
        }
        syncDisplay(s);
        st.tracking = false;
    }

    void startNewAction(unsigned s, int32_t pattern, int32_t stateIdx, uint64_t colIdx,
                        uint64_t actIdx) noexcept {
        auto& st = action[s];
        st.tracking = true;
        st.confirmedAttack = false;
        st.pattern = pattern;
        st.lastStateIdx = stateIdx;
        st.startCol = colIdx;
        st.startAct = actIdx;
        st.lastActiveAct = 0;
        st.startup = 0;
        st.activeFrames = 0;
        st.recovery = 0;
        st.total = 0;
    }

    Phase updateActorAction(unsigned s, const ActorSample& a, Phase base, uint64_t colIdx,
                            uint64_t actIdx) noexcept {
        auto& st = action[s];

        // Reaction states (blockstun / hitstun / knockdown), shield, or actionable free state
        // end any tracked action cleanly.
        if (isInterruptingPhase(base) || (base != Phase::Active && isActorActionable(a))) {
            finalizeActionOnFree(s, actIdx);
            return base;
        }

        // Uninterruptible action frame (Startup, Active, Recovery, or committed movement).
        const bool selfCancelled = st.tracking && st.confirmedAttack && a.pattern == st.pattern &&
                                   a.stateIdx == 0 && st.lastStateIdx > 0;
        if (!st.tracking) {
            startNewAction(s, a.pattern, a.stateIdx, colIdx, actIdx);
        } else if (a.pattern != st.pattern || selfCancelled) {
            if (st.confirmedAttack) {
                // Cancelled directly into a new move pattern (or self-cancelled, e.g. 2A -> 2A).
                finalizeActionOnFree(s, actIdx);
            }
            // Start the new pattern cleanly at this boundary (including direct entry into Active).
            startNewAction(s, a.pattern, a.stateIdx, colIdx, actIdx);
        } else {
            st.lastStateIdx = a.stateIdx;
        }

        if (base == Phase::Active) {
            if (!st.confirmedAttack) {
                st.confirmedAttack = true;
                st.startup = static_cast<uint32_t>((actIdx - st.startAct) + 1u);
                backfillStartup(s, st.startCol, colIdx);
            }
            st.lastActiveAct = actIdx;
            ++st.activeFrames;
            st.total = static_cast<uint32_t>((actIdx - st.startAct) + 1u);
            st.recovery = 0u;
            syncDisplay(s);
            return Phase::Active;
        }

        // Non-active frame of an ongoing uninterruptible move.
        st.total = static_cast<uint32_t>((actIdx - st.startAct) + 1u);
        if (st.confirmedAttack) {
            st.recovery =
                actIdx >= st.lastActiveAct ? static_cast<uint32_t>(actIdx - st.lastActiveAct) : 0u;
            syncDisplay(s);
            return Phase::Recovery;
        }
        return Phase::Movement;
    }

    // --- Contact Ingestion & Advantage Resolution ---

    static bool isSideFreeForAdv(const ActorSample& a) noexcept {
        return isActorActionable(a) && !a.hasStrikeActive && !a.hasThrowActive;
    }

    void processContacts(const TickSample& snap, uint8_t& clashMask) noexcept {
        const size_t n = (std::min)(snap.contactCount, TickSample::kMaxContacts);
        for (size_t i = 0; i < n; ++i) {
            const auto& ev = snap.contacts[i];
            if (ev.clash) {
                if (ev.attackerSide < 2u) {
                    clashMask |= static_cast<uint8_t>(1u << ev.attackerSide);
                }
                if (ev.defenderSide < 2u) {
                    clashMask |= static_cast<uint8_t>(1u << ev.defenderSide);
                }
            }
            if (ev.attackerSide >= 2u || ev.defenderSide >= 2u ||
                ev.attackerSide == ev.defenderSide) {
                continue;
            }
            if (state == MeterState::Waiting || state == MeterState::Frozen) {
                beginFreshRecording();
            }
            // Effective tick of the first post-contact advancing column is interactionTick + 1
            // in both uncompressed and shared-hitstop-compressed cases.
            const uint64_t effectiveTick = interactionTick + 1;
            contact.pending = true;
            contact.attackerSide = ev.attackerSide;
            contact.defenderSide = ev.defenderSide;
            // If attacker already returned free (e.g. lingering projectile hit), stamp on the
            // same effective tick as the defender's opening stun column. For clashes, treat
            // both sides symmetrically.
            contact.attackerReady = isSideFreeForAdv(snap.actor[ev.attackerSide]);
            contact.defenderReady = ev.clash && isSideFreeForAdv(snap.actor[ev.defenderSide]);
            contact.attackerFreeTick = contact.attackerReady ? effectiveTick : 0;
            contact.defenderFreeTick = contact.defenderReady ? effectiveTick : 0;
        }
    }

    void finalizeContactAdvantage() noexcept {
        if (!contact.attackerReady || !contact.defenderReady) {
            return;
        }
        const unsigned a = contact.attackerSide;
        const unsigned d = contact.defenderSide;
        const int64_t diff =
            static_cast<int64_t>(contact.defenderFreeTick) -
            static_cast<int64_t>(contact.attackerFreeTick);
        const int32_t clamped =
            static_cast<int32_t>(std::clamp<int64_t>(diff, -999, 999));
        advantage[a] = clamped;
        advantage[d] = -clamped;
        hasAdvantage[a] = true;
        hasAdvantage[d] = true;
        if (diff > 0) {
            advStartTick = contact.attackerFreeTick;
            advEndTick = contact.defenderFreeTick;
            advFasterSide = static_cast<uint8_t>(a);
        } else if (diff < 0) {
            advStartTick = contact.defenderFreeTick;
            advEndTick = contact.attackerFreeTick;
            advFasterSide = static_cast<uint8_t>(d);
        } else {
            advStartTick = 0;
            advEndTick = 0;
            advFasterSide = 0;
        }
        contact.pending = false;
    }

    void resolvePendingContact(const TickSample& snap) noexcept {
        if (!contact.pending) {
            return;
        }
        const unsigned a = contact.attackerSide;
        const unsigned d = contact.defenderSide;
        if (!contact.attackerReady && isSideFreeForAdv(snap.actor[a])) {
            contact.attackerReady = true;
            contact.attackerFreeTick = interactionTick;
        }
        if (!contact.defenderReady && isSideFreeForAdv(snap.actor[d])) {
            contact.defenderReady = true;
            contact.defenderFreeTick = interactionTick;
        }
        finalizeContactAdvantage();
    }
};

} // namespace training
