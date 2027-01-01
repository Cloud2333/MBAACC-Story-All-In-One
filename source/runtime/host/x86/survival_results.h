#pragma once
// Survival win-demo header-quad suppression trampoline (kSurvivalWinHeaderSuppressCalls).
#include "../../modes/survival/results.h"

inline namespace mbaacc {
__declspec(naked) void survivalSuppressWinHeaderQuad() {
    __asm {
        push ecx
        push edx
        call shouldSuppressWinHeaderQuad
        pop edx
        pop ecx
        test al, al
        jnz skip_draw
        jmp dword ptr [gameDrawQuad]
    skip_draw:
        xor eax, eax
        ret
    }
}

} // namespace mbaacc
