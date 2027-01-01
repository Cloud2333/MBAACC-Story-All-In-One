#pragma once
// Extended stage-select trampolines: stage cursor filter (0x0E2968, 7B) and
// stage title flag check (0x0E2E30, 7B inline call).
#include "resume.h"
#include "../../modes/arcade/stage.h"

inline namespace mbaacc {
__declspec(naked) void extendedStageCursor() {
    __asm {
        cmp byte ptr [onlineCarousel], 0
        je localStages
        cmp ecx, 100
        jae skipStage
        cmp byte ptr [onlineStages+ecx], 0
        je skipStage
        jmp allowStage
    localStages:
        cmp ecx, 99
        je skipStage
        cmp ecx, 60
        jl allowStage

        mov edx, dword ptr [gameImage]
        cmp dword ptr [edx + 0F1EE00h], 0
        jne allowStage
        cmp dword ptr [edx + 0F1EE04h], 0
        jne allowStage
        cmp dword ptr [edx + 0F1EDDCh], 0
        jne skipStage

    allowStage:
        jmp dword ptr [stageAccept]
    skipStage:
        jmp dword ptr [stageSkip]
    }
}

__declspec(naked) void stageTitleCheck() {
    __asm {
        push eax
        push ecx
        push edx
        pushfd
        pop edx
        mov ecx, esi
        call stageTitleFlags
        push eax
        popfd
        pop edx
        pop ecx
        pop eax
        ret
    }
}

} // namespace mbaacc
