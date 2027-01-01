#pragma once
// Host clock verification and seasonal menu picture selection (Christmas, New Year, Birthday).
#include "../../i18n/api.h"

namespace seasonal_menu::detail {
enum class Picture { None, Christmas, NewYear00, NewYear01, Birthday00 };

struct Random {
    uint32_t state{};

    uint32_t next() noexcept {
        state = state * 1103515245u + 12345u;
        return (state >> 16) & 32767u;
    }
};

inline Picture select(WORD month, WORD day, Random& random) noexcept {
    if (month == 12 && (day == 24 || day == 25)) {
        return Picture::Christmas;
    }
    if (month == 1 && day >= 1 && day <= 3) {
        return (random.next() & 31) == 0 ? Picture::NewYear01 : Picture::NewYear00;
    }
    if (month == 9 && day >= 9 && day <= 30) {
        return Picture::Birthday00;
    }
    return Picture::None;
}

using HostClock = void(WINAPI*)(LPSYSTEMTIME);
constexpr DWORD clockSlot = 0x16B06C;

// The supported executable has two indirect calls through this same import.
// Check their live operands after image relocation, without touching the IAT.
inline bool clockSites(const BYTE* gameImage) noexcept {
    if (!gameImage || gameImage != i18n::image) {
        return false;
    }
    for (const DWORD rva : {0x099E76u, 0x09B6CEu}) {
        const auto* site = gameImage + rva;
        if (site[0] != 0xff || site[1] != 0x15 ||
            i18n::readUnaligned<const BYTE*>(site + 2) != gameImage + clockSlot) {
            return false;
        }
    }
    return true;
}

struct Calendar {
    Picture picture{};
    uint32_t date{};
    unsigned remaining{};
    Random random{};

    // Return true only on a new choice. Locale, device and page changes never roll.
    bool refresh(const BYTE* gameImage) noexcept {
        if (remaining) {
            --remaining;
            return false;
        }
        remaining = 59;
        SYSTEMTIME now{};
        const auto readClock = i18n::readUnaligned<HostClock>(gameImage + clockSlot);
        if (readClock) {
            readClock(&now);
        }
        const uint32_t key = (uint32_t(now.wYear) << 16) | (uint32_t(now.wMonth) << 8) | now.wDay;
        if (key == date) {
            return false;
        }
        date = key;
        const uint32_t seconds = (now.wHour * 60u + now.wMinute) * 60u + now.wSecond;
        random.state = key * 2654435761u + seconds * 1000u + now.wMilliseconds;
        picture = now.wYear ? select(now.wMonth, now.wDay, random) : Picture::None;
        return true;
    }
};
} // namespace seasonal_menu::detail
