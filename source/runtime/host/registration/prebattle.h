#pragma once
// Prebattle intro hook registration: validates and installs the 9 intro
// condition, sound-remap, effect-spawn, curtain-close, and SE-list sites.
#include "../x86/prebattle.h"

inline namespace mbaacc {
namespace intro {
void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    const auto va = [base](DWORD rva) noexcept {
        return reinterpret_cast<DWORD>(base + rva);
    };
    const auto add = [&](Hook h, std::initializer_list<BYTE> bytes) {
        stock.match(h.rva, h.span);
        require(bytes.size() == h.span && !std::memcmp(bytes.begin(), base + h.rva, h.span),
                "Prebattle instruction check failed");
        hooks.push_back(h);
    };
    const auto addJump = [&](DWORD& next, DWORD rva, DWORD span, void (*fn)(),
                             std::initializer_list<BYTE> bytes) {
        next = va(rva + span);
        add(jump(rva, span, fn), bytes);
    };
    const auto addCall = [&](DWORD& targetOut, DWORD rva, DWORD target, void (*fn)(),
                             std::initializer_list<BYTE> bytes) {
        targetOut = va(target);
        add(call(rva, target, fn), bytes);
    };

    // Shared branch exits for script condition, effect, and curtain trampolines.
    ifExit = va(0x0C28B9);
    ifHit = va(0x0C27F7);
    ifForce = va(0x0C27FA);
    efSingleEnd = va(0x0A9BD8);
    efFourEnd = va(0x0C63C8);
    curtainSkip = va(0x0CB6BD);

    addJump(if21Next, 0x0C1BC1, 6, if21Hook, {0x0F, 0x85, 0xF2, 0x0C, 0x00, 0x00});
    addJump(if8Next, 0x0C0F9B, 5, if8Hook, {0x8B, 0x4E, 0x08, 0x3B, 0xC8});
    addCall(stockOpponent, 0x0B63E3, 0x0BFA40, opponentHook, {0xE8, 0x58, 0x96, 0x00, 0x00});
    addJump(voiceNext, 0x0B646A, 5, voiceHook, {0x05, 0x90, 0x01, 0x00, 0x00});
    addJump(if32Next, 0x0C2034, 8, if32Hook, {0x85, 0xFF, 0x0F, 0x84, 0x7D, 0x08, 0x00, 0x00});
    addJump(efSingle, 0x0A9AFA, 10, singleEffectHook,
            {0x80, 0x78, 0x41, 0, 0x0F, 0x86, 0xD4, 0, 0, 0});
    addJump(efFour, 0x0C62EA, 10, fourEffectHook,
            {0x80, 0x78, 0x41, 0, 0x0F, 0x86, 0xD4, 0, 0, 0});
    addJump(curtainNext, 0x0CB652, 7, exitHook, {0x85, 0xC0, 0x75, 0x67, 0x83, 0xFE, 0x04});
    addCall(stockSeList, 0x09FEBD, 0x073030, seListHook, {0xE8, 0x6E, 0x31, 0xFD, 0xFF});
}
} // namespace intro
} // namespace mbaacc
