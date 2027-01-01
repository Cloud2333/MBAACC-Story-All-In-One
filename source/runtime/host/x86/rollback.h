#pragma once
// Rollback x86 naked trampolines and active-path C++ dispatcher for the 26
// render-suppression, logical audio-clock/transition, and frame-order probe
// sites registered in host/registration/rollback.h.
#include "../../modes/netplay/rollback_control.h"

namespace rollback_x86 {
using namespace netplay::rollback;

// --- Active-path C++ dispatcher ---

struct Saved {
    Word edi, esi, ebp, esp, ebx, edx, ecx, eax, flags, caller, arg;
};
static_assert(offsetof(Saved, caller) == 36);

inline Word stopGroupBody(unsigned site, const Saved& r) noexcept {
    return site == 0x0B64AB
               ? (r.edi ? Word(*reinterpret_cast<const Byte*>(r.edi)) : UINT32_MAX)
               : r.eax;
}

inline bool __fastcall intercept(unsigned site, Saved* regs) noexcept {
    auto* tx = Transaction::current;
    if (!tx) {
        if (!StepScope::active()) {
            return false;
        }
        // Confirmed-only ticks share IF33, group stops and the bitmap ledger
        // without enabling rollback isolation for the rest of the scene.
        auto& r = *regs;
        switch (site) {
        case 0x0C2065:
            r.eax = StepScope::queryIf33(r.ecx, r.eax);
            return true;
        case 0x0B64AB:
        case 0x0B6595:
            StepScope::stopGroup(stopGroupBody(site, r), site);
            return true;
        case 0x1219D0: // Direct story voice uses slot 1500, outside all IF33 groups.
            return true;
        default:
            return false;
        }
    }
    mbaa::diagnostics::site.store(site, std::memory_order_relaxed);
    auto& r = *regs;
    switch (site) {
    case 0x0C2065:
        r.eax = StepScope::queryIf33(r.ecx, r.eax);
        return true;
    case 0x0B64AB:
    case 0x0B6595: {
        const Word body = stopGroupBody(site, r);
        tx->event(CueKind::GroupStop, body < 4 ? voiceBase(body) : UINT32_MAX, site);
        return true;
    }
    case 0x1219D0: // Direct story voice uses slot 1500, outside all IF33 groups.
        if (tx->diagnostic) {
            tx->trace.branch = site;
            tx->reject();
        }
        return true;
    case 0x06D1B0:
    case 0x06D220:
    case 0x06D290:
    case 0x0784FA:
    case 0x07CCED: {
        const bool silent = StepScope::silent();
        if (!silent) {
            ++tx->trace.renders;
        }
        return silent;
    }
    case 0x109B6A: {
        const bool silent = StepScope::silent();
        ++tx->state.isolation.layers;
        if (silent && !tx->layers.append(r.ecx, r.edx, r.arg)) {
            tx->reject();
        }
        return silent;
    }
    case 0x105030: {
        if (!StepScope::silent()) {
            return false;
        }
        // The contract lists CALL sites. The stack contains the following instruction.
        const auto offset = r.caller - Word(tx->binding.image.data) - 5;
        if (offset != 0x109BA5 && offset != 0x109BE7 && offset != 0x109C0A && offset != 0x109C2C) {
            return false;
        }
        auto& cursor = *reinterpret_cast<StageLayers::Cursor*>(r.ecx);
        const Word plane = offset < 0x109C00 ? 1u : 0u;
        if (!tx->layers.valid(cursor) || cursor.plane != plane ||
            (cursor.layer == UINT32_MAX && tx->cursors[plane]) ||
            (cursor.layer != UINT32_MAX && !tx->cursors[plane])) {
            tx->reject();
            r.eax = 0;
        } else {
            tx->cursors[plane] = true;
            r.eax = tx->layers.next(cursor);
        }
        return true;
    }
    case 0x10A051:
    case 0x106908:
    case 0x0B351C:
        ++tx->state.isolation.shaderRequests;
        return StepScope::silent();
    case 0x0AFC86:
        if (!transitionObject(r.eax)) {
            return false;
        }
        ++tx->state.isolation.targetRequests;
        if (!tx->reversible()) {
            return false;
        }
        tx->reject();
        return true;
    case 0x0B560D:
    case 0x0B561D:
        tx->event(CueKind::Volume, 0, site, int(r.ecx));
        return true;
    case 0x121610:
    case 0x121680:
        tx->trace.branch = site;
        tx->reject();
        return true;
    default:
        return false;
    }
}

// --- Naked trampoline entry macros ---
// On the inactive path the only predicate is the POD flag (all sites have dead
// arithmetic flags on entry). No pushfd/popfd, C++ call, TLS access, FP save,
// allocation or stack argument reshuffling is performed.
// The active path restores the caller's x87/MMX/XMM and flags before branching.
// clang-format off
#define RB_ENTER_ACTIVE(site) \
    __asm pushfd \
    __asm pushad \
    __asm mov ebp,esp \
    __asm sub esp,528 \
    __asm and esp,-16 \
    __asm fxsave [esp] \
    __asm fninit \
    __asm mov dword ptr [esp + 512], 1F80h \
    __asm ldmxcsr [esp + 512] \
    __asm cld \
    __asm mov edx,ebp \
    __asm mov ecx,site \
    __asm call intercept \
    __asm fxrstor [esp] \
    __asm mov esp,ebp \
    __asm test al,al \
    __asm popad \
    __asm jz native_restore \
    __asm popfd
#define RB_ENTER_WHEN(site, flag) \
    __asm cmp dword ptr [flag], 0 \
    __asm je native \
    RB_ENTER_ACTIVE(site)
#define RB_ENTER(site) RB_ENTER_WHEN(site, transactionActive)
#define RB_DRAW(site) RB_ENTER_WHEN(site, interceptDraw)
#define RB_AUDIO(site) RB_ENTER_WHEN(site, onlineAudioClock)
#define RB_DRAW_SKIP(site) \
    __asm cmp dword ptr [interceptDraw], 0 \
    __asm je native \
    __asm cmp dword ptr [diagnosticActive], 0 \
    __asm jne rb_diag \
    __asm push eax \
    __asm mov eax, fs:[24h] \
    __asm cmp eax, dword ptr [silentThread] \
    __asm pop eax \
    __asm jne native \
    __asm jmp rb_skip \
    __asm rb_diag: \
    RB_ENTER_ACTIVE(site) \
    __asm rb_skip:
#define RB_THREAD_MATCH(tid) \
    __asm cmp dword ptr [tid], 0 \
    __asm je native \
    __asm push eax \
    __asm mov eax, fs:[24h] \
    __asm cmp eax, dword ptr [tid] \
    __asm pop eax \
    __asm jne native
#define RB_SILENT_ONLY() RB_THREAD_MATCH(silentThread)
#define RB_PROBE(expect, next) \
    __asm cmp dword ptr [transactionActive], 0 \
    __asm je native \
    __asm cmp dword ptr [transactionProbes], expect \
    __asm jne rb_bad \
    __asm mov dword ptr [transactionProbes], next \
    __asm jmp native \
    __asm rb_bad: \
    __asm mov dword ptr [transactionProbes], 0FFFFFFFFh
#define RB_NODE_HOOK(Name, Site) \
    inline DWORD Name##Next{}; \
    __declspec(naked) inline void Name##Hook() { \
        RB_DRAW_SKIP(Site) \
        __asm xor eax,eax \
        __asm ret \
        __asm native_restore: \
        __asm popfd \
        __asm native: \
        __asm push ebx \
        __asm push esi \
        __asm test ecx,ecx \
        __asm push edi \
        __asm jmp dword ptr [Name##Next] \
    }
#define RB_DRAW_RET0_CALL(Name, Site) \
    inline DWORD Name##Next{}; \
    __declspec(naked) inline void Name##Hook() { \
        RB_DRAW_SKIP(Site) \
        __asm xor eax,eax \
        __asm ret \
        __asm native_restore: \
        __asm popfd \
        __asm native: \
        __asm jmp dword ptr [Name##Next] \
    }
#define RB_ENTER_VOID_CALL(Name, Site) \
    inline DWORD Name##Next{}; \
    __declspec(naked) inline void Name##Hook() { \
        RB_ENTER(Site) \
        __asm ret \
        __asm native_restore: \
        __asm popfd \
        __asm native: \
        __asm jmp dword ptr [Name##Next] \
    }
#define RB_PROBE_CALL(Name, Expect, NextProbe) \
    inline DWORD Name##Next{}; \
    __declspec(naked) inline void Name##Hook() { \
        RB_PROBE(Expect, NextProbe) \
        __asm native: \
        __asm jmp dword ptr [Name##Next] \
    }
// clang-format on

// --- Shared branch exits and relocated host pointers ---

inline DWORD less{};
inline DWORD failed{};
inline DWORD doneEffect{};
inline DWORD doneSprite{};
inline DWORD cleanup{};
inline DWORD yes{};
inline DWORD no{};
inline DWORD stopDone{};
inline DWORD stockSprite{};
inline DWORD voiceSlotBase{};
inline DWORD musicSlot{};
inline DWORD hudHideFlag{};
inline DWORD counter{};
inline DWORD effectLookup{};
inline DWORD nativeStop{};

// --- Render, particle, stage-layer, shader, sprite, and HUD suppression ---

RB_NODE_HOOK(nodeA, 0x06D1B0)
RB_NODE_HOOK(nodeB, 0x06D220)
RB_NODE_HOOK(nodeC, 0x06D290)

inline DWORD particleNext{};
__declspec(naked) inline void particleHook() {
    RB_DRAW_SKIP(0x0784FA)
    __asm {
        jmp dword ptr [failed]
        native_restore:
        popfd
        native:
        cmp ecx,[esi+0Ch]
        jae normal
        jmp dword ptr [less]
        normal:
        jmp dword ptr [particleNext]
    }
}

inline DWORD appendNext{};
__declspec(naked) inline void appendHook() {
    RB_DRAW(0x109B6A)
    __asm {
        ret
        native_restore:
        popfd
        native:
        jmp dword ptr [appendNext]
    }
}

inline DWORD iterateNext{};
__declspec(naked) inline void iterateHook() {
    RB_DRAW(0x105030)
    __asm {
        ret
        native_restore:
        popfd
        native:
        push esi
        mov esi,[ecx]
        xor eax,eax
        jmp dword ptr [iterateNext]
    }
}

RB_DRAW_RET0_CALL(blur, 0x10A051)

inline DWORD effectNext{};
__declspec(naked) inline void effectHook() {
    RB_DRAW_SKIP(0x106908)
    __asm {
        jmp dword ptr [doneEffect]
        native_restore:
        popfd
        native:
        call dword ptr [effectLookup]
        jmp dword ptr [effectNext]
    }
}

RB_DRAW_RET0_CALL(refractDraw, 0x0B351C)

inline DWORD spriteNext{};
__declspec(naked) inline void spriteHook() {
    RB_DRAW_SKIP(0x07CCED)
    __asm {
        jmp dword ptr [doneSprite]
        native_restore:
        popfd
        native:
        mov ecx,[stockSprite]
        jmp dword ptr [spriteNext]
    }
}

inline DWORD fighterSpriteNext{};
__declspec(naked) inline void fighterSpriteHook() {
    RB_SILENT_ONLY()
    __asm {
        mov eax, 1
        ret
        native:
        push ebp
        mov ebp, esp
        sub esp, 0ECh
        jmp dword ptr [fighterSpriteNext]
    }
}

inline DWORD comboDrawNext{};
__declspec(naked) inline void comboDrawHook() {
    RB_SILENT_ONLY()
    __asm {
        ret
        native:
        push eax
        mov eax, [hudHideFlag]
        cmp byte ptr [eax], 0
        pop eax
        jmp dword ptr [comboDrawNext]
    }
}

// --- Transition fencing and logical audio clock / BGM isolation ---

inline DWORD transitionNext{};
__declspec(naked) inline void transitionHook() {
    __asm {
        cmp dword ptr [transactionActive], 0
        je native
        cmp eax, 3E8h
        jb native
        cmp eax, 3EBh
        ja native
        cmp eax, 3EAh
        je native
    }
    RB_ENTER_ACTIVE(0x0AFC86)
    __asm {
        jmp dword ptr [cleanup]
        native_restore:
        popfd
        native:
        cmp eax,100h
        jmp dword ptr [transitionNext]
    }
}

inline DWORD if33Next{};
__declspec(naked) inline void if33Hook() {
    RB_AUDIO(0x0C2065)
    __asm {
        test eax,eax
        jz miss
        jmp dword ptr [yes]
        miss:
        jmp dword ptr [no]
        native_restore:
        popfd
        native:
        cmp eax,0FFh
        jmp dword ptr [if33Next]
    }
}

inline DWORD stopFirstNext{};
__declspec(naked) inline void stopFirstHook() {
    RB_AUDIO(0x0B64AB)
    __asm {
        jmp dword ptr [stopDone]
        native_restore:
        popfd
        native:
        xor esi,esi
        lea ecx,[ecx]
        jmp dword ptr [stopFirstNext]
    }
}

inline DWORD stopFourthNext{};
__declspec(naked) inline void stopFourthHook() {
    RB_AUDIO(0x0B6595)
    __asm {
        jmp dword ptr [stopDone]
        native_restore:
        popfd
        native:
        imul eax,eax,0FAh
        jmp dword ptr [stopFourthNext]
    }
}

RB_ENTER_VOID_CALL(mute, 0x0B560D)
RB_ENTER_VOID_CALL(volume, 0x0B561D)

inline DWORD drainNext{};
__declspec(naked) inline void drainHook() {
    RB_THREAD_MATCH(onlineAudioClock)
    __asm {
        ret
        native:
        push esi
        push edi
        xor edi,edi
        xor esi,esi
        jmp dword ptr [drainNext]
    }
}

inline DWORD voiceNext{};
__declspec(naked) inline void voiceHook() {
    RB_AUDIO(0x1219D0)
    __asm {
        xor eax,eax
        ret
        native_restore:
        popfd
        native:
        push ecx
        push esi
        mov esi,ecx
        mov ecx,[voiceSlotBase]
        mov ecx,[ecx]
        jmp dword ptr [voiceNext]
    }
}

inline DWORD startMusicNext{};
__declspec(naked) inline void startMusicHook() {
    RB_ENTER(0x121610)
    __asm {
        xor eax,eax
        ret
        native_restore:
        popfd
        native:
        push eax
        mov eax,[musicSlot]
        cmp dword ptr [eax],0
        pop eax
        jmp dword ptr [startMusicNext]
    }
}

inline DWORD stopMusicNext{};
__declspec(naked) inline void stopMusicHook() {
    RB_ENTER(0x121680)
    __asm {
        xor eax,eax
        ret
        native_restore:
        popfd
        native:
        call dword ptr [nativeStop]
        jmp dword ptr [stopMusicNext]
    }
}

// --- Outer frame-order probe hooks ---

RB_PROBE_CALL(battle, 1, 12h)
RB_PROBE_CALL(camera, 12h, 123h)
RB_PROBE_CALL(scene, 123h, 1234h)

inline DWORD tickNext{};
__declspec(naked) inline void tickHook() {
    RB_PROBE(1234h, 12345h)
    __asm {
        native:
        push eax
        mov eax,[counter]
        inc dword ptr [eax]
        pop eax
        jmp dword ptr [tickNext]
    }
}

#undef RB_PROBE_CALL
#undef RB_ENTER_VOID_CALL
#undef RB_DRAW_RET0_CALL
#undef RB_NODE_HOOK
#undef RB_PROBE
#undef RB_SILENT_ONLY
#undef RB_THREAD_MATCH
#undef RB_DRAW_SKIP
#undef RB_AUDIO
#undef RB_DRAW
#undef RB_ENTER
#undef RB_ENTER_WHEN
#undef RB_ENTER_ACTIVE
} // namespace rollback_x86
