#pragma once
// Game-thread coordinator uniting Steam/UDP transport, lobby session flow,
// native CSS sync, spectator streaming, and rollback battle execution.
#include "identity_plan.h"

namespace netplay {

// One serialized game-thread owner. Only ownsNativeCss, activeMatchSetup and authorizesPick
// are safe from asset workers. No references to a live bridge cross threads.
class Coordinator {
    // --- Internal link telemetry & spectator stream types ---
    using Id = wire::Id;
    using Phase = menu::Phase;
    using Op = menu::Op;
    using Status = menu::Status;
    using State = transport::State;
    using Signal = wire::Signal;
    struct Event {
        menu::Event action;
        menu::Room room;
    };
    struct Link {
        Id peer;
        uint64_t pingUs, last, nextProbe;
        unsigned rtt, jitter, recent[3], samples;
        unsigned jitterQ8{};
        bool logged{};
        uint64_t lastLogMs{};
        unsigned lastLogRtt{};
        transport::LinkRoute route{}, loggedRoute{};
        uint64_t recentPings[4]{};
        uint64_t lastAcceptedPingUs{};
        unsigned pingSent{};
        uint64_t lastRouteCheckMs{};
        uint8_t diagState{};

        void setRoute(transport::LinkRoute next) noexcept {
            if (route != next) {
                // Discard the outstanding echo and stale median on any route change
                // (including WAN -> LAN/VLAN/IPv6 upgrades).
                pingUs = nextProbe = lastAcceptedPingUs = 0;
                for (auto& token : recentPings) {
                    token = 0;
                }
                pingSent = 0;
                rtt = jitter = jitterQ8 = samples = 0;
                logged = false;
            }
            route = next;
        }
        bool matchPing(uint64_t token, bool& stale) noexcept {
            stale = false;
            if (!token) {
                return false;
            }
            bool matched = false;
            if (pingUs == token) {
                pingUs = 0;
                matched = true;
            }
            for (auto& slot : recentPings) {
                if (slot == token) {
                    slot = 0;
                    matched = true;
                }
            }
            if (matched) {
                if (token < lastAcceptedPingUs) {
                    stale = true;
                } else {
                    lastAcceptedPingUs = token;
                }
            }
            return matched;
        }
        bool stable() const noexcept {
            return samples >= 3;
        }

        // Ignore an isolated loader / render stall. Two successive high
        // samples still report a sustained route change immediately.
        void observe(unsigned sample) noexcept {
            recent[samples++ % 3] = sample;
            if (!stable()) {
                return;
            }
            const auto [lo, hi] = std::minmax_element(std::begin(recent), std::end(recent));
            const unsigned median = recent[0] + recent[1] + recent[2] - *lo - *hi;
            if (samples == 3) {
                jitter = jitterQ8 = 0;
            } else {
                const unsigned diff = median > rtt ? median - rtt : rtt - median;
                jitterQ8 = jitterQ8 - (jitterQ8 >> 3) + (diff << 5);
                jitter = (jitterQ8 + 128) >> 8;
            }
            rtt = median;
        }
    };
    struct Result {
        uint32_t frame;
        uint8_t winner;
        uint64_t digest;
    };
    struct SpectatorStream {
        static constexpr unsigned kCap = 2048; // > kBacklog so full 30s backlog fits cleanly
        static constexpr unsigned kBacklog = 1800; // 30s confirmed backlog for delayed spectators
        static constexpr unsigned kMinBuffer = 4;
        struct Entry {
            sync::Frame frame = sync::kNoFrame;
            sync::SeatInputs inputs{};
        };
        struct Outbound {
            Id id{};
            bool launchAck{}, runAttempted{}, ready{}, terminalSent{}, abandoned{};
            sync::Frame next{};
            uint64_t retryAt{}, launchRetryAt{};
        };
        Entry ring[kCap]{};
        Entry backlog[kBacklog]{};
        sync::Frame backlogEnd{};
        Outbound out[wire::kSpectators]{};
        sync::Frame nextRead{};
        sync::Frame contiguous_{};
        sync::Frame highest = sync::kNoFrame;
        bool primed{}, terminal{}, exitedEarly{}, draining{}, wasDraining{}, localCancelExit{},
            stallExit{};
        sync::Frame terminalEnd = sync::kNoFrame;
        uint64_t drainDeadline{}, drainHardDeadline{}, stallSince{}, captainDrainUntil{};

        void reset() noexcept {
            if (highest != sync::kNoFrame) {
                for (auto& e : ring) {
                    e = {};
                }
            }
            if (backlogEnd) {
                for (auto& e : backlog) {
                    e = {};
                }
                backlogEnd = 0;
            }
            for (auto& o : out) {
                o = {};
            }
            nextRead = 0;
            contiguous_ = 0;
            highest = sync::kNoFrame;
            primed = terminal = exitedEarly = draining = wasDraining = localCancelExit = stallExit =
                false;
            terminalEnd = sync::kNoFrame;
            drainDeadline = 0;
            drainHardDeadline = 0;
            stallSince = 0;
            captainDrainUntil = 0;
        }
        void recordConfirmed(sync::Frame f, const sync::SeatInputs& inputs) noexcept {
            backlog[f % kBacklog] = {f, inputs};
            if (f + 1u > backlogEnd) {
                backlogEnd = f + 1u;
            }
        }
        bool lookupBacklog(sync::Frame f, sync::SeatInputs& dst) const noexcept {
            const auto& slot = backlog[f % kBacklog];
            if (slot.frame != f) {
                return false;
            }
            dst = slot.inputs;
            return true;
        }
        sync::Frame contiguousEnd() const noexcept {
            return contiguous_;
        }
        Outbound* trackOutbound(Id id) noexcept {
            if (!id) {
                return nullptr;
            }
            Outbound* freeSlot = nullptr;
            for (auto& o : out) {
                if (o.id == id) {
                    return &o;
                }
                if (!o.id && !freeSlot) {
                    freeSlot = &o;
                }
            }
            if (freeSlot) {
                *freeSlot = {};
                freeSlot->id = id;
            }
            return freeSlot;
        }
        bool push(const wire::SpectatorFrame& msg) noexcept {
            if (!msg.count || msg.count > wire::kSpectatorBatch ||
                msg.baseFrame >= sync::kFrameLimit ||
                msg.baseFrame + msg.count > sync::kFrameLimit) {
                return false;
            }
            const sync::Frame last = msg.baseFrame + msg.count - 1u;
            if (highest == sync::kNoFrame || last > highest) {
                highest = last;
            }
            const sync::Frame capEnd = nextRead + kCap;
            for (unsigned i = 0; i < msg.count; ++i) {
                const sync::Frame f = msg.baseFrame + i;
                if (f < nextRead) {
                    continue;
                }
                if (f >= capEnd) {
                    break;
                }
                auto& slot = ring[f % kCap];
                slot.frame = f;
                for (unsigned s = 0; s < 4; ++s) {
                    slot.inputs[s] = {msg.inputs[i][s]};
                }
            }
            if (contiguous_ < nextRead) {
                contiguous_ = nextRead;
            }
            while (contiguous_ < capEnd && ring[contiguous_ % kCap].frame == contiguous_) {
                ++contiguous_;
            }
            if (msg.flags & wire::kSpectatorTerminal) {
                terminal = true;
                terminalEnd = msg.baseFrame + msg.count;
            }
            if (ring[nextRead % kCap].frame == nextRead) {
                stallSince = 0;
            }
            return true;
        }
        bool readyToStep() noexcept {
            if (exitedEarly || ring[nextRead % kCap].frame != nextRead) {
                return false;
            }
            if (!primed) {
                if (!terminal) {
                    for (unsigned n = 1; n < kMinBuffer; ++n) {
                        const sync::Frame f = nextRead + n;
                        if (ring[f % kCap].frame != f) {
                            return false;
                        }
                    }
                }
                primed = true;
            }
            return true;
        }
        bool peek(sync::Frame& frame, sync::SeatInputs& dst) noexcept {
            if (!readyToStep()) {
                return false;
            }
            const auto& slot = ring[nextRead % kCap];
            frame = nextRead;
            dst = slot.inputs;
            return true;
        }
        void consume() noexcept {
            ++nextRead;
            if (contiguous_ < nextRead) {
                contiguous_ = nextRead;
            }
            stallSince = 0;
        }
    };

    // --- Coordinator state ---
    transport::SteamTransport net_;
    wire::Identity identity_{};
    bridge::MutableImage image_{};
    HostHooks hooks_{};
    menu::Session session_{};
    menu::ui::Keyboard keyboard_{};
    menu::ui::Labels labels_{};
    mutable menu::ui::Skin skin_{};
    mutable std::atomic<bool> visibleFault_{};
    expui::Latch latch_{};
    HWND window_{};
    unsigned port_{}, row_{};
    uint64_t now_{}, resultDeadline_{}, nextPrepared_{}, nextBarrier_{}, nextRunRetry_{},
        nextCssCommitRetry_{}, loadUntil_{}, resourceDeadline_{}, nextResources_{}, nextSettled_{},
        nextUnreadyRetryAt_{}, guestAbortRetryAt_{}, guestRecoverDeadline_{};
    bool open_{}, back_{}, failing_{}, closing_{}, guestAbortPending_{};
    uint8_t guestAbortValue_{};
    uint32_t joinTicket_{}, viewTicket_{}, unreadySentRevision_{}, staleReadyRevision_{},
        guestRecoveringRevision_{};
    Event events_[16]{};
    unsigned eventHead_{}, queued_{};
    CssSync css_;
    NativeCss nativeCss_;
    NativeMarks nativeMarks_;
    bool randomPending_{}, runPending_{}, teardown_{}, stageCommitPending_{},
        cssDeferredCursorValid_{};
    wire::Selection cssDeferredCursor_{};
    uint16_t stageCommitId_{};
    expui::Latch stageKeys_{};
    wire::Room frozen_{};
    coordinator_detail::Plan plan_{};
    Link links_[wire::kLobbyMax]{};
    SpectatorStream spec_{};
    expui::Latch specExitKeys_{};
    bool specCancelPrev_{};
    uint8_t prepared_{}, ack_{}, settled_{}, delay_{}, winner_{}, runSeenMask_{}, cssPendingMask_{};
    bool dismissPending_{}, barrier_{}, started_{}, ended_{}, sentResult_{}, hasLoadedBarrier_{},
        hasSpecStartBarrier_{}, specPendingRun_{}, specAuthorized_{};
    std::atomic<bool> deviceResetPending_{};
    mutable std::mutex d3dLock_;
    bool d3dLost_{};
    wire::MatchStartBarrier loadedBarrier_{}, specStartBarrier_{};
    wire::Selection cssPending_[4]{};
    Result results_[4]{};
    sync::TagFilter filter_{};
    rollback::Driver engine_;
    rollback::Runtime runtime_;
    const rollback::Step* requested_{};
    bool loaded_{}, agreed_{}, summaryPending_{}, sampledLocalThisFrame_{};
    sync::CanonicalInput rawThisFrame_{};
    uint8_t readyMask_{};
    uint64_t pinResults_[4]{};
    uint32_t resourceFrames_[4]{};
    bridge::BattleBridge bridge_;
    bridge::StateDigest digest_{};
    bridge::RetainedFrame<IDirect3DSurface9, D3DSURFACE_DESC> retained_;
    mutable std::mutex lock_;
    std::optional<bridge::MatchSetup> published_;
    uint64_t generation_{};

    // --- Transport, session & peer helpers ---
    uint64_t clockUs() const noexcept {
        const auto us = hooks_.clockUs ? hooks_.clockUs() : now_ * 1000;
        return us ? us : 1;
    }
    const wire::Context& context() const noexcept {
        return net_.status().context;
    }
    uint32_t screen() const noexcept {
        return bridge::readWord(image_.data + bridge::detail::screen);
    }
    bool scope() const noexcept {
        return open_ && image_.view().valid() && bridge::detail::isolated(image_.data) &&
               (screen() == 25 || (ownsNativeCss() && screen() == 20) ||
                (ownsBattle() && (screen() == 1 || screen() == 8 || screen() == 5)));
    }
    bool connectTransport() {
        return net_.open({this, [](void* p) { return static_cast<Coordinator*>(p)->scope(); }},
                         identity_);
    }
    Link* findLink(Id peer) noexcept {
        for (auto& link : links_) {
            if (link.peer == peer) {
                return &link;
            }
        }
        return nullptr;
    }
    bool transientFailure() const noexcept {
        return net_.status().state == State::Connected && net_.lastSendTransient();
    }
    static Status transportFailureStatus(transport::Failure failure) noexcept {
        return failure == transport::Failure::Incompatible ||
                       failure == transport::Failure::Mismatch
                   ? Status::Mismatch
               : failure == transport::Failure::OwnerLeft ? Status::HostLeft
                                                          : Status::Lost;
    }
    void clearGuestRecovery() noexcept {
        guestRecoveringRevision_ = 0;
        guestAbortPending_ = false;
        guestAbortValue_ = 0;
        guestAbortRetryAt_ = 0;
        guestRecoverDeadline_ = 0;
    }
    void clearCssPending() noexcept {
        cssPendingMask_ = 0;
        nextCssCommitRetry_ = 0;
        stageCommitPending_ = false;
        stageCommitId_ = 0;
        cssDeferredCursorValid_ = false;
        cssDeferredCursor_ = {};
    }
    void clearLinks() noexcept {
        for (auto& link : links_) {
            link = {};
        }
    }
    void clearClientSession() noexcept {
        clearGuestRecovery();
        staleReadyRevision_ = 0;
        unreadySentRevision_ = 0;
        nextUnreadyRetryAt_ = 0;
        clearCssPending();
    }
    bool resourcePinReady() const noexcept {
        const auto* p = image_.data;
        return !plan_.spectator && !agreed_ && !loaded_ && p[0x1BB6A1] == 0xff &&
               bridge::readWord(p + 0x3B40A4) == 0xff && bridge::readWord(p + 0x1CA9B4) == 1;
    }
    static unsigned collectDeparted(const menu::Room& room, const transport::Status& st,
                                    Id (&out)[wire::kLobbyMax]) noexcept {
        unsigned count = 0;
        const auto* membersEnd =
            st.members + (std::min)(unsigned(st.count), unsigned(wire::kLobbyMax));
        auto check = [&](Id id) noexcept {
            if (id && count < wire::kLobbyMax &&
                std::find(st.members, membersEnd, id) == membersEnd) {
                out[count++] = id;
            }
        };
        for (const auto& p : room.seats) {
            check(p.id);
        }
        for (const auto& p : room.spectators) {
            check(p.id);
        }
        return count;
    }
    template <class T>
    bool sendToPlanPeers(const T& msg, uint8_t skipMask, bool* transient = nullptr) {
        for (unsigned i = 0; i < 4; ++i) {
            if (plan_.peers[i] && (plan_.spectator || i != plan_.self) &&
                !(skipMask & sync::seatBit(i)) && !net_.sendTo(plan_.peers[i], msg)) {
                if (transientFailure()) {
                    if (transient) {
                        *transient = true;
                    }
                } else {
                    return false;
                }
            }
        }
        return true;
    }
    template <class T>
    void sendToSpectators(const T& msg) noexcept {
        for (const auto& p : session_.room.spectators) {
            if (p.id && p.id != session_.local) {
                net_.sendTo(p.id, msg);
            }
        }
    }
    static bool enqueue(void* p, const menu::Event& action, const menu::Room& room) noexcept;
    static bool code(void*, const char* text) noexcept;
    static uint64_t nonce() noexcept;
    void copyName(menu::Player& p, const char* name) noexcept;
    menu::Player player(Id id, bool fromRoster = false);
    void updateLink(menu::Player& p);
    template <class T>
    bool broadcast(const T& msg);
    wire::MatchSignal signal(Signal action, uint8_t value = 0) const noexcept;
    bool publish(const wire::Room& r);
    void expose(bool enabled);
    void exitVictory();
    void exitBattleEnd();
    void beginSpectatorDrain() noexcept;
    void endSpectatorDrain() noexcept;
    void stop(bridge::Exit reason);
    void lost(Status reason = Status::Lost);
    uint64_t introProof() const noexcept;
    void beginRoundTrip() noexcept;
    bool openSelection(const wire::Room& r);
    bool prepare(const wire::Room& r);
    bool publishEvent(const Event& job);
    bool dispatch(const Event& job);
    void flush();
    bool snapshot(const wire::Room& r);
    bool publishDraft();
    bool lockDraft();
    bool sendPendingCssCommits();
    template <class T>
    bool sendDraft(wire::Selection choice);
    bool seatAction(Id from, Op action, unsigned value, uint32_t revision);
    bool run();
    bool beginBattle(bool fromCss);
    bool finishResults();
    bool finishSpectatorResults();
    void flushSpectatorLaunch(bool sendRun) noexcept;
    void flushSpectators(bool terminal = false, bool allowDrain = false) noexcept;
    void requestSpectatorFrames(bool draining) noexcept;
    void tickSpectatorDrain() noexcept;
    bool receiveSignal(Id from, const wire::MatchSignal& msg);
    bool receive(Id from, const wire::Packet& packet);

    void pruneDeparted();
    bool roster();
    bool pings();
    bool retryRun();
    bool advanceHostBarrier(uint8_t selfMask);
    bool launch();
    bool agreeResources(const wire::MatchStartBarrier& barrier) noexcept;

    // Character banks are not loaded during CSS. Freeze room rules first, run
    // the intro confirmed, then negotiate the pinned resources at the first FF gate.
    bool negotiateResources();
    bool sampleLocalInput(bool confirmedOnly = false) noexcept;
    bool sendInputBundles();
    bool networkFrame();
    void summarize(bridge::Exit why) noexcept;
    void finishNative();
    void setView(unsigned row) noexcept {
        row_ = row < menu::ui::count(session_.phase) ? row : 0;
    }
    bool selecting() const noexcept {
        return session_.phase == Phase::SyncingCss || session_.phase == Phase::LaunchingMatch;
    }

public:
    // --- Lifecycle & state queries ---
    Coordinator() = default;
    explicit Coordinator(const steam::Api& testApi) : net_(testApi) {
    }
#ifdef MBAACC_NETPLAY_TEST
    transport::SteamTransport& testTransport() noexcept {
        return net_;
    }
    const auto& testLinks() const noexcept {
        return links_;
    }
#endif
    Coordinator(const Coordinator&) = delete;
    Coordinator& operator=(const Coordinator&) = delete;

    bool init(void* gameImage, const wchar_t* exePath,
              const wchar_t* gameplayManifestPath = nullptr);
    bool initVerified(bridge::MutableImage image, const wire::Identity& id);
    // If unloading with an active loader, retain the owner and call again after
    // the worker joins and the native scene exits. Never restore during loading.
    bool shutdown() {
        closing_ = true;
        stop(bridge::Exit::Disconnect);
        {
            std::lock_guard<std::mutex> d3d(d3dLock_);
            skin_.leave();
        }
        net_.leave();
        finishNative();
        if (net_.draining() || ownsNativeCss() || ownsBattle()) {
            return false;
        }
        eventHead_ = queued_ = 0;
        runtime_.release();
        session_ = {};
        mbaa::diagnostics::clearOnline();
        {
            std::lock_guard<std::mutex> d3d(d3dLock_);
            nativeMarks_.retire();
        }
        image_ = {};
        open_ = closing_ = false;
        return true;
    }
    bool openFromMenu(unsigned localPort, HWND gameWindow);
    bool initialized() const noexcept {
        return image_.view().valid() && !closing_;
    }
    bool active() const noexcept {
        return open_ || ownsNativeCss() || ownsBattle();
    }
    bool ownsScreen25() const noexcept {
        return open_ && !ownsNativeCss() && !ownsBattle() && screen() == 25;
    }
    bool launchingFromCss() const noexcept {
        return open_ && session_.phase == Phase::LaunchingMatch && screen() == 20 &&
               (nativeCss_.ready() || teardown_);
    }
    unsigned localPort() const noexcept {
        return port_;
    }
    int localTeamSlot() const noexcept {
        return ownsBattle() && !plan_.spectator && plan_.setup.mode == bridge::Mode::Team
                   ? int(plan_.self)
                   : -1;
    }
    bool ownsNativeCss() const noexcept {
        return nativeCss_.owned();
    }
    bool ownsBattle() const noexcept {
        return bridge_.matchActive();
    }
    bool suppressSeasonal() const noexcept {
        return ownsScreen25() || ownsNativeCss();
    }
    bool takeBack() noexcept {
        const auto b = back_;
        back_ = false;
        return b;
    }
    const char* page() const noexcept {
        return menu::ui::page(session_.phase);
    }
    const menu::Session& session() const noexcept {
        return session_;
    }
    const CssSync& selection() const noexcept {
        return css_;
    }
    const rollback::Driver& simulation() const noexcept {
        return engine_;
    }
    const bridge::StateDigest& lastDigest() const noexcept {
        return digest_;
    }
    uint8_t agreedDelay() const noexcept {
        return delay_;
    }
    bridge::BattleBridge& battle() noexcept {
        return bridge_;
    } // game-thread hook adapters only
    std::optional<bridge::MatchSetup> activeMatchSetup(uint64_t* generation = nullptr) const {
        std::lock_guard<std::mutex> guard(lock_);
        if (generation) {
            *generation = generation_;
        }
        return published_;
    }
    bool authorizesPick(unsigned slot, unsigned cid, unsigned moon, uint64_t generation = 0) const {
        std::lock_guard<std::mutex> guard(lock_);
        if (!published_ || (generation && generation != generation_) ||
            slot >= bridge::activeSlotCount(*published_)) {
            return false;
        }
        const auto p = published_->seats[bridge::seatForSlot(published_->mode, slot)];
        return p.cid == cid && p.moon == moon;
    }

    // --- Main-thread frame tick & menu/CSS/battle entry points ---
    void tickOuterFrame(uint64_t nowMs, HWND gameWindow, const HostHooks& hostHooks) {
        hooks_ = hostHooks;
        now_ = nowMs;
        window_ = gameWindow;
        sampledLocalThisFrame_ = false;
        finishNative();
        if (closing_) {
            shutdown();
            return;
        }
        net_.draining(); // Also reap a room exit after the menu has closed.
        session_.tick(now_);
        flush();
        if (!open_) {
            return;
        }
        if (!scope()) {
            session_.fail(Status::Lost);
            session_.leave();
            flush();
            return;
        }
        const auto& status = net_.status();
        if (status.state == State::Off) {
            {
                std::lock_guard<std::mutex> d3d(d3dLock_);
                skin_.leave();
            }
            const auto failure = status.failure;
            if (session_.pending() || session_.room.host) {
                session_.fail(transportFailureStatus(failure));
                flush();
            }
            if (!connectTransport() || context().self != session_.local) {
                session_.leave();
                flush();
                return;
            }
        }
        if (status.state == State::Connected) {
            const auto pumpStart = started_ && !ended_ && !plan_.spectator ? clockUs() : 0;
            net_.beginFrame(now_);
            // Prune departed Steam members BEFORE polling control messages so a same-frame
            // guest ReadyToggle/RuleUpdate cannot publish a snapshot containing a departed peer.
            if (status.state == State::Connected) {
                pruneDeparted();
            }
            wire::Packet packet{};
            Id sender{};
            for (unsigned i = 0;
                 open_ && status.state == State::Connected && i < 24 &&
                 net_.poll(sender, packet);
                 ++i) {
                if (!receive(sender, packet)) {
                    lost();
                }
                flush();
            }
            if (open_ && status.state == State::Connected) {
                net_.endPoll();
            }
            if (status.failure == transport::Failure::Incompatible) {
                session_.fail(Status::Mismatch);
            } else if (status.state != State::Connected) {
                if (session_.pending() || session_.room.host) {
                    session_.fail(transportFailureStatus(status.failure));
                }
            } else if (!roster() || !pings()) {
                lost();
            } else if (session_.phase == Phase::LaunchingMatch && !launch()) {
                lost(Status::Failed);
            } else if (session_.phase == Phase::InMatch && !networkFrame()) {
                lost(!plan_.spectator && engine_.stopReason() == sync::StopReason::Desync
                         ? Status::Desync
                         : Status::Lost);
            } else if (session_.phase == Phase::PostMatchMenu) {
                tickSpectatorDrain();
            }
            net_.endFrame();
            if (pumpStart && started_) {
                engine_.recordPump(clockUs() - pumpStart);
            }
            flush();
        }
        if (viewTicket_ != session_.ticket) {
            viewTicket_ = session_.ticket;
            latch_ = {};
            setView(0);
        }
    }

    // Call after native vertical-only movement. Supply the accepted expui edge
    // from the native adapter, or use the overload with the local neutral latch.
    bool onMenuMove(unsigned row, const expui::Input& in, HWND foreground = GetForegroundWindow());
    bool onMenuMove(unsigned row, mbaa::input::Focus focus = mbaa::input::Focus::current());
    bool joiningOrIn(Id lobby) const noexcept;
    // Called only by the enabled native menu. Leave through the ordinary
    // session FIFO, including avatar release and late-result draining.
    bool acceptInvite(Id lobby);
    bool onMenuInfo(void* info) const;
    template <class Draw>
    bool onMenuDraw(void* manager, Draw original, bool* roomDrawn = nullptr) const;
    std::optional<i18n::LabelResult> resolveLabel(const i18n::LocaleSnapshot& snap,
                                                  const char* key);
    // Interpose only on the already installed CCharaSelect adapters. The game
    // still moves the grid and runs the native moon, palette and preview code.
    template <class Cell>
    bool onNativeCssGrid(Cell* cells);
    int nativeCssEntry(DWORD index) const noexcept;
    bool onNativeCssStart();
    bool nativeCssMoon(unsigned side, unsigned cid, unsigned moon) const noexcept;
    unsigned nativeCssDefaultMoon(unsigned cid) const noexcept;
    bool onNativeCssCancel();
    bool onNativeCssStage(unsigned id);
    bool nativeStageReady() const noexcept;
    // 07F647: reproduce the completed grid records before returning FF.
    bool enterNativeStage();
    // 07FFE8 and the stock P1 branch 07F97A share 0E29E0. Keep the
    // Steam-independent dispatcher and supply the room's authoritative role.
    template <class Step>
    int onNativeStageStep(expui::Input raw, Step original);
    // 0816E9. Do not let the stock local RNG roll the Random cell.
    bool onNativeCssConfirm(DWORD side, DWORD cid) noexcept;
    template <class Original>
    int onNativeCssGridUpdate(unsigned side, unsigned pad, const expui::Input& in, DWORD* confirmed,
                              Original original);
    int onNativeCssGridUpdate(void* self, DWORD side, DWORD pad, DWORD a3, DWORD a4, DWORD a5,
                              DWORD a6);

private:
    bool applyMenuMove(unsigned row, const expui::Input& in, HWND foreground);

    bool submitCursor(bool commit, bool random);

public:
    bool onNativeCssLock(DWORD side);
    template <class Original>
    bool onNativeCssScene(Original original);
    void onNativeCssDraw() const noexcept;
    // Called at 07EC78, after the native update. The unload target 082440
    // must run before the game thread calls onNativeCssReleased().
    void onNativeCssUpdated();
    bool onNativeCssReleased();
    int onBattleInputGate();

private:
    void nativeScene(void* self, bool silent = false);
    struct Runner;

public:
    void onBattleSceneTick(void* self);
    bool ownsVictory() const noexcept;
    // The two peers can finish reading independently. Do not reveal screen
    // 25 until the authoritative post-match snapshot (including votes) exists.
    void dismissVictory(bool requested = true) noexcept;
    bool onBattleCommitResult(unsigned winner);
    void drawMatch(bool always = false) const;
    bool onD3dPresent(IDirect3DDevice9* dev) noexcept;
    void onD3dBeforeReset() noexcept;
    void onD3dAfterReset() noexcept;
};
namespace coordinator_detail {
inline void logAbortRx(const wchar_t* dir, int seat, unsigned value, uint32_t revision,
                       sync::Frame frame, const rollback::Telemetry& hud) noexcept;
} // namespace coordinator_detail
} // namespace netplay

#include "membership.h"
#include "messages.h"
#include "match_runner.h"
#include "css_flow.h"
#include "menu_flow.h"
#include "initialization.h"
