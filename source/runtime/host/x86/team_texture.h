#pragma once
// TEAM mode D3D9 texture-creation lock/leak guards (0x1104D0 locked create,
// 0x10E600 shell/inner allocation failure release, filer header/detail/row
// null guards) and replay-seek battle-outline generation invalidation.
#include "team.h"

inline namespace mbaacc {
// Only the six verified callers enter manager+60h before 1104D0 and
// omit Leave on a null result. The Reset/rebuild caller is deliberately
// excluded. Preserve EDX=width, the four caller-popped arguments and EAX.
DWORD g_tmCreateTexture{}, g_tmFreeShell{}, g_tmWrapperReturn{}, g_tmShellOK{}, g_tmInnerOK{};
DWORD g_tmHeaderOK{}, g_tmHeaderFail{}, g_tmDetailOK{}, g_tmDetailFail{}, g_tmRowOK{},
    g_tmRowFail{};

__declspec(naked) void teamLockedTextureHook() {
    __asm {
        mov eax, gameImage
        push dword ptr [eax + 3CDABCh]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        push dword ptr [esp + 14h]
        call dword ptr [g_tmCreateTexture]
        add esp, 10h
        pop ecx
        test eax, eax
        jnz created
        add ecx, 60h
        push ecx
        call LeaveCriticalSection
        xor eax, eax
    created:
        ret
    }
}

// These paths transfer a freshly created COM reference at 10E139. On
// either failed allocation in 10E600 the reference has not been adopted.
// Return through the stock null epilogue, leaving the single unlock to the
// original caller. Never free a borrowed reference from a different caller.
constexpr DWORD kTeamWrapCalls[] = {0x0969BB, 0x097DA1, 0x10E6F7, 0x10E757, 0x10E7B7, 0x10E8A0};

void __fastcall teamReleaseUnwrapped(DWORD caller, IDirect3DTexture9* texture) noexcept {
    if (!texture) {
        return;
    }
    const DWORD callerOffset = caller - reinterpret_cast<DWORD>(gameImage);
    for (const DWORD site : kTeamWrapCalls) {
        if (callerOffset == site + 5u) {
            texture->Release();
            return;
        }
    }
}

__declspec(naked) void teamTextureShellHook() {
    __asm {
        add esp, 4
        test esi, esi
        jnz success
        mov ecx, [ebp + 4]
        mov edx, edi
        call teamReleaseUnwrapped
        xor eax, eax
        jmp dword ptr [g_tmWrapperReturn]
    success:
        jmp dword ptr [g_tmShellOK]
    }
}

__declspec(naked) void teamTextureInnerHook() {
    __asm {
        add esp, 10h
        test eax, eax
        jnz success
        push esi
        call dword ptr [g_tmFreeShell]
        add esp, 4
        mov ecx, [ebp + 4]
        mov edx, edi
        call teamReleaseUnwrapped
        xor eax, eax
        jmp dword ptr [g_tmWrapperReturn]
    success:
        jmp dword ptr [g_tmInnerOK]
    }
}

// Both the raw-creation and wrapped-creation failures arrive unlocked.
// Retain the host's string destructors, SEH state and stack-cookie checks.
#define TEAM_FILER_GUARD(name) \
    __declspec(naked) void team##name##TextureHook() { \
        __asm { test ebx, ebx } \
        __asm { jz failed } \
        __asm { mov ecx, [ebx] } \
        __asm { test ecx, ecx } \
        __asm { jz failed } \
        __asm { push dword ptr [ecx + 8] } \
        __asm { jmp dword ptr [g_tm##name##OK] } \
        __asm { failed: } \
        __asm { jmp dword ptr [g_tm##name##Fail] } \
    }
TEAM_FILER_GUARD(Header)
TEAM_FILER_GUARD(Detail)
#undef TEAM_FILER_GUARD

__declspec(naked) void teamRowTextureHook() {
    __asm {
        mov esi, eax
        add esp, 4
        test esi, esi
        jz failed
        cmp dword ptr [esi], 0
        je failed
        jmp dword ptr [g_tmRowOK]
    failed:
        jmp dword ptr [g_tmRowFail]
    }
}

DWORD g_tmSeekNext{};

inline void __cdecl onReplayRoundSeek() noexcept {
    if (g_teamPlayback) {
        team_outline::invalidateGeneration();
    }
    if (g_tag.replay.playbackOwned) {
        g_tag.replay.seekPending = true;
    }
}

__declspec(naked) void teamReplaySeekHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamPlayback], 0
        jne do_seek
        cmp dword ptr [g_tagBattleFlag], 0
        je store_round
    do_seek:
    }
    MBAACC_SAVE_STATE
    __asm { call onReplayRoundSeek }
    MBAACC_RESTORE_STATE
    __asm {
    store_round:
        popfd
        push ecx
        mov ecx, gameImage
        mov [ecx + 3E9C08h], eax
        pop ecx
        jmp dword ptr [g_tmSeekNext]
    }
}

} // namespace mbaacc
