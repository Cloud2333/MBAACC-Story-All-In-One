#pragma once
// Forward declarations for prebattle round hooks, loader tickets, and replay sidecar stamping.
#include "intros.h"
#include "../tag/replay.h"

inline namespace mbaacc {
using IntroMode = prebattle::IntroModeKind;

void initPrebattleRound() noexcept;
void preparePrebattleLoad() noexcept;
void prebattleDescriptor(void* loader, DWORD side, const DWORD* partner) noexcept;
void prebattleCpf(DWORD slot) noexcept;
void commitPrebattlePlayback() noexcept;
void loadPrebattleReplay(const char* path, const tag::TagReplayFooter* meta) noexcept;

struct ReplayFileStamp {
    BY_HANDLE_FILE_INFORMATION info{};
    bool valid = false, missing = false;
    explicit ReplayFileStamp(const char* path) noexcept;
    bool changed(const BY_HANDLE_FILE_INFORMATION& now) const noexcept;
};

void savePrebattleReplay(const char* path, const ReplayFileStamp& before, IntroMode mode) noexcept;
} // namespace mbaacc
