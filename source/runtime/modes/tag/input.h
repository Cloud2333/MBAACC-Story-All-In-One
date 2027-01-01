#pragma once
// Battle input virtual-'F' channel injection, 13-point swap eligibility checks, and CPU AI tag triggers.
#include "loader.h"
#include "../netplay/rollback_control.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Virtual 'F' Channel Injection
// ---------------------------------------------------------------------------

void __stdcall processTagBattleInput(DWORD port, DWORD* ioButtons, DWORD* outReleased) noexcept {
    if (mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kRecording) == 2u) {
        return; // replay playback uses recorded F
    }

    const BYTE* body = reinterpret_cast<const BYTE*>(ioButtons) - 0x2E8;
    const uint32_t side = body[0x2F0] & 1u;
    if (body != tagFighterBody(tagTeamInfo(side)[0] & 3u)) {
        return; // track active fighter only
    }

    if (auto* tx = netplay::rollback::Transaction::current; tx && tx->diagnostic) {
        auto& h = tx->state.history;
        const auto mask = static_cast<BYTE>(1u << side);
        *ioButtons &= ~0x20020u;
        *outReleased &= ~0x20u;
        if (h.heldF & mask) {
            *ioButtons |= 0x20000u | ((h.deliveredF & mask) ? 0u : 0x20u);
            h.deliveredF |= mask;
        } else if (h.deliveredF & mask) {
            *outReleased |= 0x20u;
            h.deliveredF &= static_cast<BYTE>(~mask);
        }
        return;
    }
    if (online().battle().virtualF(side, *ioButtons, *outReleased)) {
        return;
    }
    const auto& bind = activeTagBinding(side);
    if (bind.kind == tag::TagBindKind::Preset22D) {
        return;
    }

    const uint8_t physHeld = static_cast<uint8_t>((*ioButtons >> 12) & 0x1Fu); // A,B,C,D,E
    const bool hadSuppress = g_tag.suppressMask[side] != 0u;
    g_tag.suppressMask[side] &= physHeld;

    bool tagHeld = false;
    bool chordBind = false;
    const uint32_t p = port & 1u;
    auto checkChord = [&](uint8_t testMask, uint8_t reqMask) noexcept {
        chordBind = true;
        if ((physHeld & testMask) == reqMask) {
            tagHeld = true;
            g_tag.suppressMask[side] |= reqMask;
        }
    };
    auto fnHeld = [&](size_t fnOffset) noexcept {
        const BYTE* inputMgr = mbaa::load<const BYTE*>(gameImage, mbaa::rva::input::kManager);
        return inputMgr && (inputMgr[0x518 + p * 0x2C + fnOffset] & 1u) != 0u;
    };

    switch (bind.kind) {
    case tag::TagBindKind::PresetBC:
        // Require A unpressed so A+B+C (Heat / Blood Heat) is never hijacked by B+C tag.
        checkChord(0x07u, 0x06u);
        break;
    case tag::TagBindKind::PresetCD:
        checkChord(0x0Cu, 0x0Cu);
        break;
    case tag::TagBindKind::PresetDE:
        checkChord(0x18u, 0x18u);
        break;
    case tag::TagBindKind::PresetQA:
        checkChord(0x10u, 0x10u);
        break;
    case tag::TagBindKind::PresetFN1:
        tagHeld = fnHeld(4);
        break;
    case tag::TagBindKind::PresetFN2:
        tagHeld = fnHeld(5);
        break;
    case tag::TagBindKind::CustomKey:
        tagHeld = bind.dikCode >= 1u && bind.dikCode < 256u &&
                  mbaa::input::dikHeld(gameImage, bind.dikCode);
        break;
    case tag::TagBindKind::CustomPad:
        tagHeld = bind.padButton >= 0 && bind.padButton < 32 &&
                  mbaa::input::buttonHeld(gameImage, p, static_cast<unsigned>(bind.padButton),
                                          activeTagConfig().matchup != tag::Matchup::P1VsP2);
        break;
    default:
        break;
    }

    if (chordBind || hadSuppress) {
        const uint8_t effHeld = physHeld & static_cast<uint8_t>(~g_tag.suppressMask[side]);
        const uint8_t effPressed =
            effHeld & static_cast<uint8_t>(~g_tag.prevUnsuppressedHeld[side]);
        const uint8_t effReleased =
            g_tag.prevUnsuppressedHeld[side] & static_cast<uint8_t>(~effHeld);
        g_tag.prevUnsuppressedHeld[side] = effHeld;

        *ioButtons = (*ioButtons & ~0x0003F03Fu) | (static_cast<DWORD>(effHeld) << 12) |
                     static_cast<DWORD>(effPressed);
        *outReleased = (*outReleased & ~0x3Fu) | static_cast<DWORD>(effReleased);
    } else {
        // Non-chord binds leave A..E completely untouched; only clear virtual 'F' before re-injecting.
        g_tag.prevUnsuppressedHeld[side] = physHeld;
        *ioButtons &= ~0x00020020u;
        *outReleased &= ~0x00000020u;
    }

    // Inject virtual 6th button channel 'F' (0x20000 held / 0x20 pressed / 0x20 released).
    if (tagHeld) {
        *ioButtons |= 0x00020000u | (g_tag.prevVirtualF[side] ? 0u : 0x00000020u);
    } else if (g_tag.prevVirtualF[side]) {
        *outReleased |= 0x00000020u;
    }
    g_tag.prevVirtualF[side] = tagHeld ? 1u : 0u;
}

// ---------------------------------------------------------------------------
// Fighter State & Swap Eligibility Validation
// ---------------------------------------------------------------------------
// Reject stale links before dereferencing host pointers during slot load/teardown.
inline bool tagFighterReady(const BYTE* body) noexcept {
    const BYTE* slotPtr = *reinterpret_cast<BYTE* const*>(body + 0x324);
    return slotPtr == body - 4 && slotPtr[0] && *reinterpret_cast<void* const*>(body + 0x31C) &&
           *reinterpret_cast<void* const*>(slotPtr + 0x33C);
}

inline bool tagPairReady(const BYTE* body, const BYTE* partner) noexcept {
    return body && body[0] < 4u && body == tagFighterBody(body[0]) &&
           partner == tagFighterBody(body[0] ^ 2u) &&
           *reinterpret_cast<BYTE* const*>(body + 0x328) == partner &&
           *reinterpret_cast<BYTE* const*>(partner + 0x328) == body && tagFighterReady(body) &&
           tagFighterReady(partner);
}

inline bool tagInThrow(const BYTE* body) noexcept {
    // +2CC alone can survive a normal release (0x0B3A40).
    return body[0x172] != 0u || *reinterpret_cast<void* const*>(body + 0x2C0) != nullptr;
}

inline bool tagThrowBlocksSwap(uint32_t side, const BYTE* active, const BYTE* partner) noexcept {
    return tagInThrow(active) || tagInThrow(partner) ||
           tagInThrow(tagFighterBody(tagTeamInfo(side ^ 1u)[0]));
}

inline bool tagSwapPending(DWORD state) noexcept {
    return state == 0xC8u || state == 0xFEu || state == 0xFFu || state == 0x100u;
}

inline bool tagRoundNotActive() noexcept {
    const DWORD koFlag = *reinterpret_cast<const DWORD*>(gameImage + 0x1C5140);
    return gameImage[0x1CA79A] != 0u || (koFlag != 0u && koFlag != 0xFFu);
}

inline bool tagSuperFrozen() noexcept {
    return gameImage[0x1C513F] != 0u ||
           i18n::readUnaligned<DWORD>(gameImage + 0x1C9C60) != 0u;
}

bool canFighterExecuteTagNow(BYTE* body, BYTE** outFrameInfo = nullptr) noexcept {
    if (!body) {
        return false;
    }
    // 1-3. Active fight phase only, no Superflash/Arc Drive freeze, no KO Slow-Mo / Self Dead
    //      (0x5C5140 == 0xFF is Final Draw extra round -> allowed!).
    if (tagRoundNotActive() || tagSuperFrozen() || body[0x1B2] != 0u) {
        return false;
    }
    if (*reinterpret_cast<const uint16_t*>(body + 0x194) == 0x2711u) {
        return false;
    }
    // 4. Partner exists, loaded, and alive
    const uint32_t teamIdx = body[0x2F0] & 1u;
    const DWORD* team = tagTeamInfo(teamIdx);
    if (team[3] == 0u || team[1] != 0u) {
        return false; // requires partner & Tag Ready
    }
    BYTE* partner = *reinterpret_cast<BYTE**>(body + 0x328);
    if (!tagPairReady(body, partner) || partner[0x1B2] != 0u) {
        return false;
    }
    // 5. Grounded (Standing == 0 or Crouching == 2)
    BYTE* anim = *reinterpret_cast<BYTE**>(body + 0x31C);
    BYTE* frameInfo = anim ? *reinterpret_cast<BYTE**>(anim + 0x38) : nullptr;
    if (!frameInfo || (frameInfo[0x0C] != 0u && frameInfo[0x0C] != 2u)) {
        return false;
    }
    // 6. No Hitstun / Untechable / Blockstun / Shield / Guard Crush
    if (body[0x177] != 0u || body[0x1AC] != 0u) {
        return false;
    }
    if (body[0x16C] != 0u || body[0x17F] != 0u ||
        *reinterpret_cast<const int32_t*>(body + 0x168) > 0 || body[0x19E] != 0u ||
        body[0x313] != 0u) {
        return false;
    }
    if (*reinterpret_cast<const int32_t*>(body + 0xC8) == 2) {
        return false;
    }
    // 7. No Throw Attacker / Victim / Hitstop (+16E) / Hit-reaction (+1A8) / Full Moon Charge
    if (tagThrowBlocksSwap(teamIdx, body, partner)) {
        return false;
    }
    if (body[0x16E] != 0u) {
        return false;
    }
    if (*reinterpret_cast<const int32_t*>(body + 0x1A8) != 0) {
        return false;
    }
    if (*reinterpret_cast<const DWORD*>(body + 0x0C) == 0x109u) {
        return false;
    }
    // 8. Strictly neutral or normal/special cancelable (0x0BA9F0: ECX=body, DL=mode, plain ret -> __fastcall!)
    const auto canCancel = reinterpret_cast<int(__fastcall*)(BYTE*, int)>(gameImage + 0x0BA9F0);
    if (canCancel(body, 0) != 1 && canCancel(body, 1) != 1) {
        return false;
    }
    if (outFrameInfo) {
        *outFrameInfo = frameInfo;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Human Command Detection & CPU AI Tag Triggers
// ---------------------------------------------------------------------------

inline int tryCommitTagSwitch(BYTE* body) noexcept {
    const int ok = reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagTrySwitchTarget)(body);
    if (ok) {
        tagTeamInfo(body[0x2F0] & 1u)[2] = 0u;
        BYTE* slotPtr = *reinterpret_cast<BYTE**>(body + 0x324);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0C3FB0)(slotPtr + 0x3E8);
    }
    return ok;
}

inline bool tagBodyCanHeat(const BYTE* body, const BYTE* frameInfo) noexcept {
    return frameInfo && frameInfo[0x11] == 1u &&
           (body[0xE4] == 2u ||
            (body[0xE4] == 0u && i18n::readUnaligned<int32_t>(body + 0xDC) >= 10000));
}

int __fastcall tagDetectHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagDetectTarget)(body);
    }

    if (!body) {
        return 0;
    }
    // Consume stock command dispatch while tag-out is pending so AI/player attacks (0x7530) never overwrite TagOut (0x270F)!
    const uint32_t side = body[0x2F0] & 1u;
    const DWORD curState = tagTeamInfo(side)[1];
    if (tagSwapPending(curState)) {
        return 1;
    }
    // CPU slots tag via tagAiTrySwitchHook; skip player command parsing/canCancel for CPU.
    if (body[3] != 0u) {
        return 0;
    }

    // Validate eligibility once BEFORE matching commands (also blocks Battle Init pre-run!).
    BYTE* frameInfo = nullptr;
    if (!canFighterExecuteTagNow(body, &frameInfo)) {
        return 0;
    }

    const auto& bind = activeTagBinding(side);
    BYTE* slotPtr = *reinterpret_cast<BYTE**>(body + 0x324);

    // Stock 0x0C30C0..0x0C30F1 writes digits as 0..9, preserves ASCII buttons and
    // appends FF. The matcher takes cmdBuf+4, i.e. just these token sequences.
    static constexpr BYTE kVirtualF[] = {'F', 0xFF};
    static constexpr BYTE k22D[] = {0, 2, 0, 2, 'D', 0xFF};
    static constexpr BYTE k222D[] = {0, 2, 0, 2, 0, 2, 'D', 0xFF};
    const auto prepCmdBuf = reinterpret_cast<int(__fastcall*)(BYTE*)>(gameImage + 0x0C45C0);
    const auto matchCmd =
        reinterpret_cast<int(__fastcall*)(BYTE*, const BYTE*)>(gameImage + 0x0C4480);
    prepCmdBuf(slotPtr);

    bool triggered = false;
    if (bind.kind == tag::TagBindKind::Preset22D && !online().ownsBattle() &&
        !(netplay::rollback::Transaction::current &&
          netplay::rollback::Transaction::current->diagnostic)) {
        if (tagBodyCanHeat(body, frameInfo)) {
            if (matchCmd(slotPtr, k222D)) {
                return 0;
            }
        }
        triggered = matchCmd(slotPtr, k22D) != 0;
    } else {
        triggered = matchCmd(slotPtr, kVirtualF) != 0;
    }
    if (!triggered) {
        return 0;
    }
    return tryCommitTagSwitch(body);
}

DWORD __fastcall tagAiTagTypeHook(DWORD charId) {
    if (isTagBattleActive()) {
        return 1u;
    }
    return reinterpret_cast<DWORD(__fastcall*)(DWORD)>(gameImage + kTagAiTagTypeTarget)(charId);
}

// The CPU ownership bit belongs to the native body, not its current
// position on the bench. Read the active fighter's gauge for local 22D.
bool tagHeatAvailable(unsigned side) noexcept {
    const auto slot = tagTeamInfo(side)[0];
    if (slot >= 4 || (slot & 1u) != side || !*tagFighterSlot(slot)) {
        return false;
    }
    const auto* body = tagFighterBody(slot);
    const auto* anim = i18n::readUnaligned<const BYTE*>(body + 0x31C);
    const auto* frame = anim ? i18n::readUnaligned<const BYTE*>(anim + 0x38) : nullptr;
    return tagBodyCanHeat(body, frame);
}

int __fastcall tagAiTrySwitchHook(BYTE* body, void*) {
    if (!isTagBattleActive()) {
        return reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagTrySwitchTarget)(body);
    }
    if (!canFighterExecuteTagNow(body)) {
        return 0;
    }
    const BYTE* partner = *reinterpret_cast<const BYTE* const*>(body + 0x328);
    const int32_t maxHp = *reinterpret_cast<const int32_t*>(gameImage + 0x1C5108);
    const int32_t selfHp = *reinterpret_cast<const int32_t*>(body + 0xB8);
    const int32_t redHp = *reinterpret_cast<const int32_t*>(body + 0xBC);
    const int32_t partHp = *reinterpret_cast<const int32_t*>(partner + 0xB8);
    if (!tag::shouldCpuTagOut(selfHp, redHp, partHp, maxHp)) {
        return 0;
    }
    return tryCommitTagSwitch(body);
}
} // namespace mbaacc
