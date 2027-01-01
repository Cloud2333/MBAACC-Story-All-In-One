#pragma once
// Native fighter/object inspection, PAT/frame/command accessors, and intro child/voice tracking.
#include "../boss_rush/host.h"
#include "../tag/hud.h"

inline namespace mbaacc {
bool shikiBossRushGAkihaPreFightDialogue() {
    if (!g_bossRush.regularMatchActive() || !ownsRushRun() ||
        g_bossRush.playerActor != boss_rush::shikiId) {
        return false;
    }
    const auto* r = arcadeRoute(g_bossRush.side);
    return r[0] == boss_rush::gAkihaRouteIndex && !r[kRushIntrusion] &&
           arcadeFighter(g_bossRush.side ^ 1u)[2] == boss_rush::gAkihaId;
}

struct IntroPair {
    BYTE* shiki = nullptr;
    BYTE* akiha = nullptr;

    bool valid() const noexcept {
        return shiki && akiha;
    }
};

IntroPair introPair() noexcept {
    IntroPair pair;
    if (!shikiBossRushGAkihaPreFightDialogue() || battleWord(0x1BC324) ||
        battleWord(kVnCurrentScreen) != 1) {
        return pair;
    }
    for (unsigned slot = 0; slot < 4; ++slot) {
        BYTE* body = tagFighterBody(slot);
        if (!body[-4] || body[0x174]) {
            continue;
        }
        if (body[1] == boss_rush::shikiId && body[0x2F0] == g_bossRush.side) {
            pair.shiki = body;
        } else if (body[1] == boss_rush::gAkihaId && body[0x2F0] == (g_bossRush.side ^ 1u)) {
            pair.akiha = body;
        }
    }
    return pair;
}

boss_rush::GAkihaIntroContext introContext(const IntroPair& pair) noexcept {
    const auto* r = arcadeRoute(g_bossRush.side);
    const auto* row = r + 3 + 9 * boss_rush::gAkihaRouteIndex;
    return {g_bossRush,
            g_bossRush.side,
            r[0],
            r[1],
            row[4],
            battleWord(0x1BC324),
            pair.valid() ? pair.akiha[1] : ~0u,
            static_cast<int>(row[7])};
}

// Native pattern and frame arrays can be strided records or pointer tables.
namespace intro {
using Cmd = const int*;

template <class T> T at(const BYTE* b, unsigned off) noexcept {
    return mbaa::load<T>(b, off);
}

const BYTE* element(const DWORD* t, DWORD i) noexcept {
    if (!t || !t[1] || i >= t[3] || (!t[0] && !t[2])) {
        return nullptr;
    }
    return t[0] ? reinterpret_cast<const BYTE* const*>(t[1])[i]
                : reinterpret_cast<const BYTE*>(t[1]) + i * t[2];
}

const DWORD* frames(const BYTE* b, DWORD pat) noexcept {
    const auto* ref = at<const DWORD* const*>(b, 0x32C);
    const BYTE* p = ref && *ref ? element(reinterpret_cast<const DWORD*>((*ref)[1]), pat) : nullptr;
    return p ? at<const DWORD*>(p, 0x34) : nullptr;
}

const BYTE* frame(const BYTE* b, DWORD pat, DWORD f) noexcept {
    return element(frames(b, pat), f);
}

bool on(const BYTE* b, DWORD pat, DWORD f) noexcept {
    return at<DWORD>(b, 0x0C) == pat && at<DWORD>(b, 0x10) == f;
}

Cmd command(const BYTE* f, unsigned index, bool ef = true) noexcept {
    if (!f || index >= f[ef ? 0x41 : 0x40]) {
        return nullptr;
    }
    const auto* v = at<Cmd const*>(f, ef ? 0x48 : 0x44);
    return v ? v[index] : nullptr;
}

int commandIndex(const BYTE* b, Cmd cmd, bool ef) noexcept {
    const auto* f = at<const BYTE*>(b, 0x31C);
    if (!f || !cmd || f != frame(b, at<DWORD>(b, 0x0C), at<DWORD>(b, 0x10))) {
        return -1;
    }
    const unsigned count = f[ef ? 0x41 : 0x40];
    const auto* v = at<Cmd const*>(f, ef ? 0x48 : 0x44);
    if (!v) {
        return -1;
    }
    for (unsigned i = 0; i < count; ++i) {
        if (v[i] == cmd) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool matches(Cmd c, std::initializer_list<int> signature) noexcept {
    return c && std::equal(signature.begin(), signature.end(), c);
}

bool ends(const BYTE* b, DWORD pat, DWORD f) noexcept {
    return matches(command(frame(b, pat, f), 0), {6, 254});
}

bool fighter(unsigned slot, DWORD cid) noexcept {
    if (slot >= 4) {
        return false;
    }
    const auto* b = tagFighterBody(slot);
    return b[-4] && b[0] == slot && b[1] == cid && b[0x2F0] == (slot & 1) && b[5] < 0xF0 &&
           at<DWORD>(b, 0x32C) != 0;
}

bool starter(unsigned side) noexcept {
    if (side >= 2) {
        return false;
    }
    const unsigned s = g_prebattle.starterSlot[side];
    return fighter(s, g_prebattle.starterCid[side]) && tagTeamInfo(side)[0] == s &&
           !tagFighterBody(s)[0x174];
}

bool poolObject(const BYTE* b) noexcept {
    if (!b) {
        return false;
    }
    const auto addr = reinterpret_cast<uintptr_t>(b);
    const auto base = reinterpret_cast<uintptr_t>(gameImage + 0x2E28F4);
    if (addr < base) {
        return false;
    }
    const uintptr_t delta = addr - base;
    return delta < 1000u * 0x33Cu && !(delta % 0x33Cu) && b[-4] && b[5] >= 0xF0 && !b[0x2F1];
}

bool ownedChild(const BYTE* b, const BYTE* root) noexcept {
    if (!poolObject(b) || at<const BYTE*>(b, 0x2C8) != root || b[0] != root[0] ||
        b[0x2F0] != root[0x2F0] || at<DWORD>(b, 0x32C) != at<DWORD>(root, 0x32C)) {
        return false;
    }
    const auto* parent = at<const BYTE*>(b, 0x2CC);
    return parent == root || (poolObject(parent) && at<const BYTE*>(parent, 0x2C8) == root &&
                              at<DWORD>(parent, 0x32C) == at<DWORD>(root, 0x32C));
}

bool inRound() noexcept {
    const auto& m = g_introMatch;
    const auto phase = gameImage[0x1CA79A];
    return g_introHot && g_prebattle.active && m.generation == g_prebattle.matchGeneration &&
           !battleWord(0x1BC324) && (phase == 2 || (phase < 2 && m.initializing == m.generation)) &&
           battleWord(kVnCurrentScreen) == 1 &&
           battleWord(mbaa::rva::battle::kMode) == m.load.mode &&
           battleWord(mbaa::rva::battle::kRecording) == m.load.recording && !gameImage[0x1C444E] &&
           !battleWord(0x1BF840) && m.load.tag == isTagBattleActive() && !isTeamActive() &&
           !isTeamReplayOwned() && !isSurvivalActive() && !giant_attack::active() &&
           !special::active() && !g_storyEdition &&
           (m.load.onlineGeneration ? onlineIntroLease(m.load) : offlineBattleContext());
}

int owner(const BYTE* b) noexcept {
    if (!inRound() || !b || b[0x2F0] > 1) {
        return -1;
    }
    const auto side = b[0x2F0];
    if (!starter(side)) {
        return -1;
    }
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    return b == root || ownedChild(b, root) ? side : -1;
}

bool opponent(unsigned side, DWORD cid) noexcept {
    return g_prebattle.active && side < 2 && cid == g_prebattle.starterCid[side ^ 1u] &&
           starter(side ^ 1u);
}

struct Child {
    BYTE* body = nullptr;
    DWORD pat = 0;
    BYTE stamp = 0;
};

struct Voice {
    DWORD index = 0;
    void* sound = nullptr;
};

struct Events {
    Child children[3]{};
    Voice voices[8]{};
    unsigned count = 0;
    bool partnerCue = false, mainCue = false, ended = false;
};

Events events[2];

void releaseChildren(unsigned side) noexcept {
    if (side >= 2 || g_prebattle.starterSlot[side] >= 4) {
        return;
    }
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    for (auto& saved : events[side].children) {
        const auto entry = saved;
        saved = {};
        BYTE* b = entry.body;
        if (b && ownedChild(b, root) && b[-3] == entry.stamp && at<DWORD>(b, 0x0C) == entry.pat &&
            at<const BYTE*>(b, 0x2CC) == root) {
            reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + 0x0AA1F0)(b);
        }
    }
}

void* voice(unsigned slot, unsigned v) noexcept {
    if (slot >= 4 || v >= 250) {
        return nullptr;
    }
    return at<void*>(gameImage, 0x3D2D90 + 4 * (400 + slot * 250 + v));
}

bool hasVoiceCue(unsigned slot, unsigned v) noexcept {
    // The loader already validated the agreed intro and its assets. A missing
    // local playback object must not alter selection, remapping or EF9 RNG.
    return slot < 4 && v < 250 && (online().ownsBattle() || voice(slot, v));
}

void remember(unsigned slot, unsigned v) noexcept {
    if (!hasVoiceCue(slot, v)) {
        return;
    }
    auto& e = events[slot & 1];
    const DWORD index = 400 + slot * 250 + v;
    for (unsigned i = 0; i < e.count; ++i) {
        if (e.voices[i].index == index) {
            return;
        }
    }
    if (e.count < std::size(e.voices)) {
        e.voices[e.count++] = {index, voice(slot, v)};
    }
}

void stopVoices(unsigned side) noexcept {
    const auto& e = events[side];
    if (!e.count) {
        return;
    }
    const bool onlineBattle = online().ownsBattle();
    for (unsigned i = 0; i < e.count; ++i) {
        const auto& v = e.voices[i];
        if (onlineBattle) {
            gameImage[0x3D47B0 + v.index] = 0;
            using namespace netplay::rollback;
            StepScope::capture({CueKind::Stop, v.index, side, i});
            continue;
        }
        if (!v.sound || at<void*>(gameImage, 0x3D2D90 + 4 * v.index) != v.sound) {
            continue;
        }
        gameImage[0x3D47B0 + v.index] = 0;
        // Same stop method as 4B64C8, restricted to this intro's own cues.
        const auto* methods = *reinterpret_cast<const DWORD* const*>(v.sound);
        reinterpret_cast<void(__thiscall*)(void*)>(methods[1])(v.sound);
    }
}

bool hasPoolSpace(unsigned needed) noexcept {
    if (!needed) {
        return true;
    }
    const auto* p = gameImage + 0x2E28F0;
    for (unsigned i = 0; i < 1000; ++i, p += 0x33C) {
        if (!*p && !--needed) {
            return true;
        }
    }
    return false;
}

bool duo(unsigned side, unsigned cid) noexcept {
    return g_prebattle.modeKind == IntroMode::VsLocal && (cid == 34 || cid == 35) &&
           fighter(side + 2, cid) && tagTeamInfo(side)[3] == 1 &&
           at<DWORD>(tagFighterBody(side), 0x32C) != at<DWORD>(tagFighterBody(side + 2), 0x32C);
}
} // namespace intro
} // namespace mbaacc
