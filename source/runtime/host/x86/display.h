#pragma once
// Display & resolution x86 trampolines: FillD3dParams (0x11952B -> 0x0F3180),
// live backbuffer size (0x039D5B, 16B), and Alt+Enter toggle (0x03904B, 10B).
#include "../../platform/display.h"

inline namespace mbaacc {
__declspec(naked) void fillD3dParamsHook() {
    __asm {
        push edx
        call dword ptr [originalFillD3dParams]
        push eax
        push dword ptr [esp + 4]
        call adjustD3dParams
        add esp, 4
        pop eax
        pop edx
        ret
    }
}

__declspec(naked) void liveBackBufferHook() {
    __asm {
        pushfd
        pushad
        lea edx, [ebp - 4Ch]
        lea eax, [ebp - 50h]
        mov ebx, esp
        sub esp, 210h
        and esp, -16
        fxsave [esp]
        fninit
        mov dword ptr [esp + 512], 1F80h
        ldmxcsr [esp + 512]
        cld
        push edx
        push eax
        push ecx
        call resolveLiveBackBufferSize
        fxrstor [esp]
        mov esp, ebx
        popad
        popfd
        jmp dword ptr [liveBackBufferResume]
    }
}

__declspec(naked) void altEnterHook() {
    __asm {
        pushfd
        pushad
        mov ebx, esp
        sub esp, 210h
        and esp, -16
        fxsave [esp]
        fninit
        mov dword ptr [esp + 512], 1F80h
        ldmxcsr [esp + 512]
        cld
        call handleAltEnter
        fxrstor [esp]
        mov esp, ebx
        popad
        popfd
        jmp dword ptr [altEnterResume]
    }
}

} // namespace mbaacc
