#pragma once
// Native screen-5 CWinDemo host: binary signature check, quote staging, and state restoration.
#include "voice.h"

namespace special::win_quotes {
// Screen 5 borrows CWinDemo and restores the captured battle state on exit.
// The player owns the VS textures and retires them after the draw queue drains.
inline void lost() noexcept;

namespace native {
using engine::byte;
using engine::screen;
using engine::word;

// --- Binary Signature Validation ---

struct Site {
    DWORD rva, target;
};

inline constexpr Site sites[] = {{0x08B3EE, 0x08BB30},
                                 {0x0DD815, 0x0DDB20},
                                 {0x0936F2, 0x093780},
                                 {0x08B45B, 0x091F70},
                                 {0x091F8F, 0x091FE0},
                                 {0x091F96, 0x08A560},
                                 {0x091F9D, 0x094760},
                                 {0x092274, 0x092940},
                                 {0x092281, 0x092D20},
                                 {0x0925C3, 0x093190},
                                 {0x0929F6, 0x0DD1D0},
                                 {0x092A78, 0x0DCCD0},
                                 {0x092D9F, 0x0DD7A0},
                                 {0x0931BF, 0x0DE080},
                                 {0x0931C4, 0x0DE370},
                                 {0x0931E8, 0x093300},
                                 {0x093226, 0x0DCD50},
                                 {0x093278, 0x109AD0},
                                 {mbaa::rva::sites::kQuotesTransition, mbaa::rva::d3d::kDrawQuad},
                                 {0x093423, 0x093630},
                                 {0x0943D2, 0x08B760},
                                 {0x0947CB, 0x0DDE30},
                                 {0x0947D0, 0x0DDF00}};

inline bool validate(const BYTE* base) noexcept {
    if (!base) {
        return false;
    }
    for (auto s : sites) {
        if (base[s.rva] != 0xe8 ||
            s.rva + 5 + i18n::readUnaligned<DWORD>(base + s.rva + 1) != s.target) {
            return false;
        }
    }
    const auto operand = [base](DWORD rva, DWORD expected) noexcept {
        const auto value = i18n::readUnaligned<DWORD>(base + rva);
        return value == DWORD(base) + expected ||
               (base != i18n::image && value == 0x400000 + expected);
    };
    return base[0x08B456] == 0xb9 && operand(0x08B457, 0x3D8D40) &&
           !memcmp(base + 0x092053, "\x80\x3d", 2) && operand(0x092055, 0x1BB6A3) &&
           !memcmp(base + 0x092059, "\x00\x75\x0c", 3) && !memcmp(base + 0x0922C6, "\x80\x3d", 2) &&
           operand(0x0922C8, 0x1BB6A1) && base[0x0922CC] == 255 &&
           !memcmp(base + 0x0922F2, "\x74\x07\x8b\xce\xe8\xd5\x0a\x00\x00", 9) &&
           !memcmp(base + 0x092600, "\x85\xdb\x74\x03\xff\x46\x50", 7) &&
           !memcmp(base + 0x092D29, "\x80\xfa\xff\x74\x68", 5) &&
           !memcmp(base + 0x093217, "\x69\x46\x5c\x26\x02\x00\x00\x05", 8) &&
           operand(0x09321F, 0x3DC4BA) && operand(0x093243, 0x3B40A0) &&
           operand(0x0932C0, 0x1BB5D4) && !memcmp(base + 0x0932F0, "\x83\xc4\x2c\x8b\xc7", 5) &&
           !memcmp(base + 0x093316, "\x8b\x46\x58\x83\xe8\x00\x74\x29\x48\x0f\x85\xaf\x00\x00\x00",
                   15) &&
           operand(0x0935D4, 0x09341A);
}

// --- Quote Asset Preparation ---

inline int story(std::string_view mode) noexcept {
    return mode == "base"        ? 0
           : mode == "mbac"      ? 1
           : mode == "react"     ? 2
           : mode == "boss_rush" ? 3
                                 : -1;
}

struct Asset {
    std::string key;
    const i18n::FileRecord* file{};
};

struct Selection {
    i18n::Snapshot snapshot;
    const Edition* edition{};
    const Character* actor{};
    const Quote* quote{};
    data::Record row;
    Asset normal, red, name;
};

inline bool script(const Edition& e, const Character& c, const i18n::Snapshot& snapshot,
                   catalog::Bytes& bytes) {
    if (!snapshot || !snapshot->catalog || story(e.mode) < 0 || !scenario::leaf(c.script)) {
        return false;
    }
    const auto lang = unsigned(snapshot->lang);
    if (lang >= std::size(i18n::locales)) {
        return false;
    }
    const bool base = e.mode == "base";
    const bool giant = base && c.cid == 16 && c.key == "g_akiha";
    const auto rel = std::string(i18n::locales[lang]) + "/" + e.mode +
                     (giant  ? "/eboss/story/battle/"
                      : base ? "/story/battle/"
                             : "/scripts/") +
                     c.script;
    if (const auto* rec = snapshot->catalog->listed(rel)) {
        return mbaa::readExact(catalog::physicalFile(*snapshot->catalog, rec), bytes,
                               2u * 1024 * 1024);
    }
    // Only unmodified Japanese/English Current Code scripts can be in 0007.
    return base && !giant && lang < 2 &&
           stockpac::read(7, std::string("story/battle/") + i18n::locales[lang] + "/" + c.script,
                          bytes);
}

inline bool prepare(Selection& p, const Edition& e, const Character& c, const Quote& q,
                    const i18n::Snapshot& snapshot) {
    catalog::Bytes bytes;
    if (!script(e, c, snapshot, bytes) || !data::record(catalog::str(bytes), q, p.row) ||
        unsigned(c.cid) > 99u || unsigned(q.portraitIndex) > 99u || q.portrait.empty()) {
        return false;
    }
    char pose[16]{}, id[8]{};
    sprintf_s(pose, "%02d%02d.png", c.cid, q.portraitIndex);
    sprintf_s(id, "%02d.dds", c.cid);
    const std::string prefix = "grp/win_aa/";
    const auto normal = prefix + "win_chara/win_chara_" + pose;
    const auto red = prefix + "win_chara_red/win_charar_" + pose;
    const auto name = prefix + "win_name/win_name" + id;
    const std::string folder = "common/" + e.mode + "/";
    if (q.portrait != "stock:0003.p:" + normal && q.portrait != "release:" + folder + normal) {
        return false;
    }
    if (!q.voice.empty()) {
        const auto bank = story(e.mode);
        const std::string expected =
            (bank == 1 || bank == 2) ? "release:" + folder : "stock:0005.p:";
        if (q.voice.compare(0, expected.size(), expected)) {
            return false;
        }
    }
    const auto bind = [&](Asset& a, const std::string& key, const std::string& rel, bool staged) {
        a.key = key;
        a.file = rel.empty() ? nullptr : snapshot->catalog->listed(rel);
        if (!a.file) {
            return !staged && stockpac::contains(3, key);
        }
        return !catalog::physicalFile(*snapshot->catalog, a.file).empty();
    };
    if (!bind(p.normal, normal, catalog::pack(q.portrait) ? "" : folder + normal,
              !catalog::pack(q.portrait))) {
        return false;
    }
    // Damien has no separate red layer in either bank. Reuse his actual
    // portrait during the flash. G666's red layer is the eboss restoration.
    if (c.cid == 26 && e.mode == "mbac") {
        p.red = p.normal;
        p.red.key = red;
    } else if (!bind(p.red, red, c.cid == 27 ? "common/base/eboss/" + red : folder + red,
                     c.cid == 27)) {
        return false;
    }
    if (!bind(p.name, name, c.cid == 16 ? "common/boss_rush/" + name : folder + name,
              c.cid == 16)) {
        return false;
    }
    p.snapshot = snapshot;
    p.edition = &e;
    p.actor = &c;
    p.quote = &q;
    return true;
}

// --- Captured Battle State ---

// Preserve only value fields. The engine retains ownership of all textures,
// native voice/BGM objects, menu context and the CWinDemo singleton.
struct Saved {
    static constexpr DWORD words[] = {mbaa::rva::battle::kMode,
                                      mbaa::rva::battle::kRecording,
                                      0x3DC310,
                                      0x3DC314,
                                      0x3DC318,
                                      0x3DC31C,
                                      0x3DC320,
                                      0x3DC490,
                                      0x3E9B6C,
                                      0x3E9F00,
                                      0x3E9F04,
                                      0x3E9F08,
                                      0x3E9F0C,
                                      0x3E9F10,
                                      0x3E9F14,
                                      0x3E9F60,
                                      0x3B450C,
                                      0x3B4528,
                                      0x3B6E64,
                                      0x3DC3FC,
                                      0x3EA9C0,
                                      0x3D8D98,
                                      0x3D8D9C,
                                      0x1CAAB4,
                                      0x3DC400,
                                      0x3B40A0};
    static constexpr DWORD bytes[] = {0x1BB6A1, 0x1BB6A3, 0x1C441C, 0x1C441D,
                                      0x1C9C97, 0x1C444E, 0x1CB62E};
    DWORD values[std::size(words)]{};
    BYTE flags[std::size(bytes)]{};
    data::Record row;
    DWORD cell{};
    int edition{};

    void capture(int line) noexcept {
        for (size_t i = 0; i < std::size(words); ++i) {
            values[i] = word(words[i]);
        }
        for (size_t i = 0; i < std::size(bytes); ++i) {
            flags[i] = byte(bytes[i]);
        }
        edition = g_storyEdition;
        cell = 0x3DC494 + DWORD(line) * sizeof(row);
        memcpy(&row, i18n::image + cell, sizeof(row));
    }

    void restore() noexcept {
        if (!cell) {
            return;
        }
        for (size_t i = 0; i < std::size(words); ++i) {
            word(words[i]) = values[i];
        }
        for (size_t i = 0; i < std::size(bytes); ++i) {
            byte(bytes[i]) = flags[i];
        }
        memcpy(i18n::image + cell, &row, sizeof(row));
        g_storyEdition = edition;
        cell = 0;
    }
};

// --- Playback State Machine & Native Hooks ---

enum class Phase { Idle, Queued, Loading, Playing, Returning };

struct Playback {
    Phase phase{};
    uint64_t generation{};
    Selection selected;
    Saved saved;
    bool triggered{}, armed{};
    unsigned tail{}, attempts{}, delay{};
};

inline Playback play;
inline voice::Player sound;
inline thread_local const char* activeMode{};

inline bool owns() noexcept {
    return play.phase != Phase::Idle;
}

inline bool live() noexcept {
    return play.saved.cell != 0;
}

inline const char* mode() noexcept {
    return activeMode;
}

inline void reset() noexcept {
    sound.close();
    if (live()) {
        lost();
    }
    activeMode = nullptr;
    play.saved.restore();
    play = {};
}

inline bool eligible() noexcept {
    // The rollback result dialog at 09246F must not own the demo.
    return screen() == 25 && offlineBattleContext() && !word(0xF1EDDC);
}

inline bool queue(const Edition& e, const Character& c, const Quote& q) noexcept {
    if (owns() || !eligible()) {
        return false;
    }
    try {
        Selection p;
        if (!prepare(p, e, c, q, i18n::current())) {
            return false;
        }
        play.selected = std::move(p);
        play.generation = session.generation;
        play.phase = Phase::Queued;
        return true;
    } catch (...) {
        return false;
    }
}

inline bool resolve(std::string_view normalized, i18n::Operation op, i18n::Route& out) noexcept {
    if (!activeMode) {
        return false;
    }
    const auto& p = play.selected;
    for (const Asset* a : {&p.normal, &p.red, &p.name}) {
        if (normalized == a->key) {
            try {
                out =
                    a->file ? i18n::checkedFile(*p.snapshot->catalog, a->file, op) : i18n::Route{};
            } catch (...) {
                out = {i18n::Action::Error};
            }
            return true;
        }
    }
    return false;
}

inline void start() noexcept {
    if (play.phase != Phase::Queued) {
        return;
    }
    const auto& p = play.selected;
    const auto active = i18n::active();
    if (play.generation != session.generation || !eligible() || !active || p.snapshot != active) {
        reset();
        session.nav.failed = true;
        return;
    }
    play.saved.capture(p.quote->line);
    activeMode = p.edition->mode.c_str();
    play.phase = Phase::Loading;
    // Suppress match statistics (092063) and the per-player result builder
    // (0922F6). Our setup supplies the winner and normal demo explicitly.
    g_storyEdition = story(p.edition->mode);
    word(mbaa::rva::battle::kMode) = 1;
    word(mbaa::rva::battle::kRecording) = 1;
    word(0x3B40A0) = 1; // 093241: no previous battle scene to draw behind the quote
    byte(0x1C9C97) = byte(0x1C444E) = byte(0x1C441D) = 0;
    byte(0x1BB6A1) = 255;
    byte(0x1BB6A3) = 1;
    byte(0x1C441C) = BYTE(p.actor->cid);
    engine::enter(5);
}

inline bool setup(void* demo) noexcept {
    if (play.phase != Phase::Loading || screen() != 5 || !demo) {
        return false;
    }
    const auto& p = play.selected;
    i18n::ScopedResolveMode scope(p.snapshot, mode());
    byte(0x1BB6A3) = 0;
    auto& line = i18n::field<DWORD>(demo, 0x5C);
    line = DWORD(p.quote->line);
    word(0x3DC490) = line + 1;
    memcpy(i18n::image + play.saved.cell, &p.row, sizeof(p.row));
    i18n::field<DWORD>(demo, 0x40) = 0;
    i18n::field<DWORD>(demo, 0x54) = 0;
    // 09331C..09331F starts only on 0 and polls only on 1. Reserve 2
    // for our single SE stream. Never enqueue the same cue twice.
    i18n::field<DWORD>(demo, 0x58) = 2;
    word(0x3DC310) = 0;
    word(0x3DC314) = DWORD(p.actor->cid);
    word(0x3DC318) = p.row.pose;
    i18n::host<void(__stdcall*)(const char*)>(0x0DCCD0)(reinterpret_cast<const char*>(
        i18n::image + play.saved.cell + offsetof(data::Record, text)));
    return true;
}

inline bool initialize(void* demo) noexcept {
    if (play.phase != Phase::Loading || screen() != 5 || !demo) {
        return false;
    }
    i18n::ScopedResolveMode scope(play.selected.snapshot, mode());
    i18n::host<void(__thiscall*)(void*)>(0x092D20)(demo);
    play.phase = Phase::Playing;
    return true;
}

inline void leave(bool error = false) noexcept {
    if (!live() || play.phase == Phase::Returning) {
        return;
    }
    sound.close();
    play.phase = Phase::Returning;
    engine::menu(error); // 091F9D invokes the stock 094760 destructor path next.
}

inline bool finishFrame(bool released, bool pressed, bool focused, bool textDone,
                        bool speaking) noexcept {
    if (!focused) {
        play.armed = false;
    }
    if (focused && released && !pressed) {
        play.armed = true;
    }
    if (focused && pressed && play.armed) {
        return true;
    }
    if (!focused || !textDone || speaking) {
        play.tail = 0;
        return false;
    }
    // Short hold after voiced text, longer reading time for silent lines.
    return ++play.tail >= (sound.state == voice::State::Replay ? 45u : 120u);
}

inline bool waitInput(void* demo, expui::Input in, bool key) noexcept {
    if (!live() || screen() != 5 || !demo) {
        return false;
    }
    if (play.phase != Phase::Playing) {
        return true;
    }
    if (play.generation != session.generation || !play.selected.snapshot ||
        play.selected.snapshot->lang != i18n::activeLang()) {
        leave(true);
        return true;
    }
    const unsigned buttons = expui::Ok | expui::Cancel;
    const bool ready = word(0x3DC31C) != 0;
    if (ready && !play.triggered && in.focused) {
        if (play.delay) {
            --play.delay;
        } else {
            i18n::ScopedResolveMode scope(play.selected.snapshot, mode());
            const auto& path = play.selected.quote->voice;
            play.triggered = path.empty() || sound.play(path, true) ||
                             (sound.source == path && !sound.clip.audible);
            if (!play.triggered) {
                if (++play.attempts < 3) {
                    play.delay = 3;
                } else {
                    play.triggered = true;
                    engine::trace("voice-unavailable", path.c_str(), int(play.attempts));
                }
            }
        }
    }
    sound.update(in.focused);
    // The native counter only increments after 093190 reports the text
    // fully drawn (092600..092604). The private voice has its own lifetime.
    const bool complete = ready && i18n::field<DWORD>(demo, 0x50) > 0;
    if (finishFrame(!key && !(in.held & buttons), key || (in.edge & buttons), in.focused, complete,
                    !play.triggered || sound.state == voice::State::Playing)) {
        leave();
    }
    return true;
}

inline bool wait(void* demo) noexcept {
    if (!live() || screen() != 5) {
        return false;
    }
    auto in = expui::sample(session.nav.port, false);
    const bool alt = GetAsyncKeyState(VK_MENU) < 0;
    if (alt) {
        play.armed = false;
        in.edge &= ~(expui::Ok | expui::Cancel);
        in.held |= expui::Ok;
        return waitInput(demo, in, false);
    }
    return waitInput(demo, in,
                     in.focused &&
                         (GetAsyncKeyState(VK_RETURN) < 0 || GetAsyncKeyState(VK_ESCAPE) < 0));
}

inline void observe(unsigned current) noexcept {
    if (!live()) {
        return;
    }
    if (current == 5) {
        return;
    }
    if (current == 25 && play.phase != Phase::Returning) {
        session.requestReturn(true);
    }
    reset(); // only after original 091F70 returns, including 094760 cleanup
}
} // namespace native
} // namespace special::win_quotes
