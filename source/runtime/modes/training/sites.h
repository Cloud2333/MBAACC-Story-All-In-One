#pragma once
// MBAA.exe Training Mode RVAs, struct offsets, runtime session singleton, and memory helpers.

#include "state.h"
#include "config.h"
#include "collision.h"
#include "timeline.h"
#include "../../core/mbaa_rva.h"

#include <cstdint>

namespace training {

// ============================================================================
// Verified MBAA.exe RVAs, Struct Offsets & Stock Signature Bytes
// Target PE: ImageBase 0x400000, Timestamp 0x586E1804.
// ============================================================================

namespace rva {
// Globals
inline constexpr DWORD kPauseFlag = 0x1C441F;       // byte: 1 when paused / VIEW SCREEN
inline constexpr DWORD kHudHideFlag = 0x1C9C7C;     // dword: non-zero hides training HUD (0x0D0880)
inline constexpr DWORD kBattleLive = 0x3B40A4;      // dword: non-zero when battle sim is live
inline constexpr DWORD kSuperFreeze = 0x1C9C60;     // int32: global super-freeze timer
inline constexpr DWORD kInputDisplay = 0x1BF83C;    // dword: stock INPUT DISPLAY toggle
inline constexpr DWORD kControlSide = 0x1C9C97;     // byte: 0=P1 controlled (Attack Display right), 1=P2
inline constexpr DWORD kMonitorTex = 0x3B4104;      // void*: native grp/system/monitor.png handle
inline constexpr DWORD kDbgFontObj = 0x1C4CE0;      // native DBGFNT02 font object used by 0x0D1F90/0x0D1700
inline constexpr DWORD kCameraX = 0x1C9C84;         // int32: world camera X (128 units/px)
inline constexpr DWORD kCameraY = 0x1C9C88;         // int32: world camera Y (128 units/px)
inline constexpr DWORD kCameraZoom = 0x1B3B94;      // float: actual render zoom factor (0x0A1F20)

// Entity pools
inline constexpr DWORD kFighterSlots = mbaa::rva::battle::kFighters; // 0x1BC370, count 4, stride 0xAFC
inline constexpr DWORD kFighterStride = 0xAFC;
inline constexpr DWORD kFighterCount = 4;
inline constexpr DWORD kStatsBase = mbaa::rva::battle::kStats;       // 0x1BF000, stride 0x20C
inline constexpr DWORD kStatsStride = 0x20C;
inline constexpr DWORD kLargeObjects = 0x2E28F0;                     // count 1000, stride 0x33C
inline constexpr DWORD kLargeObjStride = 0x33C;
inline constexpr DWORD kLargeObjCount = 1000;

// TRAINING DISPLAY submenu hooks
inline constexpr DWORD kMenuInfoLoadSite = 0x0D7806;
inline constexpr DWORD kMenuInfoLoadTarget = 0x11E740;
inline constexpr DWORD kInfoPushBackFn = 0x11EE50;
inline constexpr DWORD kHostStringAssignFn = 0x003F50;
inline constexpr DWORD kHostFreeFn = 0x12C38E;
inline constexpr DWORD kMenuAppendSite = 0x0DA3D0;
inline constexpr DWORD kMenuAppendTarget = 0x01F960;
inline constexpr DWORD kMenuUpdateVt = 0x1890A8;
inline constexpr DWORD kMenuUpdateTarget = 0x0DA710;
inline constexpr DWORD kMenuApplyVt = 0x1890B0;
inline constexpr DWORD kMenuApplyVtTarget = 0x0DA7E0;
inline constexpr DWORD kMenuDefaultSite = 0x0DA7D0;
inline constexpr DWORD kMenuDefaultTarget = 0x04C9B0;
inline constexpr DWORD kMenuDtorApplySite = 0x0DA646;
inline constexpr DWORD kMenuDtorApplyTarget = 0x0DA6B0;
inline constexpr DWORD kFindRowFn = 0x04C890;

// Battle & Training hooks
inline constexpr DWORD kTrainInitSite = 0x07A4B5;
inline constexpr DWORD kTrainInitTarget = 0x0D0260;
inline constexpr DWORD kStockInputSite = 0x0D08A0;
inline constexpr DWORD kStockInputTarget = 0x0D1F90;
inline constexpr DWORD kAttackDispPosSite = 0x0D1744;
inline constexpr DWORD kObjCollSite = 0x07A862;
inline constexpr DWORD kObjCollTarget = 0x0AAA10;
inline constexpr DWORD kContactResolveSite = 0x0C61E8;
inline constexpr DWORD kContactResolveTarget = 0x0C9350;
inline constexpr DWORD kBattleStepSite = 0x07A8F2;
inline constexpr DWORD kBattleStepTarget = 0x0C5A10;
inline constexpr DWORD kQaExpandSite1 = 0x0C56DD;
inline constexpr DWORD kQaExpandSite2 = 0x0C5729;
inline constexpr DWORD kQaExpandTarget = 0x0C5530;
inline constexpr DWORD kFighterStepSite = 0x0C5B96;
inline constexpr DWORD kFighterStepTarget = 0x0B8ED0;
inline constexpr DWORD kFighterCollSite = 0x07A94C;
inline constexpr DWORD kFighterCollTarget = 0x0C6040;
inline constexpr DWORD kClashApplySite1 = 0x0C731E;
inline constexpr DWORD kClashApplySite2 = 0x0C754E;
inline constexpr DWORD kClashApplyTarget = 0x0C6F40;
inline constexpr DWORD kShieldObsSite = 0x0BF1BC;
inline constexpr DWORD kStrikeObsSite = 0x0C772E;
inline constexpr DWORD kThrowObsSite = 0x0C7B99;
inline constexpr DWORD kBattlePostSite = 0x07A993;
inline constexpr DWORD kBattlePostTarget = 0x0C6290;
inline constexpr DWORD kBattleDrawSite = 0x07AA6B;
inline constexpr DWORD kBattleDrawTarget = 0x07AAA0;
} // namespace rva

namespace sig {
inline constexpr BYTE kAttackDispPos[7] = {0x0F, 0x44, 0xCE, 0x89, 0x4C, 0x24, 0x2C}; // cmove ecx,esi; mov [esp+2Ch],ecx
inline constexpr BYTE kShieldObs[6] = {0xFE, 0x8E, 0x76, 0x01, 0x00, 0x00};           // dec byte ptr [esi+0x176]
inline constexpr BYTE kStrikeObs[6] = {0x8B, 0x95, 0x54, 0xFF, 0xFF, 0xFF};           // mov edx, [ebp-0xAC]
inline constexpr BYTE kThrowObs[6] = {0x8B, 0x8D, 0x74, 0xFF, 0xFF, 0xFF};            // mov ecx, [ebp-0x8C]
} // namespace sig

// Body offsets (body = slot + 4)
namespace body_off {
inline constexpr DWORD kPattern = 0x00C;         // int32
inline constexpr DWORD kStateIdx = 0x010;        // int32
inline constexpr DWORD kRenderFlags = 0x024;     // uint8 (& 0x80 => skip camera)
inline constexpr DWORD kPosX = 0x104;            // int32
inline constexpr DWORD kPosY = 0x108;            // int32
inline constexpr DWORD kThrowOffX = 0x154;       // int32
inline constexpr DWORD kThrowOffY = 0x158;       // int32
inline constexpr DWORD kContactFlags = 0x15C;    // uint16 (1=blk, 2=hit, 4=clash, 8=shield)
inline constexpr DWORD kShieldTimer = 0x168;     // int32
inline constexpr DWORD kShieldState = 0x16C;     // uint8
inline constexpr DWORD kHitstop = 0x16E;         // uint8
inline constexpr DWORD kThrown = 0x172;          // uint8
inline constexpr DWORD kNonInteractive = 0x174;  // uint8 (== 1 excluded)
inline constexpr DWORD kHitsRemaining = 0x176;   // uint8
inline constexpr DWORD kGuardFlag = 0x177;       // uint8
inline constexpr DWORD kStateGate17A = 0x17A;    // uint8 (> 2 excluded)
inline constexpr DWORD kStrikeInv181 = 0x181;    // uint8
inline constexpr DWORD kThrowInv182 = 0x182;     // uint8
inline constexpr DWORD kStrikeInv183 = 0x183;    // uint8
inline constexpr DWORD kInvuln192 = 0x192;       // uint8 (== 1 excluded)
inline constexpr DWORD kArmor194 = 0x194;        // uint16 (non-zero => armor; 0x2711 sentinel)
inline constexpr DWORD kInvuln19F = 0x19F;       // uint8 (non-zero excluded)
inline constexpr DWORD kPendingContacts = 0x1A1; // uint8 (count <= 8)
inline constexpr DWORD kReactionTimer = 0x1A8;   // int32 (signed)
inline constexpr DWORD kReactionStage = 0x1AC;   // uint8
inline constexpr DWORD kReactionIdx = 0x1AE;     // uint8 (0xFF none)
inline constexpr DWORD kKoFlag = 0x1B2;          // uint8
inline constexpr DWORD kPendingAttacker = 0x298; // BYTE*[8]
inline constexpr DWORD kInactive2C0 = 0x2C0;     // uint8 (non-zero skipped in collision)
inline constexpr DWORD kObjOwner = 0x2C8;        // BYTE* owner body (for large objects)
inline constexpr DWORD kDisplayDir = 0x2E7;      // uint8 screen-relative direction
inline constexpr DWORD kButtons = 0x2E8;         // uint32 (low bits edge, >>12 held)
inline constexpr DWORD kSide = 0x2F0;            // uint8 (0=P1, 1=P2)
inline constexpr DWORD kFacing = 0x310;          // uint8 (0=right, 1=left)
inline constexpr DWORD kFrameData = 0x31C;       // FrameData*
inline constexpr DWORD kAdvanceCounter = 0x330;  // uint32
inline constexpr DWORD kAdvancedFlag = 0x334;    // uint8
} // namespace body_off

// FrameData offsets
namespace fd_off {
inline constexpr DWORD kScaleFlag = 0x00;    // int16 (0 => x2, else x1)
inline constexpr DWORD kFrameInfo = 0x38;    // FrameInfo*
inline constexpr DWORD kAttackData = 0x3C;   // AttackData*
inline constexpr DWORD kScriptCount = 0x40;  // uint8
inline constexpr DWORD kBoxCount = 0x42;     // uint8 (push/hurt/shield/clash)
inline constexpr DWORD kAtkBoxCount = 0x43;  // uint8 (attack boxes)
inline constexpr DWORD kScripts = 0x44;      // Script**
inline constexpr DWORD kBoxes = 0x4C;        // Box**
inline constexpr DWORD kAtkBoxes = 0x50;     // Box**
} // namespace fd_off

// FrameInfo offsets
namespace fi_off {
inline constexpr DWORD kStance = 0x0C;        // 0=stand, 1=air, 2=crouch
inline constexpr DWORD kInvulnClass = 0x0D;   // 3=strike inv, 4=throw inv
inline constexpr DWORD kNormalCancel = 0x0E;  // 0/1/2/3
inline constexpr DWORD kSpecialCancel = 0x0F; // 0/1/2/3
inline constexpr DWORD kFreeFlag = 0x11;      // 1 => actionable
} // namespace fi_off

// ============================================================================
// Runtime Session & Global Singleton
// ============================================================================

struct PendingFrameScratch {
    static constexpr size_t kMaxObserved = 48;

    bool simStepped = false;
    bool inObjColl = false;
    bool inFighterColl = false;

    uintptr_t preBody[2]{};
    bool actorAdvanced[2]{};

    bool preButtonsCaptured[2]{};
    uint8_t preButtons[2]{};

    bool superFreeze = false;

    std::array<ObservedAttack, kMaxObserved> projAttacks{};
    size_t projAttackCount = 0;

    std::array<ObservedAttack, kMaxObserved> fighterAttacks{};
    size_t fighterAttackCount = 0;

    void clearTick() noexcept {
        simStepped = false;
        inObjColl = false;
        inFighterColl = false;
        preBody[0] = preBody[1] = 0;
        actorAdvanced[0] = actorAdvanced[1] = false;
        preButtonsCaptured[0] = preButtonsCaptured[1] = false;
        preButtons[0] = preButtons[1] = 0;
        superFreeze = false;
        projAttackCount = 0;
        fighterAttackCount = 0;
    }
};

struct DeferredContacts {
    std::array<ResolvedContactEvent, TickSample::kMaxContacts> events{};
    size_t count = 0;
    bool clashRecorded = false;
    uint8_t clashSideMask = 0;

    void clear() noexcept {
        count = 0;
        clashRecorded = false;
        clashSideMask = 0;
    }

    void push(const ResolvedContactEvent& ev) noexcept {
        if (count >= TickSample::kMaxContacts) {
            return;
        }
        events[count++] = ev;
    }
};

struct TrainingSession {
    bool active = false;
    InputHistory input[2]{};
    FrameTimeline timeline{};
    CollisionSnapshot collision{};
    HitstopAttackHold hitstopHold[2]{};
    PendingFrameScratch pending{};
    DeferredContacts deferred{};

    void reset() noexcept {
        active = false;
        input[0].reset();
        input[1].reset();
        timeline.reset();
        collision.clear();
        hitstopHold[0].clear();
        hitstopHold[1].clear();
        pending.clearTick();
        deferred.clear();
    }
};

inline TrainingConfig g_config{};
inline TrainingSession g_session{};

inline DWORD g_attackDispReturn = 0;
inline DWORD g_shieldObsReturn = 0;
inline DWORD g_strikeObsReturn = 0;
inline DWORD g_throwObsReturn = 0;

// ============================================================================
// Mode Gating & Native Memory Helpers
// ============================================================================

inline bool eligible() noexcept {
    if (!mbaacc::gameImage) {
        return false;
    }
    if (mbaa::load<DWORD>(mbaacc::gameImage, mbaa::rva::menu::kScreen) != 1u) {
        return false;
    }
    if (mbaa::load<DWORD>(mbaacc::gameImage, mbaa::rva::battle::kMode) != 0x1010u) {
        return false;
    }
    if (mbaacc::online().ownsBattle() || mbaacc::isTeamActive() || mbaacc::isTeamReplayOwned() ||
        mbaacc::isTagActive() || mbaacc::g_tag.replay.playbackOwned || mbaacc::isSurvivalActive() ||
        mbaacc::inBossRush()) {
        return false;
    }
    // Strictly inside Training Mode (0x1010): allow normal (0), dummy recording (1),
    // and dummy playback (2). Non-training replays never run with mode == 0x1010.
    const DWORD rec = mbaa::load<DWORD>(mbaacc::gameImage, mbaa::rva::battle::kRecording);
    return rec <= 2u;
}

inline bool drawable() noexcept {
    if (!eligible() || mbaacc::deviceLost) {
        return false;
    }
    if (mbaacc::gameImage[rva::kPauseFlag] != 0) {
        return false;
    }
    if (mbaa::load<DWORD>(mbaacc::gameImage, rva::kHudHideFlag) != 0) {
        return false;
    }
    if (mbaa::load<DWORD>(mbaacc::gameImage, rva::kBattleLive) == 0) {
        return false;
    }
    return true;
}

inline bool stockInputEnabled() noexcept {
    return mbaacc::gameImage && mbaa::load<DWORD>(mbaacc::gameImage, rva::kInputDisplay) != 0;
}

inline bool customInputActive() noexcept {
    return g_config.dualInput || stockInputEnabled();
}

inline void clearInputHistory() noexcept {
    g_session.input[0].reset();
    g_session.input[1].reset();
}

inline CameraState readCameraState() noexcept {
    CameraState cam{};
    if (!mbaacc::gameImage) {
        return cam;
    }
    cam.x = mbaa::load<int32_t>(mbaacc::gameImage, rva::kCameraX);
    cam.y = mbaa::load<int32_t>(mbaacc::gameImage, rva::kCameraY);
    cam.zoom = sanitizeZoom(mbaa::load<float>(mbaacc::gameImage, rva::kCameraZoom));
    return cam;
}

inline void ensureConfigLoaded() noexcept {
    if (g_config.loaded) {
        return;
    }
    if (mbaacc::modDirectory[0] != 0) {
        g_config = loadConfig(mbaacc::modDirectory);
    } else {
        g_config.loaded = true;
    }
}

inline void saveConfigIfDirty() noexcept {
    if (!g_config.dirty || mbaacc::modDirectory[0] == 0) {
        return;
    }
    if (saveConfig(mbaacc::modDirectory, g_config)) {
        g_config.dirty = false;
    }
}

inline const BYTE* fighterSlotPtr(unsigned slotIndex) noexcept {
    if (!mbaacc::gameImage || slotIndex >= rva::kFighterCount) {
        return nullptr;
    }
    return mbaacc::gameImage + rva::kFighterSlots + slotIndex * rva::kFighterStride;
}

inline const BYTE* activeBody(unsigned side) noexcept {
    if (!mbaacc::gameImage || side >= 2u) {
        return nullptr;
    }
    const DWORD idx = mbaa::load<DWORD>(mbaacc::gameImage, rva::kStatsBase + side * rva::kStatsStride);
    if (idx >= rva::kFighterCount) {
        return nullptr;
    }
    const BYTE* slot = fighterSlotPtr(idx);
    if (!slot || slot[0] == 0) {
        return nullptr;
    }
    return slot + 4;
}

inline bool isPoolBodyPtr(const BYTE* body, DWORD poolRva, DWORD stride, DWORD count) noexcept {
    if (!mbaacc::gameImage || !body) {
        return false;
    }
    const uintptr_t baseAddr = reinterpret_cast<uintptr_t>(mbaacc::gameImage + poolRva) + 4u;
    const uintptr_t addr = reinterpret_cast<uintptr_t>(body);
    if (addr < baseAddr) {
        return false;
    }
    const uintptr_t diff = addr - baseAddr;
    return diff < static_cast<uintptr_t>(count) * stride && (diff % stride) == 0;
}

inline bool isFighterBodyPtr(const BYTE* body) noexcept {
    return isPoolBodyPtr(body, rva::kFighterSlots, rva::kFighterStride, rva::kFighterCount);
}

inline bool isLargeObjectBodyPtr(const BYTE* body) noexcept {
    return isPoolBodyPtr(body, rva::kLargeObjects, rva::kLargeObjStride, rva::kLargeObjCount);
}

inline uint8_t resolveOwnerSide(const BYTE* body, bool isProjectile) noexcept {
    if (!body) {
        return 0xFFu;
    }
    if (isProjectile) {
        const BYTE* owner = mbaa::load<const BYTE*>(body, body_off::kObjOwner);
        if (isFighterBodyPtr(owner)) {
            const uint8_t s = owner[body_off::kSide];
            if (s < 2u) {
                return s;
            }
        }
    }
    const uint8_t s = body[body_off::kSide];
    return s < 2u ? s : 0xFFu;
}

inline uint8_t resolveOwnerSide(const BYTE* body) noexcept {
    return body ? resolveOwnerSide(body, isLargeObjectBodyPtr(body)) : 0xFFu;
}

inline bool hasScript33(const BYTE* frameData) noexcept {
    if (!frameData) {
        return false;
    }
    const uint8_t count = frameData[fd_off::kScriptCount];
    if (count == 0 || count > 64u) {
        return false;
    }
    const BYTE* const* scripts = mbaa::load<const BYTE* const*>(frameData, fd_off::kScripts);
    if (!scripts) {
        return false;
    }
    for (uint8_t i = 0; i < count; ++i) {
        const BYTE* sc = scripts[i];
        if (sc && mbaa::load<int32_t>(sc, 0) == 0x33) {
            return true;
        }
    }
    return false;
}

inline bool evalCancelPermission(uint8_t perm, uint16_t contactFlags) noexcept {
    switch (perm) {
    case 1:
        return contactFlags != 0;
    case 2:
        return true;
    case 3:
        return (contactFlags & 2u) != 0;
    default:
        return false;
    }
}

} // namespace training
