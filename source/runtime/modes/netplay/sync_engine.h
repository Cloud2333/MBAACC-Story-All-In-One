#pragma once
// Core netplay sync types, ack window, InputPacket little-endian wire codec, and RTT delay estimator.

#include "input_codec.h"
#include <cstddef>

namespace netplay::rollback {
inline constexpr std::uint8_t kAutoDelay = 0xff;
constexpr std::uint8_t lowDelay(unsigned ms) noexcept {
    return ms < 30 ? 0 : ms <= 80 ? 1 : ms <= 140 ? 2 : ms <= 210 ? 3 : 4;
}
} // namespace netplay::rollback

namespace netplay::sync {

using Frame = std::uint32_t;
using Millis = std::uint64_t;
inline constexpr Frame kNoFrame = 0xffffffffu;
inline constexpr Frame kFrameLimit = 0x7fffff00u; // retire the session before index wrap
inline constexpr unsigned kHistory = 256;
inline constexpr unsigned kWindow = 10;
inline constexpr unsigned kDigestInterval = 30;
inline constexpr Millis kDisconnectMs = 8000;
inline constexpr Millis kWaitingMs = 100;
static_assert((kHistory & (kHistory - 1)) == 0);

struct AckWindow {
    Frame frame; // newest received, implicit. Bit i acknowledges frame - 1 - i.
    std::uint32_t mask;

    void record(Frame f) noexcept {
        if (f == kNoFrame) {
            return;
        }
        if (frame == kNoFrame) {
            frame = f;
            mask = 0;
            return;
        }
        if (f > frame) {
            const auto shift = f - frame;
            mask = shift < 32 ? mask << shift : 0;
            if (shift <= 32) {
                mask |= 1u << (shift - 1);
            }
            frame = f;
        } else if (f < frame && frame - f <= 32) {
            mask |= 1u << (frame - f - 1);
        }
    }
};

// --- Core InputPacket Wire Codec ---

// One addressed payload per remote human. The outer transport establishes
// the sender identity, room membership and match nonce. Do not memcpy this POD.
struct InputPacket {
    std::uint32_t matchId, sequence;
    std::uint8_t sender, recipient, humanMask, delay;
    Frame simulationFrame, newestFrame;
    Frame ackFrame;
    std::uint32_t ackMask32;
    Frame digestFrame, digestAckFrame;
    std::uint64_t digest;
    Frame repairFrame;
    CanonicalInput repair;
    CanonicalInput inputs[kWindow]; // oldest first, count derived from newestFrame
};
static_assert(std::is_standard_layout_v<InputPacket> && std::is_trivial_v<InputPacket>);

constexpr unsigned inputCount(Frame newest) noexcept {
    return newest < kWindow ? newest + 1 : kWindow;
}
constexpr bool validMask(unsigned mask) noexcept {
    return mask < 16 && mask != 0;
}
constexpr bool digestIndex(Frame f) noexcept {
    return f == kNoFrame || (f < kFrameLimit && f % kDigestInterval == 0);
}

// During a confirmed-only section a waiting peer can already sample the next
// controls. The simulation cursor and negotiated delay remain unchanged.
inline constexpr Frame kConfirmedLookahead = 2;
constexpr bool validInputWindow(Frame tick, unsigned delay, Frame newest) noexcept {
    const auto lead = delay > kConfirmedLookahead ? delay : kConfirmedLookahead;
    return tick < kFrameLimit && delay <= 4 && newest < kFrameLimit + 4 &&
           newest + 1 >= tick + delay && newest <= tick + lead;
}

inline bool validPacket(const InputPacket& p) noexcept {
    if (!p.matchId || !p.sequence || !validMask(p.humanMask) || p.delay > 4 ||
        p.sender == p.recipient || !(p.humanMask & seatBit(p.sender)) ||
        !(p.humanMask & seatBit(p.recipient)) ||
        !validInputWindow(p.simulationFrame, p.delay, p.newestFrame)) {
        return false;
    }
    if (p.ackFrame == kNoFrame
            ? p.ackMask32 != 0
            : p.ackFrame >= kFrameLimit + 4 || (p.ackFrame < 32 && (p.ackMask32 >> p.ackFrame))) {
        return false;
    }
    if (!digestIndex(p.digestFrame) || !digestIndex(p.digestAckFrame) ||
        (p.digestFrame == kNoFrame ? p.digest != 0 : p.digestFrame >= p.simulationFrame)) {
        return false;
    }
    const unsigned count = inputCount(p.newestFrame);
    if (p.repairFrame == kNoFrame
            ? p.repair.bits != 0
            : p.repairFrame >= p.newestFrame + 1 - count || !validInput(p.repair)) {
        return false;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (!validInput(p.inputs[i])) {
            return false;
        }
    }
    return true;
}

inline constexpr std::size_t kPacketHeaderBytes = 52;
inline constexpr std::size_t kMaxPacketBytes = kPacketHeaderBytes + 4 * kWindow;

// All integers are little-endian. No bitfields, unaligned loads or host ABI.
inline std::size_t encodePacket(const InputPacket& p, std::uint8_t* dst,
                                std::size_t capacity) noexcept {
    if (!dst || !validPacket(p)) {
        return 0;
    }
    const unsigned count = inputCount(p.newestFrame);
    const auto size = kPacketHeaderBytes + count * 4;
    if (capacity < size) {
        return 0;
    }
    detail::put32(dst, p.matchId);
    detail::put32(dst + 4, p.sequence);
    dst[8] = p.sender;
    dst[9] = p.recipient;
    dst[10] = p.humanMask;
    dst[11] = p.delay;
    detail::put32(dst + 12, p.simulationFrame);
    detail::put32(dst + 16, p.newestFrame);
    detail::put32(dst + 20, p.ackFrame);
    detail::put32(dst + 24, p.ackMask32);
    detail::put32(dst + 28, p.digestFrame);
    detail::put32(dst + 32, p.digestAckFrame);
    detail::put32(dst + 36, static_cast<std::uint32_t>(p.digest));
    detail::put32(dst + 40, static_cast<std::uint32_t>(p.digest >> 32));
    detail::put32(dst + 44, p.repairFrame);
    detail::put32(dst + 48, p.repair.bits);
    for (unsigned i = 0; i < count; ++i) {
        detail::put32(dst + kPacketHeaderBytes + i * 4, p.inputs[i].bits);
    }
    return size;
}

inline bool decodePacket(const std::uint8_t* src, std::size_t size, InputPacket& out) noexcept {
    if (!src || size < kPacketHeaderBytes || size > kMaxPacketBytes) {
        return false;
    }
    InputPacket p{};
    p.matchId = detail::get32(src);
    p.sequence = detail::get32(src + 4);
    p.sender = src[8];
    p.recipient = src[9];
    p.humanMask = src[10];
    p.delay = src[11];
    p.simulationFrame = detail::get32(src + 12);
    p.newestFrame = detail::get32(src + 16);
    const unsigned count = inputCount(p.newestFrame);
    if (size != kPacketHeaderBytes + count * 4) {
        return false;
    }
    p.ackFrame = detail::get32(src + 20);
    p.ackMask32 = detail::get32(src + 24);
    p.digestFrame = detail::get32(src + 28);
    p.digestAckFrame = detail::get32(src + 32);
    p.digest = detail::get32(src + 36) | (std::uint64_t(detail::get32(src + 40)) << 32);
    p.repairFrame = detail::get32(src + 44);
    p.repair.bits = detail::get32(src + 48);
    for (unsigned i = 0; i < count; ++i) {
        p.inputs[i].bits = detail::get32(src + kPacketHeaderBytes + i * 4);
    }
    if (!validPacket(p)) {
        return false;
    }
    out = p;
    return true;
}

// --- RTT Delay Estimator & Peer Sync Status ---

// RTT and advantage affect scheduling only. Agree on one delay for all
// participants before reset, then keep it constant throughout the match.
struct DelayEstimator {
    std::uint32_t rttQ8[4]{}, jitterQ8[4]{};
    std::uint8_t sampledMask{};

    void observe(unsigned peer, unsigned rttMs) noexcept {
        if (peer >= 4) {
            return;
        }
        const auto sample = (rttMs > 8000 ? 8000u : rttMs) * 256u;
        auto& avg = rttQ8[peer];
        const auto bit = seatBit(peer);
        if (sampledMask & bit) {
            const auto delta = avg > sample ? avg - sample : sample - avg;
            jitterQ8[peer] = (7u * jitterQ8[peer] + delta + 4) / 8;
            avg = (7u * avg + sample + 4) / 8;
        } else {
            avg = sample;
            sampledMask |= bit;
        }
    }

    unsigned autoDelay(std::uint8_t peers = 15) const noexcept {
        std::uint32_t slowest = 0;
        for (unsigned i = 0; i < 4; ++i) {
            if (peers & seatBit(i)) {
                const auto margin = jitterQ8[i] > 25600 ? 25600u : jitterQ8[i];
                const auto total = rttQ8[i] + margin;
                if (total > slowest) {
                    slowest = total;
                }
            }
        }
        constexpr unsigned unit = 33334u * 256;
        const auto frames = (slowest * 1000u + unit - 1) / unit;
        return frames < 1 ? 1 : frames > 6 ? 6 : frames;
    }
};

// Only received or locally submitted inputs enter this ring. Predictions
// are kept separately in the driver's per-frame simulation records.
struct FrameEntry {
    Frame frame{kNoFrame};
    CanonicalInput input{};
};

struct DesyncReport {
    Frame frame{kNoFrame};
    std::uint64_t localDigest{}, remoteDigest{};
    std::uint8_t peerSeat{};
};

enum class StopReason { None, Disconnected, Stalled, Desync, FrameLimit };
struct PeerStatus {
    Millis lastHeardMs{}, stallMs{};
    bool waiting{};
    Frame simulationFrame{};
    AckWindow received{kNoFrame, 0}, acknowledged{kNoFrame, 0};
    Frame verifiedDigest{kNoFrame};
};

struct SyncConfig {
    std::uint32_t matchId;
    std::uint8_t localSeat, humanMask, delay;
};

} // namespace netplay::sync
