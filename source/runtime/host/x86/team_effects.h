#pragma once
// TEAM mode pool-exhaustion guards for inlined effect/impact scans (EffectA..C,
// Impact) and transient visual-descriptor emitters (central allocator + VisualA..F),
// routing overflow to isolated scratch descriptors without recycling live objects.
#include "team.h"

inline namespace mbaacc {
// 0AB730 already returns null to its sole, checked caller (0AB836). The four
// inlined scans instead need native failure exits. Never recycle live objects.
// The first JL in each guard consumes the comparison flags from the scan.
DWORD g_teamPoolDrops[11]{};
#define TEAM_EFFECT_GUARD(name, reg, counter) \
    DWORD g_tm##name##Loop{}, g_tm##name##Stock{}, g_tm##name##Drop{}; \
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
DWORD g_tmVisualChecked1{}, g_tmVisualChecked2{}, g_tmVisualChecked3{};
DWORD g_tmVisualLoop{}, g_tmVisualDrop{}, g_tmVisualChargeNext{};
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
    DWORD g_tm##name##Loop{}, g_tm##name##Stock{}, g_tm##name##Drop{}; \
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
} // namespace mbaacc
