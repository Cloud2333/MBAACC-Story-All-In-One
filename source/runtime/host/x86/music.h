#pragma once
// Expansion BGM hooks: Special CSS continuity jump (0x07E94B, 5B) and
// OggStream error-cleanup double-free guard (0x0669FC -> 0x06DD60).
#include "../../modes/special/music/continuity.h"

namespace mbaacc::expansion::bgm {
// Bypass the entire stop/load/start sequence on Special visits only.
// Other CSS modes still reach the shared 07E955 edition-aware loader.
const void *stop{}, *load{}, *after{};

bool __cdecl keep() noexcept {
    return background.browsing && special::engine::screen() == 20;
}

__declspec(naked) void cssInit() {
    __asm {
        call keep
        test al,al
        jnz retained
        call dword ptr [stop]
        jmp dword ptr [load]
    retained:
        jmp dword ptr [after]
    }
}

// 0668C0 error cleanup calls OggStream::dtor (0669FC -> 06DD60), which frees
// [ogg+0x310] via [ogg+0x31C], then unconditionally frees the same buffer again
// at 066A13 via [desc+0x0C]. Clear [ogg+0x31C] so the buffer is freed once.
void __fastcall destroyFailedOggStream(BYTE* ogg) {
    if (ogg) {
        *reinterpret_cast<DWORD*>(ogg + 0x31C) = 0;
    }
    i18n::host<void(__thiscall*)(void*)>(0x06DD60)(ogg);
}

} // namespace mbaacc::expansion::bgm
