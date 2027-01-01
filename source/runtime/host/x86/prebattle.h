#pragma once
// Prebattle intro x86 trampolines registered in host/registration/prebattle.h:
//   0x0C1BC1 (if21Hook), 0x0C0F9B (if8Hook), 0x0C2034 (if32Hook),
//   0x0B63E3 -> 0x0BFA40 (opponentHook), 0x0B646A (voiceHook),
//   0x0A9AFA / 0x0C62EA (singleEffectHook / fourEffectHook),
//   0x0CB652 (exitHook), 0x09FEBD -> 0x073030 (seListHook).
#include "../../modes/prebattle/effects.h"

inline namespace mbaacc {
namespace intro {
DWORD if21Next{}, ifExit{}, ifHit{}, ifForce{}, if8Next{}, if32Next{};
DWORD stockOpponent{}, voiceNext{}, efSingle{}, efSingleEnd{}, efFour{}, efFourEnd{};
DWORD curtainNext{}, curtainSkip{}, stockSeList{};

// 0x0C1BC1 (6B): script IF21 prebattle condition override.
__declspec(naked) void if21Hook() {
    __asm {
        pushfd
        cmp byte ptr [g_introHot], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call condition
        cmp eax, Miss
        je missPath
        cmp eax, Hit
        je hitPath
        cmp eax, Force
        je forcePath
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp original
    inactive:
        popfd
    original:
        jnz rejected
        jmp dword ptr [if21Next]
    missPath:
    }
    MBAACC_RESTORE_STATE
    __asm {
    rejected:
        jmp dword ptr [ifExit]
    hitPath:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [ifHit]
    forcePath:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [ifForce]
}

__declspec(naked) void if8Hook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call condition
        cmp eax, Force
        je forcePath
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        mov ecx, [esi+8]
        cmp ecx, eax
        jmp dword ptr [if8Next]
    forcePath:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [ifForce]
}

__declspec(naked) void if32Hook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call mirror
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        test edi, edi
        jz rejected
        jmp dword ptr [if32Next]
    rejected:
        jmp dword ptr [ifExit]
    }
}

__declspec(naked) void opponentHook() {
    __asm {
        pushfd
        cmp byte ptr [g_introHot], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call directedSound
        test eax, eax
        jz passthrough
    }
    MBAACC_RESTORE_STATE
    __asm {
        ret
    passthrough:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [stockOpponent]
    inactive:
        popfd
        jmp dword ptr [stockOpponent]
    }
}

__declspec(naked) void voiceHook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push ebp
        call remapSound
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        add eax, 190h
        jmp dword ptr [voiceNext]
    }
}

#define INTRO_EFFECT_HOOK(Name, ContAddr, EndAddr) \
__declspec(naked) void Name() { \
    __asm cmp byte ptr [g_introHot], 0 \
    __asm je original \
    MBAACC_SAVE_STATE \
    __asm push eax \
    __asm push esi \
    __asm call effects \
    __asm test eax, eax \
    __asm jnz replaced \
    MBAACC_RESTORE_STATE \
    __asm original: \
    __asm cmp byte ptr [eax+41h], 0 \
    __asm jbe done \
    __asm jmp dword ptr [ContAddr] \
    __asm replaced: \
    MBAACC_RESTORE_STATE \
    __asm done: \
    __asm jmp dword ptr [EndAddr] \
}

INTRO_EFFECT_HOOK(singleEffectHook, efSingle, efSingleEnd)
INTRO_EFFECT_HOOK(fourEffectHook, efFour, efFourEnd)
#undef INTRO_EFFECT_HOOK

__declspec(naked) void exitHook() {
    __asm {
        cmp byte ptr [g_introHot], 0
        je original
    }
    MBAACC_SAVE_STATE
    __asm {
        push esi
        push eax
        call closeCurtain
    }
    MBAACC_RESTORE_STATE
    __asm {
    original:
        test eax, eax
        jnz skipped
        cmp esi, 4
        jmp dword ptr [curtainNext]
    skipped:
        jmp dword ptr [curtainSkip]
    }
}

__declspec(naked) void seListHook() {
    __asm {
        pushfd
        cmp dword ptr [g_introLoading], 0
        je inactive
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        push dword ptr [ebp+2Ch]
        push dword ptr [ebp+28h]
        push ecx
        call enterPrebattleSound
        test eax, eax
        jz passthrough
    }
    MBAACC_RESTORE_STATE
    __asm {
        // 473030 takes ECX plus two caller-cleaned arguments and a pad.
        push dword ptr [esp+0Ch]
        push dword ptr [esp+0Ch]
        push dword ptr [esp+0Ch]
        call dword ptr [stockSeList]
        add esp, 0Ch
    }
    MBAACC_SAVE_STATE
    __asm call leavePrebattleSound
    MBAACC_RESTORE_STATE
    __asm {
        ret
    passthrough:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [stockSeList]
    inactive:
        popfd
        jmp dword ptr [stockSeList]
    }
}

} // namespace intro
} // namespace mbaacc
