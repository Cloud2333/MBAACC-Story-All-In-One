#pragma once
// Rollback x86 hook registration: validates stock code/relocation signatures
// and installs the 26 render-suppression, audio-clock/transition, and outer
// frame-order probe hooks used during rollback transactions and diagnostics.
#include "../x86/rollback.h"
#include "../../core/hooks.h"

namespace rollback_x86 {
inline void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    const auto va = [base](DWORD rva) noexcept {
        return DWORD(base + rva);
    };
    const auto add = [&](Hook hook, std::initializer_list<BYTE> code, DWORD operand = 0,
                         const char* tailZeroMsg = nullptr) {
        stock.match(hook.rva, hook.span);
        require(!memcmp(base + hook.rva, code.begin(), code.size()),
                "Rollback instruction mismatch");
        if (operand) {
            stock.checkRelocation(hook.rva + DWORD(code.size()), operand);
        }
        if (tailZeroMsg) {
            require(!base[hook.rva + hook.span - 1], tailZeroMsg);
        }
        require(code.size() + (operand ? 4 : 0) + (tailZeroMsg ? 1 : 0) == hook.span,
                "Incomplete rollback signature");
        hooks.push_back(hook);
    };
    const auto addJump = [&](DWORD& next, DWORD rva, DWORD span, void (*fn)(),
                             std::initializer_list<BYTE> code, DWORD operand = 0,
                             const char* tailZeroMsg = nullptr) {
        next = va(rva + span);
        add(jump(rva, span, fn), code, operand, tailZeroMsg);
    };
    const auto addCall = [&](DWORD& next, DWORD rva, DWORD target, void (*fn)(),
                             std::initializer_list<BYTE> code) {
        next = va(target);
        add(call(rva, target, fn), code);
    };

    // --- Shared branch exits and relocated host data/callee pointers ---
    less = va(0x078577);
    failed = va(0x078614);
    doneEffect = va(0x106F03);
    doneSprite = va(0x07CE74);
    cleanup = va(0x0B387C);
    yes = va(0x0C28B9);
    no = va(0x0C27F7);
    stopDone = va(0x0B65B6);
    stockSprite = va(0x1864E0);
    voiceSlotBase = va(0x3D4500);
    musicSlot = va(0x3D2748);
    hudHideFlag = va(0x1BB6A2);
    counter = va(0x3D8C74);
    effectLookup = va(0x10FB60);
    nativeStop = va(0x121730);

    // --- Render, particle, stage-layer, shader, sprite, and HUD suppression ---
    addJump(nodeANext, 0x06D1B0, 5, nodeAHook, {0x53, 0x56, 0x85, 0xC9, 0x57});
    addJump(nodeBNext, 0x06D220, 5, nodeBHook, {0x53, 0x56, 0x85, 0xC9, 0x57});
    addJump(nodeCNext, 0x06D290, 5, nodeCHook, {0x53, 0x56, 0x85, 0xC9, 0x57});
    addJump(particleNext, 0x0784FA, 5, particleHook, {0x3B, 0x4E, 0x0C, 0x72, 0x78});
    addCall(appendNext, 0x109B6A, 0x104F60, appendHook, {0xE8, 0xF1, 0xB3, 0xFF, 0xFF});
    addJump(iterateNext, 0x105030, 5, iterateHook, {0x56, 0x8B, 0x31, 0x33, 0xC0});
    addCall(blurNext, 0x10A051, 0x118C70, blurHook, {0xE8, 0x1A, 0xEC, 0x00, 0x00});
    addJump(effectNext, 0x106908, 5, effectHook, {0xE8, 0x53, 0x92, 0x00, 0x00});
    addCall(refractDrawNext, 0x0B351C, 0x118EC0, refractDrawHook, {0xE8, 0x9F, 0x59, 0x06, 0x00});
    addJump(spriteNext, 0x07CCED, 5, spriteHook, {0xB9}, 0x1864E0);
    addJump(fighterSpriteNext, 0x0710E0, 9, fighterSpriteHook,
            {0x55, 0x8B, 0xEC, 0x81, 0xEC, 0xEC, 0x00, 0x00, 0x00});
    addJump(comboDrawNext, 0x0CF510, 7, comboDrawHook, {0x80, 0x3D}, 0x1BB6A2,
            "Rollback combo HUD comparison");

    // --- Transition fencing and logical audio clock / BGM isolation ---
    addJump(transitionNext, 0x0AFC86, 5, transitionHook, {0x3D, 0x00, 0x01, 0x00, 0x00});
    addJump(if33Next, 0x0C2065, 5, if33Hook, {0x3D, 0xFF, 0x00, 0x00, 0x00});
    addJump(stopFirstNext, 0x0B64AB, 5, stopFirstHook, {0x33, 0xF6, 0x8D, 0x49, 0x00});
    addJump(stopFourthNext, 0x0B6595, 6, stopFourthHook, {0x69, 0xC0, 0xFA, 0x00, 0x00, 0x00});
    addCall(muteNext, 0x0B560D, 0x121880, muteHook, {0xE8, 0x6E, 0xC2, 0x06, 0x00});
    addCall(volumeNext, 0x0B561D, 0x121880, volumeHook, {0xE8, 0x5E, 0xC2, 0x06, 0x00});
    addJump(drainNext, 0x121950, 6, drainHook, {0x56, 0x57, 0x33, 0xFF, 0x33, 0xF6});
    addJump(voiceNext, 0x1219D0, 10, voiceHook, {0x51, 0x56, 0x8B, 0xF1, 0x8B, 0x0D}, 0x3D4500);
    addJump(startMusicNext, 0x121610, 7, startMusicHook, {0x83, 0x3D}, 0x3D2748,
            "Rollback BGM comparison");
    addJump(stopMusicNext, 0x121680, 5, stopMusicHook, {0xE8, 0xAB, 0x00, 0x00, 0x00});

    // --- Outer frame-order probe hooks ---
    addCall(battleNext, 0x07A786, 0x07A7D0, battleHook, {0xE8, 0x45, 0x00, 0x00, 0x00});
    addCall(cameraNext, 0x07A78D, 0x07AA20, cameraHook, {0xE8, 0x8E, 0x02, 0x00, 0x00});
    addCall(sceneNext, 0x07A794, 0x07AD60, sceneHook, {0xE8, 0xC7, 0x05, 0x00, 0x00});
    addJump(tickNext, 0x07A7AE, 6, tickHook, {0xFF, 0x05}, 0x3D8C74);
}
} // namespace rollback_x86
