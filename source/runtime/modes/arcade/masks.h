#pragma once
// Direct alpha-blended Continue, Story Dialogue, Victory, and Ending mask hooks (bypassing stock blur targets).
#include "../session.h"

inline namespace mbaacc {
DWORD scaleMaskAlpha(DWORD color, float rawOpacity) noexcept {
    const float opacity = rawOpacity < 1.0f ? rawOpacity : 1.0f;
    const DWORD alpha = static_cast<DWORD>((color >> 24) * opacity + 0.5f);
    return (alpha << 24) | (color & 0x00FFFFFF);
}

void drawDirectMask(void* texture, const int* box, bool& logged, const char* message) {
    {
        i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
        drawQuad(texture, box);
    }
    if (!logged && modDirectory[0]) {
        logged = true;
        logLine(message);
    }
}

void __stdcall drawContinueMask(DWORD tint) {
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    const DWORD alpha = 0xFF - (tint & 0xFF);
    const mbaa::Quad box = {0, 0, 640, 480, 0, 0, 0, 0, static_cast<int>(alpha << 24), 0, 0x320};
    drawDirectMask(nullptr, box, continueMaskLogged, "Direct continue background shade drawn\r\n");
}

int drawTexturedBloomMask(const DialogueBloomDraw* draw, DWORD textureRva, int expectedLayer,
                          bool skipFillPass, bool fixMirroredTail, bool& logged,
                          const char* message) {
    auto* texture = *reinterpret_cast<void**>(gameImage + textureRva);
    constexpr int kPrepareBlur = 1;
    constexpr int kCompositeBlur = 2;
    constexpr int kFillBlur = 3;
    const bool validPass =
        draw && (draw->pass == kPrepareBlur || draw->pass == kCompositeBlur ||
                 (skipFillPass && draw->pass == kFillBlur));
    if (!validPass || !texture || draw->layer != expectedLayer || draw->drawContext ||
        (draw->pass == kCompositeBlur && draw->texture != texture)) {
        return originalDialogueBloom(draw);
    }
    // The original bloom call returns with the queued shader selector cleared.
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    if (draw->pass != kCompositeBlur || !(draw->opacity > 0.0f)) {
        return 1;
    }

    // Use the authored frame alpha directly, without the dialogue blur targets.
    // The negative source width flips the speech-tail segment in the stock dialogue layout.
    const bool mirrored = fixMirroredTail && draw->sourceWidth < 0;
    const int sourceX = draw->sourceX - (mirrored ? 1 : 0);
    const int sourceWidth = draw->sourceWidth + (mirrored ? 1 : 0);
    const DWORD color = scaleMaskAlpha(draw->color, draw->opacity);
    const mbaa::Quad box = {draw->x,
                            draw->y,
                            draw->width,
                            draw->height,
                            sourceX,
                            draw->sourceY,
                            sourceWidth,
                            draw->sourceHeight,
                            static_cast<int>(color),
                            0,
                            draw->layer};
    drawDirectMask(texture, box, logged, message);
    return 1;
}

int __fastcall drawDialogueMask(const DialogueBloomDraw* draw) {
    return drawTexturedBloomMask(draw, kDialogueMaskTexture, 0x2CC, false, true,
                                 dialogueMaskLogged, "Direct story dialogue mask drawn\r\n");
}

int __fastcall drawVictoryMask(const DialogueBloomDraw* draw) {
    constexpr int kPrepareBlur = 1;
    constexpr int kTintBlur = 3;
    constexpr DWORD kTint = 0xFF808080;
    if (!draw || draw->layer != 0x23C || draw->drawContext || draw->texture ||
        draw->color != kTint || (draw->pass != kPrepareBlur && draw->pass != kTintBlur)) {
        return originalDialogueBloom(draw);
    }
    *reinterpret_cast<DWORD*>(gameImage + kQueuedEffect) = 0;
    if (draw->pass == kPrepareBlur || !(draw->opacity > 0.0f)) {
        return 1;
    }
    // Alpha-blended black leaves the same RGB gain as the stock gray tint while preserving fade opacity.
    const float opacity = draw->opacity < 1.0f ? draw->opacity : 1.0f;
    const DWORD alpha = static_cast<DWORD>((0xFF - (kTint & 0xFF)) * opacity + 0.5f);
    const int shade = static_cast<int>(alpha << 24);
    const mbaa::Quad box = {draw->x, draw->y, draw->width, draw->height, 0, 0, 0,
                            0,       shade,   0,           draw->layer};
    drawDirectMask(nullptr, box, victoryMaskLogged, "Direct victory dialogue mask drawn\r\n");
    return 1;
}

int __fastcall drawEndingMask(const DialogueBloomDraw* draw) {
    return drawTexturedBloomMask(draw, kEndingMaskTexture, 1, true, false, endingMaskLogged,
                                 "Direct ending dialogue mask drawn\r\n");
}
} // namespace mbaacc
