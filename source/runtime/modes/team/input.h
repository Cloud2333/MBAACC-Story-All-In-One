#pragma once
// TEAM BATTLE input acquisition, 4-port DirectInput/XInput pad mapping overlay,
// KO takeover evaluation, replay neutral recording, and pause/command-list routing.
#include "css.h"

inline namespace mbaacc {
// --- Device Acquisition & DirectInput/XInput Polling ---

// The stock keyboard mapper has exactly two layouts. Only the four native
// DirectInput records are overlaid, and only for the duration of 0EFFE0.
DWORD g_teamValidPads{};
DWORD g_teamXConnected{};
alignas(16) BYTE g_teamXStates[4][16]{};
// Keep the normal device assignment on the host. The bridge installs the
// synchronized inputs by physical slot after OS polling, before simulation.
alignas(4) volatile LONG g_teamExternalInputs{};

inline bool teamUsesPads() noexcept {
    return (g_teamCss || g_teamCircuit) && !g_teamPlayback && !g_teamExternalInputs;
}

// Both 0EFF93 and 12815F enter the joystick loop. Budget failed Poll
// recovery by device and host frame; even successful reacquisition does
// not provide a fresh sample until the next Poll.
struct TeamAcquireBudget {
    uintptr_t device{};
    DWORD frame{};
    unsigned attempts{};
};

TeamAcquireBudget g_teamAcquire[18]{}; // sixteen mapped pads, keyboard, mouse

void teamRetryAcquire(void* device) noexcept {
    if (!device) {
        return;
    }
    using Acquire = HRESULT(WINAPI*)(void*);
    const auto id = reinterpret_cast<uintptr_t>(device);
    const DWORD frame = gameRef(0x3DC208); // incremented at 08B26D
    // A re-enumeration can move a device to a different slot within the
    // same frame. Never grant it a second budget or evict a current one.
    TeamAcquireBudget* budget = nullptr;
    for (auto& entry : g_teamAcquire) {
        if (!entry.device || entry.frame != frame) {
            budget = &entry;
        } else if (entry.device == id) {
            budget = &entry;
            break;
        }
    }
    if (!budget) {
        return;
    }
    if (budget->device != id || budget->frame != frame) {
        *budget = {id, frame, 0};
    }
    auto* table = *static_cast<Acquire**>(device);
    while (budget->attempts < 2) {
        ++budget->attempts;
        if (table[7](device) != static_cast<HRESULT>(0x8007001Eu)) {
            break;
        }
    }
}

void __fastcall teamNeutralPad(BYTE* state, unsigned raw) noexcept {
    std::memset(state, 0, 0x110);
    std::fill_n(reinterpret_cast<DWORD*>(state + 0x20), 4, 0xFFFFu); // stock neutral POV
    if (raw >= 16) {
        return;
    }
    g_teamValidPads &= ~(1u << raw);
    auto* mapped = gameImage + mbaa::rva::input::kDevices + raw * 0x38;
    std::memset(mapped, 0, 0x20);
    teamAt(mapped, 0x18) = 0xFFFF;
    std::memset(mapped + 0x24, 0, 0x11); // buttons, edges, valid; keep +35 XInput flag
}

void __fastcall teamAcquirePad(void* device, BYTE* state, unsigned raw) noexcept {
    teamRetryAcquire(device);
    teamNeutralPad(state, raw);
}

void __fastcall teamAcquireKeyboard(void* device) noexcept {
    teamRetryAcquire(device);
    std::memset(gameImage + mbaa::rva::input::kKeys, 0, 0x101); // keys and +100 valid
}

void __fastcall teamAcquireMouse(void* device) noexcept {
    teamRetryAcquire(device);
    std::memset(gameImage + 0x1BBB80, 0, 0x1D); // XYZ, buttons, edges and +1C valid
}

DWORD g_tmPadNext{}, g_tmKeysExit{}, g_tmMouseExit{};

void __cdecl teamPollHook() {
    g_teamValidPads = 0;
    if (teamUsesPads()) {
        g_team.xUsed = g_team.xReserved = g_teamXConnected = 0;
        if (const auto read = gameRef<DWORD(WINAPI*)(DWORD, void*)>(0x16B3A4)) {
            for (unsigned u = 0; u < 4; ++u) {
                if (!read(u, g_teamXStates[u])) {
                    g_teamXConnected |= 1u << u;
                }
            }
        }
        if (!g_teamXConnected) {
            std::fill_n(g_team.xUsers, 16, -1);
        } else {
            for (int& u : g_team.xUsers) {
                if (u < 0 || u >= 4 || !(g_teamXConnected & (1u << u))) {
                    u = -1;
                } else {
                    g_team.xReserved |= 1u << u;
                }
            }
        }
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamPollTarget)();
}

void __fastcall teamPollXInput(unsigned raw, BYTE* state) noexcept {
    std::memset(state, 0, 16);
    if (raw >= 16) {
        return;
    }
    int& user = g_team.xUsers[raw];
    if (user < 0) {
        const DWORD available = g_teamXConnected & ~(g_team.xUsed | g_team.xReserved);
        user = mbaa::input::firstBit(available & 0xFu);
    }
    if (user < 0 || (g_team.xUsed & (1u << user))) {
        g_teamValidPads &= ~(1u << raw);
        return;
    }
    g_team.xUsed |= 1u << user;
    g_teamValidPads |= 1u << raw;
    std::memcpy(state, g_teamXStates[user], 16);
}

// --- 4-Port Pad Mapping Overlay ---

void __fastcall teamMapPadsHook(void* self) {
    const auto orig = reinterpret_cast<void(__thiscall*)(void*)>(gameImage + 0x0EFFE0);
    if (!teamUsesPads()) {
        return orig(self);
    }
    constexpr int defaults[] = {24, 23, 22, 21, 10, 0,  2,  3,  1,  4, 0, 6,
                                0,  0,  2,  3,  17, 18, 19, 20, 0,  0, 0, 0};
    auto* pads = teamPads();
    TeamPadMap saved[4];
    std::memcpy(saved, pads, sizeof(saved));
    DWORD freePads = g_teamValidPads & 0xFFFFu;
    const auto finishPad = [&](unsigned port, int device) {
        pads[port].device = device;
        g_team.assigned[port] = device;
        if (saved[port].device < 1 || saved[port].device > 16 ||
            (pads[port].val[8] <= 0 && pads[port].val[14] <= 0)) {
            std::memcpy(pads[port].val, defaults, sizeof(defaults));
        }
    };
    const auto claim = [&](unsigned port, int device) {
        if (device >= 1 && device <= 16 && (freePads & (1u << (device - 1)))) {
            freePads &= ~(1u << (device - 1));
            finishPad(port, device);
            return true;
        }
        return false;
    };
    unsigned needMask = g_team.menuPort < 4 ? (1u << g_team.menuPort) : 0u;
    for (const auto& c : g_team.session.baseControls) {
        if (!c.cpu && c.humanPort >= 0 && c.humanPort < 4) {
            needMask |= 1u << static_cast<unsigned>(c.humanPort);
        }
    }
    for (unsigned p = 0; p < 4; ++p) {
        pads[p].device = 0;
        if (claim(p, saved[p].device) || (p < 2 && !saved[p].device)) {
            needMask &= ~(1u << p); // claimed configured pad or intentional keyboard-only
        }
    }
    if (needMask && freePads) {
        for (unsigned p = 0; p < 4; ++p) {
            if ((needMask & (1u << p)) && claim(p, g_team.assigned[p])) {
                needMask &= ~(1u << p);
            }
        }
    }
    if (needMask && freePads) {
        for (unsigned p = 0; p < 4 && freePads; ++p) {
            if (needMask & (1u << p)) {
                const int dev = mbaa::input::firstBit(freePads) + 1;
                freePads &= freePads - 1;
                finishPad(p, dev);
            }
        }
    }
    orig(self);
    std::memcpy(pads, saved, sizeof(saved));
}

// --- KO Takeover & Frame Input Hook ---

void clearTeamInput(unsigned i) noexcept {
    auto* slot = tagFighterSlot(i);
    auto* f = slot + 4;
    f[0x2E6] = f[0x2E7] = f[0x5C] = 0;
    teamAt(f, 0x2E8) = teamAt(f, 0x2EC) = teamAt(slot, 0xAF8) = 0;
    memset(slot + 0x348, 0, 12);
    memset(slot + 0x3E8, 0, 0x70E);
}

void processTeamTakeover() noexcept {
    auto& s = g_team.session;
    if (!s.activeBattleConfig.takeoverOnKo || s.activeBattleConfig.suddenDeath ||
        g_team.round.ended || gameImage[0x1CA79A] || gameImage[0x1C513F] || gameRef(0x1C9C60)) {
        return;
    }
    std::array<bool, 4> alive{};
    for (unsigned i = 0; i != 4; ++i) {
        if (g_team.raidMode && i == 3) {
            alive[i] = false;
            continue;
        }
        auto* f = tagFighterBody(i);
        if (!*tagFighterSlot(i) || f[0x2F0] != (i & 1)) {
            return;
        }
        // Only a native KO can retire the human. A CPU must actually be
        // playable before the transfer, including the zero-HP boundary.
        alive[i] = !f[0x1B2];
        if (s.roundControls[i].cpu) {
            alive[i] = alive[i] && f[3] == 1 && !f[0x173] && teamAt<int>(f, 0xB8) > 0;
        } else if (f[3]) {
            return;
        }
    }
    bool changed = false;
    for (;;) {
        const auto ev = s.evaluateTakeover(alive);
        if (!ev.happened) {
            break;
        }
        clearTeamInput(ev.fromSlot);
        clearTeamInput(ev.toSlot);
        tagFighterBody(ev.toSlot)[3] = 0;
        // The defeated human remains on its original native human track, now neutral.
        changed = true;
    }
    if (changed) {
        publishTeamControls();
    }
}

void appendTeamNeutral(unsigned slot) noexcept {
    DWORD zero = 0;
    const auto recorder = gameImage + 0x099B90;
    __asm {
        lea edx, zero
        push edx
        push edx
        mov ecx, slot
        call recorder
        add esp, 8
    }
}

void __cdecl teamInputFrameHook() {
    const auto orig = i18n::host<void(__cdecl*)()>(kTeamInputFrameTarget);
    const auto consume = [orig] {
        orig();
        if (online().ownsBattle()) {
            online().battle().consumedInputs();
        }
    };
    if (!g_teamCircuit || !gameRef(0x3B40A4) || gameImage[0x1C441F]) {
        return consume();
    }
    if (!gameImage[0x1CA79A] && !gameRef(0x1C9C60)) {
        ++g_team.round.tick;
        for (auto& n : g_team.session.takeoverBannerTicks) {
            if (n) {
                --n;
            }
        }
    }
    // Both recording and playback run the same KO test before AI consumes RNG.
    // MBTM v1 has no event extension. 0C5AEA remains the only playback clock.
    if (online().ownsBattle()) {
        return consume();
    }
    processTeamTakeover();
    const bool recording = !isTeamReplayPlayback() && gameRef(mbaa::rva::battle::kRecording) == 1 &&
                           gameRef<int>(0x3E9C40) > 0 && gameImage[0x1CA79A] != 2;
    DWORD skipped = 0;
    if (recording) {
        for (unsigned i = 0; i < 4; ++i) {
            const auto* slot = gameRef<BYTE*>(0x3ACB50 + 4 * i);
            if (slot && slot[0] && slot[7] && slot[4] < 4 && slot == tagFighterSlot(slot[4])) {
                skipped |= 1u << slot[4];
            }
        }
    }
    orig();
    if (skipped) {
        for (unsigned i = 0; i < 4; ++i) {
            if (skipped & (1u << i)) {
                appendTeamNeutral(i);
            }
        }
    }
}

// --- Pause & Command List Routing ---

void __fastcall teamPauseHook(DWORD* start, DWORD* activity) {
    if (online().battle().suppressPause(start, activity)) {
        return;
    }
    const auto orig =
        reinterpret_cast<void(__fastcall*)(DWORD*, DWORD*)>(gameImage + kTeamPauseTarget);
    if (!g_teamCircuit || isTeamReplayPlayback()) {
        return orig(start, activity);
    }
    const DWORD owner = gameRef(0x1CB658);
    orig(start, activity);
    *start = 0; // native 0A2C52 assumes port == fighter, which fails after takeover
    gameRef(0x1CB658) = owner;
    if (gameImage[0x1C444E] == 1 || gameRef(0x1CA98C) || gameImage[0x1CA79A] == 2 ||
        gameImage[0x1C513F] || gameRef(0x3E9C50) == 1) {
        return;
    }
    DWORD ports = 0;
    for (int p : g_teamSlotPort) {
        if (p >= 0 && p < 4) {
            ports |= 1u << p;
        }
    }
    if (!ports) {
        ports = 1u << (g_team.menuPort & 3u); // CPU exhibition
    }
    const auto checkStart = reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + 0x0A2CA0);
    for (unsigned p = 0; p < 4; ++p) {
        if (!(ports & (1u << p)) || !checkStart(p)) {
            continue;
        }
        gameRef(0x1CB658) = p;
        *start = 1;
        *activity |= 1;
        break;
    }
}

int teamCommandList(DWORD port) noexcept {
    unsigned rep[] = {0, 1};
    for (unsigned side = 0; side < 2; ++side) {
        if (!teamLiving(side) && teamLiving(side + 2)) {
            rep[side] += 2;
        }
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (g_teamSlotPort[i] < 0 || static_cast<DWORD>(g_teamSlotPort[i]) != port ||
            !teamLiving(i)) {
            continue;
        }
        rep[i & 1] = i;
        if (gameRef(0x3B4100) == 1) {
            gameRef(0x3B40FC) = i & 1;
            gameRef(0x3B4100) = 2;
        }
    }
    DWORD cid[2], moon[2];
    for (unsigned t = 0; t != 2; ++t) {
        auto* cfg = tagSlotCfg(t);
        cid[t] = cfg[2];
        moon[t] = cfg[5];
        cfg[2] = teamPick(rep[t]).charId;
        cfg[5] = teamPick(rep[t]).moon;
    }
    const int ret =
        reinterpret_cast<int(__fastcall*)(DWORD)>(gameImage + kTagCmdListOpenTarget)(port);
    for (unsigned t = 0; t != 2; ++t) {
        tagSlotCfg(t)[2] = cid[t];
        tagSlotCfg(t)[5] = moon[t];
    }
    return ret;
}
} // namespace mbaacc
