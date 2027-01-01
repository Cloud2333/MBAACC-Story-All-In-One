#pragma once
// MCN1. Fixed-size little-endian messages. No process addresses, C++ bools or native enums on the wire.
#include "sync_engine.h"
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>
#include <initializer_list>

#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ != __ORDER_LITTLE_ENDIAN__
#error MCN1 requires a little-endian target
#endif

namespace netplay::wire {
// === Wire Constants, Capabilities & Message Kinds ===

using Id = uint64_t;
using rollback::AudioPolicy;
using rollback::kAutoDelay;
using rollback::SyncMode;
constexpr uint32_t kMagic = 0x314E434Du;
constexpr uint8_t kMajor = 1, kMinor = 8, kSeats = 4, kSpectators = 4, kLobbyMax = 8,
                  kSpectatorSeat = 4, kWindow = 16;
constexpr uint8_t kSpectatorBatch = 16, kSpectatorTerminal = 1;
constexpr uint8_t kRaidBossCount = 3, kRaidBossRandom = 3;
constexpr uint16_t kRaidBossCid[kRaidBossCount] = {16, 27, 32}; // G-Akiha, G666, Osiris
constexpr uint8_t kRaidBossMoon[kRaidBossCount] = {9, 0, 9};
constexpr uint16_t kProtocolVersion = (kMajor << 8) | kMinor;
constexpr uint16_t kMaxBytes = 512;
constexpr uint32_t kFourSeats = 1, kInputWindow = 2, kStateDigest = 4;
constexpr uint32_t kCapabilities = kFourSeats | kInputWindow | kStateDigest | 8u;
constexpr uint8_t kLeadA = 0, kPartnerA = 1, kLeadB = 2, kPartnerB = 3;
constexpr uint32_t kNoFrame = 0xffffffffu;

enum class NetMode : uint8_t { Vs1v1 = 0, Tag2v2 = 1, Team2v2 = 2, BossRaid = 3 };
enum class SeatRole : uint8_t { Empty = 0, Human = 1, Cpu = 2, Shared = 3 };
constexpr uint8_t kCpuEmpty = 1, kScoped = 2;
enum class Signal : uint8_t { Prepared, Run, Settled, Results, Abort, Vote, Resources };
enum class Kind : uint8_t {
    Hello = 1,
    HelloAck,
    LobbySnapshot,
    SeatRequest,
    RuleUpdate,
    ReadyToggle,
    CssCursorUpdate,
    CssCommit,
    MatchStartBarrier,
    MatchStartAck,
    InputBundle,
    Ping,
    Pong,
    DesyncNotice,
    AbortMatch,
    MatchSignal,
    DirectOffer = 17,
    SpectatorFrame = 18
};

// === Packed Wire Structs & Static ABI Assertions ===

#pragma pack(push, 1)
struct Header {
    uint32_t magic;
    uint8_t major, minor;
    Kind kind;
    uint8_t flags;
    uint16_t bytes, reserved;
    uint32_t capabilities;
    uint64_t matchEpoch;
    Id lobby, sender;
};
struct Identity {
    uint8_t exeSha256[32], contentSha256[32];
};
struct Rules {
    NetMode mode;
    uint8_t allowHiddenBoss, allowEMoon, allowExtendedStage, allowPrebattleIntro;
    uint8_t delayFrames, rounds, timerSpeed;
    uint16_t stageId;
    uint8_t introChoice, bossChoice; // bossChoice: 0..2 specific giant boss, 3 random (BossRaid only)
    uint64_t matchSeed64;
    SyncMode syncMode;
    AudioPolicy audioPolicy;
    uint64_t audioDigest; // Reserved in MCN1 1.3+ room rules. Must stay zero.
};
struct Seat {
    Id member;
    SeatRole role;
    uint8_t ready;
    uint16_t character;
    uint8_t moon, color, committed, reserved;
};
struct Room {
    uint32_t revision, serial; // stable revision for votes, increasing serial for snapshot order
    uint8_t phase, notice, voteMask, flags;
    Rules rules;
    Seat seats[kSeats];
    Id spectators[kSpectators];
};
struct Hello {
    Header h;
    Identity identity;
};
struct HelloAck {
    Header h;
    Identity identity;
};
enum class NatKind : uint8_t { Unknown = 0, Cone = 1, SymmetricSeq = 2, SymmetricRand = 3 };
constexpr uint16_t packNatFlags(NatKind kind, int stride) noexcept {
    if (kind != NatKind::SymmetricSeq) {
        return uint16_t(unsigned(kind) & 3u);
    }
    if (!stride || stride < -31 || stride > 31) {
        return uint16_t(NatKind::SymmetricRand);
    }
    return uint16_t((unsigned(kind) & 3u) | ((unsigned(stride) & 0x3fu) << 2));
}
constexpr NatKind offerNatKind(uint16_t flags) noexcept {
    return NatKind(flags & 3u);
}
constexpr int offerNatStride(uint16_t flags) noexcept {
    const unsigned raw = (flags >> 2) & 0x3fu;
    return raw & 0x20u ? int(raw | ~0x3fu) : int(raw);
}
// MCN1 1.7: a reliable send acknowledges queuing, not the remote seat check.
// A missing peer offer requests one reply without echoing another request.
inline constexpr uint16_t kRequestOffer = 0x100u;
// MCN1 1.8: a reply Hello answers an active probe or reconnect without echoing another Hello.
inline constexpr uint8_t kHelloReply = 1u;
constexpr bool validOfferFlags(uint16_t flags, uint8_t policy) noexcept {
    flags &= uint16_t(~kRequestOffer);
    if (flags & 0xff00u) {
        return false;
    }
    if (policy == 2) {
        return flags == 0;
    }
    const auto kind = offerNatKind(flags);
    const int stride = offerNatStride(flags);
    return kind == NatKind::SymmetricSeq ? (stride != 0 && stride >= -31 && stride <= 31)
                                         : (stride == 0);
}
struct DirectEndpoint {
    uint8_t family, routeKind;
    uint16_t port; // MCN1 little-endian port, address octets in network order
    uint8_t addr[16];
};
struct DirectOffer {
    Header h;
    uint8_t policy, count;
    uint16_t flags;
    uint64_t udpToken;
    DirectEndpoint endpoints[8];
};
struct LobbySnapshot {
    Header h;
    Room room;
};
struct SeatRequest {
    Header h;
    uint32_t revision;
    uint8_t seat;
};
struct RuleUpdate {
    Header h;
    uint32_t revision;
    Rules rules;
};
struct ReadyToggle {
    Header h;
    uint32_t revision;
    uint8_t seat, ready, vote;
};
struct Selection {
    uint32_t revision;
    uint16_t character;
    uint8_t seat, moon, color;
};
struct CssCursorUpdate {
    Header h;
    Selection selection;
};
struct CssCommit {
    Header h;
    Selection selection;
};
struct MatchStartBarrier {
    Header h;
    Room room;
    uint8_t delayFrames;
    SyncMode syncMode;
    AudioPolicy audioPolicy;
    uint64_t audioDigest; // Nonzero when all peers pinned their battle resources.
    uint8_t loaded; // Phase 0 freezes setup. Phase 1 agrees on the mode and first frame.
    uint32_t firstFrame;
};
struct MatchStartAck {
    Header h;
    uint32_t revision;
    uint8_t seat;
};
// Each peer owns one seat. Send one bundle per destination, oldest frame first.
// ackFrame refers to that destination's input stream. kNoFrame means no ACK yet.
struct InputBundle {
    Header h;
    uint8_t count, hasDigest;
    uint16_t reserved;
    // From matchId onward this mirrors the sync codec byte layout. Seat IDs
    // and humanMask are always side-major here, including for Team.
    uint32_t matchId, sequence;
    uint8_t seat, recipient, humanMask, delay;
    uint32_t nextTick, newestFrame, ackFrame, ackMask32, confirmedFrame, digestAckFrame;
    uint64_t stateDigest;
    uint32_t repairFrame, repairInput;
    uint32_t inputs[kWindow + 1]; // core inputs, NACK, then older inputs
};
struct Ping {
    Header h;
    uint64_t token;
};
struct Pong {
    Header h;
    uint64_t token;
};
struct DesyncNotice {
    Header h;
    uint32_t frame;
    uint64_t localDigest, remoteDigest;
};
struct AbortMatch {
    Header h;
    uint16_t reason;
};
struct MatchSignal {
    Header h;
    uint32_t revision, serial;
    Signal action;
    uint8_t value;
    uint32_t frame;
    uint64_t digest;
};
struct SpectatorFrame {
    Header h;
    uint32_t revision, baseFrame;
    uint8_t count, flags;
    int16_t winner; // -1 none, 0..1 winning side, 2 draw
    uint32_t inputs[kSpectatorBatch][kSeats];
};
#pragma pack(pop)

#define MCN1_SIZE(T, N)                                                                            \
    static_assert(sizeof(T) == N && N <= kMaxBytes && std::is_standard_layout_v<T> &&              \
                      std::is_trivial_v<T>,                                                        \
                  "MCN1 ABI " #T)
MCN1_SIZE(Header, 40);
MCN1_SIZE(Identity, 64);
MCN1_SIZE(Rules, 30);
MCN1_SIZE(Seat, 16);
MCN1_SIZE(Room, 138);
MCN1_SIZE(Selection, 9);
MCN1_SIZE(Hello, 104);
MCN1_SIZE(HelloAck, 104);
MCN1_SIZE(DirectEndpoint, 20);
MCN1_SIZE(DirectOffer, 212);
MCN1_SIZE(LobbySnapshot, 178);
MCN1_SIZE(SeatRequest, 45);
MCN1_SIZE(RuleUpdate, 74);
MCN1_SIZE(ReadyToggle, 47);
MCN1_SIZE(CssCursorUpdate, 49);
MCN1_SIZE(CssCommit, 49);
MCN1_SIZE(MatchStartBarrier, 194);
MCN1_SIZE(MatchStartAck, 45);
MCN1_SIZE(InputBundle, 164);
MCN1_SIZE(Ping, 48);
MCN1_SIZE(Pong, 48);
MCN1_SIZE(DesyncNotice, 60);
MCN1_SIZE(AbortMatch, 42);
MCN1_SIZE(MatchSignal, 62);
MCN1_SIZE(SpectatorFrame, 308);
#undef MCN1_SIZE
static_assert(offsetof(Header, matchEpoch) == 16 && offsetof(InputBundle, inputs) == 96);

// === Message Traits, Context Scoping & Packet Construction ===

template <class T>
struct Message;
#define MCN1_MESSAGE(T)                                                                            \
    template <>                                                                                    \
    struct Message<T> {                                                                            \
        static constexpr Kind kind = Kind::T;                                                      \
    }
MCN1_MESSAGE(Hello);
MCN1_MESSAGE(HelloAck);
MCN1_MESSAGE(DirectOffer);
MCN1_MESSAGE(LobbySnapshot);
MCN1_MESSAGE(SeatRequest);
MCN1_MESSAGE(RuleUpdate);
MCN1_MESSAGE(ReadyToggle);
MCN1_MESSAGE(CssCursorUpdate);
MCN1_MESSAGE(CssCommit);
MCN1_MESSAGE(MatchStartBarrier);
MCN1_MESSAGE(MatchStartAck);
MCN1_MESSAGE(InputBundle);
MCN1_MESSAGE(Ping);
MCN1_MESSAGE(Pong);
MCN1_MESSAGE(DesyncNotice);
MCN1_MESSAGE(AbortMatch);
MCN1_MESSAGE(MatchSignal);
MCN1_MESSAGE(SpectatorFrame);
#undef MCN1_MESSAGE

struct Context {
    Id lobby, owner, self;
    uint64_t epoch;
    Identity identity;
};
// Keep the Steam membership marker stable. Scope unreliable traffic to the
// frozen match revision so delayed inputs never enter the following match.
inline Context inputContext(Context c, const Room& r) noexcept {
    if (r.flags & kScoped) {
        c.epoch ^= uint64_t(r.revision) << 32;
    }
    return c;
}
inline uint32_t syncMatchId(uint64_t epoch) noexcept {
    const uint32_t value = static_cast<uint32_t>(epoch ^ (epoch >> 32));
    return value ? value : 1u;
}

template <class T>
inline T make(const Context& c) noexcept {
    T p{};
    p.h = {kMagic, kMajor,        kMinor,  Message<T>::kind, 0,     sizeof(T),
           0,      kCapabilities, c.epoch, c.lobby,          c.self};
    if constexpr (std::is_same_v<T, InputBundle>) {
        p.matchId = syncMatchId(c.epoch);
        p.ackFrame = p.confirmedFrame = p.digestAckFrame = p.repairFrame = kNoFrame;
    }
    return p;
}

// === Seat Permutation & InputBundle Framing ===

constexpr bool isTeamWireMode(NetMode mode) noexcept {
    return mode == NetMode::Team2v2 || mode == NetMode::BossRaid;
}
// Team's native port order interleaves the two sides. This permutation is its own inverse.
inline uint8_t syncSeat(NetMode mode, uint8_t seat) noexcept {
    return isTeamWireMode(mode) && (seat == 1 || seat == 2) ? static_cast<uint8_t>(3 - seat)
                                                            : seat;
}
// A Team side with just one human always has a human main fighter. The
// lobby, draft and authorization still refer to the original wire seats.
inline bool promotePartner(const Room& r, unsigned lead) noexcept {
    return isTeamWireMode(r.rules.mode) && r.seats[lead].role == SeatRole::Cpu &&
           r.seats[lead + 1].role == SeatRole::Human;
}
inline uint8_t physicalSeat(const Room& r, uint8_t seat) noexcept {
    if (seat < 4 && promotePartner(r, seat & 2u)) {
        seat ^= 1;
    }
    return syncSeat(r.rules.mode, seat);
}
inline void swapLeads(const Room& r, InputBundle& p) noexcept {
    for (unsigned lead : {0u, 2u}) {
        if (promotePartner(r, lead)) {
            if ((p.seat & ~1u) == lead) {
                p.seat ^= 1;
            }
            if ((p.recipient & ~1u) == lead) {
                p.recipient ^= 1;
            }
            if (((p.humanMask >> lead) ^ (p.humanMask >> (lead + 1))) & 1u) {
                p.humanMask ^= uint8_t(3u << lead);
            }
        }
    }
}
inline void permuteInput(NetMode mode, InputBundle& p) noexcept {
    p.seat = syncSeat(mode, p.seat);
    p.recipient = syncSeat(mode, p.recipient);
    if (isTeamWireMode(mode)) {
        p.humanMask = static_cast<uint8_t>((p.humanMask & 0xf9u) | ((p.humanMask & 2u) << 1) |
                                           ((p.humanMask & 4u) >> 1));
    }
}
constexpr size_t kSyncOffset = offsetof(InputBundle, matchId);
constexpr size_t kSyncPrefix = offsetof(InputBundle, inputs) - kSyncOffset;
static_assert(kSyncPrefix == 52 && sizeof(InputBundle) - kSyncOffset == 120);
inline bool wrapInput(const Context& c, NetMode mode, const void* src, size_t bytes,
                      InputBundle& out) noexcept {
    if (!src || bytes < kSyncPrefix + 8 || bytes > sizeof(InputBundle) - kSyncOffset || bytes % 4) {
        return false;
    }
    auto p = make<InputBundle>(c);
    std::memcpy(reinterpret_cast<uint8_t*>(&p) + kSyncOffset, src, bytes);
    p.count = static_cast<uint8_t>((bytes - kSyncPrefix) / 4 - 1);
    p.hasDigest = p.confirmedFrame != kNoFrame;
    if (p.matchId != syncMatchId(c.epoch)) {
        return false;
    }
    permuteInput(mode, p);
    out = p;
    return true;
}
inline size_t unwrapInput(NetMode mode, InputBundle p, void* dst, size_t capacity) noexcept {
    const size_t bytes = kSyncPrefix + (p.count + 1) * sizeof(uint32_t);
    if (!dst || !p.count || p.count > kWindow || capacity < bytes) {
        return 0;
    }
    permuteInput(mode, p);
    std::memcpy(dst, reinterpret_cast<const uint8_t*>(&p) + kSyncOffset, bytes);
    return bytes;
}

// === Room, Rules, Audio & Seat Validation ===

// The host resolves this only after every human has reached the same native frame.
inline bool agreeAudio(MatchStartBarrier& msg, uint8_t mask, const uint64_t (&pinResults)[4],
                       const uint32_t (&frames)[4]) noexcept {
    for (unsigned i = 0; i < 4; ++i) {
        if (!(mask & (1u << i))) {
            continue;
        }
        if (frames[i] != msg.firstFrame) {
            return false;
        }
        // Zero signals a failed resource pin. Local clip timings need not match.
        if (!pinResults[i]) {
            msg.syncMode = SyncMode::Delay;
            msg.audioDigest = 0;
        }
    }
    return true;
}

inline bool validIdentity(const Identity& x) noexcept {
    static constexpr uint8_t zeros[32]{};
    return std::memcmp(x.exeSha256, zeros, 32) && std::memcmp(x.contentSha256, zeros, 32);
}

inline bool validStage(const Rules& r, unsigned id) noexcept {
    if (r.allowExtendedStage) {
        return id <= 59 || (id >= 68 && id <= 84);
    }
    return id <= 59 && id != 11 && id != 14 && id != 15 && id != 33 && id != 55 && id != 57 &&
           id != 58;
}
inline bool validRaidBossPick(uint8_t choice, unsigned cid, unsigned moon, unsigned color,
                              bool starting) noexcept {
    if (color) {
        return false;
    }
    if (!starting && !cid && !moon) {
        return true;
    }
    if (choice < kRaidBossCount) {
        return cid == kRaidBossCid[choice] && moon == kRaidBossMoon[choice];
    }
    if (choice != kRaidBossRandom) {
        return false;
    }
    if (cid == 99 && !moon) {
        return true;
    }
    for (unsigned i = 0; i < kRaidBossCount; ++i) {
        if (cid == kRaidBossCid[i] && moon == kRaidBossMoon[i]) {
            return true;
        }
    }
    return false;
}
inline bool validChoice(const Rules& r, unsigned cid, unsigned moon, unsigned color) noexcept {
    if (cid != 99 && cid != 51 && (cid > 35 || cid == 21 || cid == 24 || cid == 26)) {
        return false;
    }
    if (r.mode != NetMode::Vs1v1 && (cid == 4 || cid == 34 || cid == 35)) {
        return false;
    }
    if (cid == 16 || cid == 27 || cid == 32) {
        if (!r.allowHiddenBoss || color || (cid == 16 && moon != 9) ||
            (cid == 32 && moon && moon != 9)) {
            return false;
        }
    }
    return (moon < 3 || (r.allowEMoon && moon == 9)) && color < 36;
}
inline bool validRules(const Rules& r) noexcept {
    // IDs for stages, intro, timer and characters are content-specific. The game
    // adapter must check them against the catalog before applying any selection.
    return r.mode <= NetMode::BossRaid && r.allowHiddenBoss <= 1 && r.allowEMoon <= 1 &&
           r.allowExtendedStage <= 1 && r.allowPrebattleIntro <= 1 &&
           (r.delayFrames <= 4 || r.delayFrames == kAutoDelay) && r.syncMode <= SyncMode::Delay &&
           r.audioPolicy <= AudioPolicy::Hybrid && !r.audioDigest && r.rounds && r.rounds <= 3 &&
           r.timerSpeed <= 4 && validStage(r, r.stageId) &&
           (r.mode == NetMode::BossRaid ? r.bossChoice <= kRaidBossRandom : !r.bossChoice);
}
inline bool available(NetMode mode, unsigned seat) noexcept {
    if (seat >= kSeats) {
        return false;
    }
    if (mode == NetMode::Vs1v1) {
        return seat == kLeadA || seat == kLeadB;
    }
    if (mode == NetMode::BossRaid) {
        return seat == kLeadA || seat == kPartnerA;
    }
    return true;
}
inline bool owns(const Room& r, Id who, unsigned seat) noexcept {
    return who && available(r.rules.mode, seat) && r.seats[seat].role == SeatRole::Human &&
           r.seats[seat].member == who;
}
inline bool isSpectator(const Room& r, Id who) noexcept {
    if (!who) {
        return false;
    }
    for (Id id : r.spectators) {
        if (id == who) {
            return true;
        }
    }
    return false;
}
inline bool inRoom(const Room& r, Id who) noexcept {
    if (!who) {
        return false;
    }
    for (unsigned i = 0; i < kSeats; ++i) {
        if (r.seats[i].role == SeatRole::Human && r.seats[i].member == who) {
            return true;
        }
    }
    return isSpectator(r, who);
}
inline Id matchCaptain(const Room& r, Id owner) noexcept {
    Id fallback = 0;
    for (const Seat& s : r.seats) {
        if (s.role != SeatRole::Human) {
            continue;
        }
        if (s.member == owner) {
            return owner;
        }
        if (!fallback && s.member) {
            fallback = s.member;
        }
    }
    return fallback;
}
inline bool validRoom(const Room& r, bool starting = false) noexcept {
    if (!r.revision || !validRules(r.rules) || (r.flags & ~(kCpuEmpty | kScoped)) ||
        r.voteMask > 15) {
        return false;
    }
    unsigned humans = 0;
    bool anyEmpty = false;
    bool anyCpu = false;
    for (unsigned i = 0; i < kSeats; ++i) {
        const Seat& s = r.seats[i];
        if (s.role > SeatRole::Shared || s.ready > 1 || s.committed > 1 || s.reserved) {
            return false;
        }
        const bool raidBoss = r.rules.mode == NetMode::BossRaid && i == kLeadB;
        if (raidBoss) {
            if (!validRaidBossPick(r.rules.bossChoice, s.character, s.moon, s.color, starting)) {
                return false;
            }
        } else if (!validChoice(r.rules, s.character, s.moon, s.color)) {
            return false;
        }
        if (s.role == SeatRole::Shared &&
            (r.rules.mode != NetMode::Tag2v2 || r.seats[i ^ 1].role != SeatRole::Human ||
             (r.flags & kCpuEmpty))) {
            return false;
        }
        if (!available(r.rules.mode, i)) {
            if (r.rules.mode == NetMode::BossRaid) {
                if (s.role != SeatRole::Empty && s.role != SeatRole::Cpu) {
                    return false;
                }
            } else if (s.role != SeatRole::Empty) {
                return false;
            }
        }
        if (s.role == SeatRole::Human) {
            if (!s.member || (starting && !s.ready)) {
                return false;
            }
            for (unsigned j = 0; j < i; ++j) {
                if (r.seats[j].member == s.member) {
                    return false;
                }
            }
            ++humans;
        } else if (s.member || s.ready) {
            return false;
        }
        if (s.role == SeatRole::Empty) {
            if (s.character || s.moon || s.color || s.committed) {
                return false;
            }
            anyEmpty = true;
        } else if (s.role == SeatRole::Cpu) {
            anyCpu = true;
        }
    }
    for (unsigned i = 0; i < kSpectators; ++i) {
        const Id sp = r.spectators[i];
        if (!sp) {
            continue;
        }
        for (unsigned j = 0; j < i; ++j) {
            if (r.spectators[j] == sp) {
                return false;
            }
        }
        for (unsigned s = 0; s < kSeats; ++s) {
            if (r.seats[s].role == SeatRole::Human && r.seats[s].member == sp) {
                return false;
            }
        }
    }
    if (!starting) {
        return true;
    }
    if (!humans) {
        return false;
    }
    if (r.rules.mode == NetMode::Vs1v1) {
        return humans == 2;
    }
    if (r.rules.mode == NetMode::BossRaid) {
        if (r.seats[kLeadB].role != SeatRole::Cpu || r.seats[kPartnerB].role != SeatRole::Cpu) {
            return false;
        }
        if (humans == 2) {
            return r.seats[kLeadA].role == SeatRole::Human &&
                   r.seats[kPartnerA].role == SeatRole::Human;
        }
        return humans == 1 && (r.flags & kCpuEmpty) &&
               r.seats[kLeadA].role != SeatRole::Empty &&
               r.seats[kPartnerA].role != SeatRole::Empty;
    }
    if (r.flags & (kScoped | kCpuEmpty)) {
        return !anyEmpty && (!anyCpu || (r.flags & kCpuEmpty));
    }
    if (humans < 2) {
        return false;
    }
    // In two-controller Tag, the leads also control their partners.
    if (r.rules.mode == NetMode::Tag2v2 && humans == 2) {
        return r.seats[kLeadA].role == SeatRole::Human && r.seats[kLeadB].role == SeatRole::Human &&
               r.seats[kPartnerA].role == r.seats[kPartnerB].role;
    }
    return !anyEmpty;
}

// For the host only, after authenticating the request's actual peer and membership.
// A seat change invalidates previous ready votes. Occupied human seats cannot be stolen.
inline bool assignSeat(Room& room, Id member, uint8_t seat, uint32_t revision) noexcept {
    if (!member || !validRoom(room) || revision != room.revision || revision == UINT32_MAX) {
        return false;
    }
    auto removeSpectator = [&]() noexcept {
        unsigned out = 0;
        for (unsigned i = 0; i < kSpectators; ++i) {
            if (room.spectators[i] && room.spectators[i] != member) {
                room.spectators[out++] = room.spectators[i];
            }
        }
        while (out < kSpectators) {
            room.spectators[out++] = 0;
        }
    };
    auto vacateMember = [&]() noexcept {
        for (unsigned i = 0; i < kSeats; ++i) {
            if (room.seats[i].member == member) {
                room.seats[i] = {};
                if (room.seats[i ^ 1].role == SeatRole::Shared) {
                    room.seats[i ^ 1] = {};
                }
            }
            room.seats[i].ready = 0;
        }
    };
    if (seat == kSpectatorSeat) {
        unsigned freeSpec = kSpectators;
        for (unsigned i = 0; i < kSpectators; ++i) {
            if (room.spectators[i] == member) {
                return false;
            }
            if (!room.spectators[i] && freeSpec == kSpectators) {
                freeSpec = i;
            }
        }
        if (freeSpec == kSpectators) {
            return false;
        }
        vacateMember();
        room.spectators[freeSpec] = member;
        room.voteMask = 0;
        ++room.revision;
        return true;
    }
    if (!available(room.rules.mode, seat) || room.seats[seat].role == SeatRole::Human) {
        return false;
    }
    removeSpectator();
    vacateMember();
    Seat& target = room.seats[seat];
    target = {};
    target.role = SeatRole::Human;
    target.member = member;
    room.voteMask = 0;
    ++room.revision;
    return true;
}

// === Packet Container & Unified Frame Validator ===

struct Packet {
    uint16_t bytes;
    uint8_t data[kMaxBytes];

    template <class T>
    bool copy(T& out) const noexcept {
        if (bytes != sizeof(T) ||
            data[offsetof(Header, kind)] != static_cast<uint8_t>(Message<T>::kind)) {
            return false;
        }
        std::memcpy(&out, data, sizeof(T));
        return true;
    }
};

template <class T>
inline bool unpack(T& out, const void* src, size_t n) noexcept {
    if (!src || n != sizeof(T)) {
        return false;
    }
    std::memcpy(&out, src, n);
    return out.h.kind == Message<T>::kind;
}

// One validation path for outgoing and incoming frames. The caller supplies the
// authenticated transport peer, current authoritative room and live membership.
inline bool validate(const Context& c, Id sender, const void* src, size_t n, bool input,
                     const Room* room = nullptr) noexcept {
    if (!src || n < sizeof(Header) || n > kMaxBytes || !sender || !c.epoch || !c.lobby ||
        !c.owner) {
        return false;
    }
    Header h;
    std::memcpy(&h, src, sizeof(h));
    const auto scope = input && room ? inputContext(c, *room) : c;
    const uint8_t allowedFlags = h.kind == Kind::Hello ? kHelloReply : 0u;
    if (h.magic != kMagic || h.major != kMajor || h.minor != kMinor || h.bytes != n ||
        (h.flags & ~allowedFlags) || h.reserved || h.capabilities != kCapabilities ||
        h.matchEpoch != scope.epoch || h.lobby != c.lobby || h.sender != sender ||
        input != (h.kind == Kind::InputBundle)) {
        return false;
    }
    const bool host = sender == c.owner;
    switch (h.kind) {
    case Kind::Hello:
    case Kind::HelloAck:
        return n == sizeof(Hello) && validIdentity(c.identity) &&
               !std::memcmp(static_cast<const uint8_t*>(src) + sizeof(h), &c.identity,
                            sizeof(Identity));
    case Kind::DirectOffer: {
        DirectOffer p{};
        if (!unpack(p, src, n) || p.policy > 2 || !validOfferFlags(p.flags, p.policy) ||
            p.count > 8 || (p.policy == 2 && (p.count || p.udpToken)) || (p.count && !p.udpToken)) {
            return false;
        }
        static constexpr DirectEndpoint zero{};
        for (unsigned i = 0; i < 8; ++i) {
            const auto& e = p.endpoints[i];
            if (i < p.count ? (e.family != 4 && e.family != 6) || !e.port
                            : std::memcmp(&e, &zero, sizeof(e)) != 0) {
                return false;
            }
        }
        return true;
    }
    case Kind::LobbySnapshot: {
        LobbySnapshot p{};
        return host && unpack(p, src, n) && validRoom(p.room);
    }
    case Kind::SeatRequest: {
        SeatRequest p{};
        return room && room->revision && unpack(p, src, n) && p.revision == room->revision &&
               (p.seat == kSpectatorSeat || available(room->rules.mode, p.seat));
    }
    case Kind::RuleUpdate: {
        RuleUpdate p{};
        return host && unpack(p, src, n) && p.revision && validRules(p.rules);
    }
    case Kind::ReadyToggle: {
        ReadyToggle p{};
        return room && unpack(p, src, n) && p.ready <= 1 && p.vote <= 1 &&
               p.revision == room->revision && owns(*room, sender, p.seat);
    }
    case Kind::CssCursorUpdate:
    case Kind::CssCommit: {
        if (!room || n != sizeof(CssCommit)) {
            return false;
        }
        Selection s;
        std::memcpy(&s, static_cast<const uint8_t*>(src) + sizeof(h), sizeof(s));
        if (s.revision != room->revision) {
            return false;
        }
        if (s.seat == kSpectatorSeat) {
            // Delegated stage selection by the match captain when the host is spectating.
            const Id captain = matchCaptain(*room, c.owner);
            return captain && captain != c.owner && sender == captain && !s.moon && !s.color &&
                   validStage(room->rules, s.character);
        }
        if (!available(room->rules.mode, s.seat) ||
            !validChoice(room->rules, s.character, s.moon, s.color)) {
            return false;
        }
        const auto role = room->seats[s.seat].role;
        return owns(*room, sender, s.seat) ||
               ((role == SeatRole::Cpu || role == SeatRole::Shared) &&
                (owns(*room, sender, s.seat ^ 1) ||
                 (host && role == SeatRole::Cpu && room->seats[s.seat ^ 1].role == SeatRole::Cpu)));
    }
    case Kind::MatchStartBarrier: {
        MatchStartBarrier p{};
        return host && room && unpack(p, src, n) && validRoom(p.room, true) &&
               !std::memcmp(room, &p.room, sizeof(Room)) && p.delayFrames <= 4 &&
               (room->rules.delayFrames == kAutoDelay ||
                p.delayFrames == room->rules.delayFrames) &&
               p.audioPolicy == room->rules.audioPolicy &&
               ((!p.loaded && !p.firstFrame && !p.audioDigest &&
                 p.syncMode == room->rules.syncMode) ||
                (p.loaded == 1 && p.firstFrame < sync::kFrameLimit &&
                 room->rules.syncMode == SyncMode::Rollback &&
                 ((p.syncMode == SyncMode::Rollback && p.audioDigest) ||
                  (p.syncMode == SyncMode::Delay && !p.audioDigest))));
    }
    case Kind::MatchStartAck: {
        MatchStartAck p{};
        return room && unpack(p, src, n) && p.revision == room->revision &&
               owns(*room, sender, p.seat);
    }
    case Kind::InputBundle: {
        if (!room || n != sizeof(InputBundle)) {
            return false;
        }
        InputBundle p;
        std::memcpy(&p, src, sizeof(p));
        if (!owns(*room, sender, p.seat) || p.matchId != syncMatchId(scope.epoch) || !p.sequence ||
            !sync::validInputWindow(p.nextTick, p.delay, p.newestFrame) ||
            !sync::digestIndex(p.confirmedFrame) || !sync::digestIndex(p.digestAckFrame) ||
            (p.ackFrame == kNoFrame
                 ? p.ackMask32 != 0
                 : (p.ackFrame >= sync::kFrameLimit + 4 ||
                    (p.ackFrame < 32 && (p.ackMask32 >> p.ackFrame)))) ||
            p.recipient >= kSeats || p.seat == p.recipient ||
            room->seats[p.recipient].role != SeatRole::Human ||
            p.count != (p.newestFrame < kWindow ? p.newestFrame + 1 : kWindow) ||
            p.hasDigest > 1 || p.reserved ||
            (p.hasDigest ? p.confirmedFrame >= p.nextTick
                         : (p.confirmedFrame != kNoFrame || p.stateDigest)) ||
            (p.repairFrame == kNoFrame
                 ? p.repairInput != 0
                 : (p.repairFrame >= p.newestFrame + 1 - p.count ||
                    !sync::validInput({p.repairInput})))) {
            return false;
        }
        const unsigned count = p.count;
        const unsigned nackIndex = sync::inputCount(p.newestFrame);
        const auto nack = p.inputs[nackIndex];
        if (nack != kNoFrame && (nack > p.nextTick || p.nextTick - nack > 7)) {
            return false;
        }
        for (unsigned i = 0; i <= count; ++i) {
            if (i != nackIndex && !sync::validInput({p.inputs[i]})) {
                return false;
            }
        }
        for (unsigned i = count + 1; i <= kWindow; ++i) {
            if (p.inputs[i] != 0) {
                return false;
            }
        }
        unsigned mask = 0;
        for (unsigned i = 0; i < kSeats; ++i) {
            if (room->seats[i].role == SeatRole::Human) {
                mask |= 1u << i;
            }
        }
        return mask == p.humanMask;
    }
    case Kind::MatchSignal: {
        MatchSignal p{};
        if (!room || !(room->flags & kScoped) || !unpack(p, src, n) ||
            p.revision != room->revision || p.action > Signal::Resources ||
            (p.action != Signal::Abort && p.action != Signal::Vote && p.serial != room->serial)) {
            return false;
        }
        if ((p.action == Signal::Run || p.action == Signal::Prepared) && p.value > 4) {
            return false;
        }
        if (p.action == Signal::Vote && (!p.value || p.value > 3)) {
            return false;
        }
        if (p.action == Signal::Run || p.action == Signal::Results) {
            return host;
        }
        if (p.action == Signal::Abort && host) {
            return true;
        }
        if (p.action == Signal::Prepared && !p.value && isSpectator(*room, sender)) {
            return true;
        }
        for (unsigned i = 0; i < kSeats; ++i) {
            if (owns(*room, sender, i)) {
                return true;
            }
        }
        return false;
    }
    case Kind::SpectatorFrame: {
        if (!room || !(room->flags & kScoped) || n != sizeof(SpectatorFrame)) {
            return false;
        }
        SpectatorFrame p;
        std::memcpy(&p, src, sizeof(p));
        if (sender != matchCaptain(*room, c.owner) || p.revision != room->revision || !p.count ||
            p.count > kSpectatorBatch || (p.flags & ~kSpectatorTerminal) ||
            p.baseFrame >= sync::kFrameLimit || p.baseFrame + p.count > sync::kFrameLimit ||
            ((p.flags & kSpectatorTerminal) ? (p.winner < 0 || p.winner > 2) : (p.winner != -1))) {
            return false;
        }
        const unsigned count = p.count;
        for (unsigned i = 0; i < count; ++i) {
            for (unsigned s = 0; s < kSeats; ++s) {
                if (!sync::validInput({p.inputs[i][s]})) {
                    return false;
                }
            }
        }
        for (unsigned i = count; i < kSpectatorBatch; ++i) {
            for (unsigned s = 0; s < kSeats; ++s) {
                if (p.inputs[i][s] != 0) {
                    return false;
                }
            }
        }
        return true;
    }
    case Kind::Ping:
        return n == sizeof(Ping);
    case Kind::Pong:
        return n == sizeof(Pong);
    case Kind::DesyncNotice:
        return n == sizeof(DesyncNotice);
    case Kind::AbortMatch:
        return host && n == sizeof(AbortMatch);
    default:
        return false;
    }
}
} // namespace netplay::wire

namespace netplay::transport {
// === Transport Interface & Status Contracts ===

// Legacy rooms use one epoch per match. Scoped rooms derive a fresh input
// epoch per revision while retaining the original control-channel identity.
enum class State : uint8_t { Off, Idle, Creating, Inspecting, Joining, Connected, Draining };
enum class Failure : uint8_t {
    None,
    Scope,
    Client,
    Lobby,
    Mismatch,
    Membership,
    OwnerLeft,
    PeerLost,
    Incompatible
};
enum class Visibility : uint8_t { Private, FriendsOnly };
struct Gate {
    void* context;
    bool (*active)(void*);
    bool enabled() const noexcept {
        return active && active(context);
    }
};
struct Status {
    State state;
    Failure failure;
    wire::Context context;
    wire::Id members[wire::kLobbyMax];
    uint8_t count;
    uint8_t verified;
    uint32_t rejected;
};
class ITransport {
public:
    virtual ~ITransport() = default;
    virtual bool open(Gate, const wire::Identity&) = 0;
    virtual bool create(Visibility, uint64_t epoch) = 0;
    virtual bool join(wire::Id lobby) = 0;
    virtual bool invite(wire::Id peer) = 0;
    virtual bool setJoinable(bool) = 0;
    virtual const Status& status() const = 0;
    virtual bool setRoom(const wire::Room&) = 0;
    virtual bool send(wire::Id peer, const void*, size_t) = 0;
    virtual bool poll(wire::Id& peer, wire::Packet&) = 0;
    virtual void leave() = 0;
    template <class T>
    bool sendTo(wire::Id peer, const T& p) {
        return p.h.kind == wire::Message<T>::kind && send(peer, &p, sizeof(T));
    }
};
} // namespace netplay::transport
