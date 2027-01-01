#pragma once
// Netplay match lifecycle, rollback runner adapter, telemetry log retention, and D3D9 presentation.
#include "coordinator.h"
#include "../../platform/log.h"
#include <cstdarg>
#include <cstdio>
#include <string>

namespace netplay {

// --- Telemetry Log Retention & Event Writers ---

namespace coordinator_detail {
inline bool telemetryPath(wchar_t (&out)[MAX_PATH], const wchar_t* dir) noexcept {
    constexpr wchar_t kName[] = L"rollback_telemetry.log";
    if (!dir || !*dir) {
        return false;
    }
    size_t len = std::wcslen(dir);
    while (len > 0 && (dir[len - 1] == L'\\' || dir[len - 1] == L'/')) {
        --len;
    }
    if (len == 0 || len + 1 + (sizeof(kName) / sizeof(kName[0])) > MAX_PATH) {
        return false;
    }
    std::wmemcpy(out, dir, len);
    out[len] = L'\\';
    std::wmemcpy(out + len + 1, kName, sizeof(kName) / sizeof(kName[0]));
    return true;
}

inline bool appendTelemetryf(const wchar_t* dir, const char* fmt, ...) noexcept {
    wchar_t path[MAX_PATH]{};
    if (!fmt || !telemetryPath(path, dir)) {
        return false;
    }
    char stackBuf[2048];
    va_list args;
    va_start(args, fmt);
    const int needed = std::vsnprintf(stackBuf, sizeof(stackBuf), fmt, args);
    va_end(args);
    if (needed <= 0) {
        return false;
    }
    const char* payload = stackBuf;
    DWORD bytes = 0u;
    std::string heapBuf;
    if (static_cast<size_t>(needed) < sizeof(stackBuf)) {
        bytes = static_cast<DWORD>(needed);
    } else {
        try {
            heapBuf.resize(static_cast<size_t>(needed) + 1u);
            va_list args2;
            va_start(args2, fmt);
            const int written = std::vsnprintf(heapBuf.data(), heapBuf.size(), fmt, args2);
            va_end(args2);
            if (written <= 0) {
                return false;
            }
            payload = heapBuf.data();
            bytes = static_cast<DWORD>(written);
        } catch (...) {
            return false;
        }
    }
    return mbaa::log::appendBounded(path, payload, bytes, mbaa::log::kTelemetryLogMaxBytes);
}

inline void logMismatch(const wchar_t* dir, sync::Frame frame, unsigned peer, unsigned streak,
                        const rollback::Checkpoint& local, bridge::Hash remote,
                        const rollback::Telemetry& hud) noexcept {
    const auto& d = local.digest;
    const auto& s = local.slots;
    appendTelemetryf(
        dir,
        "{\"event\":\"desync_check\",\"frame\":%u,\"peer\":%u,\"streak\":%u,"
        "\"local\":\"%016llx\",\"remote\":\"%016llx\",\"fighters\":\"%016llx\","
        "\"rng\":\"%016llx\",\"timerCombo\":\"%016llx\",\"customMode\":\"%016llx\","
        "\"g_teamSlotPort\":[%d,%d,%d,%d],\"cpu\":[%d,%d,%d,%d],"
        "\"rb_count\":%u,\"peak_depth\":%u}\n",
        frame, peer, streak, d.confirmedFrameDigest, remote, d.fightersDigest, d.rngDigest,
        d.timerComboDigest, d.customModeDigest, s.port[0], s.port[1], s.port[2], s.port[3],
        s.cpu[0], s.cpu[1], s.cpu[2], s.cpu[3], hud.rollbackCount, hud.peakDepth);
}

inline void logAbortRx(const wchar_t* dir, int seat, unsigned value, uint32_t revision,
                       sync::Frame frame, const rollback::Telemetry& hud) noexcept {
    appendTelemetryf(
        dir,
        "{\"event\":\"abort_rx\",\"seat\":%d,\"value\":%u,\"revision\":%u,\"frame\":%u,"
        "\"rb_count\":%u,\"peak_depth\":%u}\n",
        seat, value, revision, frame, hud.rollbackCount, hud.peakDepth);
}

inline void logBind(const wchar_t* dir, const bridge::MatchSetup& setup, unsigned self,
                    unsigned port, const rollback::MatchBind& bind) noexcept {
    const auto& s = bind.slots;
    const auto plan = bridge::portsFor(setup);
    const auto& p = plan.slotPort;
    const auto& f = bind.first;
    appendTelemetryf(
        dir,
        "{\"event\":\"match_bind\",\"frame\":0,\"mode\":%u,\"self\":%u,\"local_port\":%u,"
        "\"human_mask\":%u,\"plan_ports\":[%d,%d,%d,%d],\"g_teamSlotPort\":[%d,%d,%d,%d],"
        "\"cpu\":[%d,%d,%d,%d],\"first_frame\":[%d,%d,%d,%d],"
        "\"direction\":[%d,%d,%d,%d],\"buttons\":[%u,%u,%u,%u]}\n",
        unsigned(setup.mode), self, port, unsigned(setup.humanMask), p[0], p[1], p[2], p[3],
        s.port[0], s.port[1], s.port[2], s.port[3], s.cpu[0], s.cpu[1], s.cpu[2], s.cpu[3],
        int(f[0]), int(f[1]), int(f[2]), int(f[3]), s.direction[0], s.direction[1],
        s.direction[2], s.direction[3], s.buttons[0], s.buttons[1], s.buttons[2], s.buttons[3]);
}

inline void logSpectatorSummary(const wchar_t* dir, bool owner, const bridge::MatchSetup& setup,
                                uint32_t revision, sync::Frame frames, sync::Frame highest,
                                bool terminal, sync::Frame terminalEnd, bool early,
                                bool localCancel, bool stallExit, bool draining,
                                bridge::Exit why) noexcept {
    appendTelemetryf(
        dir,
        "{\"event\":\"spectator_summary\",\"owner\":%s,\"mode\":%u,\"rev\":%u,\"frames\":%u,"
        "\"highest\":%u,\"terminal\":%s,\"terminal_end\":%u,\"exit\":%u,\"early\":%s,"
        "\"local_cancel\":%s,\"stall_exit\":%s,\"draining\":%s}\n",
        owner ? "true" : "false", unsigned(setup.mode), revision, frames, highest,
        terminal ? "true" : "false", terminalEnd, unsigned(why), early ? "true" : "false",
        localCancel ? "true" : "false", stallExit ? "true" : "false",
        draining ? "true" : "false");
}
} // namespace coordinator_detail

// --- Match Lifecycle, Teardown & Round-Trip Reset ---

inline void Coordinator::expose(bool enabled) {
    std::lock_guard<std::mutex> guard(lock_);
    ++generation_;
    if (enabled) {
        published_ = plan_.setup;
    } else {
        published_.reset();
    }
}

inline void Coordinator::exitVictory() {
    expose(false);
    bridge_.leaveVictory();
}

inline void Coordinator::exitBattleEnd() {
    if (!ownsBattle()) {
        return;
    }
    if (ownsVictory()) {
        exitVictory();
    } else {
        expose(false);
        endSpectatorDrain();
        bridge_.requestExit(bridge::Exit::End);
    }
}

inline void Coordinator::endSpectatorDrain() noexcept {
    if (spec_.draining) {
        spec_.wasDraining = true;
        spec_.draining = false;
    }
    net_.clearSpectatorDrain();
}

inline void Coordinator::beginSpectatorDrain() noexcept {
    started_ = barrier_ = runPending_ = specPendingRun_ = false;
    resultDeadline_ = 0;
    const auto sc = screen();
    if (ownsBattle() && (sc == 1 || sc == 8) && !spec_.exitedEarly &&
        bridge_.reason() == bridge::Exit::None) {
        // Keep an inactivity timeout that refreshes while buffered frames play out,
        // bounded by a 35s overall cap matching the 1,800-frame backlog.
        // Screen 8 gets load grace inside the 35s cap before Screen 1 begins playback.
        spec_.draining = true;
        spec_.drainDeadline = now_ + (sc == 8 ? 15000u : 2500u);
        spec_.drainHardDeadline = now_ + 35000u;
        net_.allowSpectatorDrain(frozen_, wire::matchCaptain(frozen_, session_.room.host));
    }
}

inline void Coordinator::stop(bridge::Exit reason) {
    if (!ownsBattle()) {
        summarize(reason);
    }
    expose(false);
    nativeCss_.close();
    if (ownsBattle()) {
        bridge_.requestExit(reason);
    }
    endSpectatorDrain();
    spec_.captainDrainUntil = 0;
    clearCssPending();
    randomPending_ = runPending_ = teardown_ = specPendingRun_ = specAuthorized_ = false;
    deviceResetPending_.store(false, std::memory_order_release);
    started_ = barrier_ = sentResult_ = ended_ = loaded_ = agreed_ = hasLoadedBarrier_ =
        hasSpecStartBarrier_ = false;
    loadedBarrier_ = {};
    specStartBarrier_ = {};
    resultDeadline_ = 0;
    prepared_ = ack_ = settled_ = delay_ = runSeenMask_ = readyMask_ = 0;
    visibleFault_.store(false, std::memory_order_release);
    {
        std::lock_guard<std::mutex> d3d(d3dLock_);
        retained_.reset();
    }
}

inline void Coordinator::lost(Status reason) {
    if (failing_) {
        return;
    }
    failing_ = true;
    if (menu::inGame(session_.phase) && net_.status().state == State::Connected) {
        session_.recover(reason);
    } else {
        session_.fail(reason);
    }
    failing_ = false;
}

inline uint64_t Coordinator::introProof() const noexcept {
    const auto& intro = plan_.setup.intro;
    return intro.id[0] | (uint64_t(intro.id[1]) << 16) | (uint64_t(intro.subSeed) << 32);
}

inline void Coordinator::beginRoundTrip() noexcept {
    if (summaryPending_) {
        summarize(bridge_.reason() != bridge::Exit::None ? bridge_.reason() : bridge::Exit::End);
    }
    expose(false);
    clearCssPending();
    readyMask_ = 0;
    loaded_ = agreed_ = sampledLocalThisFrame_ = false;
    runtime_.release();
    dismissPending_ = false;
    prepared_ = ack_ = settled_ = delay_ = winner_ = runSeenMask_ = 0;
    randomPending_ = runPending_ = teardown_ = specPendingRun_ = specAuthorized_ = false;
    deviceResetPending_.store(false, std::memory_order_release);
    started_ = barrier_ = sentResult_ = ended_ = hasLoadedBarrier_ = hasSpecStartBarrier_ = false;
    loadedBarrier_ = {};
    specStartBarrier_ = {};
    for (unsigned i = 0; i < 4; ++i) {
        cssPending_[i] = {};
        results_[i] = {};
        pinResults_[i] = 0;
        resourceFrames_[i] = 0;
    }
    resultDeadline_ = 0;
    digest_ = {};
    nextPrepared_ = nextBarrier_ = nextRunRetry_ = loadUntil_ = resourceDeadline_ = nextResources_ =
        nextSettled_ = 0;
    filter_ = {};
    engine_ = {};
    plan_ = {};
    spec_.reset();
    net_.clearSpectatorDrain();
    specExitKeys_ = {};
    specCancelPrev_ = false;
}

inline bool Coordinator::beginBattle(bool fromCss) {
    if (started_ || !barrier_) {
        return false;
    }
    {
        std::lock_guard<std::mutex> d3d(d3dLock_);
        deviceResetPending_.store(
            d3dLost_ && !plan_.spectator &&
                frozen_.rules.syncMode == rollback::SyncMode::Rollback,
            std::memory_order_release);
    }
    specExitKeys_ = {};
    specCancelPrev_ = false;
    auto initRuntime = [&] {
        loadUntil_ = now_ + 30000;
        runtime_.ports = hooks_.runtime;
        runtime_.table = {};
        if (!runtime_.table.loadStock(plan_.setup)) {
            return false;
        }
        runtime_.round = 0;
        runtime_.ext.audio.reset(runtime_.table);
        return true;
    };
    if (plan_.spectator) {
        nextPrepared_ = 0;
        if (!initRuntime()) {
            return false;
        }
        if (!bridge_.begin(image_, plan_.setup, hooks_.battle, false)) {
            runtime_.release();
            return false;
        }
        expose(true);
        started_ = summaryPending_ = true;
        agreed_ = !session_.owner() || frozen_.rules.syncMode == rollback::SyncMode::Delay;
        if (!session_.owner()) {
            auto ack = signal(Signal::Prepared, 0);
            ack.frame = spec_.contiguousEnd();
            net_.sendTo(session_.room.host, ack);
        }
        return session_.launched(session_.ticket);
    }
    const auto c = wire::inputContext(context(), frozen_);
    if (!engine_.reset({c.epoch,
                        {wire::syncMatchId(c.epoch), plan_.self, plan_.setup.humanMask, delay_},
                        rollback::SyncMode::Delay,
                        frozen_.rules.audioPolicy},
                       now_, 30000)) {
        return false;
    }
    if (!initRuntime()) {
        return false;
    }
    engine_.observe({
        this,
        [](void* context, sync::Frame frame, unsigned peer, unsigned streak,
           const rollback::Checkpoint& local, bridge::Hash remote) noexcept {
            const auto& c = *static_cast<Coordinator*>(context);
            coordinator_detail::logMismatch(c.hooks_.modDir, frame, peer, streak, local, remote,
                                            c.engine_.telemetry());
        }});
    for (const auto& link : links_) {
        if (link.stable()) {
            if (const int idx = plan_.seat(link.peer); idx >= 0) {
                engine_.observeRtt(unsigned(idx), link.rtt);
            }
        }
    }
    if (!bridge_.begin(image_, plan_.setup, hooks_.battle, fromCss)) {
        runtime_.release();
        return false;
    }
    expose(true);
    started_ = summaryPending_ = true;
    agreed_ = frozen_.rules.syncMode == rollback::SyncMode::Delay;
    return session_.launched(session_.ticket);
}

inline bool Coordinator::finishResults() {
    if (!ended_ || !sentResult_) {
        return false;
    }
    flushSpectators(true);
    if (!net_.finishMatch(frozen_.revision)) {
        return false;
    }
    const bool serveTail = !plan_.spectator && menu::spectatorCount(session_.room) &&
                           session_.local == wire::matchCaptain(frozen_, session_.room.host) &&
                           spec_.backlogEnd > 0;
    started_ = barrier_ = false;
    resultDeadline_ = 0;
    if (serveTail) {
        spec_.captainDrainUntil = now_ + 35000u;
        net_.allowSpectatorDrain(frozen_, session_.local);
    }
    return !session_.owner() ||
           (session_.ended(session_.ticket) && session_.publish(Status::PostVote));
}

inline bool Coordinator::finishSpectatorResults() {
    if (!session_.owner() && session_.phase == Phase::PostMatchMenu &&
        session_.room.revision == frozen_.revision + 1) {
        net_.finishMatch(frozen_.revision);
        return true; // Idempotent duplicate or post-snapshot Results.
    }
    if (!net_.finishMatch(frozen_.revision)) {
        return false;
    }
    beginSpectatorDrain();
    if (!session_.owner()) {
        return session_.spectatorEnded(session_.ticket);
    }
    return session_.ended(session_.ticket) && session_.publish(Status::PostVote);
}

// --- Spectator Launch & Confirmed Frame Streaming ---

inline void Coordinator::flushSpectatorLaunch(bool sendRun) noexcept {
    if (!session_.owner() || !hasSpecStartBarrier_) {
        return;
    }
    const auto runMsg = sendRun ? signal(Signal::Run, delay_) : wire::MatchSignal{};
    for (const auto& sp : session_.room.spectators) {
        if (!sp.id || sp.id == session_.local) {
            continue;
        }
        auto* out = spec_.trackOutbound(sp.id);
        if (!out || out->launchAck) {
            continue;
        }
        const bool firstRun = sendRun && !out->runAttempted;
        if (!firstRun && now_ < out->launchRetryAt) {
            continue;
        }
        // Re-send Barrier (which flushes pending snapshot/CSS draft first) and Run
        // until the spectator explicitly acknowledges entry via Signal::Prepared.
        // Never throttle the initial Run behind a Barrier-only retry timer.
        const bool okBarrier = net_.sendTo(sp.id, specStartBarrier_);
        const bool okRun = okBarrier && (!sendRun || net_.sendTo(sp.id, runMsg));
        if (sendRun) {
            out->runAttempted = true;
        }
        out->launchRetryAt = now_ + (okRun ? 1000u : 250u);
    }
}

inline void Coordinator::flushSpectators(bool terminal, bool allowDrain) noexcept {
    const bool active =
        started_ || (allowDrain && spec_.captainDrainUntil && now_ < spec_.captainDrainUntil);
    if (!active || plan_.spectator || !menu::spectatorCount(session_.room) ||
        session_.local != wire::matchCaptain(frozen_, session_.room.host)) {
        return;
    }
    const sync::Frame avail = allowDrain ? spec_.backlogEnd : engine_.confirmedEnd();
    if (!allowDrain) {
        // Maintain a dedicated 30-second confirmed-input backlog while spectators exist.
        while (spec_.backlogEnd < avail) {
            sync::SeatInputs inputs{};
            if (!engine_.confirmedInputs(spec_.backlogEnd, inputs)) {
                spec_.backlogEnd = avail;
                break;
            }
            spec_.recordConfirmed(spec_.backlogEnd, inputs);
        }
    }
    for (const auto& sp : session_.room.spectators) {
        if (!sp.id || sp.id == session_.local) {
            continue;
        }
        auto* out = spec_.trackOutbound(sp.id);
        if (!out || !out->ready || out->abandoned ||
            ((!terminal || allowDrain) && now_ < out->retryAt)) {
            continue;
        }
        if (avail > out->next && avail - out->next > SpectatorStream::kBacklog) {
            out->abandoned = true;
            continue; // Spectator fell past the 30s backlog; stop retrying without affecting fighters.
        }
        if (!terminal && (avail <= out->next || avail - out->next < 8u)) {
            continue;
        }
        const auto sendBatch = [&](sync::Frame base, unsigned count, bool isTerminal) noexcept {
            auto msg = wire::make<wire::SpectatorFrame>(context());
            msg.revision = frozen_.revision;
            msg.baseFrame = base;
            unsigned packed = 0;
            while (packed < count) {
                sync::SeatInputs inputs{};
                if (!spec_.lookupBacklog(base + packed, inputs)) {
                    break;
                }
                for (unsigned s = 0; s < 4; ++s) {
                    msg.inputs[packed][s] = inputs[s].bits;
                }
                ++packed;
            }
            if (!packed) {
                return 0u;
            }
            const bool markTerminal = isTerminal && packed == count;
            msg.count = uint8_t(packed);
            msg.flags = markTerminal ? wire::kSpectatorTerminal : 0u;
            msg.winner = markTerminal ? int16_t(winner_ <= 2u ? winner_ : 2u) : int16_t{-1};
            if (!net_.sendTo(sp.id, msg)) {
                out->retryAt = now_ + 250u;
                return 0u;
            }
            if (markTerminal) {
                out->terminalSent = true;
            }
            return packed;
        };
        if (terminal && avail == out->next) {
            if (!out->terminalSent && avail > 0) {
                sendBatch(avail - 1u, 1u, true);
            }
            continue;
        }
        constexpr unsigned kMaxBatchesPerTick = 4u;
        for (unsigned batches = 0; out->next < avail && batches < kMaxBatchesPerTick; ++batches) {
            const unsigned chunk =
                (std::min)(unsigned(wire::kSpectatorBatch), unsigned(avail - out->next));
            const bool isLast = terminal && (out->next + chunk == avail);
            const unsigned sent = sendBatch(out->next, chunk, isLast);
            if (!sent) {
                break;
            }
            out->next += sent;
        }
    }
}

// --- Launch Barrier & Resource Pin Negotiation ---

inline bool Coordinator::retryRun() {
    if (!session_.owner() || (!plan_.spectator && !runSeenMask_) ||
        runSeenMask_ == plan_.setup.humanMask || now_ < nextRunRetry_) {
        return true;
    }
    bool transient = false;
    if (!sendToPlanPeers(signal(Signal::Run, delay_), runSeenMask_, &transient)) {
        return false;
    }
    nextRunRetry_ = now_ + (transient ? 250u : 500u);
    return true;
}

inline bool Coordinator::advanceHostBarrier(uint8_t selfMask) {
    const auto mask = plan_.setup.humanMask;
    if (!barrier_ && prepared_ == mask) {
        ack_ = selfMask;
        barrier_ = true;
        nextBarrier_ = 0;
        specStartBarrier_ = wire::make<wire::MatchStartBarrier>(context());
        specStartBarrier_.room = frozen_;
        specStartBarrier_.syncMode = frozen_.rules.syncMode;
        specStartBarrier_.audioPolicy = frozen_.rules.audioPolicy;
        specStartBarrier_.delayFrames = delay_;
        hasSpecStartBarrier_ = true;
    }
    if (barrier_ && ack_ != mask) {
        flushSpectatorLaunch(false);
        if (now_ >= nextBarrier_) {
            bool transient = false;
            if (!sendToPlanPeers(specStartBarrier_, ack_, &transient)) {
                return false;
            }
            nextBarrier_ = now_ + (transient ? 250u : 500u);
        }
    }
    if (barrier_ && ack_ == mask) {
        runSeenMask_ = selfMask;
        nextRunRetry_ = 0;
        flushSpectatorLaunch(true);
        return retryRun() && run();
    }
    return true;
}

inline bool Coordinator::launch() {
    if (runPending_) {
        flushSpectatorLaunch(true);
        return retryRun();
    }
    if (plan_.spectator) {
        if (ownsBattle()) {
            if (ownsVictory() || bridge_.reason() == bridge::Exit::None) {
                exitBattleEnd();
            }
            return true; // Wait for previous spectator battle/victory to tear down to Screen 25.
        }
        if (screen() != 25) {
            return false;
        }
        if (!session_.owner()) {
            if (specPendingRun_) {
                specPendingRun_ = false;
                return beginBattle(false);
            }
            return true; // Guest spectator waits on Screen 25 for Barrier + Run.
        }
        if (!net_.fightersVerified(frozen_)) {
            return true;
        }
        if (!specAuthorized_) {
            if (!hooks_.battle.authorized ||
                !hooks_.battle.authorized(hooks_.battle.context, plan_.setup)) {
                return false;
            }
            specAuthorized_ = true;
        }
        return advanceHostBarrier(0);
    }
    if (menu::transportStatus(session_.room) != Status::None) {
        return true;
    }
    if (ownsNativeCss() ? !nativeCss_.ready() || screen() != 20 : screen() != 25) {
        return false;
    }
    const auto mask = plan_.setup.humanMask;
    const auto self = sync::seatBit(plan_.self);
    if (!(prepared_ & self)) {
        if (!net_.fightersVerified(frozen_)) {
            return true;
        }
        sync::DelayEstimator estimate{};
        unsigned worst = 0;
        for (const auto& link : links_) {
            if (link.stable()) {
                if (const int idx = plan_.seat(link.peer); idx >= 0) {
                    const unsigned effective = link.rtt + (std::min)(link.jitter, 100u);
                    estimate.observe(unsigned(idx), effective);
                    worst = (std::max)(worst, effective);
                }
            }
        }
        if ((estimate.sampledMask | self) != mask) {
            return true;
        }
        if (!hooks_.battle.authorized ||
            !hooks_.battle.authorized(hooks_.battle.context, plan_.setup)) {
            return false;
        }
        auto proposed = frozen_.rules.delayFrames;
        if (proposed == wire::kAutoDelay) {
            if (frozen_.rules.syncMode == rollback::SyncMode::Rollback) {
                // Confirmed intro and Delay fallback need one frame in flight between peers.
                proposed = mask == self
                               ? 0
                               : uint8_t((std::max)(1u, unsigned(rollback::lowDelay(worst))));
            } else {
                proposed = uint8_t((std::min)(4u, estimate.autoDelay(mask)));
            }
        }
        delay_ = (std::max)(delay_, proposed);
        prepared_ |= self;
    }
    if (!session_.owner()) {
        if (barrier_ || now_ < nextPrepared_) {
            return true;
        }
        nextPrepared_ = now_ + 1000;
        auto msg = signal(Signal::Prepared, delay_);
        msg.digest = introProof();
        if (!net_.sendTo(session_.room.host, msg)) {
            if (transientFailure()) {
                nextPrepared_ = now_ + 250;
                return true;
            }
            return false;
        }
        return true;
    }
    return advanceHostBarrier(self);
}

inline bool Coordinator::agreeResources(const wire::MatchStartBarrier& barrier) noexcept {
    if (barrier.firstFrame != engine_.nextNativeFrame() ||
        (barrier.syncMode == rollback::SyncMode::Rollback &&
         (!barrier.audioDigest || runtime_.reason))) {
        return false;
    }
    if (!engine_.agreeMode(barrier.syncMode)) {
        return false;
    }
    runtime_.active = barrier.syncMode == rollback::SyncMode::Rollback;
    mbaa::diagnostics::rollback = runtime_.active;
    if (!runtime_.active) {
        runtime_.ring.release();
        if (!runtime_.reason) {
            runtime_.reason = "peer_resources_unavailable";
        }
    }
    agreed_ = true;
    return true;
}

inline bool Coordinator::negotiateResources() {
    auto makeLoadedBarrier = [&](sync::Frame firstFrame, uint64_t audioDigest) noexcept {
        auto msg = wire::make<wire::MatchStartBarrier>(context());
        msg.room = frozen_;
        msg.delayFrames = delay_;
        msg.syncMode = rollback::SyncMode::Rollback;
        msg.audioPolicy = frozen_.rules.audioPolicy;
        msg.firstFrame = firstFrame;
        msg.loaded = 1;
        msg.audioDigest = audioDigest;
        return msg;
    };
    if (plan_.spectator) {
        if (!session_.owner() || frozen_.rules.syncMode == rollback::SyncMode::Delay ||
            hasLoadedBarrier_ || readyMask_ != plan_.setup.humanMask) {
            return true;
        }
        unsigned lead = 0;
        while (lead < 4 && !(plan_.setup.humanMask & sync::seatBit(lead))) {
            ++lead;
        }
        if (lead >= 4) {
            return false;
        }
        auto msg = makeLoadedBarrier(resourceFrames_[lead], pinResults_[lead]);
        if (!wire::agreeAudio(msg, plan_.setup.humanMask, pinResults_, resourceFrames_)) {
            return false;
        }
        loadedBarrier_ = msg;
        hasLoadedBarrier_ = true;
        agreed_ = true;
        return sendToPlanPeers(msg, 0);
    }
    if (!loaded_ || agreed_) {
        return true;
    }
    if (resourceDeadline_ && now_ >= resourceDeadline_) {
        if (!runtime_.reason) {
            runtime_.reason = "resource_agreement_timeout";
        }
        return false;
    }
    if (!session_.owner()) {
        if (now_ >= nextResources_) {
            auto msg = signal(Signal::Resources);
            msg.digest = !runtime_.reason; // MCN1 1.3 readiness bit. Clip hashes stay local.
            msg.frame = engine_.nextNativeFrame();
            if (!net_.sendTo(session_.room.host, msg)) {
                if (transientFailure()) {
                    nextResources_ = now_ + 250;
                    return true;
                }
                return false;
            }
            readyMask_ = sync::seatBit(plan_.self);
            nextResources_ = now_ + 1000;
        }
        return true;
    }
    if (readyMask_ != plan_.setup.humanMask) {
        return true;
    }
    auto msg = makeLoadedBarrier(engine_.nextNativeFrame(), pinResults_[plan_.self]);
    if (!wire::agreeAudio(msg, plan_.setup.humanMask, pinResults_, resourceFrames_)) {
        runtime_.reason = "resource_frame_mismatch";
        return false;
    }
    if (!agreeResources(msg)) {
        return false;
    }
    loadedBarrier_ = msg;
    hasLoadedBarrier_ = true;
    if (plan_.setup.humanMask != sync::seatBit(plan_.self)) {
        unsigned worstRtt = 0;
        for (const auto& link : links_) {
            if (link.stable()) {
                if (const int idx = plan_.seat(link.peer);
                    idx >= 0 && unsigned(idx) != plan_.self) {
                    worstRtt = (std::max)(worstRtt, link.rtt);
                }
            }
        }
        engine_.delayAdvanceUntil(now_ + (std::min)(worstRtt / 2u, 120u));
    }
    return sendToPlanPeers(msg, 0);
}

// --- Per-Frame Input Sampling, Bundling & Network Step ---

inline bool Coordinator::sampleLocalInput(bool confirmedOnly) noexcept {
    if (ended_ || screen() != 1 || !engine_.needsLocalInput(confirmedOnly)) {
        return true;
    }
    // Physical devices are polled once per outer frame. A second logic tick
    // sees the same held levels, with a fresh TagFilter tick (no repeated tap).
    if (!sampledLocalThisFrame_) {
        rawThisFrame_ = hooks_.sample ? hooks_.sample(hooks_.battle.context, port_)
                                     : sync::CanonicalInput{};
    }
    auto sample = rawThisFrame_;
    if (plan_.setup.mode == bridge::Mode::Tag) {
        sample =
            filter_.sample(sample, hooks_.binding,
                           hooks_.binding == sync::TagBinding::DownDownD &&
                               hooks_.heatAvailable && hooks_.heatAvailable(plan_.self / 2));
    }
    // Battle never consumes Start/FN/MenuOther/session bits; clear them after
    // TagFilter so holding those keys cannot trigger spurious rollbacks.
    constexpr uint32_t kBattleUnusedBits =
        sync::Start | sync::PauseRequest | sync::RematchVote | sync::FN1 | sync::FN2 |
        sync::MenuOther;
    sample = sync::canonicalize(sample.bits & ~kBattleUnusedBits);
    if (!engine_.submitLocal(sample, confirmedOnly)) {
        return false;
    }
    sampledLocalThisFrame_ = true;
    return true;
}

inline bool Coordinator::sendInputBundles() {
    const auto next = engine_.targetEnd();
    if (!delay_ && !next && engine_.needsLocalInput()) {
        return true;
    }
    const auto inputCtx = wire::inputContext(context(), frozen_);
    const auto mode = frozen_.rules.mode;
    for (unsigned i = 0; i < 4; ++i) {
        if (engine_.peerStatus(i)) {
            rollback::Packet packet{};
            wire::InputBundle msg{};
            uint8_t buffer[rollback::kPacketBytes]{};
            if (!engine_.buildPacket(i, packet)) {
                return false;
            }
            const auto size = rollback::encode(packet, buffer, sizeof(buffer));
            if (!wire::wrapInput(inputCtx, mode, buffer, size, msg)) {
                return false;
            }
            wire::swapLeads(frozen_, msg);
            // NoDelay may drop a send. The next bundle carries the redundant window.
            net_.sendTo(plan_.peers[i], msg);
        }
    }
    return true;
}

inline void Coordinator::requestSpectatorFrames(bool draining) noexcept {
    if (spec_.exitedEarly || now_ < nextPrepared_) {
        return;
    }
    const sync::Frame need = spec_.contiguousEnd();
    const sync::Frame buffered = need > spec_.nextRead ? need - spec_.nextRead : 0u;
    const bool missingStart =
        !spec_.primed &&
        (need == 0 || (!spec_.terminal && buffered < SpectatorStream::kMinBuffer));
    const bool starved =
        spec_.primed && spec_.stallSince != 0 && now_ - spec_.stallSince >= 1000u &&
        (!spec_.terminal || spec_.nextRead < spec_.terminalEnd);
    const sync::Frame freeSlots =
        spec_.nextRead + SpectatorStream::kCap > need
            ? spec_.nextRead + SpectatorStream::kCap - need
            : 0u;
    const sync::Frame neededRoom =
        (spec_.terminal && need < spec_.terminalEnd &&
         spec_.terminalEnd - need < wire::kSpectatorBatch)
            ? (spec_.terminalEnd - need)
            : sync::Frame(wire::kSpectatorBatch);
    const bool hasGap =
        freeSlots >= neededRoom &&
        ((spec_.highest != sync::kNoFrame && need <= spec_.highest) ||
         (spec_.terminal && need < spec_.terminalEnd) || (draining && !spec_.terminal));
    if (!missingStart && !starved && !hasGap) {
        return;
    }
    if (!draining) {
        const bool startExpired = missingStart && loadUntil_ && now_ >= loadUntil_;
        const bool stallExpired = starved && now_ - spec_.stallSince >= 30000u;
        if ((startExpired || stallExpired) && ownsBattle() && screen() == 1) {
            // Stream never started or remained starved past the 30s backlog window;
            // leave playback cleanly back to Screen 25 without disrupting fighters.
            spec_.exitedEarly = true;
            spec_.stallExit = true;
            bridge_.requestExit(bridge::Exit::Abort);
            return;
        }
    }
    const Id cap = wire::matchCaptain(frozen_, session_.room.host);
    if (cap && cap != session_.local) {
        auto readyMsg = wire::make<wire::MatchSignal>(context());
        readyMsg.revision = frozen_.revision;
        readyMsg.serial = frozen_.serial;
        readyMsg.action = Signal::Prepared;
        readyMsg.value = 0;
        readyMsg.frame = need;
        nextPrepared_ = now_ + (net_.sendTo(cap, readyMsg) ? 500u : 250u);
    }
}

inline void Coordinator::tickSpectatorDrain() noexcept {
    if (plan_.spectator) {
        if (!spec_.draining || spec_.exitedEarly) {
            return;
        }
        if (screen() == 8 && bridge_.reason() == bridge::Exit::None) {
            const bool expired = (spec_.drainDeadline && now_ >= spec_.drainDeadline) ||
                                 (spec_.drainHardDeadline && now_ >= spec_.drainHardDeadline);
            if (expired) {
                endSpectatorDrain();
                bridge_.requestExit(bridge::Exit::End);
                return;
            }
        }
        requestSpectatorFrames(true);
        return;
    }
    if (spec_.captainDrainUntil) {
        if (now_ >= spec_.captainDrainUntil) {
            spec_.captainDrainUntil = 0;
            net_.clearSpectatorDrain();
        } else {
            flushSpectators(true, true);
        }
    }
}

inline bool Coordinator::networkFrame() {
    if (!started_) {
        return true;
    }
    if (plan_.spectator) {
        requestSpectatorFrames(false);
        if (session_.owner()) {
            runSeenMask_ |= settled_;
            if (spec_.highest != sync::kNoFrame && spec_.highest >= sync::Frame(delay_)) {
                runSeenMask_ = plan_.setup.humanMask;
            }
            flushSpectatorLaunch(true);
            if (!retryRun() || !negotiateResources()) {
                return false;
            }
            if (settled_ == plan_.setup.humanMask) {
                unsigned lead = 0;
                while (lead < 4 && !plan_.peers[lead]) {
                    ++lead;
                }
                if (lead >= 4) {
                    return false;
                }
                const auto& ref = results_[lead];
                for (unsigned i = lead + 1; i < 4; ++i) {
                    if (plan_.peers[i]) {
                        const auto& result = results_[i];
                        if (result.frame != ref.frame || result.winner != ref.winner ||
                            result.digest != ref.digest) {
                            lost(Status::Desync);
                            return true;
                        }
                    }
                }
                if (ref.frame > 0 && ref.frame <= sync::kFrameLimit && !spec_.terminal) {
                    spec_.terminal = true;
                    spec_.terminalEnd = ref.frame;
                }
                auto resMsg = signal(Signal::Results);
                resMsg.frame = ref.frame;
                return broadcast(resMsg) && finishSpectatorResults();
            }
        }
        return true;
    }
    if (!retryRun()) {
        return false;
    }
    if (!negotiateResources()) {
        return false;
    }
    if (engine_.stopReason() != sync::StopReason::None) {
        return false;
    }
    if (!sampleLocalInput()) {
        return false;
    }
    const auto next = engine_.targetEnd();
    if (!sendInputBundles()) {
        return false;
    }
    flushSpectatorLaunch(true);
    flushSpectators(ended_);
    if (ended_ && engine_.terminalDigestsComplete()) {
        const auto local = plan_.self;
        if (!sentResult_) {
            results_[local] = {next, winner_, digest_.confirmedFrameDigest};
            settled_ |= sync::seatBit(local);
        }
        if (!session_.owner()) {
            if (now_ >= nextSettled_) {
                auto msg = signal(Signal::Settled, results_[local].winner);
                msg.frame = results_[local].frame;
                msg.digest = results_[local].digest;
                if (!net_.sendTo(session_.room.host, msg)) {
                    if (transientFailure()) {
                        nextSettled_ = now_ + 250;
                        return (!resultDeadline_ || now_ < resultDeadline_) &&
                               engine_.watchdog(now_);
                    }
                    return false;
                }
                sentResult_ = true;
                nextSettled_ = now_ + 1000;
            }
        } else {
            sentResult_ = true;
        }
    }
    if (session_.owner() && sentResult_ && settled_ == plan_.setup.humanMask) {
        for (unsigned i = 0; i < 4; ++i) {
            if (plan_.peers[i]) {
                const auto& result = results_[i];
                if (result.frame != next || result.winner != winner_ ||
                    result.digest != digest_.confirmedFrameDigest) {
                    lost(Status::Desync);
                    return true;
                }
            }
        }
        flushSpectators(true);
        auto resMsg = signal(Signal::Results);
        resMsg.frame = next;
        return broadcast(resMsg) && finishResults();
    }
    return (!resultDeadline_ || now_ < resultDeadline_) && engine_.watchdog(now_);
}

inline void Coordinator::summarize(bridge::Exit why) noexcept {
    if (!summaryPending_) {
        return;
    }
    summaryPending_ = false;
    if (plan_.spectator) {
        coordinator_detail::logSpectatorSummary(
            hooks_.modDir, session_.owner(), plan_.setup, frozen_.revision, spec_.nextRead,
            spec_.highest, spec_.terminal, spec_.terminalEnd, spec_.exitedEarly,
            spec_.localCancelExit, spec_.stallExit, spec_.draining || spec_.wasDraining, why);
        if (hooks_.runtime.clear) {
            hooks_.runtime.clear();
        }
        runtime_.release();
        return;
    }
    if (engine_.matchBind().observed) {
        coordinator_detail::logBind(hooks_.modDir, plan_.setup, plan_.self, port_,
                                    engine_.matchBind());
    }
    if (hooks_.runtime.exit) {
        hooks_.runtime.exit(engine_, runtime_.reason, why);
    }
    runtime_.release();
}

inline void Coordinator::finishNative() {
    if (!ownsBattle() || bridge_.inStep() || screen() == 1 || screen() == 8) {
        return;
    }
    if (bridge_.reason() == bridge::Exit::None) {
        bridge_.requestExit(bridge::Exit::Abort);
    }
    if (spec_.draining) {
        endSpectatorDrain();
    }
    const bool ok = bridge_.reason() == bridge::Exit::End;
    if (ok && started_ && !ended_) {
        ended_ = true;
        resultDeadline_ = now_ + 10000u; // Dedicated 10s result settlement deadline.
    }
    if (screen() == 5) {
        // Keep published_ exposed while Screen 5 (CWinDemo) renders the winning fighter's
        // portrait, name banner, voice and victory script (e.g. Black G666 / G-Akiha).
        if (!ok || session_.phase == Phase::SyncingCss ||
            session_.phase == Phase::LaunchingMatch || session_.phase == Phase::InLobby) {
            exitVictory();
        }
        return;
    }
    expose(false);
    summarize(bridge_.reason());
    if (!bridge_.finish()) {
        return;
    }
    if (hooks_.runtime.clear) {
        hooks_.runtime.clear();
    }
    {
        std::lock_guard<std::mutex> d3d(d3dLock_);
        retained_.reset();
    }
    if (!ok && started_ && !(plan_.spectator && spec_.exitedEarly)) {
        lost();
    }
}

// --- Native Battle Gate, Runner Adapter & Scene Tick ---

inline int Coordinator::onBattleInputGate() {
    if (!ownsBattle()) {
        return reinterpret_cast<int(__cdecl*)()>(image_.data + 0x08A3D0)();
    }
    bridge::ConfirmedInput input{};
    if ((!started_ && !(plan_.spectator && spec_.draining)) ||
        bridge_.reason() != bridge::Exit::None) {
        input.decision = bridge::SyncDecision::Abort;
    } else if (requested_) {
        input.decision = bridge::SyncDecision::Advance;
        input.frame = requested_->frame;
        for (unsigned i = 0; i < 4; ++i) {
            input.seats[i] = coordinator_detail::unpack(requested_->inputs[i]);
        }
    }
    const auto gate = bridge_.gate(input);
    if (gate == bridge::Gate::Exit) {
        expose(false);
    }
    if (gate == bridge::Gate::Advance && rollback::Transaction::current) {
        rollback::Transaction::current->hit(rollback::selftest::Probe::Gate);
    }
    return gate == bridge::Gate::Advance;
}

inline void Coordinator::nativeScene(void* self, bool silent) {
    if (hooks_.scene) {
        hooks_.scene(self);
    } else {
        reinterpret_cast<void(__thiscall*)(void*)>(image_.data +
                                                   (silent ? 0x07A650 : 0x07A5E0))(self);
    }
}

struct Coordinator::Runner {
    Coordinator& owner;
    void* scene;
    bool visible{};
    mutable bool generationOpen_{};
    bool cpuResourcesStable() const noexcept {
        const auto& rt = owner.runtime_;
        return rt.ports.cpuStable
                   ? rt.ports.cpuStable()
                   : owner.deviceResetPending_.load(std::memory_order_acquire);
    }
    rollback::Boundary boundary(sync::Frame, rollback::ConfirmReason* why = nullptr) const noexcept {
        generationOpen_ = false;
        const auto& rt = owner.runtime_;
        if (!rt.active) {
            return rollback::confirm(why, rollback::ConfirmReason::Inactive);
        }
        if (scene != rt.pin.scene) {
            return rollback::Boundary::Abort;
        }
        if (!rt.ports.stable()) {
            return cpuResourcesStable()
                       ? rollback::confirm(why, rollback::ConfirmReason::Inactive)
                       : rollback::Boundary::Abort;
        }
        const auto current = bridge::readWord(rt.pin.image.data + 0x1bc324);
        if (current != rt.round) {
            return rollback::confirm(why, rollback::ConfirmReason::RoundChange);
        }
        const auto gate = rollback::generationBoundary(rt.pin, why);
        if (gate != rollback::Boundary::Open) {
            return gate;
        }
        generationOpen_ = true;
        return rollback::tickBoundary(rt.pin, why);
    }
    void invalidate() noexcept {
        owner.runtime_.ring.invalidate();
    }
    void invalidateSlots() noexcept {
        auto& rt = owner.runtime_;
        if (rollback::generationBoundary(rt.pin) != rollback::Boundary::Open) {
            rt.ring.invalidate();
        } else {
            rt.ring.invalidateSlots();
        }
    }
    bool failReason(const char* why) noexcept {
        auto& rt = owner.runtime_;
        if (!rt.reason) {
            rt.reason = why;
        }
        return false;
    }
    bool save(sync::Frame frame) noexcept {
        auto& rt = owner.runtime_;
        if (!rt.ext.history.transfer(owner.bridge_, false)) {
            return failReason("snapshot:history_save");
        }
        if (!rt.ports.transfer(rt.ext, false)) {
            return failReason("snapshot:ports_save");
        }
        if (!rt.ring.save(rt.pin, frame, rt.ext, true)) {
            return failReason(rt.ring.lastReject());
        }
        return true;
    }
    bool restore(sync::Frame frame) noexcept {
        auto& rt = owner.runtime_;
        if (scene != rt.pin.scene || !(rt.ports.stable() || cpuResourcesStable())) {
            return failReason("snapshot:scene_unstable");
        }
        if (!rt.ring.restore(rt.pin, frame, rt.ext)) {
            return failReason(rt.ring.lastReject());
        }
        if (!rt.ports.transfer(rt.ext, true)) {
            return failReason("snapshot:ports_restore");
        }
        if (!rt.ext.history.transfer(owner.bridge_, true)) {
            return failReason("snapshot:history_restore");
        }
        return true;
    }
    bool emit(uint64_t, sync::Frame, const rollback::Cue& cue) noexcept {
        return !owner.runtime_.ports.play || owner.runtime_.enqueue(cue);
    }
    void checkRound(sync::Frame frame) noexcept {
        auto& rt = owner.runtime_;
        const auto current = bridge::readWord(owner.image_.data + 0x1BC324);
        if (rt.round != current) {
            rt.round = current;
            ++rt.pin.roundGeneration;
            rt.ring.invalidate();
            rt.ext.audio.reset(rt.table, frame);
        }
    }
    void hold() noexcept {
        auto& rt = owner.runtime_;
        if (!owner.started_ || owner.bridge_.reason() != bridge::Exit::None ||
            !owner.image_.data[bridge::detail::pulse]) {
            return owner.nativeScene(scene);
        }
        const auto f = owner.engine_.nextNativeFrame();
        checkRound(f);
        rollback::FrameAudio audio{};
        rollback::StepScope scope(owner.image_, audio, rt.ext.audio, rt.table, f, false, false);
        if (!scope.valid()) {
            owner.bridge_.requestExit(bridge::Exit::Isolation);
            return;
        }
        owner.nativeScene(scene);
        scope.holdRequests();
    }
    rollback::Simulation simulate(const rollback::Step& step, rollback::FrameAudio& audio,
                                  rollback::Checkpoint& local) noexcept {
        using rollback::Simulation;
        auto& rt = owner.runtime_;
        auto& bridge = owner.bridge_;
        const auto run = [&] {
            visible |= !step.silent;
            owner.requested_ = &step;
            owner.nativeScene(scene, step.silent);
            owner.requested_ = nullptr;
            if (!bridge.inStep()) {
                return bridge.reason() == bridge::Exit::None ? Simulation::Skipped
                                                             : Simulation::Failure;
            }
            const auto& hooks = owner.hooks_;
            const auto state = hooks.snapshot ? hooks.snapshot(hooks.battle.context)
                                              : bridge::CustomModeSnapshot{};
            if (!bridge.completeFrame(state, owner.digest_)) {
                return Simulation::Failure;
            }
            local = {owner.digest_, bridge.slotSample()};
            return bridge.reason() == bridge::Exit::End ? Simulation::Terminal : Simulation::Done;
        };
        checkRound(step.frame);
        if (!rt.active || !generationOpen_) {
            if (step.speculative || step.silent) {
                return Simulation::Failure;
            }
            rollback::StepScope scope(owner.image_, audio, rt.ext.audio, rt.table, step.frame,
                                      false, false);
            if (!scope.valid()) {
                return Simulation::Failure;
            }
            const auto result = run();
            if (result == Simulation::Skipped) {
                scope.holdRequests();
            } else if (result == Simulation::Done || result == Simulation::Terminal) {
                const auto call = rt.ports.round ? rt.ports.round(bridge::Word(rt.pin.resources))
                                                 : rollback::RoundCall{};
                if (!scope.finish(call)) {
                    return Simulation::Failure;
                }
            }
            return result;
        }
        rollback::selftest::Trace trace{};
        return rt.execute(step, audio, trace, run);
    }
};

inline void Coordinator::onBattleSceneTick(void* self) {
    if (plan_.spectator) {
        if ((started_ || spec_.draining) && !spec_.exitedEarly && screen() == 1) {
            // Never read expui::sample(port_, false): manager+0x518 (0x3D8940) overlaps
            // BattleBridge's injected fighter MenuCancel (battle B), which kicked spectators
            // the instant player 1 pressed B. Read isolated local hardware instead.
            bool focused = false;
            bool cancelHeld = false;
            if (hooks_.spectatorCancel) {
                cancelHeld = hooks_.spectatorCancel(hooks_.battle.context, port_, &focused);
            } else if (hooks_.sample) {
                focused = true;
                cancelHeld =
                    (hooks_.sample(hooks_.battle.context, port_).bits & sync::MenuCancel) != 0;
            }
            const uint32_t held = cancelHeld ? expui::Cancel : 0u;
            const uint32_t edge = (cancelHeld && !specCancelPrev_) ? expui::Cancel : 0u;
            specCancelPrev_ = focused && cancelHeld;
            const auto in = specExitKeys_.accept({edge, held, port_, focused}, now_);
            if (in.focused && (in.edge & expui::Cancel)) {
                spec_.exitedEarly = true;
                spec_.localCancelExit = true;
                endSpectatorDrain();
                bridge_.requestExit(bridge::Exit::Abort);
            }
        }
        if (spec_.draining && bridge_.reason() == bridge::Exit::None) {
            if (screen() == 1 && spec_.drainDeadline > now_ + 2500u) {
                spec_.drainDeadline = now_ + 2500u;
            }
            const bool phaseMoved =
                session_.phase != Phase::PostMatchMenu && session_.phase != Phase::InMatch;
            const bool done = (spec_.terminal && spec_.nextRead >= spec_.terminalEnd) ||
                              now_ >= spec_.drainDeadline ||
                              (spec_.drainHardDeadline && now_ >= spec_.drainHardDeadline) ||
                              phaseMoved;
            if (done) {
                endSpectatorDrain();
                bridge_.requestExit(bridge::Exit::End);
            }
        }
        auto syncSpecAudioRound = [&](sync::Frame frame) noexcept {
            const auto current = bridge::readWord(image_.data + 0x1BC324);
            if (runtime_.round != current) {
                runtime_.round = current;
                runtime_.ext.audio.reset(runtime_.table, frame);
            }
        };
        bool stepped = false;
        if ((started_ || spec_.draining) && !spec_.exitedEarly &&
            bridge_.reason() == bridge::Exit::None) {
            sync::Frame f{};
            sync::SeatInputs inputs{};
            if (spec_.peek(f, inputs)) {
                spec_.stallSince = 0;
                syncSpecAudioRound(f);
                {
                    rollback::FrameAudio audio{};
                    rollback::StepScope scope(image_, audio, runtime_.ext.audio, runtime_.table, f,
                                              false, false);
                    if (!scope.valid()) {
                        bridge_.requestExit(bridge::Exit::Isolation);
                    } else {
                        rollback::Step step{f, inputs, false, false};
                        requested_ = &step;
                        nativeScene(self, false);
                        requested_ = nullptr;
                        stepped = true;
                        if (bridge_.inStep()) {
                            const auto state = hooks_.snapshot
                                                   ? hooks_.snapshot(hooks_.battle.context)
                                                   : bridge::CustomModeSnapshot{};
                            const auto call =
                                runtime_.ports.round
                                    ? runtime_.ports.round(frozen_.revision ? frozen_.revision : 1u)
                                    : rollback::RoundCall{};
                            if (!bridge_.completeFrame(state, digest_) || !scope.finish(call)) {
                                bridge_.requestExit(bridge::Exit::Abort);
                            } else {
                                for (unsigned ci = 0; ci < audio.count; ++ci) {
                                    runtime_.enqueue(audio.events[ci]);
                                }
                                spec_.consume();
                                if (spec_.draining) {
                                    spec_.drainDeadline = now_ + 2500u;
                                }
                            }
                        } else {
                            scope.holdRequests();
                        }
                    }
                }
                runtime_.drain();
            } else if (spec_.primed && screen() == 1 &&
                       (!spec_.terminal || spec_.nextRead < spec_.terminalEnd)) {
                if (!spec_.stallSince) {
                    spec_.stallSince = now_;
                }
            }
        }
        if (!stepped && screen() == 1) {
            if ((started_ || spec_.draining) && !spec_.exitedEarly &&
                bridge_.reason() == bridge::Exit::None && image_.data[bridge::detail::pulse]) {
                const auto f = spec_.nextRead;
                syncSpecAudioRound(f);
                rollback::FrameAudio audio{};
                rollback::StepScope scope(image_, audio, runtime_.ext.audio, runtime_.table, f,
                                          false, false);
                if (!scope.valid()) {
                    bridge_.requestExit(bridge::Exit::Isolation);
                } else {
                    nativeScene(self, false);
                    scope.holdRequests();
                }
            } else {
                nativeScene(self, false);
            }
        }
        finishNative();
        return;
    }
    if (started_ && bridge_.reason() == bridge::Exit::None &&
        !deviceResetPending_.load(std::memory_order_acquire) && resourcePinReady()) {
        const auto f = engine_.nextNativeFrame();
        const auto epoch = wire::inputContext(context(), frozen_).epoch;
        // prepare() creates the snapshot epoch. It must not start a new audio
        // timeline, including when allocating snapshots fails and we stay in Delay.
        const auto introClock = runtime_.ext.audio;
        const bool ready = runtime_.prepare(hooks_.runtime, image_, self, epoch, f);
        if (runtime_.table.digest() != introClock.durationDigest) {
            runtime_.table = {};
            if (!runtime_.table.loadStock(plan_.setup)) {
                bridge_.requestExit(bridge::Exit::SetupFailed);
                lost();
                Runner{*this, self}.hold();
                finishNative();
                return;
            }
            if (ready) {
                runtime_.pin.audioDigest = runtime_.table.digest();
            }
        }
        runtime_.ext.audio = introClock;
        if (!ready && runtime_.reason && std::strcmp(runtime_.reason, "device_lost") == 0) {
            runtime_.reason = nullptr;
            deviceResetPending_.store(true, std::memory_order_release);
            Runner{*this, self}.hold();
            finishNative();
            return;
        }
        loaded_ = true;
        resourceDeadline_ = now_ + 25000;
        nextResources_ = 0;
        if (session_.owner()) {
            pinResults_[plan_.self] = ready;
            resourceFrames_[plan_.self] = f;
            readyMask_ |= sync::seatBit(plan_.self);
            if (sync::seatBit(plan_.self) == plan_.setup.humanMask && !negotiateResources()) {
                bridge_.requestExit(bridge::Exit::SetupFailed);
                lost();
            }
        }
    }
    Runner runner{*this, self};
    if (started_ && (!loaded_ || agreed_) && bridge_.reason() == bridge::Exit::None &&
        !deviceResetPending_.load(std::memory_order_acquire)) {
        const auto stepStart = clockUs();
        bool extended = false;
        const auto result = engine_.advance(now_, runner, true, [&] {
            extended = true;
            return sampleLocalInput();
        });
        // An extra input belongs in this pump's redundant bundle. Keep all
        // transport calls outside native simulation and rollback transactions.
        if (result == rollback::Result::Stopped || (extended && !sendInputBundles())) {
            bridge_.requestExit(bridge::Exit::Disconnect);
            lost(engine_.stopReason() == sync::StopReason::Desync ? Status::Desync : Status::Lost);
        } else if (!sampledLocalThisFrame_ && delay_ < sync::kConfirmedLookahead &&
                   screen() == 1 && session_.phase == Phase::InMatch &&
                   net_.status().state == State::Connected &&
                   bridge_.reason() == bridge::Exit::None && engine_.needsLocalInput(true) &&
                   engine_.nextNativeFrame() == engine_.simulationFrame() && !resourcePinReady() &&
                   (engine_.confirmationPending() ||
                    (engine_.hasGuardFor(engine_.simulationFrame())
                         ? engine_.lastBoundaryConfirm(engine_.simulationFrame())
                         : runner.boundary(engine_.simulationFrame()) ==
                               rollback::Boundary::Confirm))) {
            // At 50 ms RTT the next input crosses two outer ticks. Use otherwise
            // idle wait ticks to fill the pipe, still sampling once per outer tick.
            if (!sampleLocalInput(true) || !sendInputBundles()) {
                bridge_.requestExit(bridge::Exit::Disconnect);
                lost(engine_.stopReason() == sync::StopReason::Desync ? Status::Desync
                                                                      : Status::Lost);
            }
        }
        runtime_.drain();
        engine_.recordSimulation(clockUs() - stepStart);
    }
    // Let the native gate hold the previous surface or perform teardown.
    if (!runner.visible && screen() == 1) {
        runner.hold();
    }
    finishNative();
}

// --- Victory Flow, Match HUD & D3D9 Present/Reset ---

inline bool Coordinator::ownsVictory() const noexcept {
    return ownsBattle() && screen() == 5;
}

inline void Coordinator::dismissVictory(bool requested) noexcept {
    if (!ownsVictory()) {
        return;
    }
    dismissPending_ |= requested;
    if (bridge_.reason() != bridge::Exit::End ||
        (dismissPending_ && session_.phase == Phase::PostMatchMenu)) {
        exitVictory();
    }
}

inline bool Coordinator::onBattleCommitResult(unsigned winner) {
    if (!ownsBattle()) {
        return false;
    }
    if (bridge_.inStep() && bridge_.reason() == bridge::Exit::None) {
        winner_ = uint8_t(winner);
        if (!bridge_.victory(winner)) {
            expose(false);
            bridge_.requestExit(bridge::Exit::Abort);
        }
    }
    return true;
}

inline void Coordinator::drawMatch(bool always) const {
    if (!ownsBattle() || screen() != 1) {
        visibleFault_.store(false, std::memory_order_release);
        return;
    }
    if (plan_.spectator) {
        visibleFault_.store(false, std::memory_order_release);
        menu::ui::drawMatch({i18n::currentLang(), Status::None, 0, 0, spec_.nextRead, true,
                             frozen_.rules.syncMode, 0, true});
        return;
    }
    const auto stop = engine_.stopReason();
    Status status = Status::None;
    if (stop != sync::StopReason::None) {
        status = stop == sync::StopReason::Desync ? Status::Desync : Status::Lost;
    } else if (engine_.desyncWarning()) {
        status = Status::Desync;
    } else if (loaded_ && !agreed_) {
        status = Status::Waiting;
    } else {
        for (unsigned i = 0; i < 4; ++i) {
            if (const auto* peer = engine_.peerStatus(i); peer && peer->waiting) {
                status = Status::Waiting;
                break;
            }
        }
    }
    const bool fault = status != Status::None;
    visibleFault_.store(fault, std::memory_order_release);
    if (!fault && !session_.matchHud) {
        return;
    }
    const auto frames = engine_.simulationFrame();
    const auto& stats = engine_.telemetry();
    const auto displayMode = !agreed_ && frozen_.rules.syncMode == rollback::SyncMode::Rollback &&
                                     !runtime_.reason
                                 ? rollback::SyncMode::Rollback
                                 : stats.syncMode;
    menu::ui::drawMatch({i18n::currentLang(), status, stats.pingMs, stats.inputDelay, frames,
                         always, displayMode, stats.lastRollbackDepth, false});
}

inline bool Coordinator::onD3dPresent(IDirect3DDevice9* dev) noexcept {
    std::lock_guard<std::mutex> d3d(d3dLock_);
    if (d3dLost_) {
        return true;
    }
    deviceResetPending_.store(false, std::memory_order_release);
    skin_.art.presented();
    nativeMarks_.presented(ownsNativeCss());
    const auto mode = bridge_.presentation();
    const auto* overlay =
        visibleFault_.exchange(false, std::memory_order_acq_rel) ? &menu::ui::faultPanel : nullptr;
    // Zero-delay sessions may wait for remote frame zero before a first capture.
    if (mode == bridge::Present::Hold && !retained_.available()) {
        return true;
    }
    return retained_.present(dev, mode, D3DTEXF_NONE, overlay);
}

inline void Coordinator::onD3dBeforeReset() noexcept {
    // Release D3D resources without destroying CPU rollback snapshots; while the device is lost,
    // onBattleSceneTick pauses simulation/rollback until Present resumes and revalidates identity.
    std::lock_guard<std::mutex> d3d(d3dLock_);
    d3dLost_ = true;
    visibleFault_.store(false, std::memory_order_release);
    if (ownsBattle() && bridge_.reason() == bridge::Exit::None && !plan_.spectator &&
        (runtime_.active ||
         (!agreed_ && !runtime_.reason &&
          frozen_.rules.syncMode == rollback::SyncMode::Rollback))) {
        deviceResetPending_.store(true, std::memory_order_release);
    }
    skin_.art.lost();
    nativeMarks_.retire();
    retained_.reset();
}

inline void Coordinator::onD3dAfterReset() noexcept {
    std::lock_guard<std::mutex> d3d(d3dLock_);
    d3dLost_ = false;
}
} // namespace netplay
