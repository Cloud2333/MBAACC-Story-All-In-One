#pragma once
// D3D9 device lifecycle trampolines: Present (0x10F2E4, 8B) and Reset (0x10F47E, 5B).
#include "resume.h"
#include "../frame_dispatch.h"

inline namespace mbaacc {
__declspec(naked) void presentHook() {
    __asm {
        pushad
        push eax
        call onD3dPresent
        popad
        mov ecx, dword ptr [eax]
        push 0
        push eax
        call dword ptr [ecx + 44h]
        pushad
        push dword ptr [edi+4]
        push eax
        call afterPresent
        popad
        jmp dword ptr [presentResume]
    }
}

__declspec(naked) void resetHook() {
    __asm {
        pushad
        call onD3dBeforeReset
        popad
        mov edx, dword ptr [ecx]
        call dword ptr [edx + 40h]
        pushad
        push eax
        call afterReset
        popad
        jmp dword ptr [resetResume]
    }
}

} // namespace mbaacc
