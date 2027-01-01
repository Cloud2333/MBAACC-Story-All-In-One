#pragma once
// Heroine12 player asset & hub types: Screen enum, PalaceInfo, StoryParagraph, CachedBitmap, and skip gate.

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

#pragma comment(lib, "gdiplus.lib")

namespace heroine12 {

inline constexpr CLSID PngEncoder{
    0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0, 0, 0xf8, 0x1e, 0xf3, 0x2e}};

enum class Screen {
    Title,
    Story,
    Characters,
    Clock,
    Chapter,
};

struct PalaceInfo {
    int id = 1;
    std::wstring buttonFile, heading, subtitle;
    bool hasBattle = false;
    int clockX = 0; // original 1102x832 coords
    int clockY = 0;
};

struct StoryParagraph {
    std::string style;
    std::wstring text;
};

struct CachedBitmap {
    std::vector<std::unique_ptr<Gdiplus::Bitmap>> frames;
    std::vector<unsigned> delaysMs;
    unsigned totalDurationMs = 0;
    int width = 0;
    int height = 0;
    int inkTop = -1;
    int inkBottom = -1;

    size_t frameIndex(unsigned tickMs) const {
        if (frames.size() <= 1) {
            return 0;
        }
        if (totalDurationMs > 0 && delaysMs.size() == frames.size()) {
            unsigned t = tickMs % totalDurationMs;
            for (size_t i = 0; i < frames.size(); ++i) {
                if (t < delaysMs[i]) {
                    return i;
                }
                t -= delaysMs[i];
            }
            return frames.size() - 1;
        }
        return (tickMs / 600u) % frames.size();
    }

    Gdiplus::Bitmap* frameAt(unsigned tickMs) const {
        return frames.empty() ? nullptr : frames[frameIndex(tickMs)].get();
    }
};

// Fast-forward skip gate for Ctrl / sustained Right hold.
struct InputEdges {
    bool skipArmed = false;
    ULONGLONG rightSince = 0;

    void reset() {
        *this = InputEdges{};
    }

    bool fastForward(bool ctrl, bool right, bool allowed, ULONGLONG now) {
        if (!allowed || (!ctrl && !right)) {
            skipArmed = !ctrl && !right;
            rightSince = 0;
            return false;
        }
        if (!skipArmed) {
            return false;
        }
        if (!right) {
            rightSince = 0;
        } else if (!rightSince) {
            rightSince = now;
        }
        return ctrl || (rightSince && now >= rightSince && now - rightSince >= 350);
    }
};

} // namespace heroine12
