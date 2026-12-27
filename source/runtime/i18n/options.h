#pragma once
#include "language.h"

namespace i18n {
inline constexpr char chineseOptionToken[] = "\x1f" "138";
inline constexpr char koreanOptionToken[] = "\x1f" "352";
inline constexpr char russianOptionToken[] = "\x1f" "353";
inline void* optionsControl = nullptr;
inline void* languageRow = nullptr;
inline void setLanguageControl(AppLang lang) noexcept {
    if (optionsControl && languageRow) {
        host<void(__thiscall*)(void*, const char*, int)>(0x04C9B0)(
            optionsControl, "SELECT_LANGUAGE", int(lang));
    }
}
inline bool rowCount(void* row, unsigned count) {
    if (!row || field<BYTE*>(row, 0) != image + 0x1835B4 ||
        global<BYTE*>(0x1835B4 + 0x44) != host<BYTE*>(0x034FA0)) return false;
    const auto begin = field<uintptr_t>(row, 0x58), end = field<uintptr_t>(row, 0x5C);
    return begin && end >= begin && end - begin == sizeof(void*) * count &&
           end <= field<uintptr_t>(row, 0x60);
}
inline void __fastcall appendLanguageOption(void* vec, void*, void** item) {
    void* row = item ? *item : nullptr;
    if (current()->menu && rowCount(row, 2)) {
        constexpr struct { const char* token; const char* key; int value; } choices[] = {
            {chineseOptionToken, "SIMPLIFIED_CHINESE", 2},
            {koreanOptionToken, "KOREAN", 3},
            {russianOptionToken, "RUSSIAN", 4}
        };
        static_assert(std::size(choices) + 2 == std::size(locales));
        // The row takes ownership on append. Reserve every node before touching it.
        void* storage[std::size(choices)]{};
        size_t count = 0;
        while (count < std::size(storage) && (storage[count] = allocate(0x34)) != nullptr) ++count;
        if (count != std::size(storage)) {
            while (count) host<void(__cdecl*)(void*)>(0x12C38E)(storage[--count]);
        } else {
            using Construct = void*(__thiscall*)(void*, const char*, const char*, int);
            for (size_t i = 0; i < count; ++i) {
                const auto& choice = choices[i];
                void* value = host<Construct>(0x034DB0)(storage[i], choice.token, choice.key, choice.value);
                global<void(__thiscall*)(void*, void*)>(0x1835B4 + 0x44)(row, value);
            }
        }
    }
    languageRow = rowCount(row, 5) ? row : nullptr;
    if (!languageRow) localeFailure("append.rowCount");
    host<void(__thiscall*)(void*, void**)>(0x01F960)(vec, item);
}
inline void __fastcall initLanguageControl(void* page, void*, const char* key, int slot) {
    optionsControl = page;
    options.onEnterOptions();
    host<void(__thiscall*)(void*, const char*, int)>(0x04C9B0)(
        page, key, languageRow ? int(options.requested) : slot);
}
inline void __stdcall projectSlot(void* settings) noexcept {
    if (settings) field<int>(settings, 0x17C) = active()->nativeSlot;
}
inline void __stdcall requestLanguage(void* settings, void* row, int value) noexcept {
    if (!row || row != languageRow) localeFailure("request.rowIdentity");
    else if (!rowCount(row, 5)) localeFailure("request.rowCount");
    else if (field<unsigned>(row, 0x50) >= 5) localeFailure("request.rowIndex");
    else options.onSelectionChanged(value);
    projectSlot(settings);
}
inline void __fastcall defaultLanguage(void* settings, void*) {
    host<void(__thiscall*)(void*)>(0x028730)(settings);
    if (languageRow) options.onSelectionChanged(int(AppLang::Jpn));
    projectSlot(settings);
}
inline void afterOptionsUpdate() noexcept {
    if (options.open()) options.commitPendingIfSafe();
}
inline void __cdecl updateOptions() {
    host<void(__cdecl*)()>(0x089FE0)();
    afterOptionsUpdate();
}
// 08A0D6 applies display settings and can remain on the same page. The
// consecutive F5/FA pair is a single real exit and must publish only once.
template<bool leaving> inline void __cdecl saveOptions() {
    if (options.open()) {
        if (!options.commitPendingIfSafe() && options.requested != activeLang()) options.rollback();
        if (leaving) {
            options.onExitOptions(true);
            optionsControl = languageRow = nullptr;
            if (saveLanguageIni()) traceLocale("exit.saved", int(options.committed));
        }
    }
    projectSlot(global<void*>(0x1BB170));
    host<void(__cdecl*)()>(0x028790)();
}

inline BYTE* slotResume = image + 0x0289B2;
inline BYTE* slotExit = image + 0x0289C5;
inline BYTE* updateResume = image + 0x089A57;
inline BYTE* exitResume = image + 0x0892A9;
inline BYTE* postResume = image + 0x08A028;
inline BYTE* optionsAux = image + 0x41E974;
__declspec(naked) inline void selectNativeSlot() {
    __asm test edi, edi
    __asm jz noSettings
    MBAACC_SAVE_STATE
    __asm push edi
    __asm call projectSlot
    MBAACC_RESTORE_STATE
    __asm mov eax, [edi+1E8h]
    __asm jmp [slotResume]
    __asm noSettings:
    __asm jmp [slotExit]
}
__declspec(naked) inline void writeLanguageUpdate() {
    MBAACC_SAVE_STATE
    __asm push eax
    __asm push ebx
    __asm push esi
    __asm call requestLanguage
    MBAACC_RESTORE_STATE
    __asm jmp [updateResume]
}
__declspec(naked) inline void writeLanguageExit() {
    // The exit query stashed the row at [original EBP - 4].
    MBAACC_SAVE_STATE
    __asm mov edx, [ebp+8]
    __asm push eax
    __asm push [edx-4]
    __asm push edi
    __asm call requestLanguage
    MBAACC_RESTORE_STATE
    __asm jmp [exitResume]
}
__declspec(naked) inline void beforeOptionsExitCheck() {
    MBAACC_SAVE_STATE
    __asm call afterOptionsUpdate
    MBAACC_RESTORE_STATE
    __asm mov ecx, [optionsAux]
    __asm mov ecx, [ecx]
    __asm jmp [postResume]
}
inline const Hook optionsHooks[] = {
    jump(0x0289A8, 10, selectNativeSlot),
    call(0x08845F, 0x01F960, appendLanguageOption),
    call(0x088F5D, 0x04C9B0, initLanguageControl),
    jump(0x089A51, 6, writeLanguageUpdate), jump(0x0892A3, 6, writeLanguageExit),
    call(0x089CA5, 0x028730, defaultLanguage),
    jump(0x08A022, 6, beforeOptionsExitCheck), call(0x08A206, 0x089FE0, updateOptions),
    call(0x08A0D6, 0x028790, saveOptions<false>),
    call(0x08A0F5, 0x028790, saveOptions<true>), call(0x08A0FA, 0x028790, saveOptions<true>)
};
} // namespace i18n
