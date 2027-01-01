#pragma once
// Coordinator Screen-25 event publishing, FIFO dispatch, menu entry/invites,
// and Custom Online menu rendering callbacks.
#include "coordinator.h"

namespace netplay {
// --- Event publishing & FIFO dispatch ---
inline bool Coordinator::publishEvent(const Event& job) {
    const auto phase = Phase(job.action.value);
    auto r = coordinator_detail::encode(job.room, phase, job.action.reason);
    if (phase == Phase::SyncingCss || phase == Phase::LaunchingMatch) {
        exitBattleEnd();
        beginRoundTrip();
        if (phase == Phase::LaunchingMatch) {
            coordinator_detail::copyChoices(r, frozen_);
        } else {
            for (unsigned i = 0; i < 4; ++i) {
                if (wire::available(r.rules.mode, i)) {
                    r.seats[i].character = css::randomCid;
                }
            }
            if (r.rules.mode == wire::NetMode::BossRaid) {
                css::initRaidBossSeats(r);
            } else if (wire::isSpectator(r, session_.room.host)) {
                // Spectating host has no native CSS; auto-lock any all-CPU side to Random.
                for (unsigned side = 0; side < 2; ++side) {
                    auto& a = r.seats[side * 2];
                    auto& b = r.seats[side * 2 + 1];
                    if (a.role == wire::SeatRole::Cpu && b.role == wire::SeatRole::Cpu) {
                        a.character = b.character = css::randomCid;
                        a.moon = b.moon = 0;
                        a.color = b.color = 0;
                        a.committed = b.committed = 1;
                    }
                }
            }
        }
        r.rules.matchSeed64 = nonce();
        if (!r.rules.matchSeed64 || r.rules.matchSeed64 == frozen_.rules.matchSeed64 ||
            !net_.setJoinable(false)) {
            return false;
        }
        if (phase == Phase::LaunchingMatch) {
            if (!prepare(r)) {
                return false;
            }
        } else if (!openSelection(r)) {
            return false;
        }
    } else if (phase == Phase::InLobby && !net_.setJoinable(true)) {
        return false;
    }
    if (publish(r)) {
        return true;
    }
    const auto& st = net_.status();
    if (phase == Phase::InLobby && st.state == State::Connected) {
        Id gone[wire::kLobbyMax]{};
        if (collectDeparted(job.room, st, gone)) {
            // Stale queued snapshot references a member who just left Steam.
            // Batch-remove departed members; outer flush() dispatches the fresh publish.
            if (const unsigned goneCount = collectDeparted(session_.room, st, gone)) {
                session_.disconnectedBatch(gone, goneCount);
            }
            return true;
        }
    }
    return false;
}

inline bool Coordinator::dispatch(const Event& job) {
    const auto& e = job.action;
    switch (e.op) {
    case Op::CreateFriendsOnly:
    case Op::Join:
        if (!session_.pending() || e.ticket != session_.ticket) {
            return true;
        }
        // Apply the current entry selection to both typed and invited joins.
        net_.setPolicy(session_.transport);
        if (net_.policy() != session_.transport) {
            return false;
        }
        joinTicket_ = e.ticket;
        return e.op == Op::Join ? net_.joinCode(e.code.text, e.value != 0)
                                : net_.create(transport::Visibility::FriendsOnly, nonce());
    case Op::Back:
        clearClientSession();
        {
            std::lock_guard<std::mutex> d3d(d3dLock_);
            skin_.leave();
        }
        net_.leave();
        mbaa::diagnostics::clearOnline();
        open_ = false;
        back_ = true;
        return true;
    case Op::Leave:
        clearClientSession();
        clearLinks();
        frozen_ = {};
        {
            std::lock_guard<std::mutex> d3d(d3dLock_);
            skin_.leave();
        }
        net_.leave();
        mbaa::diagnostics::clearCss();
        mbaa::diagnostics::clearRollback();
        session_.finishLeave(e.ticket);
        return true;
    case Op::Publish:
        return publishEvent(job);
    case Op::Seat: {
        if (!session_.owner() &&
            (guestRecoveringRevision_ ||
             (menu::isSpectator(job.room, session_.local) &&
              (e.revision != net_.room().revision ||
               net_.room().phase != uint8_t(Phase::InLobby))))) {
            session_.pendingSeat = -1;
            session_.say(Status::Busy);
            return true;
        }
        auto msg = wire::make<wire::SeatRequest>(context());
        msg.revision = e.revision;
        msg.seat = uint8_t(e.value);
        if (!net_.sendTo(job.room.host, msg)) {
            if (session_.phase == Phase::InLobby && transientFailure()) {
                session_.pendingSeat = -1;
                session_.say(Status::Busy);
                return true;
            }
            return false;
        }
        return true;
    }
    case Op::Ready: {
        if (!session_.owner() && guestRecoveringRevision_) {
            session_.say(Status::Busy);
            return true;
        }
        const int seat = menu::findSeat(job.room, session_.local);
        if (seat < 0) {
            return true;
        }
        auto msg = wire::make<wire::ReadyToggle>(context());
        msg.revision = e.revision;
        msg.seat = uint8_t(seat);
        msg.ready = uint8_t(e.value);
        if (!net_.sendTo(job.room.host, msg)) {
            if (session_.phase == Phase::InLobby && transientFailure()) {
                if (!e.value && unreadySentRevision_ == e.revision) {
                    nextUnreadyRetryAt_ = now_ + 250;
                }
                session_.say(Status::Busy);
                return true;
            }
            return false;
        }
        return true;
    }
    case Op::Vote:
        if (!net_.sendTo(job.room.host, signal(Signal::Vote, uint8_t(e.value)))) {
            if (session_.phase == Phase::PostMatchMenu && transientFailure()) {
                session_.say(Status::Busy);
                return true;
            }
            return false;
        }
        return true;
    case Op::Stop:
        stop(bridge::Exit::Abort);
        if (net_.status().state == State::Connected && net_.room().revision) {
            if (session_.owner() && session_.phase == Phase::InLobby) {
                const auto abortMsg = signal(Signal::Abort, uint8_t(session_.notice));
                // Deliver independently to every peer so one peer's temporary unverified
                // state cannot skip subsequent peers (SteamTransport queues retries per peer).
                for (const auto& p : session_.room.seats) {
                    if (p.id && p.id != session_.local) {
                        net_.sendTo(p.id, abortMsg);
                    }
                }
                sendToSpectators(abortMsg);
            }
            // Clear transport started_ unconditionally on Stop (guests may already have
            // transitioned session_.phase to InLobby inside recover()).
            net_.finishMatch(net_.room().revision);
        }
        return true;
    case Op::Abort: {
        const auto rev = net_.room().revision;
        const auto val = uint8_t(e.value);
        const bool sent = net_.sendTo(job.room.host, signal(Signal::Abort, val));
        if (!sent) {
            if (session_.owner() || session_.phase != Phase::InLobby || !transientFailure() ||
                !rev) {
                return false;
            }
            session_.say(Status::Busy);
        }
        if (!session_.owner() && rev) {
            guestRecoveringRevision_ = rev;
            guestAbortPending_ = true;
            guestAbortValue_ = val;
            guestAbortRetryAt_ = now_ + (sent ? 1000u : 250u);
            guestRecoverDeadline_ = now_ + 8000;
        }
        return true;
    }
    case Op::BeginCss:
    case Op::Launch:
        return true; // Host publishes the phase, guests follow that snapshot.
    default:
        return false;
    }
}

inline void Coordinator::flush() {
    // Session actions never re-enter Session. A bounded FIFO also retains
    // the exact revision and roster of consecutive local edits.
    for (unsigned budget = 0; queued_ && budget < 32; ++budget) {
        const auto item = events_[eventHead_];
        eventHead_ = (eventHead_ + 1u) % std::size(events_);
        --queued_;
        if (!dispatch(item)) {
            eventHead_ = queued_ = 0;
            if (item.action.op == Op::Publish && session_.phase == Phase::InLobby) {
                session_.fail(Status::Lost);
            } else {
                lost(Status::Failed);
            }
        }
    }
}

// --- Menu entry, input, invites & rendering callbacks ---
inline bool Coordinator::openFromMenu(unsigned localPort, HWND gameWindow) {
    if (active() || closing_ || localPort > 1 || !image_.view().valid() || screen() != 25) {
        return false;
    }
    open_ = true;
    session_.transport = transport::loadTransportPolicy(hooks_.modDir);
    session_.matchHud = transport::loadMatchHud(hooks_.modDir);
    net_.setPolicy(session_.transport);
    if (!connectTransport() ||
        !session_.open(context().self, {this, enqueue, code}, menu::steamCode, now_)) {
        {
            std::lock_guard<std::mutex> d3d(d3dLock_);
            skin_.leave();
        }
        net_.leave();
        open_ = false;
        return false;
    }
    window_ = gameWindow;
    port_ = localPort;
    mbaa::diagnostics::port = port_;
    viewTicket_ = session_.ticket;
    joinTicket_ = 0;
    eventHead_ = queued_ = 0;
    latch_ = {};
    keyboard_ = {};
    back_ = false;
    clearClientSession();
    beginRoundTrip();
    clearLinks();
    frozen_ = {};
    setView(0);
    return true;
}

inline bool Coordinator::onMenuMove(unsigned row, const expui::Input& in, HWND foreground) {
    if (!ownsScreen25()) {
        return false;
    }
    return applyMenuMove(row, in, foreground);
}

inline bool Coordinator::onMenuMove(unsigned row, mbaa::input::Focus focus) {
    if (!ownsScreen25()) {
        return false;
    }
    const auto in = latch_.accept(expui::passive(port_, focus.local), now_);
    return applyMenuMove(row, in, focus.window);
}

inline bool Coordinator::joiningOrIn(Id lobby) const noexcept {
    return net_.joiningOrIn(lobby);
}

inline bool Coordinator::acceptInvite(Id lobby) {
    if (!transport::lobbyId(lobby) || !ownsScreen25() || !scope()) {
        return false;
    }
    if (net_.joiningOrIn(lobby)) {
        return true;
    }
    if (menu::inGame(session_.phase) || session_.phase == Phase::Leaving) {
        return false;
    }
    if (session_.phase != Phase::EntryMenu) {
        session_.fail(Status::None);
        flush();
    }
    if (net_.status().state == State::Draining) {
        return false;
    }
    if (net_.status().state == State::Off && !connectTransport()) {
        session_.say(Status::Lost);
        return true;
    }
    transport::RoomCode key{};
    transport::encodeRoomCode(lobby, key);
    if (net_.status().state != State::Idle || context().self != session_.local ||
        !session_.input() || !session_.editor.replace(key, session_.format) ||
        !session_.connect(false, true)) {
        session_.fail(Status::Failed);
    }
    flush();
    return true;
}

inline bool Coordinator::onMenuInfo(void* info) const {
    if (!ownsScreen25()) {
        return false;
    }
    return menu::ui::bindInfo(info, menu::ui::view(session_, row_));
}

template <class Draw>
inline bool Coordinator::onMenuDraw(void* manager, Draw original, bool* roomDrawn) const {
    if (roomDrawn) {
        *roomDrawn = false;
    }
    if (!ownsScreen25()) {
        return false;
    }
    std::unique_lock<std::mutex> d3d(d3dLock_, std::try_to_lock);
    if (!d3d || d3dLost_) {
        return true;
    }
    const auto v = menu::ui::drawView(session_, row_, net_.room());
    if (menu::ui::nativePage(v.phase) && expui::detail::frame.dev) {
        skin_.art.begin(net_.avatarClient());
        skin_.tagLabel = hooks_.tagLabel;
        skin_.teamOutlineUi = hooks_.teamOutlineUi;
    }
    if (page()) {
        menu::ui::drawPage(manager, v, original, &skin_, roomDrawn);
    }
    return true;
}

inline std::optional<i18n::LabelResult> Coordinator::resolveLabel(const i18n::LocaleSnapshot& snap,
                                                                  const char* key) {
    if (!ownsScreen25()) {
        return {};
    }
    return labels_.resolve(menu::ui::view(session_, row_), snap, key);
}
} // namespace netplay
