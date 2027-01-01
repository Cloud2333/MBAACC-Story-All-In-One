#pragma once
// Coordinator wire-message broadcasting, control signal handling, and packet dispatch.
#include "coordinator.h"

namespace netplay {
// === Outgoing Broadcasts & Signals ===

template <class T>
inline bool Coordinator::broadcast(const T& msg) {
    for (const auto& p : session_.room.seats) {
        if (p.id && p.id != session_.local && !net_.sendTo(p.id, msg)) {
            return false;
        }
    }
    sendToSpectators(msg);
    return true;
}

inline wire::MatchSignal Coordinator::signal(Signal action, uint8_t value) const noexcept {
    auto packet = wire::make<wire::MatchSignal>(context());
    packet.revision = net_.room().revision;
    packet.serial = net_.room().serial;
    packet.action = action;
    packet.value = value;
    return packet;
}

inline bool Coordinator::publish(const wire::Room& r) {
    auto msg = wire::make<wire::LobbySnapshot>(context());
    msg.room = r;
    return net_.setRoom(r) && broadcast(msg);
}

// === Match Control Signals ===

inline bool Coordinator::receiveSignal(Id from, const wire::MatchSignal& msg) {
    const bool owner = session_.owner();
    const bool captain =
        !plan_.spectator && session_.local == wire::matchCaptain(frozen_, session_.room.host);
    if (msg.action == Signal::Prepared && wire::isSpectator(frozen_, from) &&
        msg.revision == frozen_.revision && !msg.value) {
        if (owner || captain) {
            if (auto* out = spec_.trackOutbound(from)) {
                if (owner) {
                    out->launchAck = true;
                }
                if (captain) {
                    out->ready = true;
                    const bool withinBacklog =
                        msg.frame <= spec_.backlogEnd &&
                        (spec_.backlogEnd <= SpectatorStream::kBacklog ||
                         msg.frame >= spec_.backlogEnd - SpectatorStream::kBacklog);
                    if (withinBacklog && (msg.frame < out->next || out->abandoned)) {
                        out->abandoned = false;
                        out->next = msg.frame;
                        out->terminalSent = false;
                    }
                    out->retryAt = 0;
                }
            }
        }
        return true;
    }
    if (!owner && from != session_.room.host) {
        return true;
    }
    if (msg.action == Signal::Abort) {
        if (ownsBattle()) {
            coordinator_detail::logAbortRx(hooks_.modDir, plan_.seat(from), msg.value,
                                           msg.revision, engine_.confirmedEnd(),
                                           engine_.telemetry());
        }
        if (owner) {
            return seatAction(from, Op::Abort, msg.value, msg.revision);
        }
        net_.finishMatch(net_.room().revision);
        stop(bridge::Exit::Abort);
        return true; // The authoritative InLobby snapshot follows in order.
    }
    if (msg.action == Signal::Vote) {
        return owner && seatAction(from, Op::Vote, msg.value, msg.revision);
    }
    if (!owner && guestRecoveringRevision_ && msg.revision <= guestRecoveringRevision_) {
        return true; // Ignore in-flight match signals from the abandoned revision.
    }
    if (!owner && session_.phase == Phase::InLobby &&
        menu::isSpectator(session_.room, session_.local) &&
        msg.revision < session_.room.revision) {
        if (msg.action == Signal::Results) {
            net_.finishMatch(net_.room().revision);
        }
        return true; // Ignore late Run/Results from an abandoned revision after local timeout.
    }
    if (msg.revision != frozen_.revision) {
        return false;
    }
    if (msg.action == Signal::Run) {
        if (owner || msg.value != delay_) {
            return plan_.spectator;
        }
        if (runPending_ || started_) {
            if (plan_.spectator) {
                auto ack = signal(Signal::Prepared, 0);
                ack.frame = spec_.contiguousEnd();
                net_.sendTo(session_.room.host, ack);
            }
            return true; // Idempotent duplicate Run retry.
        }
        if (plan_.spectator && (!barrier_ || session_.phase != Phase::LaunchingMatch)) {
            return true; // Guest spectator ignores stray Run rather than issuing illegal Abort.
        }
        return session_.phase == Phase::LaunchingMatch && barrier_ && run();
    }
    if (msg.action == Signal::Results) {
        if (!owner && plan_.spectator && msg.frame > 0 && msg.frame <= sync::kFrameLimit &&
            !spec_.terminal) {
            spec_.terminal = true;
            spec_.terminalEnd = msg.frame;
        }
        return !owner && (plan_.spectator ? finishSpectatorResults() : finishResults());
    }
    const int index = plan_.seat(from);
    if (index < 0) {
        return false;
    }
    const auto bit = sync::seatBit(unsigned(index));
    switch (msg.action) {
    case Signal::Resources:
        if (!owner || (!started_ && !runPending_) ||
            frozen_.rules.syncMode != rollback::SyncMode::Rollback || msg.value ||
            msg.frame >= sync::kFrameLimit) {
            return false;
        }
        runSeenMask_ |= bit;
        // Accept identical retries even after agreed_ becomes true (a guest's 1s retry can
        // already be in flight or re-sent if the guest missed the loaded barrier).
        if (readyMask_ & bit) {
            if (pinResults_[index] != msg.digest || resourceFrames_[index] != msg.frame) {
                return false;
            }
            if (agreed_ && hasLoadedBarrier_) {
                net_.sendTo(from, loadedBarrier_);
            }
            return true;
        }
        if (agreed_) {
            return false;
        }
        pinResults_[index] = msg.digest;
        resourceFrames_[index] = msg.frame;
        readyMask_ |= bit;
        return true;
    case Signal::Prepared:
        if (!owner || session_.phase != Phase::LaunchingMatch || msg.value > 4) {
            return false;
        }
        if (msg.digest != introProof() || (frozen_.rules.delayFrames != wire::kAutoDelay &&
                                           msg.value != frozen_.rules.delayFrames)) {
            return false;
        }
        if (prepared_ & bit) {
            return true; // Reliable keepalive while another peer loads.
        }
        prepared_ |= bit;
        delay_ = (std::max)(delay_, msg.value);
        return true;
    case Signal::Settled:
        if (!owner || session_.phase != Phase::InMatch) {
            return false;
        }
        results_[index] = {msg.frame, msg.value, msg.digest};
        settled_ |= bit;
        runSeenMask_ |= bit;
        return true;
    default:
        return false;
    }
}

// === Incoming Packet Dispatch ===

inline bool Coordinator::receive(Id from, const wire::Packet& packet) {
    // poll has already checked the peer, epoch, channel and wire payload.
    // Loss of an unbatched probe must not evict a peer still sending inputs.
    if (packet.bytes < sizeof(wire::Header)) {
        return true;
    }
    const auto kind = static_cast<wire::Kind>(packet.data[offsetof(wire::Header, kind)]);
    if (kind != wire::Kind::Pong) {
        if (auto* link = findLink(from)) {
            link->last = now_;
        }
    }
    switch (kind) {
    case wire::Kind::InputBundle: {
        if (!started_ || plan_.spectator || !menu::inRoom(session_.room, from)) {
            return true; // An unordered first datagram may precede Run.
        }
        const int sender = plan_.seat(from);
        wire::InputBundle bundle{};
        if (sender < 0 || !packet.copy(bundle)) {
            return true;
        }
        uint8_t encoded[rollback::kPacketBytes]{};
        rollback::Packet decoded{};
        wire::swapLeads(frozen_, bundle);
        const auto n = wire::unwrapInput(frozen_.rules.mode, bundle, encoded, sizeof(encoded));
        if (rollback::decode(encoded, n, decoded) &&
            engine_.receive(bundle.h.matchEpoch, unsigned(sender), decoded, now_)) {
            runSeenMask_ |= sync::seatBit(unsigned(sender));
        }
        return true;
    }
    case wire::Kind::Ping: {
        wire::Ping ping{};
        if (!packet.copy(ping)) {
            return true;
        }
        auto pong = wire::make<wire::Pong>(context());
        pong.token = ping.token;
        net_.sendTo(from, pong); // best effort, requester retries a lost probe
        return true;
    }
    case wire::Kind::Pong: {
        wire::Pong echoed{};
        if (!packet.copy(echoed)) {
            return true;
        }
        auto* link = echoed.token ? findLink(from) : nullptr;
        if (!link) {
            return true;
        }
        // poll() may have switched routes earlier in this frame, before
        // roster() can invalidate the outstanding ping and old median.
        if (isUdpRoute(link->route) != net_.peerDirectReady(from)) {
            if (session_.phase == Phase::InMatch) {
                link->setRoute(net_.peerRoute(from));
            }
            return true;
        }
        bool staleEcho = false;
        if (!link->matchPing(echoed.token, staleEcho)) {
            return true;
        }
        link->last = now_;
        if (staleEcho) {
            // An older ping's Pong arrived after a newer ping already completed;
            // refresh liveness without polluting the current median or probe timer.
            return true;
        }
        const auto received = clockUs();
        if (received < echoed.token) {
            return true;
        }
        const auto us = (std::min)(received - echoed.token, uint64_t{8000000});
        const auto sample = unsigned((us + 500) / 1000);
        link->observe(sample);
        const uint64_t probeCadence = session_.phase == Phase::InMatch ? 500u : 1000u;
        link->nextProbe = now_ + (link->stable() ? probeCadence : 250u);
        if (!link->stable()) {
            return true;
        }
        if (started_) {
            if (const int idx = plan_.seat(from); idx >= 0) {
                engine_.observeRtt(unsigned(idx), link->rtt);
            }
        }
        if (session_.phase == Phase::InLobby) {
            if (const int seat = menu::findSeat(session_.room, from); seat >= 0) {
                steam::SessionState state{};
                const auto route = net_.peerRoute(from, &state);
                session_.room.seats[seat].route = route;
                const bool changed = link->rtt >= link->lastLogRtt + 15 ||
                                     link->lastLogRtt >= link->rtt + 15;
                if (hooks_.route && (!link->logged || link->loggedRoute != route ||
                    (now_ >= link->lastLogMs + 10000 && changed))) {
                    hooks_.route(unsigned(seat), sample, link->rtt, link->jitter, link->samples,
                                 now_, state.active ? &state : nullptr, net_.policy(), route);
                    link->logged = true;
                    link->lastLogMs = now_;
                    link->lastLogRtt = link->rtt;
                    link->loggedRoute = route;
                }
            }
        }
        menu::Player remote{};
        remote.id = from;
        copyName(remote, net_.persona(from));
        session_.updatePeer(from, remote.name, link->rtt);
        return true;
    }
    case wire::Kind::LobbySnapshot: {
        wire::LobbySnapshot update{};
        return !packet.copy(update) || snapshot(update.room);
    }
    case wire::Kind::SpectatorFrame: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::SpectatorFrame specFrame{};
        if (packet.copy(specFrame) && plan_.spectator && (started_ || spec_.draining) &&
            specFrame.revision == frozen_.revision && !spec_.exitedEarly) {
            const bool hadTerminal = spec_.terminal;
            spec_.push(specFrame);
            if (spec_.draining && !hadTerminal && spec_.terminal) {
                spec_.drainDeadline = now_ + 2500u;
            }
        }
        return true;
    }
    case wire::Kind::MatchSignal: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::MatchSignal ctrl{};
        return !packet.copy(ctrl) || receiveSignal(from, ctrl);
    }
    case wire::Kind::SeatRequest: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::SeatRequest seat{};
        return !packet.copy(seat) || seatAction(from, Op::Seat, seat.seat, seat.revision);
    }
    case wire::Kind::ReadyToggle: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::ReadyToggle ready{};
        if (!packet.copy(ready)) {
            return true;
        }
        return !ready.vote && seatAction(from, Op::Ready, ready.ready, ready.revision);
    }
    case wire::Kind::CssCursorUpdate:
    case wire::Kind::CssCommit: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        const bool commit = kind == wire::Kind::CssCommit;
        wire::Selection sel{};
        if (commit) {
            wire::CssCommit pick{};
            if (!packet.copy(pick)) {
                return true;
            }
            sel = pick.selection;
        } else {
            wire::CssCursorUpdate cursor{};
            if (!packet.copy(cursor)) {
                return true;
            }
            sel = cursor.selection;
        }
        auto resendSnapshot = [&]() {
            auto snap = wire::make<wire::LobbySnapshot>(context());
            snap.room = net_.room();
            net_.sendTo(from, snap);
        };
        if (sel.seat == wire::kSpectatorSeat) {
            if (!session_.owner()) {
                return true;
            }
            if (session_.phase == Phase::LaunchingMatch && commit &&
                sel.revision == frozen_.revision &&
                from == wire::matchCaptain(frozen_, session_.room.host)) {
                resendSnapshot();
                return true;
            }
            if (session_.phase != Phase::SyncingCss ||
                from != wire::matchCaptain(css_.room(), session_.room.host) ||
                !css::allLocked(css_.room())) {
                return false;
            }
            const bool stageChanged = css_.room().rules.stageId != sel.character;
            if (!css_.setStageFromCaptain(sel.character,
                                          css::Stages(css_.room().rules, image_.data))) {
                return false;
            }
            if (commit) {
                if (stageChanged && !publishDraft()) {
                    return false;
                }
                return lockDraft();
            }
            return publishDraft();
        }
        if (session_.phase != Phase::SyncingCss ||
            (!session_.owner() && from != session_.room.host)) {
            return true;
        }
        if (commit && session_.owner() && sel.revision == css_.room().revision && sel.seat < 4 &&
            css::captain(css_.room(), sel.seat, session_.room.host) == from) {
            const auto& cur = css_.room().seats[sel.seat];
            if (cur.committed && cur.character == sel.character && cur.moon == sel.moon &&
                cur.color == sel.color) {
                // Idempotent duplicate CssCommit retry (guest missed the confirming
                // draft snapshot): re-send the authoritative current snapshot.
                resendSnapshot();
                return true;
            }
        }
        if (!css_.apply(from, sel, commit)) {
            return false;
        }
        return !session_.owner() || publishDraft();
    }
    case wire::Kind::MatchStartBarrier: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::MatchStartBarrier barrier{};
        if (!packet.copy(barrier)) {
            return true;
        }
        if (!session_.owner() && guestRecoveringRevision_ &&
            barrier.room.revision <= guestRecoveringRevision_) {
            // Undo SteamTransport::handle()'s started_ flip so the host's recovery
            // InLobby snapshot passes permitted(LobbySnapshot).
            net_.finishMatch(net_.room().revision);
            return true;
        }
        if (!session_.owner() && session_.phase == Phase::InLobby &&
            menu::isSpectator(session_.room, session_.local) &&
            barrier.room.revision < session_.room.revision) {
            // Guest spectator locally timed out of CSS/LaunchingMatch to InLobby(N+1)
            // before plan_/frozen_ was initialized; undo transport started_ and ignore.
            net_.finishMatch(net_.room().revision);
            return true;
        }
        if (session_.owner() || from != session_.room.host ||
            std::memcmp(&barrier.room, &frozen_, sizeof(frozen_))) {
            return false;
        }
        if (plan_.spectator) {
            if (barrier.loaded) {
                return true; // Spectators run confirmed playback, never rollback pin negotiation.
            }
            if (barrier_) {
                return barrier.delayFrames == delay_;
            }
            if (session_.phase != Phase::LaunchingMatch) {
                net_.finishMatch(net_.room().revision);
                return true; // Ignore stray barrier after local spectator timeout/recovery.
            }
            barrier_ = true;
            delay_ = barrier.delayFrames;
            return true;
        }
        if (barrier.loaded) {
            if (!started_ || barrier.delayFrames != delay_) {
                return false;
            }
            if (agreed_) {
                return barrier.syncMode == (runtime_.active ? rollback::SyncMode::Rollback
                                                            : rollback::SyncMode::Delay);
            }
            return loaded_ && agreeResources(barrier);
        }
        const int localSeat = menu::findSeat(session_.room, session_.local);
        if (localSeat < 0) {
            return false;
        }
        auto sendStartAck = [&]() {
            auto ack = wire::make<wire::MatchStartAck>(context());
            ack.revision = frozen_.revision;
            ack.seat = uint8_t(localSeat);
            return net_.sendTo(from, ack);
        };
        if (barrier_) {
            if (barrier.delayFrames != delay_) {
                return false;
            }
            if (session_.phase == Phase::LaunchingMatch) {
                sendStartAck(); // Best-effort retry; host retries barrier if transient.
            }
            return true;
        }
        if (session_.phase != Phase::LaunchingMatch || barrier.delayFrames < delay_) {
            return false;
        }
        barrier_ = true;
        delay_ = barrier.delayFrames;
        if (!sendStartAck()) {
            return transientFailure();
        }
        return true;
    }
    case wire::Kind::MatchStartAck: {
        if (!menu::inRoom(session_.room, from)) {
            return true;
        }
        wire::MatchStartAck ack{};
        if (!packet.copy(ack)) {
            return true;
        }
        const int sender = plan_.seat(from);
        if (!session_.owner() || !barrier_ || sender < 0) {
            return false;
        }
        ack_ |= sync::seatBit(unsigned(sender));
        return true;
    }
    default:
        return true;
    }
}
} // namespace netplay
