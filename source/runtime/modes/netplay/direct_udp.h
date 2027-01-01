#pragma once
// Direct UDP (MDU1) transport: interface discovery, STUN NAT classification,
// multi-socket hole-punching, route probing, and peer datagram I/O.
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>
#include <mswsock.h>
#include <bcrypt.h>
#include <algorithm>
#include <cwctype>
#include <initializer_list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include "protocol.h"
#include "transport_policy.h"
#pragma comment(lib, "ws2_32.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "bcrypt.lib")

#ifndef IP_UNICAST_IF
#define IP_UNICAST_IF 31
#endif

namespace netplay::transport {
// === Netplay INI Persistence ===

namespace detail {
inline bool readNetplayIniChar(const wchar_t* modDir, const wchar_t* key, wchar_t& out) noexcept {
    wchar_t file[MAX_PATH + 32]{}, value[4]{};
    if (modDir && *modDir &&
        _snwprintf_s(file, _TRUNCATE, L"%s\\Saves\\netplay.ini", modDir) > 0 &&
        GetPrivateProfileStringW(L"Netplay", key, L"", value, 4, file) == 1) {
        out = value[0];
        return true;
    }
    return false;
}
inline bool writeNetplayIniChar(const wchar_t* modDir, const wchar_t* key, wchar_t ch) noexcept {
    wchar_t file[MAX_PATH + 32]{};
    if (!modDir || !*modDir ||
        _snwprintf_s(file, MAX_PATH + 16, _TRUNCATE, L"%s\\Saves", modDir) < 0 ||
        (!CreateDirectoryW(file, nullptr) && GetLastError() != ERROR_ALREADY_EXISTS) ||
        wcscat_s(file, L"\\netplay.ini")) {
        return false;
    }
    const wchar_t value[]{ch, 0};
    return !!WritePrivateProfileStringW(L"Netplay", key, value, file);
}
} // namespace detail

inline TransportPolicy loadTransportPolicy(const wchar_t* modDir) noexcept {
    wchar_t ch{};
    if (detail::readNetplayIniChar(modDir, L"TransportMode", ch) && ch >= L'0' && ch <= L'2') {
        return TransportPolicy(ch - L'0');
    }
    return TransportPolicy::Smart;
}
inline bool saveTransportPolicy(const wchar_t* modDir, TransportPolicy policy) noexcept {
    return policy <= TransportPolicy::SteamOnly &&
           detail::writeNetplayIniChar(modDir, L"TransportMode", wchar_t(L'0' + unsigned(policy)));
}
inline bool loadMatchHud(const wchar_t* modDir) noexcept {
    wchar_t ch{};
    return !detail::readNetplayIniChar(modDir, L"MatchHud", ch) || ch != L'0';
}
inline bool saveMatchHud(const wchar_t* modDir, bool enabled) noexcept {
    return detail::writeNetplayIniChar(modDir, L"MatchHud", enabled ? L'1' : L'0');
}

// === UDP Endpoint Classification, Candidates & Interface Discovery ===

namespace udp {
using Endpoint = wire::DirectEndpoint;
inline bool same(const Endpoint& a, const Endpoint& b) noexcept {
    return a.family == b.family && a.port == b.port &&
           !std::memcmp(a.addr, b.addr, a.family == 4 ? 4 : 16);
}
inline bool sameHost(const Endpoint& a, const Endpoint& b) noexcept {
    return a.family == b.family && !std::memcmp(a.addr, b.addr, a.family == 4 ? 4 : 16);
}
inline uint32_t ipv4Host(const Endpoint& e) noexcept {
    return (uint32_t(e.addr[0]) << 24) | (uint32_t(e.addr[1]) << 16) |
           (uint32_t(e.addr[2]) << 8) | uint32_t(e.addr[3]);
}
inline LinkRoute classify(const Endpoint& e, bool vlan = false) noexcept {
    const auto* a = e.addr;
    if (e.family == 6) {
        const bool teredo = a[0] == 0x20 && a[1] == 1 && !a[2] && !a[3];
        const bool sixToFour = a[0] == 0x20 && a[1] == 2;
        if ((a[0] & 0xe0) != 0x20 || teredo || sixToFour) {
            return LinkRoute::Unknown;
        }
        return LinkRoute::UdpIpv6;
    }
    if (e.family != 4 || !a[0] || a[0] == 127 || a[0] >= 224 ||
        (a[0] == 169 && a[1] == 254) || (a[0] == 198 && (a[1] & 0xfe) == 18)) {
        return LinkRoute::Unknown;
    }
    if (vlan || (a[0] == 100 && (a[1] & 0xc0) == 64)) {
        return LinkRoute::UdpVlan;
    }
    if (a[0] == 10 || (a[0] == 192 && a[1] == 168) || (a[0] == 172 && (a[1] & 0xf0) == 16)) {
        return LinkRoute::UdpLan;
    }
    return LinkRoute::UdpWan;
}
inline Endpoint address(const sockaddr* sa) noexcept {
    Endpoint e{};
    if (!sa) {
        return e;
    }
    if (sa->sa_family == AF_INET) {
        const auto& v4 = *reinterpret_cast<const sockaddr_in*>(sa);
        e.family = 4;
        e.port = ntohs(v4.sin_port);
        std::memcpy(e.addr, &v4.sin_addr, 4);
    } else if (sa->sa_family == AF_INET6) {
        const auto& v6 = *reinterpret_cast<const sockaddr_in6*>(sa);
        e.port = ntohs(v6.sin6_port);
        if (IN6_IS_ADDR_V4MAPPED(&v6.sin6_addr)) {
            e.family = 4;
            std::memcpy(e.addr, &v6.sin6_addr.u.Byte[12], 4);
        } else {
            e.family = 6;
            std::memcpy(e.addr, &v6.sin6_addr, 16);
        }
    }
    return e;
}
struct Candidates {
    Endpoint list[8]{};
    uint8_t count{};

    // Keep the reserved prefixes of each route, then give unused slots to
    // faster routes. A STUN mapping takes precedence over interface WANs.
    bool add(Endpoint e, bool mapped = false) noexcept {
        if (!e.port || !isUdpRoute(LinkRoute(e.routeKind))) {
            return false;
        }
        Endpoint sorted[9]{};
        unsigned used = 0;
        for (unsigned i = 0; i < count; ++i) {
            if (!same(list[i], e)) {
                sorted[used++] = list[i];
            } else if (list[i].routeKind <= e.routeKind) {
                return false;
            }
        }
        unsigned at = used;
        while (at && (sorted[at - 1].routeKind > e.routeKind ||
                      (mapped && sorted[at - 1].routeKind == e.routeKind))) {
            sorted[at] = sorted[at - 1];
            --at;
        }
        sorted[at] = e;
        if (++used > 8) {
            constexpr unsigned reserved[]{0, 0, 0, 3, 2, 2, 1}; // LAN, VLAN, global v6, WAN
            unsigned sizes[std::size(reserved)]{};
            for (const auto& candidate : sorted) {
                ++sizes[candidate.routeKind];
            }
            unsigned remove = used;
            do {
                --remove;
            } while (sizes[sorted[remove].routeKind] <= reserved[sorted[remove].routeKind]);
            if (remove == at) {
                return false;
            }
            std::move(sorted + remove + 1, sorted + used, sorted + remove);
            --used;
        }
        std::copy_n(sorted, used, list);
        count = uint8_t(used);
        return true;
    }
    bool replace(const Endpoint& oldEp, Endpoint nextEp, bool mapped = false) noexcept {
        if (oldEp.port && same(oldEp, nextEp)) {
            return false;
        }
        bool removed = false;
        if (oldEp.port) {
            for (unsigned i = 0; i < count; ++i) {
                if (same(list[i], oldEp)) {
                    std::move(list + i + 1, list + count, list + i);
                    list[--count] = {};
                    removed = true;
                    break;
                }
            }
        }
        return add(nextEp, mapped) || removed;
    }
};
struct Subnet {
    uint32_t network{};
    uint32_t mask{};
};
struct LocalNet {
    bool ready{};
    bool proxyTun{};
    uint32_t physIfIndex{};
    uint8_t physIp[4]{};
    Subnet subnets[4]{};
    uint8_t subnetCount{};
};
inline bool adapter(const IP_ADAPTER_ADDRESSES& a, bool& vlan, bool* proxyTun = nullptr) {
    if (proxyTun) {
        *proxyTun = false;
    }
    if (a.OperStatus != IfOperStatusUp || a.IfType == IF_TYPE_SOFTWARE_LOOPBACK) {
        return false;
    }
    std::wstring name(a.FriendlyName ? a.FriendlyName : L"");
    name += L' ';
    name += a.Description ? a.Description : L"";
    for (auto& c : name) {
        c = wchar_t(std::towlower(c));
    }
    const auto matches = [&](std::initializer_list<const wchar_t*> keywords) {
        for (auto word : keywords) {
            if (name.find(word) != std::wstring::npos) {
                return true;
            }
        }
        return false;
    };
    vlan = matches({L"tailscale", L"zerotier", L"radmin", L"easytier", L"hamachi", L"wireguard"});
    const bool proxy = matches({L"sing-tun", L"sing-box", L"clash", L"mihomo", L"v2ray", L"xray"});
    const bool wintun = matches({L"wintun"});
    const bool isProxyTun = proxy || (!vlan && wintun);
    if (isProxyTun) {
        if (proxyTun) {
            *proxyTun = true;
        }
        return false;
    }
    if (!vlan && matches({L"vethernet", L"hyper-v", L"vmware", L"virtualbox", L"vbox",
                          L"wsl", L"docker", L"bluetooth", L"npcap"})) {
        return false;
    }
    return true;
}
inline Candidates interfaces(uint16_t port, bool dual, LocalNet* netOut = nullptr) {
    constexpr ULONG flags = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                            GAA_FLAG_SKIP_DNS_SERVER | GAA_FLAG_INCLUDE_GATEWAYS;
    ULONG size = 16384;
    Candidates result;
    LocalNet net{};
    unsigned bestRank = UINT_MAX;
    for (unsigned retry = 0; retry < 3; ++retry) {
        auto memory = std::make_unique<uint8_t[]>(size);
        auto* first = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(memory.get());
        const auto rc = GetAdaptersAddresses(dual ? AF_UNSPEC : AF_INET, flags, nullptr, first, &size);
        if (rc == ERROR_BUFFER_OVERFLOW) {
            continue;
        }
        if (rc != NO_ERROR) {
            break;
        }
        net.ready = true;
        for (auto* a = first; a; a = a->Next) {
            bool vlan{}, isProxy{};
            const bool usable = adapter(*a, vlan, &isProxy);
            if (isProxy) {
                net.proxyTun = true;
            }
            if (!usable) {
                continue;
            }
            const bool physType = a->IfType == IF_TYPE_ETHERNET_CSMACD ||
                                  a->IfType == IF_TYPE_IEEE80211;
            const bool wanType = physType || a->IfType == IF_TYPE_PPP;
            bool hasV4Gateway = false;
            unsigned adapterRank = UINT_MAX;
            if (!vlan && wanType && a->IfIndex) {
                for (auto* gw = a->FirstGatewayAddress; gw; gw = gw->Next) {
                    if (gw->Address.lpSockaddr && gw->Address.lpSockaddr->sa_family == AF_INET) {
                        const auto& v4 =
                            *reinterpret_cast<const sockaddr_in*>(gw->Address.lpSockaddr);
                        if (v4.sin_addr.s_addr) {
                            hasV4Gateway = true;
                            break;
                        }
                    }
                }
                if (hasV4Gateway) {
                    const unsigned metric =
                        a->Ipv4Metric < 0x100000u ? unsigned(a->Ipv4Metric) : 0x100000u;
                    const unsigned tie = a->IfType == IF_TYPE_ETHERNET_CSMACD ? 0u
                                       : a->IfType == IF_TYPE_IEEE80211       ? 1u
                                                                              : 2u;
                    adapterRank = (metric << 2) + tie;
                }
            }
            for (auto* u = a->FirstUnicastAddress; u; u = u->Next) {
                if (!u->Address.lpSockaddr || u->DadState < IpDadStateDeprecated) {
                    continue;
                }
                auto e = address(u->Address.lpSockaddr);
                const auto route = classify(e, vlan);
                if (route == LinkRoute::Unknown || (route == LinkRoute::UdpLan && !physType)) {
                    continue;
                }
                if (route == LinkRoute::UdpLan && e.family == 4 && net.subnetCount < 4) {
                    const unsigned plen = u->OnLinkPrefixLength;
                    const uint32_t mask = (plen > 0 && plen <= 32) ? (~0u << (32u - plen)) : 0xffffff00u;
                    const uint32_t netAddr = ipv4Host(e) & mask;
                    bool dup = false;
                    for (unsigned s = 0; s < net.subnetCount; ++s) {
                        if (net.subnets[s].network == netAddr && net.subnets[s].mask == mask) {
                            dup = true;
                            break;
                        }
                    }
                    if (!dup) {
                        net.subnets[net.subnetCount++] = {netAddr, mask};
                    }
                }
                if (hasV4Gateway && e.family == 4 && adapterRank < bestRank) {
                    bestRank = adapterRank;
                    net.physIfIndex = a->IfIndex;
                    std::memcpy(net.physIp, e.addr, 4);
                }
                e.port = port;
                e.routeKind = uint8_t(route);
                result.add(e);
            }
        }
        break;
    }
    if (netOut) {
        *netOut = net;
    }
    return result;
}

// === STUN Binding Parser & Async Discovery Worker ===

inline bool random(void* out, ULONG bytes) noexcept {
    return BCryptGenRandom(nullptr, static_cast<PUCHAR>(out), bytes,
                           BCRYPT_USE_SYSTEM_PREFERRED_RNG) >= 0;
}
inline unsigned read16(const uint8_t* p) noexcept {
    return (unsigned(p[0]) << 8) | p[1];
}
struct Stun {
    Endpoint server{};
    uint8_t request[20]{0, 1, 0, 0, 0x21, 0x12, 0xa4, 0x42};
    unsigned attempts{};
    bool queried{};
    uint64_t next{};

    bool response(const uint8_t* p, size_t n, Endpoint& out, Endpoint* other = nullptr) const noexcept {
        if (n < 20 || read16(p) != 0x0101 || read16(p + 2) != n - 20 || (n & 3) ||
            std::memcmp(p + 4, request + 4, 4) || std::memcmp(p + 8, request + 8, 12)) {
            return false;
        }
        Endpoint found{}, alt{};
        bool preferred = false;
        const auto tryAlt = [&](const uint8_t* v) noexcept {
            if (alt.port) {
                return;
            }
            Endpoint cand{4, uint8_t(LinkRoute::UdpWan), uint16_t(read16(v + 2)), {}};
            std::memcpy(cand.addr, v + 4, 4);
            if (cand.port && classify(cand) == LinkRoute::UdpWan) {
                alt = cand;
            }
        };
        for (size_t pos = 20; pos < n;) {
            const auto kind = read16(p + pos), bytes = read16(p + pos + 2);
            pos += 4;
            const auto padded = (bytes + 3) & ~3u;
            if (padded > n - pos) {
                return false;
            }
            const uint8_t* value = p + pos;
            pos += padded;
            if (kind >= 0x8000) {
                // RFC 5780 OTHER-ADDRESS gives a second IP:port on the same STUN cluster
                // for single-RTT Cone vs Symmetric NAT classification.
                if (kind == 0x802c && bytes == 8 && value[1] == 1) {
                    tryAlt(value);
                }
                continue;
            }
            // RFC 3489 SOURCE-ADDRESS (0x0004) and CHANGED-ADDRESS (0x0005) are valid
            // comprehension-required attributes returned by many public STUN servers.
            if (kind == 0x0004 || kind == 0x0005) {
                if (bytes != 8 || value[1] != 1) {
                    return false;
                }
                if (kind == 0x0005) {
                    tryAlt(value);
                }
                continue;
            }
            if (kind != 0x20 && kind != 1) {
                return false;
            }
            if (bytes == 20 && value[1] == 2) {
                continue; // IPv6 mapped address on dual-stack server; ignore on IPv4 query.
            }
            if (bytes != 8 || value[1] != 1) {
                return false;
            }
            if (preferred) {
                continue;
            }
            preferred = kind == 0x20;
            found = {4, uint8_t(LinkRoute::UdpWan),
                     uint16_t(read16(value + 2) ^ (preferred ? 0x2112 : 0)), {}};
            for (int i = 0; i < 4; ++i) {
                found.addr[i] = value[4 + i] ^ (preferred ? request[4 + i] : 0);
            }
        }
        if (!found.port || classify(found) != LinkRoute::UdpWan) {
            return false;
        }
        out = found;
        if (other && alt.port) {
            *other = alt;
        }
        return true;
    }
};

constexpr unsigned kStunServers = 6;

// The worker owns both adapter enumeration and cancellable Winsock DNS. Never
// hold the publication lock across an OS call or a wait, even at room exit.
class Discovery {
    HANDLE stop_{};
    bool started_{};
    std::mutex mutex_;
    Candidates local_{};
    LocalNet net_{};
    Endpoint servers_[kStunServers]{};
    bool done_{};
    uint8_t fakeIpFiltered_{};

    void resolve(unsigned index, const wchar_t* host, uint16_t port) noexcept {
        ADDRINFOEXW hints{};
        hints.ai_family = AF_INET;
        hints.ai_socktype = SOCK_DGRAM;
        hints.ai_protocol = IPPROTO_UDP;
        ADDRINFOEXW* answers{};
        WSAOVERLAPPED op{};
        op.hEvent = WSACreateEvent();
        if (!op.hEvent) {
            return;
        }
        HANDLE cancel{};
        int rc = GetAddrInfoExW(host, nullptr, NS_DNS, nullptr, &hints, &answers, nullptr,
                                &op, nullptr, &cancel);
        if (rc == WSA_IO_PENDING) {
            HANDLE events[]{op.hEvent, stop_};
            if (WaitForMultipleObjects(2, events, FALSE, 500) != WAIT_OBJECT_0) {
                GetAddrInfoExCancel(&cancel);
                WaitForSingleObject(op.hEvent, INFINITE);
            }
            rc = GetAddrInfoExOverlappedResult(&op);
        }
        if (!rc) {
            bool sawFakeIp = false;
            bool stored = false;
            for (auto* it = answers; it; it = it->ai_next) {
                auto e = address(it->ai_addr);
                if (e.family == 4 && e.addr[0] == 198 && (e.addr[1] & 0xfe) == 18) {
                    sawFakeIp = true;
                }
                if (classify(e) == LinkRoute::UdpWan) {
                    e.port = port;
                    e.routeKind = uint8_t(LinkRoute::UdpWan);
                    std::lock_guard<std::mutex> guard(mutex_);
                    servers_[index] = e;
                    stored = true;
                    break;
                }
            }
            if (!stored && sawFakeIp) {
                std::lock_guard<std::mutex> guard(mutex_);
                if (fakeIpFiltered_ < 255) {
                    ++fakeIpFiltered_;
                }
            }
        }
        if (answers) {
            FreeAddrInfoExW(answers);
        }
        WSACloseEvent(op.hEvent);
    }
public:
    // Both the socket owner and the worker retain this Winsock lifetime.
    // A teardown detach must never leave the worker referencing DirectUdp.
    ~Discovery() {
        if (stop_) {
            CloseHandle(stop_);
        }
        if (started_) {
            WSACleanup();
        }
    }
    bool startup() noexcept {
        WSADATA info{};
        started_ = WSAStartup(MAKEWORD(2, 2), &info) == 0;
        return started_;
    }
    bool prepare() noexcept {
        stop_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        return stop_ != nullptr;
    }
    void run(uint16_t port, bool dual) noexcept {
        try {
            if (WaitForSingleObject(stop_, 0) == WAIT_TIMEOUT) {
                LocalNet net{};
                const auto candidates = interfaces(port, dual, &net);
                std::lock_guard<std::mutex> guard(mutex_);
                local_ = candidates;
                net_ = net;
            }
        } catch (const std::bad_alloc&) {
            // STUN can still supply a reachable endpoint.
        }
        struct Host {
            const wchar_t* name;
            uint16_t port;
        };
        constexpr Host hosts[kStunServers]{
            {L"stun.douyucdn.cn", 18000},
            {L"stun.miwifi.com", 3478},
            {L"stun.hitv.com", 3478},
            {L"stun.chat.bilibili.com", 3478},
            {L"stun.cloudflare.com", 3478},
            {L"stun.l.google.com", 19302},
        };
        for (unsigned i = 0; i < kStunServers && WaitForSingleObject(stop_, 0) == WAIT_TIMEOUT; ++i) {
            resolve(i, hosts[i].name, hosts[i].port);
        }
        std::lock_guard<std::mutex> guard(mutex_);
        done_ = true;
    }
    void requestStop() noexcept {
        // resolve() owns the OVERLAPPED and cancels on this event, including
        // the race where shutdown occurs just before DNS returns IO_PENDING.
        if (stop_) {
            SetEvent(stop_);
        }
    }
    bool collect(Candidates& local, Stun (&stun)[kStunServers], LocalNet& net,
                 bool& done, uint8_t& fakeIpFiltered) noexcept {
        std::unique_lock<std::mutex> lock(mutex_, std::try_to_lock);
        if (!lock) {
            return false;
        }
        bool changed = false;
        if (net_.ready && !net.ready) {
            net = net_;
        }
        done = done_;
        fakeIpFiltered = fakeIpFiltered_;
        for (unsigned i = 0; i < local_.count; ++i) {
            changed |= local.add(local_.list[i]);
        }
        local_.count = 0;
        for (unsigned i = 0; i < kStunServers; ++i) {
            if (servers_[i].port && !stun[i].server.port) {
                stun[i].server = servers_[i];
                servers_[i] = {};
            }
        }
        return changed;
    }
};

// === MDU1 Wire Header & Datagram Framing ===

constexpr uint32_t kMagic = 0x3155444d; // MDU1
enum class Kind : uint8_t { Probe = 1, ProbeAck, Data, Keepalive };
#pragma pack(push, 1)
struct Header {
    uint32_t magic;
    Kind kind;
    uint8_t flags;
    uint16_t payloadBytes;
    wire::Id lobby, sender;
    uint64_t authToken;
};
struct Probe {
    uint64_t time;
    uint8_t index;
};
struct Datagram {
    Header h;
    uint8_t data[wire::kMaxBytes];
};
#pragma pack(pop)
static_assert(sizeof(Header) == 32 && sizeof(Probe) == 9);
} // namespace udp

// === DirectUdp: Peer State & Constants ===

class DirectUdp {
    using Id = wire::Id;
    using Endpoint = udp::Endpoint;
    using Kind = udp::Kind;
    using NatKind = wire::NatKind;

    static constexpr unsigned kCandidateSlots = 12;
    static constexpr unsigned kScanSlots = 160;
    static constexpr unsigned kArrayProbeBase = kCandidateSlots + kScanSlots; // 172
    static constexpr unsigned kSymArraySockets = 40;
    static constexpr unsigned kBirthdaySockets = 80;
    static constexpr unsigned kMaxProbeIndex = kArrayProbeBase + kBirthdaySockets; // 252 <= 255
    static constexpr unsigned kStepSamples = 4;

    enum class PathSock : uint8_t { Main = 0, Wan = 1, Adopted = 2 };
    enum class PunchKind : uint8_t { None = 0, ConeScan = 1, SymArray = 2, Birthday = 3 };

    struct Round {
        uint64_t time;
        uint16_t sent;
    };
    struct ScanSlot {
        Endpoint dst;
        uint64_t time;
        bool active;
    };
    struct Peer {
        Id id{};
        TransportPolicy policy{};
        bool known{}, established{};
        uint64_t localToken{}, remoteToken{};
        uint64_t since{}, punchSince{}, nextProbe{}, nextUpgrade{}, lastRx{}, keepalive{};
        Endpoint candidates[kCandidateSlots]{}; // 0..7 offered, 8..11 peer-reflexive
        PathSock candSock[kCandidateSlots]{};
        Endpoint selected{};
        PathSock selectedSock{};
        SOCKET adoptedSocket = INVALID_SOCKET;
        unsigned rtt{};
        uint64_t establishedAt{};
        Round rounds[32]{};
        uint32_t roundCursor{};
        uint8_t reflexiveCursor{};
        NatKind remoteNat{};
        int8_t remoteStride{};
        bool hasRemoteReachable{};
        Endpoint scanBase{};
        ScanSlot scanSlots[kScanSlots]{};
        uint32_t scanSlotCursor{};
        uint16_t scanStep{};
        uint32_t birthdaySeed{};
        uint64_t nextScan{};
        PunchKind punchKind{};
        uint8_t arrayAttempts{};
        uint64_t nextArrayAt{};
        uint64_t lastRefreshRetryAt{};
        uint64_t burstUntil{};
        uint32_t txProbes{}, txScans{}, rxProbes{}, rxAcks{};
        uint32_t attemptTxProbes{}, attemptRxProbes{}, attemptRxAcks{};
        bool refreshWanted{};
        uint32_t refreshGen{};

        int indexOf(const Endpoint& e) const noexcept {
            for (int i = 0; i < int(kCandidateSlots); ++i) {
                if (udp::same(candidates[i], e)) {
                    return i;
                }
            }
            return -1;
        }
        int learn(Endpoint e, PathSock sock = PathSock::Main) noexcept {
            if (const int idx = indexOf(e); idx >= 0) {
                if (!established || !udp::same(e, selected) || sock == selectedSock) {
                    candSock[idx] = sock;
                }
                return idx;
            }
            for (unsigned i = 8; i < kCandidateSlots; ++i) {
                if (!candidates[i].port) {
                    candidates[i] = e;
                    candSock[i] = sock;
                    nextProbe = nextUpgrade = 0;
                    return int(i);
                }
            }
            for (unsigned tries = 0; tries < 4; ++tries) {
                const unsigned slot = 8u + (reflexiveCursor++ & 3u);
                if (!established || !udp::same(candidates[slot], selected)) {
                    candidates[slot] = e;
                    candSock[slot] = sock;
                    nextProbe = nextUpgrade = 0;
                    return int(slot);
                }
            }
            return -1;
        }
        void select(Endpoint e, uint64_t now, unsigned ms, PathSock sock = PathSock::Main,
                    bool lockRoute = false) noexcept {
            if (!established) {
                establishedAt = now;
                nextUpgrade = now + 2000;
                keepalive = now + (lockRoute ? 2000u : 4000u);
            } else if (udp::same(e, selected)) {
                lastRx = now;
                rtt = ms;
                selectedSock = sock;
                return;
            } else if (lockRoute || e.routeKind > selected.routeKind ||
                       (e.routeKind == selected.routeKind &&
                        (now - establishedAt >= 800 || ms + 10 >= rtt))) {
                return;
            }
            established = true;
            lastRx = now;
            selected = e;
            selectedSock = sock;
            rtt = ms;
        }
    };
    Peer peers_[wire::kSeats]{};
    wire::Context context_{};
    TransportPolicy policy_{};
    SOCKET socket_ = INVALID_SOCKET;
    SOCKET wanSocket_ = INVALID_SOCKET;
    bool dual_{}, wanSocketTried_{}, tunBypass_{};
    bool mapped_{}, natChecked_{}, stunSecondaryTriedBackup_{}, discoveryDone_{}, dirty_{}, inMatch_{};
    bool stepActive_{}, stepVerified_{}, stepRetried_{};
    uint64_t retryClassificationAt_{};
    unsigned secondaryCursor_{}, classificationMisses_{};
    NatKind natKind_{}, stage2Nat_{};
    int8_t natStride_{}, stage2Stride_{};
    uint8_t stunOkCount_{}, fakeIpFiltered_{};
    unsigned stunPrimaryIdx_{}, stunRefreshCursor_{};
    uint64_t stunMappedAt_{}, stunLastOkAt_{}, stunKeepaliveNext_{}, stunRetryAt_{};
    bool stunRefreshPending_{};
    Endpoint stunMapped1_{}, lastStunWan_{};
    uint16_t port_{};
    uint64_t now_{};
    std::shared_ptr<udp::Discovery> discovery_;
    std::thread worker_;
    udp::LocalNet localNet_{};
    udp::Candidates local_{};
    udp::Stun stun_[udp::kStunServers]{};
    udp::Stun stunSecondary_{};
    udp::Stun stunKeepalive_{};
    // Stage 3 (FGOA stun/prediction.rs): 4 distinct IPv4 sockets sampling one
    // fixed STUN endpoint to verify sequential symmetric port stride with high confidence.
    SOCKET stepSocks_[kStepSamples]{INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET, INVALID_SOCKET};
    uint16_t stepLocalPorts_[kStepSamples]{};
    Endpoint stepMapped_[kStepSamples]{};
    Endpoint stepServer_{};
    udp::Stun stepQuery_{};
    unsigned stepIdx_{};
    uint64_t stepStartedAt_{};
    // One-shot ephemeral WAN socket for live Symmetric NAT port counter refresh
    // (avoids hitting stale cached 5-tuples on wanSocket_ after STUN pool wraparound).
    SOCKET refreshSock_ = INVALID_SOCKET;
    udp::Stun refreshQuery_{};
    udp::Stun refreshRetryQuery_{};
    Endpoint refreshAltServer_{};
    uint64_t refreshStartedAt_{};
    uint32_t refreshGen_{};
    // Multi-socket punch array (FGOA both_easy_sym.rs 40-socket + EasyTier sym_to_cone.rs
    // 80-socket birthday paradox) with same-socket handoff into Peer::adoptedSocket.
    Id punchOwner_{};
    PunchKind punchActiveKind_{};
    SOCKET punchSocks_[kBirthdaySockets]{};
    unsigned punchCount_{}, punchCursor_{};
    Endpoint punchTarget_{};
    uint64_t punchStartedAt_{}, punchNextSendAt_{};
    uint64_t punchTimes_[8]{};
    unsigned punchTimeCursor_{};
    unsigned budget_{}, recvCursor_{};
    Id pendingFrom_{}, lastPolledFrom_{};
    bool pendingActive_{}, lastPolledActive_{};
    wire::Packet pending_{};
#ifdef MBAACC_NETPLAY_TEST
    bool loopbackOnly_{}, dropTestTraffic_{}, testStunPair_{}, testStepMeasure_{}, testSymRefresh_{};
#endif

    void recordStunOk() noexcept {
        if (stunOkCount_ < 255) {
            ++stunOkCount_;
        }
    }
    static int recvDatagram(SOCKET s, void* buf, int cap, Endpoint& src, bool& retry) noexcept {
        retry = false;
        sockaddr_storage addr;
        addr.ss_family = 0;
        int len = sizeof(addr);
        const int bytes = recvfrom(s, static_cast<char*>(buf), cap, 0,
                                   reinterpret_cast<sockaddr*>(&addr), &len);
        if (bytes == SOCKET_ERROR) {
            const int err = WSAGetLastError();
            retry = err == WSAECONNRESET || err == WSAEMSGSIZE;
            return -1;
        }
        src = udp::address(reinterpret_cast<sockaddr*>(&addr));
        return bytes;
    }
    Peer* find(Id id) noexcept {
        if (!id) {
            return nullptr;
        }
        for (auto& p : peers_) {
            if (p.id == id) {
                return &p;
            }
        }
        return nullptr;
    }
    const Peer* find(Id id) const noexcept {
        if (!id) {
            return nullptr;
        }
        for (const auto& p : peers_) {
            if (p.id == id) {
                return &p;
            }
        }
        return nullptr;
    }
    static bool isIpv4Wan(const Endpoint& e) noexcept {
        return e.port && e.family == 4 && e.routeKind == uint8_t(LinkRoute::UdpWan);
    }
    // === Socket Lifecycle, STUN Refresh & Punch-Array Resource Management ===

    static void setSocketBuffers(SOCKET s, int bytes) noexcept {
        setsockopt(s, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&bytes), sizeof(bytes));
        setsockopt(s, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&bytes), sizeof(bytes));
    }
    static bool configureUdpSocket(SOCKET s) noexcept {
        u_long nonblocking = 1;
        DWORD off = 0, returned{};
        return !ioctlsocket(s, FIONBIO, &nonblocking) &&
               WSAIoctl(s, SIO_UDP_CONNRESET, &off, sizeof(off), nullptr, 0, &returned, nullptr,
                        nullptr) != SOCKET_ERROR;
    }
    bool bindSocket(int family) noexcept {
        const SOCKET s = ::socket(family, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET) {
            return false;
        }
        const bool dual = family == AF_INET6;
        sockaddr_storage bound{};
        bound.ss_family = ADDRESS_FAMILY(family);
        int bytes = dual ? sizeof(sockaddr_in6) : sizeof(sockaddr_in);
        const int v6OnlyOff = 0;
        if ((dual && setsockopt(s, IPPROTO_IPV6, IPV6_V6ONLY,
                                reinterpret_cast<const char*>(&v6OnlyOff), sizeof(v6OnlyOff))) ||
            !configureUdpSocket(s) ||
            ::bind(s, reinterpret_cast<sockaddr*>(&bound), bytes) ||
            getsockname(s, reinterpret_cast<sockaddr*>(&bound), &bytes)) {
            closesocket(s);
            return false;
        }
        setSocketBuffers(s, 262144);
        socket_ = s;
        dual_ = dual;
        port_ = udp::address(reinterpret_cast<sockaddr*>(&bound)).port;
        return true;
    }
    SOCKET createBoundWanSocket(uint16_t* outPort = nullptr, int bufBytes = 65536,
                                uint32_t bindIfIndex = 0,
                                const uint8_t* bindIp = nullptr) noexcept {
        const SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (s == INVALID_SOCKET) {
            return INVALID_SOCKET;
        }
        sockaddr_in bound{};
        bound.sin_family = AF_INET;
        const uint32_t ifIndex = bindIfIndex ? bindIfIndex : (tunBypass_ ? localNet_.physIfIndex : 0u);
        const uint8_t* ipBytes = bindIp ? bindIp : (tunBypass_ && localNet_.physIfIndex ? localNet_.physIp : nullptr);
        if (ifIndex && ipBytes) {
            std::memcpy(&bound.sin_addr, ipBytes, 4);
            const ULONG netIf = htonl(ifIndex);
            if (setsockopt(s, IPPROTO_IP, IP_UNICAST_IF, reinterpret_cast<const char*>(&netIf),
                           sizeof(netIf))) {
                closesocket(s);
                return INVALID_SOCKET;
            }
        }
        int boundLen = sizeof(bound);
        if (!configureUdpSocket(s) ||
            ::bind(s, reinterpret_cast<sockaddr*>(&bound), sizeof(bound)) ||
            getsockname(s, reinterpret_cast<sockaddr*>(&bound), &boundLen)) {
            closesocket(s);
            return INVALID_SOCKET;
        }
        setSocketBuffers(s, bufBytes);
        if (outPort) {
            *outPort = ntohs(bound.sin_port);
        }
        return s;
    }
    void closeStepSocks() noexcept {
        for (unsigned i = 0; i < kStepSamples; ++i) {
            if (stepSocks_[i] != INVALID_SOCKET) {
                closesocket(stepSocks_[i]);
                stepSocks_[i] = INVALID_SOCKET;
            }
            stepLocalPorts_[i] = 0;
            stepMapped_[i] = {};
        }
        stepActive_ = false;
        stepIdx_ = 0;
        stepStartedAt_ = 0;
        stepServer_ = {};
        stepQuery_ = {};
    }
    void closeRefreshSock(bool clearWaiting = true) noexcept {
        if (refreshSock_ != INVALID_SOCKET) {
            closesocket(refreshSock_);
            refreshSock_ = INVALID_SOCKET;
        }
        if (clearWaiting && refreshGen_) {
            for (auto& p : peers_) {
                if (p.refreshGen == refreshGen_) {
                    p.refreshWanted = false;
                    p.refreshGen = 0;
                }
            }
        }
        refreshQuery_ = {};
        refreshRetryQuery_ = {};
        refreshAltServer_ = {};
        refreshStartedAt_ = 0;
    }
    bool startSymRefresh() noexcept {
        closeRefreshSock(true);
        Endpoint pool[udp::kStunServers + 1]{};
        unsigned count = 0;
        const auto addPool = [&](const Endpoint& e) noexcept {
            if (!e.port || count >= std::size(pool)) {
                return;
            }
            for (unsigned i = 0; i < count; ++i) {
                if (udp::same(pool[i], e)) {
                    return;
                }
            }
            pool[count++] = e;
        };
        // Always try verified primary STUN first; rotate only the alternate retry server.
        if (stunPrimaryIdx_ < udp::kStunServers) {
            addPool(stun_[stunPrimaryIdx_].server);
        }
        addPool(stunSecondary_.server);
        for (const auto& s : stun_) {
            addPool(s.server);
        }
        if (!count) {
            return false;
        }
        const SOCKET s = createBoundWanSocket(nullptr, 262144);
        if (s == INVALID_SOCKET) {
            return false;
        }
        Endpoint target = pool[0];
        target.routeKind = uint8_t(LinkRoute::UdpWan);
        Endpoint alt{};
        if (count > 1) {
            alt = pool[1u + (stunRefreshCursor_++ % (count - 1u))];
            alt.routeKind = uint8_t(LinkRoute::UdpWan);
        }
        refreshQuery_ = {};
        refreshRetryQuery_ = {};
        refreshQuery_.server = target;
        if (!udp::random(refreshQuery_.request + 8, 12) ||
            !sendRawOn(s, false, target, refreshQuery_.request, sizeof(refreshQuery_.request))) {
            closesocket(s);
            refreshQuery_ = {};
            return false;
        }
        const uint32_t gen = ++refreshGen_ ? refreshGen_ : ++refreshGen_;
        for (auto& p : peers_) {
            if (p.id && p.refreshWanted && !p.refreshGen) {
                p.refreshGen = gen;
            }
        }
        refreshSock_ = s;
        refreshAltServer_ = alt;
        refreshQuery_.queried = true;
        refreshQuery_.attempts = 1;
        refreshQuery_.next = now_ + 350;
        refreshStartedAt_ = now_;
        return true;
    }
    void receiveRefreshSock() noexcept {
        if (refreshSock_ == INVALID_SOCKET) {
            return;
        }
        for (unsigned tries = 0; tries < 4; ++tries) {
            uint8_t buf[256]{};
            Endpoint src{};
            bool retry{};
            const int bytes = recvDatagram(refreshSock_, buf, int(sizeof(buf)), src, retry);
            if (bytes < 0) {
                if (retry) {
                    continue;
                }
                break;
            }
            Endpoint refreshed{};
            const bool matchedPrimary =
                refreshQuery_.queried && udp::same(refreshQuery_.server, src) &&
                refreshQuery_.response(buf, size_t(bytes), refreshed);
            const bool matchedRetry =
                !matchedPrimary && refreshRetryQuery_.queried &&
                udp::same(refreshRetryQuery_.server, src) &&
                refreshRetryQuery_.response(buf, size_t(bytes), refreshed);
            if (matchedPrimary || matchedRetry) {
                const uint32_t doneGen = refreshGen_;
                stunLastOkAt_ = now_;
                stunKeepaliveNext_ = now_ + 20000;
                recordStunOk();
                local_.replace(lastStunWan_, refreshed, true);
                lastStunWan_ = refreshed;
                dirty_ = true;
                for (auto& p : peers_) {
                    if (!p.id || !p.remoteToken || p.established) {
                        if (p.refreshGen == doneGen) {
                            p.refreshWanted = false;
                            p.refreshGen = 0;
                        }
                        continue;
                    }
                    p.nextProbe = 0;
                    p.burstUntil = now_ + 2000;
                    // Only rotate recovery socket for peers belonging to this completed
                    // refresh generation (never clobber unrelated peers in 3P/4P rooms).
                    if (p.refreshWanted && p.refreshGen == doneGen && p.attemptTxProbes > 0 &&
                        !p.attemptRxProbes && !p.attemptRxAcks &&
                        p.remoteNat != NatKind::SymmetricSeq &&
                        p.remoteNat != NatKind::SymmetricRand) {
                        p.refreshWanted = false;
                        p.refreshGen = 0;
                        // Reuse the measured local port. A different destination may
                        // still produce a different external mapping. Further peers
                        // in this generation need separate receive sockets.
                        const SOCKET fresh = refreshSock_ != INVALID_SOCKET
                                                 ? std::exchange(refreshSock_, INVALID_SOCKET)
                                                 : createBoundWanSocket(nullptr, 262144);
                        if (fresh != INVALID_SOCKET) {
                            closePeerAdopted(p);
                            p.adoptedSocket = fresh;
                            p.attemptTxProbes = p.attemptRxProbes = p.attemptRxAcks = 0;
                            for (unsigned i = 0; i < kCandidateSlots; ++i) {
                                if (isIpv4Wan(p.candidates[i])) {
                                    p.candSock[i] = PathSock::Adopted;
                                }
                            }
                        }
                    } else if (p.refreshGen == doneGen) {
                        p.refreshWanted = false;
                        p.refreshGen = 0;
                    }
                }
                closeRefreshSock(false);
                break;
            }
        }
    }
    void closePunchArray() noexcept {
        for (unsigned i = 0; i < punchCount_; ++i) {
            if (punchSocks_[i] != INVALID_SOCKET) {
                closesocket(punchSocks_[i]);
                punchSocks_[i] = INVALID_SOCKET;
            }
        }
        punchCount_ = 0;
        punchOwner_ = 0;
        punchActiveKind_ = PunchKind::None;
        punchTarget_ = {};
        punchStartedAt_ = punchNextSendAt_ = 0;
        punchTimeCursor_ = 0;
        for (auto& t : punchTimes_) {
            t = 0;
        }
    }
    void closePeerAdopted(Peer& p) noexcept {
        if (p.adoptedSocket != INVALID_SOCKET) {
            closesocket(p.adoptedSocket);
            p.adoptedSocket = INVALID_SOCKET;
        }
        if (p.selectedSock == PathSock::Adopted) {
            p.selectedSock = PathSock::Main;
        }
        for (auto& s : p.candSock) {
            if (s == PathSock::Adopted) {
                s = PathSock::Main;
            }
        }
    }
    // When a proxy TUN (sing-tun, Clash, Mihomo, etc.) captures default routes,
    // bind a dedicated IPv4 WAN socket directly to the physical gateway NIC so
    // STUN and direct WAN P2P bypass the proxy without breaking VLANs on socket_.
    bool openWanSocket(uint32_t physIfIndex, const uint8_t (&physIp)[4]) noexcept {
        if (!physIfIndex || wanSocket_ != INVALID_SOCKET) {
            return false;
        }
        const SOCKET s = createBoundWanSocket(nullptr, 262144, physIfIndex, physIp);
        if (s == INVALID_SOCKET) {
            return false;
        }
        wanSocket_ = s;
        tunBypass_ = true;
        return true;
    }
    // === Packet Transmission & Route / Subnet Predicates ===

    bool useWanSocket(const Endpoint& e) const noexcept {
        return wanSocket_ != INVALID_SOCKET && isIpv4Wan(e);
    }
    bool sendRawOn(SOCKET s, bool dual, const Endpoint& e, const void* bytes, int n) noexcept {
#ifdef MBAACC_NETPLAY_TEST
        if (dropTestTraffic_) {
            return true;
        }
#endif
        if (s == INVALID_SOCKET || !e.port || (e.family != 4 && (!dual || e.family != 6))) {
            return false;
        }
        if (dual) {
            sockaddr_in6 v6{};
            v6.sin6_family = AF_INET6;
            v6.sin6_port = htons(e.port);
            auto* a = v6.sin6_addr.u.Byte;
            if (e.family == 4) {
                a[10] = a[11] = 0xff;
                std::memcpy(a + 12, e.addr, 4);
            } else {
                std::memcpy(a, e.addr, 16);
            }
            return sendto(s, static_cast<const char*>(bytes), n, 0,
                          reinterpret_cast<const sockaddr*>(&v6), sizeof(v6)) == n;
        }
        sockaddr_in v4{};
        v4.sin_family = AF_INET;
        v4.sin_port = htons(e.port);
        std::memcpy(&v4.sin_addr, e.addr, 4);
        return sendto(s, static_cast<const char*>(bytes), n, 0,
                      reinterpret_cast<const sockaddr*>(&v4), sizeof(v4)) == n;
    }
    bool sendRaw(const Endpoint& e, const void* bytes, int n) noexcept {
        if (useWanSocket(e)) {
            return sendRawOn(wanSocket_, false, e, bytes, n);
        }
        return sendRawOn(socket_, dual_, e, bytes, n);
    }
    bool sendOn(PathSock sock, const Peer& p, const Endpoint& dst, Kind kind,
                const void* data, size_t n) noexcept {
        udp::Datagram packet;
        if (n > sizeof(packet.data) || (n && !data)) {
            return false;
        }
        packet.h = {udp::kMagic, kind, 0, uint16_t(n), context_.lobby, context_.self, p.remoteToken};
        if (n) {
            std::memcpy(packet.data, data, n);
        }
        if (sock == PathSock::Adopted && p.adoptedSocket != INVALID_SOCKET && dst.family == 4) {
            return sendRawOn(p.adoptedSocket, false, dst, &packet, int(sizeof(packet.h) + n));
        }
        if (sock == PathSock::Wan && wanSocket_ != INVALID_SOCKET && dst.family == 4) {
            return sendRawOn(wanSocket_, false, dst, &packet, int(sizeof(packet.h) + n));
        }
        return sendRaw(dst, &packet, int(sizeof(packet.h) + n));
    }
    bool sendProbeOn(SOCKET s, bool dual, const Peer& p, const Endpoint& dst, Kind kind,
                     const udp::Probe& payload) noexcept {
        uint8_t pkt[sizeof(udp::Header) + sizeof(udp::Probe)];
        const udp::Header h{udp::kMagic, kind, 0, uint16_t(sizeof(payload)),
                            context_.lobby, context_.self, p.remoteToken};
        std::memcpy(pkt, &h, sizeof(h));
        std::memcpy(pkt + sizeof(h), &payload, sizeof(payload));
        return sendRawOn(s, dual, dst, pkt, int(sizeof(pkt)));
    }
    LinkRoute routeOf(const Endpoint& e) const noexcept {
#ifdef MBAACC_NETPLAY_TEST
        if (loopbackOnly_) {
            static const uint8_t v6[16]{0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1};
            if (e.family == 4 && e.addr[0] == 127) {
                return isUdpRoute(LinkRoute(e.routeKind)) ? LinkRoute(e.routeKind) : LinkRoute::UdpWan;
            }
            return e.family == 6 && !std::memcmp(e.addr, v6, 16) ? LinkRoute::UdpIpv6
                                                                 : LinkRoute::Unknown;
        }
#endif
        return udp::classify(e, e.routeKind == uint8_t(LinkRoute::UdpVlan));
    }
    bool sameLanSubnet(const Endpoint& e) const noexcept {
#ifdef MBAACC_NETPLAY_TEST
        if (loopbackOnly_) {
            return true;
        }
#endif
        if (e.routeKind != uint8_t(LinkRoute::UdpLan) || e.family != 4 || !localNet_.subnetCount) {
            return true;
        }
        const uint32_t ip = udp::ipv4Host(e);
        for (unsigned i = 0; i < localNet_.subnetCount; ++i) {
            if ((ip & localNet_.subnets[i].mask) == localNet_.subnets[i].network) {
                return true;
            }
        }
        return false;
    }
    bool anyWanEstablished() const noexcept {
        for (const auto& p : peers_) {
            if (p.established && p.selected.routeKind == uint8_t(LinkRoute::UdpWan)) {
                return true;
            }
        }
        return false;
    }
    // === NAT Classification (Primary, Secondary & 4-Socket Stride Verification) ===

    void deferClassification() noexcept {
        // Primary keepalives can confirm reachability, never mapping behavior.
        // Don't latch Unknown for the lifetime of the lobby after a DNS/STUN miss.
        natChecked_ = true;
        retryClassificationAt_ = now_ + (1000u << (std::min)(classificationMisses_, 4u));
        ++classificationMisses_;
    }
    void armSecondaryStun(const Endpoint& hint) noexcept {
        if (stunSecondary_.server.port) {
            return;
        }
        const auto& primary = stun_[stunPrimaryIdx_].server;
        if (hint.port && !udp::same(hint, primary)) {
            stunSecondary_.server = hint;
            stunSecondary_.server.routeKind = uint8_t(LinkRoute::UdpWan);
            return;
        }
        for (unsigned n = 0; n < udp::kStunServers; ++n) {
            const unsigned i = secondaryCursor_++ % udp::kStunServers;
            if (stun_[i].server.port && !udp::same(stun_[i].server, primary)) {
                stunSecondary_.server = stun_[i].server;
                stunSecondary_.server.routeKind = uint8_t(LinkRoute::UdpWan);
                return;
            }
        }
    }
    void publishNatResult(NatKind kind, int stride, const Endpoint& freshest, bool verified) noexcept {
        natKind_ = kind;
        natStride_ = int8_t(kind == NatKind::SymmetricSeq ? stride : 0);
        stepVerified_ = verified;
        retryClassificationAt_ = 0;
        natChecked_ = true;
        stunLastOkAt_ = now_;
        stunKeepaliveNext_ = now_ + 20000;
        if (freshest.port) {
            local_.replace(lastStunWan_, freshest, true);
            lastStunWan_ = freshest;
        }
        dirty_ = true; // Publish classified NAT flags and freshest WAN port.
        for (auto& peer : peers_) {
            if (peer.id && !peer.established) {
                peer.scanStep = 0;
                peer.nextScan = 0;
                peer.arrayAttempts = 0;
                peer.nextArrayAt = 0;
            }
        }
    }
    // Stage 3 (FGOA stun/prediction.rs): sample 4 distinct IPv4 sockets against one
    // fixed STUN endpoint to verify sequential symmetric port stride with high confidence.
    bool startStepMeasure() noexcept {
        closeStepSocks();
        const auto& server = stun_[stunPrimaryIdx_].server;
        if (!server.port) {
            return false;
        }
        for (unsigned i = 0; i < kStepSamples; ++i) {
            stepSocks_[i] = createBoundWanSocket(&stepLocalPorts_[i], 32768);
            if (stepSocks_[i] == INVALID_SOCKET || !stepLocalPorts_[i]) {
                closeStepSocks();
                return false;
            }
        }
        stepActive_ = true;
        stepRetried_ = false;
        stepIdx_ = 0;
        stepStartedAt_ = now_;
        stepServer_ = server;
        stepServer_.routeKind = uint8_t(LinkRoute::UdpWan);
        stepQuery_ = {};
        stepQuery_.server = stepServer_;
        return true;
    }
    void stepTimeout() noexcept {
        // A busy primary may answer the first binding but drop the subsequent
        // burst. Restart against the responder from stage two, never combine
        // samples across servers or keep a partial stride as verified.
        if (!stepRetried_ && stunSecondary_.server.port &&
            !udp::same(stepServer_, stunSecondary_.server)) {
            stepRetried_ = true;
            stepServer_ = stunSecondary_.server;
            stepIdx_ = 0;
            stepStartedAt_ = now_;
            stepQuery_ = {};
            stepQuery_.server = stepServer_;
            return;
        }
        const auto freshest = stepIdx_ ? stepMapped_[stepIdx_ - 1] : lastStunWan_;
        closeStepSocks();
        publishNatResult(stage2Nat_, stage2Stride_, freshest, false);
    }
    void finishStepMeasure() noexcept {
        stepActive_ = false;
        const auto freshest = stepMapped_[kStepSamples - 1];
        const auto& first = stepMapped_[0];
        bool ok = true;
        bool allPortPreserved = true;
        for (unsigned i = 0; i < kStepSamples; ++i) {
            if (stepMapped_[i].port < 1024 || !udp::sameHost(first, stepMapped_[i])) {
                ok = false;
            }
            if (stepMapped_[i].port != stepLocalPorts_[i]) {
                allPortPreserved = false;
            }
        }
        // Reject port-preserving local ephemeral ports as false evidence of NAT sequentiality.
        if (!ok || allPortPreserved) {
            closeStepSocks();
            publishNatResult(NatKind::SymmetricRand, 0, freshest, false);
            return;
        }
        const int d[3]{
            int(stepMapped_[1].port) - int(stepMapped_[0].port),
            int(stepMapped_[2].port) - int(stepMapped_[1].port),
            int(stepMapped_[3].port) - int(stepMapped_[2].port),
        };
        int measured = 0;
        if (d[0] != 0 && d[0] >= -31 && d[0] <= 31 && d[0] == d[1] && d[1] == d[2]) {
            measured = d[0];
        } else {
            // Allow 1 noisy gap on busy carrier CGNAT when 2 of 3 gaps match identically
            // and the 3rd gap is in the same direction within +4 background allocations.
            int cand = 0, other = 0;
            if (d[0] == d[1]) {
                cand = d[0];
                other = d[2];
            } else if (d[1] == d[2]) {
                cand = d[1];
                other = d[0];
            } else if (d[0] == d[2]) {
                cand = d[0];
                other = d[1];
            }
            if (cand != 0 && cand >= -16 && cand <= 16 &&
                ((cand > 0 && other > cand && other <= cand + 4) ||
                 (cand < 0 && other < cand && other >= cand - 4))) {
                measured = cand;
            }
        }
        if (measured != 0) {
            // Retain stepSocks_[0..3] during lobby punching so the router does not
            // recycle those 4 mappings backwards while the punch array allocates ports.
            publishNatResult(NatKind::SymmetricSeq, measured, freshest, true);
        } else {
            closeStepSocks();
            publishNatResult(NatKind::SymmetricRand, 0, freshest, false);
        }
    }
    void binding(const Endpoint& src, const uint8_t* bytes, size_t n) noexcept {
        if (!mapped_) {
            for (unsigned i = 0; i < udp::kStunServers; ++i) {
                auto& query = stun_[i];
                Endpoint mapped{}, other{};
                if (query.queried && udp::same(query.server, src) &&
                    query.response(bytes, n, mapped, &other)) {
                    mapped_ = true;
                    stunPrimaryIdx_ = i;
                    stunMappedAt_ = stunLastOkAt_ = now_;
                    stunKeepaliveNext_ = now_ + 20000;
                    recordStunOk();
                    stunMapped1_ = mapped;
                    dirty_ |= local_.replace(lastStunWan_, mapped, true);
                    lastStunWan_ = mapped;
                    bool checkNat = true;
#ifdef MBAACC_NETPLAY_TEST
                    checkNat = !loopbackOnly_ || testStunPair_;
#endif
                    if (checkNat) {
                        armSecondaryStun(other);
                    } else {
                        natChecked_ = true;
                    }
                    return;
                }
            }
            return;
        }
        if (!natChecked_ && !stepActive_ && stunSecondary_.queried &&
            udp::same(stunSecondary_.server, src)) {
            Endpoint mapped2{};
            if (stunSecondary_.response(bytes, n, mapped2)) {
                recordStunOk();
                if (udp::sameHost(stunMapped1_, mapped2) && mapped2.port == stunMapped1_.port) {
                    publishNatResult(NatKind::Cone, 0, mapped2, false);
                    return;
                }
                if (udp::sameHost(stunMapped1_, mapped2)) {
                    const int diff = int(mapped2.port) - int(stunMapped1_.port);
                    if (diff != 0 && diff >= -31 && diff <= 31) {
                        stage2Nat_ = NatKind::SymmetricSeq;
                        stage2Stride_ = int8_t(diff);
                    } else {
                        stage2Nat_ = NatKind::SymmetricRand;
                        stage2Stride_ = 0;
                    }
                } else {
                    stage2Nat_ = NatKind::SymmetricRand;
                    stage2Stride_ = 0;
                }
                local_.replace(lastStunWan_, mapped2, true);
                lastStunWan_ = mapped2;
                bool runStep = true;
#ifdef MBAACC_NETPLAY_TEST
                runStep = !loopbackOnly_ || testStepMeasure_;
#endif
                if (runStep && startStepMeasure()) {
                    return;
                }
                publishNatResult(stage2Nat_, stage2Stride_, mapped2, false);
                return;
            }
        }
        if (stunKeepalive_.queried && udp::same(stunKeepalive_.server, src)) {
            Endpoint refreshed{};
            if (stunKeepalive_.response(bytes, n, refreshed)) {
                stunKeepalive_.queried = false;
                stunLastOkAt_ = now_;
                stunKeepaliveNext_ = now_ + 20000;
                recordStunOk();
                if (natKind_ == NatKind::Unknown) {
                    stunMapped1_ = refreshed;
                }
                if (local_.replace(lastStunWan_, refreshed, true)) {
                    lastStunWan_ = refreshed;
                    dirty_ = true;
                }
            }
        }
    }
    // === Packet Reception (Main/WAN/Adopted, Step, Refresh & Punch Array) ===

    void adoptPunchSocket(Peer& p, unsigned idx, const Endpoint& src, bool establishedNow,
                          unsigned rttMs) noexcept {
        if (idx >= punchCount_ || punchSocks_[idx] == INVALID_SOCKET) {
            return;
        }
        const SOCKET adopted = punchSocks_[idx];
        punchSocks_[idx] = INVALID_SOCKET;
        closePunchArray();
        closePeerAdopted(p);
        setSocketBuffers(adopted, 262144);
        p.adoptedSocket = adopted;
        p.nextArrayAt = now_ + 1500; // Give adopted socket 1.5s to confirm before any re-array.
        const int slotIdx = p.learn(src, PathSock::Adopted);
        if (establishedNow) {
            p.select(src, now_, rttMs, PathSock::Adopted, inMatch_);
            return;
        }
        // Peer's Probe hit our punch socket first: send an immediate Probe from the
        // exact adopted socket (same NAT 5-tuple) so the peer's ProbeAck establishes us.
        if (slotIdx >= 0 && slotIdx < int(kCandidateSlots)) {
            auto& round = p.rounds[p.roundCursor++ % 32];
            round = {now_, 0};
            const udp::Probe payload{now_, uint8_t(slotIdx)};
            if (sendOn(PathSock::Adopted, p, src, Kind::Probe, &payload, sizeof(payload))) {
                round.sent |= uint16_t(1u << slotIdx);
                ++p.txProbes;
            }
        }
    }
    void receiveFrom(SOCKET s, PathSock sockKind, unsigned& limit, Id expectedPeer = 0) noexcept {
        const bool isWan = sockKind != PathSock::Main;
        while (limit && budget_ && !pendingFrom_) {
            udp::Datagram packet;
            Endpoint src{};
            bool retry{};
            const int bytes = recvDatagram(s, &packet, int(sizeof(packet)), src, retry);
            --limit;
            --budget_;
            if (bytes < 0) {
                if (retry) {
                    continue; // One ICMP error or truncated datagram, not the whole socket.
                }
                return; // Would-block or persistent provider error; do not spin.
            }
            if (bytes < int(sizeof(packet.h))) {
                continue;
            }
            const auto& h = packet.h;
            if (h.magic != udp::kMagic) {
                if (!inMatch_ && !expectedPeer &&
                    (!mapped_ || !natChecked_ || stunKeepalive_.queried)) {
                    binding(src, reinterpret_cast<const uint8_t*>(&packet), size_t(bytes));
                }
                continue;
            }
            if (h.flags || h.lobby != context_.lobby || !h.sender ||
                (expectedPeer && h.sender != expectedPeer) ||
                bytes != int(sizeof(h) + h.payloadBytes) || !src.port) {
                continue;
            }
            auto* p = find(h.sender);
            if (!p || !p->localToken || h.authToken != p->localToken || !p->remoteToken) {
                continue;
            }
            const auto route = routeOf(src);
            if (route == LinkRoute::Unknown) {
                continue;
            }
            src.routeKind = uint8_t(isWan ? LinkRoute::UdpWan : route);
            const bool sockMatch =
                sockKind == p->selectedSock ||
                (p->selectedSock == PathSock::Main && sockKind == PathSock::Wan);
            const bool active = p->established && udp::same(src, p->selected) && sockMatch;
            if (h.kind == Kind::Probe || h.kind == Kind::ProbeAck) {
                udp::Probe probe{};
                if (h.payloadBytes != sizeof(probe)) {
                    continue;
                }
                std::memcpy(&probe, packet.data, sizeof(probe));
                if (probe.index >= kMaxProbeIndex) {
                    continue;
                }
                if (h.kind == Kind::Probe) {
                    ++p->rxProbes;
                    ++p->attemptRxProbes;
                    p->learn(src, sockKind);
                    sendProbeOn(s, !isWan && dual_, *p, src, Kind::ProbeAck, probe);
                    // A remote retry does not prove that our reply reached it.
                    // Counting retries keeps a one-way black hole alive forever.
                    continue;
                }
                if (probe.time < p->since || probe.time > now_ || now_ - probe.time >= 3000) {
                    continue;
                }
                if (probe.index < kCandidateSlots) {
                    const auto& target = p->candidates[probe.index];
                    const auto bit = uint16_t(1u << probe.index);
                    if (!udp::same(target, src)) {
                        continue;
                    }
                    Round* matched = nullptr;
                    for (auto& r : p->rounds) {
                        if (r.time == probe.time && (r.sent & bit)) {
                            matched = &r;
                            break;
                        }
                    }
                    if (!matched) {
                        continue;
                    }
                    matched->sent &= ~bit;
                    ++p->rxAcks;
                    ++p->attemptRxAcks;
                    p->select(target, now_, unsigned(now_ - probe.time), sockKind, inMatch_);
                } else if (probe.index < kArrayProbeBase) {
                    auto& slot = p->scanSlots[probe.index - kCandidateSlots];
                    if (!slot.active || slot.time != probe.time || !udp::same(slot.dst, src)) {
                        continue;
                    }
                    slot.active = false;
                    ++p->rxAcks;
                    ++p->attemptRxAcks;
                    p->learn(slot.dst, sockKind);
                    p->select(slot.dst, now_, unsigned(now_ - probe.time), sockKind, inMatch_);
                }
                continue;
            }
            if (h.kind == Kind::Data && p->established && h.payloadBytes >= sizeof(wire::Header) &&
                (active || p->indexOf(src) >= 0)) {
                // The two ends can choose different outbound paths on a multihomed host.
                // Track whether this packet matched our selected outbound path so inbound
                // traffic on a backup candidate never masks a dead outbound route.
                pendingFrom_ = p->id;
                pendingActive_ = active;
                pending_.bytes = h.payloadBytes;
                std::memcpy(pending_.data, packet.data, h.payloadBytes);
            } else if (h.kind == Kind::Keepalive && !h.payloadBytes && active) {
                p->lastRx = now_;
            }
        }
    }
    void receiveStepSocks() noexcept {
        if (!stepActive_ || stepIdx_ >= kStepSamples || stepSocks_[stepIdx_] == INVALID_SOCKET) {
            return;
        }
        for (unsigned tries = 0; tries < 4; ++tries) {
            uint8_t buf[256]{};
            Endpoint src{};
            bool retry{};
            const int bytes = recvDatagram(stepSocks_[stepIdx_], buf, int(sizeof(buf)), src, retry);
            if (bytes < 0) {
                if (retry) {
                    continue;
                }
                break;
            }
            Endpoint mapped{};
            if (stepQuery_.queried && udp::same(stepQuery_.server, src) &&
                stepQuery_.response(buf, size_t(bytes), mapped)) {
                stepMapped_[stepIdx_] = mapped;
                recordStunOk();
                ++stepIdx_;
                stepQuery_ = {};
                stepQuery_.server = stepServer_;
                if (stepIdx_ >= kStepSamples) {
                    finishStepMeasure();
                }
                break;
            }
        }
    }
    void receivePunchSocket(Peer& p, unsigned idx) noexcept {
        const SOCKET s = punchSocks_[idx];
        if (s == INVALID_SOCKET) {
            return;
        }
        for (unsigned tries = 0; tries < 4; ++tries) {
            udp::Datagram packet;
            Endpoint src{};
            bool retry{};
            const int bytes = recvDatagram(s, &packet, int(sizeof(packet)), src, retry);
            if (bytes < 0) {
                if (retry) {
                    continue;
                }
                break;
            }
            if (bytes < int(sizeof(packet.h))) {
                continue;
            }
            const auto& h = packet.h;
            if (h.magic != udp::kMagic || h.flags || h.lobby != context_.lobby ||
                h.sender != p.id || !p.localToken || h.authToken != p.localToken ||
                !p.remoteToken || bytes != int(sizeof(h) + h.payloadBytes) || !src.port) {
                continue;
            }
            if (routeOf(src) == LinkRoute::Unknown) {
                continue;
            }
            src.routeKind = uint8_t(LinkRoute::UdpWan);
            if (h.kind != Kind::Probe && h.kind != Kind::ProbeAck) {
                continue;
            }
            udp::Probe probe{};
            if (h.payloadBytes != sizeof(probe)) {
                continue;
            }
            std::memcpy(&probe, packet.data, sizeof(probe));
            if (probe.index >= kMaxProbeIndex) {
                continue;
            }
            if (h.kind == Kind::Probe) {
                ++p.rxProbes;
                ++p.attemptRxProbes;
                sendProbeOn(s, false, p, src, Kind::ProbeAck, probe);
                // Same-socket handoff: adopt this punched socket directly without rebinding.
                adoptPunchSocket(p, idx, src, false, 0);
                return;
            }
            if (probe.index != uint8_t(kArrayProbeBase + idx) || !udp::same(src, punchTarget_) ||
                probe.time < p.since || probe.time > now_ || now_ - probe.time >= 3000) {
                continue;
            }
            bool matched = false;
            for (uint64_t sentAt : punchTimes_) {
                if (sentAt && sentAt == probe.time) {
                    matched = true;
                    break;
                }
            }
            if (!matched) {
                continue;
            }
            ++p.rxAcks;
            ++p.attemptRxAcks;
            adoptPunchSocket(p, idx, src, true, unsigned(now_ - probe.time));
            return;
        }
    }
    void receivePunchArray() noexcept {
        if (!punchOwner_ || !punchCount_) {
            return;
        }
        auto* p = find(punchOwner_);
        if (!p || p->established) {
            closePunchArray();
            return;
        }
#ifndef MBAACC_NETPLAY_TEST
        WSAPOLLFD fds[kBirthdaySockets];
        unsigned mapIdx[kBirthdaySockets];
        ULONG nfds = 0;
        for (unsigned i = 0; i < punchCount_; ++i) {
            if (punchSocks_[i] != INVALID_SOCKET) {
                fds[nfds] = {punchSocks_[i], POLLRDNORM, 0};
                mapIdx[nfds++] = i;
            }
        }
        if (!nfds || WSAPoll(fds, nfds, 0) <= 0) {
            return;
        }
        for (ULONG j = 0; j < nfds && punchOwner_; ++j) {
            if (fds[j].revents & POLLRDNORM) {
                receivePunchSocket(*p, mapIdx[j]);
            }
        }
#else
        for (unsigned i = 0; i < punchCount_ && punchOwner_; ++i) {
            receivePunchSocket(*p, i);
        }
#endif
    }
    void receive() noexcept {
        if (!budget_ || pendingFrom_) {
            return;
        }
        if (stepActive_) {
            receiveStepSocks();
        }
        if (refreshSock_ != INVALID_SOCKET) {
            receiveRefreshSock();
        }
        if (punchOwner_) {
            receivePunchArray();
        }
        // Unified round-robin across Main, WAN, and all adopted sockets so a burst on
        // one adopted socket can never starve Main/WAN traffic past the 3s liveness check.
        struct Source {
            SOCKET s;
            PathSock kind;
            Id peer;
        } sources[wire::kSeats + 2];
        unsigned nSources = 0;
        if (socket_ != INVALID_SOCKET) {
            sources[nSources++] = {socket_, PathSock::Main, 0};
        }
        if (wanSocket_ != INVALID_SOCKET) {
            sources[nSources++] = {wanSocket_, PathSock::Wan, 0};
        }
        for (const auto& p : peers_) {
            if (p.id && p.adoptedSocket != INVALID_SOCKET) {
                sources[nSources++] = {p.adoptedSocket, PathSock::Adopted, p.id};
            }
        }
        if (!nSources) {
            return;
        }
        const unsigned start = recvCursor_ % nSources;
        for (unsigned k = 0; k < nSources && budget_ && !pendingFrom_; ++k) {
            const unsigned idx = (start + k) % nSources;
            recvCursor_ = (idx + 1u) % nSources;
            const auto& src = sources[idx];
            unsigned quota = nSources > 1 ? (std::min)(budget_, 16u) : budget_;
            receiveFrom(src.s, src.kind, quota, src.peer);
        }
    }
    // === STUN State Machine ===

    void tickStun() noexcept {
        if (inMatch_) {
            return;
        }
        const auto sendStun = [this](udp::Stun& s) noexcept {
            s.server.routeKind = uint8_t(LinkRoute::UdpWan);
            if (s.attempts || udp::random(s.request + 8, 12)) {
                s.queried |= sendRaw(s.server, s.request, sizeof(s.request));
                ++s.attempts;
            }
            s.next = now_ + 400;
        };
        if (!mapped_) {
            if (now_ < stunKeepaliveNext_) {
                return;
            }
            bool anyResolved = false;
            unsigned minRound = 3;
            int readyIdx = -1;
            for (unsigned i = 0; i < udp::kStunServers; ++i) {
                const auto& s = stun_[i];
                if (!s.server.port) {
                    continue;
                }
                anyResolved = true;
                if (s.attempts < minRound) {
                    minRound = s.attempts;
                    readyIdx = now_ >= s.next ? int(i) : -1;
                } else if (s.attempts == minRound && readyIdx < 0 && now_ >= s.next) {
                    readyIdx = int(i);
                }
            }
            if (minRound < 3) {
                if (readyIdx >= 0) {
                    sendStun(stun_[unsigned(readyIdx)]);
                    stunKeepaliveNext_ = now_ + 350;
                }
                return;
            }
            // All resolved STUN servers exhausted 3 attempts: schedule bounded retry
            // outside loopback unit tests so transient outages can recover.
#ifdef MBAACC_NETPLAY_TEST
            if (loopbackOnly_) {
                return;
            }
#endif
            if (anyResolved) {
                if (!stunRetryAt_) {
                    stunRetryAt_ = now_ + 15000;
                } else if (now_ >= stunRetryAt_) {
                    stunRetryAt_ = 0;
                    for (auto& s : stun_) {
                        if (s.server.port) {
                            s.attempts = 0;
                            s.next = 0;
                        }
                    }
                }
            }
            return;
        }
        bool allowSecondary = true;
#ifdef MBAACC_NETPLAY_TEST
        allowSecondary = !loopbackOnly_ || testStunPair_;
#endif
        if (stepActive_) {
            if (now_ >= stepStartedAt_ + 2500 || stepIdx_ >= kStepSamples) {
                stepTimeout();
                return;
            }
            if (stepQuery_.attempts < 2 && now_ >= stepQuery_.next) {
                if (stepQuery_.attempts || udp::random(stepQuery_.request + 8, 12)) {
                    stepQuery_.queried |= sendRawOn(stepSocks_[stepIdx_], false, stepServer_,
                                                    stepQuery_.request, sizeof(stepQuery_.request));
                    ++stepQuery_.attempts;
                }
                stepQuery_.next = now_ + 300;
            } else if (stepQuery_.attempts >= 2 && now_ >= stepQuery_.next) {
                stepTimeout();
            }
            return;
        }
        if (retryClassificationAt_ && now_ >= retryClassificationAt_ &&
            !anyWanEstablished() && allowSecondary) {
            retryClassificationAt_ = 0;
            natChecked_ = stunSecondaryTriedBackup_ = false;
            stunSecondary_ = {};
        }
        if (!natChecked_ && allowSecondary) {
            if (!stunSecondary_.server.port) {
                armSecondaryStun({});
            }
            if (!stunSecondary_.server.port) {
                // Single resolved STUN server without OTHER-ADDRESS: finalize once
                // discovery ends (or after 1.5s) so keepalive/refresh are never blocked.
                if (discoveryDone_ || now_ >= stunMappedAt_ + 1500) {
                    deferClassification();
                }
                return;
            }
            if (stunSecondary_.attempts < 2 && now_ >= stunSecondary_.next) {
                sendStun(stunSecondary_);
            } else if (stunSecondary_.attempts >= 2 && now_ >= stunSecondary_.next) {
                // Try at most one alternative server if the first secondary timed out.
                bool switched = false;
                if (!stunSecondaryTriedBackup_) {
                    stunSecondaryTriedBackup_ = true;
                    for (unsigned n = 0; n < udp::kStunServers; ++n) {
                        const unsigned i = secondaryCursor_++ % udp::kStunServers;
                        const auto& c = stun_[i].server;
                        if (c.port && !udp::same(c, stun_[stunPrimaryIdx_].server) &&
                            !udp::same(c, stunSecondary_.server)) {
                            stunSecondary_ = {};
                            stunSecondary_.server = c;
                            stunSecondary_.server.routeKind = uint8_t(LinkRoute::UdpWan);
                            if (udp::random(stunSecondary_.request + 8, 12)) {
                                stunSecondary_.queried = sendRaw(
                                    stunSecondary_.server, stunSecondary_.request,
                                    sizeof(stunSecondary_.request));
                                stunSecondary_.attempts = 2;
                            }
                            stunSecondary_.next = now_ + 400;
                            switched = true;
                            break;
                        }
                    }
                }
                if (!switched) {
                    deferClassification();
                }
            }
            return;
        }
#ifdef MBAACC_NETPLAY_TEST
        if (loopbackOnly_ && !testSymRefresh_) {
            return;
        }
#endif
        if (refreshSock_ != INVALID_SOCKET) {
            if (now_ >= refreshStartedAt_ + 1200) {
                closeRefreshSock(true);
            } else if (refreshQuery_.attempts < 2 && now_ >= refreshQuery_.next) {
                // Keep primary refreshQuery_ active so a late primary reply is still
                // accepted while firing an alternate retry query in parallel.
                ++refreshQuery_.attempts;
                refreshQuery_.next = now_ + 350;
                if (refreshAltServer_.port && udp::random(refreshRetryQuery_.request + 8, 12)) {
                    refreshRetryQuery_.server = refreshAltServer_;
                    refreshRetryQuery_.queried = sendRawOn(
                        refreshSock_, false, refreshRetryQuery_.server,
                        refreshRetryQuery_.request, sizeof(refreshRetryQuery_.request));
                } else {
                    sendRawOn(refreshSock_, false, refreshQuery_.server, refreshQuery_.request,
                              sizeof(refreshQuery_.request));
                }
            }
            return;
        }
        if (natKind_ == NatKind::SymmetricSeq) {
            // Sequential Symmetric NAT must NOT poll idle 20s keepalives on wanSocket_
            // (wrapping a small STUN pool returns stale cached mappings from 60-100s ago).
            // Instead, sample the live counter on demand with a fresh ephemeral socket.
            if (!stunRefreshPending_) {
                return;
            }
            stunRefreshPending_ = false;
            startSymRefresh();
            return;
        }
        const bool needKeepalive = !anyWanEstablished() && now_ >= stunKeepaliveNext_;
        if (!stunRefreshPending_ && !needKeepalive) {
            return;
        }
        if (stunRefreshPending_ && now_ < stunLastOkAt_ + 3000) {
            stunRefreshPending_ = false;
            return;
        }
        stunRefreshPending_ = false;
        Endpoint target = stun_[stunPrimaryIdx_].server;
        if (target.port) {
            stunKeepalive_ = {};
            stunKeepalive_.server = target;
            stunKeepalive_.server.routeKind = uint8_t(LinkRoute::UdpWan);
            if (udp::random(stunKeepalive_.request + 8, 12)) {
                stunKeepalive_.queried =
                    sendRaw(stunKeepalive_.server, stunKeepalive_.request, sizeof(stunKeepalive_.request));
            }
            // Retry keepalive after 5s if unacknowledged; verified reply pushes to +20s.
            stunKeepaliveNext_ = now_ + 5000;
        }
    }
    // === NAT Hole-Punching & Port Scanning ===

    void sendScanPort(Peer& p, uint16_t port) noexcept {
        if (port < 1024) {
            return;
        }
        Endpoint dst = p.scanBase;
        dst.port = port;
        dst.routeKind = uint8_t(LinkRoute::UdpWan);
        const unsigned slotIdx = p.scanSlotCursor++ % kScanSlots;
        p.scanSlots[slotIdx] = {dst, now_, true};
        const udp::Probe payload{now_, uint8_t(kCandidateSlots + slotIdx)};
        if (sendOn(PathSock::Main, p, dst, Kind::Probe, &payload, sizeof(payload))) {
            ++p.txScans;
        }
    }
    void sendScanProbe(Peer& p, int portDelta) noexcept {
        const int port = int(p.scanBase.port) + portDelta;
        if (port < 1024 || port > 65535) {
            return;
        }
        sendScanPort(p, uint16_t(port));
    }
    bool startPunchArray(Peer& p, PunchKind kind, Endpoint target, unsigned count) noexcept {
        closePunchArray();
        if (!target.port || target.family != 4 || !count || count > kBirthdaySockets) {
            return false;
        }
        for (unsigned i = 0; i < count; ++i) {
            const SOCKET s = createBoundWanSocket(nullptr, 32768);
            if (s == INVALID_SOCKET) {
                break;
            }
            punchSocks_[punchCount_++] = s;
        }
        if (!punchCount_) {
            return false;
        }
        punchOwner_ = p.id;
        punchActiveKind_ = kind;
        punchTarget_ = target;
        punchTarget_.routeKind = uint8_t(LinkRoute::UdpWan);
        punchStartedAt_ = now_;
        punchNextSendAt_ = 0;
        p.punchKind = kind;
        ++p.arrayAttempts;
        return true;
    }
    void tickPunchArray(Peer& p) noexcept {
        if (punchOwner_ != p.id) {
            return;
        }
        if (p.established || inMatch_ || !punchCount_) {
            closePunchArray();
            return;
        }
        const uint64_t budgetMs = punchActiveKind_ == PunchKind::Birthday ? 4600 : 4200;
        if (now_ >= punchStartedAt_ + budgetMs) {
            closePunchArray();
            p.nextArrayAt = now_ + 3000;
            return;
        }
        if (now_ < punchNextSendAt_) {
            return;
        }
        const uint64_t intervalMs = punchActiveKind_ == PunchKind::Birthday ? 200 : 100;
        punchNextSendAt_ = now_ + intervalMs;
        punchTimes_[punchTimeCursor_++ % 8] = now_;
        for (unsigned i = 0; i < punchCount_; ++i) {
            if (punchSocks_[i] == INVALID_SOCKET) {
                continue;
            }
            const udp::Probe payload{now_, uint8_t(kArrayProbeBase + i)};
            if (sendProbeOn(punchSocks_[i], false, p, punchTarget_, Kind::Probe, payload)) {
                ++p.txScans;
            }
        }
    }
    static int symTargetPort(const Peer& p) noexcept {
        if (!p.scanBase.port) {
            return 0;
        }
        const int step = p.remoteStride ? int(p.remoteStride) : 1;
        for (int mult : {32, 16, 8}) {
            const int port = int(p.scanBase.port) + step * mult;
            if (port >= 1024 && port <= 65535) {
                return port;
            }
        }
        return 0;
    }
    static bool canRunSymArray(const Peer& p) noexcept {
        return p.id && !p.established && p.remoteToken &&
               p.remoteNat == NatKind::SymmetricSeq && symTargetPort(p) != 0 &&
               p.arrayAttempts < 2;
    }
    void scan(Peer& p) noexcept {
        if (p.established || inMatch_ || !p.scanBase.port) {
            if (punchOwner_ == p.id) {
                closePunchArray();
            }
            return;
        }
        if (punchOwner_ == p.id) {
            tickPunchArray(p);
            return;
        }
        // Never fire outbound WAN scans while measuring local NAT stride, or outbound
        // mappings can pollute our own 4-socket step measurement.
        if (stepActive_) {
            return;
        }
        const bool peerSymSeq = p.remoteNat == NatKind::SymmetricSeq;
        const bool peerSymRand = p.remoteNat == NatKind::SymmetricRand;
        const bool selfSymSeq = natKind_ == NatKind::SymmetricSeq;
        const bool selfSymRand = natKind_ == NatKind::SymmetricRand;
        // Algorithm #2 (FGOA both_easy_sym.rs): 40-socket array targeting base + stride*32
        // covers independent drift [-8..31] x [-8..31] on all strides without parity lockstep,
        // adopting the winning socket directly via same-socket handoff.
        if (selfSymSeq && peerSymSeq) {
            const int targetPort = symTargetPort(p);
            if (!targetPort || punchOwner_ || now_ < p.punchSince + 60 || now_ < p.nextArrayAt ||
                p.arrayAttempts >= 2) {
                return;
            }
            // Round-robin multi-peer NAT4 punching in 3P/4P rooms so one stalled low-ID
            // peer (or one with out-of-range ports) can never starve another SymmetricSeq peer.
            const unsigned selfIdx = unsigned(&p - peers_);
            const unsigned start = punchCursor_ % wire::kSeats;
            for (unsigned k = 0; k < wire::kSeats; ++k) {
                const unsigned idx = (start + k) % wire::kSeats;
                if (idx == selfIdx) {
                    break;
                }
                const auto& other = peers_[idx];
                if (canRunSymArray(other) && now_ >= other.punchSince + 60 &&
                    now_ >= other.nextArrayAt) {
                    return;
                }
            }
            Endpoint target = p.scanBase;
            target.port = uint16_t(targetPort);
            if (startPunchArray(p, PunchKind::SymArray, target, kSymArraySockets)) {
                punchCursor_ = (selfIdx + 1u) % wire::kSeats;
                tickPunchArray(p);
            }
            return;
        }
        // Algorithm #3 (EasyTier sym_to_cone.rs, random-NAT4 side): open 80 UDP sockets
        // pointed at Cone peer's single WAN endpoint to satisfy the birthday paradox.
        if (selfSymRand && (p.remoteNat == NatKind::Cone || p.remoteNat == NatKind::Unknown)) {
            if (punchOwner_ || now_ < p.punchSince + 60 || now_ < p.nextArrayAt ||
                p.arrayAttempts >= 2) {
                return;
            }
            if (startPunchArray(p, PunchKind::Birthday, p.scanBase, kBirthdaySockets)) {
                tickPunchArray(p);
            }
            return;
        }
        if (selfSymSeq || selfSymRand) {
            // Local is Sequential Symmetric and remote is Cone/Unknown: do NOT spray
            // ports; keep our single NAT allocation stable so remote's Cone scan catches us.
            return;
        }
        if (now_ < p.nextScan) {
            return;
        }
        if (peerSymSeq) {
            // Local is Cone (NAT1/2/3), remote is Sequential Symmetric (NAT4):
            // open a gentle predicted pinhole window on our single external port.
            p.punchKind = PunchKind::ConeScan;
            if (p.scanStep >= 56) {
                p.scanStep = 0;
                p.nextScan = now_ + 1000;
                return;
            }
            const int step = (p.remoteStride >= -3 && p.remoteStride <= 3)
                                 ? (p.remoteStride < 0 ? -1 : 1)
                                 : int(p.remoteStride);
            for (unsigned burst = 0; burst < 4 && p.scanStep < 56; ++burst, ++p.scanStep) {
                const int offset = p.scanStep < 48 ? (1 + int(p.scanStep)) : -(1 + int(p.scanStep - 48));
                sendScanProbe(p, offset * step);
            }
            p.nextScan = now_ + 30;
            return;
        }
        // Algorithm #3 (EasyTier sym_to_cone.rs, Cone side): coprime pseudo-random full-range
        // port spray (0 extra local NAT ports on Cone; ~98.9% hit rate against 80 sockets in 3s).
        if (peerSymRand) {
            p.punchKind = PunchKind::Birthday;
            if (!p.birthdaySeed) {
                uint32_t seed{};
                if (!udp::random(&seed, sizeof(seed)) || !seed) {
                    seed = uint32_t(now_ ^ context_.self ^ p.id) | 1u;
                }
                p.birthdaySeed = seed % 64512u;
            }
            if (p.scanStep >= 3600) {
                p.scanStep = 0;
                p.birthdaySeed = (p.birthdaySeed + 17389u) % 64512u;
                p.nextScan = now_ + 1000;
                return;
            }
            for (unsigned burst = 0; burst < 24 && p.scanStep < 3600; ++burst, ++p.scanStep) {
                const uint32_t idx = (p.birthdaySeed + uint32_t(p.scanStep) * 25157u) % 64512u;
                sendScanPort(p, uint16_t(1024u + idx));
            }
            p.nextScan = now_ + 20;
            return;
        }
        if (natKind_ == NatKind::Cone && p.remoteNat == NatKind::Unknown &&
            !p.attemptRxProbes && !p.attemptRxAcks && now_ >= p.punchSince + 1500) {
            // Verified Cone side costs 0 extra NAT ports to scan; recover if peer's
            // secondary STUN timed out while peer is actually Sequential Symmetric.
            p.punchKind = PunchKind::ConeScan;
            if (p.scanStep >= 24) {
                p.scanStep = 0;
                p.nextScan = now_ + 1200;
                return;
            }
            for (unsigned burst = 0; burst < 4 && p.scanStep < 24; ++burst, ++p.scanStep) {
                sendScanProbe(p, 1 + int(p.scanStep));
            }
            p.nextScan = now_ + 30;
        }
    }
    // === Peer Liveness, Keepalives & Candidate Probing ===

    void resetPeerPunch(Peer& p, bool closeAdopted) noexcept {
        if (closeAdopted) {
            closePeerAdopted(p);
            p.punchKind = PunchKind::None;
        }
        p.since = p.punchSince = now_;
        p.nextProbe = p.nextScan = 0;
        p.scanStep = 0;
        p.arrayAttempts = 0;
        p.nextArrayAt = p.lastRefreshRetryAt = 0;
        p.refreshWanted = false;
        p.refreshGen = 0;
        p.attemptTxProbes = p.attemptRxProbes = p.attemptRxAcks = 0;
    }
    void probe(Peer& p) noexcept {
        const uint64_t livenessTimeoutMs = inMatch_ ? 7000u : 3000u;
        if (p.established && now_ >= p.lastRx && now_ - p.lastRx >= livenessTimeoutMs) {
            p.established = false;
            // In-match 8s watchdog outlives the 7s liveness check; keep an adopted socket
            // alive during a match so transient stalls can re-confirm on the same mapping.
            resetPeerPunch(p, !inMatch_);
        }
        const uint64_t keepaliveIntervalMs = inMatch_ ? 2000u : 4000u;
        if (p.established && now_ >= p.keepalive) {
            sendOn(p.selectedSock, p, p.selected, Kind::Keepalive, nullptr, 0);
            p.keepalive = now_ + keepaliveIntervalMs;
        }
        if (natKind_ == NatKind::SymmetricSeq && !p.established && !inMatch_) {
            // Flush any freshly updated Offer to Steam before sending WAN probes or launching
            // a 40-socket array (applies to both initial connect and stall recovery).
            if (dirty_) {
                return;
            }
            // Wait briefly (<450ms) for an in-flight ephemeral STUN refresh before sending
            // probes or launching a punch array.
            const bool awaitingRefresh =
                (refreshSock_ != INVALID_SOCKET && now_ < refreshStartedAt_ + 450) ||
                (stunRefreshPending_ && now_ < p.punchSince + 450);
            if ((!p.attemptTxProbes || p.refreshWanted) && awaitingRefresh) {
                return;
            }
            // Auto-recover if current-attempt probes received zero replies (pre-timeout at
            // 2.2s, and periodically every 4s in lobby if PureP2P timed out on a transient miss).
            if (p.hasRemoteReachable && !p.attemptRxProbes && !p.attemptRxAcks &&
                now_ >= p.punchSince + 2200 &&
                (!p.lastRefreshRetryAt || now_ >= p.lastRefreshRetryAt + 4000)) {
                p.lastRefreshRetryAt = now_;
                p.refreshWanted = true;
                p.refreshGen = 0;
                stunRefreshPending_ = true;
            }
        }
        // Don't let the peer's NAT type cause extra WAN allocations before
        // the local mapping has been compared on two distinct destinations.
        const bool measuring = stepActive_ ||
                               (mapped_ && !natChecked_ && now_ < stunMappedAt_ + 1500);
        if (!measuring) {
            scan(p);
        }
        if (now_ < p.nextProbe) {
            return;
        }
        const bool settled = p.established && now_ >= p.establishedAt &&
                             now_ - p.establishedAt >= 800;
        // An idle peer needs a round trip before the health deadline, even
        // though independent NAT keepalives are spaced apart.
        const bool health = !settled || (now_ >= p.lastRx && now_ - p.lastRx >= 1200);
        const bool upgrade = !inMatch_ && settled && now_ >= p.nextUpgrade;
        if (!health && !upgrade) {
            return;
        }
        if (upgrade) {
            p.nextUpgrade = now_ + 2000;
        }
        const bool fast = (now_ >= p.punchSince && now_ - p.punchSince < 3500) ||
                          now_ < p.burstUntil;
        const unsigned cadence = settled ? (health ? 800 : 100) : (fast ? 100 : 1500);
        p.nextProbe = now_ + cadence;
        auto& round = p.rounds[p.roundCursor++ % 32];
        round = {now_, 0};
        for (uint8_t i = 0; i < kCandidateSlots; ++i) {
            const auto& dst = p.candidates[i];
            if (!dst.port || !sameLanSubnet(dst)) {
                continue;
            }
            // A probe between the two STUN samples consumes a sequential mapping and
            // pins this peer to an older port than the one we subsequently advertise.
            if (measuring && !p.established && isIpv4Wan(dst)) {
                continue;
            }
            const bool isSelected = p.established && udp::same(dst, p.selected);
            if (!settled || (health && isSelected) ||
                (upgrade && dst.routeKind < p.selected.routeKind)) {
                const udp::Probe payload{now_, i};
                const PathSock sock = isSelected ? p.selectedSock : p.candSock[i];
                if (sendOn(sock, p, dst, Kind::Probe, &payload, sizeof(payload))) {
                    round.sent |= uint16_t(1u << i);
                    ++p.txProbes;
                    ++p.attemptTxProbes;
                }
            }
        }
    }
public:
    // === Public Lifecycle, Offers, Queries & Frame Pump API ===

    struct PeerState {
        bool known{};
        TransportPolicy policy{TransportPolicy::Smart};
        LinkRoute route{LinkRoute::Unknown};
    };

    DirectUdp() noexcept {
        std::fill(std::begin(punchSocks_), std::end(punchSocks_), INVALID_SOCKET);
    }
    ~DirectUdp() {
        close();
        // Process teardown without shutdown(). Never wait under the loader lock.
        if (worker_.joinable()) {
            worker_.detach();
        }
    }
    bool draining() noexcept {
        if (socket_ != INVALID_SOCKET || !discovery_) {
            return false;
        }
        if (worker_.joinable()) {
            // A done flag can precede thread-local destructors. Wait for actual exit.
            if (WaitForSingleObject(worker_.native_handle(), 0) != WAIT_OBJECT_0) {
                return true;
            }
            worker_.join();
        }
        discovery_.reset();
        return false;
    }
    bool open(Id lobby, Id self, uint64_t epoch, TransportPolicy policy) noexcept {
        close();
        if (draining()) {
            return false;
        }
        context_ = {lobby, 0, self, epoch, {}};
        policy_ = policy;
        if (policy == TransportPolicy::SteamOnly) {
            return true;
        }
        try {
            discovery_ = std::make_shared<udp::Discovery>();
        } catch (const std::bad_alloc&) {
            return false;
        }
        if (!discovery_->startup() || (!bindSocket(AF_INET6) && !bindSocket(AF_INET))) {
            close();
            return false;
        }
#ifdef MBAACC_NETPLAY_TEST
        if (loopbackOnly_) {
            return true;
        }
#endif
        if (discovery_->prepare()) {
            try {
                worker_ = std::thread(&udp::Discovery::run, discovery_, port_, dual_);
            } catch (const std::exception&) {
                // Peer-reflexive discovery is still available without a worker.
            }
        }
        if (!worker_.joinable()) {
            discoveryDone_ = true;
        }
        return true;
    }
    void close() noexcept {
        if (discovery_) {
            discovery_->requestStop();
        }
        closeStepSocks();
        closeRefreshSock(false);
        closePunchArray();
        for (auto& p : peers_) {
            closePeerAdopted(p);
            p = {};
        }
        if (socket_ != INVALID_SOCKET) {
            closesocket(socket_);
            socket_ = INVALID_SOCKET;
        }
        if (wanSocket_ != INVALID_SOCKET) {
            closesocket(wanSocket_);
            wanSocket_ = INVALID_SOCKET;
        }
        draining();
        context_ = {};
        dual_ = wanSocketTried_ = tunBypass_ = false;
        mapped_ = natChecked_ = stunSecondaryTriedBackup_ = discoveryDone_ = dirty_ = inMatch_ = false;
        stepActive_ = stepVerified_ = stepRetried_ = false;
        natKind_ = stage2Nat_ = NatKind::Unknown;
        natStride_ = stage2Stride_ = 0;
        stunOkCount_ = fakeIpFiltered_ = 0;
        stunPrimaryIdx_ = stunRefreshCursor_ = secondaryCursor_ = classificationMisses_ = 0;
        retryClassificationAt_ = 0;
        stunMappedAt_ = stunLastOkAt_ = stunKeepaliveNext_ = stunRetryAt_ = 0;
        stunRefreshPending_ = false;
        stunMapped1_ = lastStunWan_ = {};
        now_ = pendingFrom_ = lastPolledFrom_ = 0;
        pendingActive_ = lastPolledActive_ = false;
        port_ = 0;
        budget_ = recvCursor_ = punchCursor_ = 0;
        refreshGen_ = 0;
        localNet_ = {};
        local_ = {};
        stunSecondary_ = stunKeepalive_ = {};
        for (auto& s : stun_) {
            s = {};
        }
    }
    void setInMatch(bool active) noexcept {
        if (inMatch_ == active) {
            return;
        }
        inMatch_ = active;
        if (active) {
            // Do not lose a valid two-server classification on a fast match start.
            if (stepActive_) {
                publishNatResult(stage2Nat_, stage2Stride_, lastStunWan_, false);
            }
            closeStepSocks();
            closeRefreshSock(true);
            closePunchArray();
            for (auto& p : peers_) {
                if (p.id && p.established && p.keepalive > now_ + 2000u) {
                    p.keepalive = now_ + 2000u;
                }
            }
        } else {
            // Returning to lobby: reset any peer whose direct path dropped during the
            // match so stale adopted sockets and counters cannot block fresh lobby recovery.
            for (auto& p : peers_) {
                if (p.id && !p.established) {
                    resetPeerPunch(p, true);
                }
            }
        }
    }
    void forget(Id id) noexcept {
        if (punchOwner_ == id) {
            closePunchArray();
        }
        if (auto* p = find(id)) {
            closePeerAdopted(*p);
            *p = {};
        }
        if (pendingFrom_ == id) {
            pendingFrom_ = 0;
            pendingActive_ = false;
        }
        if (lastPolledFrom_ == id) {
            lastPolledFrom_ = 0;
            lastPolledActive_ = false;
        }
    }
    void track(Id id, uint64_t now) noexcept {
        if (!id || id == context_.self) {
            return;
        }
        Peer* p = nullptr;
        for (auto& slot : peers_) {
            if (slot.id == id) {
                return;
            }
            if (!slot.id && !p) {
                p = &slot;
            }
        }
        if (p) {
            p->id = id;
            p->since = p->punchSince = now;
            if (socket_ == INVALID_SOCKET) {
                return;
            }
            if (retryClassificationAt_) {
                retryClassificationAt_ = now;
                classificationMisses_ = 0;
            }
            const uint64_t staleMs = natKind_ == NatKind::SymmetricSeq ? 1000u : 3000u;
            if (mapped_ && now >= stunLastOkAt_ + staleMs) {
                stunRefreshPending_ = true;
            }
            // Never advertise any endpoint or accept UDP for this peer if RNG fails.
            for (int attempt = 0; attempt < 4; ++attempt) {
                uint64_t token{};
                if (!udp::random(&token, sizeof(token))) {
                    break;
                }
                const auto used = [token](const Peer& other) { return other.localToken == token; };
                if (token && std::none_of(std::begin(peers_), std::end(peers_), used)) {
                    p->localToken = token;
                    break;
                }
            }
        }
    }
    wire::DirectOffer offer(Id id) noexcept {
        auto msg = wire::make<wire::DirectOffer>(context_);
        msg.policy = uint8_t(policy_);
        const auto* p = find(id);
        if (p && p->localToken) {
            msg.flags = wire::packNatFlags(natKind_, natStride_);
            msg.udpToken = p->localToken;
            msg.count = local_.count;
            std::memcpy(msg.endpoints, local_.list, sizeof(msg.endpoints));
        }
        return msg;
    }
    bool takeOfferDirty() noexcept {
        return std::exchange(dirty_, false);
    }
    // Only called after Steam peer verification and MCN1 validation. A later
    // offer can extend the candidate list without tearing down a live path.
    void onOffer(Id id, const wire::DirectOffer& msg) noexcept {
        auto* p = find(id);
        if (!p) {
            track(id, now_);
            p = find(id);
            if (!p) {
                return;
            }
        }
        if (p->known && (p->policy != TransportPolicy(msg.policy) ||
                         (p->localToken && p->remoteToken != msg.udpToken))) {
            // Only a new verified Steam session rotates the local token.
            // Rotating it for each remote change would cause an offer loop.
            const auto localToken = p->localToken;
            forget(id);
            p->id = id;
            p->localToken = localToken;
            p->since = p->punchSince = now_;
        }
        const bool wasKnown = p->known;
        p->known = true;
        p->policy = TransportPolicy(msg.policy);
        const auto nextNat = wire::offerNatKind(msg.flags);
        const auto nextStride = int8_t(wire::offerNatStride(msg.flags));
        const bool natChanged = p->remoteNat != nextNat || p->remoteStride != nextStride;
        p->remoteNat = nextNat;
        p->remoteStride = nextStride;
        if (!p->localToken || !msg.udpToken || p->policy == TransportPolicy::SteamOnly) {
            return;
        }
        Endpoint nextCands[8]{};
        Endpoint wanCand{};
        bool reachable = false;
        const unsigned count = (std::min)(unsigned(msg.count), 8u);
        for (unsigned i = 0; i < count; ++i) {
            auto e = msg.endpoints[i];
            const auto route = routeOf(e);
            if (isUdpRoute(route) && (dual_ || e.family == 4)) {
                e.routeKind = uint8_t(route);
                nextCands[i] = e;
                if (route == LinkRoute::UdpWan && e.family == 4 && !wanCand.port) {
                    wanCand = e;
                }
                if (route >= LinkRoute::UdpVlan) {
                    reachable = true;
                }
            }
        }
        // Ignore duplicate offers with identical policy, token, NAT metadata and
        // candidate list so in-flight Probe rounds are never spuriously wiped.
        if (wasKnown && !natChanged &&
            !std::memcmp(p->candidates, nextCands, sizeof(nextCands))) {
            return;
        }
        p->remoteToken = msg.udpToken;
        // Offers can reorder slots. A reply must never confirm a replacement address.
        for (auto& round : p->rounds) {
            round = {};
        }
        for (unsigned i = 0; i < 8; ++i) {
            p->candidates[i] = nextCands[i];
            p->candSock[i] = (p->adoptedSocket != INVALID_SOCKET && !p->established &&
                              isIpv4Wan(nextCands[i]))
                                 ? PathSock::Adopted
                                 : PathSock::Main;
            if (nextCands[i].port) {
                // A probe can beat the reliable offer for the same endpoint.
                // Keep one copy and adopt the advertised adapter classification.
                for (unsigned j = 8; j < kCandidateSlots; ++j) {
                    if (p->candidates[j].port && udp::same(nextCands[i], p->candidates[j])) {
                        p->candSock[i] = p->candSock[j];
                        p->candidates[j] = {};
                        p->candSock[j] = PathSock::Main;
                    }
                }
                if (p->established && udp::same(nextCands[i], p->selected)) {
                    p->selected = nextCands[i];
                }
            }
        }
        if (reachable && !p->hasRemoteReachable) {
            p->hasRemoteReachable = true;
            if (now_ >= p->since && now_ - p->since < 2500) {
                p->punchSince = now_;
            }
        }
        if (natChanged || !udp::same(p->scanBase, wanCand)) {
            p->scanBase = wanCand;
            p->scanStep = 0;
            p->nextScan = 0;
            p->burstUntil = now_ + 2000;
            const bool hadArray = (punchOwner_ == p->id);
            if (hadArray) {
                closePunchArray();
            }
            bool otherSymWaiting = false;
            if (natKind_ == NatKind::SymmetricSeq) {
                for (const auto& other : peers_) {
                    if (other.id != p->id && canRunSymArray(other)) {
                        otherSymWaiting = true;
                        break;
                    }
                }
            }
            // Do not reset scheduling quota back to 0 while another SymmetricSeq peer awaits
            // its punch turn; let the round-robin cursor serve the next peer first.
            p->arrayAttempts = otherSymWaiting ? (std::min)(p->arrayAttempts, uint8_t(1)) : 0;
            p->nextArrayAt = (hadArray && otherSymWaiting) ? (now_ + 200) : 0;
        }
        if (p->established) {
            p->learn(p->selected, p->selectedSock);
        }
        p->nextProbe = p->nextUpgrade = 0;
    }
    PeerState peerState(Id id) const noexcept {
        const auto* p = find(id);
        if (!p) {
            return {};
        }
        return {p->known, p->policy,
                p->established ? LinkRoute(p->selected.routeKind) : LinkRoute::Unknown};
    }
    bool peerPolicyKnown(Id id) noexcept {
        auto* p = find(id);
        return p && p->known;
    }
    TransportPolicy peerPolicy(Id id) noexcept {
        auto* p = find(id);
        return p ? p->policy : TransportPolicy::Smart;
    }
    LinkRoute route(Id id) noexcept {
        auto* p = find(id);
        return p && p->established ? LinkRoute(p->selected.routeKind) : LinkRoute::Unknown;
    }
    bool ready(Id id) noexcept {
        return isUdpRoute(route(id));
    }
    bool failed(Id id) noexcept {
        auto* p = find(id);
        return p && !p->established && now_ >= p->punchSince + 5000;
    }
    bool diag(Id id, DirectDiag& out) const noexcept {
        const auto* p = find(id);
        if (!p) {
            return false;
        }
        out = {};
        out.localNat = uint8_t(natKind_);
        out.localStride = natStride_;
        out.remoteNat = uint8_t(p->remoteNat);
        out.remoteStride = p->remoteStride;
        out.tunBypass = tunBypass_;
        out.established = p->established;
        out.natChecked = natChecked_ && !retryClassificationAt_;
        out.stepVerified = stepVerified_;
        out.adopted = p->established && p->selectedSock == PathSock::Adopted;
        out.punchMode = uint8_t(p->punchKind);
        out.route = p->established ? LinkRoute(p->selected.routeKind) : LinkRoute::Unknown;
        out.stunOk = stunOkCount_;
        out.fakeIpFiltered = fakeIpFiltered_;
        out.localCount = local_.count;
        for (const auto& c : p->candidates) {
            if (c.port) {
                ++out.remoteCount;
            }
        }
        out.txProbes = p->txProbes;
        out.txScans = p->txScans;
        out.rxProbes = p->rxProbes;
        out.rxAcks = p->rxAcks;
        return true;
    }
    void receivedData(Id id) noexcept {
        if (auto* p = find(id); p && p->established && lastPolledFrom_ == id && lastPolledActive_) {
            p->lastRx = now_;
        }
    }
    bool sendData(Id id, const void* data, size_t n) noexcept {
        auto* p = find(id);
        return p && p->established &&
               sendOn(p->selectedSock, *p, p->selected, Kind::Data, data, n);
    }
    bool hasPendingData() const noexcept {
        return pendingFrom_ != 0;
    }
    void receiveNow(uint64_t now, bool resetBudget = true) noexcept {
        now_ = now;
        if (socket_ == INVALID_SOCKET) {
            draining();
            return;
        }
        if (resetBudget) {
            budget_ = 64;
        }
        receive();
    }
    void advance(uint64_t now) noexcept {
        now_ = now;
        if (socket_ == INVALID_SOCKET) {
            draining();
            return;
        }
        if (!discoveryDone_) {
            dirty_ |= discovery_->collect(local_, stun_, localNet_, discoveryDone_, fakeIpFiltered_);
        }
        if (localNet_.ready && localNet_.proxyTun && localNet_.physIfIndex && !wanSocketTried_) {
            wanSocketTried_ = true;
#ifdef MBAACC_NETPLAY_TEST
            if (!loopbackOnly_)
#endif
            {
                openWanSocket(localNet_.physIfIndex, localNet_.physIp);
            }
        }
        tickStun();
        for (auto& p : peers_) {
            if (p.remoteToken) {
                probe(p);
            }
        }
    }
    void tick(uint64_t now) noexcept {
        receiveNow(now);
        advance(now);
    }
    bool pollData(Id& from, wire::Packet& packet) noexcept {
        receive();
        if (!pendingFrom_) {
            return false;
        }
        from = std::exchange(pendingFrom_, 0);
        lastPolledFrom_ = from;
        lastPolledActive_ = std::exchange(pendingActive_, false);
        packet.bytes = pending_.bytes;
        std::memcpy(packet.data, pending_.data, pending_.bytes);
        return true;
    }
#ifdef MBAACC_NETPLAY_TEST
    // === Unit-Test Hooks ===

    void disableStun() noexcept {
        loopbackOnly_ = true;
    }
    bool addTestCandidate(LinkRoute route, uint8_t alias = 1) noexcept {
        if (!loopbackOnly_ || socket_ == INVALID_SOCKET || (!dual_ && route == LinkRoute::UdpIpv6)) {
            return false;
        }
        Endpoint e{4, uint8_t(route), port_, {127, 0, 0, alias}};
        if (route == LinkRoute::UdpIpv6) {
            e = {6, uint8_t(route), port_, {}};
            e.addr[15] = 1;
        }
        const bool added = local_.add(e);
        dirty_ |= added;
        return added;
    }
    void dropTestTraffic(bool drop) noexcept {
        dropTestTraffic_ = drop;
    }
    void testStun(uint16_t port) noexcept {
        stun_[0].server = {4, uint8_t(LinkRoute::UdpWan), port, {127, 0, 0, 1}};
    }
    void testStunPair(uint16_t port1, uint16_t port2, bool stepMeasure = false) noexcept {
        testStunPair_ = true;
        testStepMeasure_ = stepMeasure;
        stun_[0].server = {4, uint8_t(LinkRoute::UdpWan), port1, {127, 0, 0, 1}};
        stun_[1].server = {4, uint8_t(LinkRoute::UdpWan), port2, {127, 0, 0, 1}};
    }
    void setTestNat(NatKind kind, int stride, Endpoint wanEp, uint64_t lastOkAt = 0) noexcept {
        natKind_ = kind;
        natStride_ = int8_t(stride);
        mapped_ = natChecked_ = true;
        stunLastOkAt_ = lastOkAt;
        wanEp.routeKind = uint8_t(LinkRoute::UdpWan);
        local_.replace(lastStunWan_, wanEp, true);
        lastStunWan_ = wanEp;
        dirty_ = true;
    }
    void enableTestSymRefresh() noexcept {
        testSymRefresh_ = true;
    }
    uint16_t localPort() const noexcept {
        return port_;
    }
    bool usingWinsock() const noexcept {
        return discovery_ != nullptr;
    }
    unsigned reflexiveCount(Id id) noexcept {
        auto* p = find(id);
        return unsigned(std::count_if(p->candidates + 8, p->candidates + kCandidateSlots,
                                      [](const Endpoint& e) { return e.port != 0; }));
    }
#endif
};
} // namespace netplay::transport
