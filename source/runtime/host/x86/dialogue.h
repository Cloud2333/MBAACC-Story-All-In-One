#pragma once
// Story, dialogue, ending, and textured-quad x86 trampolines:
//   drawTexturedQuad (kVsTextureCalls / kNextStageTextureCalls -> kDrawQuad),
//   0x116674 (dialogueVoiceHook), 0x115D5D -> 0x1213A0 (storyBgmHook),
//   0x115A98 (storyWaitHook), 0x11683D (endingLineHook),
//   0x117440 (dialogueGlyphHook), 0x1174DF (dialogueAutoWaitHook).
#include "resume.h"
#include "../../modes/arcade/dialogue.h"

inline namespace mbaacc {
__declspec(naked) void drawTexturedQuad() {
    __asm {
        test edx, edx
        jz empty_texture
        mov eax, dword ptr [edx]
        test eax, eax
        jz empty_texture
        cmp dword ptr [eax + 8], 0
        jne draw_texture
        cmp dword ptr [eax + 0Ch], 0
        je empty_texture
    draw_texture:
        jmp dword ptr [gameDrawQuad]
    empty_texture:
        xor eax, eax
        ret
    }
}

__declspec(naked) void dialogueVoiceHook() {
    __asm {
        push ecx
        push ecx
        call beginDialogueVoice
        pop ecx
        push dword ptr [dialogueVoiceResume]
        jmp dword ptr [dialogueVoiceStart]
    }
}

__declspec(naked) void storyBgmHook() {
    __asm {
        push ecx
        push ecx
        call beginStoryBgm
        pop ecx
        jmp dword ptr [storyBgmStart]
    }
}

__declspec(naked) void storyWaitHook() {
    __asm {
        mov eax, dword ptr [storyWaitAddress]
        mov eax, dword ptr [eax]
        test eax, eax
        jns resume_wait
    }
    MBAACC_SAVE_STATE
    __asm {
        push eax
        call waitForEndingTimestamp
        test eax, eax
        jnz audio_wait
    }
    MBAACC_RESTORE_STATE
    __asm {
        mov eax, dword ptr [storyWaitAddress]
        mov eax, dword ptr [eax]
        test eax, eax
    resume_wait:
        jmp dword ptr [storyWaitResume]
    audio_wait:
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [storyWaitActive]
    }
}

__declspec(naked) void endingLineHook() {
    __asm {
        mov edx, dword ptr [esp + 44h]
        push ecx
        push edx
        push ecx
        call prepareEndingLine
        pop ecx
        test eax, eax
        jz native_line
        mov dword ptr [esp + 44h], 0
    native_line:
        push dword ptr [endingLineResume]
        jmp dword ptr [endingLineSlot]
    }
}

__declspec(naked) void dialogueGlyphHook() {
    __asm {
        mov eax, dword ptr [esp + 14h]
        cmp dword ptr [eax + 4], 0
        je native_step
    }
    MBAACC_SAVE_STATE
    __asm {
        push esi
        call bindDialogueVoice
    }
    MBAACC_RESTORE_STATE
    __asm {
    native_step:
        mov eax, dword ptr [esp + 14h]
        cmp dword ptr [eax + 4], 0
        jmp dword ptr [dialogueGlyphResume]
    }
}

__declspec(naked) void dialogueAutoWaitHook() {
    __asm {
        inc dword ptr [esi + 8]
        push eax
        push edx
        push ebx
        mov ebx, esp
        sub esp, 210h
        and esp, -16
        fxsave [esp]
        fninit
        mov dword ptr [esp + 512], 1F80h
        ldmxcsr [esp + 512]
        cld
        push esi
        call computeDialogueWaitLimit
        mov ecx, eax
        fxrstor [esp]
        mov esp, ebx
        pop ebx
        pop edx
        pop eax
        test ecx, ecx
        js timed_ending
        cmp dword ptr [esi + 8], ecx
        mov ecx, 2
        cmovg edi, ecx
        jmp dword ptr [dialogueAutoWaitResume]
    timed_ending:
        and ecx, 7FFFFFFFh
        cmp dword ptr [esi + 8], ecx
        mov ecx, 2
        jb waiting
        mov edi, ecx
        mov dword ptr [esi - 14h], 0
    waiting:
        jmp dword ptr [endingTimedWaitResume]
    }
}

} // namespace mbaacc
