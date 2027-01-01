#pragma once
// Shared BGM loop overrides, story-edition switching, native stage queueing, and DirectSound BGM clock.
#include "../session.h"

inline namespace mbaacc {
void setBgmLoopEntry(int trackId, DWORD isLoop, double loopPos) {
    if (!gameImage || trackId < 0 || trackId >= 128) {
        return;
    }
    BYTE* entry = gameImage + 0x3CF220 + static_cast<size_t>(trackId) * 0x30;
    *reinterpret_cast<DWORD*>(entry + 0x04) = isLoop;
    *reinterpret_cast<double*>(entry + 0x08) = loopPos;
}

void setSharedBgmLoop(int track, int edition) {
    if (track == 28) {
        setBgmLoopEntry(track, 1, edition == 1 ? 10.194 : 8.020);
    } else if (track == 98) {
        setBgmLoopEntry(track, 1, edition == 1 ? 2.776 : edition == 2 ? 0.0 : 1.776);
    } else if (track == 99) {
        setBgmLoopEntry(track, 1, edition == 1 ? 1.610 : edition == 2 ? 0.0 : 5.481);
    }
}

void resetArcadeDialogueState() noexcept;

void setStoryEdition(int edition) {
    resetPrebattle();
    resetArcadeDialogueState();
    g_localBossOwner = LocalBossOwner::None;
    resetBossRush();
    // The native loader caches the previous DAT path, but two editions can
    // now resolve that same relative path to different archives.
    if (gameImage && g_storyEdition != edition) {
        gameImage[0x3B63D0] = '\0';
    }
    g_storyEdition = edition;
    vsSelected = false;
    g_resetArcadeRouteOnNextSelect = false;
}

bool queueNativeStage(unsigned stage) {
    if (!gameImage) {
        return false;
    }
    const auto queue = gameImage + kQueueStageLoad;
    int queued;
    __asm {
        mov ecx, stage
        push 0
        call queue
        add esp, 4
        mov queued, eax
    }
    return queued != 0;
}

IDirectSoundBuffer* hostBgmBuffer() {
    if (!gameImage) {
        return nullptr;
    }
    const auto* stream = *reinterpret_cast<const BYTE* const*>(gameImage + kBgmStream);
    if (!stream || *reinterpret_cast<const int*>(stream + 0x54) != 2) {
        return nullptr;
    }
    auto* buffers = *reinterpret_cast<IDirectSoundBuffer* const* const*>(stream + 4);
    return buffers ? buffers[0] : nullptr;
}

struct BgmCursor {
    IDirectSoundBuffer* buffer = nullptr;
    DWORD bufferBytes = 0, bytesPerSecond = 0, previous = 0;
    uint64_t playedBytes = 0;

    bool sample(DWORD gapTicks = 0) {
        auto* playing = hostBgmBuffer();
        DWORD status = 0, cursor = 0;
        if (!playing || FAILED(playing->GetStatus(&status)) || !(status & DSBSTATUS_PLAYING) ||
            FAILED(playing->GetCurrentPosition(&cursor, nullptr))) {
            return false;
        }
        if (buffer != playing) {
            DSBCAPS caps{};
            caps.dwSize = sizeof(caps);
            WAVEFORMATEX format{};
            if (FAILED(playing->GetCaps(&caps)) ||
                FAILED(playing->GetFormat(&format, sizeof(format), nullptr)) ||
                cursor >= caps.dwBufferBytes || !format.nAvgBytesPerSec) {
                return false;
            }
            buffer = playing;
            bufferBytes = caps.dwBufferBytes;
            bytesPerSecond = format.nAvgBytesPerSec;
            // The first poll can follow an entire XH transition. The play
            // cursor already includes those samples, even on a fresh BP.
            previous = cursor;
            playedBytes = cursor;
            return true;
        }
        if (cursor >= bufferBytes) {
            return false;
        }
        const uint64_t expected = uint64_t(gapTicks) * bytesPerSecond / 60;
        if (expected >= bufferBytes / 2) {
            // More than half a ring between successful ED polls. Unwrap
            // the measured delta to the lap nearest the elapsed frame count.
            uint64_t delta = (uint64_t(bufferBytes) + cursor - previous) % bufferBytes;
            if (expected > delta) {
                delta += ((expected - delta + bufferBytes / 2) / bufferBytes) * bufferBytes;
            }
            playedBytes += delta;
        } else if (cursor >= previous) {
            playedBytes += cursor - previous;
        } else if (previous - cursor > bufferBytes / 2) {
            playedBytes += uint64_t(bufferBytes) - previous + cursor;
        } else {
            cursor = previous;
        }
        previous = cursor;
        return true;
    }

    DWORD time(unsigned unitsPerSecond) const {
        return bytesPerSecond ? static_cast<DWORD>(playedBytes * unitsPerSecond / bytesPerSecond)
                              : 0;
    }
};
} // namespace mbaacc
