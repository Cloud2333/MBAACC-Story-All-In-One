#pragma once
// Steam lobby & P2P transport implementing ITransport, with MCN1 handshake,
// authoritative roster tracking, reliable snapshot replay, and Direct UDP handoff.
#include "direct_udp.h"
#include "steam_abi.h"
#include "../../core/digest.h"

namespace netplay::transport {
// === Room Code Codec, Identity & Lobby Markers ===

using wire::Id;
constexpr int kControlChannel = 41, kInputChannel = 42;
constexpr char kCodeAlphabet[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
constexpr size_t kCodeLength = 13;
using RoomCode = char[kCodeLength + 1];

inline void encodeRoomCode(Id id, RoomCode& out) noexcept {
    out[kCodeLength] = 0;
    for (size_t i = kCodeLength; i; --i, id >>= 5) {
        out[i - 1] = kCodeAlphabet[id & 31];
    }
}
inline bool decodeRoomCode(const char* code, Id& id) noexcept {
    id = 0;
    if (!code) {
        return false;
    }
    Id value = 0;
    for (size_t i = 0; i < kCodeLength; ++i) {
        char c = code[i];
        if (!c) {
            return false;
        }
        if (c >= 'a' && c <= 'z') {
            c = static_cast<char>(c - 'a' + 'A');
        }
        if (c == 'O') {
            c = '0';
        }
        if (c == 'L' || c == 'I') {
            c = '1';
        }
        const char* p = std::strchr(kCodeAlphabet, c);
        if (!p || (!i && p - kCodeAlphabet > 15)) {
            return false;
        }
        value = (value << 5) | static_cast<Id>(p - kCodeAlphabet);
    }
    if (code[kCodeLength] || !value) {
        return false;
    }
    id = value;
    return true;
}

constexpr uint8_t kExeSha256[32] = {
    0x11, 0x27, 0x0c, 0xf2, 0xda, 0x85, 0x10, 0x54, 0xaa, 0x6c, 0x1b, 0xff, 0x30, 0x9d, 0x50, 0xb0,
    0x42, 0x42, 0x9a, 0xbd, 0x93, 0x6d, 0xca, 0x5d, 0xf8, 0x33, 0xbc, 0xd1, 0xde, 0x5e, 0x6c, 0x46};
using mbaa::sha256File;
// Pass a reproducible gameplay manifest generated from the actual local content.
inline bool makeIdentity(const wchar_t* exe, const wchar_t* manifest,
                         wire::Identity& out) noexcept {
    out = {};
    wire::Identity id{};
    if (!sha256File(exe, id.exeSha256) || std::memcmp(id.exeSha256, kExeSha256, 32) ||
        !sha256File(manifest, id.contentSha256)) {
        return false;
    }
    out = id;
    return true;
}

inline bool lobbyId(Id id) noexcept {
    // Public universe, chat account, lobby flag, non-zero account number.
    return (id >> 52) == 0x18 && (id & (Id{1} << 50)) && static_cast<uint32_t>(id);
}
inline bool userId(Id id) noexcept {
    return (id >> 52) == 0x11 && static_cast<uint32_t>(id);
}
inline constexpr char kRoomKey[] = "mcn1.room", kModeKey[] = "mcn1.mode";
inline constexpr char kMode[] = "MBAACC_CN.CustomOnline";
inline bool readMarker(const steam::Api& api, Id lobby, Id& owner, uint64_t& epoch) noexcept {
    const char* text = api.GetLobbyData(api.Matchmaking, lobby, kRoomKey);
    if (!text || strnlen_s(text, 28) != 27 || text[13] != '.') {
        return false;
    }
    RoomCode a{};
    std::memcpy(a, text, 13);
    return decodeRoomCode(a, owner) && userId(owner) && decodeRoomCode(text + 14, epoch);
}

// === SteamTransport: Internal Types & State ===

// One instance per active custom mode, owned by the existing callback-pump thread.
// The supplied gate is mandatory and must be false in all stock scenes. All calls,
// including leave() and destruction, must be serialized on the owning thread.
class SteamTransport final : public ITransport {
    struct Peer {
        Id id;
        bool accepted, sentHello, sawHello, sawAck, offered, needsSnapshot, needsEnd;
        bool optedInCached, optedInKnown;
        uint8_t retries, controlCount, offerRetries, endValue;
        wire::Signal endAction;
        uint32_t endRevision, endSerial, endFrame;
        uint64_t retryAt, helloReplyAt, offerRetryAt, offerReplyAt, snapshotRetryAt;
        uint64_t optOutSince, steamMissingSince;
        bool verified() const noexcept {
            return sentHello && sawHello && sawAck;
        }
    };
    struct Callback final : steam::CallbackBase {
        SteamTransport& owner;
        int bytes;
        Callback(SteamTransport& t, int type, int n) noexcept : owner(t), bytes(n) {
            id = type;
        }
        void __thiscall result(void* data, bool io, steam::Call call) override {
            owner.onResult(id, data, io, call);
        }
        void __thiscall run(void* data) override {
            owner.onCallback(id, data);
        }
        int __thiscall size() override {
            return bytes;
        }
    };
    steam::Api api_{};
    DirectUdp direct_;
    TransportPolicy policy_ = TransportPolicy::Smart;
    Status s_{};
    Gate gate_{};
    Peer peers_[wire::kLobbyMax]{};
    wire::Room room_{};
    wire::Room lastCssDraft_{};
    wire::Room drainSpecRoom_{};
    bool hasLastCssDraft_ = false;
    bool started_ = false;
    uint8_t agreedDelay_ = 0;
    uint32_t lastMatchRevision_ = 0, lastMatchSerial_ = 0, lastMatchFrame_ = 0;
    uint32_t drainSpecRevision_ = 0;
    Id drainSpecCaptain_ = 0;
    uint8_t lastMatchValue_ = 0;
    bool lastMatchResults_ = false;
    bool lastSendTransient_ = false;
    bool registered_ = false;
    unsigned queue_ = 0;
    bool tickDirect_ = false;
    bool resetDirectBudget_ = false;
    unsigned drainRemaining_ = 0;
    bool bounded_ = false;
    bool matchRosterCurrent_ = false;
    bool hasMatchRefresh_ = false;
    bool steamDegraded_ = false;
    uint64_t lastMatchRefreshAt_ = 0;
    uint64_t steamDegradedSince_ = 0;
    RoomCode epochCode_{};
    uint64_t now_ = 0;
    Id pendingLobby_ = 0;
    steam::Call call_ = 0;
    Callback* waiting_ = nullptr;
    Callback created_{*this, steam::kLobbyCreated, sizeof(steam::LobbyCreated)};
    Callback entered_{*this, steam::kLobbyEnter, sizeof(steam::LobbyEnter)};
    Callback data_{*this, steam::kLobbyDataUpdate, sizeof(steam::LobbyDataUpdate)};
    Callback request_{*this, steam::kSessionRequest, sizeof(steam::SessionRequest)};
    Callback failed_{*this, steam::kSessionFailed, sizeof(steam::SessionFailed)};
    Callback* listeners_[3]{&data_, &request_, &failed_};
    static constexpr const char* kPeerKey = "mcn1.epoch";
    static constexpr uint64_t kMatchRefreshMs = 250u;
    static constexpr uint64_t kSteamGraceMs = 8000u;

    // === Peer Lookup, Room Membership & Direct-UDP Sync ===

    static void marker(Id owner, uint64_t epoch, char (&out)[28]) noexcept {
        RoomCode a{}, b{};
        encodeRoomCode(owner, a);
        encodeRoomCode(epoch, b);
        std::memcpy(out, a, 13);
        out[13] = '.';
        std::memcpy(out + 14, b, 14);
    }
    Peer* findPeer(Id id) noexcept {
        if (!id) {
            return nullptr;
        }
        for (Peer& peer : peers_) {
            if (peer.id == id) {
                return &peer;
            }
        }
        return nullptr;
    }
    const Peer* findPeer(Id id) const noexcept {
        if (!id) {
            return nullptr;
        }
        for (const Peer& peer : peers_) {
            if (peer.id == id) {
                return &peer;
            }
        }
        return nullptr;
    }
    bool isMember(Id id) const noexcept {
        for (unsigned i = 0; i < s_.count; ++i) {
            if (s_.members[i] == id) {
                return true;
            }
        }
        return false;
    }
    bool seatedInRoom(Id id) const noexcept {
        for (const auto& seat : room_.seats) {
            if (seat.role == wire::SeatRole::Human && seat.member == id) {
                return true;
            }
        }
        return false;
    }
    bool inRoom(Id id) const noexcept {
        return wire::inRoom(room_, id);
    }
    bool isRequiredPeer(Id id) const noexcept {
        if (!id) {
            return false;
        }
        if (s_.context.self != s_.context.owner && wire::isSpectator(room_, s_.context.self)) {
            return id == s_.context.owner;
        }
        return id == s_.context.owner || seatedInRoom(id);
    }
    bool requiredVerified(const wire::Room& r) const noexcept {
        if (s_.context.owner != s_.context.self && !verifiedInRoster(s_.context.owner)) {
            return false;
        }
        // A guest spectator only requires the authoritative host to accept a barrier;
        // it never exchanges fighter InputBundles with other seats.
        if (s_.context.self != s_.context.owner && wire::isSpectator(r, s_.context.self)) {
            return true;
        }
        for (const auto& seat : r.seats) {
            if (seat.role == wire::SeatRole::Human && seat.member != s_.context.self &&
                !verifiedInRoster(seat.member)) {
                return false;
            }
        }
        return true;
    }
    void syncDirectPeers() noexcept {
        const bool selfSeated = seatedInRoom(s_.context.self);
        // Pass 1: free slots for peers no longer part of a fighter pair before tracking new ones.
        for (auto& p : peers_) {
            if (!p.verified()) {
                continue;
            }
            if (!selfSeated || !p.id || p.id == s_.context.self || !seatedInRoom(p.id)) {
                direct_.forget(p.id);
                p.offered = false;
                p.offerRetries = 0;
                p.offerRetryAt = p.offerReplyAt = 0;
            }
        }
        if (!selfSeated) {
            return;
        }
        // Pass 2: track active seated remote peers and initiate offers.
        for (auto& p : peers_) {
            if (!p.verified() || !p.id || p.id == s_.context.self || !seatedInRoom(p.id)) {
                continue;
            }
            direct_.track(p.id, now_);
            // The host publishes the seating snapshot after setRoom(). Sending an
            // offer here races the guest's fighter-pair check on the same channel.
            if (!p.offered && s_.context.self != s_.context.owner) {
                sendOffer(p);
            }
        }
    }
    void clearLastMatch() noexcept {
        lastMatchRevision_ = 0;
        lastMatchSerial_ = 0;
        lastMatchFrame_ = 0;
        lastMatchValue_ = 0;
        lastMatchResults_ = false;
    }
    void clearActiveMatch() noexcept {
        started_ = false;
        agreedDelay_ = 0;
        hasMatchRefresh_ = false;
        lastMatchRefreshAt_ = 0;
        clearSteamGrace();
    }
    Peer* optedPeer(Id sender) noexcept {
        Peer* p = findPeer(sender);
        if (!p) {
            return nullptr;
        }
        if (peerOptedIn(*p)) {
            return p;
        }
        if (p->verified()) {
            restartHandshake(*p);
        }
        return nullptr;
    }
    void restartHandshake(Peer& p) noexcept {
        if (p.verified() && s_.verified > 1) {
            --s_.verified;
        }
        direct_.forget(p.id);
        p.sentHello = p.sawHello = p.sawAck = p.offered = false;
        p.needsSnapshot = (s_.context.self == s_.context.owner && (room_.flags & wire::kScoped) &&
                           inRoom(p.id) && (!started_ || wire::isSpectator(room_, p.id)));
        p.retries = 0;
        p.retryAt = 0;
        p.offerRetries = 0;
        p.offerRetryAt = p.offerReplyAt = 0;
        p.snapshotRetryAt = 0;
        p.optOutSince = 0;
        p.steamMissingSince = 0;
    }
    void closePeer(Peer& p) noexcept {
        direct_.forget(p.id);
        if (p.accepted) {
            // Steam sessions are shared across channels. Never close a whole user session.
            api_.CloseP2PChannelWithUser(api_.Networking, p.id, kControlChannel);
            api_.CloseP2PChannelWithUser(api_.Networking, p.id, kInputChannel);
        }
        p = {};
    }
    // === Lifecycle, Steam Grace Window & Callbacks ===

    void unregisterListeners() noexcept {
        if (!registered_) {
            return;
        }
        registered_ = false;
        for (Callback* cb : listeners_) {
            api_.UnregisterCallback(cb);
        }
    }
    void reset(Failure failure) noexcept {
        const Id lobby = s_.context.lobby;
        const uint32_t rejected = s_.rejected;
        s_ = {};
        s_.failure = failure;
        s_.rejected = rejected;
        room_ = {};
        lastCssDraft_ = {};
        hasLastCssDraft_ = false;
        clearSpectatorDrain();
        clearLastMatch();
        clearActiveMatch();
        lastSendTransient_ = false;
        queue_ = 0;
        tickDirect_ = false;
        resetDirectBudget_ = false;
        drainRemaining_ = 0;
        bounded_ = matchRosterCurrent_ = false;
        epochCode_[0] = 0;
        if (!waiting_) {
            pendingLobby_ = 0;
        }
        direct_.close();
        unregisterListeners();
        for (Peer& p : peers_) {
            closePeer(p);
        }
        if (lobby) {
            api_.LeaveLobby(api_.Matchmaking, lobby);
        }
        // A late entry still needs to be left. The DNS worker may also be
        // finishing cancellation. No P2P or DLL unload until both are gone.
        if (waiting_ || direct_.draining()) {
            s_.state = State::Draining;
        }
    }
    bool fail(Failure why) noexcept {
        reset(why);
        return false;
    }
    uint64_t clockMs() const noexcept {
        return now_ ? now_ : GetTickCount64();
    }
    bool peerHealthyDirectInMatch(const Peer& p) noexcept {
        return started_ && p.id && p.verified() && isFighterPair(p.id) && peerDirectReady(p.id);
    }
    bool anyHealthyDirectInMatch() noexcept {
        if (!started_ || policy_ == TransportPolicy::SteamOnly || !seatedInRoom(s_.context.self)) {
            return false;
        }
        for (const Peer& p : peers_) {
            if (p.id && p.verified() && seatedInRoom(p.id) && peerDirectReady(p.id)) {
                return true;
            }
        }
        return false;
    }
    bool withinSteamGrace() noexcept {
        if (!anyHealthyDirectInMatch()) {
            return false;
        }
        const uint64_t t = clockMs();
        if (!steamDegraded_) {
            steamDegraded_ = true;
            steamDegradedSince_ = t;
            return true;
        }
        return t >= steamDegradedSince_ && t - steamDegradedSince_ < kSteamGraceMs;
    }
    void clearSteamGrace() noexcept {
        steamDegraded_ = false;
        steamDegradedSince_ = 0;
        for (Peer& p : peers_) {
            p.optOutSince = 0;
            p.steamMissingSince = 0;
        }
    }
    bool active() noexcept {
        if (s_.state == State::Off || s_.state == State::Draining) {
            return false;
        }
        if (!gate_.enabled()) {
            return fail(Failure::Scope);
        }
        if (api_.GetSteamID(api_.User) != s_.context.self ||
            api_.GetAppID(api_.Utils) != steam::kAppId) {
            return fail(Failure::Client);
        }
        if (!api_.BLoggedOn(api_.User)) {
            if (withinSteamGrace()) {
                return true;
            }
            return fail(Failure::Client);
        }
        return true;
    }
    bool useMatchRoster() const noexcept {
        return matchRosterCurrent_ && started_ && gate_.enabled();
    }
    bool waitFor(Callback& cb, steam::Call value, State state) noexcept {
        if (!value) {
            return fail(Failure::Lobby);
        }
        s_.state = state;
        waiting_ = &cb;
        call_ = value;
        api_.RegisterCallResult(&cb, call_);
        return true;
    }
    void onResult(int id, const void* data, bool io, steam::Call call) noexcept {
        if (!waiting_ || waiting_->id != id || call != call_) {
            return;
        }
        // Consumed call results are automatically unregistered by Steam.
        waiting_ = nullptr;
        call_ = 0;
        Id lobby = 0;
        if (!io && data && id == steam::kLobbyCreated) {
            steam::LobbyCreated result{};
            std::memcpy(&result, data, sizeof(result));
            if (result.result == 1) {
                lobby = result.lobby;
            }
        } else if (!io && data && id == steam::kLobbyEnter) {
            steam::LobbyEnter result{};
            std::memcpy(&result, data, sizeof(result));
            if (result.response == 1) {
                lobby = result.lobby;
            }
        }
        if (s_.state == State::Draining) {
            if (lobbyId(lobby) && (id == steam::kLobbyCreated || lobby == pendingLobby_)) {
                api_.LeaveLobby(api_.Matchmaking, lobby);
            }
            draining();
            pendingLobby_ = 0;
            return;
        }
        if (!lobbyId(lobby) || (id == steam::kLobbyEnter && lobby != pendingLobby_)) {
            reset(Failure::Lobby);
            return;
        }
        s_.context.lobby = lobby;
        pendingLobby_ = 0;
        if (!active()) {
            return;
        }
        if (id == steam::kLobbyCreated) {
            char tag[28]{};
            marker(s_.context.self, s_.context.epoch, tag);
            if (api_.GetLobbyOwner(api_.Matchmaking, lobby) != s_.context.self ||
                !api_.SetLobbyData(api_.Matchmaking, lobby, kModeKey, kMode) ||
                !api_.SetLobbyData(api_.Matchmaking, lobby, kRoomKey, tag)) {
                reset(Failure::Lobby);
                return;
            }
        }
        s_.state = State::Connected;
        encodeRoomCode(s_.context.epoch, epochCode_);
        if (!refresh()) {
            return;
        }
        api_.SetLobbyMemberData(api_.Matchmaking, lobby, kPeerKey, epochCode_);
        // Reliable lobby control always needs Steam, even for Pure P2P fighters.
        if (api_.AllowP2PPacketRelay) {
            api_.AllowP2PPacketRelay(api_.Networking, true);
        }
        direct_.open(lobby, s_.context.self, s_.context.epoch, policy_);
    }
    bool enterInspected() noexcept {
        if (!readMarker(api_, pendingLobby_, s_.context.owner, s_.context.epoch) ||
            s_.context.owner == s_.context.self) {
            return fail(Failure::Mismatch);
        }
        return waitFor(entered_, api_.JoinLobby(api_.Matchmaking, pendingLobby_), State::Joining);
    }
    void onCallback(int id, const void* data) noexcept {
        if (!data || !active()) {
            return;
        }
        if (id == steam::kLobbyDataUpdate && s_.state == State::Inspecting) {
            steam::LobbyDataUpdate info{};
            std::memcpy(&info, data, sizeof(info));
            if (info.lobby != pendingLobby_ ||
                (info.member != info.lobby && (info.success || info.member))) {
                return;
            }
            if (!info.success) {
                reset(Failure::Mismatch);
            } else {
                enterInspected();
            }
        } else if (id == steam::kSessionRequest && refresh()) {
            steam::SessionRequest req{};
            std::memcpy(&req, data, sizeof(req));
            const Id from = req.peer;
            Peer* p = findPeer(from);
            if (p && !p->accepted && peerOptedIn(*p)) {
                p->accepted = api_.AcceptP2PSessionWithUser(api_.Networking, from);
            }
        } else if (id == steam::kSessionFailed && refresh()) {
            steam::SessionFailed failInfo{};
            std::memcpy(&failInfo, data, sizeof(failInfo));
            const Id from = failInfo.peer;
            Peer* p = findPeer(from);
            if (!p || !p->accepted || !peerOptedIn(*p)) {
                return;
            }
            if (peerHealthyDirectInMatch(*p)) {
                // Direct UDP is actively carrying authenticated match traffic; never tear
                // down a healthy Direct UDP peer on a transient Steam P2P session failure.
                p->retryAt = 0;
                p->retries = 0;
                return;
            }
            const auto error = failInfo.error;
            // 1..3 are terminal (no game, no rights, obsolete interface).
            // Timeout 4 can be transient. Never close the shared user session.
            if ((error >= 1 && error <= 3) || !api_.AllowP2PPacketRelay || p->retries >= 3) {
                if (!isRequiredPeer(from)) {
                    restartHandshake(*p);
                    return;
                }
                return reset(from == s_.context.owner ? Failure::OwnerLeft : Failure::PeerLost);
            }
            if (!p->retryAt) {
                p->retryAt = now_ + 250u;
            }
        }
    }
    // === Authoritative Roster Refresh & Opt-In Verification ===

    bool queryOptedIn(Id id) const noexcept {
        if (!epochCode_[0]) {
            return false;
        }
        const char* value =
            api_.GetLobbyMemberData(api_.Matchmaking, s_.context.lobby, id, kPeerKey);
        return value && !std::strcmp(value, epochCode_);
    }
    bool refreshPeerOptIn(Peer& p) noexcept {
        if (!p.id) {
            return false;
        }
        if (queryOptedIn(p.id)) {
            p.optedInCached = true;
            p.optedInKnown = true;
            p.optOutSince = 0;
            return true;
        }
        if (peerHealthyDirectInMatch(p)) {
            const uint64_t t = clockMs();
            if (!p.optOutSince) {
                p.optOutSince = t ? t : 1u;
            }
            if (t >= p.optOutSince && t - p.optOutSince < kSteamGraceMs) {
                p.optedInCached = true;
                p.optedInKnown = true;
                return true;
            }
        }
        p.optedInCached = false;
        p.optedInKnown = true;
        return false;
    }
    bool peerOptedIn(Peer& p) noexcept {
        if (p.optedInKnown && p.optedInCached) {
            return true;
        }
        return refreshPeerOptIn(p);
    }
    // Steam's current member list is authoritative, including on every callback.
    // A host migration ends this match. No peer can appoint a new host on the wire.
    bool refresh() noexcept {
        if (!active() || s_.state != State::Connected) {
            return false;
        }
        if (!api_.BLoggedOn(api_.User)) {
            // active() validated grace for a transient Steam offline blip while Direct UDP
            // is healthy; keep the last verified roster and cached peer opt-ins intact.
            return true;
        }
        const auto& c = s_.context;
        const Id lobby = c.lobby;
        if (api_.GetLobbyOwner(api_.Matchmaking, lobby) != c.owner) {
            if (withinSteamGrace()) {
                return true;
            }
            return fail(Failure::OwnerLeft);
        }
        Id owner = 0;
        uint64_t epoch = 0;
        if (!readMarker(api_, lobby, owner, epoch) || owner != c.owner || epoch != c.epoch) {
            if (withinSteamGrace()) {
                return true;
            }
            return fail(Failure::Mismatch);
        }
        const int count = api_.GetNumLobbyMembers(api_.Matchmaking, lobby);
        if (count <= 0 || count > wire::kLobbyMax) {
            if (withinSteamGrace()) {
                return true;
            }
            return fail(Failure::Membership);
        }
        static_assert(wire::kLobbyMax <= 8);
        Id nextMembers[wire::kLobbyMax]{};
        unsigned nextCount = 0;
        const auto inNext = [&](Id id) noexcept {
            for (unsigned i = 0; i < nextCount; ++i) {
                if (nextMembers[i] == id) {
                    return true;
                }
            }
            return false;
        };
        bool hasSelf = false, hasOwner = false;
        uint8_t matchedMembers = 0;
        for (int i = 0; i < count; ++i) {
            const Id id = api_.GetLobbyMemberByIndex(api_.Matchmaking, lobby, i);
            if (!userId(id) || inNext(id)) {
                if (withinSteamGrace()) {
                    return true;
                }
                return fail(Failure::Membership);
            }
            if (id == c.self) {
                hasSelf = true;
                matchedMembers |= uint8_t(1u << nextCount);
            }
            if (id == c.owner) {
                hasOwner = true;
            }
            nextMembers[nextCount++] = id;
        }
        if (!hasSelf || !hasOwner) {
            if (withinSteamGrace()) {
                return true;
            }
            return fail(Failure::Membership);
        }
        // Validate required peers before committing nextMembers so a transient Steam
        // membership blip never tears down a healthy authenticated Direct UDP peer.
        uint8_t presentPeers = 0;
        bool holdRoster = false;
        const uint64_t nowMs = clockMs();
        for (unsigned k = 0; k < wire::kLobbyMax; ++k) {
            Peer& p = peers_[k];
            if (!p.id) {
                continue;
            }
            unsigned m = 0;
            for (; m < nextCount; ++m) {
                if (nextMembers[m] == p.id) {
                    break;
                }
            }
            if (m < nextCount) {
                p.steamMissingSince = 0;
                presentPeers |= uint8_t(1u << k);
                matchedMembers |= uint8_t(1u << m);
                continue;
            }
            if (started_ && isRequiredPeer(p.id)) {
                if (peerHealthyDirectInMatch(p)) {
                    if (!p.steamMissingSince) {
                        p.steamMissingSince = nowMs ? nowMs : 1u;
                    }
                    if (nowMs >= p.steamMissingSince &&
                        nowMs - p.steamMissingSince < kSteamGraceMs) {
                        holdRoster = true;
                        continue;
                    }
                }
                if (p.id != s_.context.owner) {
                    // Non-host fighter departed Steam Lobby mid-match: keep the lobby open,
                    // revoke the departed peer via closePeer below, and let Coordinator
                    // cleanly abort the match and return remaining members to InLobby.
                    continue;
                }
                return fail(Failure::PeerLost);
            }
        }
        if (holdRoster) {
            return true;
        }
        steamDegraded_ = false;
        steamDegradedSince_ = 0;
        s_.count = static_cast<uint8_t>(nextCount);
        for (unsigned i = 0; i < wire::kLobbyMax; ++i) {
            s_.members[i] = i < nextCount ? nextMembers[i] : 0;
        }
        s_.verified = 1; // local
        for (unsigned k = 0; k < wire::kLobbyMax; ++k) {
            Peer& p = peers_[k];
            if (!p.id) {
                continue;
            }
            if (!(presentPeers & (1u << k))) {
                closePeer(p);
                continue;
            }
            if (p.verified()) {
                ++s_.verified;
            }
            refreshPeerOptIn(p);
        }
        const uint8_t allMembers = uint8_t((1u << nextCount) - 1u);
        if (matchedMembers != allMembers) {
            for (unsigned i = 0; i < nextCount; ++i) {
                if (matchedMembers & (1u << i)) {
                    continue;
                }
                const Id id = s_.members[i];
                const bool frozenSpecCaptain =
                    wire::isSpectator(room_, s_.context.self) &&
                    id == wire::matchCaptain(room_, s_.context.owner);
                if (started_ && !wire::isSpectator(room_, id) && !frozenSpecCaptain) {
                    // Ignore late-discovered optional Steam members not in the frozen spectator roster.
                    continue;
                }
                for (Peer& free : peers_) {
                    if (!free.id) {
                        free.id = id;
                        refreshPeerOptIn(free);
                        break;
                    }
                }
            }
        }
        return true;
    }

    // === Control, Offer & Snapshot Transmission ===

    bool transmit(Peer& p, const void* data, uint32_t n, wire::Kind kind) noexcept {
        // Sending also implicitly accepts a session, so apply the same consent checks.
        if (!peerOptedIn(p)) {
            return false;
        }
        // Probes keep their MCN1 control channel and opaque echo token. Waiting
        // behind retransmitted snapshots would measure the reliable queue.
        const bool input = kind == wire::Kind::InputBundle;
        const bool ok = api_.SendP2PPacket(
            api_.Networking, p.id, data, n,
            realtime(kind) ? steam::kUnreliableNoDelay : steam::kReliable,
            input ? kInputChannel : kControlChannel);
        if (ok) {
            p.accepted = true;
        }
        return ok;
    }
    template <class T>
    bool transmitIdentity(Peer& p, uint8_t flags = 0) noexcept {
        auto msg = wire::make<T>(s_.context);
        msg.h.flags = flags;
        msg.identity = s_.context.identity;
        return transmit(p, &msg, sizeof(msg), wire::Message<T>::kind);
    }
    static bool realtime(wire::Kind kind) noexcept {
        return kind == wire::Kind::Ping || kind == wire::Kind::Pong || kind == wire::Kind::InputBundle;
    }
    void sendOffer(Peer& p) noexcept {
        auto offer = direct_.offer(p.id);
        // Policy exchange must survive local UDP startup/bind failure.
        offer.h = wire::make<wire::DirectOffer>(s_.context).h;
        offer.policy = uint8_t(policy_);
        if (!direct_.peerPolicyKnown(p.id)) {
            offer.flags |= wire::kRequestOffer;
        }
        p.offered = transmit(p, &offer, sizeof(offer), wire::Kind::DirectOffer);
        p.offerRetryAt = now_ + (p.offerRetries >= 5 ? 5000u : 1500u);
    }
    bool sendEndSignal(Peer& p, wire::Signal action, uint32_t revision, uint32_t serial,
                       uint8_t value, uint32_t frame = 0) noexcept {
        if (s_.context.self != s_.context.owner || !p.verified()) {
            return false;
        }
        const uint32_t endFrame = action == wire::Signal::Results ? frame : 0u;
        auto msg = wire::make<wire::MatchSignal>(s_.context);
        msg.revision = revision;
        msg.serial = serial;
        msg.action = action;
        msg.value = value;
        msg.frame = endFrame;
        p.snapshotRetryAt = now_ + 1500;
        if (!transmit(p, &msg, sizeof(msg), wire::Kind::MatchSignal)) {
            p.needsEnd = true;
            p.endAction = action;
            p.endRevision = revision;
            p.endSerial = serial;
            p.endValue = value;
            p.endFrame = endFrame;
            return false;
        }
        p.needsEnd = false;
        return true;
    }
    bool sendPendingEnd(Peer& p) noexcept {
        return !p.needsEnd || sendEndSignal(p, p.endAction, p.endRevision, p.endSerial, p.endValue,
                                            p.endFrame);
    }
    bool transmitSnapshot(Peer& p, const wire::Room& r) noexcept {
        auto snap = wire::make<wire::LobbySnapshot>(s_.context);
        snap.room = r;
        return transmit(p, &snap, sizeof(snap), wire::Kind::LobbySnapshot);
    }
    bool sendLastCssDraft(Peer& p, const wire::Room& target) noexcept {
        if (target.phase != uint8_t(menu::Phase::LaunchingMatch) || !hasLastCssDraft_ ||
            lastCssDraft_.revision != target.revision || lastCssDraft_.serial >= target.serial) {
            return true;
        }
        return transmitSnapshot(p, lastCssDraft_);
    }
    void sendCurrentSnapshot(Peer& p, bool replayEnd = false) noexcept {
        if (started_) {
            flushSpectatorSnapshot(p, replayEnd);
            return;
        }
        if (s_.context.self != s_.context.owner || !p.verified() ||
            !(room_.flags & wire::kScoped) || !inRoom(p.id)) {
            return;
        }
        p.needsSnapshot = true;
        p.snapshotRetryAt = now_ + 1500;
        // Enforce terminal match signal (Abort/Results) before LobbySnapshot so a guest
        // still stuck in started_ clears transport started_ before accepting the new room.
        if (p.needsEnd) {
            if (lastMatchRevision_ && lastMatchRevision_ < p.endRevision) {
                p.endAction = wire::Signal::Abort;
                p.endRevision = lastMatchRevision_;
                p.endSerial = lastMatchSerial_;
                p.endValue = lastMatchValue_;
                p.endFrame = 0;
            }
            if (!sendPendingEnd(p)) {
                return;
            }
        } else if (replayEnd && lastMatchRevision_) {
            const bool postMatch =
                lastMatchResults_ && room_.phase == uint8_t(menu::Phase::PostMatchMenu) &&
                room_.revision == lastMatchRevision_ + 1;
            const auto action = postMatch ? wire::Signal::Results : wire::Signal::Abort;
            const uint8_t value = postMatch ? uint8_t{0} : lastMatchValue_;
            const uint32_t frame = postMatch ? lastMatchFrame_ : 0u;
            if (!sendEndSignal(p, action, lastMatchRevision_, lastMatchSerial_, value, frame)) {
                return;
            }
        }
        // If replaying LaunchingMatch, send the final authoritative SyncingCss draft
        // first so a guest that missed intermediate picks or stage changes passes
        // deterministic css::resolve() verification before entering LaunchingMatch.
        if (!sendLastCssDraft(p, room_)) {
            return;
        }
        if (transmitSnapshot(p, room_)) {
            p.needsSnapshot = false;
            p.snapshotRetryAt = 0;
        }
    }
    bool flushSpectatorSnapshot(Peer& p, bool forceReplay = false) noexcept {
        if (s_.context.self != s_.context.owner || !p.verified() ||
            !(room_.flags & wire::kScoped) || !wire::isSpectator(room_, p.id)) {
            return true;
        }
        if (forceReplay) {
            p.needsSnapshot = true;
        }
        if (!p.needsEnd && !p.needsSnapshot) {
            return true;
        }
        p.snapshotRetryAt = now_ + 1500;
        if (p.needsEnd && !sendPendingEnd(p)) {
            return false;
        }
        if (p.needsSnapshot) {
            if (!sendLastCssDraft(p, room_) || !transmitSnapshot(p, room_)) {
                return false;
            }
            p.needsSnapshot = false;
            p.snapshotRetryAt = 0;
        }
        return true;
    }
    void advanceDirect() noexcept {
        direct_.setInMatch(started_);
        direct_.advance(now_);
        const bool changed = direct_.takeOfferDirty();
        const bool selfSeated = seatedInRoom(s_.context.self);
        for (auto& p : peers_) {
            if (!p.verified()) {
                continue;
            }
            if (!started_ && (p.needsEnd || p.needsSnapshot) && now_ >= p.snapshotRetryAt) {
                if (!p.needsEnd || sendPendingEnd(p)) {
                    if (p.needsSnapshot) {
                        sendCurrentSnapshot(p);
                    }
                }
            }
            if (!selfSeated || !p.id || p.id == s_.context.self || !seatedInRoom(p.id)) {
                continue;
            }
            if (p.needsSnapshot) {
                if (changed) {
                    p.offered = false;
                }
                continue;
            }
            // Back off, but don't strand a fighter permanently after the fifth
            // missed offer. A newly seated peer can still complete negotiation.
            const bool retryMissing = !direct_.peerPolicyKnown(p.id) && now_ >= p.offerRetryAt;
            if (changed || (!p.offered && now_ >= p.offerRetryAt) || retryMissing) {
                if (retryMissing && !changed && p.offered && p.offerRetries < 5) {
                    ++p.offerRetries;
                }
                sendOffer(p);
            }
        }
    }
    bool sayHello(Peer& p) noexcept {
        if (p.sentHello && (p.verified() || now_ < p.helloReplyAt)) {
            return true;
        }
        const bool ok = transmitIdentity<wire::Hello>(p);
        if (ok) {
            p.sentHello = true;
            p.helloReplyAt = now_ + 1000;
        }
        return ok;
    }

    // === Room Validation, Packet Authorization & Ingress Handler ===

    bool validRoster(const wire::Room& r, bool starting) const noexcept {
        if (!wire::validRoom(r, starting)) {
            return false;
        }
        for (const auto& seat : r.seats) {
            if (seat.role != wire::SeatRole::Human) {
                continue;
            }
            if (!isMember(seat.member)) {
                return false;
            }
        }
        if (!starting && !started_ && s_.context.self == s_.context.owner &&
            r.phase == uint8_t(menu::Phase::InLobby)) {
            for (Id sp : r.spectators) {
                if (sp && !isMember(sp)) {
                    return false;
                }
            }
        }
        return !starting || requiredVerified(r);
    }
    bool acceptRoom(const wire::Room& room) noexcept {
        // An authenticated newer authoritative host snapshot can atomically preempt a
        // guest spectator's stale match revision; fighters remain strictly lockstep-gated.
        const bool specPreempt =
            started_ && s_.context.self != s_.context.owner &&
            wire::isSpectator(room_, s_.context.self) && room.revision > room_.revision;
        if ((started_ && !specPreempt) || !validRoster(room, false) ||
            room.revision < room_.revision) {
            return false;
        }
        if (room.revision == room_.revision) {
            if (room.serial < room_.serial) {
                return false;
            }
            if (room.serial == room_.serial) {
                return !std::memcmp(&room_, &room, sizeof(room));
            }
        }
        if (specPreempt) {
            clearActiveMatch();
        }
        room_ = room;
        if (room.phase != uint8_t(menu::Phase::PostMatchMenu)) {
            clearSpectatorDrain();
        }
        syncDirectPeers();
        return true;
    }
    bool permitted(wire::Kind kind, Id from, Id to) const noexcept {
        const bool toHost = to == s_.context.owner;
        switch (kind) {
        case wire::Kind::Hello:
        case wire::Kind::HelloAck:
            return false; // internal exchanges only
        case wire::Kind::SeatRequest:
        case wire::Kind::ReadyToggle:
            return !started_ && toHost;
        case wire::Kind::LobbySnapshot:
            return !started_ || (from == s_.context.owner && to == s_.context.self &&
                                 to != s_.context.owner && wire::isSpectator(room_, to));
        case wire::Kind::RuleUpdate:
        case wire::Kind::CssCursorUpdate:
        case wire::Kind::CssCommit:
            return !started_;
        case wire::Kind::MatchStartBarrier:
            return validRoster(room_, true);
        case wire::Kind::MatchStartAck:
            return started_ && toHost;
        case wire::Kind::InputBundle:
        case wire::Kind::DesyncNotice:
            return started_ && isMember(from);
        case wire::Kind::SpectatorFrame:
            return (started_ && from == wire::matchCaptain(room_, s_.context.owner) &&
                    wire::isSpectator(room_, to)) ||
                   (!started_ && drainSpecRevision_ && from == drainSpecCaptain_ &&
                    wire::isSpectator(drainSpecRoom_, to));
        default:
            return true;
        }
    }
    bool inputFor(const void* data, Id recipient) const noexcept {
        static_assert(std::is_same_v<decltype(wire::InputBundle::recipient), uint8_t> &&
                      std::is_same_v<decltype(wire::InputBundle::delay), uint8_t>);
        const auto* bytes = static_cast<const uint8_t*>(data);
        return wire::owns(room_, recipient, bytes[offsetof(wire::InputBundle, recipient)]) &&
               bytes[offsetof(wire::InputBundle, delay)] == agreedDelay_;
    }
    const wire::Room* validationRoomFor(const wire::Header& h, const void* data,
                                        size_t n) const noexcept {
        if (!started_ && drainSpecRevision_) {
            if (h.kind == wire::Kind::SpectatorFrame) {
                return &drainSpecRoom_;
            }
            if (h.kind == wire::Kind::MatchSignal && n == sizeof(wire::MatchSignal)) {
                wire::MatchSignal sig{};
                std::memcpy(&sig, data, sizeof(sig));
                if (sig.action == wire::Signal::Prepared && !sig.value &&
                    sig.revision == drainSpecRevision_ &&
                    wire::isSpectator(drainSpecRoom_, h.sender)) {
                    return &drainSpecRoom_;
                }
            }
        }
        return &room_;
    }
    bool usesSteamOnly(TransportPolicy remote) const noexcept {
        return policy_ == TransportPolicy::SteamOnly || remote == TransportPolicy::SteamOnly;
    }
    bool usesPureP2P(TransportPolicy remote) const noexcept {
        return policy_ == TransportPolicy::PureP2P || remote == TransportPolicy::PureP2P;
    }
    bool handle(Peer& p, wire::Packet& packet, bool input, bool udp = false) noexcept {
        const auto& c = s_.context;
        wire::Header h{};
        if (packet.bytes < sizeof(h)) {
            return false;
        }
        std::memcpy(&h, packet.data, sizeof(h));
        const bool isRt = realtime(h.kind);
        if (udp) {
            if (!isRt || peerSteamOnly(p.id)) {
                return false;
            }
        } else if (isRt && isFighterPair(p.id)) {
            const auto st = direct_.peerState(p.id);
            if (usesPureP2P(st.policy) || !st.known) {
                return false;
            }
        }
        const wire::Room* validationRoom = validationRoomFor(h, packet.data, packet.bytes);
        if (!wire::validate(c, p.id, packet.data, packet.bytes, input, validationRoom)) {
            if ((h.kind == wire::Kind::Hello || h.kind == wire::Kind::HelloAck) &&
                h.magic == wire::kMagic && h.lobby == c.lobby && h.sender == p.id &&
                h.matchEpoch == c.epoch && packet.bytes == sizeof(wire::Hello)) {
                if (!room_.revision || isRequiredPeer(p.id)) {
                    s_.failure = Failure::Incompatible;
                }
                restartHandshake(p);
            }
            return false;
        }
        if (h.kind == wire::Kind::Hello) {
            // A verified peer may send an active relay probe or reconnect (flags == 0).
            // Reply Hellos carry kHelloReply and never trigger a reverse Hello, preventing
            // echo loops at any RTT or mid-flight handshake reset.
            const bool isReply = (h.flags & wire::kHelloReply) != 0;
            if (p.verified()) {
                if (isReply) {
                    packet.bytes = 0;
                    return true;
                }
                if (now_ >= p.helloReplyAt) {
                    p.helloReplyAt = now_ + 500;
                    if (!transmitIdentity<wire::Hello>(p, wire::kHelloReply)) {
                        return false;
                    }
                }
            } else if (!sayHello(p)) {
                return false;
            }
            const bool sentAck = transmitIdentity<wire::HelloAck>(p);
            if (!p.verified()) {
                p.sawHello = sentAck;
            } else if (sentAck) {
                // Re-send the authoritative room snapshot (preceded by the last aborted
                // revision if any, so a guest recovering from one-sided metadata loss
                // clears started_ before accepting the new InLobby snapshot).
                sendCurrentSnapshot(p, true);
                if (isFighterPair(p.id) && !p.needsSnapshot) {
                    sendOffer(p);
                }
            }
            packet.bytes = 0;
            return sentAck;
        }
        if (h.kind == wire::Kind::HelloAck) {
            if (!p.sentHello || !p.sawHello) {
                return false;
            }
            if (!p.sawAck) {
                ++s_.verified;
                p.sawAck = true;
                p.helloReplyAt = 0; // Clear initial sayHello backoff so reconnect Hellos reply immediately.
                if (p.needsSnapshot) {
                    sendCurrentSnapshot(p, true);
                } else if (p.needsEnd) {
                    sendPendingEnd(p);
                }
                if (isFighterPair(p.id)) {
                    direct_.track(p.id, now_);
                    if (!p.needsSnapshot) {
                        sendOffer(p);
                    }
                }
            }
            packet.bytes = 0;
            return true;
        }
        if (!p.verified() || !permitted(h.kind, p.id, c.self)) {
            return false;
        }
        if (h.kind == wire::Kind::DirectOffer) {
            if (isFighterPair(p.id)) {
                wire::DirectOffer offer{};
                packet.copy(offer);
                // Two guests can receive their seating snapshots at different times.
                // Reply once to a new negotiation even when our own send succeeded.
                const bool reply = (offer.flags & wire::kRequestOffer) != 0;
                direct_.onOffer(p.id, offer);
                if (reply && !p.needsSnapshot && now_ >= p.offerReplyAt) {
                    p.offerReplyAt = now_ + 500;
                    sendOffer(p);
                }
            }
            packet.bytes = 0;
            return true;
        }
        if (h.kind == wire::Kind::LobbySnapshot) {
            wire::LobbySnapshot snap{};
            return packet.copy(snap) && acceptRoom(snap.room);
        }
        if (input && !inputFor(packet.data, c.self)) {
            return false;
        }
        if (h.kind == wire::Kind::MatchStartBarrier) {
            const uint8_t delay = packet.data[offsetof(wire::MatchStartBarrier, delayFrames)];
            if (started_ && agreedDelay_ != delay) {
                return false;
            }
            if (!started_) {
                hasMatchRefresh_ = false;
                lastMatchRefreshAt_ = 0;
            }
            agreedDelay_ = delay;
            started_ = true;
        }
        return true;
    }
    bool hasPolicyConflict(TransportPolicy remote) const noexcept {
        if (remote == TransportPolicy::Smart) {
            return false;
        }
        // A Smart host must also gate a Pure/Steam-only pair of guests.
        const auto conflict = remote == TransportPolicy::SteamOnly ? TransportPolicy::PureP2P
                                                                   : TransportPolicy::SteamOnly;
        if (policy_ == conflict) {
            return true;
        }
        for (const auto& p : peers_) {
            if (p.verified() && p.id && p.id != s_.context.self && seatedInRoom(p.id) &&
                direct_.peerState(p.id).policy == conflict) {
                return true;
            }
        }
        return false;
    }

public:
    // === Public Transport Policy, Route & Diagnostics Queries ===

    SteamTransport() = default;
    explicit SteamTransport(const steam::Api& api) noexcept : api_(api) {
    }
    SteamTransport(const SteamTransport&) = delete;
    SteamTransport& operator=(const SteamTransport&) = delete;
    ~SteamTransport() override {
        leave();
        // Process shutdown fallback. Normally keep the object alive until Off.
        if (waiting_) {
            api_.UnregisterCallResult(waiting_, call_);
        }
    }
    bool draining() noexcept {
        if (s_.state == State::Draining && !direct_.draining() && !waiting_) {
            s_.state = State::Off;
        }
        return s_.state == State::Draining;
    }
    void setPolicy(TransportPolicy policy) noexcept {
        if (policy <= TransportPolicy::SteamOnly &&
            (s_.state == State::Off || s_.state == State::Idle || s_.state == State::Draining)) {
            policy_ = policy;
        }
    }
    TransportPolicy policy() const noexcept {
        return policy_;
    }
    bool isFighterPair(Id id) const noexcept {
        return id && id != s_.context.self && seatedInRoom(s_.context.self) && seatedInRoom(id);
    }
    bool fightersVerified(const wire::Room& r) const noexcept {
        return requiredVerified(r);
    }
    bool peerPolicyKnown(Id id) noexcept {
        return direct_.peerPolicyKnown(id);
    }
    TransportPolicy peerPolicy(Id id) noexcept {
        return direct_.peerPolicy(id);
    }
    bool peerSteamOnly(Id id) noexcept {
        return usesSteamOnly(direct_.peerPolicy(id));
    }
    bool peerRequiresDirect(Id id) noexcept {
        return isFighterPair(id) && usesPureP2P(direct_.peerPolicy(id));
    }
    bool peerPolicyIncompatible(Id id) noexcept {
        return isFighterPair(id) && hasPolicyConflict(direct_.peerState(id).policy);
    }
    bool peerDirectReady(Id id) noexcept {
        if (policy_ == TransportPolicy::SteamOnly) {
            return false;
        }
        const auto st = direct_.peerState(id);
        return !usesSteamOnly(st.policy) && isUdpRoute(st.route);
    }
    bool peerDirectFailed(Id id) noexcept {
        return direct_.failed(id);
    }
    bool peerDirectDiag(Id id, DirectDiag& out) const noexcept {
        return direct_.diag(id, out);
    }
    struct PeerLinkInfo {
        bool fighterPair{};
        bool directReady{};
        bool policyKnown{};
        bool remoteSteamOnly{};
        bool policyIncompatible{};
        bool requiresDirect{};
        bool directFailed{};
        LinkRoute route = LinkRoute::Unknown;
    };
    PeerLinkInfo peerLinkInfo(Id id) noexcept {
        PeerLinkInfo out{};
        out.fighterPair = isFighterPair(id);
        if (!out.fighterPair) {
            return out;
        }
        const auto st = direct_.peerState(id);
        out.policyKnown = st.known;
        out.remoteSteamOnly = st.known && st.policy == TransportPolicy::SteamOnly;
        out.directReady = !usesSteamOnly(st.policy) && isUdpRoute(st.route);
        if (out.directReady && verifiedInRoster(id)) {
            out.route = st.route;
        }
        out.requiresDirect = usesPureP2P(st.policy);
        out.directFailed = direct_.failed(id);
        out.policyIncompatible = hasPolicyConflict(st.policy);
        return out;
    }
    LinkRoute peerRoute(Id id, steam::SessionState* details = nullptr) noexcept {
        if (!verifiedInRoster(id)) {
            return LinkRoute::Unknown;
        }
        const auto st = direct_.peerState(id);
        const auto route = usesSteamOnly(st.policy) ? LinkRoute::Unknown : st.route;
        const bool requiresDirect = usesPureP2P(st.policy) && isFighterPair(id);
        if (isUdpRoute(route) || requiresDirect) {
            return route;
        }
        steam::SessionState state{};
        if (!api_.GetP2PSessionState(api_.Networking, id, &state) || !state.active) {
            return LinkRoute::Unknown;
        }
        if (details) {
            *details = state;
        }
        return state.relay ? LinkRoute::SteamRelay : LinkRoute::SteamDirect;
    }
#ifdef MBAACC_NETPLAY_TEST
    DirectUdp& testDirect() noexcept {
        return direct_;
    }
#endif

    // === Public Frame Pump, Session Control, Send & Poll API ===

    const Status& status() const override {
        return s_;
    }
    // Shared across all poll calls in one outer tick, including rejected
    // datagrams. Always try control before redundant inputs. The coordinator
    // delivers at most 24 packets. Do not consume and drop the freshest input
    // after eight older ones when a frame stalls.
    void beginFrame(uint64_t now) noexcept {
        now_ = now;
        bounded_ = true;
        matchRosterCurrent_ = false;
        drainRemaining_ = 96;
        queue_ = 0;
        tickDirect_ = true;
        resetDirectBudget_ = true;
        if (draining() || s_.state != State::Connected) {
            return;
        }
        if (started_) {
            const bool due = !hasMatchRefresh_ || now < lastMatchRefreshAt_ ||
                             now - lastMatchRefreshAt_ >= kMatchRefreshMs;
            if (due) {
                if (!refresh()) {
                    return;
                }
                hasMatchRefresh_ = true;
                lastMatchRefreshAt_ = now;
            } else if (!gate_.enabled()) {
                fail(Failure::Scope);
                return;
            }
        } else {
            hasMatchRefresh_ = false;
            lastMatchRefreshAt_ = 0;
            if (!refresh()) {
                return;
            }
        }
        // One authoritative Steam roster per serialized match pump (refreshed at 4 Hz
        // during active matches). Callbacks still refresh independently, and every packet
        // still checks opt-in, identity, ownership, revision and epoch.
        matchRosterCurrent_ = started_;
        for (auto& p : peers_) {
            p.controlCount = 0;
            if (!p.id) {
                continue;
            }
            bool optedChecked = false;
            if (p.verified()) {
                optedChecked = true;
                if (!peerOptedIn(p)) {
                    restartHandshake(p);
                    continue;
                }
            }
            if (!p.retryAt || now < p.retryAt || (!optedChecked && !peerOptedIn(p))) {
                continue;
            }
            if (peerHealthyDirectInMatch(p)) {
                p.retryAt = 0;
                p.retries = 0;
                continue;
            }
            if (p.retries >= 3) {
                if (!isRequiredPeer(p.id)) {
                    restartHandshake(p);
                    continue;
                }
                return reset(p.id == s_.context.owner ? Failure::OwnerLeft : Failure::PeerLost);
            }
            if (!p.retries && api_.AllowP2PPacketRelay) {
                api_.AllowP2PPacketRelay(api_.Networking, true);
            }
            ++p.retries;
            p.retryAt = now + (500u << p.retries);
            if (transmitIdentity<wire::Hello>(p)) {
                p.sentHello = true;
            }
        }
    }
    // Borrowed on the callback thread while the private lobby is connected.
    const steam::Api* avatarClient() const noexcept {
        return s_.state == State::Connected && api_.hasAvatars() ? &api_ : nullptr;
    }
    const wire::Room& room() const noexcept {
        return room_;
    }
    bool lastSendTransient() const noexcept {
        return lastSendTransient_;
    }
    // Borrowed view only for one synchronous read. Never reuse it across transport work.
    bool refreshRoster() noexcept {
        return refresh();
    }
    bool verified(Id id) noexcept {
        return refresh() && verifiedInRoster(id);
    }
    bool verifiedInRoster(Id id) const noexcept {
        const Peer* p = findPeer(id);
        return p && p->verified();
    }
    bool open(Gate gate, const wire::Identity& identity) override {
        if (draining() || s_.state != State::Off || !gate.enabled() || !wire::validIdentity(identity) ||
            std::memcmp(identity.exeSha256, kExeSha256, 32)) {
            return false;
        }
        if (!api_.complete() && !steam::Api::bindLoaded(api_)) {
            return false;
        }
        if (!api_.ready()) {
            return false;
        }
        gate_ = gate;
        s_ = {};
        s_.context.self = api_.GetSteamID(api_.User);
        if (!userId(s_.context.self)) {
            return false;
        }
        s_.context.identity = identity;
        s_.state = State::Idle;
        registered_ = true;
        for (Callback* cb : listeners_) {
            api_.RegisterCallback(cb, cb->id);
        }
        return true;
    }
    bool create(Visibility visibility, uint64_t epoch) override {
        if (!active() || s_.state != State::Idle || !epoch ||
            visibility > Visibility::FriendsOnly) {
            return false;
        }
        s_.context.owner = s_.context.self;
        s_.context.epoch = epoch;
        const int type = visibility == Visibility::Private ? steam::kPrivate : steam::kFriendsOnly;
        return waitFor(created_, api_.CreateLobby(api_.Matchmaking, type, wire::kLobbyMax),
                       State::Creating);
    }
    bool join(Id lobby) override {
        if (!active() || s_.state != State::Idle || !lobbyId(lobby)) {
            return false;
        }
        pendingLobby_ = lobby;
        s_.state = State::Inspecting;
        return api_.RequestLobbyData(api_.Matchmaking, lobby) || fail(Failure::Lobby);
    }
    bool joiningOrIn(Id lobby) const noexcept {
        return lobby && (s_.context.lobby == lobby ||
                         ((s_.state == State::Inspecting || s_.state == State::Joining) &&
                          pendingLobby_ == lobby));
    }
    bool joinCode(const char* code, bool inspected = false) {
        Id id = 0;
        if (!decodeRoomCode(code, id)) {
            return false;
        }
        // An invitation already fetched the lobby data. Reuse it when still
        // cached. Both paths recheck the owner and epoch after LobbyEnter.
        Id owner{}, epoch{};
        if (!inspected) {
            return join(id);
        }
        if (!active() || s_.state != State::Idle || !lobbyId(id)) {
            return false;
        }
        if (!readMarker(api_, id, owner, epoch)) {
            return join(id);
        }
        pendingLobby_ = id;
        return enterInspected();
    }
    bool invite(Id peer) override {
        return refresh() && !started_ && userId(peer) && !isMember(peer) &&
               s_.count < wire::kLobbyMax &&
               api_.InviteUserToLobby(api_.Matchmaking, s_.context.lobby, peer);
    }
    bool inviteDialog() {
        if (!refresh() || started_ || s_.count >= wire::kLobbyMax) {
            return false;
        }
        api_.ActivateGameOverlayInviteDialog(api_.Friends, s_.context.lobby);
        return true;
    }
    bool setJoinable(bool value) override {
        return refresh() && s_.context.self == s_.context.owner && (!value || !started_) &&
               api_.SetLobbyJoinable(api_.Matchmaking, s_.context.lobby, value);
    }
    // Borrowed names are for immediate copying only. Legacy session state has
    // relay and queue details. Measure RTT separately with MCN1 Ping/Pong.
    const char* persona(Id member) noexcept {
        return refresh() ? rosterPersona(member) : nullptr;
    }
    const char* rosterPersona(Id member) const noexcept {
        if (!isMember(member)) {
            return nullptr;
        }
        if (member == s_.context.self) {
            return api_.GetPersonaName(api_.Friends);
        }
        return api_.GetFriendPersonaName(api_.Friends, member);
    }
    bool sessionState(Id id, steam::SessionState& result) noexcept {
        result = {};
        return verified(id) && api_.GetP2PSessionState(api_.Networking, id, &result);
    }
    void allowSpectatorDrain(const wire::Room& frozen, Id captain) noexcept {
        drainSpecRoom_ = frozen;
        drainSpecRevision_ = frozen.revision;
        drainSpecCaptain_ = captain;
    }
    void clearSpectatorDrain() noexcept {
        drainSpecRevision_ = 0;
        drainSpecCaptain_ = 0;
        drainSpecRoom_ = {};
    }
    // Serialized coordinator calls this only after synchronized Results or
    // Abort. Old input epochs are rejected when the next revision is installed.
    bool finishMatch(uint32_t revision) noexcept {
        if (s_.state != State::Connected || revision != room_.revision ||
            !(room_.flags & wire::kScoped)) {
            return false;
        }
        clearActiveMatch();
        return true;
    }
    bool setRoom(const wire::Room& room) override {
        if (!refresh() || s_.context.self != s_.context.owner || !acceptRoom(room)) {
            return false;
        }
        if (room.phase == uint8_t(menu::Phase::SyncingCss)) {
            lastCssDraft_ = room;
            hasLastCssDraft_ = true;
        } else if (room.phase != uint8_t(menu::Phase::LaunchingMatch) ||
                   room.revision != lastCssDraft_.revision) {
            lastCssDraft_ = {};
            hasLastCssDraft_ = false;
        }
        if (room.phase == uint8_t(menu::Phase::SyncingCss) ||
            room.phase == uint8_t(menu::Phase::LaunchingMatch)) {
            clearLastMatch();
        }
        return true;
    }
    bool send(Id to, const void* data, size_t n) override {
        lastSendTransient_ = false;
        if (!data || n < sizeof(wire::Header) || n > wire::kMaxBytes) {
            return false;
        }
        wire::Header h{};
        std::memcpy(&h, data, sizeof(h));
        const bool input = h.kind == wire::Kind::InputBundle;
        const bool matchFast =
            useMatchRoster() && (realtime(h.kind) || h.kind == wire::Kind::SpectatorFrame);
        if (!matchFast && !refresh()) {
            return false;
        }
        Peer* p = findPeer(to);
        if (!p) {
            return false;
        }
        const wire::Room* validationRoom = validationRoomFor(h, data, n);
        if (!wire::validate(s_.context, s_.context.self, data, n, input, validationRoom)) {
            return false;
        }
        if (h.kind == wire::Kind::MatchStartBarrier &&
            (!p->verified() || !requiredVerified(room_)) && validRoster(room_, false)) {
            lastSendTransient_ = true;
            return false;
        }
        if (!permitted(h.kind, s_.context.self, to)) {
            return false;
        }
        if (h.kind == wire::Kind::MatchSignal && s_.context.self == s_.context.owner) {
            wire::MatchSignal sig{};
            std::memcpy(&sig, data, sizeof(sig));
            if (sig.action == wire::Signal::Abort || sig.action == wire::Signal::Results) {
                const uint32_t sigFrame = sig.action == wire::Signal::Results ? sig.frame : 0u;
                if (started_) {
                    lastMatchRevision_ = sig.revision;
                    lastMatchSerial_ = sig.serial;
                    lastMatchValue_ = sig.value;
                    lastMatchFrame_ = sigFrame;
                    lastMatchResults_ = (sig.action == wire::Signal::Results);
                } else if (sig.action == wire::Signal::Abort && lastMatchRevision_) {
                    // Host left PostMatchMenu for InLobby after a started_ match ended with
                    // Results. Keep lastMatchRevision_ and downgrade replay to Abort so a
                    // peer still stuck in started_ at lastMatchRevision_ exits cleanly.
                    lastMatchValue_ = sig.value;
                    lastMatchFrame_ = 0;
                    lastMatchResults_ = false;
                }
                auto queueEnd = [&]() noexcept {
                    if (!started_ && lastMatchRevision_ && lastMatchRevision_ < sig.revision) {
                        // Preserve the completed match revision over a newer PostMatchMenu
                        // Abort so a peer still stuck in started_ clears started_ first.
                        p->needsEnd = true;
                        p->endAction = wire::Signal::Abort;
                        p->endRevision = lastMatchRevision_;
                        p->endSerial = lastMatchSerial_;
                        p->endValue = sig.value;
                        p->endFrame = 0;
                    } else if (p->needsEnd && !started_ && p->endRevision < sig.revision) {
                        p->endAction = wire::Signal::Abort;
                        p->endValue = sig.value;
                        p->endFrame = 0;
                    } else {
                        p->needsEnd = true;
                        p->endAction = sig.action;
                        p->endRevision = sig.revision;
                        p->endSerial = sig.serial;
                        p->endValue = sig.value;
                        p->endFrame = sigFrame;
                    }
                    p->snapshotRetryAt = now_ + 1500;
                };
                if (!p->verified() || !peerOptedIn(*p)) {
                    if (p->verified()) {
                        restartHandshake(*p);
                    }
                    queueEnd();
                    return true;
                }
                if (p->needsEnd && !started_ && p->endRevision < sig.revision) {
                    sendEndSignal(*p, wire::Signal::Abort, p->endRevision, p->endSerial,
                                  sig.value);
                    return true;
                }
                if (!transmit(*p, data, static_cast<uint32_t>(n), h.kind)) {
                    queueEnd();
                    return true;
                }
                p->needsEnd = false;
                return true;
            }
        }
        if ((h.kind == wire::Kind::CssCursorUpdate || h.kind == wire::Kind::CssCommit) &&
            s_.context.self == s_.context.owner && (p->needsSnapshot || p->needsEnd)) {
            // Suppress incremental host CSS deltas while an authoritative snapshot is pending;
            // publishDraft() / sendCurrentSnapshot() delivers the full authoritative room.
            return true;
        }
        if (h.kind == wire::Kind::LobbySnapshot) {
            if (std::memcmp(static_cast<const uint8_t*>(data) + offsetof(wire::LobbySnapshot, room),
                            &room_, sizeof(room_))) {
                return false;
            }
            // permitted(LobbySnapshot) already guarantees !started_.
            // Defer delivery if a peer is unverified, lost optedIn metadata,
            // or still owes a pending Abort/Results signal.
            if (!p->verified() || !peerOptedIn(*p)) {
                if (p->verified()) {
                    restartHandshake(*p);
                }
                p->needsSnapshot = true;
                p->snapshotRetryAt = now_ + 1500;
                return true;
            }
            if ((p->needsEnd && !sendPendingEnd(*p)) ||
                (p->needsSnapshot && !sendLastCssDraft(*p, room_)) ||
                !transmit(*p, data, static_cast<uint32_t>(n), h.kind)) {
                p->needsSnapshot = true;
                p->snapshotRetryAt = now_ + 1500;
                return true;
            }
            p->needsSnapshot = false;
            p->snapshotRetryAt = 0;
            if (!p->offered && isFighterPair(to)) {
                sendOffer(*p);
            }
            return true;
        } else if (!p->verified()) {
            lastSendTransient_ = true;
            return false;
        } else if ((h.kind == wire::Kind::SeatRequest || h.kind == wire::Kind::ReadyToggle ||
                    h.kind == wire::Kind::CssCursorUpdate || h.kind == wire::Kind::CssCommit ||
                    h.kind == wire::Kind::MatchStartAck || h.kind == wire::Kind::MatchSignal) &&
                   !peerOptedIn(*p)) {
            // Mirror beginFrame()'s opt-in-loss reset so control sends immediately
            // trigger handshake recovery and report a transient submission failure.
            restartHandshake(*p);
            lastSendTransient_ = true;
            return false;
        }
        if (input && !inputFor(data, to)) {
            return false;
        }
        if (h.kind == wire::Kind::MatchStartBarrier) {
            if (wire::isSpectator(room_, to) && !flushSpectatorSnapshot(*p, true)) {
                lastSendTransient_ = true;
                return false;
            }
            if (p->needsEnd) {
                return false;
            }
            const uint8_t delay =
                static_cast<const uint8_t*>(data)[offsetof(wire::MatchStartBarrier, delayFrames)];
            if (started_ && agreedDelay_ != delay) {
                return false;
            }
            if (!started_ && !setJoinable(false)) {
                return false;
            }
            agreedDelay_ = delay;
        }
        if (h.kind == wire::Kind::DirectOffer) {
            return false; // Only the internal offer may disclose local candidates.
        }
        if (realtime(h.kind) && isFighterPair(to)) {
            const auto st = direct_.peerState(to);
            const bool requiresDirect = usesPureP2P(st.policy);
            if (!usesSteamOnly(st.policy) && isUdpRoute(st.route)) {
                if (!peerOptedIn(*p)) {
                    return false;
                }
                if (direct_.sendData(to, data, n)) {
                    return true;
                }
                if (requiresDirect) {
                    return false;
                }
                // Smart mode: fall back to Steam immediately if UDP send fails.
            } else if (requiresDirect || !st.known) {
                return false;
            }
        }
        if (!transmit(*p, data, static_cast<uint32_t>(n), h.kind)) {
            lastSendTransient_ = true;
            return false;
        }
        if (h.kind == wire::Kind::MatchStartBarrier) {
            if (!started_) {
                hasMatchRefresh_ = false;
                lastMatchRefreshAt_ = 0;
            }
            started_ = true;
            clearLastMatch();
        }
        return true;
    }
    // Call even in the lobby to progress handshakes and detect host departure.
    // Rotate control, direct UDP and Steam input. The game pumps callbacks.
    bool poll(Id& from, wire::Packet& out) override {
        out.bytes = 0;
        from = 0;
        if (draining() || (!useMatchRoster() && !refresh())) {
            return false;
        }
        if (!bounded_) {
            now_ = GetTickCount64();
            tickDirect_ = true;
            resetDirectBudget_ = true;
        }
        if (tickDirect_) {
            direct_.receiveNow(now_, resetDirectBudget_);
            resetDirectBudget_ = false;
            if (!direct_.hasPendingData()) {
                tickDirect_ = false;
                advanceDirect();
            }
        }
        if (s_.verified < s_.count) {
            for (Peer& p : peers_) {
                if (p.id && !p.verified()) {
                    sayHello(p);
                }
            }
        }
        wire::Packet packet;
        unsigned empty = 0;
        for (unsigned budget = 0; budget < 48 && empty < 3; ++budget) {
            if (bounded_ && !drainRemaining_) {
                break;
            }
            unsigned source = queue_;
            if (tickDirect_ && direct_.hasPendingData()) {
                // Validate queued UDP Data before advanceDirect() checks the 3s liveness
                // deadline so a scene-load stall cannot spuriously tear down a live link.
                source = 1;
            } else {
                if (tickDirect_) {
                    tickDirect_ = false;
                    advanceDirect();
                }
                queue_ = (queue_ + 1) % 3;
            }
            if (source == 1) {
                Id sender{};
                if (!direct_.pollData(sender, packet)) {
                    ++empty;
                    continue;
                }
                empty = 0;
                if (bounded_) {
                    --drainRemaining_;
                }
                auto* p = optedPeer(sender);
                const bool input = packet.data[offsetof(wire::Header, kind)] ==
                                   uint8_t(wire::Kind::InputBundle);
                if (!p || !p->verified() || !handle(*p, packet, input, true)) {
                    ++s_.rejected;
                    if (tickDirect_) {
                        direct_.receiveNow(now_, false);
                    }
                    continue;
                }
                // Only accepted, authenticated MCN1 traffic can extend UDP health.
                direct_.receivedData(sender);
                out.bytes = packet.bytes;
                std::memcpy(out.data, packet.data, packet.bytes);
                from = sender;
                return true;
            }
            const bool input = source == 2;
            const int channel = input ? kInputChannel : kControlChannel;
            uint32_t announced = 0;
            if (!api_.IsP2PPacketAvailable(api_.Networking, &announced, channel)) {
                ++empty;
                continue;
            }
            empty = 0;
            if (bounded_) {
                --drainRemaining_;
            }
            Id sender = 0;
            uint32_t read = 0;
            // The legacy API consumes and truncates oversized packets. Reject the
            // entire datagram, including a potentially valid-looking prefix.
            if (!api_.ReadP2PPacket(api_.Networking, packet.data, sizeof(packet.data), &read,
                                    &sender, channel) ||
                announced != read || read > wire::kMaxBytes || read < sizeof(wire::Header)) {
                ++s_.rejected;
                continue;
            }
            packet.bytes = static_cast<uint16_t>(read);
            Peer* p = optedPeer(sender);
            // ReadP2PPacket supplies the identity. An untrusted Header
            // can never grant membership, reset a retry or open a session.
            if (!p || !p->accepted || (bounded_ && !input && ++p->controlCount > 32) ||
                !handle(*p, packet, input)) {
                ++s_.rejected;
                continue;
            }
            p->retryAt = 0;
            p->retries = 0;
            if (!packet.bytes) {
                continue;
            }
            out.bytes = packet.bytes;
            std::memcpy(out.data, packet.data, packet.bytes);
            from = sender;
            return true;
        }
        if (tickDirect_) {
            tickDirect_ = false;
            advanceDirect();
        }
        return false;
    }
    void endFrame() noexcept {
        matchRosterCurrent_ = false;
    }
    void endPoll() noexcept {
        if (tickDirect_) {
            tickDirect_ = false;
            advanceDirect();
        }
    }
    void leave() override {
        if (!draining() && s_.state != State::Off) {
            reset(Failure::None);
        }
    }
};
} // namespace netplay::transport
