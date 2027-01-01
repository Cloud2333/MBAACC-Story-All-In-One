#pragma once
// TEAM battle outline 4-hook validation and optional registration:
//   0x072073 -> 0x0710E0 (fighter primary sprite submit)
//   0x08AEBE -> 0x1116F0 (main sprite queue flush)
//   0x1116A8 -> 0x10F600 (batch append at combat->UI boundary)
//   0x1116B4 -> 0x10F8C0 (final batch flush for HUD-less frames)
#include "../x86/team_outline.h"
#include "../../i18n/install.h"

namespace team_outline {
struct OutlineHook {
    DWORD callSiteRva, expectedTargetRva;
    void (*hookProc)();
    DWORD* origTargetOutPtr;
    uint8_t stock[5];
};

inline constexpr OutlineHook outlineHooks[] = {
    {0x072073, 0x0710E0, outlineCapturePrimaryHook, &originalPrimary,
     {0xE8, 0x68, 0xF0, 0xFF, 0xFF}},
    {0x08AEBE, 0x1116F0, outlineQueueFlushHook, &originalQueue,
     {0xE8, 0x2D, 0x68, 0x08, 0x00}},
    {0x1116A8, 0x10F600, outlineBatchAppendHook, &originalAppend,
     {0xE8, 0x53, 0xDF, 0xFF, 0xFF}},
    {0x1116B4, 0x10F8C0, outlineFinalFlushHook, &originalFinalFlush,
     {0xE8, 0x07, 0xE2, 0xFF, 0xFF}},
};

inline bool checkOutlinePatch(const uint8_t* image) noexcept {
    auto& diag = detail::diag;
    diag.firstRejectReason = Reject::None;
    diag.site = diag.conflict = diag.conflictSpan = 0;
    for (const auto& h : outlineHooks) {
        const auto code = detail::element(image, h.callSiteRva, 1, 5);
        const bool target =
            code && code[0] == 0xE8 &&
            int64_t(h.callSiteRva) + 5 + detail::at<int32_t>(code, 1) != h.expectedTargetRva;
        if (!code || std::memcmp(code, h.stock, 5) || target) {
            diag.site = h.callSiteRva;
            diag.registered = false;
            detail::reject(target ? Reject::Target : Reject::Signature);
            detail::patchedImage = nullptr;
            detail::nativeBatchFlush = nullptr;
            invalidateGeneration();
            return false;
        }
    }
    return true;
}

// Call last in installTeamHooks, before validateBatch. Pass a lambda wrapping
// i18n::call and a noexcept gate rechecking TEAM active/circuit/result,
// matchId and round.tick. A false result omits all four optional calls.
template <class Hooks, class MakeCall>
inline bool registerOutlineHooks(const uint8_t* image, Hooks& hooks, MakeCall makeCall,
                                 BattleGate gate) {
    detail::patchedImage = nullptr;
    detail::battleGate = nullptr;
    detail::nativeBatchFlush = nullptr;
    auto& diag = detail::diag;
    diag.registered = false;
    diag.firstRejectReason = Reject::None;
    diag.site = diag.conflict = diag.conflictSpan = 0;
    invalidateGeneration();
    if (!gate) {
        return detail::reject(Reject::Gate);
    }
    if (!checkOutlinePatch(image)) {
        return false;
    }
    for (const auto& h : outlineHooks) {
        for (const auto& prior : hooks) {
            if (prior.rva < uint64_t(h.callSiteRva) + 5 &&
                uint64_t(prior.rva) + prior.span > h.callSiteRva) {
                diag.site = h.callSiteRva;
                diag.conflict = prior.rva;
                diag.conflictSpan = prior.span;
                return detail::reject(Reject::Overlap);
            }
        }
    }
    typename Hooks::value_type calls[_countof(outlineHooks)]{};
    for (size_t i = 0; i < _countof(outlineHooks); ++i) {
        const auto& h = outlineHooks[i];
        calls[i] = makeCall(h.callSiteRva, h.expectedTargetRva, h.hookProc);
        *h.origTargetOutPtr = reinterpret_cast<DWORD>(image + h.expectedTargetRva);
    }
    hooks.insert(hooks.end(), calls, calls + _countof(outlineHooks));
    detail::nativeBatchFlush =
        reinterpret_cast<detail::BatchFlushFn>(const_cast<uint8_t*>(image + 0x10F8C0));
    detail::battleGate = gate;
    detail::patchedImage = image;
    diag.registered = true;
    return true;
}
} // namespace team_outline
