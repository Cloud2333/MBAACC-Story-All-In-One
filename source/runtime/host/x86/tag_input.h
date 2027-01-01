#pragma once
// Battle input dispatch trampoline (kTagBattleInputCalls -> 0x0C2F10): routes
// TEAM mode to teamHumanInput, otherwise wraps stock input with TAG processing.
#include "../../modes/tag/input.h"

inline namespace mbaacc {
__declspec(naked) void tagBattleInputHook() {
    // 0x4C2F10: ecx=port, edx=&dir, stack=[ioButtons, outReleased, facing, flipDir], caller cleans 0x10.
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        je tag_input_path
        jmp teamHumanInput
    tag_input_path:
        push ecx                       ; save port (+4)
        push dword ptr [esp + 20]      ; flipDir
        push dword ptr [esp + 20]      ; facing
        push dword ptr [esp + 20]      ; outReleased
        push dword ptr [esp + 20]      ; ioButtons
        mov eax, gameImage
        add eax, kTagBattleInputTarget
        call eax
        add esp, 16
        pop ecx                        ; restore port
        cmp dword ptr [g_tagBattleFlag], 0
        je done_input
        push eax
        push dword ptr [esp + 12]      ; outReleased
        push dword ptr [esp + 12]      ; ioButtons
        push ecx                       ; port
        call processTagBattleInput
        pop eax
    done_input:
        ret
    }
}

} // namespace mbaacc
