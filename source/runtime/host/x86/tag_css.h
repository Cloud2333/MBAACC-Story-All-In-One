#pragma once
// TAG replay-browser trampolines: row portraits (kTagReplayRowPortraitsCalls)
// and matchup preview argument rewrite (kTagReplayMatchupCalls).
#include "../../modes/tag/css.h"

inline namespace mbaacc {
__declspec(naked) void tagReplayRowPortraitsHook() {
    __asm {
        mov [esp + 4], esi  // unused first stack argument
        jmp tagReplayRowPortraitsImpl
    }
}

__declspec(naked) void tagReplayMatchupHook() {
    // EDI is the selected entry. __fastcall preserves EBX/ESI/EDI. Pass a
    // pointer to argument 3 (ESP+0x0C before saving ECX) and tail-call stock.
    __asm {
        push ecx
        lea edx, [esp + 10h]
        mov ecx, edi
        call tagReplaySetMatchup
        pop ecx
        mov eax, gameImage
        add eax, kTagReplayMatchupTarget
        jmp eax
    }
}

} // namespace mbaacc
