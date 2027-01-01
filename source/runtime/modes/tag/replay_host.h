#pragma once
// Native TAG replay lifecycle hooks: directory routing, footer save/validation, browser cache, and playback.
#include "session.h"
#include <utility>

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Replay Lifecycle & Metadata Cache
// ---------------------------------------------------------------------------
// resetAll() leaves the user's menu configuration intact.

void clearTagReplayCache() noexcept {
    std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
    g_tag.replay.cacheGeneration.fetch_add(1u, std::memory_order_acq_rel);
    g_tag.replay.browserMetaCache.clear();
    g_tag.replay.lookupKey.clear();
}

void endTagReplayPlaybackToBrowser() noexcept {
    g_tag.replay.clearPlayback();
    abortTagSession(); // Restores HP, rules, slots, team state, input and bezels.
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 1u; // Native browser mode.
    g_tag.replay.browserOwned = true;
}

void abortTagReplayAll(bool returnToMenu) noexcept {
    g_tag.replay.browserOwned = false;
    g_tag.replay.clearPlayback();
    clearTagReplayCache();
    abortTagSession();
    g_tag.session.returnToTagMenu = returnToMenu;
}

void beginTagReplayBrowser(uint32_t side) noexcept {
    abortSurvivalSession();
    abortTagReplayAll(false);
    g_tag.replay.browserOwned = true;
    tag::ensureTagReplayDirectory();
    reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x0840E0)(side);
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}

// ---------------------------------------------------------------------------
// Recording & Save Hooks
// ---------------------------------------------------------------------------

void writeTagReplayHeaderRules() noexcept {
    const auto& cfg = activeTagConfig();
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BCC) = cfg.cpuDifficulty;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD0) = cfg.damageLevel;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD4) = cfg.winCount;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BD8) = cfg.timerSpeed;
}

void __cdecl tagReplayRuleSyncHook() {
    if (online().ownsBattle()) {
        customApplyRules();
        preparePrebattleLoad();
        return;
    }
    if (isTeamBattleActive()) {
        return teamReplaySync();
    }
    preparePrebattleLoad();
    const auto orig = reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayRuleSyncTarget);
    if (!isTagBattleActive()) {
        return orig();
    }
    if (g_tag.replay.playbackOwned) {
        orig();
        applyTagBattleRules();
        syncTagSuddenDeathFlag();
        return;
    }
    applyTagBattleRules();
    // Stock skips the header copy when 0x7E9B90 is set.
    if (mbaa::load<DWORD>(gameImage, mbaa::rva::battle::kRecording) == 1u) {
        writeTagReplayHeaderRules();
    }
    orig();
}

void* __fastcall tagReplaySaveDirHook(void* self, void*, const char* src) {
    if (isTeamBattleActive()) {
        return teamSaveDir(self);
    }
    const auto orig = reinterpret_cast<void*(__thiscall*)(void*, const char*)>(
        gameImage + kTagReplaySaveDirTarget);
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) {
        return orig(self, src);
    }
    tag::ensureTagReplayDirectory();
    return orig(self, tag::kTagReplayDirRelSlash);
}

int __fastcall tagReplaySaveFileHook(void* self, void*, const char* path) {
    if (isTeamBattleActive()) {
        return teamSaveFile(self, path);
    }
    const auto orig = reinterpret_cast<int(__thiscall*)(void*, const char*)>(
        gameImage + kTagReplaySaveFileTarget);
    if (!isTagActive() && !g_tag.replay.playbackOwned && g_prebattle.hasLastMatchRecord &&
        g_prebattle.lastMatchRecord.modeKind == static_cast<uint8_t>(IntroMode::VsLocal)) {
        const ReplayFileStamp before(path);
        const int saved = orig(self, path);
        if (saved) {
            savePrebattleReplay(path, before, IntroMode::VsLocal);
        }
        return saved;
    }
    if (!isTagBattleActive() || g_tag.replay.playbackOwned) {
        return orig(self, path);
    }
    const DWORD stage = *reinterpret_cast<const DWORD*>(gameImage + 0x3B6228);
    if (!path || !*path || stage >= 99u) {
        return 0;
    }
    writeTagReplayHeaderRules();
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BC8) = stage;
    const ReplayFileStamp before(path);
    // Write native replay + MBTG footer into a sibling temp file, then atomically replace
    // so a disk-full or footer failure never destroys an overwritten existing replay.
    char dir[MAX_PATH]{};
    const char* slash = strrchr(path, '\\');
    if (const char* fwd = strrchr(path, '/'); fwd && (!slash || fwd > slash)) {
        slash = fwd;
    }
    if (slash) {
        const size_t baseLen = static_cast<size_t>(slash - path);
        const size_t dirLen =
            baseLen + ((baseLen == 0u || (baseLen == 2u && path[1] == ':')) ? 1u : 0u);
        if (dirLen >= sizeof(dir)) {
            return 0;
        }
        memcpy(dir, path, dirLen);
        dir[dirLen] = '\0';
    } else {
        dir[0] = '.';
        dir[1] = '\0';
    }
    char temp[MAX_PATH]{};
    if (!GetTempFileNameA(dir, "mbt", 0, temp)) {
        return 0;
    }
    auto* filename = static_cast<BYTE*>(self) + 0x8C;
    const auto footer = tag::makeTagReplayFooter(g_tag.session, stage);
    const int saved = orig(self, temp); // Stock can report success even if CreateFileA failed.
    bool appended = false;
    if (saved) {
        tag::TagReplayReserves saveReserves{};
        const tag::TagReplayReserves* reservesToSave = nullptr;
        const DWORD first = mbaa::load<DWORD>(gameImage, 0x3E9BFC);
        const DWORD last = mbaa::load<DWORD>(gameImage, 0x3E9C00);
        if (first && last > first && (last - first) % 0x138u == 0u) {
            const uint32_t nativeRounds = static_cast<uint32_t>((last - first) / 0x138u);
            const uint32_t expected = tag::expectedTagReserveRounds(nativeRounds);
            if (expected > 0u && g_tag.replay.recordedReserves.count >= expected) {
                saveReserves = g_tag.replay.recordedReserves;
                saveReserves.count = expected;
                reservesToSave = &saveReserves;
            }
        }
        appended = tag::appendTagReplayFooter(temp, footer, reservesToSave);
        if (!appended && reservesToSave) {
            appended = tag::appendTagReplayFooter(temp, footer, nullptr);
        }
    }
    if (!appended ||
        !MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        mbaaStringAssign(filename, "");
        DeleteFileA(temp);
        return 0;
    }
    mbaaStringAssign(filename, path);
    savePrebattleReplay(path, before, IntroMode::TagLocal);
    return 1;
}

// ---------------------------------------------------------------------------
// Browser Validation & Load Hooks
// ---------------------------------------------------------------------------

void* __fastcall tagReplayBrowserRootHook(void* self, void*, const char* src, DWORD len) {
    if (isTeamReplayOwned()) {
        return teamBrowserRoot(self);
    }
    const auto orig = reinterpret_cast<void*(__thiscall*)(void*, const char*, DWORD)>(
        gameImage + kTagReplayBrowserRootTarget);
    if (!g_tag.replay.browserOwned) {
        return orig(self, src, len);
    }
    if (g_tag.replay.playbackOwned) {
        endTagReplayPlaybackToBrowser();
    }
    tag::ensureTagReplayDirectory();
    clearTagReplayCache();
    return orig(self, tag::kTagReplayDirRel, sizeof(tag::kTagReplayDirRel) - 1);
}

// Both footer readers check the version, CRC and version-specific roster.
// Apply runtime bounds to legacy files too, before publishing any slot.
template <class Footer> bool validSoloReplaySlots(const Footer& meta) noexcept {
    return meta.stageId < 99u && tag::validCommittedSoloSlots(meta.slots);
}

bool readTagReplay(const char* path, tag::TagReplayFooter& meta,
                   tag::TagReplayReserves* reserves = nullptr) noexcept {
    if (!tag::readTagReplayFooter(path, meta, reserves) || !validSoloReplaySlots(meta)) {
        if (reserves) {
            *reserves = {};
        }
        return false;
    }
    return true;
}

int __stdcall tagReplayValidateHook(const char* path, DWORD unused) {
    if (isTeamReplayOwned()) {
        return teamValidateReplay(path, unused);
    }
    const uint64_t generation = g_tag.replay.cacheGeneration.load(std::memory_order_acquire);
    const auto orig =
        reinterpret_cast<int(__stdcall*)(const char*, DWORD)>(gameImage + kTagReplayValidateTarget);
    const int stock = orig(path, unused);
    if (!g_tag.replay.browserOwned) {
        return stock;
    }
    tag::TagReplayFooter meta{};
    if (stock != 1 || !readTagReplay(path, meta)) {
        return -1;
    }
    try {
        auto key = tag::normalizeReplayPathKey(path);
        if (key.empty()) {
            return -1;
        }
        std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
        if (!g_tag.replay.browserOwned ||
            generation != g_tag.replay.cacheGeneration.load(std::memory_order_acquire)) {
            return -1;
        }
        g_tag.replay.browserMetaCache.insert_or_assign(std::move(key), meta);
    } catch (...) {
        return -1;
    }
    return 1;
}

struct TagReplayLoad {
    const tag::TagReplayFooter& footer;
    const tag::TagReplayReserves& reserves;
    DWORD rounds{};
    bool complete{};
};

inline thread_local TagReplayLoad* g_tagLoad{};

int __fastcall tagReplayLoadFileHook(void* self, void*, const char* path) {
    resetPrebattle();
    if (isTeamReplayOwned()) {
        return teamLoadReplay(self, path);
    }
    const auto orig = reinterpret_cast<int(__thiscall*)(void*, const char*)>(
        gameImage + kTagReplayLoadFileTarget);
    if (!g_tag.replay.browserOwned) {
        if (g_localBossOwner != LocalBossOwner::Replay) {
            return orig(self, path);
        }
        // The native reader also uses FILE_SHARE_READ. Keep the same file
        // pinned from the first read through the sidecar's payload check.
        const replay_io::File pin(path, GENERIC_READ, FILE_SHARE_READ);
        const int loaded = orig(self, path);
        if (loaded && pin.handle != INVALID_HANDLE_VALUE) {
            loadPrebattleReplay(path, nullptr);
        }
        return loaded;
    }
    g_tag.replay.hasLoadedMeta = false;
    g_tag.replay.activeReserves = {};
    const replay_io::File pin(path, GENERIC_READ, FILE_SHARE_READ);
    tag::TagReplayFooter meta{};
    tag::TagReplayReserves reserves{};
    if (g_tagLoad || pin.handle == INVALID_HANDLE_VALUE || !readTagReplay(path, meta, &reserves)) {
        return 0;
    }
    // 09DCEE can report success on open failure without touching the previous replay header.
    auto& stageHeader = *reinterpret_cast<DWORD*>(gameImage + 0x3E9BC8);
    const DWORD savedStage = stageHeader;
    stageHeader = 0xFFFFFFFFu;
    TagReplayLoad load{meta, reserves};
    g_tagLoad = &load;
    const int ok = orig(self, path);
    g_tagLoad = nullptr;
    const auto* first = *reinterpret_cast<const BYTE* const*>(gameImage + 0x3E9BFC);
    const auto* last = *reinterpret_cast<const BYTE* const*>(gameImage + 0x3E9C00);
    if (!ok || !load.complete || !first || last <= first ||
        static_cast<uint64_t>(last - first) != uint64_t(load.rounds) * 0x138u ||
        stageHeader != meta.stageId) {
        stageHeader = savedStage;
        return 0;
    }
    g_tag.replay.activeMeta = meta;
    g_tag.replay.activeReserves = reserves;
    g_tag.replay.hasLoadedMeta = true;
    loadPrebattleReplay(path, &meta);
    return 1;
}

// ---------------------------------------------------------------------------
// Playback Init & Exit Hooks
// ---------------------------------------------------------------------------

void __cdecl tagReplayInitPlaybackHook() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayInitPlaybackTarget)();
    if (isTeamReplayOwned()) {
        return teamInitPlayback();
    }
    auto& replay = g_tag.replay;
    if (!replay.browserOwned && !replay.playbackOwned) {
        commitPrebattlePlayback();
        return;
    }
    if (!replay.hasLoadedMeta) {
        endTagReplayPlaybackToBrowser();
        reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        return;
    }

    const auto& meta = replay.activeMeta;
    saveHostBattleRules();
    replay.playbackOwned = true;
    replay.seekPending = false;
    std::memset(replay.roundStartReserve, 0, sizeof(replay.roundStartReserve));
    std::memset(replay.roundStartRecorded, 0, sizeof(replay.roundStartRecorded));
    const uint32_t reserveCount =
        (std::min)(replay.activeReserves.count, tag::kTagReplayMaxReserveRounds);
    for (uint32_t r = 0; r < reserveCount; ++r) {
        replay.roundStartReserve[r][0] = replay.activeReserves.values[r][0];
        replay.roundStartReserve[r][1] = replay.activeReserves.values[r][1];
        replay.roundStartRecorded[r] = true;
    }
    replay.playbackConfig = tag::tagConfigFromFooter(meta);
    g_tag.session.humanSide = meta.humanSide;
    g_tag.session.beginBattle();
    g_tag.resetBattleInput();
    for (uint32_t slot = 0; slot < 4; ++slot) {
        const auto& fighter = meta.slots[slot];
        const uint32_t side = slot & 1u;
        g_tag.session.picks[side][slot / 2] = {fighter.charId, fighter.moon, fighter.color, 0u,
                                               true};
        DWORD* cfg = tagSlotCfg(slot);
        cfg[0] = fighter.isCpu;
        cfg[1] = fighter.color;
        cfg[2] = fighter.charId;
        cfg[3] = 0u;
        cfg[4] = side;
        cfg[5] = fighter.moon;
        cfg[6] = 1u;
        cfg[7] = 100u;
        if (slot >= 2u) {
            cfg[8] = tagSlotCfg(side)[8];
        }
        cfg[9] = cfg[10] = 0u;
    }

    // Stock 0x099800 reloads stage from the header. 0x0998B0 also sets mode 1,
    // so restore TAG mode before invoking the mode-guarded battle rule writer.
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9BC8) = meta.stageId;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B6228) = meta.stageId;
    gameImage[0x1CB64A] = static_cast<BYTE>(meta.stageId);
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x101u;
    syncTagPodFlags();
    applyTagBattleRules();
    syncTagSuddenDeathFlag();
    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kRecording) = 2u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3E9B90) = 0u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;

    commitPrebattlePlayback();
    char msg[160];
    sprintf_s(msg, "TAG REPLAY playback: P1=(%u/M%u + %u/M%u) vs P2=(%u/M%u + %u/M%u) SD=%d\r\n",
              tagSlotChar(0), tagSlotMoon(0), tagSlotChar(2), tagSlotMoon(2), tagSlotChar(1),
              tagSlotMoon(1), tagSlotChar(3), tagSlotMoon(3),
              activeTagConfig().suddenDeath ? 1 : 0);
    logLine(msg);
}

void __cdecl tagReplayReturnToMenuHook() {
    resetPrebattle();
    if (isTeamActive()) {
        abortTeamSession(true);
    }
    if (g_tag.replay.browserOwned || g_tag.replay.playbackOwned || isTagBattleActive()) {
        abortTagReplayAll(true);
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kVnReturnToMenu)();
}

void __cdecl tagReplayReturnToBrowserHook() {
    resetPrebattle();
    if (isTeamReplayOwned()) {
        teamReturnToBrowser();
    }
    if (g_tag.replay.playbackOwned) {
        endTagReplayPlaybackToBrowser();
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
}

int __fastcall tagReplayExhaustionHook(void* ctrl, void*) {
    const int ret =
        reinterpret_cast<int(__thiscall*)(void*)>(gameImage + kTagReplayExhaustionTarget)(ctrl);
    if (ret == 2) {
        if (isTeamReplayPlayback()) {
            teamReplayExhausted();
        }
        if (g_tag.replay.playbackOwned) {
            endTagReplayPlaybackToBrowser();
            *reinterpret_cast<DWORD*>(gameImage + 0x1CB610) = 0u;
            mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kRecording) = 2u;
            reinterpret_cast<void(__cdecl*)()>(gameImage + kTagReplayReturnToBrowserTarget)();
        }
    }
    return ret;
}
} // namespace mbaacc
