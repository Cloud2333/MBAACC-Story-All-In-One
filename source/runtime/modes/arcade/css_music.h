#pragma once
// Randomized CSS music selection across base, legacy edition, and bonus tracks for offline extended modes.
#include "../tag/session.h"

inline namespace mbaacc {
struct CssMusic {
    unsigned track;
    const char* mode;
    const char* stem;
};

CssMusic selectCssMusic() noexcept {
    static constexpr CssMusic choices[] = {{99, "base", "bgmme99"},   {99, "mbac", "bgmme99"},
                                           {99, "react", "bgmme99"},  {122, "base", "mb02_css"},
                                           {123, "base", "mbaa_css"}, {124, "base", "uni_css"}};
    // Separate from gameplay/replay RNG. Xorshift32 covers 1..UINT32_MAX.
    static thread_local uint32_t state = 0, last = 6;
    if (!state) {
        LARGE_INTEGER t{};
        QueryPerformanceCounter(&t);
        state = t.LowPart ^ GetCurrentProcessId() ^ GetTickCount();
        if (!state) {
            state = 0x9E3779B9u;
        }
    }
    const uint32_t count = last == 6 ? 6 : 5;
    do {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
    } while (state > UINT32_MAX - UINT32_MAX % count);
    const uint32_t index = (state - 1) % count;
    last = index + (index >= last ? 1u : 0u);
    return choices[last];
}

bool ownsCssMusic() noexcept {
    if (!offlineBattleContext() || battleWord(kVnCurrentScreen) != 20 ||
        gameImage[kVnMenuInitFlag] != 1 || g_storyEdition || i18n::resolveContext.forceStock ||
        battleWord(mbaa::rva::battle::kRecording) == 2 || isTeamReplayOwned() ||
        g_tag.replay.browserOwned || g_tag.replay.playbackOwned) {
        return false;
    }
    const DWORD mode = battleWord(mbaa::rva::battle::kMode);
    return (mode == 0x10 && (isSurvivalCssActive() || giant_attack::cssActive())) ||
           (mode == 0x101 && isTagCssActive()) ||
           (mode == team::kTeamBattleMode && isTeamCssActive());
}

int __fastcall cssBgmLoadHook(unsigned track) {
    const auto load = reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage + kStoryBgmTarget);
    if (track != 99 || !ownsCssMusic()) {
        return load(track);
    }
    const auto snap = i18n::current();
    if (!snap || !snap->catalog) {
        return load(track);
    }
    const auto pick = selectCssMusic();
    const auto play = [&](const CssMusic& entry) {
        const BYTE* row = gameImage + kBgmTable + entry.track * 0x30;
        if (entry.track != 99 && (!*reinterpret_cast<const DWORD*>(row) ||
                                  _strnicmp(reinterpret_cast<const char*>(row + 16), entry.stem,
                                            strlen(entry.stem) + 1))) {
            return 0;
        }
        // base #99 has no OGG override. Keep mediaWasOpened enabled so the
        // decoder sees the AACC loop even immediately after a legacy track.
        i18n::ScopedResolveMode scope(snap, entry.mode);
        return load(entry.track);
    };
    BYTE* loop = gameImage + kBgmTable + 99 * 0x30 + 4;
    BYTE saved[12];
    memcpy(saved, loop, sizeof(saved));
    int loaded = play(pick);
    if (!loaded && (pick.track != 99 || strcmp(pick.mode, "base"))) {
        loaded = play({99, "base", "bgmme99"});
    }
    memcpy(loop, saved, sizeof(saved));
    return loaded;
}
} // namespace mbaacc
