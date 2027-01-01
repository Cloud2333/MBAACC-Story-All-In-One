#pragma once
// Survival ranking score-row trampolines (top-1 and sub-rank post-draw hooks).
#include "../../modes/survival/ranking.h"

inline namespace mbaacc {
__declspec(naked) void survivalRankTop1ScoreHook() {
    __asm {
        push ecx
        push dword ptr [esp + 12]
        push dword ptr [esp + 12]
        mov eax, gameImage
        add eax, kSurvivalRankTop1ScoreTarget
        call eax
        add esp, 8
        pop ecx
        push ecx
        call afterSurvivalRankTop1Score
        ret
    }
}

__declspec(naked) void survivalRankSubScoreHook() {
    // Caller 0x50CD5B has EAX = &(entries[rowIdx].name), ECX = baseX, EDX = baseY,
    // stack = [scoreLo, scoreHi, alpha, zOrder] (caller cleans stack!).
    __asm {
        push eax                  ; +4:  entryNamePtr
        push edx                  ; +8:  baseY
        push ecx                  ; +12: baseX
        push dword ptr [esp + 28] ; +16: zOrder  (orig +16 + 12 = +28)
        push dword ptr [esp + 28] ; +20: alpha   (orig +12 + 16 = +28)
        push dword ptr [esp + 28] ; +24: scoreHi (orig +8  + 20 = +28)
        push dword ptr [esp + 28] ; +28: scoreLo (orig +4  + 24 = +28)
        mov eax, gameImage
        add eax, kSurvivalRankSubScoreTarget
        call eax
        add esp, 16               ; back to +12 ([esp+0]=baseX, [esp+4]=baseY, [esp+8]=entryNamePtr, [esp+12]=ret, [esp+16..28]=args)
        push dword ptr [esp + 28] ; zOrder  (orig +16 + 12 = +28)
        push dword ptr [esp + 28] ; alpha   (orig +12 + 16 = +28)
        push dword ptr [esp + 12] ; baseY   (+4 + 8 = +12)
        push dword ptr [esp + 12] ; baseX   (+0 + 12 = +12)
        push dword ptr [esp + 24] ; entryNamePtr (+8 + 16 = +24)
        call afterSurvivalRankSubScore
        add esp, 12
        ret
    }
}

} // namespace mbaacc
