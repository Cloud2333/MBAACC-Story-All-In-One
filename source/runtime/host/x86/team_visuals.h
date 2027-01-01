#pragma once
// TEAM/TAG visual overlay trampolines: CSS ring clamp (kTeamRingCalls) and
// flat-submit overlay fitting / silent-rollback fast-exit (0x06D4DD).
#include "../../modes/team/visuals.h"

inline namespace mbaacc {
__declspec(naked) void teamRingHook() {
    MBAACC_SAVE_STATE
    __asm {
        lea ecx, [ebp + 40]
        call teamClampRing
    }
    MBAACC_RESTORE_STATE
    __asm { jmp dword ptr [g_tmRotate] }
}

__declspec(naked) void teamCssSubmitHook() {
    using netplay::rollback::silentThread;
    __asm {
        pushfd
        cmp dword ptr [silentThread], 0
        je continueNative
        push eax
        mov eax, fs:[24h]
        cmp eax, dword ptr [silentThread]
        pop eax
        jne continueNative
        popfd
        ret
    continueNative:
        // Only installed on 06D4DD (flat path through frameless 06D420).
        // Fast-exit unless TAG/TEAM is active and bucket is 0x32 or 0x33.
        push eax
        mov eax, [g_teamCircuit]
        or eax, [g_tagBattleFlag]
        jz pass
        lea eax, [edx - 32h]
        cmp eax, 1
        ja pass
        mov eax, [esp + 30h]
        sub eax, gameImage
        cmp eax, 06C24Fh
        jne pass
        mov eax, [ebp + 4]
        sub eax, gameImage
        // 102B60's name, color and Moon quads, excluding the command list.
        cmp eax, 102C47h
        jb pass
        cmp eax, 102E94h
        ja pass
        pop eax
        popfd
    }
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, [ebp + 40]
        call teamFitOverlayGeometry
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [g_tmSubmit]
    pass:
        pop eax
        popfd
        jmp dword ptr [g_tmSubmit]
    }
}

} // namespace mbaacc
