#pragma once
// Continue-screen monochrome mask trampoline (0x0F6142 -> 0x118580).
#include "resume.h"
#include "../../modes/arcade/masks.h"

inline namespace mbaacc {
__declspec(naked) void continueMaskHook() {
    __asm {
        push dword ptr [esp + 24h]
        call drawContinueMask
        ret
    }
}

} // namespace mbaacc
