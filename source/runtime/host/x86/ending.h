#pragma once
// Giant Boss KO pattern trampoline (0x0CA80B, 9B -> resumes 0x0CA930).
#include "../battle_rules.h"
#include "resume.h"
#include "../../modes/arcade/ending.h"

inline namespace mbaacc {
__declspec(naked) void giantBossKoHook() {
    __asm {
        // Restore original MBAC Ver.B Black G666 (CharaNo_027) KO melt-down +
        // 10-burst explosion sequence (PAT 33 -> PAT 109 -> PAT 110) instead of
        // GiantFlag=1 PAT 44/45 (which are Backdash / Air Forward Dash in g_chaos.ha6).
        pushfd
        cmp byte ptr [edi + 1], 27
        jne native_giant_ko
        pushad
        mov ebx, esp
        sub esp, 210h
        and esp, -16
        fxsave [esp]
        fninit
        mov dword ptr [esp + 512], 1F80h
        ldmxcsr [esp + 512]
        cld
        call useMbacGiantKo
        fxrstor [esp]
        mov esp, ebx
        test al, al
        popad
        jz native_giant_ko
        mov ecx, 33
    native_giant_ko:
        popfd
        mov dword ptr [esp + 3Ch], ecx
        jmp dword ptr [giantBossKoResume]
    }
}

} // namespace mbaacc
