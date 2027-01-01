// x86 MSVC /std:c++17 /EHsc /W4 /WX. No client, Steam or physical device required.
#include "../../source/runtime/modes/netplay/rollback_driver.h"
#include "../../source/runtime/modes/netplay/protocol.h"
#include <cstdio>
#include <cstdlib>

namespace {
using namespace netplay;
using namespace netplay::rollback;
#define CHECK(test) do { if (!(test)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #test); std::exit(1); } } while (false)

enum class Bank { Stock, Announcer, Effects, Fighter, Untimed, Silent };
constexpr Word intro = 45;
constexpr Word voices[]{246, 5, 66}; // White Len PAT 49, Satsuki PAT 50, Akiha PAT 50
constexpr Word lengths[]{110, 159, 72};

struct Peer {
    Driver driver;
    AudioDurations table;
    std::unique_ptr<Byte[]> data = std::make_unique<Byte[]>(bridge::imageSize);
    struct State {
        LogicalAudioState audio;
        Word hp = 10000, action[3]{};
        bridge::StateDigest digest{};
    } state{}, saved[kSlots]{};
    // These are local presentation observations only. The silent peer has
    // no device or buffer bank, including for stock slots.
    struct Device {
        Word duration[kSounds]{}, plays{};
    };
    std::unique_ptr<Device> device;
    Word emitted{}, replayed{}, visible{};
    Frame fence = kNoFrame, veto = kNoFrame;

    void begin(Bank bank, Byte seat, Byte delay = 0) {
        bridge::MatchSetup match{};
        match.mode = bridge::Mode::Team;
        match.seats[0].cid = 23;
        match.seats[1].cid = 17;
        match.seats[2].cid = 3;
        match.seats[3].cid = 7;
        CHECK(table.loadStock(match));
        if (bank != Bank::Silent) {
            device = std::make_unique<Device>();
            for (Word i = 0; i < kSounds; ++i) {
                const bool mod = (bank == Bank::Announcer && announcerSlot(i)) ||
                                 (bank == Bank::Effects && i == 11) ||
                                 (bank == Bank::Fighter && voiceSlot(i));
                device->duration[i] = mod ? 1 : bank == Bank::Untimed ? 0 : table[i].ticks;
            }
        }
        state.audio.reset(table);
        for (Word i = 0; i < 3; ++i) {
            data[bridge::fighters + bridge::fighterStride * i] = 1;
            CHECK(table[voiceBase(i) + voices[i]].ticks == lengths[i]);
        }
        CHECK(driver.reset({7, {9, seat, 5, delay}, SyncMode::Delay}, 0));
    }

    Boundary boundary(Frame f) const {
        return f < intro || f == fence ? Boundary::Confirm : Boundary::Open;
    }
    void invalidate() {}
    bool save(Frame f) {
        saved[f % kSlots] = state;
        return true;
    }
    bool restore(Frame f) {
        state = saved[f % kSlots];
        return state.audio.tick == f;
    }
    Simulation simulate(const Step& step, FrameAudio& audio, Checkpoint& local) {
        bridge::MutableImage image{data.get(), bridge::imageSize};
        StepScope scope(image, audio, state.audio, table, step.frame, step.silent, step.speculative);
        CHECK(scope.valid() && onlineAudioClock);
        replayed += step.silent;
        visible += !step.silent;
        if (step.frame == veto && (step.speculative || step.silent)) {
            return Simulation::RequireConfirmation;
        }
        CHECK(step.frame != fence || (!step.speculative && !step.silent));
        const auto age = step.frame % 180;
        for (Word i = 0; i < 3; ++i) {
            const Word base = voiceBase(i);
            const bool active = StepScope::queryIf33(base, 255);
            CHECK(active == (age && age < lengths[i]));
            CHECK(active == StepScope::queryIf33(base, voices[i]));
            if (!age) {
                data[kBitmap + base + voices[i]] = 1;
            }
            auto* body = data.get() + bridge::fighters + bridge::fighterStride * i + 4;
            state.action[i] = active ? 3 + i : 9 + i;
            bridge::detail::put(body + 0x10, state.action[i]);
        }
        if (!age) {
            data[kBitmap + 75] = data[kBitmap + 11] = 1;
        }
        state.hp -= (step.inputs[0].bits & sync::ButtonA) ? 3 : 0;
        state.hp -= (step.inputs[2].bits & sync::ButtonB) ? 5 : 0;
        bridge::detail::put(data.get() + bridge::fighters + 4 + 0xB8, state.hp);
        CHECK(bridge::confirmedFrameDigest(image.view(), step.frame, {}, state.digest));
        if (step.frame == 30 || step.frame == 2610) {
            // A real IF33-dependent field, not merely a check of the audio timer.
            auto& action = data[bridge::fighters + 4 + 0x10];
            CHECK(action == 3);
            action = 9;
            bridge::StateDigest other{};
            CHECK(bridge::confirmedFrameDigest(image.view(), step.frame, {}, other));
            CHECK(other.fightersDigest != state.digest.fightersDigest);
            CHECK(other.confirmedFrameDigest != state.digest.confirmedFrameDigest);
            action = 3;
        }
        local.digest = state.digest;
        CHECK(scope.finish());
        return Simulation::Done;
    }
    void emit(Hash, Frame f, const Cue& cue) {
        CHECK(!StepScope::active() && !onlineAudioClock && f % 180 == 0);
        CHECK(cue.id == 11 || cue.id == 75 || voiceSlot(cue.id));
        ++emitted;
        if (device && device->duration[cue.id]) {
            ++device->plays;
        }
    }
};

void run(Bank bank, const char* name, SyncMode mode) {
    auto peers = std::make_unique<Peer[]>(2);
    Peer& a = peers[0];
    Peer& b = peers[1];
    a.begin(Bank::Stock, 0);
    b.begin(bank, 2);
    CHECK(a.table.digest() && a.table.digest() == b.table.digest());
    for (Word i = 0; i < kSounds; ++i) {
        CHECK(a.table[i].ticks == b.table[i].ticks);
    }
    const Word frames = bank == Bank::Silent ? 2642 : 194;
    for (Frame f = 0; f < frames; ++f) {
        if (f == intro && mode == SyncMode::Rollback) {
            const Hash digests[4]{a.table.digest(), 0, b.table.digest() ^ 1, 0};
            wire::MatchStartBarrier barrier{};
            barrier.loaded = 1;
            barrier.firstFrame = f;
            barrier.syncMode = SyncMode::Rollback;
            barrier.audioDigest = digests[0];
            Word first[4]{f, 0, f + 1, 0};
            CHECK(!wire::agreeAudio(barrier, 5, digests, first));
            first[2] = f;
            CHECK(wire::agreeAudio(barrier, 5, digests, first));
            CHECK(barrier.syncMode == mode && a.driver.agreeMode(mode) && b.driver.agreeMode(mode));
        }
        const auto now = f * 16;
        Packet left{}, right{};
        CHECK(a.driver.submitLocal({f % 2 ? sync::ButtonA : 0u}));
        CHECK(b.driver.submitLocal({f % 3 ? sync::ButtonB : 0u}));
        CHECK(a.driver.buildPacket(2, left) && b.driver.buildPacket(0, right));
        const bool predictNow = mode == SyncMode::Rollback && f >= intro;
        for (auto* p : {&a, &b}) {
            CHECK(p->driver.advance(now, *p) == (predictNow ? Result::Advance : Result::Wait));
            CHECK(p->state.audio.tick == f + unsigned(predictNow));
        }
        CHECK(a.driver.receive(7, 2, right, now) && b.driver.receive(7, 0, left, now));
        for (auto* p : {&a, &b}) {
            CHECK(p->driver.advance(now, *p, !predictNow) ==
                  (predictNow ? Result::Wait : Result::Advance));
            CHECK(p->driver.confirmedEnd() == f + 1 && p->driver.fault() == Fault::None);
            CHECK(p->state.audio.tick == f + 1 && !p->driver.desyncWarning());
        }
        CHECK(!std::memcmp(&a.state, &b.state, sizeof a.state));
        CHECK(!std::memcmp(a.data.get() + bridge::fighters, b.data.get() + bridge::fighters,
                           4 * bridge::fighterStride));
    }
    CHECK((a.replayed && b.replayed) == (mode == SyncMode::Rollback));
    const auto last = (frames - 2) / sync::kDigestInterval * sync::kDigestInterval;
    CHECK(a.driver.peerStatus(2) && a.driver.peerStatus(2)->verifiedDigest == last &&
          b.driver.peerStatus(0) && b.driver.peerStatus(0)->verifiedDigest == last);
    CHECK(a.emitted == 5 * ((frames + 179) / 180) && a.emitted == b.emitted);
    CHECK(a.device && a.device->plays && ((bank == Bank::Silent) == !b.device));
    std::printf("PASS %s %s frames=%u replays=%u/%u commits=%u/%u plays=%u/%u differing_bits=0\n",
                name, mode == SyncMode::Rollback ? "Rollback" : "Delay", frames,
                a.replayed, b.replayed, a.emitted, b.emitted, a.device->plays,
                b.device ? b.device->plays : 0);
}

void testPredictAndConfirmedPipeline() {
    // 1. predict() keeps held MenuAccept/MenuCancel (which alias A/B) and strips non-held control bits.
    const CanonicalInput heldA{sync::ButtonA | sync::MenuAccept};
    const CanonicalInput heldB{sync::ButtonB | sync::MenuCancel};
    CHECK(predict(heldA) == heldA && predict(heldB) == heldB);
    const CanonicalInput noisy{sync::ButtonA | sync::MenuAccept | sync::VirtualTagF | sync::Start |
                               sync::PauseRequest | sync::RematchVote | sync::FN1 | sync::FN2 |
                               sync::MenuOther};
    CHECK(predict(noisy) == heldA);

    // 2. Holding A+MenuAccept for 20 frames at delay=0 causes only 2 rollbacks (press + release), not 21.
    auto peers = std::make_unique<Peer[]>(2);
    Peer& host = peers[0];
    Peer& guest = peers[1];
    host.begin(Bank::Stock, 0);
    guest.begin(Bank::Stock, 2);
    // Advance confirmed intro using the 0-delay confirmed-phase pipelined schedule (one sample/outer tick).
    Packet fromHost{}, fromGuest{};
    bool hasHost = false, hasGuest = false;
    unsigned hostSamples = 0, guestSamples = 0, outerTicks = 0;
    while (host.driver.confirmedEnd() < intro || guest.driver.confirmedEnd() < intro) {
        const auto now = outerTicks * 16;
        const bool deliverHost = hasHost;
        const bool deliverGuest = hasGuest;
        const Packet inHost = fromHost;
        const Packet inGuest = fromGuest;
        hasHost = hasGuest = false;
        if (deliverGuest) {
            CHECK(host.driver.receive(7, 2, inGuest, now));
        }
        if (deliverHost) {
            CHECK(guest.driver.receive(7, 0, inHost, now));
        }
        bool sampledH = false, sampledG = false;
        if (host.driver.needsLocalInput()) {
            CHECK(host.driver.submitLocal({}));
            ++hostSamples;
            sampledH = true;
        }
        if (guest.driver.needsLocalInput()) {
            CHECK(guest.driver.submitLocal({}));
            ++guestSamples;
            sampledG = true;
        }
        if (host.driver.buildPacket(2, fromHost)) {
            hasHost = true;
        }
        if (guest.driver.buildPacket(0, fromGuest)) {
            hasGuest = true;
        }
        const auto resH = host.driver.advance(now, host);
        const auto resG = guest.driver.advance(now, guest);
        if (resH == Result::Advance && !sampledH && host.driver.needsLocalInput() &&
            host.boundary(host.driver.simulationFrame()) == Boundary::Confirm) {
            CHECK(host.driver.submitLocal({}));
            ++hostSamples;
            CHECK(host.driver.buildPacket(2, fromHost));
            hasHost = true;
        }
        if (resG == Result::Advance && !sampledG && guest.driver.needsLocalInput() &&
            guest.boundary(guest.driver.simulationFrame()) == Boundary::Confirm) {
            CHECK(guest.driver.submitLocal({}));
            ++guestSamples;
            CHECK(guest.driver.buildPacket(0, fromGuest));
            hasGuest = true;
        }
        ++outerTicks;
        CHECK(outerTicks <= intro + 4);
    }
    // Pipelined 0-delay confirmed intro finishes in intro+1 outer ticks (~60fps), NOT 2*intro (~30fps).
    CHECK(outerTicks == intro + 1 && hostSamples == intro && guestSamples == intro);

    CHECK(host.driver.agreeMode(SyncMode::Rollback) && guest.driver.agreeMode(SyncMode::Rollback));
    for (Frame k = 0; k < 30; ++k) {
        const auto now = (outerTicks + k) * 16;
        const CanonicalInput hIn = (k >= 2 && k < 22) ? heldA : CanonicalInput{};
        CHECK(host.driver.submitLocal(hIn) && guest.driver.submitLocal({}));
        Packet pH{}, pG{};
        CHECK(host.driver.buildPacket(2, pH) && guest.driver.buildPacket(0, pG));
        // Guest advances speculatively before host's packet arrives (1-frame transit).
        CHECK(guest.driver.advance(now, guest) == Result::Advance);
        CHECK(host.driver.advance(now, host) == Result::Advance);
        CHECK(guest.driver.receive(7, 0, pH, now) && host.driver.receive(7, 2, pG, now));
        CHECK(guest.driver.advance(now, guest, false) == Result::Wait);
        CHECK(host.driver.advance(now, host, false) == Result::Wait);
    }
    // Only press (k=2) and release (k=22) mispredict; 19 held frames match predict(heldA) with 0 rollbacks.
    CHECK(guest.driver.telemetry().rollbackCount == 2);
    std::printf("PASS predict(A+MenuAccept) rollbacks=%u/2 confirmed_0delay_intro=%u/%u ticks\n",
                guest.driver.telemetry().rollbackCount, outerTicks, intro + 1);
}
// Emulate both outer-frame passes, with 25 ms one-way delivery rounded up
// to the next 60 Hz receiver poll. Run the original scheduling as a control.
void confirmedTransit(unsigned transit, bool pipeline) {
    auto peers = std::make_unique<Peer[]>(2);
    Packet queue[2][4]{};
    unsigned sampled[2]{};
    for (unsigned i = 0; i < 2; ++i) {
        peers[i].begin(i ? Bank::Silent : Bank::Stock, Byte(i * 2));
        peers[i].driver.observeRtt(2 - i * 2, 50);
    }
    unsigned tick = 0;
    while (peers[0].driver.simulationFrame() < intro) {
        const auto now = tick * 1000u / 60u;
        for (unsigned i = 0; i < 2; ++i) {
            auto& d = peers[i].driver;
            const auto other = 2 - i * 2;
            if (tick >= transit) {
                CHECK(d.receive(7, other, queue[1 - i][(tick - transit) % 4], now));
            }
            const bool taken = d.needsLocalInput();
            if (taken) {
                CHECK(d.submitLocal({}));
                ++sampled[i];
            }
            Packet& packet = queue[i][tick % 4];
            CHECK(d.buildPacket(other, packet));
            const auto result = d.advance(now, peers[i]);
            CHECK(result != Result::Stopped);
            if (!taken && (pipeline || result == Result::Advance) &&
                d.simulationFrame() < intro && d.needsLocalInput(pipeline)) {
                CHECK(d.submitLocal({}, pipeline));
                ++sampled[i];
                CHECK(d.buildPacket(other, packet));
            }
            CHECK(validPacket(packet) && sampled[i] <= tick + 1);
            CHECK(d.confirmedEnd() == d.simulationFrame());
        }
        CHECK(++tick <= 3 * intro + 1);
    }
    CHECK(tick == (pipeline ? intro + transit : intro * transit + 1));
    CHECK(peers[0].emitted == peers[1].emitted && peers[0].state.audio.tick == intro);
    CHECK(peers[0].driver.telemetry().confirmWaits == tick - intro);
    std::printf("PASS %s transit=%u confirmed=%u ticks=%u waits=%u\n",
                pipeline ? "pipeline" : "baseline", transit, intro, tick, tick - intro);
    for (unsigned i = 0; i < 2; ++i) {
        auto& d = peers[i].driver;
        CHECK(d.agreeMode(SyncMode::Rollback));
        CHECK(d.needsLocalInput() == (sampled[i] == intro));
        CHECK(d.telemetry().inputDelay == 0);
    }
    CHECK(!sync::validInputWindow(23, 0, 26) && !sync::validInputWindow(23, 0, 21));
}

void longRollback() {
    constexpr Frame frames = 9568;
    auto peers = std::make_unique<Peer[]>(2);
    Packet pipe[2][8]{};
    for (unsigned i = 0; i < 2; ++i) {
        peers[i].begin(i ? Bank::Silent : Bank::Stock, Byte(i * 2));
        peers[i].driver.observeRtt(2 - i * 2, 50);
    }
    wire::Room room{};
    room.revision = 1;
    room.seats[0].role = room.seats[2].role = wire::SeatRole::Human;
    room.seats[0].member = 1;
    room.seats[2].member = 2;
    unsigned tick = 0;
    Frame nextSample[2]{};
    for (; tick < frames + 20; ++tick) {
        const auto now = tick * 1000u / 60u;
        for (unsigned i = 0; i < 2; ++i) {
            auto& p = peers[i];
            auto& d = p.driver;
            const unsigned other = 2 - i * 2;
            // One five-packet loss burst forces seven frames of prediction.
            if (tick >= 2 && (tick < 514 || tick >= 519)) {
                CHECK(d.receive(7, other, pipe[1 - i][(tick - 2) % 8], now));
            }
            if (d.simulationFrame() == intro && d.telemetry().syncMode == SyncMode::Delay) {
                CHECK(d.agreeMode(SyncMode::Rollback));
            }
            const bool done = d.simulationFrame() == frames;
            const auto sample = [&](bool barrier) {
                const Frame f = nextSample[i]++;
                const Word bits = f % (i ? 27u : 51u) == 0 ? (i ? sync::ButtonB : sync::ButtonA) : 0u;
                CHECK(d.submitLocal({bits}, barrier));
            };
            const bool taken = !done && d.needsLocalInput();
            if (taken) sample(false);
            auto& packet = pipe[i][tick % 8];
            CHECK(d.buildPacket(other, packet));
            const auto result = d.advance(now, p, !done);
            CHECK(result != Result::Stopped);
            if (!done && !taken && d.needsLocalInput(true) && p.boundary(d.simulationFrame()) == Boundary::Confirm) {
                sample(true);
                CHECK(d.buildPacket(other, packet));
            }
            Byte bytes[kPacketBytes]{};
            const auto size = encode(packet, bytes, sizeof(bytes));
            wire::InputBundle msg{};
            const wire::Context ctx{5, 1, i + 1u, 9, {}};
            CHECK(wire::wrapInput(ctx, room.rules.mode, bytes, size, msg));
            CHECK(wire::validate(ctx, ctx.self, &msg, sizeof(msg), true, &room));
            msg.newestFrame = msg.nextTick + 3;
            CHECK(!wire::validate(ctx, ctx.self, &msg, sizeof(msg), true, &room));
            CHECK(nextSample[i] <= tick + 1);
        }
        if (peers[0].driver.confirmedEnd() == frames && peers[1].driver.confirmedEnd() == frames) break;
    }
    CHECK(tick <= frames + 5);
    CHECK(peers[0].state.digest.confirmedFrameDigest == peers[1].state.digest.confirmedFrameDigest);
    CHECK(peers[0].emitted == peers[1].emitted && peers[0].emitted != 0);
    for (unsigned i = 0; i < 2; ++i) {
        const auto& d = peers[i].driver;
        const auto& t = d.telemetry();
        CHECK(d.confirmedEnd() == frames && d.fault() == Fault::None && !d.desyncWarning());
        CHECK(t.outerTicks == frames + 2 && t.confirmWaits == 2 && !t.depthWaits && !t.paceWaits);
        CHECK(t.rollbackCount && t.replays && t.replays == peers[i].replayed);
        if (i == 1) CHECK(t.peakDepth == kMaxRollback);
        CHECK(!d.audioStats().incorrect && d.audioStats().confirmed == peers[i].emitted);
        std::printf("PASS 50ms model seat=%u confirmed=%u ticks=%u rollbacks=%u replays=%u peak=%u cues=%u\n",
                    i * 2, frames, t.outerTicks, t.rollbackCount, t.replays, t.peakDepth, peers[i].emitted);
    }
}

void startOpen(Peer (&peers)[2], Byte delay = 0) {
    for (unsigned i = 0; i < 2; ++i) {
        peers[i].begin(i ? Bank::Silent : Bank::Stock, Byte(i * 2), delay);
        peers[i].driver.observeRtt(2 - i * 2, 50);
    }
    for (Frame f = 0; f < intro; ++f) {
        Packet packet[2]{};
        for (unsigned i = 0; i < 2; ++i) {
            auto& d = peers[i].driver;
            CHECK(d.submitLocal({}) && d.buildPacket(2 - i * 2, packet[i]));
        }
        for (unsigned i = 0; i < 2; ++i) {
            auto& p = peers[i];
            CHECK(p.driver.receive(7, 2 - i * 2, packet[1 - i], f * 16));
            CHECK(p.driver.advance(f * 16, p) == Result::Advance);
        }
    }
    for (auto& p : peers) CHECK(p.driver.agreeMode(SyncMode::Rollback));
}

void timedPair(unsigned hzA, unsigned hzB, Byte delay) {
    struct Pair { Peer p[2]; };
    auto pair = std::make_unique<Pair>();
    auto& peers = pair->p;
    startOpen(peers, delay);
    struct Flight { Packet packet{}; Millis due{}; };
    Flight pipe[2][16]{};
    unsigned sent[2]{}, read[2]{}, draws[2]{};
    constexpr Frame end = intro + 601;
    // Independent render clocks and 25 ms of latency in each direction.
    // A 33 Hz machine must no longer drag its 60 Hz peer down with it.
    for (unsigned ms = 0; ms <= 10200; ++ms) {
        const Millis now = 1000 + ms;
        for (unsigned i = 0; i < 2; ++i) {
            const unsigned j = 1 - i;
            if (ms != draws[i] * 1000u / (i ? hzB : hzA)) continue;
            ++draws[i];
            auto& p = peers[i];
            auto& d = p.driver;
            while (read[j] < sent[j] && pipe[j][read[j] % 16].due <= now) {
                CHECK(d.receive(7, j * 2, pipe[j][read[j]++ % 16].packet, now));
            }
            if (ms > 10000) {
                CHECK(d.advance(now, p, false) == Result::Wait);
                continue;
            }
            const auto send = [&] {
                CHECK(sent[i] - read[i] < 16);
                auto& item = pipe[i][sent[i]++ % 16];
                item.due = now + 25;
                CHECK(d.buildPacket(j * 2, item.packet) && validPacket(item.packet));
            };
            const CanonicalInput input{draws[i] % 11 == 0 ? (i ? sync::ButtonB : sync::ButtonA) : 0u};
            CHECK(d.submitLocal(input));
            send();
            const auto visible = p.visible;
            bool extended = false;
            CHECK(d.advance(now, p, true, [&] {
                CHECK(!extended && !StepScope::active());
                extended = true;
                return d.submitLocal(input);
            }) == Result::Advance);
            CHECK(p.visible == visible + 1);
            if (extended) send();
        }
    }
    for (unsigned i = 0; i < 2; ++i) {
        const auto& p = peers[i];
        const auto& d = p.driver;
        const auto& t = d.telemetry();
        std::printf("timed %u/%uHz seat=%u D=%u confirmed=%u catchups=%u replay=%u waits=%u/%u/%u\n",
                    hzA, hzB, 2 * i, delay, d.confirmedEnd(), t.catchups, t.replays,
                    t.depthWaits, t.confirmWaits, t.paceWaits);
        CHECK(d.simulationFrame() == end && d.confirmedEnd() == end);
        CHECK(t.catchups == 600 - (i ? hzB : hzA) * 10 && t.catchups + t.replays == p.replayed);
        CHECK(!t.depthWaits && !t.confirmWaits && !t.paceWaits && !d.desyncWarning());
        CHECK(d.fault() == Fault::None && !d.audioStats().incorrect && p.emitted == 20);
    }
    CHECK(peers[0].state.digest.confirmedFrameDigest == peers[1].state.digest.confirmedFrameDigest);
    std::puts("PASS 600 new logic frames in 10s, one draw per dispatch, matching state/audio");
}

void timedLimits() {
    struct Pair { Peer p[2]; };
    auto pair = std::make_unique<Pair>();
    auto& peers = pair->p;
    startOpen(peers);
    auto& p = peers[0];
    auto& d = p.driver;
    auto run = [&](Millis now) {
        if (d.needsLocalInput()) CHECK(d.submitLocal({}));
        return d.advance(now, p, true, [&] { return d.submitLocal({}); });
    };
    CHECK(run(1000) == Result::Advance);
    CHECK(run(2000) == Result::Advance && !d.telemetry().catchups);
    CHECK(run(2034) == Result::Advance && d.telemetry().catchups == 1);
    CHECK(run(2068) == Result::Advance && d.telemetry().catchups == 2);
    CHECK(run(2102) == Result::Advance && d.telemetry().catchups == 2);
    CHECK(run(2136) == Result::Wait && d.telemetry().depthWaits == 1);
    CHECK(d.simulationFrame() == intro + kMaxRollback && d.confirmedEnd() == intro);
    Packet packet{};
    auto& other = peers[1];
    for (unsigned i = 0; i < kMaxRollback; ++i) {
        CHECK(other.driver.submitLocal({i ? 0u : sync::ButtonB}));
        CHECK(other.driver.buildPacket(0, packet));
        CHECK(other.driver.advance(1000 + i * 16, other) == Result::Advance);
    }
    CHECK(d.receive(7, 2, packet, 2140));
    CHECK(run(2170) == Result::Advance && d.telemetry().lastRollbackDepth == kMaxRollback);
    CHECK(d.telemetry().catchups == 2 && d.confirmedEnd() == intro + kMaxRollback);
    p.veto = d.simulationFrame();
    CHECK(run(2204) == Result::Wait && d.confirmationPending() && d.telemetry().vetoes == 1);
    CHECK(p.state.audio.tick == p.veto && run(2238) == Result::Wait);
    CHECK(d.telemetry().catchups == 2 && d.telemetry().confirmWaits == 1);
    std::puts("PASS long hitch, prediction cap, full-depth correction and native veto");
}

void testStaleRepairRecovery() {
    auto peers = std::make_unique<Peer[]>(2);
    Peer& a = peers[0];
    Peer& b = peers[1];
    a.begin(Bank::Stock, 0, 4);
    b.begin(Bank::Stock, 2, 4);
    for (Frame f = 0; f < 96; ++f) {
        if (f == intro) {
            CHECK(a.driver.agreeMode(SyncMode::Rollback) && b.driver.agreeMode(SyncMode::Rollback));
        }
        const auto now = f * 16;
        Packet pA{}, pB{};
        CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
        CHECK(a.driver.buildPacket(2, pA) && b.driver.buildPacket(0, pB));
        CHECK(a.driver.receive(7, 2, pB, now) && b.driver.receive(7, 0, pA, now));
        CHECK(a.driver.advance(now, a) == Result::Advance &&
              b.driver.advance(now, b) == Result::Advance);
    }
    // Drop frames 96..99 in both directions (delay=4 already confirmed through 99).
    for (Frame f = 96; f < 100; ++f) {
        const auto now = f * 16;
        CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
        Packet dropA{}, dropB{};
        CHECK(a.driver.buildPacket(2, dropA) && b.driver.buildPacket(0, dropB));
        CHECK(a.driver.advance(now, a) == Result::Advance &&
              b.driver.advance(now, b) == Result::Advance);
    }
    // Exchange frame 100: each requests nack=100 and supplies inputs through 104.
    {
        const auto now = 100 * 16;
        Packet pA{}, pB{};
        CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
        CHECK(a.driver.buildPacket(2, pA) && b.driver.buildPacket(0, pB));
        CHECK(pA.nack == 100 && pB.nack == 100);
        CHECK(a.driver.receive(7, 2, pB, now) && b.driver.receive(7, 0, pA, now));
        CHECK(a.driver.advance(now, a) == Result::Advance &&
              b.driver.advance(now, b) == Result::Advance);
    }
    // Drop subsequent bundles until both hit max rollback depth (front=112, confirmed=105).
    for (Frame f = 101; f < 112; ++f) {
        const auto now = f * 16;
        CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
        Packet dropA{}, dropB{};
        CHECK(a.driver.buildPacket(2, dropA) && b.driver.buildPacket(0, dropB));
        CHECK(a.driver.advance(now, a) == Result::Advance &&
              b.driver.advance(now, b) == Result::Advance);
    }
    CHECK(a.driver.simulationFrame() == 112 && b.driver.simulationFrame() == 112);
    CHECK(a.driver.confirmedEnd() == 105 && b.driver.confirmedEnd() == 105);
    CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
    CHECK(a.driver.advance(112 * 16, a) == Result::Wait &&
          b.driver.advance(112 * 16, b) == Result::Wait);
    // Connectivity returns: both bundles carry stale repairFrame=100 (112-100 = 12 > 7).
    Packet pA{}, pB{};
    CHECK(a.driver.buildPacket(2, pA) && b.driver.buildPacket(0, pB));
    CHECK(pA.core.repairFrame == 100 && pB.core.repairFrame == 100);
    // Conflicting historical repair must still be rejected.
    Packet tampered = pB;
    tampered.core.repair = {sync::ButtonA};
    CHECK(!a.driver.receive(7, 2, tampered, 112 * 16));
    // Authentic stale repair + fresh window must recover cleanly instead of deadlocking.
    CHECK(a.driver.receive(7, 2, pB, 112 * 16) && b.driver.receive(7, 0, pA, 112 * 16));
    CHECK(a.driver.advance(112 * 16, a) == Result::Advance &&
          b.driver.advance(112 * 16, b) == Result::Advance);
    for (Frame f = 113; f < 130; ++f) {
        const auto now = f * 16;
        CHECK(a.driver.submitLocal({}) && b.driver.submitLocal({}));
        CHECK(a.driver.buildPacket(2, pA) && b.driver.buildPacket(0, pB));
        CHECK(pA.core.repairFrame == kNoFrame && pB.core.repairFrame == kNoFrame);
        CHECK(a.driver.receive(7, 2, pB, now) && b.driver.receive(7, 0, pA, now));
        CHECK(a.driver.advance(now, a) == Result::Advance &&
              b.driver.advance(now, b) == Result::Advance);
    }
    CHECK(a.driver.confirmedEnd() == 130 && b.driver.confirmedEnd() == 130);
    CHECK(a.driver.fault() == Fault::None && b.driver.fault() == Fault::None);
    std::printf("PASS stale repairFrame=100 at front=112 recovered cleanly (confirmed=130)\n");
}
} // namespace

int main() {
    testPredictAndConfirmedPipeline();
    confirmedTransit(2, false);
    confirmedTransit(2, true);
    confirmedTransit(3, true);
    longRollback();
    timedPair(60, 60, 0);
    timedPair(33, 33, 0);
    timedPair(33, 60, 0);
    timedPair(30, 60, 2);
    timedLimits();
    testStaleRepairRecovery();
    for (auto mode : {SyncMode::Delay, SyncMode::Rollback}) {
        run(Bank::Announcer, "announcer", mode);
        run(Bank::Effects, "SE", mode);
        run(Bank::Fighter, "fighter voices", mode);
        run(Bank::Untimed, "failed playback", mode);
        run(Bank::Silent, "null device", mode);
    }
}
