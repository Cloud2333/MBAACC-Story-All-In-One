#pragma once
// C++ callbacks and resolved target pointers for Scenario Play's x86 world-battle hooks.
#include "native_dialogue.h"

namespace special::scenario::bridge {
inline BYTE* side{};
inline BYTE *resume{}, *timing{}, *success{}, *ordinary{}, *exitWorld{};

inline BOOL __cdecl intercept() noexcept {
    if (!world()) {
        return FALSE;
    }
    word(0x3B40A4) = 0xfa;
    return TRUE;
}

inline BOOL __cdecl rejected() noexcept {
    if (!world()) {
        return FALSE;
    }
    leave(0, true);
    return TRUE;
}

inline void enter() noexcept;
inline void afterLoad() noexcept;

inline void __fastcall path(char* out) noexcept {
    if (world()) {
        memcpy(out, play.path, sizeof(play.path));
    } else {
        i18n::host<void(__fastcall*)(char*)>(0x073A20)(out);
    }
}

inline int __fastcall first(void* input) noexcept {
    int result{};
    if (step(input, result)) {
        return result;
    }
    return i18n::host<int(__fastcall*)(void*)>(0x115990)(input);
}

inline void addresses(BYTE* base) noexcept {
    side = base + 0x1C9C97;
    resume = base + 0x0CB573;
    timing = base + 0x0CB687;
    success = base + 0x0CB9FF;
    ordinary = base + 0x0CB6D0;
    exitWorld = base + 0x0CBBA1;
}
} // namespace special::scenario::bridge
