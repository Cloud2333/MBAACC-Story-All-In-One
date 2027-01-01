#pragma once
// Relocated runtime continuation and native-callee virtual addresses populated
// by host/registration/sites.h and consumed by host/x86/*.h trampolines.
#include "../../core/host_sites.h"

inline namespace mbaacc {
// --- Quad drawing and stage cursor ---
DWORD gameDrawQuad = 0;
DWORD stageAccept = 0;
DWORD stageSkip = 0;

// --- Story hub menu ---
DWORD storyRootResume = 0;
DWORD storyPageResume = 0;
DWORD storyDispatchResume = 0;
DWORD storyLaunchResume = 0;
DWORD storyVecPushAddr = 0;
DWORD storyCtxGlobalAddr = 0;

// --- CSS selection, EX route, and pause character-select ---
DWORD cssPickRandomResume = 0;
DWORD exRouteRollResume = 0;
DWORD exRouteSkipResume = 0;
DWORD pauseCharaSelectResume = 0;
DWORD cssOrigBgDrawFunc = 0;
DWORD cssDrawResume = 0;
DWORD cssBgSkipResume = 0;

// --- D3D9 device Present and Reset ---
DWORD presentResume = 0;
DWORD resetResume = 0;

// --- Dialogue, story wait, and ending timing ---
DWORD dialogueAutoWaitResume = 0;
DWORD dialogueVoiceStart = 0;
DWORD dialogueVoiceResume = 0;
DWORD dialogueGlyphResume = 0;
DWORD endingLineSlot = 0;
DWORD endingLineResume = 0;
DWORD endingTimedWaitResume = 0;
DWORD storyBgmStart = 0;
DWORD storyWaitAddress = 0;
DWORD storyWaitResume = 0;
DWORD storyWaitActive = 0;

// --- Opening movie and Giant Boss KO ---
DWORD opMoviePlayFunc = 0;
DWORD opMovieResume = 0;
DWORD giantBossKoResume = 0;
} // namespace mbaacc
