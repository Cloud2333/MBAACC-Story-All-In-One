#pragma once
// Continuous character-select BGM management across Special menus and CCharaSelect visits.
#include "../../../core/host_sites.h"
#include "player.h"

namespace mbaacc::expansion::bgm {
namespace audio = special::music;
using special::engine::word;
constexpr int characterSelect = 99;
using audio::currentSlot;

struct Background {
    bool active{}, browsing{};
    int previous = -1;
    ULONGLONG retry{};

    bool current() const noexcept {
        return word(currentSlot) == characterSelect && audio::audible();
    }

    void resume() noexcept {
        if (!active || special::session.nav.page == special::Page::Music) {
            return;
        }
        browsing = true;
        const auto now = GetTickCount64();
        if (now < retry) {
            return;
        }
        retry = now + 500;
        if (current()) {
            audio::volume(audio::focusedVolume());
            return;
        }
        if (audio::audible()) {
            audio::stopNative();
        }
        // Legacy playback can leave its loop point in this shared slot.
        i18n::ScopedForceStock stock;
        setSharedBgmLoop(characterSelect, 0);
        if (!audio::native(characterSelect)) {
            i18n::report("Special character select BGM unavailable");
            retry = now + 2000;
        }
    }

    void yield() noexcept {
        browsing = false;
        retry = 0;
        if (audio::audible()) {
            audio::stopNative();
        }
    }

    void begin() noexcept {
        if (!active) {
            active = true;
            previous = audio::audible() ? int(word(currentSlot)) : -1;
        }
        if (special::session.nav.page == special::Page::Music) {
            yield();
        } else {
            resume();
        }
    }

    void end() noexcept {
        if (!active) {
            return;
        }
        // Screen 25 normally has no cue (085580 destroys the stream).
        // Restore a playing menu slot only if one really existed on entry.
        const int slot = special::engine::screen() == 25 ? previous : -1;
        if (browsing && current() && slot != characterSelect) {
            audio::stopNative();
        }
        if (slot >= 0 && (int(word(currentSlot)) != slot || !audio::audible()) &&
            !audio::native(slot)) {
            i18n::report("Special menu BGM restore failed");
        }
        *this = {};
    }
};

inline Background background;

// 0856FD -> 085580 releases the stream *before* its 0855DD stop.
// Lend the synchronous reset an empty slot, keeping the exact playing
// DirectSound object, loop cursor and flags. No pointers cross a frame.
inline void __cdecl resetMenu() {
    auto& stream = i18n::global<void*>(kBgmStream);
    const bool retain = background.browsing && background.current();
    auto* saved = retain ? std::exchange(stream, nullptr) : nullptr;
    i18n::host<void(__cdecl*)()>(0x085580)();
    if (saved) {
        stream = saved;
        audio::volume(audio::focusedVolume());
    }
}
} // namespace mbaacc::expansion::bgm
