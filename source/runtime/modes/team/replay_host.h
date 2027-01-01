#pragma once
// Host-side TEAM replay save/load/validation, browser metadata cache, and screen teardown.
#include "host.h"

inline namespace mbaacc {
// --- Replay Path & Save ---

// Native replay data and clocks are unchanged. Metadata remains outside the
// payload in the versioned 80-byte MBTM trailer, including the initial ports.
void teamReplaySync() noexcept {
    applyTeamBattleRules();
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayRuleSyncTarget)();
    applyTeamBattleRules();
}

bool ensureTeamDirectory() noexcept {
    try {
        const auto dir = fs::path(modDirectory) / L"Replays" / L"Team";
        std::error_code ec;
        fs::create_directories(dir, ec);
        return !ec && fs::is_directory(dir, ec) && !ec;
    } catch (...) {
        return false;
    }
}

bool teamReplayPath(const char* path) noexcept {
    if (!path || !*path) {
        return false;
    }
    char absolute[MAX_PATH]{}, root[MAX_PATH]{};
    char* name = nullptr;
    const DWORD n = GetFullPathNameA(path, MAX_PATH, absolute, &name);
    const DWORD r = GetFullPathNameA(kTeamSaveDir, MAX_PATH, root, nullptr);
    if (!n || n >= MAX_PATH || !r || r >= MAX_PATH || !name || name < absolute + r || !*name) {
        return false;
    }
    const size_t nameLen = std::strlen(name);
    return !_strnicmp(absolute, root, r) && !std::strchr(absolute + r, ':') && nameLen > 4 &&
           !_stricmp(name + nameLen - 4, ".rep");
}

void* teamSaveDir(void* self) noexcept {
    ensureTeamDirectory();
    return reinterpret_cast<void*(__thiscall*)(void*, const char*)>(
        gameImage + kTagReplaySaveDirTarget)(self, kTeamSaveDir);
}

team::TeamReplayFooter teamReplayMetadata() noexcept {
    team::TeamReplayFooter f{};
    const auto& s = g_team.session;
    const auto& c = s.activeBattleConfig;
    f.stageId = gameRef(0x3B6228);
    f.hpMax = static_cast<uint16_t>(g_team.hpMax);
    f.matchup = static_cast<BYTE>(c.matchup);
    f.timerSpeed = static_cast<BYTE>(c.timerSpeed);
    f.winCount = static_cast<BYTE>(c.winCount);
    f.difficulty = static_cast<BYTE>(c.difficulty);
    f.damageLevel = static_cast<BYTE>(c.damageLevel);
    if (c.suddenDeath) {
        f.flags |= team::kTeamReplayFlagSuddenDeath;
    }
    if (c.takeoverOnKo) {
        f.flags |= team::kTeamReplayFlagTakeoverOnKo;
    }
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = teamPick(i);
        const auto& ctl = s.baseControls[i];
        f.slots[i] = {static_cast<BYTE>(p.charId),
                      static_cast<BYTE>(p.moon),
                      static_cast<BYTE>(p.color),
                      static_cast<BYTE>(ctl.cpu),
                      ctl.humanPort,
                      {}};
    }
    team::finalizeTeamReplayFooter(f);
    return f;
}

int teamSaveFile(void* self, const char* path) noexcept {
    if (isTeamReplayPlayback() || !gameRef(0x3E9C40) || !teamReplayPath(path) ||
        !ensureTeamDirectory()) {
        return 0;
    }
    auto f = teamReplayMetadata();
    if (!team::validateTeamReplayFooter(f) || !validSoloReplaySlots(f)) {
        return 0;
    }
    gameRef(0x3E9BC8) = f.stageId;
    gameRef(0x3E9BCC) = f.difficulty;
    gameRef(0x3E9BD0) = f.damageLevel;
    gameRef(0x3E9BD4) = f.winCount;
    gameRef(0x3E9BD8) = f.timerSpeed;
    // 09DFA0 uses CREATE_ALWAYS and may report success on failure. Write a
    // fresh sibling, never append a trailer to a stale native file.
    char temp[MAX_PATH]{};
    if (!GetTempFileNameA(kTeamSaveDir, "mbt", 0, temp)) {
        return 0;
    }
    // Stock caches the filename at this+8C even when CreateFile fails.
    auto* filename = static_cast<BYTE*>(self) + 0x8C;
    const auto write = reinterpret_cast<int(__thiscall*)(void*, const char*)>(
        gameImage + kTagReplaySaveFileTarget);
    if (!write(self, temp) || !team::appendTeamReplayFooterToFile(temp, f) ||
        !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        mbaaStringAssign(filename, "");
        DeleteFileA(temp);
        return 0;
    }
    mbaaStringAssign(filename, path);
    return 1;
}

// --- Browser Validation, Cache & Load ---

void teamReturnToBrowser() noexcept {
    if (!isTeamReplayOwned()) {
        return;
    }
    g_team.session.resetSession();
    g_team.session.replayOwned = true;
    g_team.session.phase = team::TeamPhase::ReplayBrowser;
    g_team.result = g_team.loadedValid = false;
    resetTeamRound();
    publishTeamFlags();
    g_team.host.restoreRules();
    // 07ADBC and 0943E7 still run on the playback stack. Defer freeing
    // rounds until browser dispatch or construction confirms the handoff.
    teamHudReleaseAll(g_team.hud);
    gameRef(mbaa::rva::battle::kMode) = 1;
    gameRef(mbaa::rva::battle::kRecording) = 2;
    gameRef(0x3E9B90) = 0;
}

void* teamBrowserRoot(void* self) noexcept {
    if (isTeamReplayPlayback()) {
        teamReturnToBrowser();
    }
    if (!g_team.loadedValid) {
        releaseTeamRounds();
    }
    ensureTeamDirectory();
    clearTeamReplayCache();
    return reinterpret_cast<void*(__thiscall*)(void*, const char*, DWORD)>(
        gameImage + kTagReplayBrowserRootTarget)(self, team::kTeamReplayDirRelative,
                                                 sizeof(team::kTeamReplayDirRelative) - 1);
}

bool readTeamReplay(const char* path, team::TeamReplayFooter& out) noexcept {
    return teamReplayPath(path) && team::readTeamReplayFooterFromFile(path, out) &&
           validSoloReplaySlots(out);
}

int teamValidateReplay(const char* path, DWORD unused) noexcept {
    const auto generation = g_team.cacheGeneration.load();
    team::TeamReplayFooter f{};
    if (!readTeamReplay(path, f)) {
        return -1;
    }
    if (reinterpret_cast<int(__stdcall*)(const char*, DWORD)>(gameImage + kTagReplayValidateTarget)(
            path, unused) != 1) {
        return -1;
    }
    try {
        auto key = team::normalizeTeamReplayPathKey(path);
        if (key.empty()) {
            return -1;
        }
        std::lock_guard<std::mutex> lock(g_team.cacheMutex);
        if (!isTeamReplayOwned() || generation != g_team.cacheGeneration.load()) {
            return -1;
        }
        g_team.cache.insert_or_assign(std::move(key), f);
    } catch (...) {
        return -1;
    }
    return 1;
}

// 09DCEE presets success even on the 09DD39 open-failure edge. Require
// this invocation to create fresh rounds AND consume exactly this payload.
struct TeamReplayLoad {
    const team::TeamReplayFooter& footer;
    DWORD rounds{};
    bool complete{};
};

thread_local TeamReplayLoad* g_teamLoad{};

void __fastcall teamResizeRoundsHook(void* vec, void*, DWORD count) {
    const auto resize = i18n::host<void(__thiscall*)(void*, DWORD)>(kTeamResizeRounds);
    if (vec == gameImage + kTeamRoundVector) {
        if (g_teamLoad) {
            // The stock reader skips resize for zero RNG length at 09D279.
            // Do not let an overlapping old round survive a new selection.
            resize(vec, 0);
            g_teamLoad->rounds = count;
            g_team.ownsRounds = true;
        } else if (g_tagLoad) {
            resize(vec, 0);
            g_tagLoad->rounds = count;
        }
    }
    resize(vec, count);
}

template <class Footer>
bool replayBufferMatchesFooter(const BYTE* reader, DWORD rounds, const Footer& f,
                               uint32_t extra = 0u) noexcept {
    const auto* bytes = mbaa::load<const BYTE*>(reader, 4);
    // 06B6F0 advances +10 on the memory reader (mode 2). +28 is
    // the reopened file's length, including the unchanged trailer.
    return rounds > 0u && bytes && mbaa::load<DWORD>(reader, 0x1C) == 2u &&
           uint64_t(mbaa::load<DWORD>(reader, 0x28)) ==
               uint64_t(f.nativePayloadEnd) + extra + sizeof f &&
           mbaa::load<DWORD>(reader, 0x10) == f.nativePayloadEnd &&
           !std::memcmp(bytes + f.nativePayloadEnd + extra, &f, sizeof f);
}

void __fastcall teamReaderCloseHook(BYTE* reader) {
    if (auto* load = g_teamLoad) {
        load->complete = replayBufferMatchesFooter(reader, load->rounds, load->footer);
    } else if (auto* tagLoad = g_tagLoad) {
        const auto& f = tagLoad->footer;
        const uint32_t extra = tag::tagReplayReserveBytes(f);
        const bool v3 = f.version == tag::kTagReplayVersion3;
        const auto* bytes = mbaa::load<const BYTE*>(reader, 4);
        tagLoad->complete =
            replayBufferMatchesFooter(reader, tagLoad->rounds, f, extra) &&
            (!v3 ||
             (f.nativePayloadEnd >= 0x60u &&
              tagLoad->rounds == mbaa::load<DWORD>(bytes, 0x5Cu) &&
              f.reserved[0] == tag::expectedTagReserveRounds(tagLoad->rounds) && extra > 0u &&
              tag::crc32Bytes(bytes + f.nativePayloadEnd, extra) == f.reserved[1] &&
              !std::memcmp(bytes + f.nativePayloadEnd, tagLoad->reserves.values, extra)));
    }
    i18n::host<void(__thiscall*)(void*)>(kTeamCloseReader)(reader);
}

int teamLoadReplay(void* self, const char* path) noexcept {
    team_outline::invalidateGeneration();
    g_team.loadedValid = false;
    g_team.loaded = {};
    team::TeamReplayFooter f{};
    if (g_teamLoad || self != gameImage + 0x3E9B9C || !isTeamReplayOwned() ||
        !readTeamReplay(path, f)) {
        return 0;
    }
    TeamReplayLoad load{f};
    g_teamLoad = &load;
    const int ok =
        i18n::host<int(__thiscall*)(void*, const char*)>(kTagReplayLoadFileTarget)(self, path);
    g_teamLoad = nullptr;
    const DWORD begin = gameRef(kTeamRoundVector), end = gameRef(kTeamRoundVector + 4);
    if (!ok || !load.complete || !begin || end <= begin ||
        end - begin != uint64_t(load.rounds) * 0x138 || gameRef(0x3E9BC8) != f.stageId) {
        if (g_team.ownsRounds) {
            releaseTeamRounds();
        }
        return 0;
    }
    g_team.loaded = f;
    g_team.loadedValid = true;
    return 1;
}

// --- Playback Init, Browser UI & Screen Lifecycle ---

void teamInitPlayback() noexcept {
    if (!g_team.loadedValid) {
        teamReturnToBrowser();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        return;
    }
    const auto& f = g_team.loaded;
    auto& s = g_team.session;
    s.replayOwned = true;
    s.activeBattleConfig = {f.matchup,
                            f.timerSpeed,
                            f.winCount,
                            f.difficulty,
                            f.damageLevel,
                            (f.flags & team::kTeamReplayFlagSuddenDeath) != 0,
                            (f.flags & team::kTeamReplayFlagTakeoverOnKo) != 0,
                            s.config.playerMarkers};
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = f.slots[i];
        s.picks[i & 1][i >> 1] = {p.charId, p.moon, p.color, true};
    }
    gameRef(0x3E9BC8) = gameRef(0x3B6228) = f.stageId;
    gameImage[0x1CB64A] = static_cast<BYTE>(f.stageId);
    gameRef(0x3B4508) = gameRef(0x3B4524) = 1;
    startTeamMatch();
}

bool teamReplayEntry(const BYTE* entry, team::TeamReplayFooter& f) noexcept {
    if (!entry || !isTeamReplayOwned()) {
        return false;
    }
    try {
        const char* path = i18n::stringData(const_cast<BYTE*>(entry) + 0x20);
        static thread_local std::string key;
        if (!team::normalizeTeamReplayPathKeyInto(path, key) || key.empty()) {
            return false;
        }
        std::lock_guard<std::mutex> lock(g_team.cacheMutex);
        const auto it = g_team.cache.find(key);
        if (it == g_team.cache.end()) {
            return false;
        }
        f = it->second;
        return true;
    } catch (...) {
        return false;
    }
}

void teamReplayPortraits(BYTE* filer, const BYTE* entry, int y) noexcept {
    team::TeamReplayFooter f{};
    if (teamReplayEntry(entry, f)) {
        drawSoloReplayPartners(filer, y, f.slots[2].charId, f.slots[3].charId);
    }
}

void teamReplayMatchup(const BYTE* entry, const char** text) noexcept {
    team::TeamReplayFooter f{};
    if (!text || !teamReplayEntry(entry, f)) {
        return;
    }
    try {
        static thread_local std::string line;
        team::formatTeamReplayMatchupLine(f, line);
        *text = line.c_str();
    } catch (...) {
    }
}

void teamReplayExhausted() noexcept {
    teamReturnToBrowser();
    gameRef(0x1CB610) = 0;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}

void teamScreenChanged(DWORD screen) noexcept {
    if (screen != 25 || !storyCtxGlobalAddr || !*reinterpret_cast<void**>(storyCtxGlobalAddr)) {
        g_team.page = nullptr;
    }
    if (screen == 2) {
        g_team.returnToMenu = false;
    }
    if (!g_team.host.valid) {
        if (screen != 25 && g_team.session.phase == team::TeamPhase::Menu) {
            abortTeamSession(false);
        }
        return;
    }
    if (screen == 26 && isTeamReplayOwned()) {
        if (isTeamReplayPlayback()) {
            teamReturnToBrowser();
        }
        if (!g_team.loadedValid) {
            releaseTeamRounds();
        }
        return;
    }
    if (screen == 20 && !isTeamReplayOwned()) {
        if (!isTeamCssActive()) {
            teamBeginCssPhase();
        }
        return;
    }
    if (screen == 8 && g_team.session.isBattleActive() && (g_team.result || !g_teamCircuit)) {
        startTeamMatch();
    }
    if ((screen == 8 || screen == 1 || screen == 5) && isTeamBattleActive()) {
        return;
    }
    abortTeamSession(screen == 25);
}
} // namespace mbaacc
