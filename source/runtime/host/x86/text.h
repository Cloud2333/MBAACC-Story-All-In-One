#pragma once
// Korean bitmap-font layout inline-call trampolines:
//   0x06FF6F (korCommandListStepHook), 0x0DD0A4 (korWinStepHook),
//   0x115140 (korStoryBreakHook), 0x1151F4 (korStoryStepHook),
//   0x114FF4 (korStoryXHook), 0x1153B2 (korStoryTriangleHook).
#include "resume.h"
#include "../../i18n/kor_metrics.h"

inline namespace mbaacc {
__declspec(naked) void korCommandListStepHook() {
    __asm {
        pushfd
        pushad
        mov ebx, esp
        mov ecx, dword ptr [ebp + 0x0C]
        mov edx, edi
        movzx eax, word ptr [ebx + 0x52]
        sub esp, 528
        and esp, -16
        fxsave [esp]
        fninit
        cld
        push eax
        push esi
        call korCommandListAdvance
        add dword ptr [ebx + 0x38], eax
        fxrstor [esp]
        mov esp, ebx
        popad
        popfd
        ret
    }
}

__declspec(naked) void korWinStepHook() {
    __asm {
        push ecx
        push edx
        movzx ecx, word ptr [esp + 48h]  // original +3C, return PC and two pushes
        mov edx, edi
        call winScreenStep
        pop edx
        pop ecx
        add esi, eax                     // preserve EDI for the next quad
        mov eax, dword ptr [esp + 30h]   // original +2C, stock source step
        ret
    }
}

__declspec(naked) void korStoryBreakHook() {
    __asm {
        pushfd
        pushad
        lea ecx, [ebp - 1Ch]
        mov edx, 0D0Ah
        call updateKorStoryX
        popad
        popfd
        mov dword ptr [ebp - 18h], 0
        ret
    }
}

__declspec(naked) void korStoryStepHook() {
    __asm {
        pushfd
        pushad
        lea ecx, [ebp - 1Ch]
        movzx edx, word ptr [ebp - 4Ch]
        call updateKorStoryX
        popad
        popfd
        inc dword ptr [ebp - 18h]        // INC preserves the incoming CF
        mov edx, dword ptr [ebp - 14h]
        ret
    }
}

__declspec(naked) void korStoryXHook() {
    __asm {
        push edx
        push dword ptr [ebp - 1Ch]
        mov edx, dword ptr [ebp - 18h]
        mov ecx, ebx
        call storyScreenOffset
        mov edx, dword ptr [edi - 20h]
        mov ecx, dword ptr [ebp - 18h]
        mov edi, eax
        mov eax, edx
        pop edx
        mov dword ptr [ebp - 40h], eax
        add edi, eax                     // stock 00515004 adds the screen offset
        ret
    }
}

__declspec(naked) void korStoryTriangleHook() {
    __asm {
        push eax
        push ecx
        push edx
        push dword ptr [ebp - 1Ch]
        mov edx, esi
        mov ecx, ebx
        call storyScreenOffset
        mov ebx, eax
        pop edx
        pop ecx
        pop eax
        add ebx, dword ptr [edi - 20h]   // stock 005153D2 adds [ebp-20]
        ret
    }
}

} // namespace mbaacc
