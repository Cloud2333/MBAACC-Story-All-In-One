// x86 MSVC, same headers and link options as the proxy. All native data is synthetic.
#define MBAACC_NETPLAY_TEST
#include "../../source/runtime/hook.cpp"
#include <deque>
#include <cstdlib>
#include <fstream>

namespace {
namespace rb = netplay::rollback;
namespace nb = netplay::bridge;
namespace host = rollback_host;
using nb::Word;
#define REQUIRE(x) do { if (!(x)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #x); std::exit(1); } } while (false)

// Two real coordinators sharing an in-process Steam control queue. UDP is
// limited to loopback. Drive create, invite, verification, seating and pings.
namespace transport_test {
using namespace netplay;
using namespace netplay::transport;
constexpr Id ownerId = 0x0110000100000001ull, guestId = ownerId + 1;
constexpr Id lobby = 0x0184000000000001ull;
struct Client {
    Id id{};
    Client* other{};
    std::deque<wire::Packet> inbox;
    std::string marker, epoch;
    unsigned offers{}, steamPings{}, steamInputs{}, rosterQueries{};
    bool relay{}, allow{};
    unsigned dropOffers{};
    static inline steam::CallbackBase* result{};
    static inline steam::Call call{};
    static Client& get(void* p) { return *static_cast<Client*>(p); }
    steam::Api api();
};

template <steam::Call CreateCall, steam::Call JoinCall>
steam::Api makeBaseSteamApi(void* ctx) {
    steam::Api a{};
    a.Networking = a.Matchmaking = a.User = a.Utils = a.Friends = ctx;
    a.GetAppID = [](void*) { return steam::kAppId; };
    a.BLoggedOn = [](void*) { return true; };
    a.RegisterCallback = [](steam::CallbackBase*, int) {};
    a.UnregisterCallback = [](steam::CallbackBase*) {};
    a.RegisterCallResult = [](steam::CallbackBase* cb, steam::Call c) {
        Client::result = cb;
        Client::call = c;
    };
    a.UnregisterCallResult = [](steam::CallbackBase*, steam::Call) {};
    a.CreateLobby = [](void*, int, int) { return steam::Call{CreateCall}; };
    a.JoinLobby = [](void*, Id) { return steam::Call{JoinCall}; };
    a.LeaveLobby = [](void*, Id) {};
    a.RequestLobbyData = [](void*, Id) { return true; };
    a.InviteUserToLobby = [](void*, Id, Id) { return true; };
    a.GetLobbyOwner = [](void*, Id) { return ownerId; };
    a.SetLobbyJoinable = [](void*, Id, bool) { return true; };
    a.GetPersonaName = [](void*) { return "local"; };
    a.GetFriendPersonaName = [](void*, Id) { return "remote"; };
    a.ActivateGameOverlayInviteDialog = [](void*, Id) {};
    a.AcceptP2PSessionWithUser = a.CloseP2PSessionWithUser = [](void*, Id) { return true; };
    a.CloseP2PChannelWithUser = [](void*, Id, int) { return true; };
    a.AllowP2PPacketRelay = [](void*, bool) { return true; };
    a.GetP2PSessionState = [](void*, Id, steam::SessionState* st) {
        st->active = 1;
        st->relay = 0;
        return true;
    };
    return a;
}

steam::Api Client::api() {
    auto a = makeBaseSteamApi<1, 2>(this);
    a.GetSteamID = [](void* p) { return get(p).id; };
    a.GetNumLobbyMembers = [](void* p, Id) { ++get(p).rosterQueries; return 2; };
    a.GetLobbyMemberByIndex = [](void*, Id, int i) { return i ? guestId : ownerId; };
    a.GetLobbyData = [](void* p, Id, const char*) {
        auto& c = get(p);
        return (c.id == ownerId ? c : *c.other).marker.c_str();
    };
    a.SetLobbyData = [](void* p, Id, const char* key, const char* value) {
        if (!std::strcmp(key, kRoomKey)) get(p).marker = value;
        return true;
    };
    a.GetLobbyMemberData = [](void* p, Id, Id id, const char*) {
        auto& c = get(p);
        return (c.id == id ? c : *c.other).epoch.c_str();
    };
    a.SetLobbyMemberData = [](void* p, Id, const char*, const char* value) { get(p).epoch = value; };
    a.AllowP2PPacketRelay = [](void* p, bool allow) { get(p).allow = allow; return true; };
    a.GetP2PSessionState = [](void* p, Id, steam::SessionState* state) {
        state->active = 1;
        state->relay = get(p).relay;
        return true;
    };
    a.SendP2PPacket = [](void* p, Id id, const void* src, uint32_t n, int, int channel) {
        auto& c = get(p);
        REQUIRE(id == c.other->id && n <= wire::kMaxBytes);
        wire::Packet packet{};
        packet.bytes = uint16_t(n);
        std::memcpy(packet.data, src, n);
        wire::InputBundle input{};
        if (packet.copy(input)) {
            REQUIRE(channel == kInputChannel);
            ++c.steamInputs;
        } else {
            REQUIRE(channel == kControlChannel);
        }
        wire::DirectOffer offer{};
        if (packet.copy(offer)) {
            ++c.offers;
            if (c.offers <= c.dropOffers) return true;
        }
        wire::Ping ping{};
        if (packet.copy(ping)) ++c.steamPings;
        c.other->inbox.push_back(packet);
        return true;
    };
    a.IsP2PPacketAvailable = [](void* p, uint32_t* bytes, int channel) {
        auto& q = get(p).inbox;
        wire::InputBundle input{};
        if (q.empty() || (channel == kInputChannel) != q.front().copy(input)) return false;
        *bytes = q.front().bytes;
        return true;
    };
    a.ReadP2PPacket = [](void* p, void* dst, uint32_t cap, uint32_t* bytes, Id* from, int) {
        auto& c = get(p);
        REQUIRE(!c.inbox.empty() && cap >= c.inbox.front().bytes);
        *from = c.other->id;
        *bytes = c.inbox.front().bytes;
        std::memcpy(dst, c.inbox.front().data, *bytes);
        c.inbox.pop_front();
        return true;
    };
    REQUIRE(a.complete());
    return a;
}

struct StunServer {
    SOCKET sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    uint16_t port{}, observedPort{};
    StunServer() {
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        int n = sizeof(addr);
        DWORD timeout = 500;
        REQUIRE(sock != INVALID_SOCKET && !::bind(sock, reinterpret_cast<sockaddr*>(&addr), n));
        REQUIRE(!getsockname(sock, reinterpret_cast<sockaddr*>(&addr), &n));
        REQUIRE(!setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&timeout), 4));
        port = ntohs(addr.sin_port);
    }
    ~StunServer() { closesocket(sock); }
    void reply(unsigned mappedPort) {
        // Only local datagrams. The synthetic TEST-NET address is never contacted.
        sockaddr_in sender{};
        int n = sizeof(sender);
        uint8_t bytes[32]{};
        REQUIRE(recvfrom(sock, reinterpret_cast<char*>(bytes), 32, 0,
                         reinterpret_cast<sockaddr*>(&sender), &n) == 20);
        observedPort = ntohs(sender.sin_port);
        if (!mappedPort) return;
        bytes[0] = 1;
        bytes[3] = 12;
        bytes[21] = 1;
        bytes[23] = 8;
        bytes[25] = 1;
        bytes[26] = uint8_t(mappedPort >> 8);
        bytes[27] = uint8_t(mappedPort);
        bytes[28] = 192;
        bytes[30] = 2;
        bytes[31] = 1;
        REQUIRE(sendto(sock, reinterpret_cast<const char*>(bytes), 32, 0,
                       reinterpret_cast<sockaddr*>(&sender), n) == 32);
    }
};

void recoverMapping() {
    DirectUdp d;
    d.disableStun();
    REQUIRE(d.open(lobby, ownerId, 100, TransportPolicy::Smart));
    StunServer primary, peer;
    d.testStun(primary.port);
    d.enableTestSymRefresh();
    const auto wan = uint8_t(LinkRoute::UdpWan);
    d.setTestNat(wire::NatKind::SymmetricSeq, 1, {4, wan, 30001, {192, 0, 2, 1}}, 100);
    d.track(guestId, 100);
    auto remote = wire::make<wire::DirectOffer>({lobby, ownerId, guestId, 100, {}});
    remote.udpToken = 33;
    remote.count = 1;
    remote.flags = wire::packNatFlags(wire::NatKind::Cone, 0);
    remote.endpoints[0] = {4, wan, peer.port, {127, 0, 0, 1}};
    d.onOffer(guestId, remote);
    REQUIRE(d.takeOfferDirty());
    d.dropTestTraffic(true);
    d.tick(100);
    d.tick(2310); // No replies on the old path, request a fresh binding.
    d.dropTestTraffic(false);
    d.tick(2330);
    primary.reply(30123);
    d.tick(2350);
    REQUIRE(d.takeOfferDirty());
    d.tick(2370);
    sockaddr_in sender{};
    int n = sizeof(sender);
    udp::Datagram packet{};
    const int bytes = recvfrom(peer.sock, reinterpret_cast<char*>(&packet), sizeof(packet), 0,
                               reinterpret_cast<sockaddr*>(&sender), &n);
    REQUIRE(bytes == int(sizeof(udp::Header) + sizeof(udp::Probe)));
    REQUIRE(packet.h.kind == udp::Kind::Probe && packet.h.authToken == remote.udpToken);
    REQUIRE(ntohs(sender.sin_port) == primary.observedPort && primary.observedPort != d.localPort());
    packet.h.kind = udp::Kind::ProbeAck;
    packet.h.sender = guestId;
    packet.h.authToken = d.offer(guestId).udpToken;
    REQUIRE(sendto(peer.sock, reinterpret_cast<const char*>(&packet), bytes, 0,
                   reinterpret_cast<sockaddr*>(&sender), n) == bytes);
    d.tick(2390);
    DirectDiag diag{};
    REQUIRE(d.diag(guestId, diag) && diag.adopted && diag.established && diag.rxAcks == 1);
    REQUIRE(d.route(guestId) == LinkRoute::UdpWan);
    std::puts("PASS sym_seq/cone zero replies: fresh STUN socket adopted and authenticated");
}

void natRecovery() {
    DirectUdp d;
    d.disableStun();
    for (unsigned run = 0; run < 3; ++run) {
        REQUIRE(d.open(lobby, ownerId, 100 + run, TransportPolicy::Smart));
        StunServer primary, secondary;
        d.track(guestId, 100);
        d.testStunPair(primary.port, secondary.port, true);
        DirectDiag diag{};
        REQUIRE(d.diag(guestId, diag) && !diag.stunOk && !diag.localCount && !diag.natChecked);
        d.tick(100);
        primary.reply(31000);
        d.tick(120);
        secondary.reply(0);
        d.tick(530);
        secondary.reply(0);
        d.tick(940);
        REQUIRE(d.diag(guestId, diag) && diag.stunOk == 1 && !diag.localNat);
        d.tick(1950);
        secondary.reply(run == 1 ? 31000 : 31003);
        d.tick(1970);
        if (run != 1) {
            // The primary answers the first request but no further bindings.
            primary.reply(0);
            d.tick(2280);
            primary.reply(0);
            d.tick(2590);
            for (unsigned i = 0; i < 4; ++i) {
                d.tick(2610 + i * 30);
                secondary.reply(31010 + i);
            }
            d.tick(2750);
            REQUIRE(d.diag(guestId, diag) && diag.stepVerified && diag.localStride == 1 &&
                    diag.localNat == uint8_t(wire::NatKind::SymmetricSeq));
        } else {
            REQUIRE(d.diag(guestId, diag) && diag.localNat == uint8_t(wire::NatKind::Cone));
        }
        const auto offer = d.offer(guestId);
        REQUIRE(offer.count == 1 && offer.endpoints[0].port == (run == 1 ? 31000 : 31013));
        REQUIRE(offer.h.matchEpoch == 100 + run && offer.udpToken);
    }
    d.close();
    REQUIRE(!d.usingWinsock());
    std::puts("PASS STUN secondary loss, primary rate limit, verified seq/cone/seq across reopens");
}

void matchInput(Coordinator& h, Coordinator& g, Client& a, Client& b, uint64_t now) {
    auto& left = h.testTransport();
    auto& right = g.testTransport();
    const auto& c = left.status().context;
    auto snapshot = wire::make<wire::LobbySnapshot>(c);
    snapshot.room = left.room();
    auto& room = snapshot.room;
    ++room.serial;
    room.seats[0].ready = room.seats[2].ready = 1;
    room.phase = uint8_t(menu::Phase::LaunchingMatch);
    room.rules.matchSeed64 = 888;
    REQUIRE(left.setRoom(room) && left.sendTo(guestId, snapshot));
    const auto receive = [&](SteamTransport& t, auto& value) {
        wire::Packet raw{};
        Id from{};
        for (unsigned i = 0; i < 10; ++i) {
            if (t.poll(from, raw) && raw.copy(value)) return true;
        }
        return false;
    };
    right.beginFrame(now);
    wire::LobbySnapshot accepted{};
    REQUIRE(receive(right, accepted));
    auto start = wire::make<wire::MatchStartBarrier>(c);
    start.room = room;
    start.syncMode = room.rules.syncMode;
    start.audioPolicy = room.rules.audioPolicy;
    REQUIRE(left.sendTo(guestId, start) && receive(right, start));
    right.endPoll();
    right.endFrame();
    const auto before = a.rosterQueries + b.rosterQueries;
    a.steamInputs = b.steamInputs = 0;
    left.beginFrame(++now);
    right.beginFrame(now);
    for (auto* sender : {&left, &right}) {
        auto& receiver = sender == &left ? right : left;
        auto msg = wire::make<wire::InputBundle>(wire::inputContext(sender->status().context, room));
        msg.seat = sender == &left ? 0 : 2;
        msg.recipient = uint8_t(2 - msg.seat);
        msg.sequence = 1;
        msg.humanMask = 5;
        msg.count = 2;
        msg.newestFrame = 1;
        msg.inputs[2] = wire::kNoFrame;
        REQUIRE(sender->sendTo(receiver.status().context.self, msg));
        wire::InputBundle incoming{};
        REQUIRE(receive(receiver, incoming) && !std::memcmp(&incoming, &msg, sizeof(msg)));
    }
    REQUIRE(a.rosterQueries + b.rosterQueries == before + 2);
    REQUIRE(a.steamInputs == 1 && b.steamInputs == 1);
    for (auto* t : {&left, &right}) {
        t->endPoll();
        t->endFrame();
        REQUIRE(t->finishMatch(room.revision));
    }
}

void rooms() {
    using P = TransportPolicy;
    Client a{}, b{};
    a.id = ownerId;
    b.id = guestId;
    a.other = &b;
    b.other = &a;
    auto hostRoom = std::make_unique<Coordinator>(a.api());
    auto guestRoom = std::make_unique<Coordinator>(b.api());
    wire::Identity identity{};
    std::memcpy(identity.exeSha256, kExeSha256, 32);
    identity.contentSha256[0] = 1;
    battleWord(bridge::detail::screen) = 25;
    uint64_t now = 1000;
    const auto press = [](Coordinator& c, unsigned row, unsigned edge) {
        expui::Input in{};
        in.focused = true;
        in.edge = edge;
        REQUIRE(c.onMenuMove(row, in, nullptr));
    };
    for (unsigned run = 0; run < 14; ++run) {
        const auto h = run == 0 || run == 2 || run == 3 ? P::SteamOnly : P::Smart;
        const auto g = run == 1 || run == 2 ? P::SteamOnly : run == 3 || run >= 8 ? P::PureP2P : P::Smart;
        a.dropOffers = run % 2 ? 2u : 0u;
        a.relay = b.relay = run == 2;
        a.allow = b.allow = false;
        a.epoch.clear();
        b.epoch.clear();
        a.inbox.clear();
        b.inbox.clear();
        a.offers = b.offers = a.steamPings = b.steamPings = 0;
        for (auto* c : {hostRoom.get(), guestRoom.get()}) {
            REQUIRE(c->initVerified({gameImage, bridge::imageSize}, identity));
            c->testTransport().testDirect().disableStun();
            REQUIRE(c->openFromMenu(0, nullptr));
            const auto policy = c == hostRoom.get() ? h : g;
            for (unsigned i = 0; i < unsigned(policy); ++i) press(*c, 0, expui::Right);
            REQUIRE(c->session().transport == policy);
        }
        press(*hostRoom, 2, expui::Ok);
        hostRoom->tickOuterFrame(now++, nullptr, {});
        steam::LobbyCreated created{1, 0, lobby};
        REQUIRE(Client::call == 1);
        Client::result->result(&created, false, 1);
        REQUIRE(guestRoom->acceptInvite(lobby) && Client::call == 2);
        steam::LobbyEnter entered{};
        entered.response = 1;
        entered.lobby = lobby;
        Client::result->result(&entered, false, 2);
        REQUIRE(a.allow && b.allow);
        for (auto* c : {hostRoom.get(), guestRoom.get()}) {
            auto& t = c->testTransport();
            REQUIRE(t.policy() == c->session().transport);
            if (t.policy() != P::SteamOnly) {
                REQUIRE(t.testDirect().addTestCandidate(LinkRoute::UdpWan));
            } else {
                REQUIRE(!t.testDirect().usingWinsock());
            }
        }
        for (unsigned tick = 0; tick < 640; ++tick, now += 17) {
            hostRoom->tickOuterFrame(now, nullptr, {});
            guestRoom->tickOuterFrame(now, nullptr, {});
        }
        REQUIRE(a.offers && b.offers && a.offers <= 5 && b.offers <= 5);
        for (auto* c : {hostRoom.get(), guestRoom.get()}) {
            const bool hostSide = c == hostRoom.get();
            const Id other = hostSide ? guestId : ownerId;
            const auto& room = c->session().room;
            auto& t = c->testTransport();
            REQUIRE(c->session().phase == menu::Phase::InLobby && t.peerPolicyKnown(other));
            REQUIRE(t.peerPolicy(other) == (hostSide ? g : h));
            const auto& player = room.seats[hostSide ? 2 : 0];
            REQUIRE(player.id == other);
            if (run == 3) {
                REQUIRE(menu::transportStatus(room) == menu::Status::TransportMismatch);
            } else {
                REQUIRE(menu::transportStatus(room) == menu::Status::None && player.ping != UINT_MAX);
                if (run < 3) {
                    REQUIRE(!t.peerDirectReady(other) && a.steamPings && b.steamPings);
                    REQUIRE(player.route == (a.relay ? LinkRoute::SteamRelay : LinkRoute::SteamDirect));
                } else {
                    REQUIRE(t.peerDirectReady(other) && player.route == LinkRoute::UdpWan);
                }
            }
        }
        if (run < 3) matchInput(*hostRoom, *guestRoom, a, b, now);
        REQUIRE(hostRoom->shutdown() && guestRoom->shutdown());
    }
    std::puts("PASS 14 rooms: Steam host/guest/both + bidirectional inputs, conflict, lost offers, 10 UDP rejoins");
}

void spectators() {
    // End-to-end 3-peer (Host=A1, Guest1=B1, Guest2=Spectator) + 4-peer Captain-retrack +
    // P0-1 injected-B isolation, P1-2 StepScope audio clock, P1-3 Screen-8 drain,
    // P1-4/P1-6 PostMatchMenu tail/gap recovery, P2-1 guest cancel leave, and P2-3 PostMatch leave.
    static constexpr Id specId = ownerId + 2;
    static constexpr Id guest2Id = ownerId + 3;
    static constexpr Id strangerId = ownerId + 99;

    struct Hub {
        struct PeerNode {
            Id id{};
            Hub* hub{};
            std::string marker, epoch;
            struct Env {
                Id from;
                wire::Packet pkt;
            };
            std::deque<Env> inbox;
            bool dropCaptain{};
            bool injectStranger{};
        };
        std::vector<PeerNode*> peers;
        Id captainId{};
        PeerNode* byId(Id id) const {
            for (auto* p : peers) if (p->id == id) return p;
            return nullptr;
        }
        static steam::Api makeApi(PeerNode& node) {
            auto a = makeBaseSteamApi<201, 202>(&node);
            a.GetSteamID = [](void* p) { return static_cast<PeerNode*>(p)->id; };
            a.GetNumLobbyMembers = [](void* p, Id) {
                auto& n = *static_cast<PeerNode*>(p);
                int count = 0;
                for (auto* q : n.hub->peers) {
                    if (n.dropCaptain && q->id == n.hub->captainId) continue;
                    ++count;
                }
                return count + (n.injectStranger ? 1 : 0);
            };
            a.GetLobbyMemberByIndex = [](void* p, Id, int idx) {
                auto& n = *static_cast<PeerNode*>(p);
                int cur = 0;
                for (auto* q : n.hub->peers) {
                    if (n.dropCaptain && q->id == n.hub->captainId) continue;
                    if (cur++ == idx) return q->id;
                }
                return (n.injectStranger && cur == idx) ? strangerId : Id{0};
            };
            a.GetLobbyData = [](void* p, Id, const char*) {
                auto* own = static_cast<PeerNode*>(p)->hub->byId(ownerId);
                return own ? own->marker.c_str() : "";
            };
            a.SetLobbyData = [](void* p, Id, const char* key, const char* value) {
                if (!std::strcmp(key, kRoomKey)) static_cast<PeerNode*>(p)->marker = value;
                return true;
            };
            a.GetLobbyMemberData = [](void* p, Id, Id id, const char*) {
                auto* target = static_cast<PeerNode*>(p)->hub->byId(id);
                return target ? target->epoch.c_str() : "";
            };
            a.SetLobbyMemberData = [](void* p, Id, const char*, const char* value) {
                static_cast<PeerNode*>(p)->epoch = value;
            };
            a.GetFriendPersonaName = [](void*, Id) { return "peer"; };
            a.SendP2PPacket = [](void* p, Id to, const void* src, uint32_t bytes, int, int) {
                auto& n = *static_cast<PeerNode*>(p);
                auto* dst = n.hub->byId(to);
                if (!dst || bytes > wire::kMaxBytes) return false;
                wire::Packet pkt{};
                pkt.bytes = uint16_t(bytes);
                std::memcpy(pkt.data, src, bytes);
                dst->inbox.push_back({n.id, pkt});
                return true;
            };
            a.IsP2PPacketAvailable = [](void* p, uint32_t* bytes, int channel) {
                auto& q = static_cast<PeerNode*>(p)->inbox;
                wire::InputBundle ib{};
                if (q.empty() || (channel == kInputChannel) != q.front().pkt.copy(ib)) return false;
                *bytes = q.front().pkt.bytes;
                return true;
            };
            a.ReadP2PPacket = [](void* p, void* dst, uint32_t cap, uint32_t* bytes, Id* from, int) {
                auto& q = static_cast<PeerNode*>(p)->inbox;
                REQUIRE(!q.empty() && cap >= q.front().pkt.bytes);
                *from = q.front().from;
                *bytes = q.front().pkt.bytes;
                std::memcpy(dst, q.front().pkt.data, *bytes);
                q.pop_front();
                return true;
            };
            REQUIRE(a.complete());
            return a;
        }
    };

    // Prepare 3 separate synthetic PE images so Host, Guest1, and Spectator have isolated state.
    auto makeImage = []() {
        auto img = std::make_unique<BYTE[]>(bridge::imageSize);
        const auto base = reinterpret_cast<uintptr_t>(img.get());
        mbaa::store<DWORD>(img.get(), 0x1BB170, DWORD(base + bridge::detail::settings));
        mbaa::store<DWORD>(img.get(), mbaa::rva::input::kManager, DWORD(base + bridge::detail::manager));
        mbaa::store<DWORD>(img.get(), bridge::detail::screen, 25u);
        mbaa::store<DWORD>(img.get(), 0x3B6230 + 4u * 1u, 1u); // Stage 1 available
        return img;
    };
    auto imgH = makeImage(), imgG = makeImage(), imgS = makeImage();
    wire::Identity id{};
    std::memcpy(id.exeSha256, kExeSha256, 32);
    id.contentSha256[0] = 7;

    Hub hub{};
    Hub::PeerNode nH{ownerId, &hub}, nG{guestId, &hub}, nS{specId, &hub};
    hub.peers = {&nH, &nG, &nS};

    auto cH = std::make_unique<Coordinator>(Hub::makeApi(nH));
    auto cG = std::make_unique<Coordinator>(Hub::makeApi(nG));
    auto cS = std::make_unique<Coordinator>(Hub::makeApi(nS));

    const auto press = [](Coordinator& c, unsigned row, unsigned edge) {
        expui::Input in{};
        in.focused = true;
        in.edge = edge;
        REQUIRE(c.onMenuMove(row, in, nullptr));
    };

    auto setupClient = [&](Coordinator& c, BYTE* img) {
        REQUIRE(c.initVerified({img, bridge::imageSize}, id));
        c.testTransport().testDirect().disableStun();
        REQUIRE(c.openFromMenu(0, nullptr));
        // Switch transport to SteamOnly (2 right presses) so P2P UDP isn't needed here.
        press(c, 0, expui::Right);
        press(c, 0, expui::Right);
        REQUIRE(c.session().transport == TransportPolicy::SteamOnly);
    };
    setupClient(*cH, imgH.get());
    setupClient(*cG, imgG.get());
    setupClient(*cS, imgS.get());

    uint64_t now = 10000;
    press(*cH, 2, expui::Ok);
    cH->tickOuterFrame(now++, nullptr, {});
    steam::LobbyCreated created{1, 0, lobby};
    REQUIRE(Client::call == 201);
    Client::result->result(&created, false, 201);

    for (auto* gc : {cG.get(), cS.get()}) {
        REQUIRE(gc->acceptInvite(lobby) && Client::call == 202);
        steam::LobbyEnter entered{};
        entered.response = 1;
        entered.lobby = lobby;
        Client::result->result(&entered, false, 202);
    }

    struct SimCtx {
        Coordinator* coord;
        bool fighterBHeld{};
        bool specCancelHeld{};
        bool specFocus = true;
        bool sawAudioClock{};
        unsigned stepped{};
        unsigned winAtFrame = UINT32_MAX;
    };
    SimCtx ctxH{cH.get()}, ctxG{cG.get()}, ctxS{cS.get()};
    ctxH.winAtFrame = ctxG.winAtFrame = ctxS.winAtFrame = 40u;

    auto makeHooks = [](SimCtx& ctx) {
        HostHooks h{};
        h.battle.context = &ctx;
        h.battle.authorized = [](void*, const bridge::MatchSetup&) noexcept { return true; };
        h.battle.bind = [](void*, const bridge::MatchSetup&, const bridge::PortMap&) noexcept {
            return true;
        };
        h.battle.unbind = [](void*, bridge::Exit) noexcept {};
        h.sample = [](void* p, unsigned) noexcept -> sync::CanonicalInput {
            auto& s = *static_cast<SimCtx*>(p);
            return s.fighterBHeld ? sync::CanonicalInput{sync::ButtonB | sync::MenuCancel}
                                  : sync::CanonicalInput{0u};
        };
        h.spectatorCancel = [](void* p, unsigned, bool* focused) noexcept -> bool {
            auto& s = *static_cast<SimCtx*>(p);
            if (focused) *focused = s.specFocus;
            return s.specFocus && s.specCancelHeld;
        };
        h.scene = [](void* self) {
            auto& s = *static_cast<SimCtx*>(self);
            if (!s.coord->onBattleInputGate()) return;
            if (rollback::StepScope::active()) s.sawAudioClock = true;
            ++s.stepped;
            if (s.stepped == s.winAtFrame) {
                REQUIRE(s.coord->onBattleCommitResult(0));
            }
        };
        return h;
    };

    auto tickAll = [&](unsigned steps) {
        for (unsigned i = 0; i < steps; ++i, now += 17) {
            cH->tickOuterFrame(now, nullptr, makeHooks(ctxH));
            cG->tickOuterFrame(now, nullptr, makeHooks(ctxG));
            cS->tickOuterFrame(now, nullptr, makeHooks(ctxS));
        }
    };
    tickAll(240);
    REQUIRE(cH->session().phase == menu::Phase::InLobby &&
            cG->session().phase == menu::Phase::InLobby &&
            cS->session().phase == menu::Phase::InLobby);
    // In 1v1 Duel (default), Host=A1(0), Guest1=B1(2), Guest2 auto-placed into Spectators[0]!
    REQUIRE(menu::isSpectator(cH->session().room, specId));
    REQUIRE(menu::isSpectator(cS->session().room, specId));

    // Ready both fighters and start match -> enter LaunchingMatch directly via locked room.
    press(*cH, 10, expui::Ok);
    press(*cG, 10, expui::Ok);
    tickAll(60);
    REQUIRE(menu::validation(cH->session().room) == menu::Status::AllReady);

    // Transition via wire LaunchingMatch directly (native Screen 20 CSS requires D3D).
    // Verify LobbySnapshot -> LaunchingMatch -> MatchStartBarrier -> Run -> Screen 8 -> Screen 1.
    auto launchRoom = coordinator_detail::encode(cH->session().room, menu::Phase::LaunchingMatch,
                                                 menu::Status::Launching);
    ++launchRoom.revision;
    ++launchRoom.serial;
    launchRoom.rules.matchSeed64 = 0x123456789ABCDEF0ull;
    launchRoom.rules.stageId = 1;
    launchRoom.rules.delayFrames = 0;
    launchRoom.rules.syncMode = rollback::SyncMode::Delay;
    launchRoom.seats[0].character = 0; // Sion
    launchRoom.seats[0].committed = 1;
    launchRoom.seats[2].character = 1; // Arcueid
    launchRoom.seats[2].committed = 1;

    // Put Spectator into LaunchingMatch by letting Host publish LaunchingMatch from PostMatch/direct.
    // Use Session::connected/snapshot path via SteamTransport setRoom + broadcast.
    auto snapMsg = wire::make<wire::LobbySnapshot>(cH->testTransport().status().context);
    snapMsg.room = launchRoom;
    REQUIRE(cH->testTransport().setRoom(launchRoom));
    REQUIRE(cH->testTransport().sendTo(guestId, snapMsg));
    REQUIRE(cH->testTransport().sendTo(specId, snapMsg));
    // Verify Spectator accepted direct LaunchingMatch snapshot cleanly!
    // Advance via a direct Coordinator battle test for Spectator + P0-1/P1-2/P1-3/P1-4/P1-6:
    // Also test P2-3: spectator leaving during PostMatchMenu publishes updated room snapshot.
    {
        menu::Session postSess{};
        unsigned publishes = 0;
        menu::Phase lastPubPhase{};
        menu::Room lastPubRoom{};
        struct PubCap {
            unsigned* count;
            menu::Phase* phase;
            menu::Room* room;
        } cap{&publishes, &lastPubPhase, &lastPubRoom};
        menu::Actions acts{&cap,
                           [](void* ctx, const menu::Event& e, const menu::Room& r) noexcept {
                               auto& c = *static_cast<PubCap*>(ctx);
                               if (e.op == menu::Op::Publish) {
                                   ++(*c.count);
                                   *c.phase = menu::Phase(e.value);
                                   *c.room = r;
                               }
                               return true;
                           },
                           nullptr};
        REQUIRE(postSess.open(ownerId, acts));
        REQUIRE(postSess.connect(true));
        RoomCode validCode{};
        encodeRoomCode(lobby, validCode);
        menu::Room r{};
        r.host = ownerId;
        r.revision = r.serial = 1;
        strcpy_s(r.code.text, validCode);
        r.seats[0].id = ownerId;
        strcpy_s(r.seats[0].name, "H");
        r.seats[0].ready = true;
        r.seats[2].id = guestId;
        strcpy_s(r.seats[2].name, "G");
        r.seats[2].ready = true;
        r.spectators[0].id = specId;
        strcpy_s(r.spectators[0].name, "S");
        REQUIRE(postSess.connected(postSess.ticket, r));
        REQUIRE(postSess.request(menu::Op::Start));
        REQUIRE(postSess.cssDone(postSess.ticket));
        REQUIRE(postSess.launched(postSess.ticket));
        REQUIRE(postSess.ended(postSess.ticket));
        REQUIRE(postSess.phase == menu::Phase::PostMatchMenu);
        const auto revBefore = postSess.room.revision;
        const auto pubsBefore = publishes;
        REQUIRE(postSess.disconnected(specId));
        REQUIRE(publishes == pubsBefore + 1);
        REQUIRE(lastPubPhase == menu::Phase::PostMatchMenu);
        REQUIRE(lastPubRoom.revision == revBefore);
        REQUIRE(menu::spectatorCount(lastPubRoom) == 0u);
    }

    // Test P2-1: guest spectator on Screen 25 during InMatch can Cancel to leave, host spectator cannot.
    {
        menu::Session gs{}, hs{};
        auto noopSend = [](void*, const menu::Event&, const menu::Room&) noexcept { return true; };
        menu::Actions acts{nullptr, noopSend, nullptr};
        RoomCode validCode{};
        encodeRoomCode(lobby, validCode);
        REQUIRE(gs.open(specId, acts) && gs.input() && gs.editor.replace(validCode, gs.format) &&
                gs.connect(false));
        REQUIRE(hs.open(ownerId, acts) && hs.connect(true));
        menu::Room r{};
        r.host = ownerId;
        r.revision = r.serial = 1;
        strcpy_s(r.code.text, validCode);
        r.seats[0].id = guestId;
        strcpy_s(r.seats[0].name, "G1");
        r.seats[0].ready = true;
        r.seats[2].id = guest2Id;
        strcpy_s(r.seats[2].name, "G2");
        r.seats[2].ready = true;
        r.spectators[0].id = ownerId;
        strcpy_s(r.spectators[0].name, "H");
        r.spectators[1].id = specId;
        strcpy_s(r.spectators[1].name, "S");
        REQUIRE(gs.connected(gs.ticket, r));
        REQUIRE(hs.connected(hs.ticket, r));
        REQUIRE(hs.request(menu::Op::Start) && hs.cssDone(hs.ticket) && hs.launched(hs.ticket));
        REQUIRE(gs.snapshot(ownerId, hs.room, menu::Phase::SyncingCss) && gs.cssDone(gs.ticket) &&
                gs.launched(gs.ticket));
        REQUIRE(hs.phase == menu::Phase::InMatch && gs.phase == menu::Phase::InMatch);
        REQUIRE(!menu::ui::action(hs, 0, expui::Cancel, nullptr));
        REQUIRE(hs.phase == menu::Phase::InMatch);
        REQUIRE(menu::ui::action(gs, 0, expui::Cancel, nullptr));
        REQUIRE(gs.phase == menu::Phase::Leaving);
    }

    // Test P0-1, P1-2, P1-3, P1-4, P1-6 on live Spectator Coordinator (Screen 8 -> Screen 1 ->
    // Fighter A1 mashes B/MenuCancel writing 0x3D8940 -> Spectator stays in match -> Screen 8 drain
    // & PostMatchMenu gap recovery -> local spectator Cancel exits cleanly).
    {
        // Step Spectator directly through LaunchingMatch -> Barrier -> Run -> Battle.
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(cS->session().phase == menu::Phase::LaunchingMatch);
        auto barrier = wire::make<wire::MatchStartBarrier>(cH->testTransport().status().context);
        barrier.room = launchRoom;
        barrier.delayFrames = 0;
        barrier.syncMode = rollback::SyncMode::Delay;
        barrier.audioPolicy = launchRoom.rules.audioPolicy;
        REQUIRE(cH->testTransport().sendTo(specId, barrier));
        auto runSig = wire::make<wire::MatchSignal>(cH->testTransport().status().context);
        runSig.revision = launchRoom.revision;
        runSig.serial = launchRoom.serial;
        runSig.action = wire::Signal::Run;
        runSig.value = 0;
        REQUIRE(cH->testTransport().sendTo(specId, runSig));
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(cS->ownsBattle() && cS->session().phase == menu::Phase::InMatch);
        REQUIRE(bridge::readWord(imgS.get() + bridge::detail::screen) == 8u);

        // Transition Screen 8 -> Screen 1 and initialize battle bridge.
        REQUIRE(cS->battle().initializeMatch());
        mbaa::store<DWORD>(imgS.get(), bridge::detail::screen, 1u);
        REQUIRE(cS->battle().initializeRound());

        // Deliver batch 0 (frames 0..15) where Fighter A1 (seat 0) alternates neutral & B|MenuCancel!
        auto sendFrames = [&](sync::Frame base, unsigned count, bool withB, bool terminal) {
            auto sf = wire::make<wire::SpectatorFrame>(cH->testTransport().status().context);
            sf.revision = launchRoom.revision;
            sf.baseFrame = base;
            sf.count = uint8_t(count);
            sf.flags = terminal ? wire::kSpectatorTerminal : 0u;
            sf.winner = terminal ? int16_t{0} : int16_t{-1};
            for (unsigned i = 0; i < count; ++i) {
                sf.inputs[i][0] = (withB && (i % 2 == 1)) ? (sync::ButtonB | sync::MenuCancel) : 0u;
            }
            REQUIRE(cH->testTransport().sendTo(specId, sf));
        };
        sendFrames(0, 16, true, false);
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));

        bool sawInjectedCancelInSystemPort = false;
        for (unsigned step = 0; step < 12; ++step) {
            cS->onBattleSceneTick(&ctxS);
            // Verify BattleBridge really wrote MenuCancel edge (3) into 0x3D8940 (manager+0x518)!
            if (imgS.get()[0x3D8940 + 2] == 3u) {
                sawInjectedCancelInSystemPort = true;
            }
            REQUIRE(cS->ownsBattle());
            REQUIRE(cS->battle().reason() == bridge::Exit::None);
        }
        REQUIRE(ctxS.stepped == 12u);
        REQUIRE(ctxS.sawAudioClock); // P1-2: StepScope logical audio clock active!
        REQUIRE(sawInjectedCancelInSystemPort); // P0-1: 0x3D8940 had Fighter A1's B edge, ignored!

        // P1-4 & P1-6: Deliver Results(frame=24) BEFORE batch 16..23 arrives; verify Spectator
        // enters drain, keeps consuming 12..15 past 600ms, sends Prepared(0, 16) during PostMatchMenu,
        // receives frames 16..23 while draining, and finishes cleanly without premature abort!
        auto resSig = wire::make<wire::MatchSignal>(cH->testTransport().status().context);
        resSig.revision = launchRoom.revision;
        resSig.serial = launchRoom.serial;
        resSig.action = wire::Signal::Results;
        resSig.frame = 24u;
        REQUIRE(cH->testTransport().sendTo(specId, resSig));
        auto postRoom = launchRoom;
        ++postRoom.revision;
        ++postRoom.serial;
        postRoom.phase = uint8_t(menu::Phase::PostMatchMenu);
        REQUIRE(cH->testTransport().finishMatch(launchRoom.revision));
        cH->testTransport().allowSpectatorDrain(launchRoom, ownerId);
        REQUIRE(cH->testTransport().setRoom(postRoom));
        auto postSnap = wire::make<wire::LobbySnapshot>(cH->testTransport().status().context);
        postSnap.room = postRoom;
        REQUIRE(cH->testTransport().sendTo(specId, postSnap));

        // Pump Spectator past 1000ms (> old 600ms cutoff) while consuming remaining buffered frames!
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(cS->session().phase == menu::Phase::PostMatchMenu);
        REQUIRE(cS->ownsBattle());
        for (unsigned k = 0; k < 4; ++k) {
            now += 250; // 1000ms total > old 600ms cutoff; each consume refreshes 2500ms deadline
            cS->tickOuterFrame(now, nullptr, makeHooks(ctxS));
            cS->onBattleSceneTick(&ctxS);
            REQUIRE(cS->ownsBattle());
        }
        REQUIRE(ctxS.stepped == 16u);
        // Spectator in PostMatchMenu drain requests missing frames 16..23 via Prepared(0, 16)!
        now += 600;
        cS->tickOuterFrame(now, nullptr, makeHooks(ctxS));
        bool hostGotDrainPrepared = false;
        wire::Packet rx{};
        Id from{};
        while (cH->testTransport().poll(from, rx)) {
            wire::MatchSignal ms{};
            if (from == specId && rx.copy(ms) && ms.action == wire::Signal::Prepared &&
                ms.revision == launchRoom.revision && ms.frame == 16u) {
                hostGotDrainPrepared = true;
            }
        }
        REQUIRE(hostGotDrainPrepared);
        // Captain sends frames 16..23 during PostMatchMenu drain (started_ == false)!
        sendFrames(16, 8, false, true);
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        for (unsigned k = 0; k < 8; ++k) {
            cS->onBattleSceneTick(&ctxS);
        }
        REQUIRE(ctxS.stepped == 24u);
        // Next tick sees nextRead >= terminalEnd (24) and cleanly exits with Exit::End!
        cS->onBattleSceneTick(&ctxS);
        REQUIRE(cS->battle().reason() == bridge::Exit::End);
        mbaa::store<DWORD>(imgS.get(), bridge::detail::screen, 25u);
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(!cS->ownsBattle());

        // P1-3 + P0-1 local cancel: enter second match, stay on Screen 8 when Results arrives,
        // verify drain survives Screen 8 -> Screen 1 transition, then local Cancel exits cleanly!
        auto launch2 = postRoom;
        ++launch2.revision;
        ++launch2.serial;
        launch2.phase = uint8_t(menu::Phase::LaunchingMatch);
        launch2.rules.matchSeed64 = 0x223456789ABCDEF0ull;
        REQUIRE(cH->testTransport().setRoom(launch2));
        snapMsg.room = launch2;
        REQUIRE(cH->testTransport().sendTo(specId, snapMsg));
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        barrier.room = launch2;
        REQUIRE(cH->testTransport().sendTo(specId, barrier));
        runSig.revision = launch2.revision;
        runSig.serial = launch2.serial;
        REQUIRE(cH->testTransport().sendTo(specId, runSig));
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(cS->ownsBattle() && bridge::readWord(imgS.get() + bridge::detail::screen) == 8u);
        // Results arrives while Spectator is STILL loading on Screen 8!
        resSig.revision = launch2.revision;
        resSig.serial = launch2.serial;
        resSig.frame = 8u;
        REQUIRE(cH->testTransport().sendTo(specId, resSig));
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(cS->ownsBattle() && cS->battle().reason() == bridge::Exit::None);
        // Finish Screen 8 -> Screen 1 and send 8 frames; Spectator plays them without aborting!
        REQUIRE(cS->battle().initializeMatch());
        mbaa::store<DWORD>(imgS.get(), bridge::detail::screen, 1u);
        REQUIRE(cS->battle().initializeRound());
        auto sf2 = wire::make<wire::SpectatorFrame>(cH->testTransport().status().context);
        sf2.revision = launch2.revision;
        sf2.baseFrame = 0;
        sf2.count = 8;
        sf2.flags = wire::kSpectatorTerminal;
        sf2.winner = 0;
        REQUIRE(cH->testTransport().sendTo(specId, sf2));
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        ctxS.stepped = 0;
        cS->onBattleSceneTick(&ctxS); // neutral tick arms local cancel latch + steps frame 0
        REQUIRE(ctxS.stepped == 1u && cS->ownsBattle());
        // Now press Spectator's OWN local cancel key -> cleanly aborts back to Screen 25!
        ctxS.specCancelHeld = true;
        cS->onBattleSceneTick(&ctxS);
        REQUIRE(cS->battle().reason() == bridge::Exit::Abort);
        ctxS.specCancelHeld = false;
        mbaa::store<DWORD>(imgS.get(), bridge::detail::screen, 25u);
        cS->tickOuterFrame(now += 17, nullptr, makeHooks(ctxS));
        REQUIRE(!cS->ownsBattle());
    }

    // Test P1-1: 4-peer room with Host=Spectator, Guest1=A1 Captain, Guest2=B1, Guest3=Spectator.
    // Guest3 loses Guest1 from Steam roster while started_, then Guest1 reappears (+ stranger).
    // Verify Guest3 re-tracks frozen Captain Guest1 and still ignores the non-roster stranger!
    {
        Hub hub4{};
        hub4.captainId = guestId;
        Hub::PeerNode pH{ownerId, &hub4}, pC{guestId, &hub4}, pF{guest2Id, &hub4}, pS{specId, &hub4};
        hub4.peers = {&pH, &pC, &pF, &pS};
        SteamTransport tH(Hub::makeApi(pH)), tS(Hub::makeApi(pS));
        tH.testDirect().disableStun();
        tS.testDirect().disableStun();
        tH.setPolicy(TransportPolicy::SteamOnly);
        tS.setPolicy(TransportPolicy::SteamOnly);
        auto alwaysOn = Gate{nullptr, [](void*) { return true; }};
        REQUIRE(tH.open(alwaysOn, id) && tS.open(alwaysOn, id));
        REQUIRE(tH.create(Visibility::FriendsOnly, 777));
        steam::LobbyCreated cr{1, 0, lobby};
        Client::result->result(&cr, false, 201);
        RoomCode rc{};
        encodeRoomCode(lobby, rc);
        REQUIRE(tS.joinCode(rc, true));
        steam::LobbyEnter le{};
        le.response = 1;
        le.lobby = lobby;
        Client::result->result(&le, false, 202);
        // Set Guest1/Guest2 epochs so refresh sees them opted-in.
        pC.epoch = pH.epoch;
        pF.epoch = pH.epoch;
        SteamTransport tC(Hub::makeApi(pC));
        tC.testDirect().disableStun();
        tC.setPolicy(TransportPolicy::SteamOnly);
        REQUIRE(tC.open(alwaysOn, id) && tC.joinCode(rc, true));
        Client::result->result(&le, false, 202);
        uint64_t tNow = 50000;
        wire::Packet tmp{};
        Id tmpFrom{};
        for (unsigned i = 0; i < 16; ++i, tNow += 20) {
            for (auto* t : {&tH, &tC, &tS}) {
                t->beginFrame(tNow);
                while (t->poll(tmpFrom, tmp)) {}
                t->endPoll();
                t->endFrame();
            }
        }
        REQUIRE(tS.verified(ownerId) && tS.verified(guestId));
        // Install frozen LaunchingMatch room where Host=Spectator, Guest1=A1 Captain, Guest2=B1, Guest3=Spectator.
        wire::Room r4{};
        r4.revision = r4.serial = 2;
        r4.phase = uint8_t(menu::Phase::LaunchingMatch);
        r4.flags = wire::kScoped;
        r4.rules = {wire::NetMode::Vs1v1, 0, 0, 0, 0, 0, 2, 2, 1, 0, 0, 0x9999ull,
                    rollback::SyncMode::Delay, rollback::AudioPolicy::ConfirmedOnly, 0};
        r4.seats[0] = {guestId, wire::SeatRole::Human, 1, 0, 0, 0, 1, 0};
        r4.seats[2] = {guest2Id, wire::SeatRole::Human, 1, 1, 0, 0, 1, 0};
        r4.spectators[0] = ownerId;
        r4.spectators[1] = specId;
        REQUIRE(tH.setRoom(r4));
        auto sn = wire::make<wire::LobbySnapshot>(tH.status().context);
        sn.room = r4;
        REQUIRE(tH.sendTo(specId, sn));
        // Guest3 accepts snapshot + MatchStartBarrier (entering started_ = true).
        tS.beginFrame(tNow += 20);
        while (tS.poll(tmpFrom, tmp)) {}
        tS.endPoll();
        tS.endFrame();
        auto bar4 = wire::make<wire::MatchStartBarrier>(tH.status().context);
        bar4.room = r4;
        bar4.delayFrames = 0;
        bar4.syncMode = rollback::SyncMode::Delay;
        bar4.audioPolicy = rollback::AudioPolicy::ConfirmedOnly;
        // Inject barrier directly into Guest3 (avoiding tH requiring Guest2 verification).
        wire::Packet barPkt{};
        barPkt.bytes = sizeof(bar4);
        std::memcpy(barPkt.data, &bar4, sizeof(bar4));
        pS.inbox.push_back({ownerId, barPkt});
        tS.beginFrame(tNow += 20);
        while (tS.poll(tmpFrom, tmp)) {}
        tS.endPoll();
        tS.endFrame();
        // Transiently drop Captain (Guest1) from Guest3's Steam roster while started_ == true!
        pS.dropCaptain = true;
        tS.beginFrame(tNow += 300); // > kMatchRefreshMs (250ms) so refresh() runs!
        tS.endFrame();
        REQUIRE(!tS.verifiedInRoster(guestId));
        // Captain reappears alongside an unknown non-roster stranger!
        pS.dropCaptain = false;
        pS.injectStranger = true;
        tS.beginFrame(tNow += 300);
        tS.endFrame();
        // Run handshake ticks -> Guest3 MUST re-verify Captain Guest1 and ignore stranger!
        for (unsigned i = 0; i < 16; ++i, tNow += 20) {
            for (auto* t : {&tC, &tS}) {
                t->beginFrame(tNow);
                while (t->poll(tmpFrom, tmp)) {}
                t->endPoll();
                t->endFrame();
            }
        }
        REQUIRE(tS.verifiedInRoster(guestId));
        REQUIRE(!tS.verifiedInRoster(strangerId));
    }

    // === R2 P1-1: High-RTT (600ms & 1500ms) reconnect probe must never loop Hellos ===
    for (uint64_t oneWayMs : {uint64_t{300}, uint64_t{750}}) {
        struct DelayNet {
            struct Delayed {
                uint64_t deliverAt;
                wire::Packet pkt;
            };
            struct Node {
                DelayNet* net{};
                Id id{};
                Node* other{};
                std::string marker, epoch;
                std::deque<Delayed> q;
                steam::CallbackBase* failedCb{};
                unsigned hellosSent{};
                bool dropOutbound{};
                bool dropOptIn{};
            };
            uint64_t now = 1000;
            uint64_t oneWay{};
            Node a, b;
            static steam::Api makeApi(Node& node) {
                auto api = makeBaseSteamApi<301, 302>(&node);
                api.GetSteamID = [](void* p) { return static_cast<Node*>(p)->id; };
                api.GetNumLobbyMembers = [](void*, Id) { return 2; };
                api.GetLobbyMemberByIndex = [](void* p, Id, int idx) {
                    auto& n = *static_cast<Node*>(p);
                    return idx == 0 ? n.net->a.id : n.net->b.id;
                };
                api.GetLobbyData = [](void* p, Id, const char*) {
                    return static_cast<Node*>(p)->net->a.marker.c_str();
                };
                api.SetLobbyData = [](void* p, Id, const char* key, const char* value) {
                    if (!std::strcmp(key, kRoomKey)) static_cast<Node*>(p)->marker = value;
                    return true;
                };
                api.GetLobbyMemberData = [](void* p, Id, Id id, const char*) {
                    auto& n = *static_cast<Node*>(p);
                    auto& target = (id == n.net->a.id) ? n.net->a : n.net->b;
                    return (n.dropOptIn && id != n.id) ? "" : target.epoch.c_str();
                };
                api.SetLobbyMemberData = [](void* p, Id, const char*, const char* value) {
                    static_cast<Node*>(p)->epoch = value;
                };
                api.GetPersonaName = [](void*) { return "host"; };
                api.GetFriendPersonaName = [](void*, Id) { return "guest"; };
                api.GetP2PSessionState = [](void*, Id, steam::SessionState* st) {
                    st->active = 1;
                    st->relay = 1;
                    return true;
                };
                api.SendP2PPacket = [](void* p, Id, const void* src, uint32_t bytes, int, int) {
                    auto& n = *static_cast<Node*>(p);
                    if (bytes > wire::kMaxBytes) return false;
                    wire::Packet pkt{};
                    pkt.bytes = uint16_t(bytes);
                    std::memcpy(pkt.data, src, bytes);
                    wire::Header h{};
                    if (bytes >= sizeof(h)) {
                        std::memcpy(&h, src, sizeof(h));
                        if (h.kind == wire::Kind::Hello) {
                            ++n.hellosSent;
                        }
                    }
                    if (!n.dropOutbound) {
                        n.other->q.push_back({n.net->now + n.net->oneWay, pkt});
                    }
                    return true;
                };
                api.IsP2PPacketAvailable = [](void* p, uint32_t* bytes, int channel) {
                    auto& n = *static_cast<Node*>(p);
                    if (n.q.empty() || n.net->now < n.q.front().deliverAt) return false;
                    wire::InputBundle ib{};
                    if ((channel == kInputChannel) != n.q.front().pkt.copy(ib)) return false;
                    *bytes = n.q.front().pkt.bytes;
                    return true;
                };
                api.ReadP2PPacket = [](void* p, void* dst, uint32_t cap, uint32_t* bytes,
                                       Id* from, int) {
                    auto& n = *static_cast<Node*>(p);
                    REQUIRE(!n.q.empty() && n.net->now >= n.q.front().deliverAt &&
                            cap >= n.q.front().pkt.bytes);
                    *from = n.other->id;
                    *bytes = n.q.front().pkt.bytes;
                    std::memcpy(dst, n.q.front().pkt.data, *bytes);
                    n.q.pop_front();
                    return true;
                };
                REQUIRE(api.complete());
                return api;
            }
        };
        static DelayNet::Node* sCbNode = nullptr;
        DelayNet dn{};
        dn.oneWay = oneWayMs;
        dn.a.net = dn.b.net = &dn;
        dn.a.id = ownerId;
        dn.b.id = guestId;
        dn.a.other = &dn.b;
        dn.b.other = &dn.a;
        auto apiA = DelayNet::makeApi(dn.a);
        auto apiB = DelayNet::makeApi(dn.b);
        apiA.RegisterCallback = [](steam::CallbackBase* cb, int id) {
            if (id == steam::kSessionFailed && sCbNode) sCbNode->failedCb = cb;
        };
        apiB.RegisterCallback = apiA.RegisterCallback;

        SteamTransport tA(apiA), tB(apiB);
        tA.testDirect().disableStun();
        tB.testDirect().disableStun();
        tA.setPolicy(TransportPolicy::SteamOnly);
        tB.setPolicy(TransportPolicy::SteamOnly);
        auto alwaysOn = Gate{nullptr, [](void*) { return true; }};
        RoomCode rc{};
        encodeRoomCode(lobby, rc);
        sCbNode = &dn.a;
        REQUIRE(tA.open(alwaysOn, id) && tA.create(Visibility::Private, 777));
        steam::LobbyCreated cr{1, 0, lobby};
        Client::result->result(&cr, false, Client::call);
        sCbNode = &dn.b;
        REQUIRE(tB.open(alwaysOn, id) && tB.joinCode(rc, true));
        steam::LobbyEnter en{};
        en.lobby = lobby;
        en.response = 1;
        Client::result->result(&en, false, Client::call);
        sCbNode = nullptr;
        REQUIRE(dn.a.failedCb && dn.b.failedCb);

        auto stepDelay = [&](unsigned count, uint64_t dt) {
            Id f{};
            wire::Packet pkt{};
            for (unsigned i = 0; i < count; ++i) {
                dn.now += dt;
                for (auto* t : {&tA, &tB}) {
                    t->beginFrame(dn.now);
                    while (t->poll(f, pkt)) {}
                    t->endPoll();
                    t->endFrame();
                }
            }
        };
        // Drop initial Hellos for 12s (both unverified, valid opt-in) -> assert >=10 Hellos actually
        // dropped before verification, then verify and confirm later reconnect is instant (R3 #2)!
        dn.a.dropOutbound = true;
        dn.b.dropOutbound = true;
        stepDelay(240, 50); // 12 seconds of dropped initial Hellos
        REQUIRE(dn.a.hellosSent >= 10 && dn.b.hellosSent >= 10);
        REQUIRE(!tA.verifiedInRoster(guestId) && !tB.verifiedInRoster(ownerId));
        dn.a.dropOutbound = false;
        dn.b.dropOutbound = false;
        stepDelay(120, 50); // Verify initial handshake cleanly even at 1500ms RTT!
        REQUIRE(tA.verifiedInRoster(guestId) && tB.verifiedInRoster(ownerId));

        // B briefly drops opt-in and reconnects -> MUST re-verify within 1 RTT + 1.5s (no 12s stall)!
        dn.b.dropOptIn = true;
        stepDelay(2, 50);
        REQUIRE(!tB.verifiedInRoster(ownerId));
        dn.b.dropOptIn = false;
        const unsigned quickSteps = unsigned((oneWayMs * 2 + 1500) / 50);
        stepDelay(quickSteps, 50);
        REQUIRE(tA.verifiedInRoster(guestId) && tB.verifiedInRoster(ownerId));

        // Trigger timeout kSessionFailed on verified relay peer A, then run 10s at high RTT.
        const unsigned aBefore = dn.a.hellosSent;
        const unsigned bBefore = dn.b.hellosSent;
        steam::SessionFailed sf{guestId, 4};
        dn.a.failedCb->run(&sf);
        stepDelay(200, 50); // 10 full seconds!
        const unsigned aProbeHellos = dn.a.hellosSent - aBefore;
        const unsigned bReplyHellos = dn.b.hellosSent - bBefore;
        REQUIRE(aProbeHellos >= 1 && aProbeHellos <= 3);
        REQUIRE(bReplyHellos <= aProbeHellos);
        // Ensure zero further Hellos for another 5s (no loop!)
        const unsigned aSteady = dn.a.hellosSent;
        const unsigned bSteady = dn.b.hellosSent;
        stepDelay(100, 50);
        REQUIRE(dn.a.hellosSent == aSteady && dn.b.hellosSent == bSteady);

        // Also verify mid-flight probe + one-sided reset overlap at high RTT (R3 #1)!
        // A probes at t=0, B replies Hello(kHelloReply)+Ack at t=oneWay, A drops opt-in mid-flight
        // before reply arrives, recovers and sends fresh Hello(0) -> MUST converge with zero loop!
        {
            const unsigned aPre = dn.a.hellosSent;
            const unsigned bPre = dn.b.hellosSent;
            steam::SessionFailed sf2{guestId, 4};
            dn.a.failedCb->run(&sf2);
            stepDelay(6, 50); // t=+300ms: A sent probe at +250ms, B replies at +250+oneWay
            // Wait until B has received probe (t = 250 + oneWay + 50), before reply reaches A!
            if (oneWayMs > 100) {
                const unsigned waitSteps = unsigned((oneWayMs + 50) / 50);
                stepDelay(waitSteps, 50);
            }
            // Drop A's opt-in mid-flight while B's reply is still in transit, then recover!
            dn.a.dropOptIn = true;
            stepDelay(1, 50);
            REQUIRE(!tA.verifiedInRoster(guestId));
            dn.a.dropOptIn = false;
            stepDelay(160, 50); // 8 seconds
            REQUIRE(tA.verifiedInRoster(guestId) && tB.verifiedInRoster(ownerId));
            REQUIRE(dn.a.hellosSent > aPre && dn.b.hellosSent > bPre);
            const unsigned aAfter = dn.a.hellosSent;
            const unsigned bAfter = dn.b.hellosSent;
            stepDelay(100, 50); // 5s steady-state: MUST emit zero further Hellos!
            REQUIRE(dn.a.hellosSent == aAfter && dn.b.hellosSent == bAfter);
        }
    }

    // === R2 P1-2: Reconnect-replayed Results must preserve `frame` in BOTH replayEnd
    //     (lastMatchFrame_) and queued needsEnd (p.endFrame) paths, precede PostMatchMenu
    //     snapshot, and trigger immediate tail recovery without waiting for buffer exhaustion ===
    for (bool queueViaNeedsEnd : {false, true}) {
        struct SpecResNet {
            struct Node {
                SpecResNet* net{};
                Id id{};
                std::string marker, epoch;
                std::deque<std::pair<Id, wire::Packet>> inbox;
                bool dropFromHost{};
                bool dropHostOptIn{};
                bool dropSpecOptInOnHost{};
                uint32_t replayedResultsFrame{};
                unsigned replayedResultsCount{};
                unsigned postMatchSnapshots{};
                bool resultsPrecededSnapshot{};
            };
            Node h, s;
            Node* byId(Id id) { return id == h.id ? &h : (id == s.id ? &s : nullptr); }
            static steam::Api makeApi(Node& node) {
                auto api = makeBaseSteamApi<401, 402>(&node);
                api.GetSteamID = [](void* p) { return static_cast<Node*>(p)->id; };
                api.GetNumLobbyMembers = [](void*, Id) { return 2; };
                api.GetLobbyMemberByIndex = [](void* p, Id, int idx) {
                    auto& n = *static_cast<Node*>(p);
                    return idx == 0 ? n.net->h.id : n.net->s.id;
                };
                api.GetLobbyData = [](void* p, Id, const char*) {
                    return static_cast<Node*>(p)->net->h.marker.c_str();
                };
                api.SetLobbyData = [](void* p, Id, const char* key, const char* value) {
                    if (!std::strcmp(key, kRoomKey)) static_cast<Node*>(p)->marker = value;
                    return true;
                };
                api.GetLobbyMemberData = [](void* p, Id, Id id, const char*) {
                    auto& n = *static_cast<Node*>(p);
                    if (n.dropHostOptIn && id == ownerId) return "";
                    if (n.dropSpecOptInOnHost && id == specId) return "";
                    auto* target = n.net->byId(id);
                    return target ? target->epoch.c_str() : "";
                };
                api.SetLobbyMemberData = [](void* p, Id, const char*, const char* value) {
                    static_cast<Node*>(p)->epoch = value;
                };
                api.GetPersonaName = [](void*) { return "host"; };
                api.GetFriendPersonaName = [](void*, Id) { return "spec"; };
                api.SendP2PPacket = [](void* p, Id to, const void* src, uint32_t bytes, int, int) {
                    auto& n = *static_cast<Node*>(p);
                    auto* dst = n.net->byId(to);
                    if (!dst || bytes > wire::kMaxBytes) return false;
                    wire::Packet pkt{};
                    pkt.bytes = uint16_t(bytes);
                    std::memcpy(pkt.data, src, bytes);
                    if (n.id == ownerId && dst->dropFromHost) {
                        return true; // Simulate transient drop of final batch & first Results.
                    }
                    dst->inbox.push_back({n.id, pkt});
                    return true;
                };
                api.IsP2PPacketAvailable = [](void* p, uint32_t* bytes, int channel) {
                    auto& q = static_cast<Node*>(p)->inbox;
                    wire::InputBundle ib{};
                    if (q.empty() || (channel == kInputChannel) != q.front().second.copy(ib)) return false;
                    *bytes = q.front().second.bytes;
                    return true;
                };
                api.ReadP2PPacket = [](void* p, void* dst, uint32_t cap, uint32_t* bytes,
                                       Id* from, int) {
                    auto& q = static_cast<Node*>(p)->inbox;
                    REQUIRE(!q.empty() && cap >= q.front().second.bytes);
                    *from = q.front().first;
                    *bytes = q.front().second.bytes;
                    std::memcpy(dst, q.front().second.data, *bytes);
                    q.pop_front();
                    return true;
                };
                REQUIRE(api.complete());
                return api;
            }
        };
        SpecResNet srn{};
        srn.h.net = srn.s.net = &srn;
        srn.h.id = ownerId;
        srn.s.id = specId;
        SteamTransport tH(SpecResNet::makeApi(srn.h)), tS(SpecResNet::makeApi(srn.s));
        tH.testDirect().disableStun();
        tS.testDirect().disableStun();
        tH.setPolicy(TransportPolicy::SteamOnly);
        tS.setPolicy(TransportPolicy::SteamOnly);
        auto alwaysOn = Gate{nullptr, [](void*) { return true; }};
        RoomCode rc{};
        encodeRoomCode(lobby, rc);
        REQUIRE(tH.open(alwaysOn, id) && tH.create(Visibility::Private, 888));
        steam::LobbyCreated cr{1, 0, lobby};
        Client::result->result(&cr, false, Client::call);
        REQUIRE(tS.open(alwaysOn, id) && tS.joinCode(rc, true));
        steam::LobbyEnter en{};
        en.lobby = lobby;
        en.response = 1;
        Client::result->result(&en, false, Client::call);

        uint64_t tNow = 5000;
        auto pumpBoth = [&](unsigned n) {
            Id f{};
            wire::Packet pkt{};
            for (unsigned i = 0; i < n; ++i) {
                tNow += 20;
                tH.beginFrame(tNow);
                while (tH.poll(f, pkt)) {}
                tH.endPoll();
                tH.endFrame();
                tS.beginFrame(tNow);
                while (tS.poll(f, pkt)) {
                    wire::MatchSignal sig{};
                    if (pkt.copy(sig) && sig.action == wire::Signal::Results) {
                        ++srn.s.replayedResultsCount;
                        srn.s.replayedResultsFrame = sig.frame;
                        // Match Coordinator::finishSpectatorResults() clearing transport started_.
                        REQUIRE(tS.finishMatch(sig.revision));
                    }
                    wire::LobbySnapshot ls{};
                    if (pkt.copy(ls) && ls.room.phase == uint8_t(netplay::menu::Phase::PostMatchMenu)) {
                        if (srn.s.replayedResultsCount > 0) {
                            srn.s.resultsPrecededSnapshot = true;
                        }
                        ++srn.s.postMatchSnapshots;
                    }
                }
                tS.endPoll();
                tS.endFrame();
            }
        };
        pumpBoth(10);
        REQUIRE(tH.verifiedInRoster(specId) && tS.verifiedInRoster(ownerId));

        // Build a valid LaunchingMatch BossRaid room (Host=Captain in A1, CPU in A2/B1/B2, Spec in spectators[0]).
        wire::Room matchRoom{};
        matchRoom.revision = 4;
        matchRoom.serial = 2;
        matchRoom.phase = uint8_t(netplay::menu::Phase::LaunchingMatch);
        matchRoom.flags = wire::kScoped | wire::kCpuEmpty;
        matchRoom.rules = {wire::NetMode::BossRaid, 0, 0, 0, 0, 0, 2, 2, 1, 0, 1,
                           0xCAFEBABE12345678ULL, rollback::SyncMode::Delay,
                           rollback::AudioPolicy::ConfirmedOnly, 0};
        matchRoom.seats[0] = {ownerId, wire::SeatRole::Human, 1, 0, 0, 0, 1, 0};
        matchRoom.seats[1] = {0, wire::SeatRole::Cpu, 0, 1, 0, 0, 1, 0};
        matchRoom.seats[2] = {0, wire::SeatRole::Cpu, 0, 27, 0, 0, 1, 0};
        matchRoom.seats[3] = {0, wire::SeatRole::Cpu, 0, 0, 0, 0, 1, 0};
        matchRoom.spectators[0] = specId;
        REQUIRE(tH.setRoom(matchRoom));
        auto snap = wire::make<wire::LobbySnapshot>(tH.status().context);
        snap.room = matchRoom;
        REQUIRE(tH.send(specId, &snap, sizeof(snap)));
        pumpBoth(4);

        auto bar = wire::make<wire::MatchStartBarrier>(tH.status().context);
        bar.room = matchRoom;
        bar.delayFrames = 0;
        bar.syncMode = matchRoom.rules.syncMode;
        bar.audioPolicy = matchRoom.rules.audioPolicy;
        REQUIRE(tH.send(specId, &bar, sizeof(bar)));
        pumpBoth(4);

        // Drop verification right before KO:
        // - queueViaNeedsEnd=false: spectator drops Host opt-in (tests replayEnd + lastMatchFrame_)
        // - queueViaNeedsEnd=true: Host ALSO sees spectator unverified (tests p.needsEnd + p.endFrame)
        srn.s.dropHostOptIn = true;
        srn.s.dropFromHost = true;
        if (queueViaNeedsEnd) {
            srn.h.dropSpecOptInOnHost = true;
        }
        tNow += 300;
        pumpBoth(2);
        REQUIRE(!tS.verifiedInRoster(ownerId));
        if (queueViaNeedsEnd) {
            REQUIRE(!tH.verifiedInRoster(specId));
        }

        auto res = wire::make<wire::MatchSignal>(tH.status().context);
        res.revision = matchRoom.revision;
        res.serial = matchRoom.serial;
        res.action = wire::Signal::Results;
        res.value = 0;
        res.frame = 960;
        REQUIRE(tH.send(specId, &res, sizeof(res)));
        REQUIRE(tH.finishMatch(matchRoom.revision));
        tH.allowSpectatorDrain(matchRoom, ownerId);

        wire::Room postRoom = matchRoom;
        postRoom.revision = matchRoom.revision + 1;
        postRoom.serial = 1;
        postRoom.phase = uint8_t(netplay::menu::Phase::PostMatchMenu);
        REQUIRE(tH.setRoom(postRoom));
        auto postSnap = wire::make<wire::LobbySnapshot>(tH.status().context);
        postSnap.room = postRoom;
        REQUIRE(tH.send(specId, &postSnap, sizeof(postSnap)));
        REQUIRE(srn.s.replayedResultsCount == 0);
        REQUIRE(srn.s.postMatchSnapshots == 0);

        // Recover verification -> Host MUST deliver Results(frame=960) BEFORE PostMatchMenu snapshot,
        // and PostMatchMenu drain MUST accept spectator Prepared(frame=944) + Captain SpectatorFrame tail!
        srn.s.dropHostOptIn = false;
        srn.s.dropFromHost = false;
        srn.h.dropSpecOptInOnHost = false;
        tNow += 300;
        pumpBoth(20);
        REQUIRE(tS.verifiedInRoster(ownerId) && tH.verifiedInRoster(specId));
        REQUIRE(srn.s.replayedResultsCount >= 1);
        REQUIRE(srn.s.replayedResultsFrame == 960u);
        REQUIRE(srn.s.postMatchSnapshots >= 1);
        REQUIRE(srn.s.resultsPrecededSnapshot);

        // Verify Spectator can send Prepared(0, frame=944) and Captain can send final SpectatorFrame(944..959)
        // during PostMatchMenu drain right after reconnecting!
        tS.allowSpectatorDrain(matchRoom, ownerId);
        auto prep = wire::make<wire::MatchSignal>(tS.status().context);
        prep.revision = matchRoom.revision;
        prep.serial = matchRoom.serial;
        prep.action = wire::Signal::Prepared;
        prep.value = 0;
        prep.frame = 944;
        REQUIRE(tS.send(ownerId, &prep, sizeof(prep)));
        bool hostGotPrep = false;
        Id tmpFrom{};
        wire::Packet tmpPkt{};
        tH.beginFrame(tNow += 20);
        while (tH.poll(tmpFrom, tmpPkt)) {
            wire::MatchSignal rx{};
            if (tmpPkt.copy(rx) && rx.action == wire::Signal::Prepared && rx.frame == 944u) {
                hostGotPrep = true;
            }
        }
        tH.endPoll();
        tH.endFrame();
        REQUIRE(hostGotPrep);

        auto tail = wire::make<wire::SpectatorFrame>(tH.status().context);
        tail.revision = matchRoom.revision;
        tail.baseFrame = 944;
        tail.count = 16;
        tail.flags = wire::kSpectatorTerminal;
        tail.winner = 0;
        REQUIRE(tH.send(specId, &tail, sizeof(tail)));
        bool specGotTail = false;
        tS.beginFrame(tNow += 20);
        while (tS.poll(tmpFrom, tmpPkt)) {
            wire::SpectatorFrame rx{};
            if (tmpPkt.copy(rx) && rx.baseFrame == 944u && rx.count == 16u &&
                (rx.flags & wire::kSpectatorTerminal)) {
                specGotTail = true;
            }
        }
        tS.endPoll();
        tS.endFrame();
        REQUIRE(specGotTail);
    }

    cH->shutdown();
    cG->shutdown();
    cS->shutdown();
    std::puts("PASS spectators: P0-1 B-key isolation, P1-1 captain retrack + high-RTT Hello, P1-2 StepScope audio + Results.frame replay, P1-3 Screen-8 drain, P1-4/6 tail recovery, P2-1/3 leave");
}
} // namespace transport_test

struct SoundBuffer final : IDirectSoundBuffer {
    DWORD flags = DSBCAPS_CTRLFREQUENCY, frequency = DSBFREQUENCY_ORIGINAL;
    ULONG refs = 1, starts{}, stops{}, frequencyReads{};
    bool pcm = true, readable = true, plays = true;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void**) override { return E_NOINTERFACE; }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs; }
    ULONG STDMETHODCALLTYPE Release() override { return --refs; }
    HRESULT STDMETHODCALLTYPE GetCaps(DSBCAPS* caps) override {
        caps->dwBufferBytes = 96000;
        caps->dwFlags = flags;
        return DS_OK;
    }
    HRESULT STDMETHODCALLTYPE GetFormat(WAVEFORMATEX* fmt, DWORD, DWORD*) override {
        fmt->wFormatTag = WAVE_FORMAT_PCM;
        fmt->nBlockAlign = 2;
        fmt->nSamplesPerSec = 48000;
        return pcm ? DS_OK : E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE GetFrequency(DWORD* hz) override {
        ++frequencyReads;
        *hz = frequency;
        return readable ? DS_OK : E_FAIL;
    }
    HRESULT STDMETHODCALLTYPE Stop() override { ++stops; return DS_OK; }
    HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD pos) override { return pos ? E_FAIL : DS_OK; }
    HRESULT STDMETHODCALLTYPE SetPan(LONG) override { return DSERR_CONTROLUNAVAIL; }
    HRESULT STDMETHODCALLTYPE SetVolume(LONG) override { return DSERR_CONTROLUNAVAIL; }
    HRESULT STDMETHODCALLTYPE Play(DWORD, DWORD, DWORD) override {
        ++starts;
        return plays ? DS_OK : DSERR_BUFFERLOST;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentPosition(DWORD*, DWORD*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetVolume(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetPan(LONG*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetStatus(DWORD*) override { std::abort(); }
    HRESULT STDMETHODCALLTYPE Initialize(IDirectSound*, const DSBUFFERDESC*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Lock(DWORD, DWORD, void**, DWORD*, void**, DWORD*, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFormat(const WAVEFORMATEX*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetFrequency(DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Unlock(void*, DWORD, void*, DWORD) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE Restore() override { return E_NOTIMPL; }
};

void routeTest() {
    wchar_t temp[MAX_PATH]{};
    const DWORD tempLen = GetTempPathW(MAX_PATH, temp);
    REQUIRE(tempLen && tempLen < MAX_PATH);
    REQUIRE(swprintf_s(modDirectory, L"%sroutes_%lu_%llu\\", temp, GetCurrentProcessId(),
                       GetTickCount64()) > 0 && CreateDirectoryW(modDirectory, nullptr));
    const auto route = online_host::hooks().route;
    REQUIRE(route);
    netplay::steam::SessionState state{};
    state.active = state.relay = 1;
    state.queuedBytes = 200;
    state.queuedPackets = 3;
    constexpr uint64_t now = 0x123456789ULL;
    using netplay::transport::TransportPolicy;
    using netplay::transport::LinkRoute;
    route(2, 400, 17, 4, 12, now, &state, TransportPolicy::SteamOnly, LinkRoute::SteamRelay);
    route(2, 17, 17, 0, 13, now + 1000, nullptr, TransportPolicy::Smart, LinkRoute::Unknown);
    route(2, 5, 5, 0, 14, now + 2000, nullptr, TransportPolicy::PureP2P, LinkRoute::UdpLan);
    wchar_t path[MAX_PATH]{};
    REQUIRE(appendPath(path, modDirectory, L"rollback_telemetry.log"));
    std::ifstream file(path);
    i18n::Json known, unknown, direct;
    REQUIRE(file >> known >> unknown >> direct);
    const i18n::Json expected{{"event", "lobby_rtt"}, {"seat", 2}, {"raw_ms", 400},
                              {"ping_ms", 17}, {"jitter_ms", 4}, {"samples", 12},
                              {"now_ms", now}, {"using_relay", true}, {"queued_bytes", 200},
                              {"queued_packets", 3}, {"policy", "steam_only"}, {"transport", "steam_relay"}};
    REQUIRE(known == expected && unknown.at("using_relay").is_null() &&
            unknown.at("queued_bytes") == -1 && unknown.at("queued_packets") == -1);
    REQUIRE(unknown.at("policy") == "smart" && unknown.at("transport") == "unknown");
    REQUIRE(direct.at("policy") == "pure_p2p" && direct.at("transport") == "udp_ipv4_lan" &&
            direct.at("using_relay").is_null());
    file.close();
    DeleteFileW(path);
    RemoveDirectoryW(modDirectory);
    modDirectory[0] = 0;
    std::puts("PASS lobby_rtt JSON, 64-bit timestamp, relay and unavailable route");
}

void soundTest() {
    SoundBuffer first, duplicate;
    host::Buffer* buffers[]{&first, &duplicate};
    Word sound[8]{0, Word(buffers), 0, 0, 2, 0, 0, 0};
    system_voice::sound(400) = sound;
    system_voice::combined[0].reset(sound);
    auto& sink = host::sink;
    for (int i = 0; i < 6; ++i) {
        first.frequency = i == 1 ? 24000 : i == 2 ? 1 : DSBFREQUENCY_ORIGINAL;
        first.pcm = i != 3;
        first.readable = i != 4;
        first.flags = i == 5 ? 0 : DSBCAPS_CTRLFREQUENCY;
        const auto before = first.frequencyReads;
        rb::AudioDurations table;
        REQUIRE(table.load([&](Word slot, rb::ClipSource& c) { return sink.load(slot, c); }, 9));
        REQUIRE(sink.pinned == 2 && first.refs == 3 && duplicate.refs == 1);
        REQUIRE(first.frequencyReads - before == (i == 3 || i == 5 ? 0u : 2u));
        const bool timed = i < 2 || i == 5;
        for (auto slot : {400u, rb::kSounds}) {
            REQUIRE(table[slot].ticks == (timed ? (i == 1 ? 120u : 60u) : 0u));
            REQUIRE(table[slot].untimed != timed);
        }
        first.plays = i != 4;
        sink.stock({rb::CueKind::Voice, 400, 0, 0});
        REQUIRE(sink.tryCombined({1, 0, 1}) == first.plays);
        sink.stock({rb::CueKind::GroupStop, 400, 0, 0});
        REQUIRE(sink.failures == (first.plays ? 0u : 2u));
        REQUIRE(sink.clear() == 2 && first.refs == 1);
    }
    REQUIRE(first.starts == 12 && first.stops == 18 && !duplicate.starts && !duplicate.stops);
    system_voice::combined[0].release(); // Stack descriptor has no native deleting destructor.
    sound[4] = 65;
    rb::ClipSource bad{};
    REQUIRE(sink.load(400, bad) && !bad.samples && !bad.rate && !sink.pinned);
    system_voice::sound(400) = nullptr;
    sink.clear();
    std::puts("PASS DirectSound duplicates, original/current Hz, invalid Hz, unreadable PCM, "
              "failed GetFrequency/Play, absent controls, refs balanced, GetStatus never called");
}

void setupFighters(const nb::MatchSetup& m) {
    static Word characters[4]{0, 0, 0, 52}, commands[12]{}, info[6]{};
    static BYTE frame[0x4c]{}, pattern[0x38]{};
    static Word frames[]{0, Word(frame), sizeof frame, 1};
    static Word patterns[]{0, Word(pattern), sizeof pattern, 1};
    static Word root[]{0, Word(patterns)}, ref = Word(root);
    nb::detail::put(frame + 0x38, Word(info));
    nb::detail::put(pattern + 0x34, Word(frames));
    battleWord(0x1C5144) = Word(characters);
    for (Word i = 0; i < 4; ++i) {
        auto* s = gameImage + nb::fighters + i * nb::fighterStride;
        battleWord(rb::kSorted + i * 4) = Word(s);
        if (i >= 2 && m.mode == nb::Mode::Duel) {
            continue;
        }
        *s = 1;
        s[5] = m.seats[nb::seatForSlot(m.mode, i)].cid;
        nb::detail::put(s + 0x33C, Word(commands));
        nb::detail::put(s + 4 + 0x31C, Word(frame));
        nb::detail::put(s + 4 + 0x324, Word(s));
        nb::detail::put(s + 4 + 0x32C, Word(&ref));
        nb::detail::put(s + 4 + 0xB8, 11400);
    }
}

// Emulate the continuation after nodeAHook's three native register saves.
unsigned nativeNodes{};
__declspec(naked) void nativeNode() {
    __asm {
        pop edi
        pop esi
        pop ebx
        inc dword ptr [nativeNodes]
        ret
    }
}

void drawGate(rb::Runtime& rt) {
    const auto next = rollback_x86::nodeANext;
    rollback_x86::nodeANext = DWORD(nativeNode);
    for (int pass = 0; pass < 3; ++pass) {
        const bool silent = pass == 2;
        rb::FrameAudio journal{};
        rb::StepScope scope(rt.pin.image, journal, rt.ext.audio, rt.table, 0, silent, true);
        REQUIRE(scope.valid());
        rb::selftest::Trace trace{};
        rb::Transaction tx(rt.layers, rt.ext, trace, rt.pin);
        if (pass == 1) tx.enableDiagnostics();
        REQUIRE(rb::transactionActive && rb::interceptDraw == (pass != 0));
        const auto before = nativeNodes;
        rollback_x86::nodeAHook();
        REQUIRE(nativeNodes == before + unsigned(!silent) && trace.renders == unsigned(pass == 1));
    }
    REQUIRE(!rb::transactionActive && !rb::interceptDraw);
    rollback_x86::nodeANext = next;
    std::puts("PASS x86 visible draw fast path, diagnostic counting and silent suppression");
}

static unsigned nativeRefracts{}, nativeTransitions{}, transitionCleanups{}, nativeProbes{};
static DWORD probeCounterVal{};

__declspec(naked) void nativeRefract() {
    __asm {
        inc dword ptr [nativeRefracts]
        ret
    }
}
__declspec(naked) void nativeTransition() {
    __asm {
        inc dword ptr [nativeTransitions]
        ret
    }
}
__declspec(naked) void transitionCleanup() {
    __asm {
        inc dword ptr [transitionCleanups]
        ret
    }
}
__declspec(naked) void nativeProbeFn() {
    __asm {
        inc dword ptr [nativeProbes]
        ret
    }
}

__declspec(noinline) void callTransitionWithEax(DWORD val) {
    __asm {
        mov eax, val
        call rollback_x86::transitionHook
    }
}

void sparseAndHooksTest(rb::Runtime& rt) {
    auto* p = rt.pin.image.data;
    // 1. Final Draw (0x1C5140 == 0xFF) stays Open; real KO (1) fences Confirm.
    battleWord(0x1C5140) = 0xFF;
    REQUIRE(rb::boundary(rt.pin) == rb::Boundary::Open);
    battleWord(0x1C5140) = 1;
    REQUIRE(rb::boundary(rt.pin) == rb::Boundary::Confirm);
    battleWord(0x1C5140) = 0;

    // 2. transitionObject: 3000/1002/1004 stay Open; 1000/1001/1003 return Confirm.
    for (uint16_t t : {uint16_t(0), uint16_t(28), uint16_t(1002), uint16_t(1004), uint16_t(3000)}) {
        p[rb::kSmall] = 1;
        mbaa::store<uint16_t>(p + rb::kSmall, 8, t);
        REQUIRE(rb::boundary(rt.pin) == rb::Boundary::Open);
    }
    for (uint16_t t : {uint16_t(1000), uint16_t(1001), uint16_t(1003)}) {
        p[rb::kSmall] = 1;
        mbaa::store<uint16_t>(p + rb::kSmall, 8, t);
        REQUIRE(rb::boundary(rt.pin) == rb::Boundary::Confirm);
    }
    std::memset(p + rb::kSmall, 0, 0x60);

    // 3. Sparse pools + multi-hop retired kLarge closure + trails with 0x1C0808 == 0.
    const Word largeBodyBase = rb::state_detail::address(rt.pin, rb::kLarge + 4);
    BYTE* const smallBase = p + rb::kSmall;
    BYTE* const largeBase = p + rb::kLarge;
    BYTE* const stageBase = p + rb::kStage;

    // Set boundary active slots in small (0, 513, 3999), large (0, 77, 999), stage (0, 1001, 1999).
    for (Word idx : {0u, 513u, 3999u}) {
        smallBase[idx * 0x60u] = 1;
        smallBase[idx * 0x60u + 0x5Fu] = BYTE(idx ^ 0xA5u);
    }
    for (Word idx : {0u, 77u, 999u}) {
        largeBase[idx * 0x33Cu] = 1;
        largeBase[idx * 0x33Cu + 0x33Bu] = BYTE(idx ^ 0x5Au);
    }
    for (Word idx : {0u, 1001u, 1999u}) {
        stageBase[idx * 0x2Cu] = 1;
        stageBase[idx * 0x2Cu + 0x2Bu] = BYTE(idx ^ 0x3Cu);
    }
    // Multi-hop retired kLarge chain: active[12] -> retired[11] -> retired[10], plus small[5] -> retired[20].
    largeBase[12u * 0x33Cu] = 1;
    mbaa::store<Word>(largeBase + 12u * 0x33Cu + 4, 0x2CC, largeBodyBase + 11u * 0x33Cu);
    largeBase[11u * 0x33Cu] = 0;
    largeBase[11u * 0x33Cu + 0x104u] = 0x11;
    mbaa::store<Word>(largeBase + 11u * 0x33Cu + 4, 0x2CC, largeBodyBase + 10u * 0x33Cu);
    largeBase[10u * 0x33Cu] = 0;
    largeBase[10u * 0x33Cu + 0x108u] = 0x22;
    smallBase[5u * 0x60u] = 1;
    mbaa::store<Word>(smallBase + 5u * 0x60u, 4, largeBodyBase + 20u * 0x33Cu);
    largeBase[20u * 0x33Cu] = 0;
    largeBase[20u * 0x33Cu + 0x10Cu] = 0x33;

    // Contiguous active-fighter trails with 0x1C0808 == 0 (superflash boolean off).
    battleWord(0x1C0808) = 0;
    p[0x1C0810 + 0x10] = 0x77;
    p[0x1C0810 + 0xF00 + 0x20] = 0x88;

    rt.ext.history.next = rt.ext.audio.tick = 0;
    REQUIRE(rt.ring.save(rt.pin, 0, rt.ext));

    // Mutate everything: deactivate old slots, spawn new ones, clobber retired kLarge & trails.
    for (Word idx : {0u, 513u, 3999u}) std::memset(smallBase + idx * 0x60u, 0, 0x60);
    for (Word idx : {0u, 77u, 999u}) std::memset(largeBase + idx * 0x33Cu, 0, 0x33C);
    for (Word idx : {0u, 1001u, 1999u}) std::memset(stageBase + idx * 0x2Cu, 0, 0x2C);
    smallBase[123u * 0x60u] = 1;
    largeBase[456u * 0x33Cu] = 1;
    stageBase[789u * 0x2Cu] = 1;
    largeBase[10u * 0x33Cu] = 1; largeBase[10u * 0x33Cu + 0x108u] = 0xEE;
    largeBase[11u * 0x33Cu] = 1; largeBase[11u * 0x33Cu + 0x104u] = 0xDD;
    largeBase[20u * 0x33Cu] = 1; largeBase[20u * 0x33Cu + 0x10Cu] = 0xCC;
    p[0x1C0810 + 0x10] = 0x00;
    p[0x1C0810 + 0xF00 + 0x20] = 0x00;

    REQUIRE(rt.ring.restore(rt.pin, 0, rt.ext));
    for (Word idx : {0u, 513u, 3999u}) {
        REQUIRE(smallBase[idx * 0x60u] == 1 && smallBase[idx * 0x60u + 0x5Fu] == BYTE(idx ^ 0xA5u));
    }
    for (Word idx : {0u, 77u, 999u}) {
        REQUIRE(largeBase[idx * 0x33Cu] == 1 && largeBase[idx * 0x33Cu + 0x33Bu] == BYTE(idx ^ 0x5Au));
    }
    for (Word idx : {0u, 1001u, 1999u}) {
        REQUIRE(stageBase[idx * 0x2Cu] == 1 && stageBase[idx * 0x2Cu + 0x2Bu] == BYTE(idx ^ 0x3Cu));
    }
    REQUIRE(smallBase[123u * 0x60u] == 0 && largeBase[456u * 0x33Cu] == 0 && stageBase[789u * 0x2Cu] == 0);
    REQUIRE(largeBase[10u * 0x33Cu] == 0 && largeBase[10u * 0x33Cu + 0x108u] == 0x22);
    REQUIRE(largeBase[11u * 0x33Cu] == 0 && largeBase[11u * 0x33Cu + 0x104u] == 0x11);
    REQUIRE(largeBase[20u * 0x33Cu] == 0 && largeBase[20u * 0x33Cu + 0x10Cu] == 0x33);
    REQUIRE(p[0x1C0810 + 0x10] == 0x77 && p[0x1C0810 + 0xF00 + 0x20] == 0x88);

    // 4. Fast vs Diagnostic CPF witness check.
    p[rb::kCpf + 0x100] ^= 1;
    REQUIRE(rt.ring.current(rt.pin)); // Fast ignores interior CPF bytes
    p[rb::kCpf + 0x100] ^= 1;
    battleWord(rb::kCpf) ^= 1;
    REQUIRE(!rt.ring.current(rt.pin)); // Fast catches guardRate canary
    battleWord(rb::kCpf) ^= 1;
    rb::SnapshotRing diagRing;
    REQUIRE(diagRing.allocate(true));
    // Clean pools so diagRing's full edges() sees only valid fighter roots.
    std::memset(smallBase, 0, 4000u * 0x60u);
    std::memset(largeBase, 0, 1000u * 0x33Cu);
    std::memset(stageBase, 0, 2000u * 0x2Cu);
    std::memset(p + 0x1C0810, 0, 480u * 0x20u);
    REQUIRE(diagRing.save(rt.pin, 0, rt.ext));
    p[rb::kCpf + rb::kCpfSize - 1] ^= 1;
    REQUIRE(!diagRing.current(rt.pin)); // Diagnostic catches tail 1-bit flip
    p[rb::kCpf + rb::kCpfSize - 1] ^= 1;
    diagRing.release();

    // 5. ExactWitness canonicalizes dirty inactive pool slots + injectAll().
    smallBase[50u * 0x60u] = 0; smallBase[50u * 0x60u + 0x20u] = 0xAB;
    largeBase[50u * 0x33Cu] = 0; largeBase[50u * 0x33Cu + 0x20u] = 0xCD;
    stageBase[50u * 0x2Cu] = 0; stageBase[50u * 0x2Cu + 0x10u] = 0xEF;
    auto witness = std::make_unique<rb::selftest::ExactWitness>();
    witness->capture(rt.pin, rt.ext);
    smallBase[50u * 0x60u + 0x20u] = 0;
    largeBase[50u * 0x33Cu + 0x20u] = 0;
    stageBase[50u * 0x2Cu + 0x10u] = 0;
    REQUIRE(witness->compare(rt.pin, rt.ext).bits == 0);
    REQUIRE(witness->injectAll(rt.pin, rt.ext) > 0);

    // 6. x86 hooks: refractDrawHook, transitionHook fast-reject, RB_PROBE in-order & skipped.
    const auto savedRefract = rollback_x86::refractDrawNext;
    const auto savedTrans = rollback_x86::transitionNext;
    const auto savedClean = rollback_x86::cleanup;
    const auto savedBattle = rollback_x86::battleNext;
    const auto savedCam = rollback_x86::cameraNext;
    const auto savedScene = rollback_x86::sceneNext;
    const auto savedTick = rollback_x86::tickNext;
    const auto savedCounter = rollback_x86::counter;
    rollback_x86::refractDrawNext = DWORD(nativeRefract);
    rollback_x86::transitionNext = DWORD(nativeTransition);
    rollback_x86::cleanup = DWORD(transitionCleanup);
    rollback_x86::battleNext = DWORD(nativeProbeFn);
    rollback_x86::cameraNext = DWORD(nativeProbeFn);
    rollback_x86::sceneNext = DWORD(nativeProbeFn);
    rollback_x86::tickNext = DWORD(nativeProbeFn);
    rollback_x86::counter = DWORD(&probeCounterVal);

    for (int pass = 0; pass < 3; ++pass) {
        const bool silent = pass == 2;
        rb::FrameAudio journal{};
        rb::StepScope scope(rt.pin.image, journal, rt.ext.audio, rt.table, 0, silent, true);
        REQUIRE(scope.valid());
        rb::selftest::Trace trace{};
        rt.ext.isolation = {};
        rb::Transaction tx(rt.layers, rt.ext, trace, rt.pin);
        if (pass == 1) tx.enableDiagnostics();
        const auto before = nativeRefracts;
        rollback_x86::refractDrawHook();
        REQUIRE(nativeRefracts == before + unsigned(!silent) &&
                rt.ext.isolation.shaderRequests == unsigned(pass == 1));
    }
    {
        rb::FrameAudio journal{};
        rb::StepScope scope(rt.pin.image, journal, rt.ext.audio, rt.table, 0, false, true);
        REQUIRE(scope.valid());
        rb::selftest::Trace trace{};
        rt.ext.isolation = {};
        rb::Transaction tx(rt.layers, rt.ext, trace, rt.pin);
        for (DWORD v : {0u, 28u, 256u, 999u, 1002u, 1004u, 3000u, 0xFFFFFFFFu}) {
            const auto b = nativeTransitions;
            callTransitionWithEax(v);
            REQUIRE(nativeTransitions == b + 1 && !tx.veto);
        }
        for (DWORD v : {1000u, 1001u, 1003u}) {
            tx.veto = false;
            const auto c = transitionCleanups;
            callTransitionWithEax(v);
            REQUIRE(transitionCleanups == c + 1 && tx.veto);
        }
        tx.veto = false;
        tx.hit(rb::selftest::Probe::Gate);
        const auto oldCounter = probeCounterVal;
        rollback_x86::battleHook();
        rollback_x86::cameraHook();
        rollback_x86::sceneHook();
        rollback_x86::tickHook();
        REQUIRE(tx.probes() == 0x12345 && probeCounterVal == oldCounter + 1);
    }
    {
        rb::FrameAudio journal{};
        rb::StepScope scope(rt.pin.image, journal, rt.ext.audio, rt.table, 0, false, true);
        rb::selftest::Trace trace{};
        rb::Transaction tx(rt.layers, rt.ext, trace, rt.pin);
        tx.hit(rb::selftest::Probe::Gate);
        rollback_x86::cameraHook(); // skipped battleHook -> poison
        REQUIRE(tx.probes() == 0xFFFFFFFFu);
    }
    rollback_x86::refractDrawNext = savedRefract;
    rollback_x86::transitionNext = savedTrans;
    rollback_x86::cleanup = savedClean;
    rollback_x86::battleNext = savedBattle;
    rollback_x86::cameraNext = savedCam;
    rollback_x86::sceneNext = savedScene;
    rollback_x86::tickNext = savedTick;
    rollback_x86::counter = savedCounter;

    // Re-save clean frame 0 into rt.ring so subsequent tests see a fresh witness.
    rt.ring.invalidate();
    REQUIRE(rt.ring.save(rt.pin, 0, rt.ext));
    std::puts("PASS sparse pools, retired kLarge closure, trails, Fast/Diag CPF, Final Draw, hooks & ExactWitness");
}

void exercise(nb::Mode mode, bool custom, bool skip) {
    std::memset(gameImage, 0, nb::imageSize);
    battleWord(nb::detail::screen) = 25;
    battleWord(0x1BB170) = Word(gameImage + nb::detail::settings);
    battleWord(0x1CA9B8) = Word(gameImage + nb::detail::manager);
    battleWord(0x1CA984) = 0; // Local Effects OFF must be forced ON during online battle and restored.
    battleWord(0x3B6234) = 1;
    nb::MatchSetup m{};
    m.mode = mode;
    m.humanMask = mode == nb::Mode::Team ? 15 : 5;
    m.tagCpuMask = mode == nb::Mode::Tag ? 10 : 0;
    m.rounds = m.timerSpeed = 2;
    m.stageId = 1;
    m.matchSeed64 = 222;
    m.seats[0] = {1, 0, 0};
    m.seats[1] = {7, 0, 0};
    m.seats[2] = {2, 0, 0};
    m.seats[3] = {6, 1, 3};
    constexpr auto cross = uint16_t(IntroId::ArcCielCross_Legacy);
    m.intro = {{cross, cross}, 99};
    REQUIRE(online_host::legalIntro(m) == (mode != nb::Mode::Team));
    m.intro.id[1] = 0;
    REQUIRE(!online_host::legalIntro(m));
    m.intro = {};
    if (mode != nb::Mode::Team) {
        m.intro = {{cross, cross}, 99};
    }
    auto& bridge = online().battle();
    host::diagnostic = !custom;
    host::resources = 0;
    if (custom) {
        nb::Host adapter{};
        adapter.authorized = [](void*, const nb::MatchSetup& setup) noexcept {
            return online_host::legalIntro(setup);
        };
        adapter.bind = [](void*, const nb::MatchSetup&, const nb::PortMap&) noexcept { return true; };
        adapter.unbind = [](void*, nb::Exit) noexcept {};
        REQUIRE(bridge.begin({gameImage, nb::imageSize}, m, adapter));
        REQUIRE(battleWord(0x1CA984) == 1);
        REQUIRE(bridge.initializeMatch());
        REQUIRE(battleWord(0x1CA984) == 1);
    } else {
        battleWord(nb::detail::screen) = 8;
        battleWord(0x1CA794) = Word(mode);
        battleWord(0x3B6228) = 1;
    }
    if (!custom && mode == nb::Mode::Duel) {
        // Exercise the real loader join with a stale and a valid generation.
        g_introLoading.store(7);
        g_introLoaded.store(6);
        completePrebattleLoad();
        REQUIRE(!g_introLoading.load() && !g_introMatch.load.generation);
        battleWord(mbaa::rva::battle::kRecording) = 1;
        battleWord(0x3E9BC8) = battleWord(kLoadedStage) = 1;
        g_localBossOwner = LocalBossOwner::Player;
        for (unsigned i = 0; i < 2; ++i) {
            auto* cfg = tagSlotCfg(i);
            cfg[2] = i + 1;
            cfg[4] = i;
        }
        g_introLoad = currentPrebattleLoad();
        g_introLoad.generation = 8;
        g_introLoaded.store(8);
        g_introLoading.store(8);
        REQUIRE(authorizedPrebattle(g_introLoad, true));
        completePrebattleLoad();
        REQUIRE(!g_introLoading.load() && g_introMatch.load.generation == 8 &&
                g_introMatch.stage == 1);
        g_localBossOwner = LocalBossOwner::None;
        battleWord(mbaa::rva::battle::kRecording) = 0;
        std::puts("PASS completePrebattleLoad rejected stale generation, joined 8, loading=0");
    }
    setupFighters(m);
    host::observeLoad();
    REQUIRE(host::resources == 1);
    battleWord(nb::detail::screen) = 1;
    if (custom) {
        REQUIRE(bridge.initializeRound());
    } else {
        REQUIRE(host::localFight());
    }
    if (mode != nb::Mode::Team) {
        auto& introMatch = g_introMatch;
        introMatch.stage = 1;
        introMatch.load.cid[0] = 1;
        introMatch.load.cid[1] = 2;
        const auto kind = mode == nb::Mode::Tag ? IntroMode::TagLocal : IntroMode::VsLocal;
        REQUIRE(custom ? beginOnlineIntro(introMatch, kind)
                       : g_prebattle.beginAgreedMatch(kind, 1, 2, 1, cross, cross, 99));
        REQUIRE(g_prebattle.introSubSeed == 99 && intro::isCross());
        introMatch.generation = intro::cross.generation = g_prebattle.matchGeneration;
        g_introHot = 1;
        REQUIRE(!host::stable());
        intro::closeCurtain(skip ? 1 : 0, skip ? 0 : 4);
        REQUIRE(!g_introHot && !intro::cross.generation && !g_prebattle.active && g_prebattle.introCompleted);
    }
    gameImage[nb::detail::pulse] = 0;
    gameImage[0x1BB6A1] = 0xff;
    gameImage[0xF1EB98] = 1;
    battleWord(0x3B40A4) = 0xff;
    battleWord(0x1C9C58) = 999;
    // Test both a missing DirectSound device and a present device with an empty bank.
    i18n::global<void*>(system_voice::soundDevice) = skip ? gameImage : nullptr;
    BYTE scene[64]{};
    auto rt = std::make_unique<rb::Runtime>();
    const auto teamActive = g_teamCircuit;
    const auto tagActive = g_tagBattleFlag;
    g_teamCircuit = custom && mode == nb::Mode::Team;
    g_tagBattleFlag = custom && mode == nb::Mode::Tag;
    REQUIRE(rt->prepare(host::ports(), {gameImage, nb::imageSize}, scene, 42, 0));
    REQUIRE(host::stable() && rb::boundary(rt->pin) == rb::Boundary::Open);
    REQUIRE(!g_introLoading.load() && !g_introHot && !intro::cross.generation);
    g_introLoading.store(9);
    REQUIRE(!host::stable());
    g_introLoading.store(0);
    g_introHot = 1;
    REQUIRE(!host::stable());
    g_introHot = 0;
    intro::cross.generation = 9;
    REQUIRE(!host::stable());
    intro::cross.generation = 0;
    REQUIRE(host::stable());
    REQUIRE(rt->pin.audioDigest && !host::sink.pinned);
    REQUIRE(host::transfer(rt->ext, false) && rt->ring.save(rt->pin, 0, rt->ext));
    REQUIRE(rt->ring.restore(rt->pin, 0, rt->ext) && host::transfer(rt->ext, true));
    if (mode == nb::Mode::Team && custom && !skip) {
        drawGate(*rt);
        sparseAndHooksTest(*rt);
        auto* body = tagFighterBody(0);
        auto* partner = tagFighterBody(2);
        teamAt<int>(body, 0xB8) = 0;
        REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Confirm); // HP zero, KO not committed
        body[0x1B2] = 1;
        gameImage[0x1BEFFC] = 9;
        REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Open);
        partner[0x1B2] = 1;
        REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Confirm);
        partner[0x1B2] = 0;
        battleWord(0x1C9C78) = 1;
        REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Confirm);
        battleWord(0x1C9C78) = 0;
        for (unsigned i = 0; i < tag::kForcedKoMaxWaitFrames - 1; ++i) {
            REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Open);
            teamAfterRoundCheck(0);
        }
        REQUIRE(!g_teamFrozenMask && g_team.round.slot[0].age == 179);
        REQUIRE(host::transfer(rt->ext, false) && rt->ring.save(rt->pin, 0, rt->ext));
        teamAfterRoundCheck(0);
        REQUIRE(g_teamFrozenMask == 1 && !gameImage[0x1BEFFC] && body[0x174]);
        REQUIRE(rt->ring.restore(rt->pin, 0, rt->ext) && host::transfer(rt->ext, true));
        REQUIRE(!g_teamFrozenMask && g_team.round.slot[0].age == 179 &&
                gameImage[0x1BEFFC] == 9 && !body[0x174]);
        teamAfterRoundCheck(0);
        REQUIRE(g_teamFrozenMask == 1 && !gameImage[0x1BEFFC] && body[0x174]);
        teamRevive(body);
        body[0x1B2] = 0;
        teamAt<int>(body, 0xB8) = 11400;
        std::puts("PASS TEAM nonterminal KO 180 open ticks, freeze restored/replayed, last KO fenced");
        LARGE_INTEGER hz{}, start{}, end{};
        REQUIRE(QueryPerformanceFrequency(&hz) && QueryPerformanceCounter(&start));
        for (unsigned i = 0; i < 512; ++i) {
            rt->ext.history.next = rt->ext.audio.tick = i;
            REQUIRE(rt->ring.save(rt->pin, i, rt->ext) && rt->ring.current(rt->pin));
            REQUIRE(rt->ring.restore(rt->pin, i, rt->ext));
        }
        REQUIRE(QueryPerformanceCounter(&end));
        std::printf("PASS synthetic snapshot bytes=%u save+verify+restore=%.3fms mean\n",
                    rb::bytes(), 1000.0 * double(end.QuadPart - start.QuadPart) / double(hz.QuadPart) / 512);
    }
    if (mode == nb::Mode::Tag && custom && !skip) {
        auto& swap = battleWord(nb::stats + 4);
        for (auto value : {0xC8u, 0xFEu, 0xFFu, 0x100u}) {
            swap = value;
            REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Confirm);
        }
        swap = 0x64;
        g_tag.session.meter[0].retreatWatchTicks = 62;
        REQUIRE(rb::boundary(rt->pin) == rb::Boundary::Open);
        REQUIRE(host::transfer(rt->ext, false) && rt->ring.save(rt->pin, 0, rt->ext));
        swap = 0x65;
        g_tag.session.meter[0].retreatWatchTicks = 0;
        REQUIRE(rt->ring.restore(rt->pin, 0, rt->ext) && host::transfer(rt->ext, true));
        REQUIRE(swap == 0x64 && g_tag.session.meter[0].retreatWatchTicks == 62);
        swap = 0;
        g_tag.session.meter[0].retreatWatchTicks = 0;
        std::puts("PASS TAG retreat restored, entry and swap commit fenced");
    }
    if (custom && mode == nb::Mode::Duel) {
        rb::ConfirmReason why = rb::ConfirmReason::None;
        // Round 2+ leaves 0x1BB6A1 set to previous round winner (0 or 1) in Duel/Tag/Team.
        for (BYTE winner : {BYTE(0), BYTE(1)}) {
            gameImage[0x1BB6A1] = winner;
            why = rb::ConfirmReason::None;
            REQUIRE(rb::boundary(rt->pin, &why) == rb::Boundary::Open &&
                    why == rb::ConfirmReason::None);
            rt->ring.invalidate();
            REQUIRE(rt->ring.save(rt->pin, 0, rt->ext) && rt->ring.current(rt->pin));
            REQUIRE(rt->ring.restore(rt->pin, 0, rt->ext));
            // Identity must still catch an unexpected 0x1BB6A1 mutation across snapshots.
            gameImage[0x1BB6A1] = winner ^ 1u;
            REQUIRE(!rt->ring.current(rt->pin));
            REQUIRE(!rt->ring.restore(rt->pin, 0, rt->ext));
            gameImage[0x1BB6A1] = winner;
        }
        gameImage[0x1BB6A1] = 2; // invalid winner value still blocks
        REQUIRE(rb::boundary(rt->pin, &why) == rb::Boundary::Confirm &&
                why == rb::ConfirmReason::RoundEnd);
        gameImage[0x1BB6A1] = 0xff;

        tagFighterBody(0)[0x1B2] = 1;
        REQUIRE(rb::boundary(rt->pin, &why) == rb::Boundary::Confirm &&
                why == rb::ConfirmReason::FighterKo);
        tagFighterBody(0)[0x1B2] = 0;
        gameImage[nb::detail::pulse] = 1;
        REQUIRE(rb::boundary(rt->pin, &why) == rb::Boundary::Confirm &&
                why == rb::ConfirmReason::BattlePhase);
        gameImage[nb::detail::pulse] = 0;
        gameImage[0x1C441F] = 1;
        REQUIRE(rb::boundary(rt->pin, &why) == rb::Boundary::Confirm &&
                why == rb::ConfirmReason::PauseTimer);
        gameImage[0x1C441F] = 0;

        // Exercise Driver confirmReasons[] telemetry, veto, and hasGuardFor()/lastBoundaryConfirm() caching.
        {
            struct MiniHost {
                rb::Boundary mode = rb::Boundary::Confirm;
                rb::ConfirmReason why = rb::ConfirmReason::BattlePhase;
                bool vetoNext = false;
                rb::Boundary boundary(rb::Frame, rb::ConfirmReason* out = nullptr) noexcept {
                    if (mode == rb::Boundary::Confirm && out) {
                        *out = why;
                    }
                    return mode;
                }
                void invalidate() noexcept {}
                bool save(rb::Frame) noexcept { return true; }
                bool restore(rb::Frame) noexcept { return true; }
                bool emit(uint64_t, rb::Frame, const rb::Cue&) noexcept { return true; }
                rb::Simulation simulate(const rb::Step&, rb::FrameAudio&,
                                        rb::Hash& digest) noexcept {
                    if (vetoNext) {
                        vetoNext = false;
                        return rb::Simulation::RequireConfirmation;
                    }
                    digest = 1;
                    return rb::Simulation::Done;
                }
            } mini;
            rb::Driver drv;
            REQUIRE(drv.reset({1, {1, 0, 1, 0}, rb::SyncMode::Rollback, rb::AudioPolicy::ConfirmedOnly},
                              100));
            // Early Wait (needsLocalInput) before boundary() -> hasGuardFor(0) must be false.
            REQUIRE(drv.advance(100, mini) == rb::Result::Wait);
            REQUIRE(!drv.hasGuardFor(0));
            // Confirmed step on frame 0 -> advances to frame 1, confirmReasons[BattlePhase] == 1.
            REQUIRE(drv.submitLocal({}));
            REQUIRE(drv.advance(100, mini) == rb::Result::Advance);
            REQUIRE(drv.hasGuardFor(0) && drv.lastBoundaryConfirm(0) && !drv.hasGuardFor(1));
            REQUIRE(drv.telemetry().confirmedSteps == 1 &&
                    drv.telemetry().confirmReasons[size_t(rb::ConfirmReason::BattlePhase)] == 1);
            // Open step on frame 1 -> advances to frame 2, openSteps == 1.
            mini.mode = rb::Boundary::Open;
            REQUIRE(drv.submitLocal({}));
            REQUIRE(drv.advance(116, mini) == rb::Result::Advance);
            REQUIRE(drv.hasGuardFor(1) && !drv.lastBoundaryConfirm(1) && !drv.hasGuardFor(2) &&
                    drv.telemetry().openSteps == 1);
            // Speculative veto on frame 2 -> fence_ = 2, hasGuardFor(2) && lastBoundaryConfirm(2).
            rb::Driver drv2;
            REQUIRE(drv2.reset({1, {1, 0, 5, 0}, rb::SyncMode::Rollback, rb::AudioPolicy::ConfirmedOnly},
                               100));
            mini.mode = rb::Boundary::Open;
            mini.vetoNext = true;
            REQUIRE(drv2.submitLocal({}));
            REQUIRE(drv2.advance(100, mini) == rb::Result::Wait);
            REQUIRE(drv2.confirmationPending() && drv2.hasGuardFor(0) && drv2.lastBoundaryConfirm(0));
        }

        // Verify team_outline SpanCache, always-on defaults, affine UV/perspective tolerance,
        // alpha texture format support, and UI-boundary prepareWalk ordering.
        {
            team_outline::detail::SpanCache cache{};
            team_outline::detail::activeSpanCache = &cache;
            alignas(16) BYTE probe[64]{};
            REQUIRE(team_outline::detail::readable(probe, sizeof probe));
            REQUIRE(cache.next == 1);
            // Second read in same region hits cache without advancing slot index.
            REQUIRE(team_outline::detail::readable(probe + 8, 16));
            REQUIRE(cache.next == 1);
            // Invalid low address and unmapped/noaccess page are still rejected.
            REQUIRE(!team_outline::detail::readable(reinterpret_cast<const void*>(0x1000), 4));
            void* noAccess = VirtualAlloc(nullptr, 4096, MEM_RESERVE | MEM_COMMIT, PAGE_NOACCESS);
            REQUIRE(noAccess != nullptr);
            REQUIRE(!team_outline::detail::readable(noAccess, 16));
            VirtualFree(noAccess, 0, MEM_RELEASE);
            team_outline::detail::activeSpanCache = nullptr;

            // Default TEAM config is permanently On, with crisp base/activity alpha.
            team::TeamConfig defCfg{};
            REQUIRE(defCfg.playerMarkers == static_cast<uint32_t>(team::TeamMarkersMode::On));
            REQUIRE(team::teamOutlineTargetAlpha(defCfg.playerMarkers, false, false) > 0.7f);
            REQUIRE(team::teamOutlineTargetAlpha(defCfg.playerMarkers, false, true) > 0.5f);
            REQUIRE(team::teamOutlineTargetAlpha(
                        static_cast<uint32_t>(team::TeamMarkersMode::Off), true, false) == 0.0f);
            REQUIRE(team_outline::kUiBucket == 0x2BCu);

            // Alpha format support covers 16-bit, 32-bit, and DXT sprite textures.
            REQUIRE(team_outline::detail::isAlphaTextureFormat(D3DFMT_A1R5G5B5));
            REQUIRE(team_outline::detail::isAlphaTextureFormat(D3DFMT_A8R8G8B8));
            REQUIRE(team_outline::detail::isAlphaTextureFormat(D3DFMT_A4R4G4B4));
            REQUIRE(team_outline::detail::isAlphaTextureFormat(D3DFMT_DXT3));
            REQUIRE(team_outline::detail::isAlphaTextureFormat(D3DFMT_DXT5));
            REQUIRE(!team_outline::detail::isAlphaTextureFormat(D3DFMT_X8R8G8B8));
            REQUIRE(!team_outline::detail::isAlphaTextureFormat(D3DFMT_R5G6B5));

            // affine() supports normal, mirrored, UV-flipped, and slightly tilted quads.
            team_outline::detail::Band band{};
            const team_outline::detail::Vertex normalQuad[4] = {
                {100.f, 50.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.1f, 0.2f},
                {200.f, 50.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.9f, 0.2f},
                {100.f, 250.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.1f, 0.8f},
                {200.f, 250.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.9f, 0.8f},
            };
            REQUIRE(team_outline::detail::affine(normalQuad, band));
            REQUIRE(std::abs(band.uvBox.x - 0.1f) < 1e-5f && std::abs(band.uvBox.z - 0.9f) < 1e-5f);
            // Mirrored + UV-flipped + slight perspective rhw variation (2%).
            const team_outline::detail::Vertex flippedQuad[4] = {
                {200.f, 50.f, 0.f, 1.00f, 0xFFFFFFFFu, 0u, 0.9f, 0.8f},
                {100.f, 50.f, 0.f, 1.01f, 0xFFFFFFFFu, 0u, 0.1f, 0.8f},
                {200.f, 250.f, 0.f, 0.99f, 0xFFFFFFFFu, 0u, 0.9f, 0.2f},
                {100.2f, 249.8f, 0.f, 1.01f, 0xFFFFFFFFu, 0u, 0.1f, 0.2f},
            };
            REQUIRE(team_outline::detail::affine(flippedQuad, band));
            REQUIRE(std::abs(band.uvBox.x - 0.1f) < 1e-5f && std::abs(band.uvBox.z - 0.9f) < 1e-5f);
            // Degenerate zero-area quad must still be rejected.
            const team_outline::detail::Vertex degenQuad[4] = {
                {100.f, 50.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.1f, 0.2f},
                {100.f, 50.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.9f, 0.2f},
                {100.f, 250.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.1f, 0.8f},
                {100.f, 250.f, 0.f, 1.f, 0xFFFFFFFFu, 0u, 0.9f, 0.8f},
            };
            REQUIRE(!team_outline::detail::affine(degenQuad, band));

            // prepareWalk() orders fighters front-to-back and locates first UI node >= kUiBucket
            // (and succeeds with uiAnchor == nullptr on HUD-less frames).
            constexpr uint32_t kTestBuckets = 0x300u;
            struct TestSentinel {
                const uint8_t* next;
                uint8_t kind, pad[3];
                uint32_t flags, count;
            };
            static_assert(sizeof(TestSentinel) == 16);
            std::vector<TestSentinel> sentinels(kTestBuckets);
            for (uint32_t b = 0; b < kTestBuckets; ++b) {
                sentinels[b] = {b + 1u < kTestBuckets
                                    ? reinterpret_cast<const uint8_t*>(&sentinels[b + 1u])
                                    : nullptr,
                                0,
                                {},
                                0,
                                b == 0 ? kTestBuckets : 0};
            }
            struct TestPool {
                uint32_t indirect;
                const uint8_t* data;
                uint32_t stride;
                uint32_t count;
            };
            team_outline::detail::Node poolNodes[4]{};
            // Node 0: fighter slot 2 at bucket 0x150 (Giant Boss remapped, unknown bucket hint)
            // Node 1: fighter slot 0 at bucket 0x175 (known bucket hint)
            // Node 2: non-drawable release marker (kind 2) at bucket 0x2BC
            // Node 3: first drawable UI node (kind 1) at bucket 0x2C2
            for (auto& n : poolNodes) {
                n.kind = 1;
                n.blend = 1;
                n.filter = 1;
            }
            poolNodes[2].kind = 2;
            poolNodes[0].next = sentinels[0x150].next;
            sentinels[0x150].next = reinterpret_cast<const uint8_t*>(&poolNodes[0]);
            poolNodes[1].next = sentinels[0x175].next;
            sentinels[0x175].next = reinterpret_cast<const uint8_t*>(&poolNodes[1]);
            poolNodes[2].next = sentinels[0x2BC].next;
            sentinels[0x2BC].next = reinterpret_cast<const uint8_t*>(&poolNodes[2]);
            poolNodes[3].next = sentinels[0x2C2].next;
            sentinels[0x2C2].next = reinterpret_cast<const uint8_t*>(&poolNodes[3]);

            TestPool testPool{0, reinterpret_cast<const uint8_t*>(poolNodes),
                              sizeof(team_outline::detail::Node), 4};
            std::vector<uint8_t> fakeImg(0x1C6000, 0);
            auto* q = fakeImg.data() + 0x1BC2F0;
            const auto sPtr = reinterpret_cast<uint32_t>(sentinels.data());
            const auto pPtr = reinterpret_cast<uint32_t>(&testPool);
            std::memcpy(q + 0, &sPtr, 4);
            std::memcpy(q + 4, &kTestBuckets, 4);
            std::memcpy(q + 8, &pPtr, 4);
            const uint32_t usedCount = 4;
            std::memcpy(q + 0x18, &usedCount, 4);
            for (unsigned slot : {0u, 1u, 2u}) {
                auto* b = fakeImg.data() + 0x1BC374 + 0xAFC * slot;
                b[-4] = 1;
                const int32_t hp = 10000;
                std::memcpy(b + 0xB8, &hp, 4);
            }

            // Verify corpses and collapsed round-end losers are NEVER considered living,
            // while living timeout/round-end winners keep their outlines even with 0x1B1 |= 0x10.
            fakeImg[0x1C513F] = 0;
            fakeImg[0x1BB6A1] = 0xFF; // Active round uses 0xFF -> all living fighters accepted.
            REQUIRE(team_outline::detail::living(fakeImg.data(), 0));
            REQUIRE(team_outline::detail::living(fakeImg.data(), 1));
            REQUIRE(team_outline::detail::living(fakeImg.data(), 2));
            auto* slot0Body = fakeImg.data() + 0x1BC374 + 0xAFC * 0u;
            auto* slot2Body = fakeImg.data() + 0x1BC374 + 0xAFC * 2u;
            slot2Body[0x1B2] = 1; // KO flag
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 2));
            slot2Body[0x1B2] = 0;
            slot2Body[0x175] = 1; // teamExcludeCorpse
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 2));
            slot2Body[0x175] = 0;
            const int32_t zeroHp = 0, fullHp = 10000;
            std::memcpy(slot2Body + 0xB8, &zeroHp, 4);
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 2));
            std::memcpy(slot2Body + 0xB8, &fullHp, 4);

            // Living timeout winner whose fallback action sets settlement bit 0x1B1 |= 0x10.
            fakeImg[0x1C513F] = 0x65;
            fakeImg[0x1BB6A1] = 0; // Team 0 (even slots) won -> slot 1 (odd) collapsed loser
            slot0Body[0x1B1] = 0x10;
            slot2Body[0x1B1] = 0x10;
            REQUIRE(team_outline::detail::living(fakeImg.data(), 0));
            REQUIRE(team_outline::detail::living(fakeImg.data(), 2));
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 1));
            slot0Body[0x1B1] = 0;
            slot2Body[0x1B1] = 0;

            // Tied timeout (0x1C513F=0x65, 0x1BB6A1=0xFF) -> positive-HP survivors on both sides excluded.
            fakeImg[0x1C513F] = 0x65;
            fakeImg[0x1BB6A1] = 0xFF;
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 0));
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 1));
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 2));

            // Sudden Death Double KO (0x1C513F=0xC7, 0x1BB6A1=0xFF) with positive-HP survivors -> all excluded.
            fakeImg[0x1C513F] = 0xC7;
            fakeImg[0x1BB6A1] = 0xFF;
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 0));
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 1));
            REQUIRE(!team_outline::detail::living(fakeImg.data(), 2));

            // Active round resumes with 0x1BB6A1=0xFF -> all living fighters accepted again.
            fakeImg[0x1C513F] = 0;
            fakeImg[0x1BB6A1] = 0xFF;
            REQUIRE(team_outline::detail::living(fakeImg.data(), 0));
            REQUIRE(team_outline::detail::living(fakeImg.data(), 1));
            REQUIRE(team_outline::detail::living(fakeImg.data(), 2));

            // Multi-part fighter (e.g. 13-part PAni Black G666) retains all parts in
            // finishPrimary/stillOwned and uses compositeTex + compositeBand union bbox in buildDraw.
            {
                std::vector<team_outline::detail::Node> g666Nodes(13);
                struct MultiPool {
                    uint32_t ptrMode = 0;
                    void* data = nullptr;
                    uint32_t stride = sizeof(team_outline::detail::Node);
                    uint32_t cap = 13;
                } multiPool{0, g666Nodes.data(), sizeof(team_outline::detail::Node), 13};
                for (unsigned k = 0; k < 13u; ++k) {
                    auto& n = g666Nodes[k];
                    n.kind = 1;
                    n.blend = 1;
                    n.filter = 1;
                    n.texture = reinterpret_cast<IDirect3DTexture9*>(0x12340000u + k * 0x100u);
                    const float x0 = 100.f + float(k) * 20.f;
                    const float y0 = 80.f + float(k) * 15.f;
                    const float w = (k == 0u) ? 192.f : 80.f; // head is largest
                    const float h = (k == 0u) ? 192.f : 90.f;
                    n.v[0] = {x0, y0, 0.f, 1.f, 0xFFFFFFFFu, 0, 0.f, 0.f};
                    n.v[1] = {x0 + w, y0, 0.f, 1.f, 0xFFFFFFFFu, 0, 1.f, 0.f};
                    n.v[2] = {x0, y0 + h, 0.f, 1.f, 0xFFFFFFFFu, 0, 0.f, 1.f};
                    n.v[3] = {x0 + w, y0 + h, 0.f, 1.f, 0xFFFFFFFFu, 0, 1.f, 1.f};
                }
                std::vector<uint8_t> gImg(0x1CA000, 0);
                auto* gq = gImg.data() + 0x1BC2F0;
                const auto gsPtr = reinterpret_cast<uint32_t>(sentinels.data());
                const auto gpPtr = reinterpret_cast<uint32_t>(&multiPool);
                const uint32_t gUsed = 13u;
                std::memcpy(gq + 0, &gsPtr, 4);
                std::memcpy(gq + 4, &kTestBuckets, 4);
                std::memcpy(gq + 8, &gpPtr, 4);
                std::memcpy(gq + 0x18, &gUsed, 4);
                auto* gb = gImg.data() + 0x1BC374 + 0xAFC * 1u;
                gb[-4] = 1;
                const int32_t ghp = 25080;
                std::memcpy(gb + 0xB8, &ghp, 4);

                team_outline::detail::Frame gf{};
                gf.phase = team_outline::detail::Phase::PrimaryCall;
                gf.image = gImg.data();
                gf.sentinels = reinterpret_cast<const uint8_t*>(sentinels.data());
                gf.buckets = kTestBuckets;
                gf.pool = reinterpret_cast<const uint8_t*>(&multiPool);
                gf.lo = 0;
                gf.used = 0;
                gf.allowed = 0x2u;
                gf.mode = 1u; // On
                gf.primary = {1u, 0x140u, 0u, nullptr, {}, 0xFFFFFFFFu, 0u, false};
                REQUIRE(team_outline::detail::finishPrimary(gf));
                REQUIRE(gf.masks[1].partCount == 13u);
                REQUIRE(gf.masks[1].address == reinterpret_cast<const uint8_t*>(&g666Nodes[0]));
                REQUIRE(team_outline::detail::stillOwned(gf, 1u));

                // When composited, buildDraw uses compositeTex and union screenBox.
                auto* fakeComp = reinterpret_cast<IDirect3DTexture9*>(0x55AA0000u);
                gf.masks[1].compositeTex = fakeComp;
                gf.masks[1].compositeBand = gf.masks[1].band;
                gf.masks[1].compositeBand.screenBox = {100.f, 80.f, 420.f, 350.f};
                gf.count = 1u;
                gf.order[0] = 1u;
                team_outline::detail::Draw gd{};
                const RECT gBounds{0, 0, 640, 480};
                REQUIRE(team_outline::detail::buildDraw(gf, gBounds, 480u, gd));
                REQUIRE(gd.textures[0] == fakeComp);
                REQUIRE(gd.v[1].x >= 420.f && gd.v[2].y >= 350.f);

                // Mutating any non-anchor part invalidates stillOwned().
                g666Nodes[7].blend = 2;
                REQUIRE(!team_outline::detail::stillOwned(gf, 1u));
            }

            // Telemetry exact boundary check: 524,287 bytes + logAbortRx stays <= 512 KiB.
            {
                wchar_t temp[MAX_PATH]{}, telDir[MAX_PATH]{}, telPath[MAX_PATH]{};
                const DWORD tempLen = GetTempPathW(MAX_PATH, temp);
                REQUIRE(tempLen && tempLen < MAX_PATH);
                REQUIRE(swprintf_s(telDir, L"%stel_cap_%lu_%llu\\", temp, GetCurrentProcessId(),
                                   GetTickCount64()) > 0 &&
                        CreateDirectoryW(telDir, nullptr));
                REQUIRE(netplay::coordinator_detail::telemetryPath(telPath, telDir));
                {
                    std::ofstream seed(telPath, std::ios::binary | std::ios::trunc);
                    REQUIRE(seed.good());
                    const std::string row = "{\"event\":\"seed\",\"frame\":0}\n";
                    size_t written = 0;
                    while (written + row.size() <= mbaa::log::kTelemetryLogMaxBytes - 1u) {
                        seed.write(row.data(), static_cast<std::streamsize>(row.size()));
                        written += row.size();
                    }
                    const std::string pad((mbaa::log::kTelemetryLogMaxBytes - 1u) - written, 'x');
                    seed.write(pad.data(), static_cast<std::streamsize>(pad.size()));
                    REQUIRE(seed.good());
                }
                rb::Telemetry zeroHud{};
                netplay::coordinator_detail::logAbortRx(telDir, 0, 0, 0, 0, zeroHud);
                {
                    std::ifstream after(telPath, std::ios::binary);
                    REQUIRE(after.good());
                    const std::string body((std::istreambuf_iterator<char>(after)),
                                           std::istreambuf_iterator<char>());
                    const std::string expectedHead = "{\"event\":\"seed\",\"frame\":0}\n";
                    const std::string expectedTail =
                        "{\"event\":\"abort_rx\",\"seat\":0,\"value\":0,\"revision\":0,\"frame\":0,"
                        "\"rb_count\":0,\"peak_depth\":0}\n";
                    REQUIRE(!body.empty() && body.size() <= mbaa::log::kTelemetryLogMaxBytes);
                    REQUIRE(body.size() >= expectedHead.size() &&
                            body.compare(0, expectedHead.size(), expectedHead) == 0);
                    REQUIRE(body.size() >= expectedTail.size() &&
                            body.compare(body.size() - expectedTail.size(), expectedTail.size(),
                                         expectedTail) == 0);
                }
                DeleteFileW(telPath);
                RemoveDirectoryW(telDir);
            }

            team_outline::detail::Frame wf{};
            wf.phase = team_outline::detail::Phase::ReadyToWalk;
            wf.image = fakeImg.data();
            wf.sentinels = reinterpret_cast<const uint8_t*>(sentinels.data());
            wf.buckets = kTestBuckets;
            wf.pool = reinterpret_cast<const uint8_t*>(&testPool);
            wf.lo = 0;
            wf.used = 4;
            wf.allowed = 0x5u; // slots 0 and 2 allowed
            wf.masks[2] = {reinterpret_cast<const uint8_t*>(&poolNodes[0]), poolNodes[0], {},
                           UINT32_MAX, 0, {}};
            wf.masks[2].band.ink = {1.f, 0.f, 0.f, 0.76f};
            wf.masks[0] = {reinterpret_cast<const uint8_t*>(&poolNodes[1]), poolNodes[1], {},
                           0x175u, 1, {}};
            wf.masks[0].band.ink = {1.f, 0.f, 0.f, 0.76f};
            REQUIRE(team_outline::detail::prepareWalk(wf, wf.sentinels));
            REQUIRE(wf.count == 2 && wf.order[0] == 2 && wf.order[1] == 0);
            REQUIRE(wf.masks[2].bucket == 0x150u && wf.masks[0].bucket == 0x175u);
            REQUIRE(wf.uiAnchor == reinterpret_cast<const uint8_t*>(&poolNodes[3]));

            // Disallowing a corpse slot drops its mask cleanly without affecting living slots.
            wf.phase = team_outline::detail::Phase::ReadyToWalk;
            wf.allowed = 0x1u; // slot 2 marked dead/disallowed
            REQUIRE(team_outline::detail::prepareWalk(wf, wf.sentinels));
            REQUIRE(wf.count == 1 && wf.order[0] == 0 && wf.masks[2].address == nullptr);

            // Restore slot 2 mask and remove UI node -> HUD-less frame succeeds with uiAnchor == nullptr.
            wf.allowed = 0x5u;
            wf.masks[2] = {reinterpret_cast<const uint8_t*>(&poolNodes[0]), poolNodes[0], {},
                           UINT32_MAX, 0, {}};
            wf.masks[2].band.ink = {1.f, 0.f, 0.f, 0.76f};
            sentinels[0x2C2].next = poolNodes[3].next;
            wf.phase = team_outline::detail::Phase::ReadyToWalk;
            REQUIRE(team_outline::detail::prepareWalk(wf, wf.sentinels));
            REQUIRE(wf.count == 2 && wf.uiAnchor == nullptr);
        }
        std::puts("PASS Round 2+ 0x1BB6A1 open/identity, ConfirmReason telemetry, and top-combat outline suite");
    }
    rt->release();
    g_teamCircuit = teamActive;
    g_tagBattleFlag = tagActive;
    if (!custom) {
        auto trial = std::make_unique<host::Trial>();
        REQUIRE(trial->engine.allocate() && !trial->arm(scene));
        REQUIRE(trial->offline() && trial->engine.pass() == rb::selftest::Pass::Reference);
        trial->rt.release();
        host::diagnostic = false;
    } else {
        bridge.requestExit(nb::Exit::Abort);
        REQUIRE(bridge.gate({}) == nb::Gate::Exit && bridge.finish());
        REQUIRE(battleWord(0x1CA984) == 0);
    }
    for (auto flag : nb::detail::flags) {
        REQUIRE(!battleWord(flag));
    }
    resetPrebattle();
    std::printf("PASS mode=%03X %s intro=%s FF=Open joined=1 sound=%s snapshot=restored\n",
                Word(mode), custom ? "custom" : "selftest",
                mode == nb::Mode::Team ? "disabled" : skip ? "skip" : "complete",
                skip ? "empty" : "absent");
}

void sessionAbortNoticeTest() {
    using namespace netplay::menu;
    auto makePair = [](Session& hostS, Session& guestS, Event* capturedAbort = nullptr) {
        Actions hostApi{nullptr, [](void*, const Event&, const Room&) noexcept { return true; },
                        nullptr};
        Actions guestApi{capturedAbort,
                         [](void* ctx, const Event& ev, const Room&) noexcept {
                             if (ctx && ev.op == Op::Abort) {
                                 *static_cast<Event*>(ctx) = ev;
                             }
                             return true;
                         },
                         nullptr};
        Room r{};
        r.host = 1001;
        r.serial = 1;
        r.revision = 1;
        strcpy_s(r.code.text, "123456");
        r.seats[0].id = 1001;
        strcpy_s(r.seats[0].name, "Host");
        r.seats[0].ready = true;
        r.seats[2].id = 1002;
        strcpy_s(r.seats[2].name, "Guest");
        r.seats[2].ready = true;
        REQUIRE(hostS.open(1001, hostApi, decimalCode) && hostS.connect(true) &&
                hostS.connected(hostS.ticket, r));
        REQUIRE(guestS.open(1002, guestApi, decimalCode) && guestS.input());
        strcpy_s(guestS.editor.code.text, "123456");
        REQUIRE(guestS.connect(false) && guestS.connected(guestS.ticket, r));
        REQUIRE(hostS.request(Op::Start));
        REQUIRE(guestS.snapshot(1001, hostS.room, Phase::SyncingCss));
        REQUIRE(hostS.phase == Phase::SyncingCss && guestS.phase == Phase::SyncingCss);
    };

    // Guest cancels CSS -> both host and guest show Status::Returned (not Status::Lost).
    {
        Session hostS, guestS;
        Event abortEv{};
        makePair(hostS, guestS, &abortEv);
        REQUIRE(guestS.recover(Status::Returned));
        REQUIRE(guestS.phase == Phase::InLobby && guestS.notice == Status::Returned);
        REQUIRE(abortEv.op == Op::Abort && abortEv.value == unsigned(Status::Returned));
        REQUIRE(hostS.accept(1002, abortEv));
        REQUIRE(hostS.phase == Phase::InLobby && hostS.notice == Status::Returned);
        REQUIRE(guestS.snapshot(1001, hostS.room, Phase::InLobby, hostS.notice));
        REQUIRE(guestS.phase == Phase::InLobby && guestS.notice == Status::Returned);
        // Subsequent lobby ready toggle clears Returned back to None.
        REQUIRE(hostS.request(Op::Ready));
        REQUIRE(guestS.snapshot(1001, hostS.room, Phase::InLobby, hostS.notice));
        REQUIRE(guestS.notice == Status::None);
    }
    // Desync stays Status::Desync; arbitrary abort values still map to Status::Lost.
    {
        Session hostS, guestS;
        makePair(hostS, guestS);
        Event desyncEv = guestS.event(Op::Abort, unsigned(Status::Desync));
        REQUIRE(hostS.accept(1002, desyncEv));
        REQUIRE(hostS.phase == Phase::InLobby && hostS.notice == Status::Desync);
    }
    {
        Session hostS, guestS;
        makePair(hostS, guestS);
        Event otherEv = guestS.event(Op::Abort, 99u);
        REQUIRE(hostS.accept(1002, otherEv));
        REQUIRE(hostS.phase == Phase::InLobby && hostS.notice == Status::Lost);
    }
    std::puts("PASS guest CSS cancel Status::Returned notice preserved on host & guest");
}
} // namespace

int main() {
    auto image = std::make_unique<BYTE[]>(nb::imageSize);
    gameImage = i18n::image = image.get();
    sessionAbortNoticeTest();
    transport_test::rooms();
    transport_test::spectators();
    transport_test::natRecovery();
    transport_test::recoverMapping();
    routeTest();
    soundTest();
    for (auto mode : {nb::Mode::Duel, nb::Mode::Tag, nb::Mode::Team}) {
        for (bool custom : {false, true}) {
            for (bool skip : {false, true}) {
                exercise(mode, custom, skip);
            }
        }
    }
    gameImage = i18n::image = nullptr;
    REQUIRE(!GetModuleHandleW(L"steam_api.dll"));
}
