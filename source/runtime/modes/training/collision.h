#pragma once
// World-to-screen collision box projection, clipping, classification, and draw-order sorting.

#include "state.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>

namespace training {

// ============================================================================
// Native 0x0700E0 Collision Transform & 0x0A1F20 Zoomed Screen Projection
// ============================================================================

inline bool isEmptyBox(const Box& b) noexcept {
    return b.x1 == b.x2 || b.y1 == b.y2;
}

inline int boxScaleFactor(int16_t scaleFlag) noexcept {
    return scaleFlag == 0 ? 2 : 1;
}

inline float sanitizeZoom(float zoom) noexcept {
    if (!std::isfinite(zoom) || zoom < 0.05f || zoom > 16.0f) {
        return 1.0f;
    }
    return zoom;
}

struct CameraProjection {
    float camX{};
    float camY{};
    float zoom = 1.0f;
};

inline CameraProjection makeCameraProjection(const CameraState& cam) noexcept {
    return {static_cast<float>(cam.x) / 128.0f, static_cast<float>(cam.y) / 128.0f,
            sanitizeZoom(cam.zoom)};
}

// Reproduces MBAA.exe 0x0A1F20 + 0x071296 zoomed world-to-640x480 render projection.
inline ScreenRect projectScreenRect(const BodyGeom& g, int16_t scaleFlag, const Box& box,
                                    const CameraProjection& proj) noexcept {
    int lx1 = box.x1;
    int lx2 = box.x2;
    int ly1 = box.y1;
    int ly2 = box.y2;
    if (g.facing) {
        lx1 = -lx1;
        lx2 = -lx2;
    }
    int64_t wx = g.x;
    int64_t wy = g.y;
    if (g.thrown) {
        wx += g.throwX;
        wy += g.throwY;
    }
    const int scale = boxScaleFactor(scaleFlag);
    const float ox = static_cast<float>(wx >> 7);
    const float oy = static_cast<float>(wy >> 7);
    const float px1 = ox + static_cast<float>(lx1 * scale);
    const float px2 = ox + static_cast<float>(lx2 * scale);
    const float py1 = oy + static_cast<float>(ly1 * scale);
    const float py2 = oy + static_cast<float>(ly2 * scale);

    float sx1 = px1;
    float sx2 = px2;
    float sy1 = py1;
    float sy2 = py2;
    if (!g.noCamera) {
        sx1 = 320.0f + (px1 - proj.camX) * proj.zoom;
        sx2 = 320.0f + (px2 - proj.camX) * proj.zoom;
        sy1 = 432.0f + (py1 - proj.camY) * proj.zoom;
        sy2 = 432.0f + (py2 - proj.camY) * proj.zoom;
    }
    return {(std::min)(sx1, sx2), (std::min)(sy1, sy2), (std::max)(sx1, sx2),
            (std::max)(sy1, sy2)};
}

inline ScreenRect projectScreenRect(const BodyGeom& g, int16_t scaleFlag, const Box& box,
                                    const CameraState& cam) noexcept {
    return projectScreenRect(g, scaleFlag, box, makeCameraProjection(cam));
}

struct ClippedRect {
    int x{};
    int y{};
    int w{};
    int h{};
    bool valid{};
};

inline ClippedRect clipToLogicalScreen(const ScreenRect& r, int screenW = 640,
                                       int screenH = 480) noexcept {
    if (screenW <= 0 || screenH <= 0 || !std::isfinite(r.l) || !std::isfinite(r.t) ||
        !std::isfinite(r.r) || !std::isfinite(r.b)) {
        return {};
    }
    const float maxW = static_cast<float>(screenW);
    const float maxH = static_cast<float>(screenH);
    // Clamp in float space before std::lround so huge off-screen coords never overflow 32-bit long.
    const int x1 = static_cast<int>(std::lround(std::clamp(r.l, 0.0f, maxW)));
    const int y1 = static_cast<int>(std::lround(std::clamp(r.t, 0.0f, maxH)));
    const int x2 = static_cast<int>(std::lround(std::clamp(r.r, 0.0f, maxW)));
    const int y2 = static_cast<int>(std::lround(std::clamp(r.b, 0.0f, maxH)));
    if (x2 <= x1 || y2 <= y1) {
        return {};
    }
    return {x1, y1, x2 - x1, y2 - y1, true};
}

// ============================================================================
// Pure Fighter & Attack Box Classification (MBAA.exe boxes[] index semantics)
// ============================================================================

inline BoxKind classifyHurtbox(bool strikeInvuln, bool throwInvuln, bool armor) noexcept {
    if (strikeInvuln && throwInvuln) {
        return BoxKind::HurtFullInvuln;
    }
    if (strikeInvuln) {
        return BoxKind::HurtStrikeInvuln;
    }
    if (throwInvuln) {
        return BoxKind::HurtThrowInvuln;
    }
    if (armor) {
        return BoxKind::HurtArmor;
    }
    return BoxKind::Hurt;
}

struct FighterBoxInput {
    int16_t scaleFlag{};
    BodyGeom geom{};
    bool pushInactive = false;
    bool strikeInvuln = false;
    bool throwInvuln = false;
    bool armor = false;
    bool shieldActive = false;
    uint8_t boxCount = 0;
    const Box* const* boxes = nullptr; // FrameData + 0x4C
};

inline void collectFighterBoxes(CollisionSnapshot& out, const FighterBoxInput& in) noexcept {
    if (!in.boxes || in.boxCount == 0) {
        return;
    }
    const auto emit = [&](const Box* box, BoxKind kind, bool dim) {
        if (!box || isEmptyBox(*box)) {
            return;
        }
        DrawBox db{};
        db.kind = kind;
        db.dim = dim;
        db.scaleFlag = in.scaleFlag;
        db.geom = in.geom;
        db.localBox = *box;
        out.push(db);
    };

    // Index 0: Pushbox (0xC5DBD, 0xC6D32).
    emit(in.boxes[0], BoxKind::Push, in.pushInactive);

    // Indices 1..8: Hurtboxes (native loop strictly caps at pointer offset 0x24 -> index 8).
    const BoxKind hurtKind = classifyHurtbox(in.strikeInvuln, in.throwInvuln, in.armor);
    const unsigned hurtLimit = std::min<unsigned>(in.boxCount, 9u);
    for (unsigned i = 1u; i < hurtLimit; ++i) {
        emit(in.boxes[i], hurtKind, false);
    }

    // Index 9: Dedicated Shield box (0xBF793..0xBF7A8, 0xC2BD4..0xC2BE1).
    if (in.shieldActive && in.boxCount > 9u) {
        emit(in.boxes[9], BoxKind::Shield, false);
    }

    // Index 11: Dedicated Clash box (0xC7274..0xC727D, 0xC73A1..0xC73AE).
    // Index 10 and indices 12+ are intentionally excluded from ordinary hurtboxes.
    if (in.boxCount > 11u) {
        emit(in.boxes[11], BoxKind::Clash, false);
    }
}

inline void collectObservedAttack(CollisionSnapshot& out, const ObservedAttack& atk) noexcept {
    const BoxKind kind = atk.isProjectile
                             ? (atk.isThrow ? BoxKind::ProjectileThrow : BoxKind::ProjectileStrike)
                             : (atk.isThrow ? BoxKind::Throw : BoxKind::Strike);
    const unsigned count =
        std::min<unsigned>(atk.boxCount, static_cast<unsigned>(ObservedAttack::kMaxBoxes));
    for (unsigned i = 0; i < count; ++i) {
        const Box& box = atk.boxes[i];
        if (isEmptyBox(box)) {
            continue;
        }
        DrawBox db{};
        db.kind = kind;
        db.contact = atk.contact;
        db.scaleFlag = atk.scaleFlag;
        db.geom = atk.geom;
        db.localBox = box;
        out.push(db);
    }
}

// Stable in-place sort so Push < Hurt < Shield/Clash < Projectiles < Strike/Throw draw on top
// without heap allocation inside the per-frame battle-post path.
inline void sortSnapshotBoxes(CollisionSnapshot& out) noexcept {
    for (size_t i = 1; i < out.count; ++i) {
        if (static_cast<uint8_t>(out.boxes[i - 1].kind) <=
            static_cast<uint8_t>(out.boxes[i].kind)) {
            continue;
        }
        const DrawBox key = out.boxes[i];
        const uint8_t keyKind = static_cast<uint8_t>(key.kind);
        size_t j = i;
        while (j > 0 && static_cast<uint8_t>(out.boxes[j - 1].kind) > keyKind) {
            out.boxes[j] = out.boxes[j - 1];
            --j;
        }
        out.boxes[j] = key;
    }
}

} // namespace training
