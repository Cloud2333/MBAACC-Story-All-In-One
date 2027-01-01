#pragma once
// Story dialogue voice durations, Re-ACT audio-clocked ending captions, and text auto-wait scaling.
#include "audio_clock.h"

inline namespace mbaacc {
int reactEndingLineMarker = 0;

struct DialogueVoiceDuration {
    const char* cue;
    DWORD frames;
};

constexpr DialogueVoiceDuration dialogueDurations[] = {
#include "../../dialogue_audio.inc"
};

struct DialogueVoicePage {
    DWORD duration = 0;
    const DWORD* slot = nullptr;
    const void* sound = nullptr;
};

DialogueVoicePage dialoguePage;

void __stdcall beginDialogueVoice(const char* path) {
    dialoguePage = {};
    constexpr char prefix[] = ".\\se\\story_se\\";
    if (!path || _strnicmp(path, prefix, sizeof(prefix) - 1) != 0) {
        return;
    }
    char cue[80];
    const char* leaf = path + sizeof(prefix) - 1;
    const size_t len = strnlen_s(leaf, sizeof(cue));
    if (len == sizeof(cue)) {
        return;
    }
    memcpy(cue, leaf, len + 1);
    if (char* ext = strrchr(cue, '.')) {
        *ext = '\0';
    }
    size_t low = 0, high = _countof(dialogueDurations);
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        const int order = _stricmp(cue, dialogueDurations[mid].cue);
        if (order == 0) {
            dialoguePage.duration = dialogueDurations[mid].frames;
            return;
        }
        if (order < 0) {
            high = mid;
        } else {
            low = mid + 1;
        }
    }
}

const void* dialogueSound() {
    return gameImage ? *reinterpret_cast<const void* const*>(gameImage + 0x3D4500) : nullptr;
}

constexpr int kEndingTimeMarker = 10000;
constexpr int kLastEndingCue = 7200;

constexpr bool isReactEndingTrack(int track) noexcept {
    return track >= 103 && track <= 120;
}

struct EndingAudioClock {
    BgmCursor cursor;
    DWORD sampledTick = 0, audioTick = 0;
    DWORD lastGoodTick = 0;
    int track = 0;
};

EndingAudioClock endingClock;

void resetArcadeDialogueState() noexcept {
    reactEndingLineMarker = 0;
    dialoguePage = {};
    endingClock = {};
}

DWORD storyTick() {
    return gameImage ? *reinterpret_cast<const DWORD*>(gameImage + 0x3CF17C) : 0;
}

void __stdcall beginStoryBgm(int track) {
    reactEndingLineMarker = 0;
    endingClock = {};
    if (g_storyEdition != 2 || !isReactEndingTrack(track) || !isArcadeMode()) {
        return;
    }
    endingClock.sampledTick = storyTick();
    endingClock.lastGoodTick = endingClock.sampledTick;
    endingClock.track = track;
}

DWORD endingPlaybackTick() {
    auto& clock = endingClock;
    const DWORD tick = storyTick();
    const DWORD elapsed = tick - clock.sampledTick;
    clock.sampledTick = tick;
    // Story frame counters may reset. Never turn a backwards step into a
    // multi-billion-frame wait skip. Use frames only while sound is absent.
    const DWORD fallback = clock.audioTick + (elapsed <= kLastEndingCue ? elapsed : 0);
    auto& cursor = clock.cursor;
    auto* previous = cursor.buffer;
    const DWORD gap = tick - clock.lastGoodTick;
    if (!gameImage || *reinterpret_cast<const int*>(gameImage + 0x3CF218) != clock.track ||
        !cursor.sample(gap <= kLastEndingCue ? gap : 0)) {
        clock.audioTick = fallback;
        return fallback;
    }
    if (previous && previous != cursor.buffer) {
        // A replacement ring's position has no relation to the old origin.
        // Keep the current timestamp and count subsequent play-cursor deltas.
        cursor.playedBytes = (uint64_t(fallback) * cursor.bytesPerSecond + 59) / 60;
    }
    clock.lastGoodTick = tick;
    const DWORD played = cursor.time(60);
    if (played > clock.audioTick) {
        clock.audioTick = played;
    }
    return clock.audioTick;
}

bool hasEndingTime(int marker) {
    return marker <= -kEndingTimeMarker && marker >= -kEndingTimeMarker - kLastEndingCue;
}

BOOL __stdcall waitForEndingTimestamp(int marker) {
    if (!gameImage || !endingClock.track || g_storyEdition != 2 || !hasEndingTime(marker)) {
        return FALSE;
    }
    if (endingPlaybackTick() < static_cast<DWORD>(-marker - kEndingTimeMarker)) {
        return TRUE;
    }
    *reinterpret_cast<int*>(gameImage + kStoryWaitRva) = 0;
    return FALSE;
}

bool timedReactEndingLine(const DWORD* slot) {
    return gameImage && reactEndingLineMarker && g_storyEdition == 2 &&
           *reinterpret_cast<const DWORD*>(gameImage + 0x3CDD04) == 4 &&
           reinterpret_cast<const BYTE*>(slot) == gameImage + 0x3CDDC4 + 4 * 0x58;
}

BOOL __stdcall prepareEndingLine(int slot, int marker) {
    reactEndingLineMarker = 0;
    if (!gameImage || slot != 4 || g_storyEdition != 2 || !isArcadeMode() ||
        !(hasEndingTime(marker) || (marker < 0 && marker >= -900))) {
        return FALSE;
    }
    const int track = *reinterpret_cast<const int*>(gameImage + 0x3CF218);
    if (!isReactEndingTrack(track) || (hasEndingTime(marker) && endingClock.track != track)) {
        return FALSE;
    }
    reactEndingLineMarker = marker;
    return TRUE;
}

void __stdcall bindDialogueVoice(const DWORD* slot) {
    if (!dialoguePage.duration || dialoguePage.slot || !slot || !slot[4] || !gameImage) {
        return;
    }
    const DWORD side = *reinterpret_cast<const DWORD*>(gameImage + 0x3CDD04);
    if (side > 1 || reinterpret_cast<const BYTE*>(slot) != gameImage + 0x3CDDC4 + side * 0x58) {
        return;
    }
    const void* sound = dialogueSound();
    if (sound) {
        dialoguePage.slot = slot;
        dialoguePage.sound = sound;
    }
}

DWORD __stdcall computeDialogueWaitLimit(const DWORD* slotState) {
    if (timedReactEndingLine(slotState)) {
        const DWORD end = static_cast<DWORD>(-reactEndingLineMarker);
        const DWORD wait = hasEndingTime(reactEndingLineMarker)
                               ? (endingPlaybackTick() >= end - kEndingTimeMarker ? 0 : 0x7FFFFFFF)
                               : end;
        return 0x80000000u | wait;
    }
    if (gameImage && dialoguePage.slot == slotState && dialoguePage.sound &&
        dialoguePage.sound == dialogueSound()) {
        return 30;
    }
    // Stock waits only 120 frames (2.0s) when a line has no voice; scale cleanly with text length.
    const DWORD chars = slotState ? slotState[4] : 0;
    if (chars >= 40u) {
        return 480u;
    }
    if (chars <= 16u) {
        return 270u;
    }
    return 120u + chars * 9u;
}
} // namespace mbaacc
