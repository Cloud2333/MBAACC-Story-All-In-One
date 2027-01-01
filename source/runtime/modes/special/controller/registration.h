#pragma once
// Binary signature check and hook batch registration for Special Scenario and Movie playback.
#include "../scenario/world_bridge.h"
#include "../movie/native_movie.h"

namespace special {
inline std::array<i18n::Hook, 6> privateHooks{};

inline bool validate(const BYTE* base) noexcept {
    if (!base) {
        return false;
    }
    constexpr BYTE mov[] = {0x0f, 0xb6, 0x05};
    constexpr BYTE test[] = {0x85, 0xc0, 0x0f, 0x84, 0xd1, 0xfc, 0xff, 0xff};
    const auto call = [base](DWORD rva, DWORD dest) noexcept {
        return base[rva] == 0xe8 && rva + 5 + i18n::readUnaligned<DWORD>(base + rva + 1) == dest;
    };
    const DWORD operand = i18n::readUnaligned<DWORD>(base + 0x0CB56F);
    // Raw mapped PE copies have their preferred operand. The live image must
    // have exactly its relocated VA, mirroring StockImage::operand.
    return !memcmp(base + 0x0CB56C, mov, sizeof(mov)) &&
           (operand == DWORD(base) + 0x1C9C97 || (base != i18n::image && operand == 0x5C9C97)) &&
           !memcmp(base + 0x0CB9F7, test, sizeof(test)) && call(0x0CB9EA, 0x073A20) &&
           call(0x0CBA1E, 0x115990) && call(0x09066B, 0x090970) && call(0x0866E7, 0x0DAEA0);
}

// expansion::install appends these six sites to the shared hook batch.
// Validation and installation happen once for the complete set.
inline bool install(BYTE* base) noexcept {
    privateHooks = {};
    if (!validate(base)) {
        return false;
    }
    scenario::bridge::addresses(base);
    privateHooks = {i18n::jump(0x0CB56C, 7, scenario::bridge::enter),
                    i18n::call(0x0CB9EA, 0x073A20, scenario::bridge::path),
                    i18n::jump(0x0CB9F7, 8, scenario::bridge::afterLoad),
                    i18n::call(0x0CBA1E, 0x115990, scenario::bridge::first),
                    i18n::call(0x09066B, 0x090970, scenario::guard),
                    i18n::call(0x0866E7, 0x0DAEA0, movie::tick)};
    return true;
}
} // namespace special
