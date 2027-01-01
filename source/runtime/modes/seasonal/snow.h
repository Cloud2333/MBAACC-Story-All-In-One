#pragma once
// Christmas menu snowflake particle simulation matching Arcade's original x87 evaluation.
#include "calendar.h"

namespace seasonal_menu::detail {
struct Flake {
    float x, y, vx, vy;
    int w, h;

    void respawn(Random& rng) noexcept {
        x = float(rng.next() % 640);
        y = float(-double(rng.next() % 6400) * double(0.1f) - 32.0);
    }

    void start(Random& rng) noexcept {
        respawn(rng);
        // Match AC's x87 evaluation with the original binary32 constants.
        vx = float(0.5 - double(rng.next() % 100) * double(0.01f));
        vy = float(1.0 + double(rng.next() % 100) * double(0.01f));
        w = h = 8 + int(rng.next() % 12);
    }

    void step(Random& rng) noexcept {
        const double nx = double(x) + vx, ny = double(y) + vy;
        // 4187A5 compares against -640. There is no positive-X wrap.
        if (ny > 480 || nx < -32) {
            respawn(rng);
        } else {
            x = float(nx);
            y = float(ny);
        }
    }

    int left() const noexcept {
        return int(x) - w / 2;
    }

    int top() const noexcept {
        return int(y) - h / 2;
    }

    unsigned gray() const noexcept {
        return 64u + 16u * unsigned(w - 8);
    }
};

static_assert(sizeof(Flake) == 24);

struct Snow {
    std::array<Flake, 100> pool{};
    bool submitted{};

    void start(Random& rng) noexcept {
        for (auto& f : pool) {
            f.start(rng);
        }
        submitted = false;
    }

    // Positions remain the old centers for all draws in a dispatch. Consume
    // the visible frame once at the next tick, even when all flakes were offscreen.
    void advance(Random& rng) noexcept {
        if (!submitted) {
            return;
        }
        for (auto& f : pool) {
            f.step(rng);
        }
        submitted = false;
    }
};

inline float unit(float value) noexcept {
    return !(value > 0) ? 0.f : value < 1.f ? value : 1.f;
}

inline unsigned snowAlpha(const Flake& f, unsigned alpha, bool underLabel) noexcept {
    const float u = unit(float(int(f.x) - 180) / 70.f);
    const float v = unit(float(384 - int(f.y)) / 20.f);
    const float weight = (.12f + .60f * u) * (.5f + .5f * v);
    return unsigned(float(alpha) * (underLabel ? (std::min)(weight, .12f) : weight) + .5f);
}
} // namespace seasonal_menu::detail
