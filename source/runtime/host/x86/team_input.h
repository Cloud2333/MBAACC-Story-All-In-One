#pragma once
// TEAM DirectInput device-acquire trampolines: gamepad, keyboard, and mouse
// (continuing at 0x068479, 0x06851D, and 0x06860D).
#include "../../modes/team/input.h"

inline namespace mbaacc {
__declspec(naked) void teamAcquirePadHook() {
    __asm {
        mov ecx, esi
        mov edx, [esp + 10h]
        lea edx, [edx + ebx + 38h]
        push edi
        call teamAcquirePad
        jmp dword ptr [g_tmPadNext]
    }
}

__declspec(naked) void teamAcquireKeyboardHook() {
    __asm {
        mov ecx, ebx
        call teamAcquireKeyboard
        jmp dword ptr [g_tmKeysExit]
    }
}

__declspec(naked) void teamAcquireMouseHook() {
    __asm {
        mov ecx, esi
        call teamAcquireMouse
        jmp dword ptr [g_tmMouseExit]
    }
}

} // namespace mbaacc
