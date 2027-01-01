#pragma once
// Offline rollback self-test harness (RNG stream verification, trial simulation, JSON report).
#include "rollback_runtime.h"

namespace rollback_host {
using selftest::Failure;
using selftest::Pass;

inline bool localFight() noexcept {
    if (!offlineBattleContext() || online().active() || special::active() || isSurvivalActive() ||
        giant_attack::active() || g_storyEdition || isArcadeMode() ||
        !bridge::detail::isolated(gameImage) || battleWord(0x1CA9B4) != 1 || battleWord(0x3E9B90) ||
        battleWord(mbaa::rva::battle::kRecording) || gameImage[0x1C444E]) {
        return false;
    }
    const auto mode = static_cast<bridge::Mode>(battleWord(0x1CA794));
    return mode == bridge::Mode::Duel || mode == bridge::Mode::Tag || mode == bridge::Mode::Team;
}

// Recover the number of calls from the full subtractive generator, not just
// its circular index. Ambiguous zero-state cycles fail the aggregate check.
struct Streams {
    Word words[bridge::streamCount][bridge::streamStride / 4];
    Word counter;

    void capture() noexcept {
        std::memcpy(words, gameImage + bridge::streams, sizeof words);
        counter = readWord(gameImage + 0x1ca9c0);
    }
    bool compare(selftest::Trace& trace) noexcept {
        Word left = readWord(gameImage + 0x1ca9c0) - counter;
        if (left > 65536) {
            return false;
        }
        for (Word i = 0; i < bridge::streamCount; ++i) {
            auto& row = words[i];
            auto* after = gameImage + bridge::streams + i * bridge::streamStride;
            if (row[0] > 55) {
                return false;
            }
            while (std::memcmp(row, after, sizeof row)) {
                if (!left) {
                    return false;
                }
                --left;
                const Word next = row[0] == 55 ? 1 : row[0] + 1;
                const Word other = next <= 34 ? next + 21 : next - 34;
                row[next + 1] = bridge::detail::difference(row[next + 1], row[other + 1]);
                row[0] = next;
                ++trace.rngCalls[i];
            }
        }
        return left == 0;
    }
};

struct Trial {
    selftest::Engine engine;
    Runtime rt;
    const Step* request{};
    void* scene{};
    bool visible{}, running{};

    bool offline() const noexcept {
        return diagnostic && localFight() && stable() && scene == rt.pin.scene;
    }
    const Binding& binding() const noexcept {
        return rt.pin;
    }
    bool capture(Extensions& state) noexcept {
        if (!transfer(rt.ext, false)) {
            return false;
        }
        state = rt.ext;
        return true;
    }
    bool apply(const Extensions& state) noexcept {
        rt.ext = state;
        return transfer(rt.ext, true);
    }
    bool prepare(Pass) const noexcept {
        return offline() && !Transaction::current && !rt.count &&
               !engine.report().trace.awaitingPresent;
    }
    bool gate() noexcept {
        if (!request || !Transaction::current) {
            return false;
        }
        auto& h = rt.ext.history;
        Transaction::current->hit(selftest::Probe::Gate);
        h.input = {bridge::SyncDecision::Advance, request->frame, {}};
        h.heldF = 0;
        const bool tag = battleWord(0x1CA794) == Word(bridge::Mode::Tag);
        for (Word seat = 0; seat < 4; ++seat) {
            h.input.seats[seat] = netplay::coordinator_detail::unpack(request->inputs[seat]);
            if (tag && h.input.seats[seat].virtualF) {
                h.heldF |= Byte(1u << (seat / 2));
            }
        }
        for (Word bank = 0; bank < 3; ++bank) {
            for (Word port = 0; port < 4; ++port) {
                auto& record = h.routed[bank][port];
                const auto seat = tag ? (port & 1u) * 2 : port;
                record =
                    bridge::detail::record(h.previous[bank][port], h.input.seats[seat], bank != 0);
            }
        }
        std::memcpy(gameImage + bridge::inputRecords, h.routed, sizeof h.routed);
        return true;
    }
    Simulation simulate(const Step& step, FrameAudio& journal, selftest::Trace& trace) noexcept {
        Streams before;
        before.capture();
        const auto result = rt.execute(step, journal, trace, [&] {
            Transaction::current->enableDiagnostics();
            request = &step;
            if (!step.silent) {
                visible = true;
            }
            i18n::host<void(__thiscall*)(void*)>(step.silent ? 0x07A650 : 0x07A5E0)(scene);
            request = nullptr;
            if (!before.compare(trace)) {
                return Simulation::Failure;
            }
            auto& h = rt.ext.history;
            std::memcpy(h.previous, h.routed, sizeof h.routed);
            h.next = step.frame + 1;
            trace.awaitingPresent = !step.silent;
            return Simulation::Done;
        });
        return result;
    }

    const char* arm(void* self) noexcept {
        scene = self;
        if (!rt.prepare(ports(), {gameImage, bridge::imageSize}, self, resources, 0, false)) {
            return rt.reason;
        }
        auto& h = rt.ext.history;
        std::memcpy(h.previous, gameImage + bridge::inputRecords, sizeof h.previous);
        std::memcpy(h.routed, h.previous, sizeof h.routed);
        selftest::Window window{};
        window.depth = kMaxRollback;
        const bool tag = battleWord(0x1CA794) == Word(bridge::Mode::Tag);
        for (Word f = 0; f <= window.depth; ++f) {
            if (tag) {
                if (f < 2 || f == 4 || f == 5) {
                    window.actual[f][1].bits = netplay::sync::VirtualTagF;
                }
            } else if (f == 0 || f == 3) {
                window.actual[f][0].bits = netplay::sync::ButtonA;
            }
            if (f && f < window.depth) {
                for (Word seat = 0; seat < 4; ++seat) {
                    window.predicted[f][seat] = predict(window.predicted[f - 1][seat]);
                }
            }
        }
        running = true;
        engine.start(*this, window, true);
        return nullptr;
    }
};

inline std::unique_ptr<Trial> trial;
inline bool diagnosticGate() noexcept {
    return trial && trial->gate();
}
inline void finishTrial(const char* why = nullptr, Failure failure = Failure::Scope) noexcept {
    auto out = trial ? trial->engine.report() : selftest::Report{};
    out.pass = why || !trial ? Pass::Failed : trial->engine.pass();
    if (why) {
        out.reason = why;
        out.failure = failure;
    }
    if (trial && trial->scene) {
        if (out.pass == Pass::Failed) {
            out.restoredAfterFailure = trial->engine.recover(*trial);
        }
        out.pinnedBuffers = sink.pinned;
        out.releasedBuffers = sink.clear();
        if (out.pinnedBuffers != out.releasedBuffers) {
            out.failure = Failure::SideEffect;
            out.pass = Pass::Failed;
            out.reason = "pcm_reference_imbalance";
        }
    }
    diagnostic = false;
    wchar_t path[MAX_PATH]{};
    if (appendPath(path, modDirectory, L"rollback_selftest_report.json")) {
        out.write(path);
    }
    trial.reset();
}
inline void cancel() noexcept {
    if (trial && trial->running && !Transaction::current) {
        finishTrial("device_or_scene_change");
    }
}
inline void present() noexcept {
    if (!trial || !trial->running || Transaction::current) {
        return;
    }
    if (!trial->offline()) {
        return cancel();
    }
    trial->engine.presented();
    if (trial->engine.pass() == Pass::Complete) {
        finishTrial();
    }
}
inline bool drive(void* scene) noexcept {
    if (!trial || !localFight()) {
        cancel();
        return false;
    }
    if (!trial->running) {
        const BYTE winner = gameImage[0x1BB6A1];
        if (g_introHot || g_introLoading.load() || intro::cross.generation ||
            (winner != 0xff && winner > 1) || battleWord(0x3b40a4) != 0xff ||
            !(gameImage[0xf1eb98] & 1)) {
            return false;
        }
        if (auto* why = trial->arm(scene)) {
            finishTrial(why, Failure::Snapshot);
            return false;
        }
    }
    if (trial->scene != scene || trial->engine.report().trace.awaitingPresent) {
        finishTrial("missed_present_or_scene_change", Failure::SideEffect);
        return false;
    }
    trial->visible = false;
    const auto pass = trial->engine.pump(*trial);
    const bool consumed = trial->visible;
    if (pass == Pass::Failed) {
        finishTrial();
    }
    return consumed;
}
inline void enableDiagnostic() noexcept {
    wchar_t flag[MAX_PATH]{}, value[2]{};
    const bool env =
        GetEnvironmentVariableW(L"MBAACC_ROLLBACK_SELFTEST", value, 2) == 1 && value[0] == L'1';
    const DWORD attr = appendPath(flag, modDirectory, L"rollback_selftest.flag")
                           ? GetFileAttributesW(flag)
                           : INVALID_FILE_ATTRIBUTES;
    if (!env && (attr == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY))) {
        return;
    }
    trial.reset(new (std::nothrow) Trial{});
    if (!trial || !trial->engine.allocate()) {
        return finishTrial("allocation", Failure::Snapshot);
    }
    diagnostic = true;
}
} // namespace rollback_host
