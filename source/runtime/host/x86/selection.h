#pragma once
// Character-select, local preview, command-list header, EX-route, pause CSS,
// and arcade route-RNG x86 trampolines:
//   0x0E0DC5 (cssDrawHook), 0x0E5982/0x0E5B26/0x0E4878/0x081583 (CSS lookups),
//   0x0E3A7D (loadLocalPreview), 0x0E49B1 -> 0x0DFC60 (drawLocalPreview),
//   0x0A6083 (localCommandHeader), 0x0E5649 (cssGridPostInitHook),
//   0x0E6300 (cssPickRandomHook), 0x082EF1 (exRouteHook),
//   0x0A2F8D (pauseCharaSelectHook), 0x06F9FA (routeTableRngHook).
#include "resume.h"
#include "../local_selection.h"

inline namespace mbaacc {
// 0x0E0DC5 (5B): edition-aware CSS background draw.
__declspec(naked) void cssDrawHook() {
    __asm {
        pushad
        mov ebx, esp
        sub esp, 210h
        and esp, -16
        fxsave [esp]
        fninit
        mov dword ptr [esp + 512], 1F80h
        ldmxcsr [esp + 512]
        cld
        call shouldDrawEditionCss
        fxrstor [esp]
        mov esp, ebx
        test eax, eax
        popad
        jz original
        // Native fade conversion and RGB packing at 4E0DC5..4E0DF7.
        call dword ptr [cssOrigBgDrawFunc]
        mov edi, eax
        mov ecx, edi
        or ecx, 0FFFFFF00h
        shl ecx, 8
        or ecx, edi
        shl ecx, 8
        or edi, ecx
        // 4E0DFC stores at +1C after three pushes. 4E127C reads +10.
        mov dword ptr [esp + 10h], edi
        call edition_ui::drawEditionCss
        jmp dword ptr [cssBgSkipResume]
    original:
        call dword ptr [cssOrigBgDrawFunc]
        jmp dword ptr [cssDrawResume]
    }
}

// Inline-call CSS table lookups (MBAACC_SAVE_STATE pushad frame:
// [ebp+0]=EDI, [ebp+20]=EDX, [ebp+28]=EAX).
// 0x0E5982 (7B): tile lookup -> EDI.
__declspec(naked) void cssTileLookup() {
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, eax
        call localTile
        mov [ebp], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

// 0x0E5B26 (7B): cursor tile lookup -> EAX.
__declspec(naked) void cssCursorTileLookup() {
    MBAACC_SAVE_STATE
    __asm {
        call localTile
        mov [ebp + 28], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

// 0x0E4878 (7B): character name lookup -> EDX.
__declspec(naked) void cssNameLookup() {
    MBAACC_SAVE_STATE
    __asm {
        mov ecx, eax
        call localName
        mov [ebp + 20], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

// 0x081583 (7B): CSS grid entry lookup -> EAX.
__declspec(naked) void cssGridLookup() {
    MBAACC_SAVE_STATE
    __asm {
        call localGridEntry
        mov [ebp + 28], eax
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

__declspec(naked) void loadLocalPreview() {
    MBAACC_SAVE_STATE
    __asm {
        add ecx, edi
        call staticGiantPreview
        test al, al
        jnz ready
    }
    MBAACC_RESTORE_STATE
    __asm {
        xor esi, esi
        mov dword ptr [ebp - 208h], 0
        jmp dword ptr [previewProjectStart]
    ready:
    }
    MBAACC_RESTORE_STATE
    __asm jmp dword ptr [previewProjectDone]
}

__declspec(naked) void drawLocalPreview() {
    MBAACC_SAVE_STATE
    __asm {
        call drawGiantPreview
        test al, al
        jnz done
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [nativePreviewDraw]
    done:
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

// 0x0A4CAD -> 0x0A6390: caller passes ECX, EDX, and three caller-cleaned stack args.
__declspec(naked) void loadLocalCommandList() {
    __asm {
        push [esp + 0Ch]
        push [esp + 0Ch]
        push [esp + 0Ch]
        push edx
        push ecx
        call loadLocalCommandListImpl
        ret
    }
}

__declspec(naked) void localCommandHeader() {
    MBAACC_SAVE_STATE
    __asm {
        call drawEclipseHeader
        test al, al
        jnz drawn
    }
    MBAACC_RESTORE_STATE
    __asm {
        mov eax, dword ptr [gameImage]
        mov eax, dword ptr [eax + 1CB6BCh]
        jmp dword ptr [commandHeaderOriginal]
    drawn:
    }
    MBAACC_RESTORE_STATE
    // Both continuations pop one outstanding 11-argument draw.
    __asm jmp dword ptr [commandHeaderDone]
}

__declspec(naked) void cssGridPostInitHook() {
    __asm {
        pushad
        call filterCssGrid
        popad
        pop edi
        pop esi
        pop ebx
        mov esp, ebp
        pop ebp
        ret 0Ch
    }
}

__declspec(naked) void cssPickRandomHook() {
    __asm {
        call pickEditionRandomCid
        test eax, eax
        js original
        ret
    original:
        push ebp
        mov ebp, esp
        sub esp, 100h
        jmp dword ptr [cssPickRandomResume]
    }
}

__declspec(naked) void exRouteHook() {
    __asm {
        push dword ptr [edi]
        call shouldRollExRoute
        // Both native continuations receive the character ID in EDX.
        mov edx, dword ptr [edi]
        test eax, eax
        jnz roll_ex
        xor eax, eax
        jmp dword ptr [exRouteSkipResume]
    roll_ex:
        jmp dword ptr [exRouteRollResume]
    }
}

__declspec(naked) void pauseCharaSelectHook() {
    __asm {
        pushad
        pushfd
        call onPauseCharacterSelect
        popfd
        popad
        jmp dword ptr [pauseCharaSelectResume]
    }
}

__declspec(naked) int __cdecl routeTableRngHook() {
    __asm {
        push ebx
        push edi
        call rollArcadeRouteTableIndex
        ret
    }
}

} // namespace mbaacc
