#pragma once
// Coordinator room membership, snapshot ingestion, link diagnostics, and peer RTT probing.
#include "coordinator.h"

namespace netplay {
// === Menu Callbacks & Player Hydration ===

inline bool Coordinator::enqueue(void* p, const menu::Event& action,
                                 const menu::Room& room) noexcept {
    auto& c = *static_cast<Coordinator*>(p);
    if (action.op == Op::Invite) {
        return c.net_.inviteDialog();
    }
    if (c.queued_ >= std::size(c.events_)) {
        return false;
    }
    c.events_[(c.eventHead_ + c.queued_++) % std::size(c.events_)] = {action, room};
    return true;
}

inline bool Coordinator::code(void*, const char* text) noexcept {
    Id id{};
    return transport::decodeRoomCode(text, id) && transport::lobbyId(id);
}

inline uint64_t Coordinator::nonce() noexcept {
    uint64_t n{};
    return BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&n), sizeof(n),
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0
               ? n
               : 0;
}

inline void Coordinator::copyName(menu::Player& p, const char* name) noexcept {
    for (auto& entry : skin_.personas) {
        if (entry.member == p.id) {
            entry.assign(p, name);
            return;
        }
    }
    skin_.personas[skin_.nextPersona++ % std::size(skin_.personas)].assign(p, name);
}

inline menu::Player Coordinator::player(Id id, bool fromRoster) {
    menu::Player p{};
    if (!id) {
        return p;
    }
    p.id = id;
    copyName(p, fromRoster ? net_.rosterPersona(id) : net_.persona(id));
    p.ping = id == session_.local ? 0u : UINT_MAX;
    if (id != session_.local) {
        updateLink(p);
    }
    return p;
}

// === Peer Link Status & P2P Diagnostics ===

inline void Coordinator::updateLink(menu::Player& p) {
    const auto info = net_.peerLinkInfo(p.id);
    const bool direct = info.directReady;
    p.linkStatus = Status::None;
    if (info.fighterPair) {
        if (info.policyIncompatible) {
            p.linkStatus = Status::TransportMismatch;
        } else if (!info.policyKnown) {
            p.linkStatus = Status::NegotiatingRoute;
        } else if (!direct && info.requiresDirect) {
            p.linkStatus = info.directFailed ? Status::P2PUnavailable : Status::ProbingP2P;
        }
    }
    Link* found = findLink(p.id);
    if (p.linkStatus != Status::None) {
        p.route = transport::LinkRoute::Unknown;
        p.ping = UINT_MAX;
    } else if (direct) {
        p.route = info.route;
        if (found) {
            found->lastRouteCheckMs = now_;
        }
    } else {
        const bool refreshSteam = found && now_ >= found->lastRouteCheckMs + 1000;
        if (isUdpRoute(p.route) || p.route == transport::LinkRoute::Unknown || refreshSteam) {
            p.route = net_.peerRoute(p.id);
            if (found) {
                found->lastRouteCheckMs = now_;
            }
        }
    }
    if (found) {
        found->setRoute(p.route);
        p.ping = p.linkStatus == Status::None && found->stable() ? found->rtt : UINT_MAX;
        if (const auto policy = net_.policy();
            hooks_.p2pDiag && policy != transport::TransportPolicy::SteamOnly) {
            const bool wantDirect = direct && found->diagState != 2;
            const bool wantReset = !direct && found->diagState == 2;
            const bool wantFail = !direct && (wantReset || found->diagState == 0);
            if (wantDirect || wantFail) {
                if (const int seat = menu::findSeat(session_.room, p.id); seat >= 0) {
                    auto emitDiag = [&](const char* event, uint8_t nextState) {
                        transport::DirectDiag diag{};
                        if (net_.peerDirectDiag(p.id, diag)) {
                            hooks_.p2pDiag(unsigned(seat), now_, event, policy, diag);
                        }
                        found->diagState = nextState;
                    };
                    if (wantDirect) {
                        emitDiag("udp_established", 2);
                    } else {
                        if (wantReset) {
                            found->diagState = 0;
                        }
                        if (!info.remoteSteamOnly && info.directFailed) {
                            emitDiag(info.policyKnown ? "p2p_timeout" : "offer_timeout", 1);
                        }
                    }
                }
            }
        }
    }
}

// === Authoritative Snapshot Ingestion ===

inline bool Coordinator::snapshot(const wire::Room& r) {
    if (session_.owner() || !(r.flags & wire::kScoped) || r.notice >= uint8_t(Status::Count) ||
        r.rules.rounds != 2 || r.rules.timerSpeed != 2 || r.rules.introChoice ||
        r.rules.allowHiddenBoss != r.rules.allowEMoon) {
        return false;
    }
    const auto target = Phase(r.phase);
    if (target != Phase::InLobby && target != Phase::SyncingCss &&
        target != Phase::LaunchingMatch && target != Phase::PostMatchMenu) {
        return false;
    }
    if (!net_.refreshRoster()) {
        return false;
    }
    menu::Room next{};
    next.host = context().owner;
    next.revision = r.revision;
    next.serial = r.serial;
    transport::RoomCode roomCode{};
    transport::encodeRoomCode(context().lobby, roomCode);
    strcpy_s(next.code.text, roomCode);
    next.rules = {menu::Mode(r.rules.mode),
                  !!(r.flags & wire::kCpuEmpty),
                  !!r.rules.allowHiddenBoss,
                  !!r.rules.allowExtendedStage,
                  !!r.rules.allowPrebattleIntro,
                  uint8_t(r.rules.delayFrames == wire::kAutoDelay ? 0
                                                                  : r.rules.delayFrames + 1),
                  r.rules.syncMode,
                  r.rules.audioPolicy,
                  r.rules.bossChoice};
    for (unsigned i = 0; i < 4; ++i) {
        auto& p = next.seats[i];
        p = player(r.seats[i].member, true);
        p.ready = !!r.seats[i].ready;
    }
    for (unsigned i = 0; i < menu::kSpectators; ++i) {
        next.spectators[i] = player(r.spectators[i], true);
        next.spectators[i].ready = false;
        next.spectators[i].vote = menu::Choice::None;
    }
    const auto check = coordinator_detail::encode(next, target, Status(r.notice));
    for (unsigned i = 0; i < 4; ++i) {
        if (r.seats[i].role != check.seats[i].role) {
            return false;
        }
    }
    auto validSpectatorPhase = [&]() noexcept {
        if (target == Phase::LaunchingMatch) {
            return wire::validRoom(r, true);
        }
        if (target == Phase::SyncingCss) {
            return css::valid(r) && css::Stages(r.rules, image_.data).contains(r.rules.stageId);
        }
        return true;
    };
    if (session_.pending()) {
        const bool directSpecJoin =
            target != Phase::InLobby && menu::isSpectator(next, session_.local) &&
            next.host != session_.local;
        if ((target != Phase::InLobby && !directSpecJoin) ||
            (directSpecJoin && !validSpectatorPhase())) {
            return false;
        }
        if (!session_.connected(joinTicket_, next, target)) {
            return false;
        }
        clearGuestRecovery();
        if (directSpecJoin) {
            staleReadyRevision_ = 0;
            beginRoundTrip();
            if (target == Phase::SyncingCss || target == Phase::LaunchingMatch) {
                return target == Phase::SyncingCss ? openSelection(r) : prepare(r);
            }
            return true;
        }
        // If we quickly left and rejoined between host polls, clear any stale ready
        // state inherited from our previous session in the same seat. Track the
        // inherited revision independently of link health so retries survive Busy.
        const int localSeat = menu::findSeat(session_.room, session_.local);
        staleReadyRevision_ =
            (localSeat >= 0 && session_.room.seats[localSeat].ready) ? session_.room.revision : 0;
        if (staleReadyRevision_ && net_.verified(session_.room.host)) {
            if (session_.request(Op::Ready, 0)) {
                unreadySentRevision_ = session_.room.revision;
                nextUnreadyRetryAt_ = now_ + 1000;
            }
        }
        return true;
    }
    if (next.serial <= session_.room.serial) {
        return true;
    }
    const bool wasSpec = menu::isSpectator(session_.room, session_.local);
    const bool nextIsSpec = menu::isSpectator(next, session_.local);
    if (wasSpec && session_.phase == Phase::InLobby && r.revision < session_.room.revision) {
        // Guest spectator locally timed out of an older CSS/launch revision to InLobby(N+1);
        // ignore late snapshots from abandoned revision <= N until host advances to >= N+1.
        return true;
    }
    if (wasSpec && r.revision > session_.room.revision &&
        (started_ || barrier_ || runPending_ || specPendingRun_)) {
        // Transport atomically preempted an older guest-spectator match on a newer
        // authoritative host snapshot; mirror that teardown in the coordinator.
        if (target == Phase::PostMatchMenu && r.revision == frozen_.revision + 1) {
            beginSpectatorDrain();
        } else {
            stop(bridge::Exit::Abort);
        }
    }
    if (guestRecoveringRevision_) {
        if (r.revision <= guestRecoveringRevision_) {
            return true; // Ignore in-flight snapshots from the abandoned match revision.
        }
        if (target != Phase::InLobby) {
            return false;
        }
        clearGuestRecovery();
    }
    if (session_.phase == Phase::SyncingCss && r.revision == session_.room.revision &&
        (target == Phase::SyncingCss || target == Phase::LaunchingMatch)) {
        if (!menu::same(next.rules, session_.room.rules)) {
            return false;
        }
        if (target == Phase::SyncingCss) {
            if (!css::Stages(r.rules, image_.data).contains(r.rules.stageId) || !css_.snapshot(r)) {
                return false;
            }
            session_.room.serial = r.serial;
            std::copy(std::begin(next.spectators), std::end(next.spectators),
                      std::begin(session_.room.spectators));
            for (unsigned i = 0; i < 4; ++i) {
                if (r.seats[i].committed) {
                    cssPendingMask_ &= ~sync::seatBit(i);
                }
            }
            if (!cssPendingMask_ && cssDeferredCursorValid_) {
                const auto deferred = cssDeferredCursor_;
                cssDeferredCursorValid_ = false;
                if (deferred.revision == css_.room().revision && deferred.seat < 4 &&
                    !r.seats[deferred.seat].committed) {
                    sendDraft<wire::CssCursorUpdate>(deferred);
                }
            }
            return true;
        }
        auto expected = css_.room();
        if (!css::resolve(expected, css::Stages(expected.rules, image_.data))) {
            return false;
        }
        std::memcpy(expected.spectators, r.spectators, sizeof(r.spectators));
        expected.serial = r.serial;
        expected.phase = r.phase;
        expected.notice = r.notice;
        if (std::memcmp(&expected, &r, sizeof(r))) {
            return false;
        }
        session_.room.serial = r.serial;
        std::copy(std::begin(next.spectators), std::end(next.spectators),
                  std::begin(session_.room.spectators));
        clearCssPending();
        return session_.cssDone(session_.ticket) && prepare(r);
    }
    // Do not expose votes until the transport has installed the new
    // revision. Results and this snapshot can arrive on different ticks.
    if (target == Phase::PostMatchMenu && session_.phase == Phase::InMatch &&
        ((!plan_.spectator && (!ended_ || !sentResult_)) || started_ ||
         !session_.ended(session_.ticket))) {
        return false;
    }
    if (nextIsSpec && !validSpectatorPhase()) {
        return false;
    }
    const bool inheritedStart =
        staleReadyRevision_ && staleReadyRevision_ == session_.room.revision &&
        target == Phase::SyncingCss;
    if (!session_.snapshot(context().owner, next, target, Status(r.notice))) {
        return false;
    }
    if (target == Phase::PostMatchMenu && nextIsSpec) {
        nativeCss_.close();
        css_ = {};
    }
    if (target == Phase::SyncingCss || target == Phase::LaunchingMatch) {
        if (target == Phase::LaunchingMatch && !nextIsSpec) {
            const auto& locked = frozen_;
            if (!locked.revision || r.rules.matchSeed64 == locked.rules.matchSeed64 ||
                r.rules.stageId != locked.rules.stageId ||
                std::memcmp(locked.seats, r.seats, sizeof(r.seats))) {
                return false;
            }
        }
        if (nextIsSpec) {
            exitBattleEnd();
        }
        // If a guest-to-guest direct path failed or an inherited rapid-rejoin ready flag
        // raced host Start, accept the host's new revision and immediately abort back to
        // the lobby instead of rejecting the snapshot or starting unrequested.
        const auto linkIssue = nextIsSpec ? Status::None : menu::transportStatus(session_.room);
        if (linkIssue != Status::None || (!nextIsSpec && inheritedStart)) {
            staleReadyRevision_ = 0;
            session_.recover(linkIssue != Status::None ? linkIssue : Status::Returned);
            return true;
        }
        staleReadyRevision_ = 0;
        beginRoundTrip();
        if (target == Phase::SyncingCss) {
            return openSelection(r);
        }
        return prepare(r);
    }
    return true;
}

// === Roster Synchronization & Departed Member Pruning ===

inline void Coordinator::pruneDeparted() {
    if (!session_.owner()) {
        return;
    }
    const auto& status = net_.status();
    Id gone[wire::kLobbyMax]{};
    const unsigned goneCount = collectDeparted(session_.room, status, gone);
    if (goneCount && session_.disconnectedBatch(gone, goneCount)) {
        if (session_.phase == Phase::SyncingCss) {
            css_.syncSpectators(session_.room);
        }
        flush();
    }
}

inline bool Coordinator::roster() {
    const auto& status = net_.status();
    if (session_.phase == Phase::CreatingLobby) {
        menu::Room r{};
        r.host = status.context.owner;
        r.seats[0] = player(r.host);
        r.revision = r.serial = 1;
        transport::RoomCode key{};
        transport::encodeRoomCode(status.context.lobby, key);
        strcpy_s(r.code.text, key);
        if (!session_.connected(joinTicket_, r) ||
            !net_.setRoom(coordinator_detail::encode(r, Phase::InLobby, Status::None))) {
            return false;
        }
    }
    if (session_.owner() && session_.phase == Phase::InLobby && menu::hasOpenSlot(session_.room)) {
        for (unsigned i = 0; i < status.count; ++i) {
            const Id id = status.members[i];
            if (id && id != session_.local && net_.verifiedInRoster(id) &&
                !menu::inRoom(session_.room, id)) {
                if (session_.add(player(id))) {
                    flush();
                }
                if (session_.phase != Phase::InLobby || !menu::hasOpenSlot(session_.room)) {
                    break;
                }
            }
        }
    }
    if (session_.phase != Phase::InMatch) {
        for (auto& p : session_.room.seats) {
            if (p.id && p.id != session_.local) {
                updateLink(p);
            }
        }
        for (auto& p : session_.room.spectators) {
            if (p.id && p.id != session_.local) {
                updateLink(p);
            }
        }
    }
    if (!session_.owner() && guestRecoveringRevision_) {
        if (guestRecoverDeadline_ && now_ >= guestRecoverDeadline_) {
            return false;
        }
        if (guestAbortPending_ && now_ >= guestAbortRetryAt_ &&
            net_.verifiedInRoster(session_.room.host)) {
            if (net_.sendTo(session_.room.host, signal(Signal::Abort, guestAbortValue_))) {
                guestAbortRetryAt_ = now_ + 1000;
            } else if (transientFailure()) {
                guestAbortRetryAt_ = now_ + 250;
            } else {
                return false;
            }
        }
    }
    if (!session_.owner() && session_.phase == Phase::SyncingCss &&
        (cssPendingMask_ || stageCommitPending_) && now_ >= nextCssCommitRetry_ &&
        net_.verifiedInRoster(session_.room.host)) {
        if (cssPendingMask_ && !sendPendingCssCommits()) {
            return false;
        }
        if (stageCommitPending_ && now_ >= nextCssCommitRetry_) {
            auto msg = wire::make<wire::CssCommit>(context());
            msg.selection = {css_.room().revision, stageCommitId_, wire::kSpectatorSeat, 0, 0};
            if (net_.sendTo(session_.room.host, msg)) {
                nextCssCommitRetry_ = now_ + 500u;
            } else if (transientFailure()) {
                nextCssCommitRetry_ = now_ + 250u;
            } else {
                return false;
            }
        }
    }
    if (session_.phase == Phase::InLobby) {
        const auto issue = menu::transportStatus(session_.room);
        const int seat = menu::findSeat(session_.room, session_.local);
        const bool localReady = seat >= 0 && session_.room.seats[seat].ready;
        if (!localReady || staleReadyRevision_ != session_.room.revision) {
            staleReadyRevision_ = 0;
        }
        const bool mustUnready =
            localReady && (issue != Status::None || staleReadyRevision_ != 0);
        // Withdraw readiness when a direct link is unhealthy or when a rapid rejoin
        // inherited a stale ready flag. Wait if the host is re-handshaking or guest
        // recovery is pending; retry until cleared or revision changes.
        if (mustUnready) {
            if (!guestRecoveringRevision_ &&
                (session_.owner() || net_.verified(session_.room.host)) &&
                (unreadySentRevision_ != session_.room.revision ||
                 now_ >= nextUnreadyRetryAt_)) {
                if (session_.request(Op::Ready, 0)) {
                    unreadySentRevision_ = session_.room.revision;
                    nextUnreadyRetryAt_ = now_ + 1000;
                }
            }
        } else {
            unreadySentRevision_ = 0;
            nextUnreadyRetryAt_ = 0;
        }
        if (session_.notice >= Status::NegotiatingRoute && issue != session_.notice) {
            session_.say(issue);
        }
    } else {
        staleReadyRevision_ = 0;
        unreadySentRevision_ = 0;
        nextUnreadyRetryAt_ = 0;
    }
    return true;
}

// === Peer Liveness & RTT Probing ===

inline bool Coordinator::pings() {
    if (!session_.room.host) {
        return true;
    }
    for (auto& link : links_) {
        if (link.peer && !menu::inRoom(session_.room, link.peer)) {
            link = {};
        }
    }
    const bool loading = session_.phase == Phase::LaunchingMatch ||
                         (started_ && now_ < loadUntil_ &&
                          (plan_.spectator || engine_.simulationFrame() <= delay_));
    const bool localSpec = !session_.owner() && menu::isSpectator(session_.room, session_.local);
    auto probePeer = [&](const menu::Player& p, bool isSpec) noexcept -> bool {
        if (!p.id || p.id == session_.local) {
            return true;
        }
        const bool optional = isSpec || (localSpec && p.id != session_.room.host);
        Link* found = nullptr;
        Link* emptySlot = nullptr;
        for (auto& link : links_) {
            if (link.peer == p.id) {
                found = &link;
                break;
            }
            if (!link.peer && !emptySlot) {
                emptySlot = &link;
            }
        }
        if (!found) {
            found = emptySlot;
            if (!found) {
                return optional;
            }
            found->peer = p.id;
            found->route = p.route;
            found->last = now_;
        }
        // An incompatible or unreachable direct link must leave room controls
        // available. Steam membership still detects a departure in the lobby.
        if (p.linkStatus != Status::None && session_.phase == Phase::InLobby) {
            found->last = now_;
            found->pingUs = 0;
            return true;
        }
        const auto limit =
            loading ? 30000u : sync::kDisconnectMs + (std::min)(2000u, 4 * found->jitter);
        if (now_ > found->last && now_ - found->last > limit) {
            // Optional peer timeouts (non-host spectators, or unrelated fighters for a guest
            // spectator) never disconnect the room.
            if (optional && p.id != session_.room.host) {
                found->last = now_;
                return true;
            }
            return false;
        }
        if (now_ < found->nextProbe || !net_.verifiedInRoster(p.id)) {
            return true;
        }
        auto msg = wire::make<wire::Ping>(context());
        msg.token = clockUs();
        if (net_.sendTo(p.id, msg)) {
            const bool firstUdp = isUdpRoute(found->route) && !found->samples && !found->pingUs;
            found->pingUs = msg.token;
            found->recentPings[found->pingSent++ % 4] = msg.token;
            found->nextProbe =
                now_ + (firstUdp ? 500u : session_.phase == Phase::InMatch ? 750u : 1200u);
        } else {
            found->nextProbe = now_ + 250;
        }
        return true;
    };
    for (const auto& p : session_.room.seats) {
        if (!probePeer(p, false)) {
            return false;
        }
    }
    for (const auto& p : session_.room.spectators) {
        if (!probePeer(p, true)) {
            return false;
        }
    }
    return true;
}
} // namespace netplay
