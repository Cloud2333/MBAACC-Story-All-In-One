#pragma once
// Prebattle match authorization, replay sidecar persistence, and loader-thread asset tickets.
#include "../heroine12/host.h"
#include "../session.h"
#include "../team/replay_host.h"

inline namespace mbaacc {
// --- Shared Prebattle Load & Playback State ---

// The game thread owns the decision and the verified playback. A character
// loader receives only a frozen roster and a revocable generation, never the
// live session or a pointer into the replay browser.
struct IntroPlayback {
    prebattle::IntroReplaySidecar record{};
    DWORD first = 0, last = 0, footerCrc = 0;
    bool committed = false;
} g_introPlayback;

struct IntroLoad {
    DWORD generation = 0, mode = 0, recording = 0, cid[4]{};
    uint64_t locale = 0, onlineGeneration = 0;
    bool tag = false;
} g_introLoad;

SRWLOCK g_introLoadLock = SRWLOCK_INIT;
std::atomic<DWORD> g_introLoading{}, g_introLoaded{};
DWORD g_introLoadSerial = 0;

struct IntroMatch {
    IntroLoad load{};
    DWORD stage = 0, generation = 0, initializing = 0;
    bool consumed = false;
} g_introMatch;

BYTE g_introHot = 0;

void finishPrebattleIntro(bool skipped) noexcept;

void resetPrebattleMatch() noexcept {
    g_introLoading.store(0, std::memory_order_release);
    g_introLoaded.store(0, std::memory_order_release);
    finishPrebattleIntro(true);
    g_prebattle.resetAll();
    g_introMatch = {};
}

void resetPrebattle() noexcept {
    resetPrebattleMatch();
    g_introPlayback = {};
}

// --- Roster & Mode Authorization ---

bool prebattleRoster(const IntroLoad& load) noexcept {
    for (unsigned slot = 0; slot < (load.tag ? 4u : 2u); ++slot) {
        const auto* cfg = tagSlotCfg(slot);
        if (cfg[2] != load.cid[slot] || cfg[4] != (slot & 1) || cfg[9] != 0 ||
            !tag::isAllowedMoonForChar(cfg[2], cfg[5]) || cfg[1] >= tag::kColorCount) {
            return false;
        }
        if (load.tag) {
            const auto& p = g_tag.session.picks[slot & 1][slot >> 1];
            if (!p.valid || p.charId != cfg[2] || p.color != cfg[1] || p.moon != cfg[5]) {
                return false;
            }
            if (load.recording == 2) {
                const auto& f = g_tag.replay.activeMeta.slots[slot];
                if (f.charId != cfg[2] || f.moon != cfg[5] || f.color != cfg[1] ||
                    f.isCpu != cfg[0]) {
                    return false;
                }
            }
        } else if (load.recording == 2) {
            const auto* h = reinterpret_cast<const DWORD*>(gameImage + 0x3E9BDC) + slot * 4;
            if (cfg[0] != h[0] || cfg[2] != h[1] || cfg[5] != h[2] || cfg[1] != h[3]) {
                return false;
            }
        }
    }
    return true;
}

// Workers see only the Coordinator's locked copy. A revoked generation
// cannot acquire a different match with identical character IDs.
bool onlineRoster(const netplay::bridge::MatchSetup& m, uint64_t generation) noexcept {
    const auto screen = battleWord(kVnCurrentScreen);
    const auto modeWord = battleWord(mbaa::rva::battle::kMode);
    const bool scopedVs =
        modeWord == 1 &&
        ((screen == 8 && m.mode == netplay::bridge::Mode::Team) ||
         (screen == 5 &&
          (m.mode == netplay::bridge::Mode::Team || m.mode == netplay::bridge::Mode::Tag)));
    if (!generation || (screen != 8 && screen != 1 && screen != 5) ||
        !netplay::bridge::detail::isolated(gameImage) || battleWord(0x3E9B90) ||
        battleWord(mbaa::rva::battle::kRecording) || battleWord(0x1BF840) || gameImage[0x1C444E] ||
        battleWord(kLoadedStage) != m.stageId || (modeWord != DWORD(m.mode) && !scopedVs)) {
        return false;
    }
    const unsigned count = netplay::bridge::activeSlotCount(m);
    for (unsigned slot = 0; slot < count; ++slot) {
        const auto* cfg = tagSlotCfg(slot);
        const auto pick = m.seats[netplay::bridge::seatForSlot(m.mode, slot)];
        if (cfg[1] != pick.color || cfg[4] != (slot & 1) || cfg[9] ||
            !online().authorizesPick(slot, cfg[2], cfg[5], generation)) {
            return false;
        }
    }
    if (m.bossRaid) {
        const auto* cfg = tagSlotCfg(3);
        if (cfg[2] != 0xFFFFFFFFu || cfg[4] != 1u || cfg[9]) {
            return false;
        }
    }
    return true;
}

bool onlineIntroLease(const IntroLoad& load) noexcept {
    const auto screen = battleWord(kVnCurrentScreen);
    uint64_t generation{};
    const auto setup = online().activeMatchSetup(&generation);
    return (screen == 8 || screen == 1) && setup && generation == load.onlineGeneration &&
           !load.recording && setup->intro.subSeed &&
           setup->mode == (load.tag ? netplay::bridge::Mode::Tag : netplay::bridge::Mode::Duel) &&
           !battleWord(0x1BC324) && onlineRoster(*setup, generation) &&
           online_host::legalIntro(*setup);
}

bool introStage(const IntroLoad& load, DWORD stage, bool verifyLease = true) noexcept {
    if (!load.onlineGeneration) {
        return stage == battleWord(0x3E9BC8);
    }
    uint64_t generation{};
    const auto match = online().activeMatchSetup(&generation);
    return match && generation == load.onlineGeneration && stage == match->stageId &&
           (!verifyLease || onlineIntroLease(load));
}

bool authorizedPrebattle(const IntroLoad& load, bool loading) noexcept {
    using Owner = prebattle::IntroOwner;
    const DWORD screen = battleWord(kVnCurrentScreen);
    if (screen != (loading ? 8u : 1u) || load.mode != battleWord(mbaa::rva::battle::kMode) ||
        load.recording != battleWord(mbaa::rva::battle::kRecording) ||
        load.tag != isTagBattleActive() || isTagActive() != load.tag || !prebattleRoster(load)) {
        return false;
    }
    if (load.onlineGeneration || customBound.load()) {
        return onlineIntroLease(load);
    }
    prebattle::IntroModeContext ctx{};
    ctx.mode = load.mode;
    ctx.recording = load.recording;
    ctx.storyEdition = static_cast<uint32_t>(g_storyEdition);
    ctx.storyOffFlag = gameImage[0x1C444E];
    ctx.autoCvcFlag = battleWord(0x1BF840);
    // The old round counter is live until 4737F0, after the worker has joined.
    ctx.roundIndex = loading ? 0u : battleWord(0x1BC324);
    ctx.tag = load.tag;
    ctx.survival = isSurvivalActive() || giant_attack::active();
    ctx.team =
        isTeamActive() || isTeamReplayOwned() || g_team.vsRoute.load(std::memory_order_acquire);
    ctx.net = !offlineBattleContext();
    ctx.arcade = isArcadeMode();
    ctx.scripted = special::active();
    ctx.bossRush = inBossRush();
    ctx.vn = g_vn.menuPaused || g_vn.battleQueued || g_vn.battle.active();
    ctx.drama = g_drama.requested >= 0 || g_drama.stageLoading || g_drama.playing >= 0;
    ctx.heroine12 = isHeroine12Active();
    ctx.replayBrowser = g_tag.replay.browserOwned && !g_tag.replay.playbackOwned;
    prebattle::IntroReplayBinding replayBinding{};
    const auto owner = g_localBossOwner.load();
    if (ctx.recording == 2) {
        const auto& p = g_introPlayback;
        if (!p.committed || p.first != battleWord(0x3E9BFC) || p.last != battleWord(0x3E9C00) ||
            ctx.tag != g_tag.replay.playbackOwned ||
            (ctx.tag ? !g_tag.replay.hasLoadedMeta || p.footerCrc != g_tag.replay.activeMeta.crc32
                     : owner != LocalBossOwner::Replay)) {
            return false;
        }
        ctx.owner = Owner::Replay;
        replayBinding = {
            &p.record,   p.record.replayFileSize, p.record.nativePayloadCrc32, load.cid[0],
            load.cid[1], battleWord(0x3E9BC8)};
    } else {
        if (g_tag.replay.playbackOwned || g_introPlayback.record.magic) {
            return false;
        }
        if (ctx.tag) {
            ctx.owner = Owner::TagBattle;
        } else if (owner == LocalBossOwner::Player) {
            ctx.owner = Owner::Player;
        } else if (owner == LocalBossOwner::Cpu) {
            ctx.owner = Owner::Cpu;
        } else if (owner == LocalBossOwner::CpuPair) {
            ctx.owner = Owner::CpuPair;
        }
    }
    return prebattle::isAuthorizedIntroMode(ctx, replayBinding);
}

IntroLoad currentPrebattleLoad() noexcept {
    IntroLoad load{};
    load.mode = battleWord(mbaa::rva::battle::kMode);
    load.recording = battleWord(mbaa::rva::battle::kRecording);
    load.tag = isTagBattleActive();
    if (customBound.load()) {
        online().activeMatchSetup(&load.onlineGeneration);
    }
    for (unsigned i = 0; i < (load.tag ? 4u : 2u); ++i) {
        load.cid[i] = tagSlotCfg(i)[2];
    }
    const auto snap = i18n::active();
    load.locale = snap ? snap->epoch : 0;
    return load;
}

// --- Replay Header Verification & Sidecar Persistence ---

// 49CE10 serializes the 5C-byte header, then 49DFE4 writes the round count.
// Compare the actual file with the controller, including the ordered fighters.
bool prebattleReplayHeader(const prebattle::detail::ReplayInput& file, DWORD stage, DWORD left,
                           DWORD right) noexcept {
    DWORD header[24]{};
    const DWORD first = battleWord(0x3E9BFC), last = battleWord(0x3E9C00);
    if (!first || last <= first || file.size() <= sizeof(header) ||
        !file.read(header, sizeof(header)) ||
        std::memcmp(header, "MBAAReplayFile", sizeof("MBAAReplayFile")) ||
        header[4] != 0xC0000004u || header[10] != stage || header[16] != left ||
        header[20] != right || std::memcmp(header + 10, gameImage + 0x3E9BC8, 0x34) ||
        uint64_t(header[23]) * 0x138 != last - first) {
        return false;
    }
    for (const auto i : {15, 19}) {
        if (header[i] > 1 || !tag::isAllowedMoonForChar(header[i + 1], header[i + 2]) ||
            header[i + 3] >= tag::kColorCount) {
            return false;
        }
    }
    return true;
}

ReplayFileStamp::ReplayFileStamp(const char* path) noexcept {
    if (!path || !*path) {
        return;
    }
    const prebattle::detail::ReplayInput file(path);
    if (file.handle == INVALID_HANDLE_VALUE) {
        missing = GetLastError() == ERROR_FILE_NOT_FOUND;
    } else {
        valid = GetFileInformationByHandle(file.handle, &info) != FALSE;
    }
}

bool ReplayFileStamp::changed(const BY_HANDLE_FILE_INFORMATION& now) const noexcept {
    return missing ||
           (valid &&
            (info.dwVolumeSerialNumber != now.dwVolumeSerialNumber ||
             info.nFileIndexLow != now.nFileIndexLow || info.nFileIndexHigh != now.nFileIndexHigh ||
             info.nFileSizeLow != now.nFileSizeLow || info.nFileSizeHigh != now.nFileSizeHigh ||
             CompareFileTime(&info.ftLastWriteTime, &now.ftLastWriteTime) != 0));
}

void savePrebattleReplay(const char* path, const ReplayFileStamp& before, IntroMode mode) noexcept {
    const auto& r = g_prebattle.lastMatchRecord;
    const auto& m = g_introMatch;
    if (!path || !g_prebattle.hasLastMatchRecord || !m.generation ||
        m.generation != g_prebattle.matchGeneration || m.load.recording != 1 ||
        m.load.tag != (mode == IntroMode::TagLocal) || m.load.tag != isTagBattleActive() ||
        r.modeKind != static_cast<BYTE>(mode) || r.stageId != m.stage ||
        r.stageId != battleWord(kLoadedStage) || r.p1StarterCid != m.load.cid[0] ||
        r.p2StarterCid != m.load.cid[1] || !offlineBattleContext() || isTeamActive() ||
        isSurvivalActive() || giant_attack::active() || special::active() || g_storyEdition ||
        g_tag.replay.playbackOwned ||
        battleWord(mbaa::rva::battle::kRecording) != 1 || gameImage[0x1C444E]) {
        return;
    }
    const prebattle::detail::ReplayInput file(path);
    BY_HANDLE_FILE_INFORMATION now{};
    if (file.handle == INVALID_HANDLE_VALUE || !GetFileInformationByHandle(file.handle, &now) ||
        !before.changed(now) ||
        !prebattleReplayHeader(file, r.stageId, r.p1StarterCid, r.p2StarterCid)) {
        return;
    }
    if (m.load.tag) {
        tag::TagReplayFooter footer{};
        if (!readTagReplay(path, footer) || footer.stageId != m.stage) {
            return;
        }
        for (unsigned i = 0; i < 4; ++i) {
            if (footer.slots[i].charId != m.load.cid[i]) {
                return;
            }
        }
    }
    // The read handle pins the completed native bytes (including MBTG) until publication.
    if (!prebattle::writeSidecarForReplay(path, r)) {
        if (const auto sidecar = prebattle::sidecarPathForReplay(path); !sidecar.empty()) {
            DeleteFileA(sidecar.c_str());
        }
        logLine("Intro replay sidecar unavailable\r\n");
    }
}

void loadPrebattleReplay(const char* path, const tag::TagReplayFooter* meta) noexcept {
    if (!path || isTeamReplayOwned()) {
        return;
    }
    const auto expectedMode = meta ? IntroMode::TagLocal : IntroMode::VsLocal;
    const DWORD p1Cid = meta ? meta->slots[0].charId : battleWord(0x3E9BE0);
    const DWORD p2Cid = meta ? meta->slots[1].charId : battleWord(0x3E9BF0);
    const prebattle::detail::ReplayInput file(path);
    prebattle::IntroReplaySidecar sidecar{};
    if (!prebattleReplayHeader(file, battleWord(0x3E9BC8), p1Cid, p2Cid) ||
        !prebattle::readAndVerifySidecarForReplay(path, expectedMode, p1Cid, p2Cid, sidecar) ||
        !sidecar.introSubSeed || sidecar.stageId != battleWord(0x3E9BC8)) {
        return;
    }
    if (meta) {
        tag::TagReplayFooter disk{};
        if (!readTagReplay(path, disk) || std::memcmp(meta, &disk, sizeof(disk))) {
            return;
        }
    }
    g_introPlayback = {sidecar, battleWord(0x3E9BFC), battleWord(0x3E9C00), meta ? meta->crc32 : 0u,
                       false};
}

// 4943AC retries the existing replay without another file read.
void commitPrebattlePlayback() noexcept {
    resetPrebattleMatch();
    if (!g_introPlayback.record.magic) {
        return;
    }
    g_introPlayback.committed = true;
    if (!authorizedPrebattle(currentPrebattleLoad(), true)) {
        g_introPlayback = {};
    }
}

// --- Loader Thread Ticket & Asset Allowlist ---

// 4918E6 calls the existing rule wrapper on the game thread before creating
// the worker. 47A44B calls it again on screen 1 and must not issue a new ticket.
void preparePrebattleLoad() noexcept {
    if (battleWord(kVnCurrentScreen) != 8) {
        return;
    }
    if (battleWord(mbaa::rva::battle::kRecording) == 2) {
        resetPrebattleMatch();
    } else {
        resetPrebattle();
    }
    auto load = currentPrebattleLoad();
    if (!authorizedPrebattle(load, true) ||
        !prebattle::listMatchIntros(load.tag ? IntroMode::TagLocal : IntroMode::VsLocal,
                                    load.cid[0], load.cid[1])
             .count) {
        return;
    }
    if (!++g_introLoadSerial) {
        ++g_introLoadSerial;
    }
    load.generation = g_introLoadSerial;
    AcquireSRWLockExclusive(&g_introLoadLock);
    g_introLoad = load;
    ReleaseSRWLockExclusive(&g_introLoadLock);
    g_introLoading.store(load.generation, std::memory_order_release);
}

struct IntroWorker {
    IntroLoad load{};
    DWORD stage = 0, nextSlot = 0, depth = 0;
    bool described = false, cpf = false;
};

thread_local IntroWorker g_introWorker;

bool prebattleWorkerValid() noexcept {
    const auto& w = g_introWorker;
    const auto& l = w.load;
    return l.generation && l.generation == g_introLoading.load(std::memory_order_acquire) &&
           battleWord(kVnCurrentScreen) == 8 && battleWord(mbaa::rva::battle::kMode) == l.mode &&
           battleWord(mbaa::rva::battle::kRecording) == l.recording && !battleWord(0x1CA98C) &&
           !battleWord(0x3E9C50) && battleWord(0x3E9C4C) != 1 && !gameImage[0x1C444E] &&
           !battleWord(0x1BF840) && !battleWord(0x1B57E4) && battleWord(kLoadedStage) == w.stage &&
           (!l.onlineGeneration || introStage(l, w.stage)) &&
           (l.recording != 2 || w.stage == battleWord(0x3E9BC8)) && tagSlotCfg(0)[2] == l.cid[0] &&
           tagSlotCfg(1)[2] == l.cid[1];
}

void prebattleDescriptor(void* loader, DWORD side, const DWORD* partner) noexcept {
    auto& w = g_introWorker;
    if (!side) {
        w = {};
        if (!g_introLoading.load(std::memory_order_acquire)) {
            return;
        }
        AcquireSRWLockShared(&g_introLoadLock);
        w.load = g_introLoad;
        ReleaseSRWLockShared(&g_introLoadLock);
        w.stage = battleWord(kLoadedStage);
    }
    if (!w.load.generation) {
        return;
    }
    // File1 is two 2C-byte descriptors before File2 in the array at 4A0176.
    if (side >= 2 || loader != gameImage + 0x1B57DC || !partner || !prebattleWorkerValid() ||
        w.stage >= 99) {
        w = {};
        return;
    }
    const auto* main = partner - 22;
    const auto cid = w.load.cid[side];
    if (main[2] != cid || main[3] || main[4] != side || main[9] ||
        (w.load.tag && (partner[2] != w.load.cid[side + 2] || partner[3] || partner[4] != side)) ||
        (!w.load.tag && (cid == 34 || cid == 35) && (partner[2] != cid || partner[3] != 1))) {
        w = {};
        return;
    }
    w.described = side == 1;
}

// Character tables are read in slot order before CPF. Never authorize
// a reserve with the same CID as a starter or a File2 partner's solo list.
void prebattleCpf(DWORD slot) noexcept {
    auto& w = g_introWorker;
    if (!w.load.generation || slot >= 2) {
        return;
    }
    if (!w.described || !prebattleWorkerValid() || slot != w.nextSlot ||
        tagFighterBody(slot)[0] != slot || tagFighterBody(slot)[1] != w.load.cid[slot]) {
        w = {};
        return;
    }
    w.cpf = true;
}

int __stdcall enterPrebattleSound(DWORD slot, DWORD cid, DWORD fileIndex) noexcept {
    auto& w = g_introWorker;
    if (!w.load.generation) {
        return 0;
    }
    if (w.depth) {
        ++w.depth;
        return 1;
    } // Nested scopes cannot inherit an outer bank.
    if (!prebattleWorkerValid() || !w.cpf || slot != w.nextSlot || slot >= 2 || fileIndex ||
        cid != w.load.cid[slot]) {
        w = {};
        return 0;
    }
    w.depth = 1;
    return 1;
}

void __cdecl leavePrebattleSound() noexcept {
    auto& w = g_introWorker;
    if (!w.depth || --w.depth) {
        return;
    }
    w.cpf = false;
    if (++w.nextSlot == 2) {
        if (prebattleWorkerValid()) {
            g_introLoaded.store(w.load.generation, std::memory_order_release);
        }
        w = {};
    }
}

bool isAuthorizedPrebattleAssetRoute() noexcept {
    const auto& w = g_introWorker;
    return w.described && w.nextSlot < 2 && w.depth <= 1 && prebattleWorkerValid();
}

bool prebattleAssetForSlot(std::string_view path) noexcept {
    const auto& w = g_introWorker;
    if (w.nextSlot >= 2) {
        return false;
    }
    const auto cid = w.load.cid[w.nextSlot];
    if (!w.depth) {
        if (w.cpf) {
            return false;
        }
        const auto other = w.load.cid[w.nextSlot ^ 1];
        return (cid == 8 && (path == "data/miyako.ha6" || path == "data/miyako.cg" ||
                             path == "data/miyako.pal")) ||
               (cid == 14 && path == "data/m_hisui.ha6") ||
               (cid == 1 && other == 2 && path == "data/arc.ha6") ||
               (cid == 2 && other == 1 && path == "data/ciel.ha6");
    }
    // Only stems with a private SeList. The manifest is the final allowlist.
    std::string_view stem;
    switch (cid) {
    case 1:
        stem = "arc";
        break;
    case 2:
        stem = "ciel";
        break;
    case 3:
        stem = "akiha";
        break;
    case 5:
        stem = "hisui";
        break;
    case 6:
        stem = "kohaku";
        break;
    case 7:
        stem = "shiki";
        break;
    case 8:
        stem = "miyako";
        break;
    case 13:
        stem = "akaakiha";
        break;
    case 14:
        stem = "m_hisui";
        break;
    case 16:
        stem = "g_akiha";
        break;
    case 34:
        stem = "m_hisui_m";
        break;
    default:
        return false;
    }
    constexpr std::string_view dataPrefix = "data/";
    if (path.size() >= dataPrefix.size() && path.substr(0, dataPrefix.size()) == dataPrefix) {
        constexpr std::string_view suffix = "_selist.txt";
        return path.size() == dataPrefix.size() + stem.size() + suffix.size() &&
               path.compare(dataPrefix.size(), stem.size(), stem) == 0 &&
               path.compare(dataPrefix.size() + stem.size(), suffix.size(), suffix) == 0;
    }
    constexpr std::string_view prefix = "se/battle_se/pb_";
    if (path.size() < prefix.size() || path.substr(0, prefix.size()) != prefix) {
        return false;
    }
    const auto key = path.substr(prefix.size());
    return cid == 16 ? (key == "gakiha95.wav" || key == "gakiha95.ogg")
                     : key.size() >= stem.size() && key.compare(0, stem.size(), stem) == 0;
}

void completePrebattleLoad() noexcept {
    const DWORD generation = g_introLoading.exchange(0, std::memory_order_acq_rel);
    const auto snap = i18n::active();
    if (!generation || generation != g_introLoaded.load(std::memory_order_acquire) ||
        generation != g_introLoad.generation || !authorizedPrebattle(g_introLoad, true) ||
        battleWord(0x1BC324) || battleWord(kLoadedStage) >= 99 ||
        !introStage(g_introLoad, battleWord(kLoadedStage)) || !snap ||
        snap->epoch != g_introLoad.locale) {
        if (online().ownsBattle() && online().battle().setup().intro.subSeed) {
            online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
        }
        resetPrebattle();
        return;
    }
    g_introMatch = {g_introLoad, battleWord(kLoadedStage), 0, 0, false};
}
} // namespace mbaacc
