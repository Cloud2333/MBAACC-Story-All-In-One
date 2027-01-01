#pragma once
// Per-tick Training Mode battle hooks, collision/attack observers, and snapshot/timeline commit.
// Per-tick execution order in MBAA.exe:
//   0x07A862 ObjColl -> 0x07A8F2 BattleStep -> 0x07A94C FighterColl -> 0x07A993 BattlePost -> 0x07AA6B BattleDraw

#include "sites.h"
#include "collision.h"
#include "timeline.h"
#include "render.h"

#include <algorithm>

namespace training {

// ============================================================================
// Per-Tick Sampling & Snapshot Assembly
// ============================================================================

namespace sample_detail {

// --- Body Geometry, Buttons & Protection Flag Readers ---

struct ProtectionFlags {
    bool strikeInvuln = false;
    bool throwInvuln = false;
    bool armor = false;
    bool shield = false;
};

// Reuses attack-presence masks & protection flags computed in commitCollisionSnapshot when
// both Hitbox Viewer and Frame Meter are active on the same tick.
struct TickCommitCache {
    bool attacksScanned = false;
    uint8_t strikeMask = 0;
    uint8_t throwMask = 0;
    uint8_t projMask = 0;
    uint8_t protCachedMask = 0;
    ProtectionFlags prot[2]{};
};

inline uint8_t readBodyButtons(const BYTE* body) noexcept {
    const uint32_t raw = mbaa::load<uint32_t>(body, body_off::kButtons);
    return static_cast<uint8_t>((raw | (raw >> 12)) & 0x1Fu);
}

inline BodyGeom readBodyGeom(const BYTE* body) noexcept {
    BodyGeom g{};
    if (!body) {
        return g;
    }
    g.x = mbaa::load<int32_t>(body, body_off::kPosX);
    g.y = mbaa::load<int32_t>(body, body_off::kPosY);
    g.throwX = mbaa::load<int32_t>(body, body_off::kThrowOffX);
    g.throwY = mbaa::load<int32_t>(body, body_off::kThrowOffY);
    g.facing = body[body_off::kFacing];
    g.thrown = body[body_off::kThrown];
    g.noCamera = (body[body_off::kRenderFlags] & 0x80u) != 0;
    return g;
}

inline bool frameDataHasAttackBox(const BYTE* fd) noexcept {
    if (!fd) {
        return false;
    }
    const uint8_t count = fd[fd_off::kAtkBoxCount];
    if (count == 0) {
        return false;
    }
    const Box* const* ptrs = mbaa::load<const Box* const*>(fd, fd_off::kAtkBoxes);
    if (!ptrs) {
        return false;
    }
    const unsigned lim = std::min<unsigned>(count, static_cast<unsigned>(ObservedAttack::kMaxBoxes));
    for (unsigned i = 0; i < lim; ++i) {
        const Box* b = ptrs[i];
        if (b && !isEmptyBox(*b)) {
            return true;
        }
    }
    return false;
}

inline ProtectionFlags readProtectionFlags(const BYTE* body, const BYTE* fd) noexcept {
    ProtectionFlags flags{};
    if (!body) {
        return flags;
    }
    const BYTE* fi = fd ? mbaa::load<const BYTE*>(fd, fd_off::kFrameInfo) : nullptr;
    const uint8_t fi0D = fi ? fi[fi_off::kInvulnClass] : 0u;
    const uint16_t armor194 = mbaa::load<uint16_t>(body, body_off::kArmor194);
    const bool commonExcl =
        body[body_off::kInvuln19F] != 0 || body[body_off::kNonInteractive] == 1u;

    flags.strikeInvuln = commonExcl || body[body_off::kStrikeInv181] != 0 ||
                         body[body_off::kStrikeInv183] != 0 || body[body_off::kInvuln192] == 1u ||
                         body[body_off::kStateGate17A] > 2u || fi0D == 3u;
    flags.throwInvuln = commonExcl || body[body_off::kThrowInv182] != 0 || fi0D == 4u ||
                        (armor194 != 0u && armor194 != 0x2711u);
    flags.armor = armor194 != 0u;
    flags.shield = body[body_off::kShieldState] != 0 ||
                   mbaa::load<int32_t>(body, body_off::kShieldTimer) > 0 || hasScript33(fd);
    return flags;
}

// --- Attack Box & Clash Observation ---

inline void captureObservedAttack(const BYTE* body, bool isThrow,
                                  bool markContact = false) noexcept {
    auto& p = g_session.pending;
    if ((!p.inObjColl && !p.inFighterColl) || !body) {
        return;
    }
    const BYTE* fd = mbaa::load<const BYTE*>(body, body_off::kFrameData);
    if (!fd) {
        return;
    }
    const uint8_t rawCount = fd[fd_off::kAtkBoxCount];
    const Box* const* ptrs = mbaa::load<const Box* const*>(fd, fd_off::kAtkBoxes);
    if (rawCount == 0 || !ptrs) {
        return;
    }

    const bool isProj = isLargeObjectBodyPtr(body);
    if (!isProj && !isFighterBodyPtr(body)) {
        return;
    }

    auto& dstArr = p.inObjColl ? p.projAttacks : p.fighterAttacks;
    auto& dstCount = p.inObjColl ? p.projAttackCount : p.fighterAttackCount;
    const uintptr_t bodyAddr = reinterpret_cast<uintptr_t>(body);
    // Deduplicate multi-target checks and shield/clash + strike hooks on the same body this tick.
    for (size_t i = 0; i < dstCount; ++i) {
        if (dstArr[i].bodyAddr == bodyAddr && dstArr[i].isThrow == isThrow) {
            if (markContact) {
                dstArr[i].contact = true;
            }
            return;
        }
    }
    if (dstCount >= PendingFrameScratch::kMaxObserved) {
        return;
    }

    ObservedAttack atk{};
    atk.bodyAddr = bodyAddr;
    atk.isThrow = isThrow;
    atk.isProjectile = isProj;
    atk.contact = markContact;
    atk.ownerSide = resolveOwnerSide(body, isProj);
    atk.scaleFlag = mbaa::load<int16_t>(fd, fd_off::kScaleFlag);
    atk.geom = readBodyGeom(body);

    const unsigned lim =
        std::min<unsigned>(rawCount, static_cast<unsigned>(ObservedAttack::kMaxBoxes));
    for (unsigned i = 0; i < lim; ++i) {
        const Box* b = ptrs[i];
        if (!b || isEmptyBox(*b)) {
            continue;
        }
        atk.boxes[atk.boxCount++] = *b;
    }
    if (atk.boxCount == 0) {
        return;
    }
    dstArr[dstCount++] = atk;
}

inline void captureValidatedAttack(const BYTE* body, bool markContact) noexcept {
    if (!body) {
        return;
    }
    const BYTE* fd = mbaa::load<const BYTE*>(body, body_off::kFrameData);
    const BYTE* atkData = fd ? mbaa::load<const BYTE*>(fd, fd_off::kAttackData) : nullptr;
    const bool isThrow = atkData && (atkData[0x31] == 1u);
    captureObservedAttack(body, isThrow, markContact);
}

inline void pushContactEvent(uint8_t attackerSide, uint8_t defenderSide, bool clash) noexcept {
    g_session.deferred.push({attackerSide, defenderSide, clash});
}

inline void recordNativeClash(const BYTE* bodyA, const BYTE* bodyB) noexcept {
    const uint8_t sideA = resolveOwnerSide(bodyA);
    const uint8_t sideB = resolveOwnerSide(bodyB);
    auto& d = g_session.deferred;
    if (sideA < 2u) {
        d.clashSideMask |= static_cast<uint8_t>(1u << sideA);
    }
    if (sideB < 2u) {
        d.clashSideMask |= static_cast<uint8_t>(1u << sideB);
    }
    if (!d.clashRecorded && sideA < 2u && sideB < 2u && sideA != sideB) {
        d.push({sideA, sideB, true});
        d.clashRecorded = true;
    }
}

inline unsigned matchPendingSide(const BYTE* body) noexcept {
    const uintptr_t addr = reinterpret_cast<uintptr_t>(body);
    for (unsigned s = 0; s < 2u; ++s) {
        if (addr == g_session.pending.preBody[s] || body == activeBody(s)) {
            return s;
        }
    }
    return 2u;
}

// --- Collision Snapshot & Frame Timeline Commit ---

inline void classifyObservedAttack(const ObservedAttack& atk, uint8_t& strikeMask,
                                   uint8_t& throwMask, uint8_t& projMask) noexcept {
    if (atk.ownerSide >= 2u) {
        return;
    }
    const uint8_t bit = static_cast<uint8_t>(1u << atk.ownerSide);
    if (atk.isProjectile) {
        projMask |= bit;
    } else if (atk.isThrow) {
        throwMask |= bit;
    } else {
        strikeMask |= bit;
    }
}

inline void commitCollisionSnapshot(const BYTE* bodies[2],
                                    TickCommitCache* cache = nullptr) noexcept {
    auto& snap = g_session.collision;
    snap.clear();
    auto& p = g_session.pending;

    // 1. Collect Push / Hurt / Shield / Clash boxes from all active fighter slots (0..3).
    for (unsigned slotIdx = 0; slotIdx < rva::kFighterCount; ++slotIdx) {
        const BYTE* slot = fighterSlotPtr(slotIdx);
        if (!slot || slot[0] == 0) {
            continue;
        }
        const BYTE* body = slot + 4;
        if (body[body_off::kInactive2C0] != 0) {
            continue;
        }
        const BYTE* fd = mbaa::load<const BYTE*>(body, body_off::kFrameData);
        if (!fd) {
            continue;
        }
        const uint8_t boxCount = fd[fd_off::kBoxCount];
        const Box* const* boxes = mbaa::load<const Box* const*>(fd, fd_off::kBoxes);
        if (!boxes || boxCount == 0) {
            continue;
        }
        const ProtectionFlags prot = readProtectionFlags(body, fd);
        if (cache) {
            for (unsigned s = 0; s < 2u; ++s) {
                if (body == bodies[s]) {
                    cache->prot[s] = prot;
                    cache->protCachedMask |= static_cast<uint8_t>(1u << s);
                }
            }
        }

        FighterBoxInput in{};
        in.scaleFlag = mbaa::load<int16_t>(fd, fd_off::kScaleFlag);
        in.geom = readBodyGeom(body);
        in.pushInactive = (body[body_off::kThrown] != 0 || body[body_off::kNonInteractive] == 1u);
        in.strikeInvuln = prot.strikeInvuln;
        in.throwInvuln = prot.throwInvuln;
        in.armor = prot.armor;
        in.shieldActive = prot.shield;
        in.boxCount = boxCount;
        in.boxes = boxes;
        collectFighterBoxes(snap, in);
    }

    // 2. Collect observed attacks across both collision phases, classifying strictly by
    // atk.isProjectile (so projectile-vs-fighter clashes never misclassify either actor).
    bool sawFighterSide[2]{false, false};
    const auto processObserved = [&](ObservedAttack& atk) noexcept {
        if (cache) {
            classifyObservedAttack(atk, cache->strikeMask, cache->throwMask, cache->projMask);
        }
        if (!atk.isProjectile && atk.ownerSide < 2u) {
            const BYTE* def = bodies[1u - atk.ownerSide];
            const BYTE* atkBody = bodies[atk.ownerSide];
            const bool isMainFighter =
                atkBody && reinterpret_cast<uintptr_t>(atkBody) == atk.bodyAddr;
            if (def && (def[body_off::kPendingContacts] > 0 ||
                        (atk.isThrow && def[body_off::kThrown] != 0))) {
                atk.contact = true;
            }
            if (isMainFighter) {
                const uint16_t cf = mbaa::load<uint16_t>(atkBody, body_off::kContactFlags);
                if ((cf & 0x0Cu) != 0 || (atkBody[body_off::kHitstop] > 0 && (cf & 0x0Fu) != 0)) {
                    atk.contact = true;
                }
                sawFighterSide[atk.ownerSide] = true;
                auto& hold = g_session.hitstopHold[atk.ownerSide];
                const int32_t pat = mbaa::load<int32_t>(atkBody, body_off::kPattern);
                const int32_t st = mbaa::load<int32_t>(atkBody, body_off::kStateIdx);
                if (!hold.valid || hold.bodyAddr != atk.bodyAddr || hold.pattern != pat ||
                    hold.stateIdx != st) {
                    hold.clear();
                    hold.valid = true;
                    hold.bodyAddr = atk.bodyAddr;
                    hold.pattern = pat;
                    hold.stateIdx = st;
                }
                if (atk.isThrow) {
                    hold.throwAtk = atk;
                    hold.hasThrow = true;
                } else {
                    hold.strike = atk;
                    hold.hasStrike = true;
                }
            }
        }
        collectObservedAttack(snap, atk);
    };
    for (size_t i = 0; i < p.projAttackCount; ++i) {
        processObserved(p.projAttacks[i]);
    }
    for (size_t i = 0; i < p.fighterAttackCount; ++i) {
        processObserved(p.fighterAttacks[i]);
    }
    if (cache) {
        cache->attacksScanned = true;
    }

    // 3. Preserve active fighter attack boxes during impact hitstop on the same animation step.
    for (unsigned s = 0; s < 2u; ++s) {
        auto& hold = g_session.hitstopHold[s];
        if (!hold.valid || sawFighterSide[s]) {
            continue;
        }
        const BYTE* body = bodies[s];
        if (!body) {
            hold.clear();
            continue;
        }
        const uint8_t hitstop = body[body_off::kHitstop];
        const int32_t pat = mbaa::load<int32_t>(body, body_off::kPattern);
        const int32_t st = mbaa::load<int32_t>(body, body_off::kStateIdx);
        if (hitstop > 0 && hold.bodyAddr == reinterpret_cast<uintptr_t>(body) &&
            hold.pattern == pat && hold.stateIdx == st) {
            const BodyGeom liveGeom = readBodyGeom(body);
            const bool madeContact =
                (mbaa::load<uint16_t>(body, body_off::kContactFlags) & 0x0Fu) != 0;
            const auto emitHeld = [&](const ObservedAttack& held) noexcept {
                ObservedAttack copy = held;
                copy.geom = liveGeom;
                copy.contact = copy.contact || madeContact;
                collectObservedAttack(snap, copy);
            };
            if (hold.hasStrike) {
                emitHeld(hold.strike);
            }
            if (hold.hasThrow) {
                emitHeld(hold.throwAtk);
            }
        } else {
            hold.clear();
        }
    }

    sortSnapshotBoxes(snap);
}

inline void commitFrameTimeline(const BYTE* bodies[2],
                                const TickCommitCache& cache) noexcept {
    auto& p = g_session.pending;
    auto& d = g_session.deferred;
    TickSample sample{};
    sample.superFreeze = p.superFreeze;
    sample.contactCount = (std::min)(d.count, TickSample::kMaxContacts);
    for (size_t i = 0; i < sample.contactCount; ++i) {
        sample.contacts[i] = d.events[i];
    }
    const uint8_t clashMask = d.clashSideMask;
    d.clear();

    uint8_t strikeMask = cache.strikeMask;
    uint8_t throwMask = cache.throwMask;
    uint8_t projMask = cache.projMask;
    if (!cache.attacksScanned) {
        for (size_t i = 0; i < p.fighterAttackCount; ++i) {
            classifyObservedAttack(p.fighterAttacks[i], strikeMask, throwMask, projMask);
        }
        for (size_t i = 0; i < p.projAttackCount; ++i) {
            classifyObservedAttack(p.projAttacks[i], strikeMask, throwMask, projMask);
        }
    }

    for (unsigned s = 0; s < 2u; ++s) {
        auto& out = sample.actor[s];
        const BYTE* body = bodies[s];
        if (!body) {
            out.present = false;
            continue;
        }
        const uint8_t sideBit = static_cast<uint8_t>(1u << s);
        out.present = true;
        out.advanced = p.actorAdvanced[s] || (body[body_off::kAdvancedFlag] != 0);
        out.pattern = mbaa::load<int32_t>(body, body_off::kPattern);
        out.stateIdx = mbaa::load<int32_t>(body, body_off::kStateIdx);
        out.hitstop = body[body_off::kHitstop];
        out.thrown = body[body_off::kThrown];
        out.guardFlag = body[body_off::kGuardFlag];
        out.reactionTimer = mbaa::load<int32_t>(body, body_off::kReactionTimer);
        out.reactionStage = body[body_off::kReactionStage];
        out.reactionIdx = body[body_off::kReactionIdx];
        out.ko = body[body_off::kKoFlag];
        out.contactFlags = mbaa::load<uint16_t>(body, body_off::kContactFlags);

        const BYTE* fd = mbaa::load<const BYTE*>(body, body_off::kFrameData);
        const ProtectionFlags prot = (cache.protCachedMask & sideBit) != 0
                                         ? cache.prot[s]
                                         : readProtectionFlags(body, fd);
        out.strikeInvuln = prot.strikeInvuln;
        out.throwInvuln = prot.throwInvuln;
        out.armor = prot.armor;
        out.shield = prot.shield;

        const BYTE* fi = fd ? mbaa::load<const BYTE*>(fd, fd_off::kFrameInfo) : nullptr;
        if (fi) {
            out.stance = fi[fi_off::kStance];
            out.fiFree = (fi[fi_off::kFreeFlag] == 1u);
            out.normalCancel = evalCancelPermission(fi[fi_off::kNormalCancel], out.contactFlags);
            out.specialCancel = evalCancelPermission(fi[fi_off::kSpecialCancel], out.contactFlags);
        }

        // Active evidence: native C772E / C7B99 pass, plus continuing active frames of the same
        // confirmed attack pattern whose hitsRemaining (+0x176) was already spent by contact.
        const bool hasObservedStrike = (strikeMask & sideBit) != 0;
        const auto& prevSt = g_session.timeline.action[s];
        const bool spentActiveTail =
            !hasObservedStrike && prevSt.tracking && prevSt.confirmedAttack &&
            prevSt.pattern == out.pattern && body[body_off::kHitsRemaining] == 0u &&
            (out.contactFlags & 0x0Fu) != 0 && frameDataHasAttackBox(fd);
        out.hasStrikeActive = hasObservedStrike || spentActiveTail;
        out.hasThrowActive = (throwMask & sideBit) != 0;
        out.hasProjectileActive = (projMask & sideBit) != 0;
        out.clashed = (out.contactFlags & 4u) != 0 || ((clashMask & sideBit) != 0);
    }

    g_session.timeline.step(sample);
}

} // namespace sample_detail

// ============================================================================
// Inline ASM Observer Trampolines & Attack Display Shift
// ============================================================================

// Preserves x87 FPU, MMX, XMM0..XMM7, and MXCSR on a 16-byte aligned stack slot.
// Requires `reg` to be a callee-saved GPR (ebx after pushad, or ebp after push ebp).
#define TRAINING_SAVE_FP(reg)                                                                      \
    __asm mov reg, esp                                                                             \
    __asm sub esp, 512                                                                             \
    __asm and esp, -16                                                                             \
    __asm fxsave [esp]                                                                             \
    __asm fninit                                                                                   \
    __asm cld

#define TRAINING_RESTORE_FP(reg)                                                                   \
    __asm fxrstor [esp]                                                                            \
    __asm mov esp, reg

// Called by 0x0BF1BC naked trampoline before native shield resolution consumes attacker +0x176.
inline void __stdcall observeNativeShieldStub(const BYTE* attackerBody,
                                              const BYTE* shielderBody) noexcept {
    if ((!g_config.hitboxViewer && !g_config.frameMeter) || !eligible()) {
        return;
    }
    sample_detail::captureValidatedAttack(attackerBody, true);
    if (g_config.frameMeter && attackerBody && shielderBody) {
        const uint8_t atkSide = resolveOwnerSide(attackerBody);
        const uint8_t defSide = resolveOwnerSide(shielderBody);
        if (atkSide < 2u && defSide < 2u && atkSide != defSide) {
            sample_detail::pushContactEvent(atkSide, defSide, false);
        }
    }
}

// Non-zero only inside active Training Mode collision phases (0x07A862 / 0x07A94C) so
// naked observers skip pushad + FXSAVE/FNINIT/FXRSTOR outside Training collision sampling.
inline uint8_t g_trainingObserving = 0;

// 6-byte jump trampoline at 0x0BF1BC (displaced: FE 8E 76 01 00 00 = dec byte ptr [esi+0x176]).
// ESI = attackerBody, EDI = shielderBody. Runs before +0x176 is decremented and +0x15C |= 8.
__declspec(naked) inline void hookShieldObserver() {
    __asm pushfd
    __asm cmp byte ptr [g_trainingObserving], 0
    __asm je skip_shield
    __asm pushad
    TRAINING_SAVE_FP(ebx)
    __asm push edi
    __asm push esi
    __asm call observeNativeShieldStub
    TRAINING_RESTORE_FP(ebx)
    __asm popad
skip_shield:
    __asm popfd
    __asm dec byte ptr [esi + 0x176]
    __asm jmp dword ptr [g_shieldObsReturn]
}

// Called by 0x0C772E / 0x0C7B99 naked trampolines with full GPR/EFLAGS/x87/XMM preserved.
inline void __stdcall observeNativeAttackStub(const BYTE* body, DWORD isThrow) noexcept {
    sample_detail::captureObservedAttack(body, isThrow != 0);
}

// 6-byte jump trampoline at 0x0C772E (displaced: 8B 95 54 FF FF FF = mov edx, [ebp-0xAC]).
__declspec(naked) inline void hookStrikeObserver() {
    __asm pushfd
    __asm cmp byte ptr [g_trainingObserving], 0
    __asm je skip_strike
    __asm pushad
    TRAINING_SAVE_FP(ebx)
    __asm mov eax, dword ptr [ebp - 0xAC]
    __asm push 0
    __asm push eax
    __asm call observeNativeAttackStub
    TRAINING_RESTORE_FP(ebx)
    __asm popad
skip_strike:
    __asm popfd
    __asm mov edx, dword ptr [ebp - 0xAC]
    __asm jmp dword ptr [g_strikeObsReturn]
}

// 6-byte jump trampoline at 0x0C7B99 (displaced: 8B 8D 74 FF FF FF = mov ecx, [ebp-0x8C]).
// CRITICAL: Preserves ZF from 0x0C7B97 (test al, 0Fh) consumed by 0x0C7BA5 (sete).
__declspec(naked) inline void hookThrowObserver() {
    __asm pushfd
    __asm cmp byte ptr [g_trainingObserving], 0
    __asm je skip_throw
    __asm pushad
    TRAINING_SAVE_FP(ebx)
    __asm mov eax, dword ptr [ebp - 0x8C]
    __asm push 1
    __asm push eax
    __asm call observeNativeAttackStub
    TRAINING_RESTORE_FP(ebx)
    __asm popad
skip_throw:
    __asm popfd
    __asm mov ecx, dword ptr [ebp - 0x8C]
    __asm jmp dword ptr [g_throwObsReturn]
}

// Hook 0x07A4B5 -> 0x0D0260: Training Mode init & RESTART (reset all session history).
inline void __cdecl hookTrainInit() {
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kTrainInitTarget)();
    ensureConfigLoaded();
    g_session.reset();
    if (eligible()) {
        g_session.active = true;
    }
}

// Shifts native ATTACK DISPLAY (0x0D1700) inward when Dual Input is active so neither
// left 1P nor right 2P input columns are occluded.
inline DWORD __stdcall adjustAttackDisplayX(DWORD stockX) noexcept {
    if (eligible()) {
        ensureConfigLoaded();
        if (g_config.dualInput) {
            // Stock right = 0x1A4 (420, 200px wide) -> 322 (322..522, 20px clear of 2P at 542..632).
            // Stock left  = 0x00A (10,  200px wide) -> 118 (118..318, 20px clear of 1P at 8..98).
            if (stockX == 0x1A4u) {
                return 322u;
            }
            if (stockX == 0x00Au) {
                return 118u;
            }
        }
    }
    return stockX;
}

// 7-byte jump trampoline at 0x0D1744 (displaced: 0F 44 CE 89 4C 24 2C = cmove ecx,esi; mov [esp+2Ch],ecx).
// Updates both ECX (used directly by COMBO row) and [esp+2Ch] (used by all subsequent rows).
__declspec(naked) inline void hookAttackDisplayPos() {
    __asm cmove ecx, esi
    __asm pushfd
    __asm push eax
    __asm push edx
    __asm push ebp
    TRAINING_SAVE_FP(ebp)
    __asm push ecx
    __asm call adjustAttackDisplayX
    __asm mov ecx, eax
    TRAINING_RESTORE_FP(ebp)
    __asm pop ebp
    __asm pop edx
    __asm pop eax
    __asm popfd
    __asm mov dword ptr [esp + 0x2C], ecx
    __asm jmp dword ptr [g_attackDispReturn]
}

#undef TRAINING_SAVE_FP
#undef TRAINING_RESTORE_FP

// ============================================================================
// Battle Phase Call Hooks (Zero-Cost No-Ops Outside Training Mode)
// ============================================================================

// Hook 0x0D08A0 -> 0x0D1F90: Suppress stock 24-row INPUT DISPLAY whenever either
// Dual Input or stock single-player INPUT DISPLAY is handled by our 16-row 45% renderer.
inline void __cdecl hookStockInputDisplay() {
    if (eligible()) {
        ensureConfigLoaded();
        if (customInputActive()) {
            return;
        }
    }
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kStockInputTarget)();
}

// Hook 0x07A862 -> 0x0AAA10: Large-object (projectile) collision phase.
inline void __cdecl hookObjCollision() {
    bool active = false;
    if (eligible()) {
        ensureConfigLoaded();
        active = g_config.hitboxViewer || g_config.frameMeter;
    }
    if (active) {
        auto& p = g_session.pending;
        p.projAttackCount = 0;
        p.inObjColl = true;
        g_trainingObserving = 1;
    }
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kObjCollTarget)();
    if (active) {
        g_session.pending.inObjColl = false;
        g_trainingObserving = g_session.pending.inFighterColl ? 1 : 0;
    }
}

// Hook 0x0C731E -> 0x0C6F40 (__fastcall void(clashHolder, attackerBody)):
// Inside 0x0C7110 (called from 0x0C7610 before 0x0C772E), otherBody (EDX) is the validated
// attacking body whose attack boxes intersected clashHolder's clash box (boxes[11]).
// Capture its attack evidence BEFORE native applyClash consumes +0x176 and bypasses 0x0C772E!
inline void __fastcall hookApplyAttackClash(BYTE* clashHolder, BYTE* attackerBody) {
    if (g_trainingObserving) {
        sample_detail::captureValidatedAttack(attackerBody, true);
        if (g_config.frameMeter) {
            sample_detail::recordNativeClash(clashHolder, attackerBody);
        }
    }
    reinterpret_cast<void(__fastcall*)(BYTE*, BYTE*)>(mbaacc::gameImage + rva::kClashApplyTarget)(
        clashHolder, attackerBody);
}

// Hook 0x0C754E -> 0x0C6F40 (__fastcall void(selfBody, otherBody)):
// Mutual clash-box vs clash-box (including fighter-vs-fighter, projectile-vs-fighter,
// and projectile-vs-projectile clashes inside 0x0C7360).
inline void __fastcall hookApplyMutualClash(BYTE* selfBody, BYTE* otherBody) {
    if (g_trainingObserving) {
        const auto captureIfUnspent = [](const BYTE* body) noexcept {
            if (body && (isFighterBodyPtr(body) || isLargeObjectBodyPtr(body)) &&
                body[body_off::kHitsRemaining] > 0) {
                sample_detail::captureValidatedAttack(body, true);
            }
        };
        captureIfUnspent(selfBody);
        captureIfUnspent(otherBody);
        if (g_config.frameMeter) {
            sample_detail::recordNativeClash(selfBody, otherBody);
        }
    }
    reinterpret_cast<void(__fastcall*)(BYTE*, BYTE*)>(mbaacc::gameImage + rva::kClashApplyTarget)(
        selfBody, otherBody);
}

// Hook 0x0C61E8 -> 0x0C9350 (__thiscall void(defenderBody)): Contact resolution.
inline void __fastcall hookContactResolve(BYTE* defenderBody, void*) {
    const auto nativeFn =
        reinterpret_cast<void(__thiscall*)(BYTE*)>(mbaacc::gameImage + rva::kContactResolveTarget);
    if (!g_session.pending.simStepped || !g_config.frameMeter || !defenderBody || !eligible()) {
        nativeFn(defenderBody);
        return;
    }
    const uint8_t defSide = defenderBody[body_off::kSide];
    const uint8_t pendingCount =
        std::min<uint8_t>(defenderBody[body_off::kPendingContacts], 8u);
    uint8_t lastAttacker = 0xFFu;
    if (defSide < 2u && defenderBody == activeBody(defSide) && pendingCount > 0) {
        for (uint8_t i = pendingCount; i-- > 0;) {
            const BYTE* atkBody =
                mbaa::load<const BYTE*>(defenderBody, body_off::kPendingAttacker + i * 4u);
            if (!atkBody) {
                continue;
            }
            const uint8_t atkSide = resolveOwnerSide(atkBody);
            if (atkSide < 2u && atkSide != defSide) {
                lastAttacker = atkSide;
                break;
            }
        }
    }

    nativeFn(defenderBody);

    if (lastAttacker < 2u) {
        // Post-C9350 ground truth: guardFlag (+0x177) reflects final guard vs guard-break hit.
        const bool hitOrStun = defenderBody[body_off::kGuardFlag] != 0 ||
                               defenderBody[body_off::kThrown] != 0 ||
                               mbaa::load<int32_t>(defenderBody, body_off::kReactionTimer) != 0 ||
                               defenderBody[body_off::kReactionStage] != 0 ||
                               defenderBody[body_off::kHitstop] != 0;
        if (hitOrStun) {
            sample_detail::pushContactEvent(lastAttacker, defSide, false);
        }
    }
}

// Hook 0x0C56DD & 0x0C5729 -> 0x0C5530 (__thiscall void(body)): Capture raw pre-QA buttons.
inline void __fastcall hookQaExpand(BYTE* body, void*) {
    if (g_session.pending.simStepped && body && customInputActive() && eligible()) {
        if (const unsigned s = sample_detail::matchPendingSide(body); s < 2u) {
            g_session.pending.preButtons[s] = sample_detail::readBodyButtons(body);
            g_session.pending.preButtonsCaptured[s] = true;
        }
    }
    reinterpret_cast<void(__thiscall*)(BYTE*)>(mbaacc::gameImage + rva::kQaExpandTarget)(body);
}

// Hook 0x0C5B96 -> 0x0B8ED0 (__thiscall void(body)): Exact per-actor advancement detection.
inline void __fastcall hookFighterStep(BYTE* body, void*) {
    const auto nativeFn =
        reinterpret_cast<void(__thiscall*)(BYTE*)>(mbaacc::gameImage + rva::kFighterStepTarget);
    if (!g_session.pending.simStepped || !g_config.frameMeter || !body) {
        nativeFn(body);
        return;
    }
    const uint32_t pre330 = mbaa::load<uint32_t>(body, body_off::kAdvanceCounter);
    nativeFn(body);
    const uint32_t post330 = mbaa::load<uint32_t>(body, body_off::kAdvanceCounter);
    if (post330 != pre330) {
        if (const unsigned s = sample_detail::matchPendingSide(body); s < 2u) {
            g_session.pending.actorAdvanced[s] = true;
        }
    }
}

// Hook 0x07A8F2 -> 0x0C5A10: Main simulation step.
inline void __cdecl hookBattleStep() {
    if (eligible()) {
        ensureConfigLoaded();
        const bool inputActive = customInputActive();
        if (!inputActive) {
            clearInputHistory();
        }
        if (inputActive || g_config.hitboxViewer || g_config.frameMeter) {
            g_session.active = true;
            auto& p = g_session.pending;
            p.simStepped = true;
            p.actorAdvanced[0] = p.actorAdvanced[1] = false;
            p.preButtonsCaptured[0] = p.preButtonsCaptured[1] = false;
            p.preButtons[0] = p.preButtons[1] = 0;
            p.fighterAttackCount = 0;
            p.superFreeze = mbaa::load<int32_t>(mbaacc::gameImage, rva::kSuperFreeze) != 0;
            for (unsigned s = 0; s < 2u; ++s) {
                p.preBody[s] = reinterpret_cast<uintptr_t>(activeBody(s));
            }
        }
    }
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kBattleStepTarget)();
}

// Hook 0x07A94C -> 0x0C6040: Fighter collision phase (Strike, Throw).
inline void __cdecl hookFighterCollision() {
    const bool active = g_session.pending.simStepped &&
                        (g_config.hitboxViewer || g_config.frameMeter) && eligible();
    uint8_t preThrown[2]{0, 0};
    const BYTE* preBodies[2]{nullptr, nullptr};
    if (active) {
        auto& p = g_session.pending;
        p.fighterAttackCount = 0;
        p.inFighterColl = true;
        g_trainingObserving = 1;
        if (g_config.frameMeter) {
            for (unsigned s = 0; s < 2u; ++s) {
                preBodies[s] = activeBody(s);
                if (preBodies[s]) {
                    preThrown[s] = preBodies[s][body_off::kThrown];
                }
            }
        }
    }
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kFighterCollTarget)();
    if (active) {
        g_session.pending.inFighterColl = false;
        g_trainingObserving = g_session.pending.inObjColl ? 1 : 0;
        // Detect immediate throw capture (0x0C7A90 resolves directly).
        if (g_config.frameMeter) {
            for (unsigned s = 0; s < 2u; ++s) {
                const BYTE* body = preBodies[s];
                if (body && preThrown[s] == 0 && body[body_off::kThrown] != 0) {
                    sample_detail::pushContactEvent(static_cast<uint8_t>(1u - s),
                                                    static_cast<uint8_t>(s), false);
                }
            }
        }
    }
}

// Hook 0x07A993 -> 0x0C6290: Finalize and commit this tick's Training Mode sample.
inline void __cdecl hookBattlePost() {
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kBattlePostTarget)();
    if (!eligible()) {
        if (g_session.active) {
            g_session.reset();
        }
        return;
    }
    if (!g_session.pending.simStepped) {
        g_session.pending.clearTick();
        g_session.deferred.clear();
        return;
    }
    const BYTE* bodies[2] = {activeBody(0u), activeBody(1u)};
    if (customInputActive()) {
        for (unsigned s = 0; s < 2u; ++s) {
            const BYTE* body = bodies[s];
            if (!body) {
                continue;
            }
            const uint8_t dir = body[body_off::kDisplayDir];
            const uint8_t buttons = g_session.pending.preButtonsCaptured[s]
                                        ? g_session.pending.preButtons[s]
                                        : sample_detail::readBodyButtons(body);
            g_session.input[s].push(dir, buttons);
        }
    } else {
        clearInputHistory();
    }
    sample_detail::TickCommitCache cache{};
    if (g_config.hitboxViewer) {
        sample_detail::commitCollisionSnapshot(bodies, g_config.frameMeter ? &cache : nullptr);
    }
    if (g_config.frameMeter) {
        sample_detail::commitFrameTimeline(bodies, cache);
    } else {
        g_session.deferred.clear();
    }
    g_session.pending.clearTick();
}

// Hook 0x07AA6B -> 0x07AAA0: Submit Training Mode overlays after stock battle HUD draw.
inline void __cdecl hookBattleDraw() {
    reinterpret_cast<void(__cdecl*)()>(mbaacc::gameImage + rva::kBattleDrawTarget)();
    renderOverlay();
}

// ============================================================================
// Lifecycle Hooks (Present & Shutdown)
// ============================================================================

inline void onFramePresent() noexcept {
    if (g_session.active && !eligible()) {
        g_session.reset();
    }
    onPresent();
}

inline void shutdown() noexcept {
    saveConfigIfDirty();
    g_session.reset();
    std::lock_guard<std::mutex> lock(mbaacc::localeDeviceMutex);
    g_renderCache.onDeviceLost();
    g_renderCache.onPresentUnlocked();
}

} // namespace training
