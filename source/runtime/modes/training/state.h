#pragma once
// Pure data structures for Training Mode config, input history, hitboxes, and frame meter.

#include <algorithm>
#include <array>
#include <cstdint>

namespace training {

struct Box {
    int16_t x1{};
    int16_t y1{};
    int16_t x2{};
    int16_t y2{};
};
static_assert(sizeof(Box) == 8);

struct TrainingConfig {
    bool dualInput = false;
    bool hitboxViewer = false;
    bool frameMeter = false;
    bool loaded = false;
    bool dirty = false;

    bool anyEnabled() const noexcept {
        return dualInput || hitboxViewer || frameMeter;
    }
};

// ============================================================================
// Dual Input History
// ============================================================================

inline uint8_t normalizeDir(uint8_t rawDir) noexcept {
    // Native MBAACC stores 0 for neutral in body+0x2E7; unify 0 and 5 as neutral (5).
    if (rawDir == 0u || rawDir > 9u) {
        return 5u;
    }
    return rawDir;
}

struct InputEntry {
    uint8_t dir = 5u;
    uint8_t buttons = 0u; // bit0=A, bit1=B, bit2=C, bit3=D, bit4=E/QA
    uint16_t frames = 0u;
};

struct InputHistory {
    static constexpr size_t kMaxRows = 16;
    static constexpr uint16_t kMaxFrames = 999;

    std::array<InputEntry, kMaxRows> rows{};
    size_t count = 0;

    void reset() noexcept {
        count = 0;
    }

    void push(uint8_t rawDir, uint8_t rawButtons) noexcept {
        const uint8_t dir = normalizeDir(rawDir);
        const uint8_t buttons = static_cast<uint8_t>(rawButtons & 0x1Fu);
        if (count > 0 && rows[0].dir == dir && rows[0].buttons == buttons) {
            if (rows[0].frames < kMaxFrames) {
                ++rows[0].frames;
            }
            return;
        }
        const size_t shiftCount = (std::min)(count, kMaxRows - 1);
        for (size_t i = shiftCount; i > 0; --i) {
            rows[i] = rows[i - 1];
        }
        rows[0] = {dir, buttons, 1u};
        if (count < kMaxRows) {
            ++count;
        }
    }
};

// ============================================================================
// Hitbox / Hurtbox / Pushbox Snapshot
// ============================================================================

enum class BoxKind : uint8_t {
    Push = 0,
    Hurt = 1,
    HurtStrikeInvuln = 2,
    HurtThrowInvuln = 3,
    HurtFullInvuln = 4,
    HurtArmor = 5,
    Shield = 6,
    Clash = 7,
    ProjectileStrike = 8,
    ProjectileThrow = 9,
    Strike = 10,
    Throw = 11,
};

struct ScreenRect {
    float l{};
    float t{};
    float r{};
    float b{};
};

struct BodyGeom {
    int32_t x{};
    int32_t y{};
    int32_t throwX{};
    int32_t throwY{};
    uint8_t facing{};
    uint8_t thrown{};
    bool noCamera{};
};

struct DrawBox {
    BoxKind kind = BoxKind::Hurt;
    bool contact = false;
    bool dim = false; // e.g., inactive pushbox during thrown/non-interactive state
    int16_t scaleFlag = 1;
    BodyGeom geom{};
    Box localBox{};
};

struct CameraState {
    int32_t x{};
    int32_t y{};
    float zoom = 1.0f;
};

struct ObservedAttack {
    static constexpr size_t kMaxBoxes = 16;
    uintptr_t bodyAddr{};
    uint8_t ownerSide = 0xFFu;
    bool isThrow = false;
    bool isProjectile = false;
    bool contact = false;
    int16_t scaleFlag{};
    BodyGeom geom{};
    uint8_t boxCount = 0;
    std::array<Box, kMaxBoxes> boxes{};
};

struct CollisionSnapshot {
    static constexpr size_t kMaxBoxes = 256;
    std::array<DrawBox, kMaxBoxes> boxes{};
    size_t count = 0;

    void clear() noexcept {
        count = 0;
    }

    bool push(const DrawBox& b) noexcept {
        if (count >= kMaxBoxes) {
            return false;
        }
        boxes[count++] = b;
        return true;
    }
};

// Preserves a fighter's last active attack boxes while frozen in hitstop on the same animation step.
struct HitstopAttackHold {
    bool valid = false;
    uintptr_t bodyAddr{};
    int32_t pattern{};
    int32_t stateIdx{};
    ObservedAttack strike{};
    bool hasStrike = false;
    ObservedAttack throwAtk{};
    bool hasThrow = false;

    void clear() noexcept {
        valid = false;
        bodyAddr = 0;
        pattern = 0;
        stateIdx = 0;
        hasStrike = false;
        hasThrow = false;
    }
};

// ============================================================================
// SF6-Style Frame Meter Data Model
// ============================================================================

enum class Phase : uint8_t {
    Neutral = 0,
    Startup = 1,
    Active = 2,
    Recovery = 3,
    Blockstun = 4,
    Hitstun = 5,
    Knockdown = 6,
    Movement = 7,
    Shield = 8,
};

enum Marker : uint16_t {
    MarkerNone = 0,
    MarkerStrikeInvuln = 1u << 0,
    MarkerThrowInvuln = 1u << 1,
    MarkerArmor = 1u << 2,
    MarkerShield = 1u << 3,
    MarkerNormalCancel = 1u << 4,
    MarkerSpecialCancel = 1u << 5,
    MarkerHitstop = 1u << 6,
    MarkerSuperFreeze = 1u << 7,
    MarkerProjectile = 1u << 8,
    MarkerClash = 1u << 9,
};

struct FrameCell {
    Phase phase = Phase::Neutral;
    uint16_t markers = MarkerNone;
};

struct Column {
    uint64_t tick = 0;
    FrameCell player[2]{};
};

struct ActionStats {
    bool tracking = false;
    bool confirmedAttack = false;
    int32_t pattern = -1;
    int32_t lastStateIdx = -1;
    uint64_t startCol = 0;      // visual timeline column index (for Startup backfill)
    uint64_t startAct = 0;      // per-actor advancement counter (excludes solo hitstop)
    uint64_t lastActiveAct = 0;
    uint32_t startup = 0;
    uint32_t activeFrames = 0;
    uint32_t recovery = 0;
    uint32_t total = 0;

    // Last finalized or in-progress display values retained until next move starts.
    bool hasDisplay = false;
    bool displayConfirmedAttack = false;
    uint32_t dispStartup = 0;
    uint32_t dispActive = 0;
    uint32_t dispRecovery = 0;
    uint32_t dispTotal = 0;
};

struct ContactResult {
    bool pending = false;
    uint8_t attackerSide = 0;
    uint8_t defenderSide = 1;
    bool attackerReady = false;
    bool defenderReady = false;
    uint64_t attackerFreeTick = 0;
    uint64_t defenderFreeTick = 0;
};

enum class MeterState : uint8_t {
    Waiting = 0,
    Recording = 1,
    Frozen = 2,
};

struct ActorSample {
    bool present = false;
    bool advanced = false;
    int32_t pattern = 0;
    int32_t stateIdx = 0;
    uint8_t hitstop = 0;
    uint8_t thrown = 0;
    uint8_t guardFlag = 0;
    bool strikeInvuln = false;
    bool throwInvuln = false;
    bool armor = false;
    bool shield = false;
    int32_t reactionTimer = 0;
    uint8_t reactionStage = 0;
    uint8_t reactionIdx = 0xFFu;
    uint8_t ko = 0;
    uint16_t contactFlags = 0;
    uint8_t stance = 0;
    bool fiFree = false;
    bool normalCancel = false;
    bool specialCancel = false;
    bool hasStrikeActive = false;
    bool hasThrowActive = false;
    bool hasProjectileActive = false;
    bool clashed = false;
};

struct ResolvedContactEvent {
    uint8_t attackerSide = 0xFFu;
    uint8_t defenderSide = 0xFFu;
    bool clash = false;
};

struct TickSample {
    static constexpr size_t kMaxContacts = 8;
    bool superFreeze = false;
    ActorSample actor[2]{};
    std::array<ResolvedContactEvent, kMaxContacts> contacts{};
    size_t contactCount = 0;
};

} // namespace training
