#pragma once
// TEAM mode (2v2 / BossRaid) x86 trampolines: mode 0x200 mask isolation, main
// HUD raid-HP projection, raid damage absorption, moon init, CSS/pad/XInput
// routing, KO/revival tracking, frozen-slot guards, and friendly-fire checks.
#include "../../modes/team/replay_host.h"
#include "team_input.h"
#include "team_visuals.h"

inline namespace mbaacc {
// --- Continuation and relocated host-data addresses ---
DWORD g_tmMode{};
DWORD g_tmXRead{};
DWORD g_tmXNormalized{};
DWORD g_tmHitReject{};
DWORD g_tmThrowReject{};
DWORD g_tmFaceSkip{};
DWORD g_tmUpdateSkip{};
DWORD g_tmActionSkip{};
DWORD g_tmMainHudBodyNext{};
DWORD g_tmMainHudMaxHp{};
DWORD g_tmRaidDamageNext{};
DWORD g_tmRaidScriptDamageNext{};
DWORD g_tmScriptOwnerNext{};
DWORD g_tmScriptSideNext{};
DWORD g_tmLocalHeatNext{};
DWORD g_tmMoonNext{};
DWORD g_tmCssInputNext{};
DWORD g_tmPadStatusNext{};
DWORD g_tmXInputNext{};
DWORD g_tmKoHitNext{};
DWORD g_tmKoScriptNext{};
DWORD g_tmRevivalNext{};
DWORD g_tmFaceNext{};
DWORD g_tmUpdateNext{};
DWORD g_tmActionNext{};
DWORD g_tmHitSideNext{};
DWORD g_tmThrowSideNext{};

// --- Mode 0x200 mask hooks (independent TEAM circuit) ---
// The arithmetic flags from the displaced AND/TEST are live. Do not branch
// around their consumers or clear the mode globally. The masks used by native
// positioning, multi-fighter initialization, facing and victory remain intact.
#define TEAM_REG_MASK(name, op, reg) \
    DWORD g_tmMask##name##Next{}; \
    __declspec(naked) void teamMask##name##Hook() { \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { jne independent } \
        __asm { op reg, 200h } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
        __asm { independent: } \
        __asm { op reg, 0 } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
    }
#define TEAM_MODE_TEST(name) \
    DWORD g_tmMask##name##Next{}; \
    __declspec(naked) void teamMask##name##Hook() { \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { jne independent } \
        __asm { push eax } \
        __asm { mov eax, g_tmMode } \
        __asm { test dword ptr [eax], 200h } \
        __asm { pop eax } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
        __asm { independent: } \
        __asm { test eax, 0 } \
        __asm { jmp dword ptr [g_tmMask##name##Next] } \
    }
TEAM_REG_MASK(HeatQuery, test, ebx)
TEAM_REG_MASK(Hud, and, ecx)
TEAM_REG_MASK(Ai, and, esi)
TEAM_REG_MASK(Script, and, edx)
TEAM_REG_MASK(Tick, and, ecx)
TEAM_REG_MASK(BreakOwner, and, eax)
TEAM_REG_MASK(BreakWrite, and, ecx)
TEAM_REG_MASK(Gain, and, ebx)
TEAM_MODE_TEST(Owner)
TEAM_MODE_TEST(Activate)
TEAM_MODE_TEST(SetState)
TEAM_MODE_TEST(GetState)
TEAM_MODE_TEST(Spark)
TEAM_MODE_TEST(CanActivate)
TEAM_MODE_TEST(CanHeat)
TEAM_MODE_TEST(AltSpark)
TEAM_MODE_TEST(CanSpend)
TEAM_MODE_TEST(QueueSpend)
TEAM_MODE_TEST(CommitSpend)
TEAM_MODE_TEST(BreakState)
TEAM_MODE_TEST(Multiplier)
TEAM_MODE_TEST(BreakLock)
TEAM_MODE_TEST(SetBreak)
TEAM_MODE_TEST(FullCharge)
TEAM_MODE_TEST(LastArc)
#undef TEAM_REG_MASK
#undef TEAM_MODE_TEST

__declspec(naked) void teamScriptOwnerHook() {
    __asm {
        mov [ebp - 0C0h], edx  // keep the original flag for 0B5376 positioning
        cmp dword ptr [g_teamCircuit], 0
        je stock
        xor edx, edx
    stock:
        test edx, edx
        jmp dword ptr [g_tmScriptOwnerNext]
    }
}

__declspec(naked) void teamScriptSideHook() {
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        je stock
        cmp eax, eax
        jmp dword ptr [g_tmScriptSideNext]
    stock:
        cmp dword ptr [ebp - 0C0h], 0
        jmp dword ptr [g_tmScriptSideNext]
    }
}

__declspec(naked) void teamLocalHeatHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je stock
        mov eax, [ebp - 1Ch]
        jmp read_heat
    stock:
        mov eax, [ebp - 28h]
    read_heat:
        movzx eax, byte ptr [eax + 0E4h]
        popfd
        jmp dword ptr [g_tmLocalHeatNext]
    }
}

// --- Main HUD, raid damage absorption, and moon initialization ---
// Save x87/SSE around callbacks at non-call boundaries. PUSHAD is performed
// by the caller so register and original ESP operands can be captured first.
#define TEAM_PRESERVED_CALL(fn) \
    __asm { mov ebx, esp } \
    __asm { sub esp, 210h } \
    __asm { and esp, -16 } \
    __asm { fxsave [esp] } \
    __asm { fninit } \
    __asm { mov dword ptr [esp + 512], 1F80h } \
    __asm { ldmxcsr [esp + 512] } \
    __asm { cld } \
    __asm { call fn } \
    __asm { fxrstor [esp] } \
    __asm { mov esp, ebx }

// 07B860 starts the two-side HUD copy. The later 07BC54 loop uses a separate
// slot record, command data and team round counters for auxiliary icons.
// In BossRaid 2v1, fold the Boss's reserve HP into the single native right bar.
alignas(16) static BYTE g_tmRaidHudBody[0x2F4]{};

const BYTE* __fastcall teamMainHudBody(unsigned side) noexcept {
    g_tmMainHudMaxHp = 0;
    if (side >= 2 || !isTeamBattleActive()) {
        return nullptr;
    }
    if (g_team.raidMode && side == 1) {
        if (!*tagFighterSlot(1) || g_team.session.activeBattleConfig.suddenDeath ||
            gameRef(0x1C9C78)) {
            return nullptr;
        }
        const int32_t baseMax = static_cast<int32_t>(gameRef(0x1C5108));
        if (baseMax <= 0 || baseMax > INT32_MAX / 2) {
            return nullptr;
        }
        BYTE* boss = tagFighterBody(1);
        std::memcpy(g_tmRaidHudBody, boss, sizeof(g_tmRaidHudBody));
        const int32_t hp = (std::max)(int32_t{0}, teamAt<int32_t>(boss, 0xB8));
        const int32_t red = (std::max)(hp, teamAt<int32_t>(boss, 0xBC));
        const int32_t reserve = std::clamp(g_team.round.bossReserveHp, int32_t{0}, baseMax);
        const int32_t totalMax = baseMax * 2;
        teamAt<int32_t>(g_tmRaidHudBody, 0xB8) =
            static_cast<int32_t>((std::min)(int64_t(totalMax), int64_t(hp) + reserve));
        teamAt<int32_t>(g_tmRaidHudBody, 0xBC) =
            static_cast<int32_t>((std::min)(int64_t(totalMax), int64_t(red) + reserve));
        g_tmMainHudMaxHp = static_cast<DWORD>(totalMax);
        return g_tmRaidHudBody;
    }
    if (!online().ownsBattle()) {
        return nullptr;
    }
    const int mainSlot = team_hud_detail::mainSlotFor(int(side), online().localTeamSlot());
    return mainSlot != int(side) && *tagFighterSlot(mainSlot) ? tagFighterBody(mainSlot) : nullptr;
}

__declspec(naked) void teamMainHudBodyHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je stock
        pushad
        mov ecx, ebx
    }
    TEAM_PRESERVED_CALL(teamMainHudBody)
    __asm {
        test eax, eax
        jz restore
        mov [esp], eax  // saved EDI, used only by the native HUD copy
    restore:
        popad
        mov eax, [g_tmMainHudMaxHp]
        test eax, eax
        jnz done_max
    stock:
        mov eax, [gameImage]
        mov eax, [eax + 1C5108h]
    done_max:
        popfd
        jmp dword ptr [g_tmMainHudBodyNext]
    }
}

__declspec(naked) void teamRaidDamageHook() {
    __asm {
        sub [edi + 0B8h], eax
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_dmg
        pushad
        mov ecx, edi
    }
    TEAM_PRESERVED_CALL(teamAbsorbRaidDamage)
    __asm {
        popad
    done_dmg:
        popfd
        jmp dword ptr [g_tmRaidDamageNext]
    }
}

__declspec(naked) void teamRaidScriptDamageHook() {
    __asm {
        cmp dword ptr [g_teamCircuit], 0
        je stock
        pushad
        mov ecx, esi
    }
    TEAM_PRESERVED_CALL(teamAbsorbRaidDamage)
    __asm {
        popad
    stock:
        cmp [esi + 0B8h], edi
        jmp dword ptr [g_tmRaidScriptDamageNext]
    }
}

__declspec(naked) void teamMoonHook() {
    __asm {
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        jne restore_moon
        cmp dword ptr [g_tagBattleFlag], 0
        je stock
    restore_moon:
        pushad
        mov ecx, esi
    }
    TEAM_PRESERVED_CALL(teamInitMoon)
    __asm {
        popad
    stock:
        popfd
        mov eax, [ebp + 8]
        mov [esi + 104h], eax
        jmp dword ptr [g_tmMoonNext]
    }
}

// --- CSS input, DirectInput pad polling, and XInput hooks ---

__declspec(naked) void teamCssInputHook() {
    __asm {
        cmp dword ptr [g_teamCss], 0
        je stock
        pushad
        mov ecx, 2
        sub ecx, edi
    }
    TEAM_PRESERVED_CALL(teamCssRepeat)
    __asm {
        mov [esp + 10h], eax  // saved EBX
        mov [ebp - 10h], eax
        popad
    stock:
        lea esi, [edx + 4]
        test edx, edx
        jmp dword ptr [g_tmCssInputNext]
    }
}

__declspec(naked) void teamPadStatusHook() {
    __asm {
        call dword ptr [eax + 24h]
        pushfd
        test eax, eax
        jns got_state
        mov ecx, edi
        mov edx, [esp + 18h]
        call teamNeutralPad
        popfd
        mov edi, [esp + 14h]
        jmp dword ptr [g_tmPadNext]
    got_state:
        mov eax, [esp + 18h]
        cmp eax, 16
        jae done_poll
        bts dword ptr [g_teamValidPads], eax
    done_poll:
        popfd
        mov eax, [esp + 10h]
        jmp dword ptr [g_tmPadStatusNext]
    }
}

__declspec(naked) void teamXInputHook() {
    __asm {
        cmp dword ptr [g_teamExternalInputs], 0
        jne stock
        cmp dword ptr [g_teamPlayback], 0
        jne stock
        cmp dword ptr [g_teamCss], 0
        jne use_mapping
        cmp dword ptr [g_teamCircuit], 0
        je stock
    use_mapping:
        pushad
        lea edx, [ebp - 3Ch]
    }
    TEAM_PRESERVED_CALL(teamPollXInput)
    __asm {
        popad
        jmp dword ptr [g_tmXNormalized]
    stock:
        mov ebx, dword ptr [g_tmXRead]
        mov ebx, dword ptr [ebx]
        jmp dword ptr [g_tmXInputNext]
    }
}

// --- KO tracking, revival, and frozen-slot guards ---

__declspec(naked) void teamKoHitHook() {
    __asm {
        mov [edi + 1B2h], al
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_ko
        pushad
        mov ecx, edi
        mov edx, [esp + 38h]  // original ESP + 14h before PUSHFD/PUSHAD
    }
    TEAM_PRESERVED_CALL(teamRememberKo)
    __asm {
        popad
    done_ko:
        popfd
        jmp dword ptr [g_tmKoHitNext]
    }
}

__declspec(naked) void teamKoScriptHook() {
    __asm {
        mov [esi + 1B2h], al
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_ko
        pushad
        mov ecx, esi
        mov edx, ebx
    }
    TEAM_PRESERVED_CALL(teamRememberKo)
    __asm {
        popad
    done_ko:
        popfd
        jmp dword ptr [g_tmKoScriptNext]
    }
}

__declspec(naked) void teamRevivalHook() {
    __asm {
        mov byte ptr [edi + 1B2h], 0
        pushfd
        cmp dword ptr [g_teamCircuit], 0
        je done_revive
        pushad
        mov ecx, edi
    }
    TEAM_PRESERVED_CALL(teamRevive)
    __asm {
        popad
    done_revive:
        popfd
        jmp dword ptr [g_tmRevivalNext]
    }
}

#undef TEAM_PRESERVED_CALL

#define TEAM_FROZEN_SLOT_HOOK(name, reg) \
    __declspec(naked) void team##name##Hook() { \
        __asm { cmp byte ptr [reg], 0 } \
        __asm { je frozen_skip } \
        __asm { cmp dword ptr [g_teamFrozenMask], 0 } \
        __asm { je keep } \
        __asm { push eax } \
        __asm { movzx eax, byte ptr [reg + 4] } \
        __asm { cmp eax, 4 } \
        __asm { jae keep_pop } \
        __asm { bt dword ptr [g_teamFrozenMask], eax } \
        __asm { pop eax } \
        __asm { jc frozen_skip } \
        __asm { keep: } \
        __asm { jmp dword ptr [g_tm##name##Next] } \
        __asm { keep_pop: } \
        __asm { pop eax } \
        __asm { jmp dword ptr [g_tm##name##Next] } \
        __asm { frozen_skip: } \
        __asm { jmp dword ptr [g_tm##name##Skip] } \
    }
TEAM_FROZEN_SLOT_HOOK(Face, esi)
TEAM_FROZEN_SLOT_HOOK(Update, edi)
#undef TEAM_FROZEN_SLOT_HOOK

__declspec(naked) void teamActionHook() {
    __asm {
        cmp dword ptr [g_teamFrozenMask], 0
        je stock
        cmp byte ptr [edi - 320h], 0
        je stock
        push eax
        movzx eax, byte ptr [edi - 31Ch]
        cmp eax, 4
        jae stock_pop
        bt dword ptr [g_teamFrozenMask], eax
        pop eax
        jc frozen_skip
    stock:
        cmp byte ptr [edi - 320h], 0
        jmp dword ptr [g_tmActionNext]
    stock_pop:
        pop eax
        jmp stock
    frozen_skip:
        jmp dword ptr [g_tmActionSkip]
    }
}

// --- Friendly-fire side rejection and human input routing ---

#define TEAM_SIDE_REJECT_HOOK(name) \
    __declspec(naked) void team##name##SideHook() { \
        __asm { cmp dword ptr [g_teamCircuit], 0 } \
        __asm { jne enforce } \
        __asm { test dword ptr [edi + 3Ch], 200h } \
        __asm { jmp dword ptr [g_tm##name##SideNext] } \
        __asm { enforce: } \
        __asm { jmp dword ptr [g_tm##name##Reject] } \
    }
TEAM_SIDE_REJECT_HOOK(Hit)
TEAM_SIDE_REJECT_HOOK(Throw)
#undef TEAM_SIDE_REJECT_HOOK

__declspec(naked) void teamHumanInput() {
    // ECX is the logical port only for the duration of 0C2F10. The caller
    // reloads physical slot EDX at 0C571A before reading/writing its track.
    __asm {
        movzx eax, byte ptr [edx - 2E6h]
        cmp eax, 3
        ja neutral
        cmp edx, dword ptr [g_teamDirections + eax * 4]
        jne neutral
        cmp dword ptr [g_teamPlayback], 0
        jne neutral
        movsx ecx, byte ptr [g_teamSlotPort + eax]
        cmp ecx, 3
        ja neutral
        jmp dword ptr [g_teamOriginalInput]
    neutral:
        mov byte ptr [edx], 0
        mov eax, [esp + 4]
        mov dword ptr [eax], 0
        mov eax, [esp + 8]
        mov dword ptr [eax], 0
        ret
    }
}

} // namespace mbaacc
