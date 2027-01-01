#pragma once
// Opening movie playback state machine and screen-3 native selector/receipt hooks.
#include "../controller/session.h"

namespace special::movie {
enum class Phase { Idle, Queued, Playing, Returning };

struct State {
    Phase phase{};
    const catalog::Movie* entry{};
    std::wstring path;
    uint64_t generation{};
    bool selected{}, opened{}, receipt{};
};

inline State play;

inline bool owns() noexcept {
    return play.phase != Phase::Idle;
}

inline void reset() noexcept {
    play = {};
}

inline bool queue(const catalog::Movie& entry) noexcept {
    try {
        if (owns() || !offlineBattleContext() || engine::screen() != 25) {
            return false;
        }
        std::wstring path;
        if (entry.stock) {
            const auto root = stockpac::detail::gameRoot();
            if (root.empty()) {
                return false;
            }
            path = root + catalog::wide(entry.path);
        } else {
            path = catalog::physical(entry.path, i18n::current());
        }
        if (path.empty() || path.size() >= MAX_PATH) {
            return false;
        }
        i18n::FileHandle file{CreateFileW(path.c_str(), GENERIC_READ,
                                          FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                          nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        LARGE_INTEGER size{};
        if (file.value == INVALID_HANDLE_VALUE || GetFileType(file.value) != FILE_TYPE_DISK ||
            !GetFileSizeEx(file.value, &size) || size.QuadPart <= 0) {
            return false;
        }
        play = {Phase::Queued, &entry, std::move(path), session.generation};
        return true;
    } catch (...) {
        return false;
    }
}

inline void start() noexcept {
    if (play.phase != Phase::Queued) {
        return;
    }
    if (play.generation != session.generation || engine::screen() != 25 ||
        !offlineBattleContext()) {
        reset();
        session.nav.failed = true;
        return;
    }
    play.phase = Phase::Playing;
    engine::enter(3, 5);
    engine::trace("movie", play.entry->id.c_str());
}

inline const char* selected(const char* stock, const char* alias, wchar_t* buffer,
                            size_t capacity) noexcept {
    if (play.phase != Phase::Playing) {
        return nullptr; // ordinary random OP
    }
    // An empty filename fails the native open. A null return would accidentally
    // let the ordinary selector substitute a different OP.
    if (!play.entry || play.generation != session.generation) {
        return "";
    }
    if (play.entry->stock && play.entry->path == "Movie/MBAA_OP.mpeg" && stock) {
        play.selected = true;
        return stock;
    }
    if (!buffer || !alias || play.path.size() >= capacity) {
        return "";
    }
    wmemcpy(buffer, play.path.c_str(), play.path.size() + 1);
    play.selected = true;
    return alias;
}

inline void opened(bool ok) noexcept {
    if (play.phase == Phase::Playing && play.selected) {
        play.receipt = true;
        play.opened = ok;
    }
}

// W2 can insert one CALL immediately after 119960 in the existing selector.
// 0DAF7B still needs the original EAX. Other registers and flags are untouched.
__declspec(naked) inline void receipt() noexcept {
    MBAACC_SAVE_STATE
    __asm {
        cmp eax,1
        sete al
        movzx eax,al
        push eax
        call opened
        add esp,4
    }
    MBAACC_RESTORE_STATE
    __asm ret
}

inline void __cdecl tick() noexcept {
    if (play.phase != Phase::Playing) {
        if (play.phase != Phase::Returning) {
            i18n::host<void(__cdecl*)()>(0x0DAEA0)();
        }
        return;
    }
    const auto raw = i18n::host<int(__cdecl*)()>(0x0DAEE0)();
    if (!raw) {
        return;
    }
    play.phase = Phase::Returning;
    engine::trace("movie-end", play.entry->id.c_str(), raw);
    engine::menu(!play.selected || !play.receipt || !play.opened);
}

inline void observe(unsigned screen) noexcept {
    if (!owns() || play.phase == Phase::Queued || screen == 3) {
        return;
    }
    if (screen == 25) {
        if (play.phase != Phase::Returning) {
            session.requestReturn(true);
        }
        reset();
    } else if (play.phase != Phase::Returning) {
        play.phase = Phase::Returning;
        engine::menu(true);
    }
}
} // namespace special::movie
