#pragma once
// Special scenario world-bridge trampolines registered in special::privateHooks:
// battle-world entry intercept (0x0CB56C, 7B) and post-load reject (0x0CB9F7, 8B).
#include "../../modes/special/scenario/world_bridge.h"

namespace special::scenario::bridge {
__declspec(naked) inline void enter() noexcept {
    MBAACC_SAVE_STATE
    __asm {
        call intercept
        test eax,eax
        jnz hosted
    }
    MBAACC_RESTORE_STATE
    __asm {
        mov eax,side
        movzx eax,byte ptr [eax]
        jmp dword ptr [resume]
    hosted:
    }
    MBAACC_RESTORE_STATE
    __asm {
        xor esi,esi
        xor edi,edi
        jmp dword ptr [timing]
    }
}

__declspec(naked) inline void afterLoad() noexcept {
    __asm {
        test eax,eax
        jz failed
        jmp dword ptr [success]
    failed:
    }
    MBAACC_SAVE_STATE
    __asm {
        call rejected
        test eax,eax
        jnz abortWorld
    }
    MBAACC_RESTORE_STATE
    __asm {
        jmp dword ptr [ordinary]
    abortWorld:
    }
    MBAACC_RESTORE_STATE
    __asm {
        xor esi,esi
        xor edi,edi
        jmp dword ptr [exitWorld]
    }
}

} // namespace special::scenario::bridge
