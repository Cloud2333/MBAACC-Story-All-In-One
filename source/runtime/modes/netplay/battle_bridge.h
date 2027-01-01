#pragma once
// Main-thread adapter for a committed private match. This header owns no hooks,
// devices, network objects, stock replay vectors or game pointers other than a
// borrowed image view. Keep the owner alive through native scene teardown.
#include "state_hash.h"
#include "../tag/state.h"
#include <algorithm>
#include <cstring>
#include <initializer_list>

namespace netplay::rollback {
struct History;
}
namespace netplay::bridge {
using mbaa::MutableImage;

// --- Match Setup, Input & Host Contracts ---
enum class Mode : Word { Duel = 1, Tag = 0x101, Team = 0x200 };
struct Pick {
    Byte cid, moon, color;
};
struct Intro {
    std::uint16_t id[2];
    Word subSeed;
};
struct MatchSetup {
    Hash matchSeed64;
    Mode mode;
    Word firstFrame;
    Byte humanMask, rounds, timerSpeed, stageId, damageLevel, stageAnimation;
    Byte difficulty, suddenDeath, allowBoss, allowEclipse;
    Pick seats[4]; // Duel/Tag A0,A1,B0,B1. Team uses physical slots A0,B0,A1,B1.
    Intro intro;
    Byte tagCpuMask; // Tag only. A vacant non-CPU seat shares its teammate's input.
    Byte bossRaid;   // Team only. 2v1 Giant Boss raid with 2x Boss HP and empty slot 3.
};
struct SeatInput {
    Byte direction; // native low nibble
    Byte held;      // A..E and native A+B shortcut only
    Byte virtualF;  // never put F in the native shortcut bit
    Byte start;     // consumed by the room, never delivered to native pause
    Byte menu;      // system accept/cancel only, no function keys
    Byte auxiliary, extra;
};
enum class SyncDecision : Byte { Wait, Advance, Disconnect, Abort };
struct ConfirmedInput {
    SyncDecision decision;
    Word frame;
    SeatInput seats[4];
};
enum class Gate : Byte { Stock, Wait, Advance, Exit };
enum class Exit : Byte { None, End, Abort, Disconnect, Isolation, InvalidFrame, SetupFailed };
enum class Present : Byte { Native, Capture, Hold };
struct PortMap {
    std::int8_t slotPort[4];
};
// Local diagnostics only. Sample the native outputs after 0C5600, including
// the actual TEAM port map, independently of the agreed input assignments.
struct SlotSample {
    std::int8_t port[4]{-1, -1, -1, -1};
    Byte cpu[4]{}, direction[4]{};
    Word buttons[4]{};
};
struct Host {
    void* context;
    // Pure, fail-closed check: negotiated content, intro pair, stage and exclusive
    // ownership. Bind/unbind own only extension sessions, not PE field backups.
    bool (*authorized)(void*, const MatchSetup&) noexcept;
    bool (*bind)(void*, const MatchSetup&, const PortMap&) noexcept;
    void (*unbind)(void*, Exit) noexcept;
};
static_assert(std::is_trivial_v<MatchSetup> && std::is_trivial_v<ConfirmedInput> &&
              std::is_trivial_v<Host> && std::is_standard_layout_v<PortMap>);

// --- Setup Validation & Port Mapping ---

constexpr Word seatForSlot(Mode mode, Word slot) noexcept {
    return mode == Mode::Team ? slot : (slot % 2) * 2 + slot / 2;
}
constexpr Word activeSlotCount(const MatchSetup& m) noexcept {
    return m.mode == Mode::Duel ? 2u : m.bossRaid ? 3u : 4u;
}
constexpr bool isBoss(Byte cid) noexcept {
    return tag::isGiantBossChar(cid);
}
constexpr bool validPick(const MatchSetup& match, Pick p) noexcept {
    if (p.color >= tag::kColorCount || (p.moon == tag::kEclipseRawMoon && !match.allowEclipse) ||
        !tag::isAllowedMoonForChar(p.cid, p.moon)) {
        return false;
    }
    if (isBoss(p.cid)) {
        return match.allowBoss && !p.color;
    }
    return tag::isRandomEligibleChar(p.cid) ||
           (match.mode == Mode::Duel && tag::isDisallowedDuoChar(p.cid));
}
constexpr bool validRaidBossSlotPick(Pick p) noexcept {
    if (p.color) {
        return false;
    }
    return (p.cid == 16 && p.moon == 9) || (p.cid == 27 && p.moon == 0) ||
           (p.cid == 32 && p.moon == 9);
}
constexpr bool validSlotPick(const MatchSetup& match, Word slot, Pick p) noexcept {
    if (match.bossRaid && slot == 1) {
        return validRaidBossSlotPick(p);
    }
    return validPick(match, p);
}
constexpr bool validSetup(const MatchSetup& m) noexcept {
    if (!m.rounds || m.rounds > 3 || m.timerSpeed > 4 || m.damageLevel > 4 || m.difficulty > 4 ||
        !m.stageId || m.stageId >= 99 || m.stageAnimation > 1 || m.suddenDeath > 1 ||
        m.allowBoss > 1 || m.allowEclipse > 1 || !m.humanMask || m.humanMask > 15 ||
        m.bossRaid > 1 || (m.bossRaid && m.mode != Mode::Team) ||
        ((m.intro.id[0] || m.intro.id[1]) && !m.intro.subSeed)) {
        return false;
    }
    if (m.mode != Mode::Tag && m.tagCpuMask) {
        return false;
    }
    switch (m.mode) {
    case Mode::Duel:
        if (m.humanMask != 5) {
            return false;
        }
        break;
    case Mode::Tag:
        if ((!m.tagCpuMask && (!(m.humanMask & 3) || !(m.humanMask & 12))) ||
            (m.tagCpuMask && (m.tagCpuMask & m.humanMask || (m.tagCpuMask | m.humanMask) != 15))) {
            return false;
        }
        break;
    case Mode::Team:
        if (m.bossRaid && ((m.humanMask & ~5u) || !(m.humanMask & 5u))) {
            return false;
        }
        break;
    default:
        return false;
    }
    const Word count = activeSlotCount(m);
    for (Word slot = 0; slot < count; ++slot) {
        const Pick p = m.seats[seatForSlot(m.mode, slot)];
        if (!validSlotPick(m, slot, p)) {
            return false;
        }
        if (!isBoss(p.cid)) {
            for (Word prev = 0; prev < slot; ++prev) {
                const Pick q = m.seats[seatForSlot(m.mode, prev)];
                if (p.cid == q.cid && p.color == q.color) {
                    return false;
                }
            }
        }
    }
    if (m.bossRaid) {
        const Pick unused = m.seats[seatForSlot(m.mode, 3)];
        if (unused.cid || unused.moon || unused.color) {
            return false;
        }
    }
    return true;
}
constexpr PortMap portsFor(const MatchSetup& m) noexcept {
    PortMap ports{{-1, -1, -1, -1}};
    if (m.mode == Mode::Team) {
        for (Word slot = 0; slot < 4; ++slot) {
            const Word seat = seatForSlot(m.mode, slot);
            if (m.humanMask & (1u << seat)) {
                ports.slotPort[slot] = static_cast<std::int8_t>(seat);
            }
        }
    } else if (m.mode == Mode::Tag) {
        for (Word slot = 0; slot < 4; ++slot) {
            ports.slotPort[slot] = m.tagCpuMask & (1u << seatForSlot(m.mode, slot))
                                       ? std::int8_t{-1}
                                       : static_cast<std::int8_t>(slot & 1);
        }
    } else {
        ports.slotPort[0] = 0;
        ports.slotPort[1] = 1;
    }
    return ports;
}

// --- Native RNG Seeding, Isolation & Host State Backup ---

namespace detail {
inline void put(Byte* p, Word value) noexcept {
    mbaa::store(p, 0, value);
}

// 079B00 uses 32-bit sub / jns, including signed absolute value of INT_MIN.
// Keep all operations in unsigned 32-bit arithmetic to reproduce x86 wrapping.
constexpr Word difference(Word a, Word b) noexcept {
    const Word d = a - b;
    return (d >> 31) ? d + 0x7FFFFFFFu : d;
}
inline void seedStream(Byte* destination, Word seed) noexcept {
    Word table[56]{};
    Word last = 0x09A4EC86u - ((seed >> 31) ? 0u - seed : seed);
    table[55] = last;
    Word next = 1;
    for (Word i = 1; i <= 54; ++i) {
        table[(21 * i) % 55] = next;
        const Word d = difference(last, next);
        last = next;
        next = d;
    }
    for (Word pass = 0; pass < 4; ++pass) {
        for (Word i = 1; i <= 55; ++i) {
            table[i] = difference(table[i], table[1 + (i + 30) % 55]);
        }
    }
    put(destination, 0);
    std::memcpy(destination + 8, table + 1, 55 * 4);
}
inline void seedMatch(Byte* base, Hash seed64) noexcept {
    // Private seed cursor. 08A508..08A53A consumes twelve consecutive seeds,
    // seeding stream 10 twice so its final state uses seed + 11.
    const Word seed = static_cast<Word>(seed64) ^ static_cast<Word>(seed64 >> 32);
    for (Word i = 0; i + 1 < streamCount; ++i) {
        seedStream(base + streams + streamStride * i, seed + i);
    }
    seedStream(base + streams + streamStride * (streamCount - 1), seed + streamCount);
    put(base + 0x1CA9BC, 0); // define last output before the first draw
    put(base + 0x1CA9C0, 0);
}

inline constexpr Word flags[] = {0x1CA98C, 0x3E9C50, 0x3E9C4C, 0xF1EDDC};
inline constexpr Word screen = mbaa::rva::menu::kScreen, pulse = 0x1C9C96, settings = 0x1BAF80;
inline constexpr Word animation = settings + 0x164, manager = 0x3D8428;
inline bool isolated(const Byte* base) noexcept {
    for (Word rva : flags) {
        if (readWord(base + rva)) {
            return false;
        }
    }
    return !readWord(base + 0x41EC58) && !readWord(base + 0xF1EE00) && !readWord(base + 0xF1EE04);
}
inline bool rootsMatch(const Byte* base) noexcept {
    const auto address = reinterpret_cast<std::uintptr_t>(base);
    return address + settings == readWord(base + 0x1BB170) &&
           address + manager == readWord(base + mbaa::rva::input::kManager);
}

// Narrow restoration whitelist. Unlike a generic host restore, even writing back
// the original value of a stock online flag is forbidden. No replay vector roots.
inline constexpr Field saved[] = {{animation, 4},
                                  {0x1BB6A1, 1},
                                  {0x1BB6A3, 1},
                                  {0x1BB7F1, 1},
                                  {0x1BC324, 4},
                                  {0x1BC35C, 8},
                                  {0x1BEF6C, 4},
                                  {0x1BEFFC, 4},
                                  {stats, 2 * statsStride},
                                  {0x1BF840, 12},
                                  {0x1C441C, 1},
                                  {0x1C441F, 1},
                                  {0x1C444E, 1},
                                  {0x1C449B, 1},
                                  {0x1C5106, 2},
                                  {0x1C5108, 4},
                                  {0x1C513F, 1},
                                  {0x1C5148, 4},
                                  {0x1C9C58, 4},
                                  {0x1C9C64, 4},
                                  {0x1C9C78, 4},
                                  {0x1C9C84, 8},
                                  {0x1C9C94, 2},
                                  {0x1C9C97, 1},
                                  {mbaa::rva::battle::kMode, 4},
                                  {0x1CA980, 8},
                                  {0x1CA9BC, 8},
                                  {streams, streamCount* streamStride},
                                  {0x1CB638, 4},
                                  {0x1CB64A, 1},
                                  {0x1CB658, 4},
                                  {0x3B4370, 4 * 0x2C},
                                  {0x3B4420, 4 * 0x24 + 16},
                                  {0x3B44C0, 2 * 0x1C},
                                  {0x3B4500, 2 * 0x1C},
                                  {0x3B6228, 4},
                                  {0x3D4846, 2},
                                  {0x3D5EE0, 2 * 0x12A0},
                                  {inputRecords, 12 * portBytes},
                                  {0x3E9B90, 12},
                                  {0x3E9BC8, 13 * 4},
                                  {0x3E9C40, 4},
                                  {0x3E9C48, 4},
                                  {0x3E9C54, 4},
                                  {0x3E9C64, 4},
                                  {0x3E9EA0, 8},
                                  {0x41E950, 12}};
constexpr Word backupSize() noexcept {
    Word total = 0, end = 0;
    for (auto field : saved) {
        if (field.offset < end || field.offset + field.width > imageSize) {
            return 0;
        }
        end = field.offset + field.width;
        for (Word rva : flags) {
            if (field.offset < rva + 4 && end > rva) {
                return 0;
            }
        }
        total += field.width;
    }
    return total;
}
static_assert(backupSize() > 0);
struct HostState {
    Byte data[backupSize()];
    void transfer(Byte* base, bool restore) noexcept {
        Byte* p = data;
        for (auto field : saved) {
            if (restore) {
                std::memcpy(base + field.offset, p, field.width);
            } else {
                std::memcpy(p, base + field.offset, field.width);
            }
            p += field.width;
        }
    }
};

// Derived locally from the agreed held inputs. 0767C0 sets direction-change,
// repeat and button edges. Secondary maps omit menu Start (0A2CA0, bit 2).
struct Record {
    Byte bytes[portBytes];
};
inline Record record(const Record& previous, SeatInput input, bool secondary) noexcept {
    Record result{};
    Byte* p = result.bytes;
    const Byte* old = previous.bytes;
    const bool changed = ((old[0] ^ input.direction) & 15) != 0;
    p[0] = static_cast<Byte>(input.direction | (changed ? 0x80 : 0));
    const Word ticks = changed ? 0u : readWord(old + 0x24);
    p[0x22] =
        static_cast<Byte>(p[0] | ((ticks > 20 && ticks < 0x80000000u && !(ticks % 4)) ? 0x80 : 0));
    put(p + 0x24, ticks + 1);
    const Word mask = secondary ? input.menu : input.held;
    for (Word i = 0; i < 6; ++i) {
        const bool down = (mask & (1u << i)) != 0, was = (old[i + 1] & 1) != 0;
        p[i + 1] = down ? (was ? 1 : 3) : (was ? 4 : 0);
    }
    const bool extra = (old[0x21] & 1) != 0;
    p[0x21] = input.extra ? (extra ? 1 : 3) : (extra ? 4 : 0);
    const auto edge = [](Byte a, Byte b) noexcept {
        return static_cast<Byte>(b | (((a ^ b) & 15) ? 0x80 : 0));
    };
    p[0x28] = edge(old[0x28], input.auxiliary);
    p[0x29] = edge(old[0x29], input.extra);
    return result;
}
} // namespace detail

// --- Retained Present Surface ---

// Instantiate with IDirect3DSurface9 and D3DSURFACE_DESC in the existing Present
// adapter. Keep this local presentation cache out of snapshots and digests.
// Single-sample render targets only. Drop the default-pool surface before Reset.
template <class Surface, class Description>
class RetainedFrame {
public:
    RetainedFrame() noexcept = default;
    RetainedFrame(const RetainedFrame&) = delete;
    RetainedFrame& operator=(const RetainedFrame&) = delete;
    ~RetainedFrame() {
        reset();
    }
    void reset() noexcept {
        if (copy_) {
            copy_->Release();
        }
        copy_ = nullptr;
    }
    bool available() const noexcept {
        return copy_ != nullptr;
    }
    template <class Device, class Filter>
    bool present(Device* device, Present mode, Filter filter,
                 const RECT* overlay = nullptr) noexcept {
        if (mode == Present::Native) {
            reset();
            return true;
        }
        Surface* target = nullptr;
        if (!device || device->GetRenderTarget(0, &target) < 0 || !target) {
            return false;
        }
        Description desc{};
        bool ok = target->GetDesc(&desc) >= 0 && desc.MultiSampleType == 0;
        if (ok && copy_ &&
            (desc.Width != last_.Width || desc.Height != last_.Height ||
             desc.Format != last_.Format)) {
            reset();
        }
        if (ok && mode == Present::Capture && !copy_) {
            ok = device->CreateRenderTarget(desc.Width, desc.Height, desc.Format,
                                            desc.MultiSampleType, 0, false, &copy_, nullptr) >= 0;
            last_ = desc;
        }
        ok = ok && copy_;
        if (ok) {
            Surface* src = mode == Present::Capture ? target : copy_;
            Surface* dst = mode == Present::Capture ? copy_ : target;
            if (mode == Present::Hold && overlay) {
                // The native sprite queue has already drawn the fault panel.
                // Restore only the surrounding field, keeping the saved frame clean.
                const auto width = LONG(desc.Width), height = LONG(desc.Height);
                const auto scale = (std::min)(width / 640.f, height / 480.f);
                const auto x = [&](LONG u) {
                    return (std::clamp)(LONG(width * .5f + (u - 320) * scale + .5f), LONG{0},
                                        width);
                };
                const auto y = [&](LONG v) {
                    return (std::clamp)(LONG(height * .5f + (v - 240) * scale + .5f), LONG{0},
                                        height);
                };
                const LONG left = x(overlay->left);
                const LONG top = y(overlay->top);
                const RECT keep{left, top, (std::max)(left, x(overlay->right)),
                                (std::max)(top, y(overlay->bottom))};
                RECT slices[] = {{0, 0, width, keep.top},
                                 {0, keep.bottom, width, height},
                                 {0, keep.top, keep.left, keep.bottom},
                                 {keep.right, keep.top, width, keep.bottom}};
                for (auto& slice : slices) {
                    if (slice.right > slice.left && slice.bottom > slice.top &&
                        device->StretchRect(src, &slice, dst, &slice, filter) < 0) {
                        ok = false;
                        break;
                    }
                }
            } else {
                ok = device->StretchRect(src, nullptr, dst, nullptr, filter) >= 0;
            }
        }
        target->Release();
        if (!ok) {
            reset();
        }
        return ok;
    }

private:
    Surface* copy_ = nullptr;
    Description last_{};
};

// --- BattleBridge: Main-Thread Private Match Adapter ---

class BattleBridge {
    friend struct netplay::rollback::History;

public:
    BattleBridge() noexcept = default;
    BattleBridge(const BattleBridge&) = delete;
    BattleBridge& operator=(const BattleBridge&) = delete;

    bool matchActive() const noexcept {
        return base_ != nullptr;
    }
    bool allowOfflineBehavior() const noexcept {
        return !matchActive();
    }
    bool allowStockResult() const noexcept {
        return !matchActive();
    }
    bool inStep() const noexcept {
        return stepping_;
    }
    Exit reason() const noexcept {
        return exit_;
    }
    Word nextFrame() const noexcept {
        return next_;
    }
    Present presentation() const noexcept {
        return present_;
    }
    const MatchSetup& setup() const noexcept {
        return match_;
    }
    const PortMap& ports() const noexcept {
        return ports_;
    }
    void observePorts(const std::int8_t (&ports)[4]) noexcept {
        livePorts_ = ports;
    }
    void consumedInputs() noexcept {
        if (!stepping_ || !base_) {
            return;
        }
        for (Word i = 0; i < 4; ++i) {
            const auto* slot = base_ + fighters + i * fighterStride;
            if (*slot && !consumed_.direction[i] && !consumed_.buttons[i]) {
                consumed_.direction[i] = slot[4 + 0x2E6] & 15;
                consumed_.buttons[i] = readWord(slot + 4 + 0x2E8);
            }
        }
    }
    SlotSample slotSample() const noexcept {
        auto result = consumed_;
        if (!base_) {
            return result;
        }
        for (Word i = 0; i < 4; ++i) {
            result.port[i] = livePorts_ ? livePorts_[i] : -1;
            result.cpu[i] = base_[fighters + i * fighterStride + 4 + 3];
        }
        return result;
    }

    // The CSS caller has already joined 082440 and restored its pre-CSS bookmark.
    bool begin(MutableImage image, const MatchSetup& match, Host host,
               bool fromCss = false) noexcept {
        const Word origin = fromCss ? 20u : 25u;
        if (matchActive() || !image.view().valid() || !validSetup(match) || !host.authorized ||
            !host.bind || !host.unbind || !detail::isolated(image.data) ||
            !detail::rootsMatch(image.data) || readWord(image.data + detail::screen) != origin ||
            readWord(image.data + mbaa::rva::battle::kRecording) ||
            readWord(image.data + 0x3E9B90) ||
            !readWord(image.data + 0x3B6230 + 4u * match.stageId) ||
            !host.authorized(host.context, match)) {
            return false;
        }
        base_ = image.data;
        match_ = match;
        host_ = host;
        ports_ = portsFor(match);
        livePorts_ = nullptr;
        consumed_ = {};
        next_ = match.firstFrame;
        exit_ = Exit::None;
        present_ = Present::Native;
        stepping_ = initialized_ = introTaken_ = false;
        heldF_ = deliveredF_ = 0;
        previous_ = routed_ = {};
        input_ = {};
        hostState_.transfer(base_, false);
        installSelection();
        if (!host.bind(host.context, match_, ports_) || !validHost() ||
            get(detail::screen) != origin) {
            exit_ = Exit::SetupFailed;
            release();
            return false;
        }
        applyRules();
        // Freeze random choices before asynchronous loading as well. Rebase
        // the streams at the joined match boundary, independent of load time.
        detail::seedMatch(base_, match_.matchSeed64);
        present_ = Present::Capture;
        set(detail::screen, 8);
        base_[detail::pulse] = 1;
        return true;
    }

    // Invoke at 091B39 after the loading worker joins, before 0737F0. A second
    // call cannot reset an ongoing round. No global clock or 3EC174 access.
    bool initializeMatch() noexcept {
        if (!matchActive() || initialized_ || exit_ != Exit::None) {
            return false;
        }
        if (!validHost() || get(detail::screen) != 8) {
            requestExit(Exit::Isolation);
            return false;
        }
        applyRules();
        mbaa::store<std::uint16_t>(base_, 0x1C9C94, 0);
        detail::seedMatch(base_, match_.matchSeed64);
        initialized_ = true;
        return true;
    }

    // Also used before native round setup. Reassert these before the native
    // reads instead of mutating persistent option values or session config.
    bool applyRules() noexcept {
        if (!matchActive() || !validHost() || exit_ != Exit::None) {
            return false;
        }
        set(0x1BEF6C, match_.rounds);
        set(0x1C9C64, match_.timerSpeed);
        set(0x1C5148, match_.damageLevel);
        set(0x1CA980, match_.difficulty);
        set(0x1CA984, 1); // Enforce Effects ON so 0C6570/07AAA0 match across peers.
        set(0x1C9C78, match_.suddenDeath);
        set(0x1C5108, match_.mode == Mode::Tag    ? 9120u
                      : match_.mode == Mode::Team ? 12540u
                                                  : 11400u);
        set(0x3B6228, match_.stageId);
        set(detail::animation, match_.stageAnimation);
        return true;
    }

    // Native round setup can run the 074E00 warm-up before the input gate.
    // Leave existing confirmed input intact when setup occurs inside a step.
    bool initializeRound() noexcept {
        if (!initialized_ || !matchActive() || get(detail::screen) != 1 || !applyRules()) {
            return false;
        }
        if (!stepping_) {
            std::memset(base_ + inputRecords, 0, sizeof(Records));
            previous_ = routed_ = {};
            input_ = {};
            deliveredF_ = heldF_ = 0;
        }
        return true;
    }

    // Frozen roster authorization, scoped to the two native scene IDs. The
    // caller must still validate its asset path and worker generation.
    bool authorizesPick(Word slot, Word cid, Word moon) const noexcept {
        if (!matchActive() || exit_ != Exit::None || !validHost() ||
            slot >= activeSlotCount(match_) ||
            (get(detail::screen) != 1 && get(detail::screen) != 8)) {
            return false;
        }
        const auto& p = match_.seats[seatForSlot(match_.mode, slot)];
        return cid == p.cid && moon == p.moon;
    }
    bool takeIntro(Word firstCid, Word secondCid, Intro& out) noexcept {
        out = {};
        if (!initialized_ || introTaken_ || !matchActive() || get(detail::screen) != 1 ||
            get(0x1BC324) || get(0x3B6228) != match_.stageId ||
            !authorizesPick(0, firstCid, get(0x3B4384)) ||
            !authorizesPick(1, secondCid, get(0x3B43B0))) {
            return false;
        }
        out = match_.intro;
        introTaken_ = true;
        return true;
    }

    // A Wait never polls, spins, advances input history or touches PE memory.
    // The outer loop still dispatches messages, callbacks and Present.
    Gate gate(const ConfirmedInput& sync) noexcept {
        if (!matchActive()) {
            return Gate::Stock;
        }
        if (exit_ != Exit::None) {
            return leaveGate(exit_);
        }
        if (stepping_ || !initialized_ || !validHost() || get(detail::screen) != 1 ||
            get(0x3B6228) != match_.stageId) {
            return leaveGate(Exit::Isolation);
        }
        switch (sync.decision) {
        case SyncDecision::Wait:
            present_ = Present::Hold;
            return Gate::Wait;
        case SyncDecision::Disconnect:
            return leaveGate(Exit::Disconnect);
        case SyncDecision::Abort:
            return leaveGate(Exit::Abort);
        case SyncDecision::Advance:
            break;
        default:
            return leaveGate(Exit::InvalidFrame);
        }
        if (sync.frame != next_ || !validInputs(sync)) {
            return leaveGate(Exit::InvalidFrame);
        }
        input_ = sync;
        consumed_ = {};
        if (!route()) {
            return leaveGate(Exit::Isolation);
        }
        if (base_[0x1C449B] == 1) { // local 08A420..08A430
            base_[0x1C449B] = 0;
            base_[0x1C441F] = 1;
        }
        stepping_ = true;
        present_ = Present::Capture;
        return Gate::Advance;
    }

    // 07A818 can change the active slot after the gate but before 0C5715.
    // Recompute from the last committed records, never from the speculative ones.
    bool afterTagSwap() noexcept {
        if (!stepping_ || match_.mode != Mode::Tag || exit_ != Exit::None) {
            return false;
        }
        if (validHost() && route()) {
            return true;
        }
        requestExit(Exit::Isolation);
        return false;
    }

    // Called in processTagBattleInput for an active body only. Return true means
    // skip the entire local keyboard/pad/chord path, including during warmup.
    template <class Dword>
    bool virtualF(Word side, Dword& buttons, Dword& released) noexcept {
        static_assert(sizeof(Dword) == 4 && std::is_unsigned_v<Dword>);
        if (!matchActive()) {
            return false;
        }
        buttons &= ~0x20020u;
        released &= ~0x20u;
        if (side >= 2 || !stepping_ || match_.mode != Mode::Tag || exit_ != Exit::None) {
            return true;
        }
        const Byte bit = static_cast<Byte>(1u << side);
        if (heldF_ & bit) {
            buttons |= 0x20000u | ((deliveredF_ & bit) ? 0u : 0x20u);
            deliveredF_ |= bit;
        } else if (deliveredF_ & bit) {
            released |= 0x20u;
            deliveredF_ &= static_cast<Byte>(~bit);
        }
        return true;
    }

    template <class Dword>
    bool suppressPause(Dword* start, Dword* activity) const noexcept {
        if (!matchActive()) {
            return false;
        }
        if (start) {
            *start = 0;
        }
        if (activity) {
            *activity = 0;
        }
        return true;
    }

    // One post-step per Advance, after the full scene update. Only the optional
    // custom timers/masks come from the extension, not its pointers or padding.
    bool completeFrame(CustomModeSnapshot custom, StateDigest& digest) noexcept {
        digest = {};
        if (!stepping_) {
            return false;
        }
        stepping_ = false;
        if (exit_ != Exit::None && exit_ != Exit::End) {
            return false;
        }
        custom.mode = static_cast<Word>(match_.mode);
        custom.humanMask = match_.humanMask;
        custom.virtualFMask = deliveredF_;
        previous_ = routed_;
        digest = detail::frameDigest(base_, next_++, custom, ports_.slotPort);
        return true;
    }

    // Use the native CWinDemo dispatcher and teardown, never the stock
    // online result/replay path. The host lease survives the entire demo.
    bool victory(unsigned winner) noexcept {
        if (!stepping_ || exit_ != Exit::None || get(detail::screen) != 1 || !validHost()) {
            return false;
        }
        if (match_.mode == Mode::Duel && winner < 2) {
            base_[0x1C441C] = match_.seats[winner * 2].cid;
            base_[0x1C5106] = match_.seats[(winner ^ 1) * 2].cid;
        }
        exit_ = Exit::End;
        present_ = Present::Native;
        set(detail::screen, 5);
        base_[detail::pulse] = 1;
        return true;
    }
    void leaveVictory() noexcept {
        if (matchActive() && !stepping_ && get(detail::screen) == 5) {
            toLobby();
        }
    }
    // Request the scene change inside the battle wrapper so 07A5F8 performs
    // native unload. During screen 8 wait for the loader to finish first.
    void requestExit(Exit why) noexcept {
        if (!matchActive() || why == Exit::None) {
            return;
        }
        if (exit_ == Exit::None || exit_ == Exit::End) {
            exit_ = why;
        }
        if (stepping_ && get(detail::screen) == 1) {
            toLobby();
        }
    }
    // Call at the outer boundary once the loader has joined and the host has
    // torn down the battle. Never release session state from inside a fighter.
    bool finish() noexcept {
        if (!matchActive() || stepping_ || exit_ == Exit::None || get(detail::screen) == 8 ||
            get(detail::screen) == 1 || get(detail::screen) == 5) {
            return false;
        }
        toLobby();
        release();
        return true;
    }

private:
    struct Records {
        detail::Record map[3][4];
    };
    static_assert(sizeof(Records) == portBytes * 12);
    Byte* base_ = nullptr;
    MatchSetup match_{};
    Host host_{};
    PortMap ports_{};
    const std::int8_t* livePorts_{};
    SlotSample consumed_{};
    detail::HostState hostState_{};
    ConfirmedInput input_{};
    Records previous_{}, routed_{};
    Word next_{};
    Byte heldF_{}, deliveredF_{};
    bool stepping_{}, initialized_{}, introTaken_{};
    Present present_ = Present::Native;
    Exit exit_ = Exit::None;

    Word get(Word rva) const noexcept {
        return readWord(base_ + rva);
    }
    void set(Word rva, Word v) noexcept {
        detail::put(base_ + rva, v);
    }
    bool validHost() const noexcept {
        return detail::isolated(base_) && detail::rootsMatch(base_) &&
               !get(0xF1EDE0) && !get(0xF1EDE4) &&
               get(mbaa::rva::battle::kMode) == static_cast<Word>(match_.mode) &&
               !get(mbaa::rva::battle::kRecording) && !get(0x3E9B90) && !get(0x1BF840) &&
               !base_[0x1C444E] && !base_[0x1BB6A3];
    }
    void toLobby() noexcept {
        set(detail::screen, 25);
        base_[detail::pulse] = 1;
    }
    Gate leaveGate(Exit why) noexcept {
        requestExit(why);
        if (get(detail::screen) == 1) {
            toLobby();
        }
        return Gate::Exit;
    }
    void release() noexcept {
        host_.unbind(host_.context, exit_);
        hostState_.transfer(base_, true);
        base_ = nullptr;
        host_ = {};
        livePorts_ = nullptr;
        consumed_ = {};
        previous_ = routed_ = {};
        input_ = {};
        heldF_ = deliveredF_ = 0;
        present_ = Present::Native;
        stepping_ = initialized_ = introTaken_ = false;
    }

    void installSelection() noexcept {
        mbaa::store<std::uint16_t>(base_, 0x1C9C94, 0);
        set(mbaa::rva::battle::kMode, static_cast<Word>(match_.mode));
        for (Word rva : {0x3E9B90u, mbaa::rva::battle::kRecording, 0x3E9C40u, 0x1BF840u, 0x1BF844u,
                         0x1BF848u, 0x1BC324u, 0x1CB658u}) {
            set(rva, 0);
        }
        for (Word rva : {0x1C444Eu, 0x1BB6A3u, 0x1C9C97u, 0x1C441Fu, 0x1C449Bu, 0x1C5107u}) {
            base_[rva] = 0;
        }
        base_[0x1BB6A1] = 0xFF;
        base_[0x1CB64A] = match_.stageId;
        std::memset(base_ + stats, 0, 2 * statsStride);
        std::memset(base_ + 0x3B4370, 0, 4 * 0x2C);
        std::memset(base_ + inputRecords, 0, sizeof(Records));
        const Word count = activeSlotCount(match_);
        const Word charaFilter = get(detail::settings + 0x160); // local CharaFilter
        for (Word i = 0; i < count; ++i) {
            const Pick p = match_.seats[seatForSlot(match_.mode, i)];
            const Word cfg = 0x3B4370 + i * 0x2C;
            set(cfg, ports_.slotPort[i] < 0 ? 1u : 0u);
            set(cfg + 4, p.color);
            set(cfg + 8, p.cid);
            set(cfg + 16, i & 1);
            set(cfg + 20, p.moon);
            set(cfg + 24, 1);
            set(cfg + 28, 100);
            set(cfg + 32, charaFilter);
            if (i < 2) {
                const Word route = 0x3D5EE0 + i * 0x12A0;
                std::memset(base_ + route, 0, 0x12A0);
                set(route + 4, 1);
                set(route + 0x1230, p.cid);
                set(route + 0x1234, p.color);
                set(route + 0x1238, p.moon);
                set(0x3B4508 + i * 0x1C, 1);
                set(stats + i * statsStride, i);
            }
        }
        if (match_.bossRaid) {
            const Word cfg = 0x3B4370 + 3 * 0x2C;
            set(cfg, 1u);
            set(cfg + 8, 0xFFFFFFFFu);
            set(cfg + 16, 1u);
            set(cfg + 24, 1u);
            set(cfg + 28, 100u);
            set(cfg + 32, charaFilter);
        }
        applyRules();
    }

    bool validInputs(const ConfirmedInput& sync) const noexcept {
        for (Word i = 0; i < 4; ++i) {
            if (!(match_.humanMask & (1u << i))) {
                continue;
            }
            const SeatInput& in = sync.seats[i];
            if (in.direction > 9 || in.direction == 5 || in.held > 63 || in.virtualF > 1 ||
                in.start > 1 || in.menu > 3 || in.auxiliary > 15 || in.extra > 1) {
                return false;
            }
        }
        return true;
    }
    bool route() noexcept {
        SeatInput assigned[4]{};
        heldF_ = 0;
        if (match_.mode == Mode::Team) {
            for (Word i = 0; i < 4; ++i) {
                if (match_.humanMask & (1u << i)) {
                    assigned[i] = input_.seats[i];
                }
            }
        } else {
            for (Word side = 0; side < 2; ++side) {
                Word seat = side * 2;
                if (match_.mode == Mode::Tag) {
                    const Word active = get(stats + statsStride * side);
                    if (active >= 4 || (active & 1) != side) {
                        return false;
                    }
                    seat = seatForSlot(match_.mode, active);
                    if (!(match_.humanMask & (1u << seat)) && !(match_.tagCpuMask & (1u << seat))) {
                        seat ^= 1;
                    }
                    // A human bench may request F while the active body is CPU.
                    const Word baseSeat = side * 2;
                    if (((match_.humanMask & (1u << baseSeat)) &&
                         input_.seats[baseSeat].virtualF) ||
                        ((match_.humanMask & (1u << (baseSeat + 1))) &&
                         input_.seats[baseSeat + 1].virtualF)) {
                        heldF_ |= static_cast<Byte>(1u << side);
                    }
                }
                if (match_.humanMask & (1u << seat)) {
                    assigned[side] = input_.seats[seat];
                }
            }
        }
        for (Word bank = 0; bank < 3; ++bank) {
            for (Word port = 0; port < 4; ++port) {
                routed_.map[bank][port] =
                    detail::record(previous_.map[bank][port], assigned[port], bank != 0);
            }
        }
        std::memcpy(base_ + inputRecords, &routed_, sizeof routed_);
        return true;
    }
};
} // namespace netplay::bridge
