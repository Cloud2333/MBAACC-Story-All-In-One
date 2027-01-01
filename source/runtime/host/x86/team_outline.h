#pragma once
// TEAM battle outline 4-hook fast-path trampolines (0x072073 primary submit,
// 0x08AEBE queue flush, 0x1116A8 UI-boundary batch append, 0x1116B4 final flush).
// No work on unarmed calls except the flags-preserving test and tail jump.
// A wrapper's native call sees the original registers/flags/FP environment.
// Save its *result* separately around the post-observer, including EAX.
#include "../../modes/team/outline.h"

namespace team_outline {
inline DWORD originalPrimary{}, originalQueue{}, originalAppend{}, originalFinalFlush{};

#define TEAM_OUTLINE_ENTER(flag, target) \
    __asm { pushfd } \
    __asm { cmp dword ptr [flag], 0 } \
    __asm { jne armed } \
    __asm { popfd } \
    __asm { jmp dword ptr [target] } \
    __asm { armed: }

#define TEAM_OUTLINE_SAVE() \
    __asm { pushad } \
    __asm { mov ebp, esp } \
    __asm { sub esp, 528 } \
    __asm { and esp, -16 } \
    __asm { fxsave [esp] } \
    __asm { fninit } \
    __asm { mov dword ptr [esp + 512], 1F80h } \
    __asm { ldmxcsr [esp + 512] } \
    __asm { cld }

#define TEAM_OUTLINE_RESTORE() \
    __asm { fxrstor [esp] } \
    __asm { mov esp, ebp } \
    __asm { popad } \
    __asm { popfd }

#define TEAM_OUTLINE_WRAP(Name, Original, Before, After) \
    __declspec(naked) inline void Name() { \
        using detail::Before; \
        using detail::After; \
        TEAM_OUTLINE_ENTER(g_outlineArmed, Original) \
        TEAM_OUTLINE_SAVE() \
        __asm { sub esp, 12 } \
        __asm { push ecx } \
        __asm { call Before } \
        __asm { add esp, 12 } \
        TEAM_OUTLINE_RESTORE() \
        __asm { lea esp, [esp - 12] } \
        __asm { call dword ptr [Original] } \
        __asm { lea esp, [esp + 12] } \
        __asm { pushfd } \
        TEAM_OUTLINE_SAVE() \
        __asm { call After } \
        TEAM_OUTLINE_RESTORE() \
        __asm { ret } \
    }

TEAM_OUTLINE_WRAP(outlineCapturePrimaryHook, originalPrimary, beforePrimary, afterPrimary)
TEAM_OUTLINE_WRAP(outlineQueueFlushHook, originalQueue, beforeQueue, afterQueue)

__declspec(naked) inline void outlineBatchAppendHook() {
    using detail::appendUiBoundary;
    __asm {
        pushfd
        cmp dword ptr [g_outlineWalking], 0
        je passThrough
        cmp esi, dword ptr [g_outlineUiAnchor]
        jne passThrough
    }
    TEAM_OUTLINE_SAVE()
    __asm {
        push dword ptr [ebp + 40]
        push esi
        push ecx
        push edi
        call appendUiBoundary
    }
    TEAM_OUTLINE_RESTORE()
    __asm {
        // Reload geometry pointer in case appendUiBoundary flushed a pending combat batch.
        mov ecx, dword ptr [edi + 0x14]
        jmp dword ptr [originalAppend]
    passThrough:
        popfd
        jmp dword ptr [originalAppend] // 10F600 owns ret 4
    }
}

__declspec(naked) inline void outlineFinalFlushHook() {
    using detail::afterFinalFlush;
    TEAM_OUTLINE_ENTER(g_outlineWalking, originalFinalFlush)
    __asm {
        popfd
        call dword ptr [originalFinalFlush]
        pushfd
    }
    TEAM_OUTLINE_SAVE()
    __asm {
        sub esp, 8
        push eax
        push edi
        call afterFinalFlush
        add esp, 8
    }
    TEAM_OUTLINE_RESTORE()
    __asm { ret }
}

#undef TEAM_OUTLINE_WRAP
#undef TEAM_OUTLINE_RESTORE
#undef TEAM_OUTLINE_SAVE
#undef TEAM_OUTLINE_ENTER
} // namespace team_outline
