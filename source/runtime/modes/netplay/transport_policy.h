#pragma once
// Transport policy selection, active route classification, and Direct UDP diagnostics.
#include <cstdint>

namespace netplay::transport {
enum class TransportPolicy : uint8_t { Smart = 0, PureP2P = 1, SteamOnly = 2 };
enum class LinkRoute : uint8_t {
    Unknown = 0, SteamRelay = 1, SteamDirect = 2, UdpLan = 3, UdpVlan = 4, UdpIpv6 = 5, UdpWan = 6
};
constexpr bool isUdpRoute(LinkRoute route) noexcept {
    return route >= LinkRoute::UdpLan && route <= LinkRoute::UdpWan;
}
constexpr const char* routeName(LinkRoute route) noexcept {
    constexpr const char* names[]{"unknown", "steam_relay", "steam_direct", "udp_ipv4_lan",
                                  "udp_ipv4_vlan", "udp_ipv6", "udp_ipv4_wan"};
    return names[route <= LinkRoute::UdpWan ? unsigned(route) : 0];
}
constexpr const char* policyName(TransportPolicy policy) noexcept {
    return policy == TransportPolicy::SteamOnly ? "steam_only"
         : policy == TransportPolicy::PureP2P   ? "pure_p2p"
                                                : "smart";
}
constexpr const char* natName(uint8_t natKind) noexcept {
    constexpr const char* names[]{"unknown", "cone", "sym_seq", "sym_rand"};
    return names[natKind < 4 ? natKind : 0];
}
constexpr const char* punchModeName(uint8_t mode) noexcept {
    constexpr const char* names[]{"direct", "cone_scan", "sym_array", "birthday"};
    return names[mode < 4 ? mode : 0];
}
struct DirectDiag {
    uint8_t localNat{};
    int8_t localStride{};
    uint8_t remoteNat{};
    int8_t remoteStride{};
    bool tunBypass{};
    bool established{};
    bool natChecked{};
    bool stepVerified{};
    bool adopted{};
    uint8_t punchMode{};
    LinkRoute route{};
    uint8_t stunOk{};
    uint8_t fakeIpFiltered{};
    uint8_t localCount{};
    uint8_t remoteCount{};
    uint32_t txProbes{};
    uint32_t txScans{};
    uint32_t rxProbes{};
    uint32_t rxAcks{};
};
} // namespace netplay::transport
