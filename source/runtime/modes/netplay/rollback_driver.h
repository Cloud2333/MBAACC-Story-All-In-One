#pragma once
// Rollback / delay simulation driver, extended redundant packet codec, pacing, and digest verification.
// Single game-thread owner. Transport and wall clocks are never rewound.
// Packet extends the little-endian codec. Negotiate version, mode, epoch,
// fixed delay and window before accepting any packet for this match.
#include "rollback_state.h"
#include "sync_engine.h"
#include <algorithm>

namespace netplay::rollback {
using sync::CanonicalInput;
using sync::Frame;
using sync::kDigestInterval;
using sync::kNoFrame;
using sync::Millis;
using sync::SeatInputs;
inline constexpr Frame kMaxRollback = 7;
static_assert(kMaxRollback + 1 <= kSlots);

// --- Driver Configuration, Telemetry & Input Prediction ---

enum class Result : Byte { Wait, Advance, Stopped };
enum class Simulation : Byte { Done, Skipped, RequireConfirmation, Failure, Terminal };
enum class Fault : Byte { None, Isolation, Snapshot, Replay, Audio, Boundary };

struct Config {
    Hash epoch;
    sync::SyncConfig sync;
    SyncMode mode = SyncMode::Rollback;
    AudioPolicy audioPolicy = AudioPolicy::ConfirmedOnly;
};

struct Telemetry {
    unsigned pingMs, inputDelay, maxRollbackFrames, lastRollbackDepth, rollbackCount;
    float frameAdvantage;
    SyncMode syncMode;
    unsigned jitterMs, peakDepth;
    unsigned outerTicks{}, confirmWaits{}, depthWaits{}, paceWaits{}, vetoes{}, skips{}, replays{};
    unsigned catchups{}, openSteps{}, confirmedSteps{}, backlogWaits{};
    Millis elapsedMs{};
    std::uint64_t pumpUs{}, simulationUs{};
    unsigned slowPumps{}, slowSimulations{};
    unsigned confirmReasons[static_cast<std::size_t>(ConfirmReason::Count)]{};
};

struct Step {
    Frame frame;
    SeatInputs inputs;
    bool silent, speculative;
};

// Local only. The mesh still exchanges just the combined 64-bit digest.
struct Checkpoint {
    bridge::StateDigest digest{};
    bridge::SlotSample slots{};
};
struct MatchBind {
    bridge::SlotSample slots{};
    Frame first[4]{kNoFrame, kNoFrame, kNoFrame, kNoFrame};
    bool observed{};
};
struct Observer {
    void* context{};
    void (*mismatch)(void*, Frame, unsigned, unsigned, const Checkpoint&, Hash) noexcept {};
};

constexpr CanonicalInput predict(CanonicalInput last) noexcept {
    // MenuAccept/MenuCancel share physical keys with battle A/B in default layouts;
    // BattleBridge synthesizes edges from previous_, so preserving held MenuAccept/MenuCancel
    // avoids spurious every-frame rollbacks while holding A or B.
    constexpr Word forbidden = sync::VirtualTagF | sync::Start | sync::PauseRequest |
                               sync::RematchVote | sync::FN1 | sync::FN2 | sync::MenuOther;
    return {last.bits & ~forbidden};
}

// --- Extended Rollback Packet Codec (Redundancy + NACK) ---

inline constexpr unsigned kRedundancy = 16;
static_assert(kRedundancy > sync::kWindow);

struct Packet {
    sync::InputPacket core;
    Frame nack;
    CanonicalInput older[kRedundancy - sync::kWindow]; // chronological, immediately before core
};

inline constexpr std::size_t kPacketBytes = sync::kPacketHeaderBytes + 4 * kRedundancy + 4;

constexpr unsigned olderCount(Frame newest) noexcept {
    return newest < sync::kWindow  ? 0
           : newest >= kRedundancy ? kRedundancy - sync::kWindow
                                   : newest + 1 - sync::kWindow;
}

inline bool validExtension(const Packet& packet) noexcept {
    const auto& p = packet.core;
    const auto n = olderCount(p.newestFrame);
    const auto first = p.newestFrame + 1 - sync::inputCount(p.newestFrame) - n;
    if (p.repairFrame != kNoFrame && p.repairFrame >= first) {
        return false;
    }
    if (packet.nack != kNoFrame &&
        (packet.nack > p.simulationFrame || p.simulationFrame - packet.nack > kMaxRollback)) {
        return false;
    }
    for (unsigned i = 0; i < n; ++i) {
        if (!sync::validInput(packet.older[i])) {
            return false;
        }
    }
    return true;
}

inline bool validPacket(const Packet& packet) noexcept {
    return sync::validPacket(packet.core) && validExtension(packet);
}

inline std::size_t encode(const Packet& packet, Byte* dst, std::size_t size) noexcept {
    const auto n = olderCount(packet.core.newestFrame);
    const auto bytesNeeded =
        sync::kPacketHeaderBytes + 4 * (sync::inputCount(packet.core.newestFrame) + n + 1);
    if (!dst || size < bytesNeeded || !validExtension(packet)) {
        return 0;
    }
    const auto pos = sync::encodePacket(packet.core, dst, size);
    if (!pos) {
        return 0;
    }
    sync::detail::put32(dst + pos, packet.nack);
    for (unsigned i = 0; i < n; ++i) {
        sync::detail::put32(dst + pos + 4 + 4 * i, packet.older[i].bits);
    }
    return bytesNeeded;
}

inline bool decode(const Byte* src, std::size_t size, Packet& out) noexcept {
    if (!src || size < sync::kPacketHeaderBytes + 8 || size > kPacketBytes) {
        return false;
    }
    const Frame newest = sync::detail::get32(src + 16);
    const auto n = olderCount(newest);
    const auto coreSize = sync::kPacketHeaderBytes + 4 * sync::inputCount(newest);
    Packet packet{};
    if (size != coreSize + 4 + 4 * n || !sync::decodePacket(src, coreSize, packet.core)) {
        return false;
    }
    packet.nack = sync::detail::get32(src + coreSize);
    for (unsigned i = 0; i < n; ++i) {
        packet.older[i].bits = sync::detail::get32(src + coreSize + 4 + 4 * i);
    }
    if (!validExtension(packet)) {
        return false;
    }
    out = packet;
    return true;
}

namespace driver_detail {
template <class T, class = void>
struct HasInvalidateSlots : std::false_type {};
template <class T>
struct HasInvalidateSlots<T, std::void_t<decltype(std::declval<T&>().invalidateSlots())>>
    : std::true_type {};
} // namespace driver_detail

// --- Driver: State, Peer Tracking & Internal Helpers ---

class Driver {
    static constexpr unsigned digestCount = 16;

    template <class Host>
    static void invalidateSlots(Host& host) noexcept {
        if constexpr (driver_detail::HasInvalidateSlots<Host>::value) {
            host.invalidateSlots();
        } else {
            host.invalidate();
        }
    }

    struct Digest {
        Frame frame = kNoFrame;
        Hash value{};
    };
    struct Published {
        Frame frame = kNoFrame;
        Checkpoint local{};
    };

    struct Peer {
        sync::PeerStatus status{};
        Word sent{}, heard{}, pacedHeard{};
        Frame sendDigest{}, offered = kNoFrame, waitingFor = kNoFrame, nack = kNoFrame;
        Frame processedDigest = kNoFrame, warningUntil{};
        unsigned coreMismatchStreak{};
        bool live{};
        Digest pending{};
        Millis stallStart{};
    };

    struct Record {
        SeatInputs used;
        FrameAudio audio;
        Checkpoint local;
    };

    Config config_{};
    AudioLedger ledger_{};
    sync::FrameEntry inputs_[4][sync::kHistory]{};
    Peer peers_[4]{};
    Published published_[digestCount]{};
    Record records_[kSlots]{};
    Observer observer_{};
    MatchBind bind_{};
    unsigned bindRemaining_ = 4;
    // front_ is the network high-water mark. cursor_ is the next native tick.
    // confirmed_ is the first unpublished tick, never a speculative digest.
    Frame front_{}, cursor_{}, confirmed_{}, newest_ = kNoFrame;
    Frame dirty_ = kNoFrame, fence_ = kNoFrame, terminal_ = kNoFrame;
    sync::DelayEstimator rtt_{};
    std::int32_t leadQ8_{};
    unsigned ahead_{}, cooldown_{};
    Millis holdUntil_{}, loadUntil_{}, firstTick_{};
    // Millisecond samples in sixtieths of a second (1000 units per logic tick).
    // This clock belongs to the machine, never to a rollback snapshot.
    Millis lastVisible_{};
    int credit_{};
    bool running_{};
    Frame lastGuardFrame_ = kNoFrame;
    bool lastGuardConfirm_{};
    Telemetry hud_{};
    sync::StopReason stop_ = sync::StopReason::None;
    Fault fault_{};
    Byte failed_ = 0xff;
    sync::DesyncReport report_{};

    bool remote(unsigned s) const noexcept {
        return s < 4 && s != config_.sync.localSeat && (config_.sync.humanMask & sync::seatBit(s));
    }

    bool active() const noexcept {
        return config_.epoch && stop_ == sync::StopReason::None;
    }

    const sync::FrameEntry& at(unsigned s, Frame f) const noexcept {
        return inputs_[s][f % sync::kHistory];
    }

    bool known(unsigned s, Frame f) const noexcept {
        return f != kNoFrame && at(s, f).frame == f;
    }

    bool compatible(unsigned s, Frame f, CanonicalInput value) const noexcept {
        if (f < config_.sync.delay && value.bits) {
            return false;
        }
        if (known(s, f)) {
            return at(s, f).input == value;
        }
        return f >= confirmed_;
    }

    void store(unsigned s, Frame f, CanonicalInput value) noexcept {
        if (f < confirmed_ || known(s, f)) {
            return;
        }
        if (f < cursor_ && records_[f % kSlots].used[s] != value && f < dirty_) {
            dirty_ = f;
        }
        inputs_[s][f % sync::kHistory] = {f, value};
        if (remote(s)) {
            peers_[s].status.received.record(f);
        }
    }

    SeatInputs resolve(Frame f) const noexcept {
        SeatInputs result{};
        for (unsigned s = 0; s < 4; ++s) {
            if (!(config_.sync.humanMask & sync::seatBit(s))) {
                continue;
            }
            if (known(s, f)) {
                result[s] = at(s, f).input;
                continue;
            }
            // Only earlier known levels. A newer packet beyond a gap is not
            // the predecessor. The contiguous prefix is at most W ticks back.
            const Frame limit = f < kMaxRollback ? f : kMaxRollback;
            for (Frame n = 1; n <= limit; ++n) {
                if (known(s, f - n)) {
                    result[s] = predict(at(s, f - n).input);
                    break;
                }
            }
        }
        return result;
    }

    Published& digest(Frame f) noexcept {
        return published_[(f / kDigestInterval) % digestCount];
    }

    Frame digestGap(unsigned s) const noexcept {
        const auto& p = peers_[s];
        const Frame v = p.processedDigest;
        const Frame incoming = v == kNoFrame ? 0 : v + kDigestInterval;
        return p.sendDigest < incoming ? p.sendDigest : incoming;
    }

    bool backlog(unsigned s) const noexcept {
        return front_ >= digestGap(s) + digestCount * kDigestInterval;
    }

    void compare(unsigned s, Digest d) noexcept {
        if (d.frame == kNoFrame || !active()) {
            return;
        }
        auto& peer = peers_[s];
        if (peer.processedDigest != kNoFrame && d.frame <= peer.processedDigest) {
            return; // A repeated or reordered bundle is not a new observation.
        }
        if (d.frame >= confirmed_) {
            peer.pending = d;
            return;
        }
        const auto& ours = digest(d.frame);
        if (ours.frame != d.frame) {
            return; // previously verified and retired
        }
        // Retire every processed checkpoint, even on disagreement. Otherwise
        // the sender can never offer the following checkpoint or retire its ring.
        peer.processedDigest = d.frame;
        const auto total = ours.local.digest.confirmedFrameDigest;
        if (total == d.value) {
            peer.status.verifiedDigest = d.frame;
            peer.coreMismatchStreak = 0;
            peer.warningUntil = 0;
            return;
        }
        ++peer.coreMismatchStreak;
        peer.warningUntil = front_ + 180;
        report_ = {d.frame, total, d.value, static_cast<Byte>(s)};
        if (observer_.mismatch) {
            observer_.mismatch(observer_.context, d.frame, s, peer.coreMismatchStreak, ours.local,
                               d.value);
        }
        if (peer.coreMismatchStreak >= 2) {
            failed_ = static_cast<Byte>(s);
            stop_ = sync::StopReason::Desync;
        }
    }

    void observeInputs(Frame f, const bridge::SlotSample& live) noexcept {
        if (!f) {
            bind_.slots = live;
            bind_.observed = true;
        }
        if (!bindRemaining_) {
            return;
        }
        for (unsigned i = 0; i < 4; ++i) {
            if (bind_.first[i] == kNoFrame && (live.direction[i] || live.buttons[i])) {
                bind_.first[i] = f;
                bind_.slots.direction[i] = live.direction[i];
                bind_.slots.buttons[i] = live.buttons[i];
                --bindRemaining_;
            }
        }
    }

    template <class Host>
    bool publish(Host& host) noexcept {
        SeatInputs actual{};
        while (confirmed_ < cursor_ && confirmed_ < dirty_ && confirmedInputs(confirmed_, actual)) {
            const Frame f = confirmed_;
            auto& r = records_[f % kSlots];
            if (r.used != actual) {
                dirty_ = f;
                break;
            }
            const bool isDigestFrame = (f % kDigestInterval) == 0;
            if (isDigestFrame) {
                digest(f) = {f, r.local};
            }
            observeInputs(f, r.local.slots);
            ++confirmed_;
            if (isDigestFrame) {
                for (unsigned s = 0; s < 4; ++s) {
                    if (remote(s) && peers_[s].pending.frame == f) {
                        compare(s, peers_[s].pending);
                        peers_[s].pending = {};
                    }
                }
                if (!active()) {
                    return false;
                }
            }
            if (!ledger_.commit(host, config_.epoch, f, r.audio)) {
                fail(Fault::Audio);
                return false;
            }
        }
        return true;
    }

    // Recover only time lost between ordinary visible updates. Never bank time
    // spent loading, waiting for a peer, or executing a confirmed transition.
    bool late(Millis now) noexcept {
        const auto elapsed = now - lastVisible_;
        credit_ = running_ && elapsed <= 67
                      ? (std::clamp)(credit_ + int(elapsed) * 60 - 1000, -1000, 2000)
                      : 0;
        running_ = false;
        // now is truncated to milliseconds. Allow less than one millisecond
        // of rounding error and carry it into the next tick (33,33,34 ms).
        return credit_ > 1000 - 60;
    }

    bool pace(Millis now, bool barrier) noexcept {
        if (now < holdUntil_) {
            return true;
        }
        if (barrier) {
            return false;
        }
        bool hasFresh = false;
        std::int32_t maximum = 0;
        for (unsigned s = 0; s < 4; ++s) {
            if (remote(s)) {
                auto& peer = peers_[s];
                if (!peer.heard || !(rtt_.sampledMask & sync::seatBit(s))) {
                    return false;
                }
                if (peer.heard == peer.pacedHeard) {
                    continue;
                }
                peer.pacedHeard = peer.heard;
                auto delta = static_cast<std::int32_t>(front_) -
                             static_cast<std::int32_t>(peer.status.simulationFrame);
                if (delta > 128) {
                    delta = 128;
                }
                if (delta < -128) {
                    delta = -128;
                }
                const auto transit =
                    static_cast<std::int32_t>((rtt_.rttQ8[s] * 30u + 500u) / 1000u);
                // Subtract 0.5F (128 Q8) to center the [0, 1F) receiver-poll quantization.
                const auto lead = delta * 256 - transit - 128;
                if (!hasFresh || lead > maximum) {
                    maximum = lead;
                    hasFresh = true;
                }
            }
        }
        if (!hasFresh) {
            return false;
        }
        leadQ8_ = (leadQ8_ * 7 + maximum) / 8;
        hud_.frameAdvantage = static_cast<float>(leadQ8_) / 256.0f;
        if (cooldown_) {
            --cooldown_;
            return false;
        }
        const auto deadband =
            240 + static_cast<std::int32_t>((std::min)(hud_.jitterMs, 16u) * 2u);
        if (leadQ8_ <= deadband) {
            ahead_ = 0;
            return false;
        }
        if (++ahead_ < 2) {
            return false;
        }
        ahead_ = 0;
        cooldown_ = leadQ8_ >= 384 ? 6u : 12u;
        // 12ms blocks duplicate same-tick calls without double-holding a 15ms 60Hz frame.
        holdUntil_ = now + 12;
        return true;
    }

    Result fail(Fault fault) noexcept {
        fault_ = fault;
        stop_ = sync::StopReason::Stalled;
        return Result::Stopped;
    }

public:
    // --- Driver: Match Lifecycle, Accessors & Input Submission ---

    bool reset(Config config, Millis now, Millis loadingGrace = 0) noexcept {
        *this = Driver{}; // A rejected reset cannot leave the old epoch active.
        const auto& c = config.sync;
        if (!config.epoch || !c.matchId || !sync::validMask(c.humanMask) || c.localSeat >= 4 ||
            !(c.humanMask & sync::seatBit(c.localSeat)) || c.delay > 4 ||
            (config.audioPolicy != AudioPolicy::ConfirmedOnly &&
             config.audioPolicy != AudioPolicy::Hybrid) ||
            (config.mode != SyncMode::Delay && config.mode != SyncMode::Rollback)) {
            return false;
        }
        config_ = config;
        loadUntil_ = now + (loadingGrace > 30000 ? 30000 : loadingGrace);
        hud_ = {0,           c.delay, config.mode == SyncMode::Rollback ? kMaxRollback : 0,
                0,           0,       0,
                config.mode, 0,       0};
        for (unsigned s = 0; s < 4; ++s) {
            peers_[s].status.lastHeardMs = now;
            if (c.humanMask & sync::seatBit(s)) {
                for (Frame f = 0; f < c.delay; ++f) {
                    store(s, f, {});
                }
            }
        }
        if (c.delay) {
            newest_ = c.delay - 1u;
        }
        return true;
    }

    // Only at the synchronized resource barrier, before any prediction.
    bool agreeMode(SyncMode mode) noexcept {
        if (!active() || (mode != SyncMode::Delay && mode != SyncMode::Rollback) ||
            cursor_ != confirmed_ || cursor_ != front_ || ended()) {
            return false;
        }
        config_.mode = hud_.syncMode = mode;
        hud_.maxRollbackFrames = mode == SyncMode::Rollback ? kMaxRollback : 0;
        return true;
    }

    Frame simulationFrame() const noexcept {
        return front_;
    }

    // A corrected KO may finish below the transport high-water mark.
    bool ended() const noexcept {
        return terminal_ != kNoFrame;
    }

    Frame targetEnd() const noexcept {
        return ended() ? terminal_ : front_;
    }

    bool terminalDigestsComplete() const noexcept {
        if (!active() || !ended() || confirmed_ != terminal_) {
            return false;
        }
        for (unsigned s = 0; s < 4; ++s) {
            if (remote(s) && digestGap(s) < terminal_) {
                return false;
            }
        }
        return true; // Periodic digests only. The host still owes the final state handshake.
    }

    Frame confirmedEnd() const noexcept {
        return confirmed_;
    }

    Frame nextNativeFrame() const noexcept {
        return cursor_;
    }

    sync::StopReason stopReason() const noexcept {
        return stop_;
    }

    Fault fault() const noexcept {
        return fault_;
    }

    Byte failedSeat() const noexcept {
        return failed_;
    }

    const sync::DesyncReport& desync() const noexcept {
        return report_;
    }

    void observe(Observer observer) noexcept {
        observer_ = observer;
    }

    const MatchBind& matchBind() const noexcept {
        return bind_;
    }

    void delayAdvanceUntil(Millis until) noexcept {
        holdUntil_ = (std::max)(holdUntil_, until);
    }

    Frame processedDigest(unsigned s) const noexcept {
        return remote(s) ? peers_[s].processedDigest : kNoFrame;
    }

    bool desyncWarning() const noexcept {
        for (const auto& p : peers_) {
            if (p.coreMismatchStreak && front_ < p.warningUntil) {
                return true;
            }
        }
        return false;
    }

    const AudioLedger::Stats& audioStats() const noexcept {
        return ledger_.stats;
    }

    const Telemetry& telemetry() const noexcept {
        return hud_;
    }

    // Local profiling only. Include replay, snapshots and audio drain in the
    // simulation total. Neither timer is consulted by the prediction code.
    void recordPump(std::uint64_t us) noexcept {
        hud_.pumpUs += us;
        hud_.slowPumps += unsigned(us > 16666);
    }
    void recordSimulation(std::uint64_t us) noexcept {
        hud_.simulationUs += us;
        hud_.slowSimulations += unsigned(us > 16666);
    }

    const sync::PeerStatus* peerStatus(unsigned s) const noexcept {
        return remote(s) ? &peers_[s].status : nullptr;
    }

    void observeRtt(unsigned s, unsigned ms) noexcept {
        if (!remote(s)) {
            return;
        }
        rtt_.observe(s, ms);
        Word worstPing = 0, worstJitter = 0;
        for (unsigned i = 0; i < 4; ++i) {
            if (rtt_.rttQ8[i] > worstPing) {
                worstPing = rtt_.rttQ8[i];
            }
            if (rtt_.jitterQ8[i] > worstJitter) {
                worstJitter = rtt_.jitterQ8[i];
            }
        }
        hud_.pingMs = (worstPing + 128) / 256;
        hud_.jitterMs = (worstJitter + 128) / 256;
    }

    bool needsLocalInput(bool confirmedOnly = false) const noexcept {
        const Frame lead = confirmedOnly && config_.sync.delay < sync::kConfirmedLookahead
                               ? sync::kConfirmedLookahead : config_.sync.delay;
        return active() && !ended() && (newest_ == kNoFrame || newest_ < front_ + lead);
    }

    bool confirmationPending() const noexcept {
        return cursor_ == front_ && fence_ == cursor_;
    }

    bool hasGuardFor(Frame f) const noexcept {
        return lastGuardFrame_ == f;
    }

    bool lastBoundaryConfirm(Frame f) const noexcept {
        return lastGuardFrame_ == f && lastGuardConfirm_;
    }

    bool submitLocal(CanonicalInput input, bool confirmedOnly = false) noexcept {
        if (!needsLocalInput(confirmedOnly) || !sync::validInput(input)) {
            return false;
        }
        // Append exactly once, including while blocked behind a confirmation
        // boundary. Drain the queue on return to prediction, never rewrite it.
        ++newest_;
        store(config_.sync.localSeat, newest_, input);
        return true;
    }

    bool confirmedInputs(Frame f, SeatInputs& out) const noexcept {
        if (!config_.epoch || f == kNoFrame) {
            return false;
        }
        SeatInputs actual{};
        for (unsigned s = 0; s < 4; ++s) {
            if (config_.sync.humanMask & sync::seatBit(s)) {
                if (!known(s, f)) {
                    return false;
                }
                actual[s] = at(s, f).input;
            }
        }
        out = actual;
        return true;
    }

    // --- Driver: Packet Building, Watchdog & Packet Ingestion ---

    bool buildPacket(unsigned s, Packet& out) noexcept {
        if (!active() || !remote(s) || newest_ == kNoFrame) {
            return false;
        }
        auto& peer = peers_[s];
        if (peer.sent == UINT32_MAX) {
            stop_ = sync::StopReason::FrameLimit;
            return false;
        }
        Packet packet{};
        auto& p = packet.core;
        p.matchId = config_.sync.matchId;
        p.sequence = ++peer.sent;
        p.sender = config_.sync.localSeat;
        p.recipient = static_cast<Byte>(s);
        p.humanMask = config_.sync.humanMask;
        p.delay = config_.sync.delay;
        p.simulationFrame = front_;
        p.newestFrame = newest_;
        p.ackFrame = peer.status.received.frame;
        p.ackMask32 = peer.status.received.mask;
        p.digestAckFrame = peer.processedDigest;
        p.digestFrame = kNoFrame;
        if (peer.sendDigest < confirmed_) {
            const auto& d = digest(peer.sendDigest);
            if (d.frame != peer.sendDigest) {
                return false;
            }
            p.digestFrame = d.frame;
            p.digest = d.local.digest.confirmedFrameDigest;
        }
        const auto count = sync::inputCount(newest_);
        const Frame first = newest_ + 1 - count;
        for (unsigned i = 0; i < count; ++i) {
            p.inputs[i] = at(p.sender, first + i).input;
        }
        const unsigned n = olderCount(newest_);
        for (unsigned i = 0; i < n; ++i) {
            packet.older[i] = at(p.sender, first - n + i).input;
        }
        packet.nack = kNoFrame;
        if (!ended()) {
            for (Frame f = confirmed_; f <= front_; ++f) {
                if (!known(s, f)) {
                    packet.nack = f;
                    break;
                }
            }
        }
        // Requests inside the redundant window are already fulfilled by it.
        p.repairFrame = kNoFrame;
        if (peer.nack < first - n && known(p.sender, peer.nack)) {
            p.repairFrame = peer.nack;
            p.repair = at(p.sender, peer.nack).input;
        }
        if (p.digestFrame != kNoFrame) {
            peer.offered = p.digestFrame;
        }
        out = packet;
        return true;
    }

    bool watchdog(Millis now) noexcept {
        if (!active()) {
            return false;
        }
        const bool isEnded = ended();
        const Frame end = isEnded ? terminal_ : (needsLocalInput() ? front_ : front_ + 1);
        for (unsigned s = 0; s < 4; ++s) {
            if (remote(s)) {
                auto& peer = peers_[s];
                auto& status = peer.status;
                if (!peer.live && now < loadUntil_) {
                    continue;
                }
                Frame hole = kNoFrame;
                for (Frame f = confirmed_; f < end; ++f) {
                    if (!known(s, f)) {
                        hole = f;
                        break;
                    }
                }
                if (hole == kNoFrame) {
                    const Frame gap = digestGap(s);
                    if (front_ >= gap + digestCount * kDigestInterval ||
                        (isEnded && gap < terminal_)) {
                        hole = gap;
                    }
                }
                if (hole != peer.waitingFor) {
                    peer.waitingFor = hole;
                    peer.stallStart = now;
                }
                status.stallMs =
                    hole != kNoFrame && now >= peer.stallStart ? now - peer.stallStart : 0;
                status.waiting = status.stallMs >= sync::kWaitingMs;
                if (now > status.lastHeardMs && now - status.lastHeardMs > sync::kDisconnectMs) {
                    stop_ = sync::StopReason::Disconnected;
                } else if (status.stallMs > sync::kDisconnectMs) {
                    stop_ = sync::StopReason::Stalled;
                }
                if (!active()) {
                    failed_ = static_cast<Byte>(s);
                    return false;
                }
            }
        }
        return true;
    }

    // sender must come from the authenticated mesh and epoch from its envelope.
    // Validate all fields before installing any sample, including repair packets.
    bool receive(Hash epoch, unsigned sender, const Packet& packet, Millis now) noexcept {
        const auto& p = packet.core;
        const auto& c = config_.sync;
        const Frame maxLead =
            (std::max)(Frame(c.delay), sync::kConfirmedLookahead) + kMaxRollback + 1;
        if (!active() || epoch != config_.epoch || !remote(sender) || !validPacket(packet) ||
            p.sender != sender || p.recipient != c.localSeat || p.matchId != c.matchId ||
            p.delay != c.delay || p.humanMask != c.humanMask ||
            p.simulationFrame > front_ + maxLead ||
            (p.simulationFrame < front_ && front_ - p.simulationFrame > maxLead) ||
            (p.ackFrame != kNoFrame && (newest_ == kNoFrame || p.ackFrame > newest_))) {
            return false;
        }
        auto& peer = peers_[sender];
        const bool fresh = p.sequence > peer.heard;
        if (fresh && p.simulationFrame < peer.status.simulationFrame) {
            return false;
        }
        if (p.digestAckFrame != kNoFrame &&
            (p.digestAckFrame >= confirmed_ || p.digestAckFrame > peer.sendDigest ||
             (p.digestAckFrame == peer.sendDigest && p.digestAckFrame != peer.offered))) {
            return false;
        }
        const Frame processed = peer.processedDigest;
        const Frame expected = processed == kNoFrame ? 0 : processed + kDigestInterval;
        if (p.digestFrame != kNoFrame &&
            (p.digestFrame > expected ||
             (peer.pending.frame == p.digestFrame && peer.pending.value != p.digest))) {
            return false;
        }
        const auto count = sync::inputCount(p.newestFrame);
        const Frame first = p.newestFrame + 1 - count;
        const unsigned n = olderCount(p.newestFrame);
        for (unsigned i = 0; i < n; ++i) {
            if (!compatible(sender, first - n + i, packet.older[i])) {
                return false;
            }
        }
        for (unsigned i = 0; i < count; ++i) {
            if (!compatible(sender, first + i, p.inputs[i])) {
                return false;
            }
        }
        if (p.repairFrame != kNoFrame && !compatible(sender, p.repairFrame, p.repair)) {
            return false;
        }
        if (!watchdog(now)) {
            return false;
        }
        if (fresh) {
            peer.heard = p.sequence;
            peer.live |= p.newestFrame >= c.delay;
            peer.nack = packet.nack;
            peer.status.lastHeardMs = now;
            peer.status.simulationFrame = p.simulationFrame;
            peer.status.acknowledged = {p.ackFrame, p.ackMask32};
        }
        if (p.digestAckFrame == peer.sendDigest) {
            peer.sendDigest += kDigestInterval;
        }
        for (unsigned i = 0; i < n; ++i) {
            store(sender, first - n + i, packet.older[i]);
        }
        if (p.repairFrame != kNoFrame) {
            store(sender, p.repairFrame, p.repair);
        }
        for (unsigned i = 0; i < count; ++i) {
            store(sender, first + i, p.inputs[i]);
        }
        compare(sender, {p.digestFrame, p.digest});
        return watchdog(now); // Includes a Desync discovered by compare().
    }

    // --- Driver: Rollback / Replay / Advance Loop ---

    // host.boundary(frame) must identify transitions BEFORE executing them.
    // A transaction may also veto a speculative step with RequireConfirmation
    // before any irreversible work. Never pump the transport from simulate().
    // Set renderNext=false to reconcile/commit without offering a new tick.
    template <class Host, class Supply = std::nullptr_t>
    Result advance(Millis now, Host& host, bool renderNext = true, Supply supply = nullptr) noexcept {
        // The native runner can supply one more local tick between transactions.
        // Untimed drivers and reconcile-only calls retain their single-step API.
        constexpr bool timed = !std::is_same_v<Supply, std::nullptr_t>;
        bool recover = timed && renderNext && hud_.maxRollbackFrames && late(now);
        if (renderNext) {
            if (!hud_.outerTicks++) {
                firstTick_ = now;
            }
            hud_.elapsedMs = now >= firstTick_ ? now - firstTick_ : 0;
        }
        if (!watchdog(now) || !publish(host)) {
            return Result::Stopped;
        }
        if (ended()) {
            return Result::Wait;
        }
        hud_.lastRollbackDepth = 0;
        lastGuardFrame_ = kNoFrame;
        lastGuardConfirm_ = false;
        if (dirty_ != kNoFrame) {
            if (dirty_ < confirmed_ || dirty_ >= cursor_ || front_ - dirty_ > kMaxRollback ||
                !host.restore(dirty_)) {
                return fail(Fault::Snapshot);
            }
            cursor_ = dirty_;
            dirty_ = kNoFrame;
            hud_.lastRollbackDepth = front_ - cursor_;
            if (hud_.lastRollbackDepth > hud_.peakDepth) {
                hud_.peakDepth = hud_.lastRollbackDepth;
            }
            ++hud_.rollbackCount;
        }
        // At most seven corrections, one missed update and one visible update.
        for (Frame work = 0; work <= kMaxRollback + 1; ++work) {
            const bool forward = cursor_ == front_;
            if (forward) {
                if (!renderNext || needsLocalInput()) {
                    return Result::Wait;
                }
                for (unsigned s = 0; s < 4; ++s) {
                    if (remote(s) && backlog(s)) {
                        ++hud_.backlogWaits;
                        return Result::Wait;
                    }
                }
            }
            const Frame f = cursor_;
            ConfirmReason reason = ConfirmReason::None;
            const auto guard = [&] {
                if constexpr (std::is_invocable_v<decltype(&Host::boundary), Host&, Frame,
                                                  ConfirmReason*>) {
                    return host.boundary(f, &reason);
                } else {
                    return host.boundary(f);
                }
            }();
            if (guard == Boundary::Abort) {
                host.invalidate();
                return fail(Fault::Isolation);
            }
            const bool barrier = guard == Boundary::Confirm || f == fence_;
            lastGuardFrame_ = f;
            lastGuardConfirm_ = barrier;
            SeatInputs actual{};
            const bool speculative = f != confirmed_ || !confirmedInputs(f, actual);
            if (speculative && (barrier || f - confirmed_ >= hud_.maxRollbackFrames)) {
                if (renderNext) {
                    ++(barrier || !hud_.maxRollbackFrames ? hud_.confirmWaits : hud_.depthWaits);
                }
                return Result::Wait;
            }
            // A corrected hit can move KO earlier. End silent catch-up
            // before that boundary. Execute it once on a visible, fully
            // confirmed tick while keeping the network high-water mark.
            if ((barrier && !renderNext) || (forward && pace(now, barrier))) {
                if (renderNext) {
                    ++hud_.paceWaits;
                }
                return Result::Wait;
            }
            // Only an open tick can be executed without rendering. Reserve room
            // for the visible tick within the same prediction window. Never use
            // elapsed time to outrun a lagging peer or to skip a pace hold.
            const bool extra = forward && recover && !barrier && leadQ8_ <= 256 &&
                               f + 1 - confirmed_ < hud_.maxRollbackFrames;
            const bool silent = (!forward && !barrier) || extra;
            if ((speculative || silent) && !host.save(f)) {
                return fail(Fault::Snapshot);
            }
            auto& r = records_[f % kSlots];
            r.used = speculative ? resolve(f) : actual;
            r.audio.begin();
            r.local = {}; // A correction replaces the entire checkpoint, including diagnostics.
            const Step step{f, r.used, silent, speculative};
            const auto result = [&] {
                if constexpr (std::is_invocable_v<decltype(&Host::simulate), Host&, const Step&,
                                                  FrameAudio&, Checkpoint&>) {
                    return host.simulate(step, r.audio, r.local);
                } else {
                    // Standalone transport tests provide only the wire total.
                    return host.simulate(step, r.audio, r.local.digest.confirmedFrameDigest);
                }
            }();
            hud_.replays += unsigned(silent && !forward);
            if (result == Simulation::Skipped && !silent && !r.audio.count && !r.audio.overflow) {
                ++hud_.skips;
                return Result::Wait;
            }
            if (r.audio.overflow) {
                return fail(Fault::Audio);
            }
            if (result == Simulation::RequireConfirmation) {
                if ((!speculative && !silent) || !host.restore(f)) {
                    return fail(Fault::Boundary);
                }
                fence_ = f;
                lastGuardFrame_ = f;
                lastGuardConfirm_ = true;
                ++hud_.vetoes;
                return Result::Wait;
            }
            if (result == Simulation::Terminal) {
                if (speculative || silent) {
                    return fail(Fault::Boundary);
                }
                terminal_ = f + 1;
                ledger_.discardFuture(terminal_);
                fence_ = kNoFrame;
                host.invalidate();
            } else if (result != Simulation::Done) {
                return fail(Fault::Replay);
            } else if (barrier) {
                invalidateSlots(host);
                if (fence_ == f) {
                    fence_ = kNoFrame;
                }
            }
            if (speculative && !silent && config_.audioPolicy == AudioPolicy::Hybrid &&
                !ledger_.preview(host, config_.epoch, f, r.audio)) {
                return fail(Fault::Audio);
            }
            ++cursor_;
            if (forward) {
                ++front_;
            }
            if (!publish(host)) {
                return Result::Stopped;
            }
            if (front_ >= sync::kFrameLimit) {
                stop_ = sync::StopReason::FrameLimit;
                return Result::Stopped;
            }
            if (!silent) {
                if (forward) {
                    if (barrier) {
                        ++hud_.confirmedSteps;
                        const auto bucket =
                            guard == Boundary::Confirm ? reason : ConfirmReason::Fence;
                        const auto idx = static_cast<std::size_t>(bucket);
                        if (idx < static_cast<std::size_t>(ConfirmReason::Count)) {
                            ++hud_.confirmReasons[idx];
                        }
                    } else {
                        ++hud_.openSteps;
                    }
                }
                if (timed && forward && !barrier && !ended()) {
                    running_ = true;
                    lastVisible_ = now;
                }
                return Result::Advance;
            }
            if constexpr (timed) {
                if (extra) {
                    ++hud_.catchups;
                    recover = false;
                    credit_ -= 1000;
                    // Consume a prequeued sample first. New samples are appended
                    // only after the hidden tick succeeds, never during replay.
                    if (needsLocalInput() && !supply()) {
                        return fail(Fault::Isolation);
                    }
                }
            }
        }
        return fail(Fault::Replay);
    }
};
} // namespace netplay::rollback
