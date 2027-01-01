#pragma once
// Special Music Player: native BGM slot playback, temporary release alias, and stream polling.
#include "../controller/session.h"

inline namespace mbaacc {
void setSharedBgmLoop(int, int);
}

namespace special::music {

// --- Native BGM Slot & Stream Helpers ---

using engine::word;
using Track = catalog::Track;
constexpr DWORD table = 0x3CF220, currentSlot = 0x3CF218, stream = 0x3D4690;

inline BYTE* slot(int id) noexcept {
    if (id < 0 || id >= 150) {
        return nullptr;
    }
    auto row = i18n::image + table + id * 0x30;
    return i18n::readUnaligned<DWORD>(row) && row[16] && memchr(row + 16, 0, 32) ? row : nullptr;
}

inline bool audible() noexcept {
    auto obj = i18n::global<void*>(stream);
    return obj && word(0x3D2744) && i18n::host<int(__thiscall*)(void*)>(0x066CE0)(obj);
}

inline void stopNative() noexcept {
    i18n::host<void(__cdecl*)()>(mbaa::rva::audio::kStopBgm)();
}

inline void volume(long db) noexcept {
    // 121610 starts at -10000. Apply the same focus-aware attenuation as
    // the host, without changing the saved setting at 3CF214.
    const auto obj = i18n::global<void*>(stream);
    db = (std::clamp)(db, -10000L, 0L);
    if (obj && i18n::field<long>(obj, 0x18) != db) {
        i18n::host<void(__fastcall*)(long)>(0x121880)(db);
    }
}

inline long focusedVolume() noexcept {
    return expui::focused() ? long(word(0x3CF214)) : -10000L;
}

inline bool native(int id) noexcept {
    if (!slot(id) || !i18n::host<int(__fastcall*)(unsigned)>(0x1213A0)(unsigned(id))) {
        return false;
    }
    i18n::host<void(__cdecl*)()>(0x121610)();
    if (word(currentSlot) != DWORD(id) || !audible()) {
        return false;
    }
    volume(focusedVolume());
    return true;
}

// --- Temporary Alias Slot & Loader ---

// 1214C4 tries the archive, then 1214F6 opens the same name through
// CreateFileA. Both lookups are synchronous and share the overlay route.
inline thread_local const i18n::FileRecord* opening{};

inline std::optional<i18n::Route> resolve(const i18n::LocaleSnapshot& snap, std::string_view key,
                                          i18n::Operation op) {
    if (!opening || !snap.catalog || key != "bgm/special_music.ogg") {
        return {};
    }
    return i18n::checkedFile(*snap.catalog, opening, op);
}

struct TemporarySlot {
    static constexpr int preview = 127;
    BYTE* row;
    BYTE saved[0x30];
    const i18n::FileRecord* prior = opening;

    TemporarySlot(const Track& t, const i18n::FileRecord* file) noexcept
        : row(i18n::image + table + (file ? preview : t.slot) * 0x30) {
        memcpy(saved, row, sizeof(saved));
        if (file) {
            // Release tracks do not carry stock loop offsets.
            memset(row, 0, sizeof(saved));
            i18n::field<DWORD>(row, 0) = 1;
            memcpy(row + 16, "special_music", sizeof("special_music"));
        } else {
            // ForceStock bypasses mediaWasOpened. Restore the proper
            // edition's loop point, starting one-shot cues at zero.
            setSharedBgmLoop(t.slot, 0);
            if (!i18n::field<DWORD>(row, 4)) {
                i18n::field<double>(row, 8) = 0;
            }
        }
        i18n::field<DWORD>(row, 4) = DWORD(t.loop);
        opening = file;
    }

    ~TemporarySlot() {
        // 1215C4..1215DB have copied both loop parameters into the stream.
        opening = prior;
        memcpy(row, saved, sizeof(saved));
    }

    TemporarySlot(const TemporarySlot&) = delete;
    TemporarySlot& operator=(const TemporarySlot&) = delete;
};

inline bool load(const Track& t) {
    const auto snap = i18n::current();
    const std::string_view ref = t.source;
    if (catalog::pack(ref) == 1) {
        const auto row = slot(t.slot);
        if (!row) {
            return false;
        }
        char expected[48]{};
        _snprintf_s(expected, _TRUNCATE, "bgm/%s.ogg", reinterpret_cast<const char*>(row + 16));
        if (_stricmp(t.source.c_str() + 13, expected) != 0) {
            return false;
        }
        TemporarySlot alias(t, nullptr);
        i18n::ScopedForceStock stock;
        return native(t.slot);
    }
    if (!snap || !snap->catalog || ref.substr(0, 8) != "release:") {
        return false;
    }
    const auto file = snap->catalog->listed(ref.substr(8));
    if (!file) {
        return false;
    }
    i18n::ScopedResolveMode base(snap, "base");
    TemporarySlot alias(t, file);
    return native(TemporarySlot::preview);
}

// --- Music Player State ---

struct Player {
    const Track* track{};
    unsigned seconds{}, misses{}, retries{};
    bool repeat{};

    bool stop() noexcept {
        if (track) {
            stopNative();
        }
        *this = {};
        return true;
    }

    void close() noexcept {
        stop();
    }

    bool start(const Track& t, long db) {
        stop();
        if (audible()) {
            stopNative();
        }
        if (!load(t)) {
            engine::trace("music-open", t.source.c_str(), t.slot);
            stopNative();
            if (!load(t)) {
                engine::trace("music-failed", t.source.c_str(), t.slot);
                stopNative();
                return false;
            }
        }
        const auto obj = i18n::global<void*>(stream);
        if (!obj) {
            stopNative();
            return false;
        }
        track = &t;
        volume(db);
        repeat = i18n::field<DWORD>(obj, 0x80) != 0;
        // 06DCE9 caches total decoded bytes, 06DBEC writes nAvgBytesPerSec.
        // Read metadata from the host decoder without opening the OGG again.
        if (i18n::field<int>(obj, 0x54) == 2) {
            if (const auto ogg = i18n::field<void*>(obj, 0x38)) {
                const auto rate = i18n::field<DWORD>(ogg, 0x2F8);
                if (rate) {
                    seconds = i18n::field<DWORD>(ogg, 0x320) / rate;
                }
            }
        }
        return true;
    }

    bool update(long db, bool focused) {
        if (!track) {
            return true;
        }
        if (!focused) {
            db = -10000;
        }
        if (audible()) {
            misses = 0;
            volume(db);
            return true;
        }
        // Do not treat a single lost DirectSound status as end-of-track.
        if (++misses < 4) {
            return true;
        }
        if (!repeat) {
            return stop();
        }
        engine::trace("music-interrupted", track->source.c_str(), int(retries));
        if (retries++ || !load(*track)) {
            return false;
        }
        misses = 0;
        volume(db);
        return true;
    }
};

inline Player player;
} // namespace special::music
