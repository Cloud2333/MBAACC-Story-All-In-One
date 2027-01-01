#pragma once
// Offline, in-process rollback determinism self-test (ExactWitness, Trace, Report, Engine).
// Never send a witness, address or input log to a peer. A single window belongs
// to one thread and one pinned generation.
#include "rollback_driver.h"
#include <cstdio>

namespace netplay::rollback::selftest {

// --- State Difference & Native/Extension Walker ---

struct Difference {
    const char* region = "equal";
    Word rva = UINT32_MAX;
    Word offset{}, rng = UINT32_MAX, bits{};
    Byte expected{}, actual{};
};

namespace detail {
inline const char* regionName(Word rva) noexcept {
    if (rva == kCpf) {
        return "CPF";
    }
    if (rva == kSorted) {
        return "fighter order";
    }
    if (rva == 0x1C0828) {
        return "trail pairs";
    }
    if (rva == 0x1C0810) {
        return "trail state";
    }
    if (rva == 0x1CA818) {
        return "display clock";
    }
    if (rva == 0x1CA990) {
        return "EF6-155";
    }
    if (rva == 0x1B3BF0) {
        return "slot condition";
    }
    if (rva == 0x1BF860) {
        return "freeze clocks";
    }
    if (rva == 0x3D8C74) {
        return "battle tick";
    }
    for (auto region : bridge::snapshotRegions) {
        if (rva < region.rva) {
            break;
        }
        if (rva < region.end()) {
            return region.name;
        }
    }
    return "battle scalar";
}

// This reader walks the live image directly. It never decodes a packed ring
// slot, uses a rebased pointer ID, or copies padding from an extension class.
template <class Visit>
void walk(const Binding& b, const Extensions& ext, Visit visit) noexcept {
    const auto native = [&](Word base, Word offset, Word size) {
        visit(nullptr, base, base + offset, b.image.data + base + offset, size);
    };
    for (auto r : ranges) {
        if (r.width == r.stride && r.rva != bridge::streams) {
            native(r.rva, 0, r.width * r.count);
        } else {
            for (Word i = 0; i < r.count; ++i) {
                native(r.rva, i * r.stride, r.width);
            }
        }
    }
    native(kCpf, 0, kCpfSize);
    native(kSorted, 0, 16);
    for (Word i = 0; i < 480; ++i) {
        native(0x1C0828, i * 0x20, 8);
    }

    const auto fields = [&](const char* name, const auto&... values) {
        static_assert(
            (std::has_unique_object_representations_v<std::remove_reference_t<decltype(values)>> &&
             ...));
        (visit(name, UINT32_MAX, UINT32_MAX, reinterpret_cast<const Byte*>(&values), sizeof values),
         ...);
    };
    const auto& h = ext.history;
    fields("bridge records", h.previous, h.routed);
    fields("bridge input", h.input.decision, h.input.frame, h.input.seats);
    fields("bridge gate", h.next, h.heldF, h.deliveredF, h.introTaken);
    for (const auto& m : ext.tag.meter) {
        fields("tag meter", m.sharedReserve, m.heatInstantHealUsed, m.lastCircuitState,
               m.forcedKoTagArmed, m.forcedKoTagTimer, m.koSettledTicks, m.pendingSwapTicks,
               m.c8WatchTicks, m.retreatWatchTicks, m.lastActiveSlot);
    }
    fields("tag input", ext.tag.prevVirtualF, ext.tag.suppressMask, ext.tag.prevUnsuppressedHeld);
    const auto& t = ext.team;
    for (const auto& m : t.slot) {
        fields("team member", m.koOrder, m.attacker, m.x, m.y, m.action, m.stable, m.age, m.camera,
               m.frozen);
    }
    fields("team round", t.koSerial, t.tick, t.bossReserveHp, t.frozenMask, t.timeout, t.ended,
           t.controls, t.tookOver, t.bannerTicks, t.winnerCharId, t.loserCharId, t.winnerTeam,
           t.slotPort, t.result, t.winnerCpu);
    const auto& intro = ext.intro;
    for (const auto& side : intro.side) {
        for (const auto& c : side.children) {
            fields("intro child", c.largeIndex, c.pattern, c.stamp);
        }
        fields("intro side", side.voiceIds, side.count, side.partnerCue, side.mainCue, side.ended,
               side.applied);
    }
    fields("intro", intro.stage, intro.generation, intro.subSeed, intro.crossLast,
           intro.crossRepeats, intro.crossPlayed, intro.starterSlot, intro.starterCid,
           intro.variant, intro.active, intro.hot, intro.completed, intro.tagIf21Restored,
           intro.e9StarterOnly, intro.consumed);
    fields("stage isolation", ext.isolation);
    const auto& a = ext.audio;
    fields("audio clock", a.durationDigest, a.tick);
    fields("audio endTick", a.endTick);
    fields("audio playing", a.playing);
    fields("audio pending", a.pending);
    fields("audio direct", a.directVoice, a.music, a.volume);
    fields("audio history", a.history);
}

inline bool sameEvents(const FrameAudio& a, const FrameAudio& b) noexcept {
    if (a.count != b.count) {
        return false;
    }
    for (Word i = 0; i < a.count; ++i) {
        const auto& x = a.events[i];
        const auto& y = b.events[i];
        const auto& p = x.round;
        const auto& q = y.round;
        if (!x.sameKey(y) || x.volume != y.volume || p.generation != q.generation ||
            p.gain != q.gain || p.number != q.number || p.prefixWindow != q.prefixWindow ||
            p.digitWindow != q.digitWindow || p.custom != q.custom) {
            return false;
        }
    }
    return true;
}
} // namespace detail

// --- ExactWitness: Canonicalized Full-State Comparison ---

class ExactWitness {
public:
    static constexpr Word nativeBytes = bytes() + kCpfSize + 16 + 480 * 8;
    static constexpr Word capacity = nativeBytes + sizeof(Extensions);

    void capture(const Binding& b, const Extensions& ext) noexcept {
        Word largeMask[32];
        state_detail::collectLargeMask(b.image.data, largeMask);
        const auto copyActivePool = [](Byte* dst, const Byte* src, Word count,
                                       Word stride) noexcept {
            for (Word i = 0; i < count; ++i, src += stride, dst += stride) {
                if (*src) {
                    std::memcpy(dst, src, stride);
                } else {
                    std::memset(dst, 0, stride);
                }
            }
        };
        size_ = 0;
        detail::walk(b, ext, [&](const char*, Word, Word rva, const Byte* data, Word size) {
            Byte* const dstBase = storage_ + size_;
            if (rva == kSmall && size == 4000u * 0x60u) {
                copyActivePool(dstBase, data, 4000u, 0x60u);
            } else if (rva == kLarge && size == 1000u * 0x33Cu) {
                for (Word i = 0; i < 1000; ++i) {
                    const Word off = i * 0x33Cu;
                    if (largeMask[i >> 5] & (1u << (i & 31u))) {
                        std::memcpy(dstBase + off, data + off, 0x33C);
                    } else {
                        std::memset(dstBase + off, 0, 0x33C);
                    }
                }
            } else if (rva == kStage && size == 2000u * 0x2Cu) {
                copyActivePool(dstBase, data, 2000u, 0x2Cu);
            } else {
                std::memcpy(dstBase, data, size);
            }
            size_ += size;
        });
    }

    Word size() const noexcept {
        return size_;
    }

    Difference compare(const Binding& b, const Extensions& ext) const noexcept {
        Word largeMask[32];
        state_detail::collectLargeMask(b.image.data, largeMask);
        return compareWithMask(b, ext, largeMask);
    }

    // Flip only the independent baseline. No transient corruption of live
    // pointers, CPU tables or COM objects. Run once at setup, never in a tick.
    Word injectAll(const Binding& b, const Extensions& ext) noexcept {
        Word largeMask[32];
        state_detail::collectLargeMask(b.image.data, largeMask);
        Word pos = 0, checked = 0;
        bool ok = true;
        detail::walk(b, ext, [&](const char*, Word, Word rva, const Byte*, Word size) {
            if (!ok) {
                return;
            }
            const Word index = pos + size - 1;
            storage_[index] ^= 1;
            const auto diff = compareWithMask(b, ext, largeMask);
            storage_[index] ^= 1;
            const Word target = rva == UINT32_MAX ? rva : rva + size - 1;
            if (diff.bits != 1 || diff.offset != index || diff.rva != target) {
                ok = false;
            }
            ++checked;
            pos += size;
        });
        return ok ? checked : 0;
    }

private:
    Difference compareWithMask(const Binding& b, const Extensions& ext,
                               const Word (&largeMask)[32]) const noexcept {
        static constexpr Byte kZeroSlot[0x33C]{};
        Difference diff{};
        Word pos = 0;
        const auto compareBytes = [&](const char* name, Word base, Word rva, Word chunkPos,
                                      const Byte* actual, Word size) noexcept {
            const Byte* expected = storage_ + chunkPos;
            if (!std::memcmp(expected, actual, size)) {
                return;
            }
            for (Word i = 0; i < size; ++i) {
                Word delta = expected[i] ^ actual[i];
                if (!delta) {
                    continue;
                }
                if (!diff.bits) {
                    diff.region = name ? name : detail::regionName(base);
                    diff.offset = chunkPos + i;
                    diff.expected = expected[i];
                    diff.actual = actual[i];
                    if (rva != UINT32_MAX) {
                        diff.rva = rva + i;
                    }
                    if (rva >= bridge::streams &&
                        rva < bridge::streams + bridge::streamStride * bridge::streamCount) {
                        diff.rng = (rva - bridge::streams) / bridge::streamStride;
                    }
                }
                while (delta) {
                    ++diff.bits;
                    delta &= delta - 1;
                }
            }
        };
        const auto compareActivePool = [&](const char* name, Word base, Word rva, Word basePos,
                                           const Byte* data, Word count, Word stride) noexcept {
            for (Word i = 0; i < count; ++i) {
                const Word off = i * stride;
                const Byte* slot = data + off;
                compareBytes(name, base, rva + off, basePos + off, *slot ? slot : kZeroSlot,
                             stride);
            }
        };
        detail::walk(b, ext,
                     [&](const char* name, Word base, Word rva, const Byte* data, Word size) {
                         if (rva == kSmall && size == 4000u * 0x60u) {
                             compareActivePool(name, base, rva, pos, data, 4000u, 0x60u);
                         } else if (rva == kLarge && size == 1000u * 0x33Cu) {
                             for (Word i = 0; i < 1000; ++i) {
                                 const Word off = i * 0x33Cu;
                                 const Byte* slot = data + off;
                                 const bool live = (largeMask[i >> 5] & (1u << (i & 31u))) != 0;
                                 compareBytes(name, base, rva + off, pos + off,
                                              live ? slot : kZeroSlot, 0x33C);
                             }
                         } else if (rva == kStage && size == 2000u * 0x2Cu) {
                             compareActivePool(name, base, rva, pos, data, 2000u, 0x2Cu);
                         } else {
                             compareBytes(name, base, rva, pos, data, size);
                         }
                         pos += size;
                     });
        return diff;
    }

    Byte storage_[capacity];
    Word size_{};
};

// --- Self-Test Execution Trace, Window & JSON Report ---

enum class Pass : Byte { Zero, Reference, Prediction, Replay, Complete, Failed };
enum class Failure : Byte {
    None,
    Scope,
    Boundary,
    Snapshot,
    Step,
    ProbeOrder,
    FloatControl,
    SideEffect,
    State,
    Audio,
    Injection
};
enum class Probe : Byte { Gate, Battle, Camera, Scene, End };

struct Trace {
    Word probes{}, renders{}, presents{}, deviceCalls{}, soundCalls{}, duplicateCommits{};
    Word allocations{}, frees{}, addRefs{}, releases{}, externalWrites{};
    Word firstWriter{}, firstReader{}, branch{}, sequence{};
    Word rngCalls[bridge::streamCount]{};
    bool awaitingPresent{};

    void hit(Probe probe) noexcept {
        constexpr Word prefix[] = {0, 1, 0x12, 0x123, 0x1234};
        const Word index = static_cast<Word>(probe);
        probes = index < 5 && probes == prefix[index] ? (probes << 4) | (index + 1) : UINT32_MAX;
    }

    bool isolated(bool silent) const noexcept {
        if (duplicateCommits || externalWrites || allocations != frees || addRefs != releases) {
            return false;
        }
        if (!silent) {
            return awaitingPresent ? !presents : presents == 1;
        }
        if (awaitingPresent) {
            return false;
        }
        return !renders && !presents && !deviceCalls && !soundCalls && !allocations && !addRefs;
    }
};

struct Window {
    Frame first{}, depth{};
    SeatInputs actual[kMaxRollback + 1]{}, predicted[kMaxRollback]{};

    bool valid() const noexcept {
        if (depth > kMaxRollback || first >= sync::kFrameLimit - depth) {
            return false;
        }
        for (Word i = 0; i <= depth; ++i) {
            for (const auto input : actual[i]) {
                if (!sync::validInput(input)) {
                    return false;
                }
            }
            if (i < depth) {
                for (const auto input : predicted[i]) {
                    if (!sync::validInput(input)) {
                        return false;
                    }
                }
            }
        }
        return !depth || actual[0] != predicted[0];
    }
};

struct Report {
    Failure failure{};
    Pass pass{};
    Frame first{}, frame{}, depth{};
    Hash epoch{}, resources{}, generation{}, durationDigest{};
    Word mode{}, injections{}, comparisons{};
    Word visibleSteps{}, silentSteps{}, actualPresents{}, audioEvents{}, renderCalls{};
    Word pinnedBuffers{}, releasedBuffers{};
    bool restoredAfterFailure{};
    const char* reason = "";
    FloatEnvironment baseline{}, observed{};
    Difference difference{};
    Trace trace{};
    SeatInputs actual{}, predicted{};

    // Called explicitly by the outer dispatcher after the trial has stopped.
    bool write(const wchar_t* path) const noexcept {
        if (!path || StepScope::active()) {
            return false;
        }
        std::FILE* file = nullptr;
        if (_wfopen_s(&file, path, L"wb") || !file) {
            return false;
        }
        const auto& d = difference;
        const auto& t = trace;
        const int result = std::fprintf(
            file,
            "{\"failure\":%u,\"pass\":%u,\"T\":%u,\"F\":%u,\"depth\":%u,\"frame\":%u,"
            "\"mode\":%u,\"epoch\":%llu,\"resources\":%llu,\"generation\":%llu,"
            "\"audioDigest\":\"%016llx\",\"comparisons\":%u,\"injections\":%u,"
            "\"region\":\"%s\",\"rva\":\"%08X\",\"offset\":%u,\"rng\":%u,"
            "\"expected\":\"%02X\",\"actual\":\"%02X\",\"bits\":%u,"
            "\"cw\":[%u,%u],\"mxcsr\":[%u,%u],\"probes\":%u,"
            "\"render\":%u,\"present\":%u,\"device\":%u,\"sound\":%u,\"duplicates\":%u,"
            "\"alloc\":%u,\"free\":%u,\"addRef\":%u,\"release\":%u,\"writes\":%u,"
            "\"writer\":%u,\"reader\":%u,\"branch\":%u,\"sequence\":%u,"
            "\"inputs\":[%u,%u,%u,%u],\"prediction\":[%u,%u,%u,%u],"
            "\"success\":%s,\"reason\":\"%s\",\"first_diff\":{\"rva\":\"%08X\",\"offset\":%u,"
            "\"rng\":%u,\"bits\":%u},\"rng_calls\":[%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u],"
            "\"visible_steps\":%u,\"silent_steps\":%u,\"actual_presents\":%u,\"render_calls\":%u,"
            "\"audio_events\":%u,\"pcm_addref\":%u,\"pcm_release\":%u,"
            "\"restored_after_failure\":%s,\"coverage\":\"registered_sites_only\"}\n",
            unsigned(failure), unsigned(pass), first, first + depth, depth, frame, mode, epoch,
            resources, generation, durationDigest, comparisons, injections,
            d.region ? d.region : "", d.rva, d.offset, d.rng, unsigned(d.expected),
            unsigned(d.actual), d.bits, unsigned(baseline.cw), unsigned(observed.cw),
            baseline.mxcsr, observed.mxcsr, t.probes, t.renders, t.presents, t.deviceCalls,
            t.soundCalls, t.duplicateCommits, t.allocations, t.frees, t.addRefs, t.releases,
            t.externalWrites, t.firstWriter, t.firstReader, t.branch, t.sequence, actual[0].bits,
            actual[1].bits, actual[2].bits, actual[3].bits, predicted[0].bits, predicted[1].bits,
            predicted[2].bits, predicted[3].bits,
            pass == Pass::Complete && failure == Failure::None ? "true" : "false",
            reason ? reason : "", d.rva, d.offset, d.rng, d.bits, t.rngCalls[0], t.rngCalls[1],
            t.rngCalls[2], t.rngCalls[3], t.rngCalls[4], t.rngCalls[5], t.rngCalls[6],
            t.rngCalls[7], t.rngCalls[8], t.rngCalls[9], t.rngCalls[10], visibleSteps, silentSteps,
            actualPresents, renderCalls, audioEvents, pinnedBuffers, releasedBuffers,
            restoredAfterFailure ? "true" : "false");
        return std::fclose(file) == 0 && result > 0;
    }
};

// --- Engine: Multi-Pass Reference / Prediction / Replay Verifier ---

// Host callbacks execute synchronously on the game thread. pump() may replay up
// to seven inner ticks, but dispatches at most one visible outer tick per call.
class Engine {
    struct Sample {
        ExactWitness state;
        FrameAudio audio;
        Trace trace;
    };

    std::unique_ptr<Sample[]> samples_;
    SnapshotRing ring_;
    Window window_{};
    Report report_{};
    Extensions live_{};
    FrameAudio journal_{};
    Pass pass_ = Pass::Complete;
    Word index_{};

    Pass fail(Failure failure) noexcept {
        report_.failure = failure;
        pass_ = Pass::Failed;
        return pass_;
    }

    bool controls() noexcept {
        report_.observed = FloatEnvironment::capture();
        return report_.baseline.sameControls(report_.observed);
    }

    bool compare(const ExactWitness& expected, const Binding& b) noexcept {
        ++report_.comparisons;
        report_.difference = expected.compare(b, live_);
        return report_.difference.bits == 0;
    }

    void describe() noexcept {
        report_.pass = pass_;
        report_.frame = window_.first + index_;
        report_.actual = window_.actual[index_];
        report_.predicted = index_ < window_.depth ? window_.predicted[index_] : report_.actual;
        report_.trace = {};
    }

    template <class Host>
    bool rewind(Host& host) noexcept {
        const auto& b = host.binding();
        if (!host.prepare(pass_) || !ring_.restore(b, window_.first, live_) || !host.apply(live_) ||
            !host.capture(live_)) {
            fail(Failure::Snapshot);
            return false;
        }
        if (!controls()) {
            fail(Failure::FloatControl);
            return false;
        }
        if (!compare(samples_[0].state, b)) {
            fail(Failure::State);
            return false;
        }
        return true;
    }

    template <class Host>
    bool step(Host& host, bool silent) noexcept {
        const auto& b = host.binding();
        const bool prediction = pass_ == Pass::Prediction;
        const auto& inputs = prediction ? report_.predicted : report_.actual;
        const Step request{report_.frame, inputs, silent, prediction};
        if (boundary(b) != Boundary::Open || !ring_.current(b)) {
            fail(Failure::Boundary);
            return false;
        }
        // Catch writes between outer callbacks before the next tick can
        // overwrite the evidence. Replayed inner ticks are consecutive.
        if (pass_ == Pass::Reference) {
            if (!host.capture(live_)) {
                fail(Failure::Snapshot);
                return false;
            }
            if (!compare(samples_[index_].state, b)) {
                fail(Failure::State);
                return false;
            }
        }
        journal_.begin();
        auto& trace = report_.trace;
        const auto result = host.simulate(request, journal_, trace);
        ++(silent ? report_.silentSteps : report_.visibleSteps);
        report_.audioEvents += journal_.count;
        report_.actualPresents += trace.presents;
        report_.renderCalls += trace.renders;
        if (!controls()) {
            fail(Failure::FloatControl);
            return false;
        }
        if (result != Simulation::Done || StepScope::active()) {
            fail(Failure::Step);
            return false;
        }
        if (trace.probes != 0x12345) {
            fail(Failure::ProbeOrder);
            return false;
        }
        if (!trace.isolated(silent)) {
            fail(Failure::SideEffect);
            return false;
        }
        if (journal_.overflow) {
            fail(Failure::Audio);
            return false;
        }
        if (!host.capture(live_)) {
            fail(Failure::Snapshot);
            return false;
        }
        auto& sample = samples_[index_ + 1];
        if (pass_ == Pass::Reference) {
            sample.state.capture(b, live_);
            sample.audio = journal_;
            sample.trace = trace;
        } else if (pass_ == Pass::Replay) {
            if (!compare(sample.state, b)) {
                fail(Failure::State);
                return false;
            }
            if (!detail::sameEvents(sample.audio, journal_)) {
                fail(Failure::Audio);
                return false;
            }
            for (Word i = 0; i < bridge::streamCount; ++i) {
                if (sample.trace.rngCalls[i] != trace.rngCalls[i]) {
                    report_.difference.region = "RNG calls";
                    report_.difference.rng = i;
                    fail(Failure::State);
                    return false;
                }
            }
        }
        if (!ring_.current(b) || live_.history.next != request.frame + 1 ||
            live_.audio.tick != request.frame + 1 || live_.audio.durationDigest != b.audioDigest) {
            fail(Failure::Boundary);
            return false;
        }
        return true;
    }

public:
    bool allocate() noexcept {
        if (samples_) {
            return false;
        }
        samples_.reset(new (std::nothrow) Sample[kMaxRollback + 2]);
        if (samples_ && !ring_.allocate(true)) {
            samples_.reset();
        }
        return samples_ != nullptr;
    }

    const Report& report() const noexcept {
        return report_;
    }

    Pass pass() const noexcept {
        return pass_;
    }

    // Native Present follows the outer scene dispatch. Synthetic hosts may
    // complete it synchronously. Never count a scheduled Present as observed.
    void presented() noexcept {
        if (report_.trace.awaitingPresent) {
            report_.trace.awaitingPresent = false;
            ++report_.trace.presents;
            ++report_.actualPresents;
        }
    }

    // A failed diagnostic may leave the game in the predicted future. Only
    // rewind while the same scene, generation, controls and CPF remain valid.
    // Keep the first failure and its evidence intact.
    template <class Host>
    bool recover(Host& host) noexcept {
        if (!samples_ || !host.offline() || StepScope::active() || !report_.visibleSteps) {
            return false;
        }
        const auto& b = host.binding();
        return ring_.restore(b, window_.first, live_) && host.apply(live_) && host.capture(live_) &&
               !samples_[0].state.compare(b, live_).bits;
    }

    template <class Host>
    Pass start(Host& host, const Window& window, bool inject = false) noexcept {
        if (pass_ != Pass::Complete && pass_ != Pass::Failed) {
            return pass_;
        }
        report_ = {};
        report_.first = window.first;
        report_.depth = window.depth;
        if (!samples_ || !window.valid() || !host.offline() || StepScope::active()) {
            return fail(Failure::Scope);
        }
        pass_ = Pass::Zero;
        window_ = window;
        index_ = 0;
        describe();
        const auto& b = host.binding();
        if (boundary(b) != Boundary::Open) {
            return fail(Failure::Boundary);
        }
        report_.epoch = b.epoch;
        report_.generation = b.roundGeneration;
        report_.resources = b.resources;
        report_.durationDigest = b.audioDigest;
        report_.mode = readWord(b.image.data + 0x1CA794);
        report_.baseline = FloatEnvironment::capture();
        ring_.invalidate();
        if (!host.capture(live_) || !ring_.save(b, window.first, live_)) {
            return fail(Failure::Snapshot);
        }
        auto& initial = samples_[0].state;
        initial.capture(b, live_);
        if (!rewind(host)) {
            return pass_;
        }
        if (inject) {
            report_.injections = initial.injectAll(b, live_);
            if (!report_.injections) {
                return fail(Failure::Injection);
            }
        }
        pass_ = window.depth ? Pass::Reference : Pass::Complete;
        if (pass_ == Pass::Complete) {
            report_.pass = Pass::Complete;
        }
        return pass_;
    }

    template <class Host>
    Pass pump(Host& host) noexcept {
        if (pass_ == Pass::Complete || pass_ == Pass::Failed) {
            return pass_;
        }
        if (report_.trace.awaitingPresent) {
            return fail(Failure::SideEffect);
        }
        describe();
        if (!host.offline() || StepScope::active()) {
            return fail(Failure::Scope);
        }
        if (!controls()) {
            return fail(Failure::FloatControl);
        }
        if (!index_ && pass_ != Pass::Reference && !rewind(host)) {
            return pass_;
        }
        if (pass_ == Pass::Replay) {
            while (index_ < window_.depth) {
                if (!step(host, true)) {
                    return pass_;
                }
                ++index_;
                describe();
            }
        }
        if (!step(host, false)) {
            return pass_;
        }
        ++index_;
        const Word end = window_.depth + (pass_ != Pass::Prediction);
        if (index_ == end) {
            index_ = 0;
            if (pass_ == Pass::Reference) {
                pass_ = Pass::Prediction;
            } else if (pass_ == Pass::Prediction) {
                pass_ = Pass::Replay;
            } else {
                pass_ = Pass::Complete;
                report_.pass = Pass::Complete;
            }
        }
        return pass_;
    }
};
} // namespace netplay::rollback::selftest
