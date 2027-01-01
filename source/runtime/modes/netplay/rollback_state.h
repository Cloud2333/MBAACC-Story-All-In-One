#pragma once
// Process-local rollback snapshot state, boundary fences, and sparse pool ring
// for the 11270cf2...e6c46 x86 image. Never put this data on the wire.
// Capture at the gate, before routing the input for that tick.
#include "battle_bridge.h"
#include "rollback_audio.h"
#include "../team/state.h"
#include <array>
#include <cstring>
#include <intrin.h>
#include <memory>
#include <new>
#include <xmmintrin.h>

namespace netplay::rollback {
using bridge::readWord;
inline constexpr Word kSorted = 0x3ACB50;
inline constexpr Word kCpf = 0x1CBA50, kCpfSize = 4 * 0x2E3CC;
inline constexpr Word kSmall = 0x284CE0, kLarge = 0x2E28F0, kStage = 0x3B6E80;

// --- Mode & Extension Snapshot State ---

struct History {
    bridge::detail::Record previous[3][4], routed[3][4];
    bridge::ConfirmedInput input;
    Word next;
    Byte heldF, deliveredF;
    bool introTaken;

    // The host must expose this transfer explicitly. Never alias the bridge's private
    // object layout or copy its owner, presentation or teardown state.
    template <class Bridge>
    bool transfer(Bridge& b, bool restoring) noexcept {
        static_assert(sizeof previous == sizeof b.previous_ && sizeof routed == sizeof b.routed_);
        if (b.stepping_ || !b.initialized_ || b.exit_ != bridge::Exit::None) {
            return false;
        }
        if (restoring) {
            std::memcpy(&b.previous_, previous, sizeof previous);
            std::memcpy(&b.routed_, routed, sizeof routed);
            b.input_ = input;
            b.next_ = next;
            b.heldF_ = heldF;
            b.deliveredF_ = deliveredF;
            b.introTaken_ = introTaken;
        } else {
            std::memcpy(previous, &b.previous_, sizeof previous);
            std::memcpy(routed, &b.routed_, sizeof routed);
            input = b.input_;
            next = b.next_;
            heldF = b.heldF_;
            deliveredF = b.deliveredF_;
            introTaken = b.introTaken_;
        }
        return true;
    }
};

struct TagState {
    tag::TeamMeterBank meter[2];
    Byte prevVirtualF[2], suppressMask[2], prevUnsuppressedHeld[2];

    template <class Runtime>
    void transfer(Runtime& r, bool restoring) noexcept {
        for (unsigned i = 0; i < 2; ++i) {
            if (restoring) {
                r.session.meter[i] = meter[i];
                r.prevVirtualF[i] = prevVirtualF[i];
                r.suppressMask[i] = suppressMask[i];
                r.prevUnsuppressedHeld[i] = prevUnsuppressedHeld[i];
            } else {
                meter[i] = r.session.meter[i];
                prevVirtualF[i] = r.prevVirtualF[i];
                suppressMask[i] = r.suppressMask[i];
                prevUnsuppressedHeld[i] = r.prevUnsuppressedHeld[i];
            }
        }
    }
};

struct TeamState {
    struct Member {
        Word koOrder, attacker;
        int x, y;
        Word action, stable, age;
        Byte camera;
        bool frozen;
    } slot[4];

    Word koSerial, tick, frozenMask;
    std::int32_t bossReserveHp;
    bool timeout, ended;
    decltype(team::TeamSession::roundControls) controls;
    decltype(team::TeamSession::roundTookOver) tookOver;
    decltype(team::TeamSession::takeoverBannerTicks) bannerTicks;
    Word winnerCharId, loserCharId, winnerTeam;
    std::int8_t slotPort[4];
    bool result, winnerCpu;

    template <class Runtime, class Mask>
    void transfer(Runtime& r, Mask& frozen, std::int8_t (&ports)[4], bool restoring) noexcept {
        auto& s = r.session;
        auto& round = r.round;
        const auto field = [restoring](auto& live, auto& saved) noexcept {
            if (restoring) {
                live = saved;
            } else {
                saved = live;
            }
        };
        field(frozen, frozenMask);
        field(round.koSerial, koSerial);
        field(round.tick, tick);
        field(round.bossReserveHp, bossReserveHp);
        field(round.timeout, timeout);
        field(round.ended, ended);
        field(s.roundControls, controls);
        field(s.roundTookOver, tookOver);
        field(s.takeoverBannerTicks, bannerTicks);
        field(s.winnerCharId, winnerCharId);
        field(s.loserCharId, loserCharId);
        field(s.winnerTeam, winnerTeam);
        field(r.result, result);
        field(r.winnerCpu, winnerCpu);
        for (unsigned i = 0; i < 4; ++i) {
            auto& m = round.slot[i];
            auto& x = slot[i];
            field(ports[i], slotPort[i]);
            field(m.koOrder, x.koOrder);
            field(m.attacker, x.attacker);
            field(m.x, x.x);
            field(m.y, x.y);
            field(m.action, x.action);
            field(m.stable, x.stable);
            field(m.age, x.age);
            field(m.camera, x.camera);
            field(m.frozen, x.frozen);
        }
    }
};

struct IntroState {
    // Preserve identities, never a Child::body, Voice::sound, texture or device.
    struct Child {
        Word largeIndex, pattern;
        Byte stamp;
    }; // UINT32_MAX = absent

    struct Side {
        Child children[3];
        Word voiceIds[8], count;
        bool partnerCue, mainCue, ended, applied;
    } side[2];

    Word stage, generation, subSeed, crossLast, crossRepeats, crossPlayed;
    Word starterSlot[2], starterCid[2], variant[2];
    bool active, hot, completed, tagIf21Restored, e9StarterOnly, consumed;

    // The match and selected pair are immutable. Preserve only clocks and
    // applied flags. transferEvents binds child indices and voice IDs separately.
    template <class Session, class Match, class Clock>
    bool transfer(Session& s, Match& m, Clock& clock, Byte& enabled, bool restoring) noexcept {
        if (m.initializing || (s.active && m.generation != s.matchGeneration)) {
            return false;
        }
        if (restoring) {
            if (stage != m.stage || generation != m.generation || subSeed != s.introSubSeed ||
                active != s.active) {
                return false;
            }
            for (Word i = 0; i < 2; ++i) {
                if (starterSlot[i] != s.starterSlot[i] || starterCid[i] != s.starterCid[i] ||
                    variant[i] != static_cast<Word>(s.sideVariant[i])) {
                    return false;
                }
            }
            enabled = static_cast<Byte>(hot);
            s.introCompleted = completed;
            s.tagIf21Restored = tagIf21Restored;
            s.e9StarterOnly = e9StarterOnly;
            m.consumed = consumed;
            clock.last = crossLast;
            clock.repeats = crossRepeats;
            clock.played = crossPlayed;
            for (Word i = 0; i < 2; ++i) {
                s.sideApplied[i] = side[i].applied;
            }
        } else {
            stage = m.stage;
            generation = m.generation;
            subSeed = s.introSubSeed;
            active = s.active;
            hot = enabled != 0;
            completed = s.introCompleted;
            tagIf21Restored = s.tagIf21Restored;
            e9StarterOnly = s.e9StarterOnly;
            consumed = m.consumed;
            crossLast = clock.last;
            crossRepeats = clock.repeats;
            crossPlayed = clock.played;
            for (Word i = 0; i < 2; ++i) {
                starterSlot[i] = s.starterSlot[i];
                starterCid[i] = s.starterCid[i];
                variant[i] = static_cast<Word>(s.sideVariant[i]);
                side[i].applied = s.sideApplied[i];
            }
        }
        return true;
    }

    template <class Events>
    bool transferEvents(bridge::MutableImage image, Events (&events)[2], bool restoring) noexcept {
        if (!image.view().valid()) {
            return false;
        }
        const auto start = reinterpret_cast<std::uintptr_t>(image.data + kLarge + 4);
        Events rebound[2]{};
        for (unsigned i = 0; i < 2; ++i) {
            auto& saved = side[i];
            const auto& src = events[i];
            auto& dest = rebound[i];
            if (restoring) {
                dest.count = saved.count;
                dest.partnerCue = saved.partnerCue;
                dest.mainCue = saved.mainCue;
                dest.ended = saved.ended;
            } else {
                saved.count = src.count;
                saved.partnerCue = src.partnerCue;
                saved.mainCue = src.mainCue;
                saved.ended = src.ended;
            }
            if (saved.count > 8) {
                return false;
            }
            for (Word j = 0; j < saved.count; ++j) {
                if (!restoring) {
                    saved.voiceIds[j] = src.voices[j].index;
                }
                const Word id = saved.voiceIds[j];
                if (!voiceSlot(id)) {
                    return false;
                }
                const auto ptr = readWord(image.data + 0x3D2D90 + 4 * id);
                // An online intro owns the cue ID even without a physical sound.
                if (!restoring) {
                    if (reinterpret_cast<std::uintptr_t>(src.voices[j].sound) != ptr) {
                        return false;
                    }
                } else {
                    dest.voices[j] = {id,
                                      reinterpret_cast<void*>(static_cast<std::uintptr_t>(ptr))};
                }
            }
            if (!restoring) {
                for (Word j = saved.count; j < 8; ++j) {
                    saved.voiceIds[j] = 0;
                }
            }
            for (Word j = 0; j < 3; ++j) {
                auto& c = saved.children[j];
                if (!restoring) {
                    const auto& child = src.children[j];
                    if (!child.body) {
                        c = {UINT32_MAX, 0, 0};
                    } else {
                        const auto delta = reinterpret_cast<std::uintptr_t>(child.body) - start;
                        if (delta >= 1000 * 0x33C || delta % 0x33C) {
                            return false;
                        }
                        c = {static_cast<Word>(delta / 0x33C), child.pat, child.stamp};
                    }
                } else if (c.largeIndex != UINT32_MAX) {
                    if (c.largeIndex >= 1000) {
                        return false;
                    }
                    auto* obj = image.data + kLarge + 4 + c.largeIndex * 0x33C;
                    if (!obj[-4] || obj[-3] != c.stamp || readWord(obj + 0x0C) != c.pattern) {
                        return false;
                    }
                    dest.children[j] = {obj, c.pattern, c.stamp};
                }
            }
        }
        if (restoring) {
            for (unsigned i = 0; i < 2; ++i) {
                events[i] = rebound[i];
            }
        }
        return true;
    }
};

// Count semantic requests in both passes. Actual D3D / heap / COM operations
// belong to the non-rewound host trace, never to the snapshot.
struct IsolationState {
    Word layers, shaderRequests, targetRequests;
};

struct Extensions {
    History history;
    TagState tag;
    TeamState team;
    IntroState intro;
    IsolationState isolation;
    LogicalAudioState audio;
};

static_assert(std::is_trivially_copyable_v<Extensions>);

// --- Whitelisted Native Memory Ranges & Scalar Spans ---

// Deliberately excludes the read-only part of the camera block (including
// 1BEFE8/EC used during reset), menu/port owners, audio and replay containers.
// Each group consists of count equally spaced records with width live bytes.
struct Range {
    Word rva, width, count = 1, stride = 0;

    constexpr Word end() const noexcept {
        return rva + (count - 1) * stride + width;
    }
};

inline constexpr Range ranges[] = {
    {0x1B3A28, 4},
    {0x1B3B90, 8},
    {0x1B3BF0, 4, 4, 4},
    {0x1BB7F2, 2},
    {0x1BC35C, 12},
    {bridge::fighters, 0xAFC, 4, 0xAFC},
    {0x1BEF60, 12},
    {0x1BEFF4, 12},
    {bridge::stats, 0x20C, 2, 0x20C},
    // 07A818 -> 0BD570 also tests two more entries, advancing by
    // 20C until 1BF830. Only their enabled flag, slot and swap state.
    {0x1BF418, 8, 2, 0x20C},
    {0x1BF424, 4, 2, 0x20C},
    {0x1BF830, 12},
    {0x1BF84C, 8},
    {0x1BF858, 4},
    // 07ABEA..07AC92 plus 0AE15F..0AE1D1: remaining, elapsed, initial
    // (64 each), two freeze clocks and the effect serial at +308.
    {0x1BF860, 0x30C, 5, 0x30C},
    {0x1C07A8, 0x30, 2, 0x30},
    {0x1C0808, 4},
    {0x1C0810, 0x18, 480, 0x20}, // trail resource pairs at +18/+1C handled separately
    // Script counter bank (0C0673, 0C1811) and stage effect flags (108A78).
    {0x1C4414, 4},
    {0x1C441F, 1},
    {0x1C4420, 4, 10, 4},
    {0x1C444C, 2},
    {0x1C4450, 0x40},
    {0x1C449B, 1},
    {0x1C449C, 4},
    {0x1C5100, 6},
    {0x1C5114, 12},
    {0x1C5124, 4},
    {0x1C5130, 8},
    {0x1C9C50, 12},
    {0x1C9C60, 4},
    {0x1C9C68, 4},
    {0x1C9C70, 4},
    {0x1C9C84, 0x12},
    {0x1CA798, 2},
    // 0CFF49/0CEAC0 two timer records. 0B601F + 071FD0 side toggles.
    {0x1CA818, 10, 2, 0x74},
    {0x1CA990, 4, 2, 4},
    {0x1CA9BC, 8},
    {bridge::streams, 0xE4, 11, 0xE4},
    {0x1CB3B9, 1},
    {0x1CB61C, 0x12},
    {0x1CB630, 0x1A},
    {0x1CB64C, 12},
    {0x1CB6D0, 0xE0, 4, 0xE0},
    // CPU decision scratch, weights and choices for rows 1..99, particle budget.
    {0x284980, 12},
    {0x284998, 99 * 8},
    {0x284CB0, 8},
    {kSmall, 0x60, 4000, 0x60},
    {0x2E28E0, 12},
    {kLarge, 0x33C, 1000, 0x33C},
    {0x3ACB68, 4},
    {0x3B40A0, 4},
    {0x3B40A8, 0x14},
    {0x3B40D0, 16},
    {0x3B450C, 4, 2, 0x1C},
    {0x3B64D0, 4},
    {0x3B64D8, 4},
    {0x3B64E4, 4},
    {0x3B6E64, 12},
    {0x3B6E74, 4},
    {kStage, 0x2C, 2000, 0x2C},
    {0x3CC640, 4},
    {0x3CD7E0, 4},
    {0x3D7100, 4, 2, 0x12A0},
    {0x3D7108, 4, 2, 0x12A0},
    {bridge::inputRecords, 0x2C, 12, 0x2C},
    {0x3D8C74, 4}};

constexpr Word bytes() noexcept {
    Word total = 0;
    for (auto r : ranges) {
        if (!r.width || !r.count || (r.count > 1 && r.stride < r.width) ||
            r.end() > bridge::imageSize) {
            return 0;
        }
        for (auto x : bridge::snapshotRegions) {
            if (x.use == bridge::RegionUse::Exclude && r.rva < x.end() && x.rva < r.end()) {
                return 0;
            }
        }
        total += r.count * r.width;
    }
    return total;
}

static_assert(bytes() > 0 && kCpf + kCpfSize == 0x284980 && kSmall + 4000 * 0x60 == 0x2E28E0 &&
              kLarge + 1000 * 0x33C == kSorted && kStage + 2000 * 0x2C == 0x3CC640 &&
              bridge::inputRecords + 12 * 0x2C == 0x3D8AA0);

struct Span {
    Word rva, size;
};

// Flat non-pool, non-trail spans corresponding 1-to-1 to ranges[] minus
// kSmall, kLarge, kStage, and {0x1C0810, 0x18, 480, 0x20}.
inline constexpr Span scalarSpans[] = {
    {0x1B3A28, 4},
    {0x1B3B90, 8},
    {0x1B3BF0, 4 * 4},
    {0x1BB7F2, 2},
    {0x1BC35C, 12},
    {bridge::fighters, 4 * 0xAFC},
    {0x1BEF60, 12},
    {0x1BEFF4, 12},
    {bridge::stats, 2 * 0x20C},
    {0x1BF418, 8},
    {0x1BF418 + 0x20C, 8},
    {0x1BF424, 4},
    {0x1BF424 + 0x20C, 4},
    {0x1BF830, 12},
    {0x1BF84C, 8},
    {0x1BF858, 4},
    {0x1BF860, 5 * 0x30C},
    {0x1C07A8, 2 * 0x30},
    {0x1C0808, 4},
    {0x1C4414, 4},
    {0x1C441F, 1},
    {0x1C4420, 10 * 4},
    {0x1C444C, 2},
    {0x1C4450, 0x40},
    {0x1C449B, 1},
    {0x1C449C, 4},
    {0x1C5100, 6},
    {0x1C5114, 12},
    {0x1C5124, 4},
    {0x1C5130, 8},
    {0x1C9C50, 12},
    {0x1C9C60, 4},
    {0x1C9C68, 4},
    {0x1C9C70, 4},
    {0x1C9C84, 0x12},
    {0x1CA798, 2},
    {0x1CA818, 10},
    {0x1CA818 + 0x74, 10},
    {0x1CA990, 2 * 4},
    {0x1CA9BC, 8},
    {bridge::streams, 11 * 0xE4},
    {0x1CB3B9, 1},
    {0x1CB61C, 0x12},
    {0x1CB630, 0x1A},
    {0x1CB64C, 12},
    {0x1CB6D0, 4 * 0xE0},
    {0x284980, 12},
    {0x284998, 99 * 8},
    {0x284CB0, 8},
    {0x2E28E0, 12},
    {0x3ACB68, 4},
    {0x3B40A0, 4},
    {0x3B40A8, 0x14},
    {0x3B40D0, 16},
    {0x3B450C, 4},
    {0x3B450C + 0x1C, 4},
    {0x3B64D0, 4},
    {0x3B64D8, 4},
    {0x3B64E4, 4},
    {0x3B6E64, 12},
    {0x3B6E74, 4},
    {0x3CC640, 4},
    {0x3CD7E0, 4},
    {0x3D7100, 4},
    {0x3D7100 + 0x12A0, 4},
    {0x3D7108, 4},
    {0x3D7108 + 0x12A0, 4},
    {bridge::inputRecords, 12 * 0x2C},
    {0x3D8C74, 4}};

constexpr Word scalarBytes() noexcept {
    Word total = 0;
    for (auto s : scalarSpans) {
        total += s.size;
    }
    return total;
}

constexpr bool scalarSpansValid() noexcept {
    std::size_t idx = 0;
    for (auto r : ranges) {
        if (r.rva == kSmall || r.rva == kLarge || r.rva == kStage || r.rva == 0x1C0810) {
            continue;
        }
        if (r.count == 1 || r.width == r.stride) {
            if (idx >= std::size(scalarSpans) || scalarSpans[idx].rva != r.rva ||
                scalarSpans[idx].size != r.count * r.width) {
                return false;
            }
            ++idx;
        } else {
            for (Word n = 0; n < r.count; ++n) {
                if (idx >= std::size(scalarSpans) ||
                    scalarSpans[idx].rva != r.rva + n * r.stride ||
                    scalarSpans[idx].size != r.width) {
                    return false;
                }
                ++idx;
            }
        }
    }
    return idx == std::size(scalarSpans);
}

static_assert(scalarSpansValid());
static_assert(scalarBytes() + 4000u * 0x60u + 1000u * 0x33Cu + 2000u * 0x2Cu + 480u * 0x18u ==
              bytes());

inline void transferScalars(Byte* mapped, Byte* packed, bool write) noexcept {
    if (write) {
        for (auto s : scalarSpans) {
            std::memcpy(mapped + s.rva, packed, s.size);
            packed += s.size;
        }
    } else {
        for (auto s : scalarSpans) {
            std::memcpy(packed, mapped + s.rva, s.size);
            packed += s.size;
        }
    }
}

// --- Floating-Point Environment & Scene Binding ---

struct FloatEnvironment {
    Word mxcsr;
    std::uint16_t cw;

    static FloatEnvironment capture() noexcept {
        std::uint16_t control;
        __asm { fnstcw control }
        return {_mm_getcsr(), control};
    }

    bool sameControls(FloatEnvironment other) const noexcept {
        // Bits 0..5 are sticky exception status, not control inputs. Preserve
        // the complete reading for diagnostics, including those status bits.
        return cw == other.cw && ((mxcsr ^ other.mxcsr) & ~0x3Fu) == 0;
    }
};

enum class Edge : Byte { Frame, PatternTable, FrameCache, Commands, Pattern };

struct Binding {
    bridge::MutableImage image;
    const Byte* scene; // CSceneBattle, already validated by the dispatch adapter
    Hash epoch, resources, roundGeneration;
    // Must resolve against the loader's immutable, pinned object registry.
    // A readable page or a nonzero address alone does not establish ownership.
    void* context;
    bool (*owns)(void*, Hash generation, Edge, Word address) noexcept;
    // One stable id for each immutable frame / frame-info pair. Id zero is null.
    Word (*trailId)(void*, Hash, Word frame, Word info) noexcept = nullptr;
    Hash audioDigest{};
    // The host must also snapshot the corresponding mode extension.
    bool teamState{}, tagState{};
};

// --- Rollback Boundaries & Transition Fences ---

enum class Boundary : Byte { Open, Confirm, Abort };

enum class ConfirmReason : Byte {
    None = 0,
    Inactive,
    RoundChange,
    SceneFlags,
    BattlePhase,
    RoundEnd,
    PauseTimer,
    TagSwap,
    FighterKo,
    TransitionObj,
    Fence,
    Count
};

inline Boundary confirm(ConfirmReason* why, ConfirmReason reason) noexcept {
    if (why) {
        *why = reason;
    }
    return Boundary::Confirm;
}

inline Boundary generationBoundary(const Binding& b, ConfirmReason* why = nullptr) noexcept {
    const Byte* p = b.image.data;
    if (!b.image.view().valid() || !b.scene || !b.epoch || !b.resources || !b.roundGeneration ||
        !b.audioDigest || !bridge::detail::isolated(p) || !bridge::detail::rootsMatch(p) ||
        readWord(p + 0x3E9B90) || readWord(p + 0x3E9B94) || readWord(p + 0x1CA9B4) != 1 ||
        readWord(p + 0xF1EDE0) || readWord(p + 0xF1EDE4) || // 065410 +244 can omit 07A7D0
        readWord(p + 0x1BF840) || p[0x1C444E] || p[0x1BB6A3]) {
        return Boundary::Abort;
    }
    const auto mode = static_cast<bridge::Mode>(readWord(p + 0x1CA794));
    if (mode != bridge::Mode::Duel && mode != bridge::Mode::Team && mode != bridge::Mode::Tag) {
        return Boundary::Abort;
    }
    if (!b.owns) {
        return confirm(why, ConfirmReason::Inactive);
    }
    // 0xF1EB98 bit 0 is the MSVC $S1 static-local init guard for CNetManager (not window focus).
    if (!(p[0xF1EB98] & 1) || readWord(p + 0x3CE490) || readWord(p + 0x3B6228) >= 99 ||
        readWord(b.scene + 4) || readWord(b.scene + 0x10) || readWord(b.scene + 0x14) ||
        readWord(b.scene + 0x18)) {
        return confirm(why, ConfirmReason::SceneFlags);
    }
    // 0CB2A4 enters phase FF. 07A5B5..C6 initializes +1C ONLY in stock online.
    if (p[0x1C9C96] || p[0x1CA79A] || readWord(p + 0x3B40A4) != 0xFF) {
        return confirm(why, ConfirmReason::BattlePhase);
    }
    // 0x1BB6A1 holds the previous round's winner (0xFF before Round 1 KO or after a draw; 0 or 1
    // in Round 2+). Only Training (0x1010 -> 0CD391 -> 0CD85F) resets it back to 0xFF; Duel/Tag/
    // Team keep 0 or 1 read-only throughout active Round 2+ fighting while KO writes remain fenced
    // behind 0x1C513F, HP<=0/timer<=1 and blockRoundEnd().
    // 0x1C5140 is 0 normally, 0xFF during Final Draw extra rounds, and other nonzero values on KO.
    const Word ko = readWord(p + 0x1C5140);
    const Byte winner = p[0x1BB6A1];
    if (p[0x1C513F] || p[0x1C5107] || (winner != 0xFF && winner > 1) || (ko != 0 && ko != 0xFF)) {
        return confirm(why, ConfirmReason::RoundEnd);
    }
    return Boundary::Open;
}

inline bool transitionObject(Word type) noexcept {
    // These objects also write state outside the simulation whitelist.
    return (type - 1000u) <= 3u && type != 1002u;
}

inline Boundary tickBoundary(const Binding& b, ConfirmReason* why = nullptr) noexcept {
    // An HP change in a reversible tick can put the *next* tick behind
    // a confirmation barrier. The preceding snapshot is still valid.
    const auto* p = b.image.data;
    if (p[0x1C441F] || p[0x1C449B]) {
        return confirm(why, ConfirmReason::PauseTimer);
    }
    if (readWord(p + 0x1C9C64) && readWord(p + 0x1C9C58) <= 1) {
        return confirm(why, ConfirmReason::PauseTimer);
    }
    const auto mode = static_cast<bridge::Mode>(readWord(p + mbaa::rva::battle::kMode));
    if (mode == bridge::Mode::Tag) {
        for (Word side = 0; side < 2; ++side) {
            const auto swap = readWord(p + bridge::stats + side * bridge::statsStride + 4);
            // 64 is post-commit retreat, up to 65 ticks. Its pose, team
            // timer and retreatWatchTicks are in the fighter/stats/TagState
            // snapshots. Keep entry and ownership changes behind the fence.
            if (swap != 0 && swap != 0x65 && !(swap == 0x64 && b.tagState)) {
                return confirm(why, ConfirmReason::TagSwap);
            }
        }
    }
    for (Word i = 0; i < 4; ++i) {
        const Byte* s = p + bridge::fighters + i * bridge::fighterStride;
        if (!*s || (!s[4 + 0x1B2] && static_cast<std::int32_t>(readWord(s + 4 + 0xB8)) > 0)) {
            continue;
        }
        const Word partner = i ^ 2u;
        const auto* mate = p + bridge::fighters + partner * bridge::fighterStride;
        const bool parked = mode == bridge::Mode::Tag &&
                            readWord(p + bridge::stats + (i & 1) * bridge::statsStride) == partner;
        // A non-terminal TEAM KO can take up to 180 ticks to settle.
        // TeamState also rewinds the pre-freeze age, camera, mask and ports.
        // A genuine round end is vetoed before the native result dispatch.
        const bool settling = mode == bridge::Mode::Team && b.teamState &&
                              !readWord(p + 0x1C9C78);
        if (!s[4 + 0x1B2] || !(settling || parked) || !*mate || mate[4 + 0x1B2] ||
            static_cast<std::int32_t>(readWord(mate + 4 + 0xB8)) <= 0) {
            return confirm(why, ConfirmReason::FighterKo);
        }
    }
    const Byte* particle = p + kSmall;
    for (Word i = 0; i < 4000; ++i, particle += 0x60) {
        if (*particle && transitionObject(mbaa::load<std::uint16_t>(particle + 8))) {
            return confirm(why, ConfirmReason::TransitionObj);
        }
    }
    return Boundary::Open;
}

inline Boundary boundary(const Binding& b, ConfirmReason* why = nullptr) noexcept {
    const auto gate = generationBoundary(b, why);
    return gate == Boundary::Open ? tickBoundary(b, why) : gate;
}

// --- Generation Identity, Pointer Closure & Graph Validation ---

namespace state_detail {
inline constexpr Word kBodyPtrOffsets[7] = {0x2BC, 0x2C0, 0x2C8, 0x2CC, 0x2D0, 0x2D4, 0x328};

struct Identity {
    const Byte* base;
    const Byte* scene;
    Hash epoch, resources, generation, audioDigest;
    Word round, mode, stage, charTable, stageData, stageObjects, stageScript;
    Word difficulty, effects, quality, animation, stageEntry, damage, sudden, loadedStage,
        loadedEntry;
    Word cpfCanary[4];
    Word fighterTable[4];
    Word fighterCmd[4];
    Word koFlag;
    Byte winnerChar;
    Byte roundWinner;
    Byte fighterActiveMask;

    bool same(const Identity& x) const noexcept {
        if (base != x.base || scene != x.scene || epoch != x.epoch || resources != x.resources ||
            generation != x.generation || audioDigest != x.audioDigest || round != x.round ||
            mode != x.mode || stage != x.stage || charTable != x.charTable ||
            stageData != x.stageData || stageObjects != x.stageObjects ||
            stageScript != x.stageScript || difficulty != x.difficulty || effects != x.effects ||
            quality != x.quality || animation != x.animation || stageEntry != x.stageEntry ||
            damage != x.damage || sudden != x.sudden || loadedStage != x.loadedStage ||
            loadedEntry != x.loadedEntry || koFlag != x.koFlag || winnerChar != x.winnerChar ||
            roundWinner != x.roundWinner || fighterActiveMask != x.fighterActiveMask) {
            return false;
        }
        for (Word i = 0; i < 4; ++i) {
            if (cpfCanary[i] != x.cpfCanary[i] || fighterTable[i] != x.fighterTable[i] ||
                fighterCmd[i] != x.fighterCmd[i]) {
                return false;
            }
        }
        return true;
    }
};

inline Identity identify(const Binding& b) noexcept {
    const Byte* p = b.image.data;
    const Word stage = readWord(p + 0x3B6228);
    const Word loadedStage = readWord(p + 0x1B4E18);
    Identity id{};
    id.base = p;
    id.scene = b.scene;
    id.epoch = b.epoch;
    id.resources = b.resources;
    id.generation = b.roundGeneration;
    id.audioDigest = b.audioDigest;
    id.round = readWord(p + 0x1BC324);
    id.mode = readWord(p + 0x1CA794);
    id.stage = stage;
    id.charTable = readWord(p + 0x1C5144);
    id.stageData = readWord(p + 0x3B64F4);
    id.stageObjects = readWord(p + 0x3CC648);
    id.stageScript = readWord(p + 0x3B6E60);
    id.difficulty = readWord(p + 0x1CA980);
    id.effects = readWord(p + 0x1CA984);
    id.quality = readWord(p + 0x1CA988);
    id.animation = readWord(p + bridge::detail::animation);
    id.stageEntry = stage < 100 ? readWord(p + 0x3B6230 + 4 * stage) : 0;
    id.damage = readWord(p + 0x1C5148);
    id.sudden = readWord(p + 0x1C9C78);
    id.loadedStage = loadedStage;
    id.loadedEntry = loadedStage < 100 ? readWord(p + 0x3B6230 + 4 * loadedStage) : 0;
    id.koFlag = readWord(p + 0x1C5140);
    id.winnerChar = p[0x1C441C];
    id.roundWinner = p[0x1BB6A1];
    Byte activeMask = 0;
    for (Word i = 0; i < 4; ++i) {
        id.cpfCanary[i] = readWord(p + kCpf + i * 0x2E3CC);
        const Byte* slot = p + bridge::fighters + i * bridge::fighterStride;
        if (*slot) {
            activeMask |= static_cast<Byte>(1u << i);
            id.fighterTable[i] = readWord(slot + 4 + 0x32C);
            id.fighterCmd[i] = readWord(slot + 0x33C);
        }
    }
    id.fighterActiveMask = activeMask;
    return id;
}

inline void markLargeBodyPtr(Word ptr, Word largeBodyBase, Word (&mask)[32],
                             std::uint16_t (&work)[1000], Word& top) noexcept {
    if (!ptr) {
        return;
    }
    const Word delta = ptr - largeBodyBase;
    if (delta >= 1000u * 0x33Cu) {
        return;
    }
    const Word idx = delta / 0x33Cu;
    if (idx * 0x33Cu != delta) {
        return;
    }
    const Word bit = 1u << (idx & 31u);
    if (!(mask[idx >> 5] & bit)) {
        mask[idx >> 5] |= bit;
        work[top++] = static_cast<std::uint16_t>(idx);
    }
}

inline void markActiveLargeSlots(const Byte* image, Word (&mask)[32], std::uint16_t (&work)[1000],
                                 Word& top) noexcept {
    static_assert(31u * 32u + 8u == 1000u);
    const Byte* lp = image + kLarge;
    for (Word w = 0; w < 32u; ++w) {
        const Word base = w << 5;
        const Word count = w < 31u ? 32u : 8u;
        Word bits = mask[w];
        for (Word b = 0; b < count; ++b, lp += 0x33C) {
            if (*lp) {
                const Word bit = 1u << b;
                if (!(bits & bit)) {
                    bits |= bit;
                    work[top++] = static_cast<std::uint16_t>(base | b);
                }
            }
        }
        mask[w] = bits;
    }
}

inline void closeLargeMask(const Byte* image, Word largeBodyBase, Word (&mask)[32],
                           std::uint16_t (&work)[1000], Word& top) noexcept {
    const Byte* const largeBase = image + kLarge;
    while (top > 0) {
        const Word idx = work[--top];
        const Byte* const obj = largeBase + idx * 0x33Cu + 4;
        for (Word off : kBodyPtrOffsets) {
            markLargeBodyPtr(readWord(obj + off), largeBodyBase, mask, work, top);
        }
    }
}

inline void collectLargeMask(const Byte* image, Word (&mask)[32]) noexcept {
    std::memset(mask, 0, sizeof mask);
    const Word largeBodyBase =
        static_cast<Word>(reinterpret_cast<std::uintptr_t>(image + kLarge + 4));
    std::uint16_t work[1000];
    Word top = 0;
    const Byte* sp = image + kSmall;
    for (Word i = 0; i < 4000; ++i, sp += 0x60) {
        if (*sp) {
            markLargeBodyPtr(readWord(sp + 4), largeBodyBase, mask, work, top);
        }
    }
    const Byte* fp = image + bridge::fighters;
    for (Word i = 0; i < 4; ++i, fp += bridge::fighterStride) {
        if (*fp) {
            const Byte* const obj = fp + 4;
            for (Word off : kBodyPtrOffsets) {
                markLargeBodyPtr(readWord(obj + off), largeBodyBase, mask, work, top);
            }
        }
    }
    markActiveLargeSlots(image, mask, work, top);
    closeLargeMask(image, largeBodyBase, mask, work, top);
}

inline Word address(const Binding& b, Word rva) noexcept {
    return static_cast<Word>(reinterpret_cast<std::uintptr_t>(b.image.data)) + rva;
}

inline bool edges(const Binding& b, const Byte* fighters, const Byte* particles,
                  const Byte* large) noexcept {
    // Resolve against the candidate image (including during restore), not the abandoned future.
    // MBAA.exe 0AA1B6..0AA1DF leaves child obj+0x2CC pointing at a retired parent
    // large-effect pool slot when flags at obj+0x22 do not set 0x21 (follow-retire).
    const Word fighterSlotBase = address(b, bridge::fighters);
    const Word fighterBodyBase = fighterSlotBase + 4;
    const Word largeBodyBase = address(b, kLarge + 4);
    const auto validBody = [&](Word ptr, bool allowLarge, bool allowInactiveLarge) noexcept {
        if (!ptr) {
            return true;
        }
        const Word f = ptr - fighterBodyBase;
        if (f < 4 * 0xAFC) {
            return !(f % 0xAFC) && fighters[f] != 0;
        }
        if (!allowLarge) {
            return false;
        }
        const Word l = ptr - largeBodyBase;
        return l < 1000 * 0x33C && !(l % 0x33C) && (allowInactiveLarge || large[l] != 0);
    };
    for (Word i = 0; i < 1004; ++i) {
        const bool fighter = i < 4;
        const Byte* s = fighter ? fighters + i * 0xAFC : large + (i - 4) * 0x33C;
        if (!*s) {
            continue; // Keep every inactive byte. Only validate live roots here.
        }
        const Byte* obj = s + 4;
        const Word pattern = readWord(obj + 0x318); // 0B6BC9 caches the selected pattern
        const Word frame = readWord(obj + 0x31C), table = readWord(obj + 0x32C);
        // +324 is a slot pointer (0B9F60 compares against 3ACB50). +328
        // is a body pointer (0BD72C / 0BD76A). They differ by four bytes.
        const Word owner = readWord(obj + 0x324), cache = readWord(obj + 0x320);
        const Word command = fighter ? readWord(s + 0x33C) : 0;
        if (fighter ? owner != fighterSlotBase + i * 0xAFC
                    : owner && (owner - fighterSlotBase >= 4 * 0xAFC ||
                                (owner - fighterSlotBase) % 0xAFC ||
                                !fighters[owner - fighterSlotBase])) {
            return false;
        }
        const bool allowInactiveParent = !fighter && (obj[0x22] & 0x21u) == 0;
        const bool isAfterimage = !fighter && obj[5] == 0x1Fu;
        if (!frame || (fighter && (!table || !command)) ||
            !b.owns(b.context, b.resources, Edge::Frame, frame) ||
            (pattern && !b.owns(b.context, b.resources, Edge::Pattern, pattern)) ||
            (command && !b.owns(b.context, b.resources, Edge::Commands, command)) ||
            (cache && !b.owns(b.context, b.resources, Edge::FrameCache, cache)) ||
            (table && !b.owns(b.context, b.resources, Edge::PatternTable, table)) ||
            !validBody(readWord(obj + 0x328), !fighter, false) ||
            !validBody(readWord(obj + 0x2BC), true, !fighter) ||
            !validBody(readWord(obj + 0x2C0), true, false) ||
            !validBody(readWord(obj + 0x2C8), true, isAfterimage) ||
            !validBody(readWord(obj + 0x2CC), true, allowInactiveParent) ||
            !validBody(readWord(obj + 0x2D0), true, isAfterimage) ||
            !validBody(readWord(obj + 0x2D4), true, false)) {
            return false;
        }
    }
    for (Word i = 0; i < 4000; ++i, particles += 0x60) {
        if (*particles && !validBody(readWord(particles + 4), true, true)) {
            return false;
        }
    }
    return true;
}
} // namespace state_detail

// --- Silent Stage Layer Scratch ---

// Scratch for 109B6A/105030 only. Keep 107C90 alive: in addition to drawing,
// its per-layer path can change 1C9C68 and 1BF84C. The two native iterators
// consume descending layers, newest item first. Neither escapes 109AD0.
class StageLayers {
    struct Link {
        Word record;
        Word previous;
    };

    Word heads_[2][300]{};
    Link links_[2000]{};
    Word used_{}, first_{};

public:
    struct Cursor {
        Word layer, next, plane, record;
    };

    bool begin(const Binding& b) noexcept {
        if (!b.image.view().valid()) {
            return false;
        }
        const auto* table = b.image.data + 0x3B6500;
        for (Word i = 0; i < 600; ++i) {
            if (readWord(table + 4 * i)) {
                return false;
            }
        }
        first_ = state_detail::address(b, kStage);
        used_ = 0;
        std::memset(heads_, 0, sizeof heads_);
        return true;
    }

    bool append(Word record, Word layer, Word plane) noexcept {
        const Word offset = record - first_;
        if (layer >= 300 || plane >= 2 || used_ == 2000 || offset >= 2000 * 0x2C || offset % 0x2C) {
            return false;
        }
        auto& head = heads_[plane][layer];
        links_[used_] = {record, head};
        head = ++used_;
        return true;
    }

    // Only the two cursors initialized by 109B8F/109B9B and 109BFC/109C03.
    // The owner must reject callbacks from any other return address.
    bool valid(const Cursor& cursor) const noexcept {
        return cursor.plane < 2 &&
               (cursor.layer == UINT32_MAX || (cursor.layer <= 300 && cursor.next <= used_));
    }
    bool next(Cursor& cursor) const noexcept {
        if (cursor.layer == UINT32_MAX) {
            cursor.layer = 300;
            cursor.next = 0;
        }
        while (!cursor.next) {
            if (!cursor.layer) {
                cursor.layer = UINT32_MAX;
                return false;
            }
            cursor.next = heads_[cursor.plane][--cursor.layer];
        }
        const auto& link = links_[cursor.next - 1];
        cursor.record = link.record;
        cursor.next = link.previous;
        return true;
    }
};

// --- SnapshotRing: Sparse Pool Capture & Restore ---

class SnapshotRing {
    // One exact witness per generation. Check on save, restore and post-step.
    // Callers must abort on any failed check, including transient generation changes.
    struct Slot {
        Word frame;
        bool valid;
        Byte trailBankMask;
        Byte order[4];
        Extensions custom;
        Byte scalars[scalarBytes()];
        Byte trailsRaw[4 * 0xF00];
        Word smallMask[125]{};
        Word largeMask[32]{};
        Word stageMask[63]{};
        // Keep pools[] LAST without default-init so unused tail pages stay demand-zero.
        Byte pools[4000u * 0x60u + 1000u * 0x33Cu + 2000u * 0x2Cu];
    };

    std::unique_ptr<Slot[]> slots_;
    state_detail::Identity id_{};
    FloatEnvironment fp_{};
    std::unique_ptr<Byte[]> cpfWitness_;
    const char* lastReject_{};
    bool diagnostic_{};

    bool reject(const char* why = nullptr) noexcept {
        if (why) {
            lastReject_ = why;
        }
        invalidate();
        return false;
    }

    template <Word Stride, Word Total, bool ClearDword, std::size_t Words>
    static void restorePool(Byte* base, const Word (&masks)[Words], const Byte*& src) noexcept {
        static_assert((Words - 1u) * 32u < Total && Total <= Words * 32u);
        const auto clearLive = [](Byte* live) noexcept {
            if (*live) {
                if constexpr (ClearDword) {
                    bridge::detail::put(live, 0);
                } else {
                    *live = 0;
                }
            }
        };
        Byte* live = base;
        constexpr Word kWordCount = static_cast<Word>(Words);
        constexpr Word kTailCount = Total - ((kWordCount - 1u) << 5);
        for (Word w = 0; w < kWordCount; ++w) {
            const Word mask = masks[w];
            Word count = 32u;
            if constexpr (kTailCount != 32u) {
                if (w + 1u == kWordCount) {
                    count = kTailCount;
                }
            }
            if (!mask) {
                for (Word bidx = 0; bidx < count; ++bidx, live += Stride) {
                    clearLive(live);
                }
            } else {
                for (Word bidx = 0; bidx < count; ++bidx, live += Stride) {
                    if (mask & (1u << bidx)) {
                        std::memcpy(live, src, Stride);
                        src += Stride;
                    } else {
                        clearLive(live);
                    }
                }
            }
        }
    }

public:
    bool allocate(bool diagnostic = false) noexcept {
        lastReject_ = nullptr;
        if (slots_) {
            return false;
        }
        diagnostic_ = diagnostic;
        slots_.reset(new (std::nothrow) Slot[kSlots]);
        if (slots_ && diagnostic_) {
            cpfWitness_.reset(new (std::nothrow) Byte[kCpfSize]);
            if (!cpfWitness_) {
                slots_.reset();
            }
        }
        if (!slots_) {
            diagnostic_ = false;
        }
        invalidate();
        return slots_ != nullptr;
    }

    void release() noexcept {
        slots_.reset();
        cpfWitness_.reset();
        diagnostic_ = false;
        lastReject_ = nullptr;
        invalidate();
    }

    void invalidateSlots() noexcept {
        if (slots_) {
            for (Word i = 0; i < kSlots; ++i) {
                slots_[i].valid = false;
            }
        }
    }

    void invalidate() noexcept {
        invalidateSlots();
        id_ = {};
    }

    bool has(Word frame) const noexcept {
        return slots_ && slots_[frame % kSlots].valid && slots_[frame % kSlots].frame == frame;
    }

    const char* lastReject() const noexcept {
        return lastReject_ ? lastReject_ : "snapshot:unknown";
    }

    // Call also on post-tick and on every resource, reset and scene notification.
    bool current(const Binding& b) noexcept {
        lastReject_ = nullptr;
        if (!slots_ || generationBoundary(b) != Boundary::Open ||
            (id_.base && (!fp_.sameControls(FloatEnvironment::capture()) ||
                          !id_.same(state_detail::identify(b)) ||
                          (diagnostic_ && cpfWitness_ &&
                           std::memcmp(cpfWitness_.get(), b.image.data + kCpf, kCpfSize))))) {
            return reject("snapshot:current");
        }
        return true;
    }

    bool save(const Binding& b, Word frame, const Extensions& custom,
              bool boundaryOpen = false) noexcept {
        if (!current(b)) {
            return false;
        }
        if ((!boundaryOpen && tickBoundary(b) != Boundary::Open) ||
            custom.history.next != frame || custom.audio.tick != frame ||
            custom.audio.durationDigest != b.audioDigest) {
            return reject("snapshot:boundary");
        }
        const Byte* p = b.image.data;
        const Word fighterSlotBase = state_detail::address(b, bridge::fighters);
        auto& s = slots_[frame % kSlots];
        if (diagnostic_) {
            if (!state_detail::edges(b, p + bridge::fighters, p + kSmall, p + kLarge)) {
                return reject("snapshot:edges");
            }
        }
        Word seen = 0;
        Byte trailMask = 0;
        Word lastDesc = 0, lastInfo = 0;
        for (Word i = 0; i < 4; ++i) {
            const Word diff = readWord(p + kSorted + 4 * i) - fighterSlotBase;
            const Word n = diff / bridge::fighterStride;
            if (n >= 4 || n * bridge::fighterStride != diff || (seen & (1u << n))) {
                return reject("snapshot:order");
            }
            seen |= 1u << n;
            s.order[i] = static_cast<Byte>(n);
            const Byte* const slot = p + bridge::fighters + i * bridge::fighterStride;
            if (!*slot) {
                continue;
            }
            if (!diagnostic_) {
                const Byte* const obj = slot + 4;
                if (readWord(obj + 0x324) != fighterSlotBase + i * bridge::fighterStride ||
                    !readWord(obj + 0x31C) || !readWord(obj + 0x32C) || !readWord(slot + 0x33C)) {
                    return reject("snapshot:edges");
                }
            } else {
                const Byte* const src = p + 0x1C0810 + i * 0xF00;
                for (Word j = 0; j < 120; ++j) {
                    const Byte* const pair = src + j * 0x20 + 0x18;
                    const Word desc = readWord(pair), info = readWord(pair + 4);
                    if ((!desc && !info) || (desc == lastDesc && info == lastInfo)) {
                        continue;
                    }
                    if (!b.trailId || !b.trailId(b.context, b.resources, desc, info)) {
                        return reject("snapshot:trails");
                    }
                    lastDesc = desc;
                    lastInfo = info;
                }
            }
            trailMask |= static_cast<Byte>(1u << i);
        }
        s.trailBankMask = trailMask;
        if (!id_.base) {
            if (diagnostic_ && cpfWitness_) {
                std::memcpy(cpfWitness_.get(), p + kCpf, kCpfSize);
            }
            id_ = state_detail::identify(b);
            fp_ = FloatEnvironment::capture();
        }
        transferScalars(b.image.data, s.scalars, false);
        std::memset(s.largeMask, 0, sizeof s.largeMask);
        const Word largeBodyBase = state_detail::address(b, kLarge + 4);
        std::uint16_t work[1000];
        Word top = 0;
        for (Word i = 0; i < 4; ++i) {
            if (!(trailMask & (1u << i))) {
                continue;
            }
            std::memcpy(s.trailsRaw + i * 0xF00, p + 0x1C0810 + i * 0xF00, 0xF00);
            const Byte* const obj = p + bridge::fighters + i * bridge::fighterStride + 4;
            for (Word off : state_detail::kBodyPtrOffsets) {
                state_detail::markLargeBodyPtr(readWord(obj + off), largeBodyBase, s.largeMask,
                                               work, top);
            }
        }
        static_assert(sizeof(Slot::smallMask) / sizeof(Word) == 125u &&
                      sizeof(Slot::stageMask) / sizeof(Word) == 63u);
        Byte* dst = s.pools;
        const Byte* sp = p + kSmall;
        for (Word w = 0; w < 125u; ++w) {
            Word mask = 0;
            for (Word bit = 0; bit < 32u; ++bit, sp += 0x60) {
                if (*sp) {
                    mask |= 1u << bit;
                    std::memcpy(dst, sp, 0x60);
                    dst += 0x60;
                    state_detail::markLargeBodyPtr(readWord(sp + 4), largeBodyBase, s.largeMask,
                                                   work, top);
                }
            }
            s.smallMask[w] = mask;
        }
        state_detail::markActiveLargeSlots(p, s.largeMask, work, top);
        state_detail::closeLargeMask(p, largeBodyBase, s.largeMask, work, top);
        const Byte* const largeBase = p + kLarge;
        for (Word w = 0; w < 32; ++w) {
            Word bits = s.largeMask[w];
            while (bits) {
                unsigned long bit = 0;
                _BitScanForward(&bit, bits);
                const Word idx = (w << 5) | static_cast<Word>(bit);
                std::memcpy(dst, largeBase + idx * 0x33Cu, 0x33C);
                dst += 0x33C;
                bits &= bits - 1u;
            }
        }
        const Byte* st = p + kStage;
        for (Word w = 0; w < 63u; ++w) {
            const Word count = w < 62u ? 32u : 16u;
            Word mask = 0;
            for (Word bit = 0; bit < count; ++bit, st += 0x2C) {
                if (*st) {
                    mask |= 1u << bit;
                    std::memcpy(dst, st, 0x2C);
                    dst += 0x2C;
                }
            }
            s.stageMask[w] = mask;
        }
        std::memcpy(&s.custom, &custom, sizeof custom);
        s.frame = frame;
        s.valid = true;
        return true;
    }

    bool restore(const Binding& b, Word frame, Extensions& out) noexcept {
        if (!current(b)) {
            return false;
        }
        if (!has(frame)) {
            lastReject_ = "snapshot:restore_missing";
            return false;
        }
        auto& s = slots_[frame % kSlots];
        transferScalars(b.image.data, s.scalars, true);
        if (s.trailBankMask) {
            for (Word bank = 0; bank < 4; ++bank) {
                if (s.trailBankMask & (1u << bank)) {
                    std::memcpy(b.image.data + 0x1C0810 + bank * 0xF00, s.trailsRaw + bank * 0xF00,
                                0xF00);
                }
            }
        }
        const Byte* src = s.pools;
        restorePool<0x60, 4000, false>(b.image.data + kSmall, s.smallMask, src);
        restorePool<0x33C, 1000, true>(b.image.data + kLarge, s.largeMask, src);
        restorePool<0x2C, 2000, false>(b.image.data + kStage, s.stageMask, src);
        const Word fighterSlotBase = state_detail::address(b, bridge::fighters);
        for (Word i = 0; i < 4; ++i) {
            bridge::detail::put(b.image.data + kSorted + i * 4,
                                fighterSlotBase + s.order[i] * bridge::fighterStride);
        }
        std::memcpy(&out, &s.custom, sizeof out);
        for (Word i = 0; i < kSlots; ++i) {
            if (slots_[i].valid && slots_[i].frame > frame) {
                slots_[i].valid = false;
            }
        }
        return true;
    }
};

} // namespace netplay::rollback
