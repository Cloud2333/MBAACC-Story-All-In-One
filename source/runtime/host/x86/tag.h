#pragma once
// TAG / TEAM shared battle safety trampolines: pause start (0x0A2AEB, 5B),
// pause character-select mode (0x0A35C6, 5B), draw-game mode (0x07B15C, 7B),
// and Half-Moon Last Arc guard (0x0BF3EE, 7B).
#include "../../modes/tag/host.h"
#include "tag_css.h"
#include "tag_input.h"
#include "tag_round.h"

inline namespace mbaacc {

__declspec(naked) void tagPauseStartHook() {
    // Replaces 0x0A2AEB (5B): cmp eax, 0x12; ja 0x4A2B01
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne allow_pause
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_pause
        cmp eax, 101h
        je allow_pause
    stock_pause:
        cmp eax, 12h
        ja above_12
        jmp dword ptr [g_tagPauseStartNext]
    allow_pause:
        jmp dword ptr [g_tagPauseStartAllow]
    above_12:
        jmp dword ptr [g_tagPauseStartAbove]
    }
}

__declspec(naked) void tagPauseCharaSelModeHook() {
    // Replaces 0x0A35C6 (5B): mov eax, dword ptr [0x5CA794]
    __asm {
        mov eax, gameImage
        mov eax, dword ptr [eax + 1CA794h]
        cmp dword ptr [g_teamCircuit], 0
        jne allow_team_pcs
        cmp dword ptr [g_tagBattleFlag], 0
        je done_pcs
        cmp eax, 101h
        jne done_pcs
    allow_team_pcs:
        mov eax, 1
    done_pcs:
        ret
    }
}

__declspec(naked) void tagDrawGameModeHook() {
    // Replaces 0x07B15C (7B): cmp dword ptr [0x5CA794], 1 (sets ZF=1 when mode == 1 || (TAG && mode == 0x101))
    __asm {
        push eax
        mov eax, gameImage
        mov eax, dword ptr [eax + 1CA794h]
        cmp dword ptr [g_teamCircuit], 1
        je is_vs_like
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_dg
        cmp eax, 101h
        je is_vs_like
    stock_dg:
        cmp eax, 1
    is_vs_like:
        pop eax
        ret
    }
}

__declspec(naked) void tagLastArcCheckHook() {
    // Replaces 0x0BF3EE (7B): cmp byte ptr [edi + 0xE4], 3 (blocks Half Moon from illegal Last Arc in TAG)
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        jne check_half
        cmp dword ptr [g_tagBattleFlag], 0
        je stock_la
    check_half:
        cmp word ptr [edi + 8], 2
        je deny_la
    stock_la:
        cmp byte ptr [edi + 0E4h], 3
        ret
    deny_la:
        cmp word ptr [edi + 8], 3
        ret
    }
}

} // namespace mbaacc
