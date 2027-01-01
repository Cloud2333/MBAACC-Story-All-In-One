#pragma once
// Per-match rollback runtime owner: pinned resources, snapshot ring, audio cue queue, and step execution.
#include "rollback_control.h"

namespace netplay::rollback {
struct Ports {
    const char* (*pin)(Binding&, AudioDurations&) noexcept {};
    bool (*transfer)(Extensions&, bool) noexcept {};
    bool (*stable)() noexcept {};
    RoundCall (*round)(Word) noexcept {};
    void (*play)(const Cue*, Word) noexcept {};
    void (*exit)(const Driver&, const char*, bridge::Exit) noexcept {};
    void (*clear)() noexcept {};
    bool (*cpuStable)() noexcept {};
};

// Per-match, game-thread-owned. No callback from inside a step may pump Steam.
struct Runtime {
    Ports ports{};
    Binding pin{};
    SnapshotRing ring;
    Extensions ext{};
    AudioDurations table;
    StageLayers layers;
    Cue pending[(kMaxRollback + 2) * FrameAudio::capacity]{};
    Word count{}, round{};
    const char* reason{};
    bool active{};

    bool prepare(const Ports& adapter, bridge::MutableImage image, void* scene, Hash epoch,
                 Frame first, bool snapshots = true) noexcept {
        ring.release();
        active = false;
        reason = nullptr;
        pin = {};
        if (!image.view().valid() || !scene) {
            reason = "invalid_scene_binding";
            return false;
        }
        if (!adapter.pin || !adapter.transfer || !adapter.round || !adapter.play ||
            !adapter.stable) {
            reason = "missing_native_adapter";
            return false;
        }
        ports = adapter;
        if (snapshots && !ring.allocate()) {
            reason = "snapshot_allocation";
            return false;
        }
        Binding nextPin{image, static_cast<Byte*>(scene), epoch, 1, 1, nullptr, nullptr};
        AudioDurations nextTable{};
        const char* const pinReason = ports.pin(nextPin, nextTable);
        if (pinReason) {
            ring.release();
            reason = pinReason;
            return false;
        }
        nextPin.audioDigest = nextTable.digest();
        if (!nextPin.audioDigest || !nextPin.owns) {
            ring.release();
            reason = "unstable_resources";
            return false;
        }
        if (!ports.stable()) {
            ring.release();
            reason = (ports.cpuStable && ports.cpuStable()) ? "device_lost"
                                                            : "unstable_resources";
            return false;
        }
        round = readWord(image.data + 0x1bc324);
        pin = nextPin;
        ext = {};
        table = nextTable;
        ext.audio.reset(table, first);
        count = 0;
        return true;
    }

    void release() noexcept {
        mbaa::diagnostics::clearRollback();
        ring.release();
        pin = {};
        count = 0;
        reason = nullptr;
        active = false;
    }

    bool enqueue(const Cue& cue) noexcept {
        if (count < std::size(pending)) {
            pending[count++] = cue;
        }
        return true;
    }
    void drain() noexcept {
        if (count) {
            if (ports.play) {
                ports.play(pending, count);
            }
            count = 0;
        }
    }
    template <class Run>
    Simulation execute(const Step& step, FrameAudio& journal, selftest::Trace& trace,
                       Run run) noexcept {
        mbaa::diagnostics::frame.store(step.frame, std::memory_order_relaxed);
        mbaa::diagnostics::silent.store(step.silent, std::memory_order_relaxed);
        mbaa::diagnostics::speculative.store(step.speculative, std::memory_order_relaxed);
        mbaa::diagnostics::site.store(0, std::memory_order_relaxed);
        if (step.silent && !layers.begin(pin)) {
            return Simulation::Failure;
        }
        StepScope scope(pin.image, journal, ext.audio, table, step.frame, step.silent,
                        step.speculative);
        if (!scope.valid()) {
            return Simulation::Failure;
        }
        Transaction tx(layers, ext, trace, pin);
        const auto result = run();
        if (tx.failed) {
            return Simulation::Failure;
        }
        if (tx.veto) {
            return Simulation::RequireConfirmation;
        }
        if (result != Simulation::Done && result != Simulation::Terminal) {
            if (result == Simulation::Skipped && !step.silent && !step.speculative) {
                scope.holdRequests();
            }
            return result;
        }
        if (tx.probes() != 0x12345) {
            if (tx.reversible()) {
                return Simulation::RequireConfirmation;
            }
            return Simulation::Failure;
        }
        if (!scope.finish(ports.round(Word(pin.resources)))) {
            return Simulation::Failure;
        }
        return result;
    }
};
} // namespace netplay::rollback
