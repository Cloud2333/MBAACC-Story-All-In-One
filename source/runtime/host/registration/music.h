#pragma once
// Expansion BGM hook registration: OggStream error-cleanup double-free guard
// (0x0669FC), Special CSS BGM continuity skip (0x07E94B), and menu BGM reset
// (0x0856FD).
#include "../x86/music.h"
#include "../../i18n/install.h"

namespace mbaacc::expansion::bgm {
void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    stock.match(0x07E94B, 20);
    i18n::require(
        !memcmp(base + 0x07E94B,
                "\xE8\x30\x2D\x0A\x00\xB9\x63\x00\x00\x00\xE8\x46\x2A\x0A\x00\xE8\xB1\x2C\x0A\x00",
                20),
        "Special CSS BGM initialization");
    static constexpr struct {
        DWORD rva, target;
    } kOperands[] = {
        {0x085582, kBgmStream},
        {0x08559C, kBgmStream},
        {0x1215EF, currentSlot},
        {0x12164E, 0x3D2744},
        {0x12141B, kBgmTable + 16},
        {0x120CFB, kBgmTable + 8},
        {0x120E20, kBgmTable + 8 + 150 * 0x30},
        {0x1214F8, 0x16B07C},
    };
    for (const auto& op : kOperands) {
        stock.operand(op.rva, op.target);
    }
    static constexpr struct {
        DWORD rva, size;
    } kMatches[] = {
        {0x1214C4, 5},    {0x1215B1, 0x30}, {0x121880, 0x3C},
        {0x06DCE4, 0x19}, {0x06DBEC, 3},    {0x0669FA, 30},
        {0x06DD86, 21},   {0x0855DD, 5},    {0x121693, 5},
    };
    for (const auto& m : kMatches) {
        stock.match(m.rva, m.size);
    }
    stop = base + kBgmStop;
    load = base + 0x07E950;
    after = base + 0x07E95F;
    hooks.push_back(i18n::call(0x0669FC, 0x06DD60, destroyFailedOggStream));
    hooks.push_back(i18n::jump(0x07E94B, 5, cssInit));
    hooks.push_back(i18n::call(0x0856FD, 0x085580, resetMenu));
}
} // namespace mbaacc::expansion::bgm
