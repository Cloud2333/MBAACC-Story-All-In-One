#pragma once
// Scenario Play runtime host: saves/restores battle globals and drives screen-9 / world scripts.
#include "../controller/session.h"
#include "../../boss_rush/state.h"

namespace special::scenario {
using engine::byte;
using engine::screen;
using engine::word;

// --- Saved Battle State & Playback Session ---

struct Saved {
    // Save only value fields. Never retain a loader, sound object or menu context.
    static constexpr DWORD offsets[] = {mbaa::rva::battle::kMode,
                                        0x1BF848,
                                        0x3E9C54,
                                        mbaa::rva::battle::kRecording,
                                        0x1BF844,
                                        0x3B4508,
                                        0x3B450C,
                                        0x3B4524,
                                        0x3B4528,
                                        0x3B40A4,
                                        0x3D7110};
    DWORD values[std::size(offsets)]{}, fighters[22]{};
    BYTE side{}, scriptMode{};
    int edition{};
    bool live{};

    void capture() noexcept {
        for (size_t i = 0; i < std::size(offsets); ++i) {
            values[i] = word(offsets[i]);
        }
        memcpy(fighters, i18n::image + 0x3B4370, sizeof(fighters));
        side = byte(0x1C9C97);
        scriptMode = byte(0x1C444E);
        edition = g_storyEdition;
        live = true;
    }

    void restore() noexcept {
        if (!live) {
            return;
        }
        live = false;
        for (size_t i = 0; i < std::size(offsets); ++i) {
            word(offsets[i]) = values[i];
        }
        memcpy(i18n::image + 0x3B4370, fighters, sizeof(fighters));
        byte(0x1C9C97) = side;
        byte(0x1C444E) = scriptMode;
        beginStoryBgm(-1);
        setStoryEdition(edition);
    }
};

struct Playback {
    State state;
    Saved saved;
    i18n::Snapshot snapshot;
    const catalog::Edition* edition{};
    const Node* node{};
    const i18n::FileRecord* record{};
    std::string normalized;
    char path[64]{};
    Route route{};
    unsigned loading{};
    bool scriptLoaded{};
};

inline Playback play;

inline bool owns() noexcept {
    return play.state.phase != Phase::Idle;
}

inline bool world() noexcept {
    return owns() && play.state.world;
}

inline const char* mode() noexcept {
    return owns() && play.state.phase != Phase::Returning ? play.edition->mode.c_str() : nullptr;
}

inline bool resolve(std::string_view normalized, i18n::Operation operation,
                    i18n::Route& result) noexcept {
    if (!owns() || normalized != play.normalized) {
        return false;
    }
    try {
        result = play.record ? i18n::checkedFile(*play.snapshot->catalog, play.record, operation)
                             : i18n::Route{};
    } catch (...) {
        result = {i18n::Action::Error};
    }
    return true;
}

// --- Script & Route Preparation ---

inline bool prepareScript(Playback& p) {
    if (!leaf(p.node->script) || !p.snapshot || !p.snapshot->catalog ||
        unsigned(p.snapshot->lang) >= std::size(i18n::locales)) {
        return false;
    }
    const auto& s = *p.snapshot;
    const char* lang = i18n::locales[unsigned(s.lang)];
    if (sprintf_s(p.path, ".\\story\\battle\\%s\\%s", s.nativeSlot ? "eng" : "jpn",
                  p.node->script.c_str()) <= 0) {
        return false;
    }
    p.normalized = i18n::normalize(i18n::wideAscii(p.path));
    const bool base = p.edition->story == 0;
    auto rel = std::string(lang) + "/" + p.edition->mode + (base ? "/story/battle/" : "/scripts/") +
               p.node->script;
    p.record = s.catalog->listed(rel);
    catalog::Bytes data;
    if (p.record) {
        if (!mbaa::readExact(catalog::physicalFile(*s.catalog, p.record), data,
                             2u * 1024 * 1024)) {
            return false;
        }
    } else if (!base || i18n::isLocalizedSpriteLang(s.lang) ||
               !stockpac::read(7, p.normalized, data)) {
        return false;
    }
    return complete(catalog::str(data));
}

inline bool prepareRoute(Playback& p) {
    if (p.node->route) {
        p.route = *p.node->route;
        return valid(p.route, p.node->opponent);
    }
    const auto& stem = p.node->script;
    std::string name = stem.substr(0, stem.find_first_of("0123456789"));
    if (name == "shiki_boss_rash") {
        name = "shiki_boss";
    }
    name += "_table.txt";
    catalog::Bytes data;
    if (p.edition->story == 0) {
        if (!stockpac::read(7, "story/battle/jpn/" + name, data)) {
            return false;
        }
    } else if (!mbaa::readExact(
                   catalog::physical("common/" + p.edition->mode + "/routes/" + name, p.snapshot),
                   data, 512u * 1024)) {
        return false;
    }
    auto route = fallback(*p.node, catalog::str(data));
    if (!route) {
        return false;
    }
    p.route = *route;
    return true;
}

inline bool queue(const catalog::Edition& edition, const Node& node) noexcept {
    try {
        if (owns() || !offlineBattleContext() || screen() != 25) {
            return false;
        }
        Playback p;
        p.snapshot = i18n::current();
        p.edition = &edition;
        p.node = &node;
        if (!prepareScript(p) || (node.world && !prepareRoute(p))) {
            return false;
        }
        p.state.queue(node.world);
        play = std::move(p);
        return true;
    } catch (...) {
        return false;
    }
}

inline void reset() noexcept {
    play.saved.restore();
    play = {};
}

inline void leave(int raw, bool failed = false) noexcept {
    if (!play.state.leave()) {
        return;
    }
    engine::trace(failed ? "scenario-error" : "scenario-end", play.node->script.c_str(), raw);
    engine::menu(failed);
}

inline bool cancel() noexcept {
    const auto focus = expui::focused();
    return (expui::passive(0, focus).edge & expui::Cancel) ||
           (session.nav.port == 1 && (expui::passive(1, focus).edge & expui::Cancel));
}

inline int loadScript() noexcept {
    i18n::ScopedResolveMode scope(play.snapshot, mode());
    const auto raw = i18n::host<int(__fastcall*)(const char*)>(0x113730)(play.path);
    play.scriptLoaded = raw != 0;
    if (!play.scriptLoaded) {
        engine::trace("scenario-script", play.path, raw);
    }
    return raw;
}

// --- Launch & Native Hooks ---

inline void startWorld(const vn_ingame::BattlePreset& preset) noexcept {
    word(mbaa::rva::battle::kRecording) = word(0x1BF844) = 0;
    i18n::host<void(__cdecl*)()>(0x06EB20)();
    i18n::host<void(__cdecl*)()>(0x09F280)();
    word(mbaa::rva::battle::kMode) = 0x10;
    byte(0x1C9C97) = byte(0x1C444E) = 0;
    word(0x3E9C54) = 0;
    i18n::host<void(__stdcall*)(unsigned)>(0x079650)(1);
    auto resetRoute = i18n::host<void(__thiscall*)(void*)>(0x06E420);
    resetRoute(i18n::image + 0x3D5EE0);
    resetRoute(i18n::image + 0x3D5EE0 + 0x12A0);
    auto route = reinterpret_cast<uint32_t*>(i18n::image + 0x3D5EE0);
    auto fighters = reinterpret_cast<uint32_t*>(i18n::image + 0x3B4370);
    vn_ingame::setArcadeBattleParameters(fighters, route, 0, preset,
                                         i18n::host<unsigned(__cdecl*)()>(0x028770)());
    route[2] = 0;
    route[3 + 7] = uint32_t(play.route[4]);
    const int style = boss_rush::cpuStyle(preset.opponent);
    if (style >= 0) {
        fighters[11 + 5] = unsigned(style);
    }
    word(0x3D7110) = preset.player;
    word(0x3B4508) = 1;
    word(0x3B4524) = 0;
    word(0x1BF848) = word(0x3B40A4) = 0;
    engine::enter(8);
}

inline bool cpuStyle(unsigned port) noexcept {
    if (!world() || port != 1) {
        return false;
    }
    const int style = boss_rush::cpuStyle(unsigned(play.route[0]));
    if (style < 0) {
        return false;
    }
    word(0x3B4370 + 0x2C + 20) = DWORD(style);
    return true;
}

inline void start() noexcept {
    if (play.state.phase != Phase::Queued) {
        return;
    }
    const auto active = i18n::active();
    if (!offlineBattleContext() || screen() != 25 || !active || !play.snapshot ||
        play.snapshot->epoch != active->epoch) {
        reset();
        session.nav.failed = true;
        return;
    }
    const auto& node = *play.node;
    vn_ingame::BattlePreset preset{};
    if (node.world) {
        const unsigned stage = unsigned(play.route[1]);
        preset = {unsigned(node.actor), unsigned(play.route[0]), stage,
                  survival::bgmForStage(stage)};
        if (!isVnArcadePresetAvailable(preset)) {
            reset();
            session.nav.failed = true;
            return;
        }
    }
    play.saved.capture();
    play.state.start();
    beginStoryBgm(-1);
    setStoryEdition(play.edition->story);
    i18n::ScopedResolveMode scope(play.snapshot, mode());
    if (node.world) {
        startWorld(preset);
    } else {
        word(mbaa::rva::battle::kMode) = 0x10;
        byte(0x1C9C97) = byte(0x1C444E) = 0;
        word(0x3B4378) = DWORD(node.actor);
        i18n::host<void(__cdecl*)()>(mbaa::rva::audio::kStopBgm)();
        if (!loadScript()) {
            // Never let screen 25's menu re-initialization observe mutated story/battle state.
            play.saved.restore();
            leave(0, true);
            return;
        }
        word(0x1BF848) = DWORD(node.phase);
        engine::enter(9);
    }
    engine::trace(node.world ? "world" : "screen9", node.script.c_str());
}

inline bool finish(int raw, int& result) noexcept {
    if (!owns() || world()) {
        return false;
    }
    result = 0; // leave cleanup to 090617 -> 090680
    if (State::stop(raw, cancel()) || screen() != 9) {
        leave(raw);
    }
    return true;
}

inline void __stdcall guard(int result, int changed, void* input) noexcept {
    if (!owns() || world()) {
        return i18n::host<void(__stdcall*)(int, int, void*)>(0x090970)(result, changed, input);
    }
    word(0x3B450C) = word(0x3B4528) = (word(0x1BF848) == 1 || result != 0);
}

inline bool load(const char* path, int& result) noexcept {
    if (!world()) {
        return false;
    }
    result = 0;
    if (play.state.phase == Phase::Fighting && word(0x3B40A4) == 0xfa && path &&
        !strncmp(path, play.path, sizeof(play.path))) {
        result = loadScript();
    }
    // The 0CB9F7 gate, not the ordinary "no script" branch, consumes failure.
    return true;
}

inline bool step(void* input, int& result) noexcept {
    if (!world()) {
        return false;
    }
    result = 1;
    if (play.state.phase == Phase::Returning) {
        return true;
    }
    if (!play.scriptLoaded || !input || word(0x3B40A4) != 0xfb) {
        leave(0, true);
        return true;
    }
    const int raw = i18n::host<int(__fastcall*)(void*)>(0x115990)(input);
    if (State::stop(raw, cancel()) || screen() != 1) {
        leave(raw);
    } else {
        result = raw;
    }
    return true;
}

inline bool beforeBattleTick() noexcept {
    if (!world()) {
        return false;
    }
    if (play.state.phase == Phase::Returning) {
        return true;
    }
    const auto state = word(0x3B40A4);
    const bool allowed =
        screen() == 1 && play.state.tick(state) && (state != 0xfb || play.scriptLoaded);
    if (allowed && !cancel()) {
        return false;
    }
    leave(int(state), !allowed);
    // No original tick means no 0CBBAE exit epilogue. Mirror it exactly once.
    i18n::host<void(__cdecl*)()>(0x1137A0)();
    i18n::host<void(__cdecl*)()>(0x1156E0)();
    i18n::host<void(__cdecl*)()>(0x1137E0)();
    i18n::host<void(__thiscall*)(void*)>(0x0790F0)(i18n::image + 0x3D8C18);
    return true;
}

inline bool blockResume() noexcept {
    if (!world()) {
        return false;
    }
    leave(-1, true);
    return true;
}

inline void observe(unsigned current) noexcept {
    if (!owns() || play.state.phase == Phase::Queued) {
        return;
    }
    if (current == 25) {
        if (play.state.phase != Phase::Returning) {
            session.requestReturn(true);
        }
        reset();
        return;
    }
    if (play.state.phase == Phase::Returning) {
        return;
    }
    if (play.state.phase == Phase::LoadingWorld && current == 8) {
        if (++play.loading > 3600) {
            leave(-1, true);
        }
        return;
    }
    if (current != (world() ? 1u : 9u)) {
        leave(-1, true);
    }
}
} // namespace special::scenario
