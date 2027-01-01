#pragma once
#include "../session.h"

// Lean, 60 FPS animated MBAC Ver.B and Re-ACT Character Select background renderer.
// Uses MBAA.exe's native texture loader (0x519D30, caller-cleanup) and layered quad queue
// (0x46C160), leaving MBAACC's crisp portraits, symmetric grid, Chinese nameplates, pixel
// fighters, Moon/Color selector, and fade curtains cleanly on top.

namespace edition_ui {

inline void uiQuad(void* tex, int x, int y, int w, int h, int sx, int sy, int sw, int sh,
                   DWORD color, int layer, BYTE blend = 1) {
    const int box[] = {x, y, w, h, sx, sy, sw, sh, static_cast<int>(color), 0, layer};
    // 0x1CB62E is D3D filter (set by ScopedSpriteState); 0x1CB62F is blend (1=Alpha, 2=Additive).
    gameImage[0x1CB62F] = blend;
    i18n::drawHostQuad(gameImage, tex, box);
}

inline void uiRect(int x, int y, int w, int h, DWORD color, int layer, BYTE blend = 1) {
    uiQuad(nullptr, x, y, w, h, 0, 0, 0, 0, color, layer, blend);
}

inline float clamp01(float v) {
    return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v);
}

inline DWORD argb(float a, BYTE r = 255, BYTE g = 255, BYTE b = 255) {
    const DWORD aa = static_cast<DWORD>(clamp01(a) * 255.0f + 0.5f);
    return (aa << 24) | (static_cast<DWORD>(r) << 16) | (static_cast<DWORD>(g) << 8) | b;
}

struct CssBgTextures {
    bool mbacAttempted = false;
    bool reactAttempted = false;
    void* mbacBg00 = nullptr;
    void* mbacBg01 = nullptr;
    void* mbacBg02 = nullptr;
    void* mbacBg03 = nullptr;
    void* mbacBg04 = nullptr;
    void* mbacSel00 = nullptr;
    void* reactTitleBg = nullptr;
};

inline CssBgTextures g_cssTex;

inline DWORD g_cssTick = 0;

// Retry missing handles once per visit, without reloading successful textures.
inline void beginCssVisit() noexcept {
    g_cssTex.mbacAttempted = g_cssTex.reactAttempted = false;
    g_cssTick = 0;
}

inline void ensureMbacBg() {
    if (g_cssTex.mbacAttempted || !gameImage) {
        return;
    }
    g_cssTex.mbacAttempted = true;
    const auto load = [](void*& texture, const char* path) {
        if (!texture) {
            texture = i18n::nativeTexture(path, 0, 0);
        }
    };
    load(g_cssTex.mbacBg00, ".\\ui_mbac\\c_sel_bg00");
    load(g_cssTex.mbacBg01, ".\\ui_mbac\\c_sel_bg01");
    load(g_cssTex.mbacBg02, ".\\ui_mbac\\c_sel_bg02");
    load(g_cssTex.mbacBg03, ".\\ui_mbac\\c_sel_bg03");
    load(g_cssTex.mbacBg04, ".\\ui_mbac\\c_sel_bg04");
    load(g_cssTex.mbacSel00, ".\\ui_mbac\\c_sel00");
}

inline void ensureReactBg() {
    if (g_cssTex.reactTitleBg || g_cssTex.reactAttempted || !gameImage) {
        return;
    }
    g_cssTex.reactAttempted = true;
    g_cssTex.reactTitleBg = i18n::nativeTexture(".\\ui_react\\title_bg", 0, 0);
}

inline void drawMbacCssBg(float fade) {
    ensureMbacBg();
    const float t = static_cast<float>(g_cssTick) / 60.0f;
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);

    const int zoom = static_cast<int>(10.0f * sinf(t * 1.1f));
    uiRect(0, 0, 640, 480, argb(fade, 2, 6, 14), 0x100);
    if (g_cssTex.mbacBg02) {
        uiQuad(g_cssTex.mbacBg02, -zoom, -zoom, 640 + zoom * 2, 480 + zoom * 2, 0, 0, 512, 512,
               argb(fade, 255, 255, 255), 0x101);
    }
    if (g_cssTex.mbacBg04) {
        const int sz = 270 + static_cast<int>(28.0f * pulse);
        uiQuad(g_cssTex.mbacBg04, 320 - sz / 2, 215 - sz / 2, sz, sz, 0, 0, 256, 256,
               argb(fade * (0.28f + 0.16f * pulse), 160, 235, 255), 0x102, 2);
    }
    if (g_cssTex.mbacBg03) {
        const int ox = static_cast<int>(6.0f * cosf(t * 1.3f));
        const int oy = static_cast<int>(6.0f * sinf(t * 1.3f));
        uiQuad(g_cssTex.mbacBg03, 64 + ox, -16 + oy, 512, 512, 0, 0, 512, 512,
               argb(fade * 0.72f, 255, 255, 255), 0x104);
    }
    if (g_cssTex.mbacBg00) {
        uiQuad(g_cssTex.mbacBg00, 0, 0, 512, 480, 0, 0, 512, 480, argb(fade * 0.90f, 255, 255, 255),
               0x106);
    }
    if (g_cssTex.mbacBg01) {
        uiQuad(g_cssTex.mbacBg01, 512, 0, 128, 480, 0, 0, 128, 480,
               argb(fade * 0.90f, 255, 255, 255), 0x106);
    }
    if (g_cssTex.mbacSel00) {
        const int rSz = 128 + static_cast<int>(10.0f * pulse);
        uiQuad(g_cssTex.mbacSel00, 320 - rSz / 2, 175 - rSz / 2, rSz, rSz, 348, 88, 164, 164,
               argb(fade * (0.28f + 0.18f * pulse), 255, 110, 130), 0x109, 2);
    }
}

inline void drawReactCssBg(float fade) {
    ensureReactBg();
    const float t = static_cast<float>(g_cssTick) / 60.0f;
    const float pulse = 0.5f + 0.5f * sinf(t * 2.6f);

    const int zoom = static_cast<int>(8.0f * sinf(t * 0.9f));
    uiRect(0, 0, 640, 480, argb(fade, 18, 2, 4), 0x100);
    if (g_cssTex.reactTitleBg) {
        uiQuad(g_cssTex.reactTitleBg, -zoom, -zoom, 640 + zoom * 2, 480 + zoom * 2, 0, 0, 512, 480,
               argb(fade * 0.92f, 255, 255, 255), 0x101);
    }
    uiRect(0, 0, 640, 480, argb(fade * (0.24f + 0.08f * pulse), 20, 0, 4), 0x103);
}

inline void __stdcall drawEditionCss() {
    if (!gameImage) {
        return;
    }
    ++g_cssTick;
    float fade = *reinterpret_cast<const float*>(gameImage + 0x3D8CFC);
    if (!(fade >= 0.0f) || fade > 1.0f) {
        fade = 1.0f;
    }

    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    if (g_storyEdition == 1) {
        drawMbacCssBg(fade);
    } else if (g_storyEdition == 2) {
        drawReactCssBg(fade);
    }
}

} // namespace edition_ui
