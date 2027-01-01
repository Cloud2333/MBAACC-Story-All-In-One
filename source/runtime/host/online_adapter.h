#pragma once
// Custom-online host adapter: extension leases, match authorization, input sampling, telemetry, and battle hooks.
#include "special_adapter.h"
#include "online_invites.h"
#include "battle_access.h"

namespace rollback_host {
netplay::rollback::Ports ports() noexcept;
inline bool diagnostic{};
bool drive(void* scene) noexcept;
bool diagnosticGate() noexcept;
void present() noexcept;
void cancel() noexcept;
}

// This lease owns only extension state. BattleBridge owns the PE backup.
namespace online_host {
// --- Extension State Lease & Match Authorization ---
using netplay::bridge::CustomModeSnapshot;
using netplay::bridge::Exit;
using netplay::bridge::MatchSetup;
using netplay::bridge::Mode;
using netplay::bridge::PortMap;

struct Lease {
    Mode mode{};
    tag::TagSession tagSession;
    team::TeamSession teamSession;
    DWORD tagFlag{}, frozen{}, hp{}, menuPort{};
    LONG circuit{}, css{}, playback{};
    int8_t ports[4]{};
    bool vs{}, result{}, winnerCpu{}, committed{}, loaded{}, raidMode{};
} lease;

void ensureTeamConfigLoaded() noexcept {
    if (!g_team.configLoaded) {
        g_team.session.config = team::loadConfig(modDirectory);
        g_team.configLoaded = true;
    }
}

bool stopping{};
bool releaseCss{};
bool primed{};
unsigned drainTicks{};

bool legalIntro(const MatchSetup& m) noexcept {
    if (!m.intro.subSeed || m.mode == Mode::Team) {
        return !m.intro.id[0] && !m.intro.id[1] && !m.intro.subSeed;
    }
    const auto mode = m.mode == Mode::Tag ? IntroMode::TagLocal : IntroMode::VsLocal;
    return prebattle::listMatchIntros(mode, m.seats[0].cid, m.seats[2].cid)
        .contains(prebattle::IntroVariantId(m.intro.id[0]),
                  prebattle::IntroVariantId(m.intro.id[1]));
}

bool authorized(void*, const MatchSetup& m) noexcept {
    if (!gameImage) {
        return false;
    }
    const bool css = online().launchingFromCss();
    if ((!css && !online().ownsScreen25()) || !localBattleContext(css) || !expansion::modesIdle() ||
        special::active() || expansion::cssOwned() || expansion::suspended.owner ||
        giant_attack::active() || g_storyEdition || g_team.host.valid || g_team.ownsRounds ||
        battleWord(0x3E9B90) || battleWord(mbaa::rva::battle::kRecording) ||
        !netplay::bridge::detail::isolated(gameImage) ||
        !netplay::bridge::detail::rootsMatch(gameImage) || !validSetup(m) || !legalIntro(m) ||
        !battleWord(0x3B6230 + 4 * m.stageId)) {
        return false;
    }
    const auto snap = i18n::active();
    if (!snap || !snap->catalog) {
        return false;
    }
    if (!m.intro.subSeed) {
        return true;
    }
    // Catalog::load() already SHA-256 verified every listed release file, and
    // roster-specific script/voice checks run again against loaded slots.
    constexpr std::string_view kPrebattlePrefix = "common/base/prebattle/";
    for (const auto& entry : snap->catalog->records()) {
        const auto& rel = entry.second.rel_path;
        if (rel.compare(0, kPrebattlePrefix.size(), kPrebattlePrefix) == 0 ||
            rel == "common/vn/battle/se/battle_se/vn_gakiha95.ogg") {
            return true;
        }
    }
    return false;
}

// --- Battle Session Bind / Unbind ---

void unbind(void*, Exit) noexcept;

bool bind(void*, const MatchSetup& m, const PortMap& ports) noexcept {
    if (customBound.exchange(true)) {
        return false;
    }
    const auto fail = [&]() noexcept {
        unbind(nullptr, Exit::SetupFailed);
        return false;
    };
    lease.mode = m.mode;
    if (m.mode == Mode::Tag) {
        ensureTagConfigLoaded();
        auto& s = g_tag.session;
        lease.tagSession = s;
        lease.tagFlag = g_tagBattleFlag;
        s.resetAll();
        s.config = {tag::Matchup::P1VsP2,
                    m.suddenDeath != 0,
                    m.timerSpeed,
                    m.rounds,
                    m.difficulty,
                    m.damageLevel,
                    lease.tagSession.config.p1Bind,
                    lease.tagSession.config.p2Bind};
        for (unsigned seat = 0; seat < 4; ++seat) {
            const auto& p = m.seats[seat];
            const auto& grid = tag::kTagTeamBossGrid;
            const auto cell = std::find(std::begin(grid), std::end(grid), int(p.cid));
            if (cell == std::end(grid)) {
                return fail();
            }
            s.picks[seat / 2][seat % 2] = {p.cid, p.moon, p.color, uint32_t(cell - grid), true};
            s.cssStep[seat / 2] = 2;
        }
        if (!s.readyToCommit()) {
            return fail();
        }
        s.beginBattle();
        g_tag.resetBattleInput();
        syncTagPodFlags();
    } else if (m.mode == Mode::Team) {
        ensureTeamConfigLoaded();
        auto& s = g_team.session;
        lease.teamSession = s;
        lease.menuPort = g_team.menuPort;
        g_team.menuPort = online().localPort();
        lease.circuit = g_teamCircuit;
        lease.css = g_teamCss;
        lease.playback = g_teamPlayback;
        lease.vs = g_team.vsRoute.load();
        lease.hp = g_team.hpMax;
        lease.frozen = g_teamFrozenMask;
        lease.result = g_team.result;
        lease.winnerCpu = g_team.winnerCpu;
        lease.committed = g_team.committed;
        lease.loaded = g_team.loadedValid;
        lease.raidMode = g_team.raidMode;
        std::copy_n(g_teamSlotPort, 4, lease.ports);
        InterlockedExchange(&g_teamExternalInputs, 1);
        const uint32_t outlineMode = s.config.playerMarkers;
        s.resetSession();
        s.config = {uint32_t(m.bossRaid ? team::TeamMatchup::CoopVsCpu
                                        : team::TeamMatchup::FourPlayer),
                    m.timerSpeed,
                    m.rounds,
                    m.difficulty,
                    m.damageLevel,
                    m.suddenDeath != 0,
                    false,
                    outlineMode};
        for (unsigned slot = 0; slot < 4; ++slot) {
            auto& pick = s.picks[slot & 1][slot >> 1];
            if (m.bossRaid && slot == 3) {
                pick = {};
                continue;
            }
            const auto p = m.seats[slot];
            pick = {p.cid, p.moon, p.color, true};
            if (!pick.isReady()) {
                return fail();
            }
            s.cssStep[slot & 1] = 2;
        }
        g_team.result = g_team.loadedValid = false;
        g_team.committed = true;
        g_team.raidMode = m.bossRaid != 0;
        g_team.hpMax = team::kTeamMaxHp;
        s.beginBattle();
        for (unsigned slot = 0; slot < 4; ++slot) {
            s.baseControls[slot] = {ports.slotPort[slot] < 0, ports.slotPort[slot]};
        }
        resetTeamRound();
        publishTeamFlags();
    }
    return true;
}

void unbind(void*, Exit) noexcept {
    if (!customBound.load()) {
        return;
    }
    resetPrebattle();
    if (lease.mode == Mode::Tag) {
        abortTagSession();
        g_tag.session = lease.tagSession;
        g_tagBattleFlag = lease.tagFlag;
    } else if (lease.mode == Mode::Team) {
        releaseTagBezels();
        abortTeamSession(false);
        teamHudReleaseAll(g_team.hud);
        g_team.session = lease.teamSession;
        g_team.menuPort = lease.menuPort;
        g_team.hpMax = lease.hp;
        g_teamFrozenMask = lease.frozen;
        g_team.result = lease.result;
        g_team.winnerCpu = lease.winnerCpu;
        g_team.committed = lease.committed;
        g_team.loadedValid = lease.loaded;
        g_team.raidMode = lease.raidMode;
        std::copy_n(lease.ports, 4, g_teamSlotPort);
        g_team.vsRoute.store(lease.vs);
        InterlockedExchange(&g_teamCircuit, lease.circuit);
        InterlockedExchange(&g_teamCss, lease.css);
        InterlockedExchange(&g_teamPlayback, lease.playback);
        InterlockedExchange(&g_teamExternalInputs, 0);
    }
    lease.mode = {};
    customBound.store(false);
}

// --- Input Sampling, Snapshots & Lobby Settings ---

const tag::TagBinding& localBinding(unsigned port) noexcept {
    ensureTagConfigLoaded();
    const auto& config = g_tag.session.config;
    return port ? config.p2Bind : config.p1Bind;
}

netplay::sync::TagBinding mappedBinding(tag::TagBindKind kind) noexcept {
    using T = netplay::sync::TagBinding;
    switch (kind) {
    case tag::TagBindKind::PresetBC:
        return T::BC;
    case tag::TagBindKind::PresetCD:
        return T::CD;
    case tag::TagBindKind::PresetDE:
        return T::DE;
    case tag::TagBindKind::Preset22D:
        return T::DownDownD;
    case tag::TagBindKind::PresetQA:
        return T::QA;
    case tag::TagBindKind::PresetFN1:
        return T::Function1;
    case tag::TagBindKind::PresetFN2:
        return T::Function2;
    default:
        return T::External;
    }
}

const char* bindingText(const tag::TagBinding& key) noexcept {
    static char label[24];
    if (key.kind == tag::TagBindKind::CustomKey) {
        return tagDikDisplayName(key.dikCode, label);
    }
    if (key.kind == tag::TagBindKind::CustomPad) {
        return tagCustomBindLabel(key, label) + 1;
    }
    if (key.kind == tag::TagBindKind::PresetQA) {
        return "E / QA";
    }
    return tag::bindKindToString(key.kind);
}

bool externalHeld(const BYTE* base, unsigned port, const tag::TagBinding& key) noexcept {
    if (key.kind == tag::TagBindKind::CustomKey) {
        return key.dikCode && key.dikCode < 256 && mbaa::input::dikHeld(base, key.dikCode);
    }
    // Each client supplies just one local player, even in four-seat matches.
    return key.kind == tag::TagBindKind::CustomPad && unsigned(key.padButton) < 32 &&
           mbaa::input::buttonHeld(base, port, key.padButton, true);
}

netplay::sync::CanonicalInput sample(void*, unsigned port) noexcept {
    using namespace netplay::sync;
    auto* provider = i18n::global<BYTE*>(mbaa::rva::input::kProvider);
    auto* input = i18n::global<BYTE*>(mbaa::rva::input::kManager);
    if (port > 1 || !provider || !input || !expui::focused()) {
        return {};
    }
    // 076228 reads one 14h provider record. Map that local copy with the
    // game's live masks, without touching any of the twelve injected records.
    DWORD raw[5]{};
    using Read = void(__thiscall*)(void*, unsigned, DWORD*);
    (*reinterpret_cast<Read**>(provider))[5](provider, port, raw);
    PortRecord battle{}, system{};
    battle.bytes[0] = BYTE(raw[0]);
    battle.bytes[0x28] = BYTE(raw[1]);
    battle.bytes[0x21] = BYTE(raw[4] != 0);
    auto* masks = reinterpret_cast<const DWORD*>(input + 0x68 + port * 0x80);
    for (unsigned i = 0; i < 6; ++i) {
        battle.bytes[i + 1] = BYTE((raw[3] & masks[i]) != 0);
    }
    for (unsigned i = 0; i < 5; ++i) {
        system.bytes[i + 1] = BYTE((raw[3] & masks[128 + i]) != 0);
    }
    return fromRecords(battle, system,
                       customBound.load() && lease.mode == Mode::Tag &&
                               externalHeld(gameImage, port, localBinding(port))
                           ? VirtualTagF
                           : 0u);
}

bool sampleSpectatorCancel(void* ctx, unsigned port, bool* focused) noexcept {
    // Sample local hardware directly via provider vtable[5] + physical Escape.
    // Never read manager + 0x518 (0x3D8940), where BattleBridge injects fighter 1P MenuCancel.
    const bool hasFocus = expui::focused() && GetAsyncKeyState(VK_MENU) >= 0;
    if (focused) {
        *focused = hasFocus;
    }
    if (!hasFocus) {
        return false;
    }
    const auto raw = sample(ctx, port);
    return (raw.bits & netplay::sync::MenuCancel) != 0 || (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
}

CustomModeSnapshot snapshot(void*) noexcept {
    CustomModeSnapshot out{};
    if (g_tagBattleFlag) {
        for (unsigned i = 0; i < 2; ++i) {
            const auto& bank = g_tag.session.meter[i];
            out.pendingTicks[i] = bank.pendingSwapTicks;
            out.forcedKoTicks[i] = bank.forcedKoTagTimer;
            out.settledTicks[i] = bank.koSettledTicks;
            if (bank.forcedKoTagArmed) {
                out.forcedKoMask |= BYTE(1u << i);
            }
        }
    } else if (g_teamCircuit && g_team.raidMode) {
        out.bossReserveHp = g_team.round.bossReserveHp;
    }
    return out;
}

void cycleTagBinding(unsigned port, int delta) noexcept {
    ensureTagConfigLoaded();
    auto& bind = port ? g_tag.session.config.p2Bind : g_tag.session.config.p1Bind;
    static constexpr tag::TagBindKind kPresets[] = {
        tag::TagBindKind::PresetBC,  tag::TagBindKind::PresetCD,  tag::TagBindKind::PresetDE,
        tag::TagBindKind::Preset22D, tag::TagBindKind::PresetQA,  tag::TagBindKind::PresetFN1,
        tag::TagBindKind::PresetFN2,
    };
    constexpr int kCount = int(std::size(kPresets));
    int idx = -1;
    for (int i = 0; i < kCount; ++i) {
        if (kPresets[i] == bind.kind) {
            idx = i;
            break;
        }
    }
    const int next = idx < 0 ? (delta < 0 ? kCount - 1 : 0) : (idx + kCount + (delta < 0 ? -1 : 1)) % kCount;
    bind.kind = kPresets[next];
    bind.dikCode = 0;
    bind.padButton = -1;
    tag::saveConfig(modDirectory, g_tag.session.config);
}

void cycleTeamOutline(int delta) noexcept {
    ensureTeamConfigLoaded();
    const uint32_t cur = team::teamOutlineModeToUiIndex(g_team.session.config.playerMarkers);
    const uint32_t next = (cur + 3u + (delta < 0 ? 2u : 1u)) % 3u;
    g_team.session.config.playerMarkers = team::teamOutlineUiIndexToMode(next);
    team::saveConfig(modDirectory, g_team.session.config);
}

// --- Clock, Telemetry & Host Hook Assembly ---

uint64_t clockUs() noexcept {
    static const auto frequency = [] {
        LARGE_INTEGER f{};
        return QueryPerformanceFrequency(&f) && f.QuadPart > 0 ? uint64_t(f.QuadPart) : 0ULL;
    }();
    LARGE_INTEGER counter{};
    if (!frequency || !QueryPerformanceCounter(&counter)) {
        return GetTickCount64() * 1000;
    }
    const auto ticks = uint64_t(counter.QuadPart);
    return (ticks / frequency) * 1000000 + (ticks % frequency) * 1000000 / frequency;
}

void logRoute(unsigned seat, unsigned raw, unsigned ping, unsigned jitter, unsigned samples,
              uint64_t nowMs, const netplay::steam::SessionState* state,
              netplay::transport::TransportPolicy policy, netplay::transport::LinkRoute route) noexcept {
    netplay::coordinator_detail::appendTelemetryf(
        modDirectory,
        "{\"event\":\"lobby_rtt\",\"seat\":%u,\"raw_ms\":%u,\"ping_ms\":%u,"
        "\"jitter_ms\":%u,\"samples\":%u,\"now_ms\":%llu,\"using_relay\":%s,"
        "\"policy\":\"%s\",\"transport\":\"%s\","
        "\"queued_bytes\":%d,\"queued_packets\":%d}\n",
        seat, raw, ping, jitter, samples, nowMs,
        !state ? "null" : state->relay ? "true" : "false",
        policyName(policy), routeName(route),
        state ? state->queuedBytes : -1, state ? state->queuedPackets : -1);
}

void logP2pDiag(unsigned seat, uint64_t nowMs, const char* event,
                netplay::transport::TransportPolicy policy,
                const netplay::transport::DirectDiag& d) noexcept {
    netplay::coordinator_detail::appendTelemetryf(
        modDirectory,
        "{\"event\":\"p2p_diag\",\"phase\":\"%s\",\"seat\":%u,\"now_ms\":%llu,"
        "\"policy\":\"%s\",\"route\":\"%s\",\"tun_bypass\":%s,\"nat_checked\":%s,"
        "\"step_verified\":%s,\"adopted\":%s,\"punch_mode\":\"%s\","
        "\"local_nat\":\"%s\",\"local_stride\":%d,"
        "\"remote_nat\":\"%s\",\"remote_stride\":%d,"
        "\"stun_ok\":%u,\"fakeip_filtered\":%u,\"local_cands\":%u,\"remote_cands\":%u,"
        "\"tx_probes\":%u,\"tx_scans\":%u,\"rx_probes\":%u,\"rx_acks\":%u}\n",
        event ? event : "unknown", seat, nowMs,
        policyName(policy), routeName(d.route), d.tunBypass ? "true" : "false",
        d.natChecked ? "true" : "false",
        d.stepVerified ? "true" : "false", d.adopted ? "true" : "false",
        netplay::transport::punchModeName(d.punchMode),
        netplay::transport::natName(d.localNat), int(d.localStride),
        netplay::transport::natName(d.remoteNat), int(d.remoteStride),
        unsigned(d.stunOk), unsigned(d.fakeIpFiltered),
        unsigned(d.localCount), unsigned(d.remoteCount),
        d.txProbes, d.txScans, d.rxProbes, d.rxAcks);
}

netplay::HostHooks hooks() noexcept {
    netplay::HostHooks hooks{};
    hooks.battle = {&lease, authorized, bind, unbind};
    hooks.sample = sample;
    hooks.spectatorCancel = sampleSpectatorCancel;
    hooks.clockUs = clockUs;
    hooks.modDir = modDirectory;
    hooks.route = logRoute;
    hooks.p2pDiag = logP2pDiag;
    hooks.runtime = rollback_host::ports();
    hooks.cycleTagBinding = cycleTagBinding;
    hooks.cycleTeamOutline = cycleTeamOutline;
    if (auto& coord = online(); coord.active()) {
        const bool inBattle = coord.ownsBattle();
        const auto mode = coord.session().room.rules.mode;
        if (mode == custom_online::Mode::Tag) {
            const auto& key = localBinding(coord.localPort());
            hooks.binding = mappedBinding(key.kind);
            if (!inBattle) {
                hooks.tagLabel = bindingText(key);
            }
            hooks.heatAvailable = tagHeatAvailable;
        } else if (!inBattle &&
                   (mode == custom_online::Mode::Team || mode == custom_online::Mode::BossRaid)) {
            ensureTeamConfigLoaded();
            hooks.teamOutlineUi =
                team::teamOutlineModeToUiIndex(g_team.session.config.playerMarkers);
        }
    }
    hooks.snapshot = snapshot;
    hooks.cssTeamBanner = [](unsigned side, unsigned first, unsigned second,
                             uint8_t alpha) noexcept {
        const auto ctx = teamHudContext();
        if (team_hud_detail::beginNameDraw(onlineNameHud, ctx)) {
            team_hud::drawTeamNameCssBanner(onlineNameHud, ctx, side, first, second, alpha);
        }
    };
    return hooks;
}
} // namespace online_host

// --- Frame Lifecycle & Battle Scene Entry Points ---

void releaseOnlineCssHud() noexcept {
    online_host::releaseCss = true;
}

void shutdownCustomOnline() noexcept {
    lobbyInvites.clear();
    online_host::stopping = true;
    online_host::primed = false;
    online_host::drainTicks = 0;
    auto& coord = online();
    coord.onD3dBeforeReset();
    custom_online::ui::releaseMatchHud();
    teamHudReleaseAll(onlineNameHud);
    if (coord.shutdown()) {
        online_host::stopping = false;
    }
}

void tickCustomOnline() {
    auto& coord = online();
    if (online_host::stopping) {
        // Continue the ordinary outer dispatch and Steam callback pump until
        // pending calls and native scene teardown have finished.
        if (coord.shutdown()) {
            online_host::stopping = false;
        }
        return;
    }
    const bool active = coord.active();
    const bool needPrime = !online_host::primed && coord.initialized();
    if (active) {
        online_host::drainTicks = 45;
    }
    const auto now = online_host::clockUs() / 1000;
    tickLobbyInvites(now);
    if (!active && !needPrime && !online_host::drainTicks && !lobbyInvites.target()) {
        return;
    }
    if (needPrime) {
        online_host::primed = true;
    } else if (!active && online_host::drainTicks) {
        --online_host::drainTicks;
    }
    coord.tickOuterFrame(now, i18n::global<HWND>(kHostHwnd), online_host::hooks());
}

void customApplyRules() noexcept {
    auto& bridge = online().battle();
    if (!bridge.applyRules()) {
        bridge.requestExit(netplay::bridge::Exit::Isolation);
    }
}

int __cdecl customInputGate() {
    if (auto& coord = online(); coord.ownsBattle()) {
        return coord.onBattleInputGate();
    }
    if (rollback_host::diagnostic && rollback_host::diagnosticGate()) {
        return 1;
    }
    return i18n::host<int(__cdecl*)()>(0x08A3D0)();
}

void __fastcall customBattleScene(void* self, void*) {
    auto& coord = online();
    if (!coord.ownsBattle()) {
        if (rollback_host::diagnostic && rollback_host::drive(self)) {
            return;
        }
        return i18n::host<void(__thiscall*)(void*)>(0x07A5E0)(self);
    }
    coord.onBattleSceneTick(self);
    if (coord.ownsBattle() && !deviceLost) {
        if (!custom_online::ui::ensureMatchDevice) {
            custom_online::ui::ensureMatchDevice = expansion::bindDevice;
        }
        coord.drawMatch(true);
    }
}

void __fastcall customCommit(void* fight, void*) {
    auto& coord = online();
    if (!coord.battle().allowStockResult() &&
        coord.onBattleCommitResult(gameImage[kVnBattleWinner])) {
        return;
    }
    giant_attack::commit(fight);
}
