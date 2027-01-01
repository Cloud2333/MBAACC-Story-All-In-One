#pragma once
// Integer-only Korean proportional glyph advance callbacks for command-list,
// win-screen, and story-screen native rendering hooks.
#include "api.h"

inline namespace mbaacc {
// Big-endian carrier words in bitmap-kor.json. Keep the native texture grid
// at 24 px for Win/Story screens; the screen-space pens and Korean command-list
// texture cursor use these advances.
constexpr int korProportionalAdvance(uint16_t sjisCode) noexcept {
    switch (sjisCode) {
    case 0x8140:
    case 0x8143:
    case 0x8144:
    case 0x8146:
    case 0x8147:
    case 0x8165:
    case 0x8166:
    case 0xEEFB:
        return 9;
    case 0x8149:
    case 0x8169:
    case 0x816A:
    case 0x816D:
    case 0x816E:
    case 0x8167:
    case 0x8168:
    case 0xEEFC:
    case 0xF040:
    case 0x8145:
        return 12;
    case 0x8148:
    case 0x815D:
    case 0x815E:
    case 0x8160:
        return 14;
    case 0x8250:
    case 0x8268:
    case 0x8289:
    case 0x828C:
    case 0x828A:
    case 0x8294:
    case 0x8286:
    case 0x8292:
        return 11;
    case 0x8276:
    case 0x826C:
    case 0x8297:
    case 0x828D:
    case 0x8193:
        return 18;
    case 0x81DD:
    case 0x8740:
    case 0x8741:
    case 0x8742:
    case 0x8743:
    case 0x8744:
        return 24;
    default:
        return (sjisCode >= 0x824F && sjisCode <= 0x8258) ||
                       (sjisCode >= 0x8260 && sjisCode <= 0x8279) ||
                       (sjisCode >= 0x8281 && sjisCode <= 0x829A)
                   ? 15
                   : 22;
    }
}

int __fastcall korCommandListAdvance(int height, int consumed, const BYTE* text,
                                     int stockAdvance) noexcept {
    if (i18n::activeLang() == i18n::AppLang::Kor && height == 0x20 && consumed == 2 && text) {
        const uint16_t code =
            static_cast<uint16_t>((static_cast<uint16_t>(text[0]) << 8) | text[1]);
        return korProportionalAdvance(code);
    }
    return stockAdvance;
}

// RVA 0x06FF6F (9 bytes): movzx eax, word ptr [esp+0x2A]; add [esp+0x10], eax.
// Gated strictly on Korean Command List (height=0x20, 2-byte glyph); all other
// languages and callers (Win Screen height=0x200) keep stock advance untouched.
// activeLang() is the published language mirror. Keep these per-glyph
// callbacks integer-only, without taking a reference to the locale snapshot.
int __fastcall winScreenStep(uint16_t code, int drawWidth) noexcept {
    return i18n::activeLang() == i18n::AppLang::Kor
               ? (korProportionalAdvance(code) * drawWidth + 12) / 24
               : drawWidth;
}

// Slot 0 leaves the English width accumulator at [ebp-1C] unused. The
// native loop initializes it per page. Column [ebp-18] still selects UVs.
void __fastcall updateKorStoryX(int* x, uint16_t code) noexcept {
    if (i18n::activeLang() == i18n::AppLang::Kor) {
        *x = code == 0x0D0A ? 0 : *x + korProportionalAdvance(code);
    }
}

int __fastcall storyScreenOffset(int drawWidth, int column, int x) noexcept {
    return i18n::activeLang() == i18n::AppLang::Kor ? (x * drawWidth + 12) / 24
                                                    : column * drawWidth;
}
} // namespace mbaacc
