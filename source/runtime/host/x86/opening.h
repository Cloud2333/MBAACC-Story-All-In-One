#pragma once
// Opening movie selection trampoline (0x0DAF70, 11B -> calls native 0x119960).
#include "resume.h"
#include "../../modes/arcade/openings.h"

inline namespace mbaacc {
using special::movie::receipt;

__declspec(naked) void opMoviePlayHook() {
    __asm {
        push ecx
        call selectRandomOpMovie
        pop ecx
        push ecx
        push eax
        call dword ptr [opMoviePlayFunc]
        call receipt
        jmp dword ptr [opMovieResume]
    }
}

} // namespace mbaacc
