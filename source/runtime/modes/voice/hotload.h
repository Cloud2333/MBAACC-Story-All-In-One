#pragma once
// Live SE bank hot-swapping, combined round-call playback hook, and stock voice restoration.
#include "custom_scan.h"

namespace system_voice {
// Steam 11270cf2..., x86 RVAs. 121110 fills the first 200 entries of the
// larger sound table via 120F90 (pack load), 120BF0 (name), 066D20 (gain).
// Retain the original objects and names. Missing slots then fall back even
// if a locale switch temporarily makes virtual file access unavailable.
constexpr DWORD normalSe = 0x3D2D90;
constexpr DWORD soundDevice = 0x3D4698;
constexpr DWORD seVolume = 0x3D4DF0;
static_assert(lastSlot < 200);

inline void*& sound(int slot) noexcept {
    return i18n::global<void*>(normalSe + slot * 4);
}

// Shared by the two host classes used here (sound and option row). Both
// own their payload and expose the scalar deleting destructor at vtbl[0].
struct HostDelete {
    void operator()(void* object) const noexcept {
        if (!object) {
            return;
        }
        using Delete = void*(__thiscall*)(void*, unsigned);
        (*static_cast<Delete**>(object))[0](object, 1);
    }
};

using HostObject = std::unique_ptr<void, HostDelete>;

struct Override {
    void* original{};
    void* replacement{}; // owned by the host while installed
};

inline std::array<Override, slotCount> overrides{};
inline std::array<HostObject, roundCount> combined{};
inline int pendingNumber = 0;
constexpr float announcerStep = 1.0f / 60.0f; // 18CE5C
inline int previewSlot = -1;
inline bool suspended = false;
inline const char* activeBuiltin = nullptr;

// Local modes and replays share the normal SE bank. Match the host flags
// used by offlineBattleContext without its story and overlay exclusions.
inline bool requiresStock() noexcept {
    return i18n::global<DWORD>(mbaa::rva::menu::kScreen) == 26 ||
           i18n::global<DWORD>(0x1CA98C) != 0 || i18n::global<DWORD>(0x3E9C50) != 0 ||
           i18n::global<DWORD>(0x3E9C4C) == 1;
}

inline void* clipObject(int clip) noexcept {
    if (clip < firstSlot || clip >= firstSlot + clipCount) {
        return nullptr;
    }
    return clip < firstCombined ? sound(clip) : combined[clip - firstCombined].get();
}

inline void stopPreview() noexcept {
    if (previewSlot >= firstSlot) {
        if (auto object = clipObject(previewSlot)) {
            i18n::host<HRESULT(__thiscall*)(void*)>(0x066CC0)(object);
        }
        previewSlot = -1;
    }
}

inline void setVolume(void* object, int volume) noexcept {
    if (object) {
        i18n::host<int(__thiscall*)(void*, int)>(0x066D20)(object, volume);
    }
}

// 0AF28E..0AF2BE stores the displayed digit and a separate Final Round bit.
// 0FD100 resets both one-shot latches and the animation clock, including on
// a same-number restart. Pausing freezes that clock (0B2E63).
inline int announcedNumber() noexcept {
    if (i18n::global<DWORD>(mbaa::rva::menu::kScreen) != 1 || i18n::global<int>(0x1B4DD0)) {
        return 0;
    }
    const int number = i18n::global<int>(0x1B4DD4);
    return number >= 1 && number <= roundCount ? number : 0;
}

inline HRESULT __fastcall playQueued(void* original, int slot) noexcept {
    const auto play = i18n::host<HRESULT(__thiscall*)(void*)>(0x066C60);
    if (slot != 75 && !pendingNumber) {
        return play(original);
    }
    if (slot == fight || slot == 86 || suspended || requiresStock()) {
        pendingNumber = 0;
    } else if (slot == 75 || slot == 76 + pendingNumber) {
        const int number = announcedNumber();
        const auto elapsed = i18n::global<float>(0x3B4DB0);
        const bool prefix = i18n::global<int>(0x3B4BBC) != 0;
        const bool digit = i18n::global<int>(0x3B4BAC) != 0;
        // 0FE8C9 and 0FE8FA test >0.5 and >1.5, then 0FEC8C adds 1/60
        // before the queue drains. Ignore unrelated script SEs with the same ID.
        if (slot == 75 && !pendingNumber && number && prefix && !digit && elapsed > .5f &&
            elapsed <= .5f + 2 * announcerStep) {
            if (auto object = combined[number - 1].get()) {
                // 12192E mirrors 3D4DF0 here, with the host's focus mute applied.
                setVolume(object, i18n::field<int>(original, 0x18));
                const auto result = play(object);
                if (SUCCEEDED(result)) {
                    pendingNumber = number;
                    return result;
                }
            }
        } else if (slot != 75 && pendingNumber == number && prefix && digit && elapsed > 1.5f &&
                   elapsed <= 1.5f + 2 * announcerStep) {
            pendingNumber = 0;
            return S_OK;
        }
    }
    return play(original);
}

// 12195F supplies ECX = object, ESI = request index. Keep stock traversal,
// ordering, request history and queue clearing intact, even for a skipped digit.
__declspec(naked) inline void queuedPlayHook() {
    __asm {
        mov edx, esi
        jmp playQueued
    }
}

inline void restoreStock() noexcept {
    stopPreview();
    pendingNumber = 0;
    activeBuiltin = nullptr;
    for (auto& clip : combined) {
        clip.reset();
    }
    for (int i = 0; i < slotCount; ++i) {
        auto& state = overrides[i];
        if (!state.replacement) {
            continue;
        }
        auto& object = sound(firstSlot + i);
        if (object == state.replacement) {
            setVolume(state.original, i18n::field<int>(object, 0x18));
            object = state.original;
            HostDelete{}(state.replacement);
        } else {
            // A host bank reinitialization already consumed the prior live object.
            HostDelete{}(state.original);
        }
        state = {};
    }
}

inline HostObject createSound(Bytes& wave) noexcept {
    // WAV branch at 121075..12107F. The descriptor is passed on the stack
    // (ret 4). 0662A0 copies the payload to DirectSound before returning.
    struct WaveInput {
        BYTE* bytes;
        DWORD reserved, length;
    } input{wave.data(), 0, DWORD(wave.size())};

    static_assert(sizeof(WaveInput) == 12);
    return HostObject(i18n::host<void*(__stdcall*)(WaveInput*)>(0x0662A0)(&input));
}

inline bool apply(size_t next, bool preview) noexcept {
    stopPreview();
    if (next >= voices.size()) {
        return false;
    }
    if (suspended || !i18n::global<void*>(soundDevice)) {
        restoreStock();
        selected = next; // Options may save a preference without installing or previewing it.
        return true;
    }
    const Voice& choice = voices[next];
    int audition = fight;
    if (next == 0) {
        restoreStock();
    } else {
        std::array<HostObject, clipCount> pending{};
        int available = -1;
        try {
            const auto snap = i18n::active();
            if (!snap || !snap->catalog) {
                return false;
            }
            const int count = choice.builtin ? slotCount : customCount;
            const std::wstring customGameRoot =
                choice.builtin ? std::wstring{} : customRoot(snap->catalog->gameDirectory);
            for (int i = 0; i < count; ++i) {
                const int clip = choice.builtin ? firstSlot + i : customClip(i);
                auto raw = choice.builtin ? loadWave(*snap->catalog, choice, clip)
                                          : loadCustomWave(customGameRoot, choice, clip);
                if (raw.empty()) {
                    continue;
                }
                auto& object = pending[clip - firstSlot];
                object = createSound(raw);
                if (object && available < 0) {
                    available = clip;
                }
            }
        } catch (...) {
            i18n::report("System voice preparation failed");
            return false;
        }
        if (available < 0) {
            return false;
        }
        // Custom clips load in numeric order, so 01 wins whenever 11 is absent.
        if (!pending[fight - firstSlot]) {
            audition = available;
        }
        // This runs only from the startup/Options worker between host updates.
        // Commit after all allocation has finished, leaving the previous bank
        // intact on a failed selection. Copy the live volume including mute.
        restoreStock();
        for (int i = 0; i < roundCount; ++i) {
            combined[i] = std::move(pending[slotCount + i]);
        }
        const int fallbackVolume = i18n::global<int>(seVolume);
        for (int i = 0; i < slotCount; ++i) {
            if (pending[i]) {
                auto& object = sound(firstSlot + i);
                const int level =
                    object ? i18n::field<int>(object, 0x18) : fallbackVolume;
                setVolume(pending[i].get(), level);
                overrides[i] = {object, pending[i].release()};
                object = overrides[i].replacement;
            }
        }
    }
    selected = next;
    activeBuiltin = (next > 0 && choice.builtin) ? choice.builtin : nullptr;
    if (auto object = preview ? clipObject(audition) : nullptr) {
        // Same immediate player invoked by 12196A when draining g_seRequests.
        // Do not flush that queue here: other menu clicks belong to the host.
        const auto play = i18n::host<HRESULT(__thiscall*)(void*)>(0x066C60);
        if (audition >= firstCombined) {
            auto prefix = sound(75);
            setVolume(object,
                      prefix ? i18n::field<int>(prefix, 0x18) : i18n::global<int>(seVolume));
        }
        if (SUCCEEDED(play(object))) {
            previewSlot = audition;
        }
    }
    return true;
}

inline bool refresh() noexcept {
    try {
        const auto snap = i18n::active();
        if (!snap || !snap->catalog) {
            return false;
        }
        scan(*snap->catalog);
        if (!suspended && i18n::global<void*>(soundDevice) && selected > 0 &&
            selected < voices.size() && voices[selected].builtin &&
            voices[selected].builtin == activeBuiltin) {
            return true;
        }
        if (!apply(selected, false)) {
            restoreStock();
            selected = entry = 0;
        }
        return true;
    } catch (...) {
        restoreStock();
        selected = entry = 0;
        i18n::report("System voice scan failed");
        return false;
    }
}

// Change ownership only on transitions at the game worker's dispatch boundary.
inline void suspend(bool excluded) noexcept {
    // Called before each scene dispatch. Expire even if the previous update
    // never reached Play (e.g. a missing digit object or an interrupted intro).
    // The update *entering* with t > 1.5 still has to issue the digit.
    if (pendingNumber &&
        (pendingNumber != announcedNumber() || !i18n::global<int>(0x3B4BBC) ||
         i18n::global<int>(0x3B4BAC) || i18n::global<float>(0x3B4DB0) > 1.5f + announcerStep)) {
        pendingNumber = 0;
    }
    if (suspended == excluded) {
        return;
    }
    suspended = excluded;
    if (excluded) {
        restoreStock();
    } else if (selected && !apply(selected, false)) {
        i18n::report("System voice resume failed");
    }
}

inline int __cdecl loadNormalSe() {
    restoreStock();
    const int count = i18n::host<int(__cdecl*)()>(0x121110)();
    suspended = requiresStock();
    refresh();
    return count;
}

inline void __cdecl unloadNormalSe() {
    suspended = false;
    restoreStock();
    i18n::host<void(__cdecl*)()>(0x120B80)();
}
} // namespace system_voice
