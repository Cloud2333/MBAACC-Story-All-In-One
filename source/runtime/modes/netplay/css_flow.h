#pragma once
// Coordinator character/stage selection flow, native CSS hook adapters, and
// Screen-25 lobby menu input routing.
#include "coordinator.h"

namespace netplay {
// --- Selection lifecycle & draft broadcast ---
inline bool Coordinator::openSelection(const wire::Room& r) {
    randomPending_ = false;
    stageKeys_ = {};
    clearCssPending();
    if (!css::Stages(r.rules, image_.data).count) {
        return false;
    }
    if (wire::isSpectator(r, session_.local)) {
        if (ownsBattle()) {
            exitBattleEnd();
        }
        return css_.begin(r, session_.local, session_.room.host, nullptr);
    }
    if (!css_.begin(r, session_.local, session_.room.host, &nativeCss_) ||
        !nativeCss_.open(image_.data, port_, css_)) {
        return false;
    }
    mbaa::diagnostics::cssSite = 0x08B3EE;
    mbaa::diagnostics::cssSeat = css_.seat();
    return true;
}

inline bool Coordinator::prepare(const wire::Room& r) {
    if (!coordinator_detail::plan(r, session_.local, plan_) ||
        (!plan_.spectator && !hooks_.sample) || !hooks_.battle.authorized || !hooks_.battle.bind ||
        !hooks_.battle.unbind ||
        !bridge::readWord(image_.data + 0x3B6230 + 4u * r.rules.stageId)) {
        return false;
    }
    frozen_ = r;
    return css_.begin(r, session_.local, session_.room.host);
}

inline bool Coordinator::publishDraft() {
    css_.syncSpectators(session_.room);
    auto r = css_.room();
    r.serial = ++session_.room.serial;
    return publish(r);
}

inline bool Coordinator::lockDraft() {
    css_.syncSpectators(session_.room);
    auto r = css_.room();
    if (!css::resolve(r, css::Stages(r.rules, image_.data)) || !session_.cssDone(session_.ticket)) {
        return false;
    }
    r.phase = uint8_t(session_.phase);
    r.notice = uint8_t(session_.notice);
    r.serial = ++session_.room.serial;
    return prepare(r) && publish(r);
}

inline bool Coordinator::sendPendingCssCommits() {
    if (session_.owner() || !cssPendingMask_ || css_.mine() >= 4) {
        return true;
    }
    bool transient = false;
    const unsigned own = css_.mine();
    for (unsigned seat : {own, own ^ 1u}) {
        if (!(cssPendingMask_ & sync::seatBit(seat))) {
            continue;
        }
        auto msg = wire::make<wire::CssCommit>(context());
        msg.selection = cssPending_[seat];
        if (!net_.sendTo(session_.room.host, msg)) {
            if (transientFailure()) {
                transient = true;
                break; // Never let a partner seat commit overtake an earlier failed commit.
            }
            return false;
        }
    }
    nextCssCommitRetry_ = now_ + (transient ? 250u : 500u);
    return true;
}

template <class T>
inline bool Coordinator::sendDraft(wire::Selection choice) {
    if (!session_.owner()) {
        if constexpr (std::is_same_v<T, wire::CssCommit>) {
            cssPending_[choice.seat] = choice;
            cssPendingMask_ |= sync::seatBit(choice.seat);
            return sendPendingCssCommits();
        } else {
            // Defer partner cursor updates while any earlier commit awaits confirmation
            // so a partner update never overtakes a pending commit, then flush once acked.
            if (cssPendingMask_) {
                cssDeferredCursor_ = choice;
                cssDeferredCursorValid_ = true;
                return true;
            }
            cssDeferredCursorValid_ = false;
            auto msg = wire::make<T>(context());
            msg.selection = choice;
            return net_.sendTo(session_.room.host, msg) || transientFailure();
        }
    }
    auto msg = wire::make<T>(context());
    msg.selection = choice;
    for (auto& p : session_.room.seats) {
        if (p.id && p.id != session_.local && !net_.sendTo(p.id, msg) && !transientFailure()) {
            return false;
        }
    }
    return publishDraft();
}

inline bool Coordinator::seatAction(Id from, Op action, unsigned value, uint32_t revision) {
    if (!session_.owner()) {
        return false;
    }
    auto e = session_.event(action, value);
    e.revision = revision;
    if (session_.accept(from, e)) {
        return true;
    }
    if (action == Op::Ready) {
        if (const auto issue = menu::transportStatus(session_.room); issue != Status::None) {
            return session_.publish(issue);
        }
    }
    // Simultaneous seat requests may legitimately race a revision.
    if (session_.phase == Phase::InLobby) {
        return session_.publish(Status::SeatTaken);
    }
    return true;
}

inline bool Coordinator::run() {
    if (!ownsNativeCss()) {
        if (plan_.spectator && ownsBattle()) {
            if (ownsVictory()) {
                exitVictory();
            }
            specPendingRun_ = true;
            return true;
        }
        return beginBattle(false);
    }
    if (!nativeCss_.ready() || runPending_ || screen() != 20) {
        return false;
    }
    runPending_ = true;
    return true;
}

// --- Native CSS grid, moon & stage-select hooks ---
template <class Cell>
inline bool Coordinator::onNativeCssGrid(Cell* cells) {
    if (!ownsNativeCss()) {
        return false;
    }
    mbaa::diagnostics::cssSite = 0x0E5649;
    static_assert(offsetof(Cell, y) == 0x10);
    if (!nativeCss_.grid().apply(cells)) {
        lost(Status::Failed);
        return true;
    }
    const bool duel = css_.room().rules.mode == wire::NetMode::Vs1v1;
    for (int i = 0; i < expui::grid::slots; ++i) {
        cells[i].y = CssSync::gridY(duel, i);
    }
    return true;
}

inline int Coordinator::nativeCssEntry(DWORD index) const noexcept {
    return nativeCss_.entry(index);
}

inline bool Coordinator::onNativeCssStart() {
    if (!ownsNativeCss()) {
        return false;
    }
    mbaa::diagnostics::cssSite = 0x07EC0A;
    if (!nativeCss_.start(css_)) {
        lost(Status::Failed);
    }
    return true;
}

inline bool Coordinator::nativeCssMoon(unsigned side, unsigned cid, unsigned moon) const noexcept {
    return ownsNativeCss() && side == css_.side() && css::legal(css_.room().rules, cid, moon, 0);
}

inline unsigned Coordinator::nativeCssDefaultMoon(unsigned cid) const noexcept {
    return css::initialMoon(css_.room().rules, cid);
}

inline bool Coordinator::onNativeCssCancel() {
    if (!ownsNativeCss() || nativeCss_.leaving() || session_.phase != Phase::SyncingCss) {
        return false;
    }
    const bool ok = session_.recover(Status::Returned);
    nativeCss_.close();
    return ok;
}

inline bool Coordinator::onNativeCssStage(unsigned id) {
    if (!nativeCss_.ready() || cssPendingMask_ || session_.phase != Phase::SyncingCss ||
        !css_.stage(id, css::Stages(css_.room().rules, image_.data))) {
        return false;
    }
    if (!session_.owner()) {
        auto msg = wire::make<wire::CssCursorUpdate>(context());
        msg.selection = {css_.room().revision, uint16_t(id), wire::kSpectatorSeat, 0, 0};
        if (net_.sendTo(session_.room.host, msg) || transientFailure()) {
            return true;
        }
        lost();
        return false;
    }
    if (publishDraft()) {
        return true;
    }
    lost();
    return false;
}

inline bool Coordinator::nativeStageReady() const noexcept {
    return nativeCss_.ready() && !cssPendingMask_ && css::allLocked(css_.room());
}

inline bool Coordinator::enterNativeStage() {
    if (!nativeStageReady()) {
        return false;
    }
    if (nativeCss_.startStage(css_)) {
        return true;
    }
    lost(Status::Failed);
    return false;
}

template <class Step>
inline int Coordinator::onNativeStageStep(expui::Input raw, Step original) {
    if (!nativeCss_.staging()) {
        return 0;
    }
    const auto in = stageKeys_.accept(raw, now_);
    const auto& rules = css_.room().rules;
    auto* cursor = image_.data + 0x3B6228;
    const auto old = bridge::readWord(cursor);
    const bool choosing = session_.phase == Phase::SyncingCss;
    const bool chooser = session_.local == css_.stageOwner();
    if (choosing && (in.edge & expui::Cancel)) {
        onNativeCssCancel();
        return 0;
    }
    if (!chooser || !choosing || stageCommitPending_) {
        if (old != rules.stageId) {
            bridge::detail::put(image_.data + 0x41E958, old);
            bridge::detail::put(image_.data + 0x41E950,
                                css::Stages(rules, image_.data).move(old, -1) == rules.stageId
                                    ? 0x3f800000u
                                    : 0xbf800000u);
            bridge::detail::put(cursor, rules.stageId);
            if (choosing) {
                image_.data[0x3D4846] = 1;
            }
        }
        // 07FFF9 -> 080040 -> 0800E0 only after every peer is ready.
        if (runPending_) {
            if (!chooser) {
                image_.data[0x3D4847] = 1;
            }
            return 255;
        }
        return 0;
    }
    auto commitStage = [&](unsigned stageId) {
        if (cssPendingMask_) {
            return false;
        }
        const css::Stages stages(rules, image_.data);
        if (!stages.contains(stageId)) {
            return false;
        }
        if (session_.owner()) {
            if (rules.stageId != stageId && (!css_.stage(stageId, stages) || !publishDraft())) {
                return false;
            }
            return lockDraft();
        }
        css_.stage(stageId, stages);
        stageCommitPending_ = true;
        stageCommitId_ = uint16_t(stageId);
        nextCssCommitRetry_ = 0;
        auto msg = wire::make<wire::CssCommit>(context());
        msg.selection = {css_.room().revision, stageCommitId_, wire::kSpectatorSeat, 0, 0};
        if (!net_.sendTo(session_.room.host, msg) && !transientFailure()) {
            return false;
        }
        nextCssCommitRetry_ = now_ + 250u;
        return true;
    };
    if (nativeCss_.expired()) {
        image_.data[0x3D4847] = 1;
        if (!commitStage(old)) {
            lost(Status::Failed);
        }
        return 0;
    }
    if (!(in.edge & (expui::Left | expui::Right | expui::Up | expui::Down | expui::Ok))) {
        return 0;
    }
    const int result = original(in.edge);
    if (result == -1) {
        onNativeCssCancel();
    } else if (result == 1) {
        const auto id = bridge::readWord(cursor);
        if (old != id && !onNativeCssStage(id)) {
            bridge::detail::put(cursor, old);
        }
    } else if (result == 255 && !commitStage(old)) {
        lost(Status::Failed);
    }
    return 0;
}

inline bool Coordinator::onNativeCssConfirm(DWORD side, DWORD cid) noexcept {
    if (!ownsNativeCss()) {
        return false;
    }
    if (nativeCss_.ready() && !css_.waiting() && side == css_.side() &&
        css::playable(css_.room().rules, cid)) {
        if (cid != css::randomCid) {
            return false;
        }
        randomPending_ = true;
    }
    // The last argument of 0817F0 is the output CID. Only the outer
    // grid callback owns the separate confirmation flag (080FF0 a6).
    return true;
}

template <class Original>
inline int Coordinator::onNativeCssGridUpdate(unsigned side, unsigned pad, const expui::Input& in,
                                              DWORD* confirmed, Original original) {
    if (!ownsNativeCss()) {
        return original();
    }
    if (session_.phase == Phase::SyncingCss && !nativeCss_.handoffPending() &&
        !css::allLocked(css_.room())) {
        if (nativeCss_.ready() && side == css_.side() && pad == port_ && in.focused &&
            (in.edge & expui::Cancel)) {
            onNativeCssCancel();
        }
        if (nativeCss_.accepts(css_, side, pad, in)) {
            const int result = original();
            if (!randomPending_) {
                if (result) {
                    return result;
                }
                onNativeCssCancel();
            }
        }
    }
    if (confirmed) {
        *confirmed = 0;
    }
    return 1;
}

inline int Coordinator::onNativeCssGridUpdate(void* self, DWORD side, DWORD pad, DWORD a3, DWORD a4,
                                              DWORD a5, DWORD a6) {
    const auto orig =
        reinterpret_cast<int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)>(
            image_.data + 0x080FF0);
    return onNativeCssGridUpdate(side, pad, expui::sample(port_, false),
                                 reinterpret_cast<DWORD*>(a6),
                                 [&] { return orig(self, side, pad, a3, a4, a5, a6); });
}

// --- Menu input routing & cursor submission ---
inline bool Coordinator::applyMenuMove(unsigned row, const expui::Input& in, HWND foreground) {
    setView(row);
    if (session_.phase == Phase::JoinCodeInput) {
        return keyboard_.poll(session_, in, window_, foreground);
    }
    if (!in.focused || !in.edge) {
        return false;
    }
    if (selecting()) {
        const bool isSpec = menu::isSpectator(session_.room, session_.local);
        if ((in.edge & expui::Cancel) && (!isSpec || session_.owner())) {
            return session_.recover(Status::Returned);
        }
        return false;
    }
    // In-lobby Row 8: local per-client mode option (Tag swap key / Team outline),
    // editable by host, guests and spectators without affecting room readiness.
    if (session_.phase == Phase::InLobby && row == 8 && !(in.edge & expui::Cancel) &&
        (in.edge & (expui::Left | expui::Right | expui::Ok))) {
        const int delta = (in.edge & expui::Left) ? -1 : 1;
        const auto mode = session_.room.rules.mode;
        if (mode == menu::Mode::Tag && hooks_.cycleTagBinding) {
            hooks_.cycleTagBinding(port_, delta);
            return true;
        }
        if ((mode == menu::Mode::Team || mode == menu::Mode::BossRaid) &&
            hooks_.cycleTeamOutline) {
            hooks_.cycleTeamOutline(delta);
            return true;
        }
        return false;
    }
    const auto prior = session_.transport;
    const bool priorHud = session_.matchHud;
    const bool handled = menu::ui::action(session_, row, in.edge, window_);
    if (prior != session_.transport) {
        net_.setPolicy(session_.transport);
        if (hooks_.modDir && !transport::saveTransportPolicy(hooks_.modDir, session_.transport)) {
            session_.say(Status::Failed);
        }
    }
    if (priorHud != session_.matchHud) {
        if (hooks_.modDir && !transport::saveMatchHud(hooks_.modDir, session_.matchHud)) {
            session_.say(Status::Failed);
        }
    }
    return handled;
}

inline bool Coordinator::submitCursor(bool commit, bool random) {
    if (!nativeCss_.ready() || css_.waiting() || session_.phase != Phase::SyncingCss) {
        return false;
    }
    auto* cur = nativeCss_.cursor(css_.side());
    const int cid = nativeCss_.entry(cur[4]);
    if (cid < 0 || (commit && random != (cid == css::randomCid)) ||
        ((cur[1] || commit) && !random && cur[5] != DWORD(cid))) {
        return false;
    }
    const auto& rules = css_.room().rules;
    const bool grid = !cur[1] || random;
    const unsigned moon = grid ? css::initialMoon(rules, cid) : cur[6];
    const unsigned color = grid || tag::isGiantBossChar(cid) ? 0 : cur[7];
    if (!css::legal(rules, cid, moon, color)) {
        return false;
    }
    const auto& old = css_.room().seats[css_.seat()];
    if (!commit && old.character == cid && old.moon == moon && old.color == color) {
        return true;
    }
    const wire::Selection choice{css_.room().revision, uint16_t(cid), uint8_t(css_.seat()),
                                 uint8_t(moon), uint8_t(color)};
    if (!css_.apply(session_.local, choice, commit)) {
        return false;
    }
    if (commit ? sendDraft<wire::CssCommit>(choice) : sendDraft<wire::CssCursorUpdate>(choice)) {
        return true;
    }
    lost();
    return false;
}

// --- Native CSS scene drawing & teardown ---
inline bool Coordinator::onNativeCssLock(DWORD side) {
    if (!ownsNativeCss()) {
        return false;
    }
    if (nativeCss_.ready() && !nativeCss_.handoffPending() && side == css_.side() &&
        !css_.waiting()) {
        auto* cur = nativeCss_.cursor(side);
        if (cur[1] == 4) {
            submitCursor(true, false);
        }
        nativeCss_.deferHandoff(side);
    }
    return true; // never run the local VS lock, CPU handoff or auto-start
}

template <class Original>
inline bool Coordinator::onNativeCssScene(Original original) {
    if (!ownsNativeCss()) {
        return false;
    }
    mbaa::diagnostics::cssSite.store(0x0825E0, std::memory_order_relaxed);
    if (nativeCss_.staging()) {
        if (!NativeMarks::drawable(image_.data) || !nativeCss_.stageDrawable()) {
            nativeCss_.close();
            lost(Status::Failed);
            return true;
        }
        NativeMarks::drawActors(image_.data, original);
        onNativeCssDraw();
        return true;
    }
    bool marked = false;
    {
        std::unique_lock<std::mutex> d3d(d3dLock_, std::try_to_lock);
        if (!d3d || d3dLost_) {
            return true;
        }
        marked = nativeMarks_.scene(image_.data, css_, original);
    }
    if (!marked && nativeCss_.ready() && expui::detail::frame.dev &&
        bridge::readWord(image_.data + mbaa::rva::css::kGridReady) &&
        bridge::readWord(image_.data + CssSync::parts) &&
        bridge::readWord(image_.data + CssSync::cursor)) {
        // Never leave ambiguous stock 1P/2P labels on a playable private grid.
        i18n::report("Cannot bind native online CSS seat labels");
        nativeCss_.close();
        lost(Status::Failed);
    }
    onNativeCssDraw();
    return true;
}

inline void Coordinator::onNativeCssDraw() const noexcept {
    if (!nativeCss_.ready() || !expui::detail::frame.dev ||
        !bridge::readWord(image_.data + mbaa::rva::css::kGridReady)) {
        return;
    }
    std::unique_lock<std::mutex> d3d(d3dLock_, std::try_to_lock);
    if (!d3d || d3dLost_) {
        return;
    }
    const bool staging = nativeCss_.staging();
    // Do not leave a status plate over 082674's native exit fade.
    if (staging && (runPending_ || i18n::readUnaligned<float>(image_.data + 0x41E954) > 0.f)) {
        return;
    }
    try {
        i18n::ScopedSpriteState sprite(image_.data, 2, 1);
        skin_.art.begin(net_.avatarClient());
        CssSync::NativeDraw draw{{skin_, 0x1d0, now_}, image_.data, nativeMarks_.tags()};
        if (staging) {
            draw.layer = 0x1f0;
            css_.stageStatus(menu::ui::view(session_, 0), draw);
            return;
        }
        unsigned wheels = 0;
        if (const auto* bank = i18n::readUnaligned<BYTE*>(image_.data + 0x3d8c80)) {
            for (unsigned side = 0; side < 2; ++side) {
                if (i18n::readUnaligned<float>(bank + side * 0x38 + 0x18) > 0) {
                    wheels |= 1u << side;
                }
            }
        }
        css_.supplements(menu::ui::view(session_, 0), nativeCss_.grid(), draw, wheels,
                         nativeCss_.cursor(css_.side())[1] != 0, hooks_.cssTeamBanner);
    } catch (...) {
        i18n::report("Native CSS player marks unavailable");
    }
}

inline void Coordinator::onNativeCssUpdated() {
    if (!ownsNativeCss()) {
        return;
    }
    mbaa::diagnostics::cssSite.store(0x07EC78, std::memory_order_relaxed);
    if (screen() != 20) {
        if (!nativeCss_.leaving()) {
            lost();
        }
        return;
    }
    if (nativeCss_.ready() && !nativeCss_.takeHandoff(css_) && !nativeStageReady()) {
        if (std::exchange(randomPending_, false)) {
            const auto side = css_.side();
            submitCursor(true, true);
            nativeCss_.reset(css_, side);
        } else if (!css_.waiting()) {
            submitCursor(false, false);
        }
    }
    teardown_ = runPending_ && nativeCss_.exitFadeReady();
    nativeCss_.afterUpdate(teardown_);
}

inline bool Coordinator::onNativeCssReleased() {
    if (!nativeCss_.release(teardown_)) {
        return false;
    }
    if (teardown_) {
        // The CSS worker is gone, and HostState now contains the lobby
        // values again. Start the normal loader on this same dispatch.
        const bool launched = screen() == 20 && beginBattle(true);
        teardown_ = runPending_ = false;
        if (!launched) {
            bridge::detail::put(image_.data + bridge::detail::screen, 25);
            image_.data[bridge::detail::pulse] = 1;
            lost(Status::Failed);
        }
    }
    return true;
}
} // namespace netplay
