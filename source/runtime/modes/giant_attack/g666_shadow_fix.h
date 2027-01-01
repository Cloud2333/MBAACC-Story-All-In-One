#pragma once
#include "../../platform/process.h"
#include "../../i18n/api.h"

// Steam 586E1804, image-relative offsets.
// 07AA50 -> 0C6570 -> 071C90 is shared by all four visible fighter slots.
// 06F646 stores GiantFlag at character+7C. 031008 stores AFGP's first
// argument at frame+0. 0B6C19 caches the frame at body+31C. G666's idle
// has (GiantFlag, AFGP) = (1,1), like Hermes. There are TWO independent
// vetoes: the giant submission filter, then the type-1 projection filter.
// Keep AFGP=1 for native PAni parts AND 0709D6's scale (type 0 doubles it).
// Only the shadow projection argument changes. No edits to shared HA6 data,
// tag visibility, body Z, light attenuation, mirror blend, or KO effects.
namespace g666_shadow {
constexpr DWORD kGate = 0x0720AB, kArgument = 0x0712BC;
constexpr DWORD kShadowCalls[] = {0x072114, 0x0721EC};
constexpr BYTE kGateCode[] = {
    0x8B,0x45,0xC8, 0x66,0x83,0x38,0x01, 0x0F,0x84,0x50,0x01,0x00,0x00
};
constexpr BYTE kArgumentCode[] = {0x0F,0xBF,0x07, 0xC1,0xF9,0x07, 0x50,0xC1,0xFA,0x07};
constexpr BYTE kProjectCode[] = {0x83,0x7D,0x0C,0x01, 0x75,0x12,0x33,0xC0};

inline bool check(const BYTE* base) noexcept {
    return !memcmp(base + kGate, kGateCode, sizeof(kGateCode)) &&
           !memcmp(base + kArgument, kArgumentCode, sizeof(kArgumentCode)) &&
           !memcmp(base + 0x070A3B, kProjectCode, sizeof(kProjectCode)) &&
           mbaa::CallSpec(kShadowCalls, 0x0710E0, mbaa::CheckOnly{}).matches(base);
}

// The following native JE consumes ZF. EDI is the fighter body.
__declspec(naked) void allowBody() {
    __asm {
        mov eax, dword ptr [ebp - 38h]
        test edi, edi
        jz shadow_gate_end
        test eax, eax
        jz shadow_gate_end
        cmp byte ptr [edi + 1], 27
        jne stock
        cmp byte ptr [edi + 1], 0
        ret
    stock:
        cmp word ptr [eax], 1
    shadow_gate_end:
        ret  // Null body/frame leaves ZF set for the native skip.
    }
}

// 0710E0 uses an EBP frame. Only its two fighter shadow callers qualify.
// Effects, afterimages and TEAM outline replays use different return PCs.
// SAR is part of the displaced span and must execute exactly once.
__declspec(naked) void projectionType() {
    __asm {
        test edi, edi
        jz no_frame
        test esi, esi
        jz original
        cmp byte ptr [esi + 1], 27
        jne original
        cmp word ptr [edi], 1
        jne original
        mov eax, dword ptr [ebp + 4]
        sub eax, dword ptr [gameImage]
        cmp eax, 72119h
        je project
        cmp eax, 721F1h
        jne original
    project:
        xor eax, eax
        jmp done
    no_frame:
        mov eax, 1  // 070A3B skips projection.
        jmp done
    original:
        movsx eax, word ptr [edi]
    done:
        sar ecx, 7
        ret
    }
}

inline void install(std::vector<i18n::Hook>& hooks) {
    hooks.push_back(
        {kGate, i18n::PatchKind::InlineCall, 7, 0, reinterpret_cast<const void*>(allowBody)});
    hooks.push_back({kArgument, i18n::PatchKind::InlineCall, 6, 0,
                     reinterpret_cast<const void*>(projectionType)});
}
} // namespace g666_shadow
