#pragma once
// Main-menu and story-hub x86 trampolines: root item injection (0x0841EF, 11B),
// submenu page append (0x0847DE, 10B), and action dispatch (0x0852B5, 9B).
#include "resume.h"
#include "../menu_graph.h"

inline namespace mbaacc {
__declspec(naked) void storyRootItemHook() {
    __asm {
        call createStoryRootButton
        mov dword ptr [ebp - 190h], eax
        add ebx, 40h
        lea eax, [ebp - 190h]
        push eax
        mov ecx, ebx
        call dword ptr [storyVecPushAddr]
        push ebx
        call pushExpansionButtons
        mov byte ptr [ebp - 4], 1
        jmp dword ptr [storyRootResume]
    }
}

__declspec(naked) void storySubmenuPageHook() {
    __asm {
        push esi
        push edi
        call appendStorySubmenuPage
        mov dword ptr [esi + 0D4h], 0
        jmp dword ptr [storyPageResume]
    }
}

__declspec(naked) void storyDispatchHook() {
    __asm {
        call handleStoryDispatchAction
        cmp eax, 2
        je vn_consumed
        test eax, eax
        jz fallback
        push edi
        jmp dword ptr [storyLaunchResume]
    fallback:
        mov eax, dword ptr [storyCtxGlobalAddr]
        mov esi, dword ptr [eax]
        add esi, 1Ch
        jmp dword ptr [storyDispatchResume]
    vn_consumed:
        mov eax, 1
        pop esi
        mov esp, ebp
        pop ebp
        ret
    }
}

} // namespace mbaacc
