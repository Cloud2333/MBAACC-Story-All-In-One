#pragma once
// Prebattle script-hook callbacks for IF21/IF32 branches, voice remapping, and duo/rare effects.
#include "round.h"

inline namespace mbaacc {
namespace intro {
// --- Hook Register Frame & Condition Hooks (IF21 / IF32) ---

// pushfd / pushad layout at EBP after MBAACC_SAVE_STATE. H is the original
// host EBP, not the address of this save area. Each nested dispatch gets its own.
struct Saved {
    BYTE* edi;
    Cmd esi;
    DWORD* host;
    DWORD esp, ebx, edx, ecx, eax, flags;
};

static_assert(sizeof(Saved) == 0x24 && offsetof(Saved, edx) == 0x14 &&
              offsetof(Saved, eax) == 0x1C);

enum IfPath { Native, Miss, Hit, Force };

bool ps2EarthCondition(int index, Cmd c) noexcept {
    switch (index) {
    case 0:
        return matches(c, {21, 2, 9, 10, 11, 13, -1, 0, 1});
    case 1:
        return matches(c, {21, 2, 17, 31, -1, 0, 0, 0, 1});
    case 2:
        return matches(c, {21, 4, 1});
    case 3:
        return matches(c, {21, 12, 51});
    case 4:
        return matches(c, {21, 7, 12});
    default:
        return false;
    }
}

int __stdcall condition(Saved* regs) noexcept {
    auto* b = regs->edi;
    const auto c = regs->esi;
    const int s = owner(b);
    if (s < 0 || regs->host[1] != reinterpret_cast<DWORD>(gameImage + 0x0BFB4C)) {
        return Native;
    }
    const int index = commandIndex(b, c, false);
    if (index < 0) {
        return Native;
    }
    const unsigned slot = g_prebattle.starterSlot[s];
    const auto id = g_prebattle.sideVariant[s];
    const auto cid = g_prebattle.starterCid[s];
    const bool tagIntro =
        g_prebattle.shouldAllowTagIf21(slot, battleWord(0x1BC324), gameImage[0x1CA79A]);
    if (g_introMatch.load.tag && (!tagIntro || !starter(s ^ 1))) {
        return Miss;
    }
    if (index == 0 && b == tagFighterBody(slot) && on(b, 50, 0) && !g_prebattle.sideApplied[s]) {
        DWORD target = UINT32_MAX;
        bool rare = false;
        switch (id) {
        case IntroId::AkihaKohaku_ReactMbac:
        case IntroId::AkihaKohaku_Mb2002:
            if (cid == 3 && matches(c, {8, 0, 256, 0, 0, 0, 0, 0, 1})) {
                target = 8;
            }
            break;
        case IntroId::NeroG666_Mbac:
            if (matches(c, {21, 17, 20})) {
                target = 17;
            }
            break;
        case IntroId::CielSerious_Mb2002:
        case IntroId::CielSerious_ReactMbac:
            if (matches(c, {21, 32, 9, 10, 11, 12, 15, 17, 1})) {
                target = 32;
            }
            break;
        case IntroId::MiyakoRare_Mb2002:
            rare = matches(c, {21, 17, 20});
            break;
        case IntroId::MechHisuiRare_Legacy:
            rare = matches(c, {8, 5, 3, 0, 0, 0, 0, 0, 1});
            break;
        default:
            break;
        }
        if (rare && hasPoolSpace(8)) {
            target = 0;
        }
        if (target != UINT32_MAX && frame(b, rare ? 992 : 50, target) &&
            g_prebattle.markSideApplied(slot, g_introMatch.generation)) {
            if (rare) {
                // 992 is a PAT, never a frame of the stock 50. Initialize the
                // new table once, then 4C27FA refreshes its frame 0 and runs E1.
                *reinterpret_cast<DWORD*>(b + 0x0C) = 992;
                reinterpret_cast<void(__thiscall*)(BYTE*)>(gameImage + kIntroSetPattern)(b);
            }
            regs->eax = target;
            return Force;
        }
    }
    if (c[0] != 21) {
        return Native;
    }
    if (id == IntroId::ArchetypeEarth_Ps2BArc && cid == 51 && poolObject(b) && on(b, 55, 0) &&
        ps2EarthCondition(index, c)) {
        return Miss; // Retain the natural fallthrough to 55.1.
    }
    if (!tagIntro) {
        return Native;
    }
    if (c[1] < 0 || !frame(b, at<DWORD>(b, 0x0C), static_cast<DWORD>(c[1]))) {
        return Miss;
    }
    const int last = c[8] ? 7 : 2;
    for (int i = 2; i <= last && c[i] >= 0; ++i) {
        if (opponent(s, static_cast<DWORD>(c[i]))) {
            return Hit;
        }
    }
    return Miss;
}

void __stdcall mirror(Saved* regs) noexcept {
    // 4C203C writes ECX (the root). Never authorize a child IF32 there.
    // Both 55.0 children already branch directly to 55.12 via IF21.
    auto* b = reinterpret_cast<BYTE*>(regs->host[-8]);
    if (regs->host[1] != reinterpret_cast<DWORD>(gameImage + 0x0BFB4C) ||
        b != reinterpret_cast<BYTE*>(regs->ecx) || !inRound() || !b || b[0] >= 2 ||
        b != tagFighterBody(b[0]) || !on(b, 50, 0) || !matches(regs->esi, {32, 1, 0, 0}) ||
        commandIndex(b, regs->esi, false) != 0) {
        return;
    }
    const unsigned side = b[0];
    if (g_prebattle.sideVariant[side] == IntroId::ArchetypeEarthMirror_Unlock &&
        g_prebattle.sideVariant[side ^ 1] == IntroId::ArchetypeEarthMirror_Unlock &&
        starter(side) && opponent(side, 51) && (g_prebattle.introSubSeed & 1) == side &&
        g_prebattle.markSideApplied(side, g_introMatch.generation)) {
        regs->edi = reinterpret_cast<BYTE*>(1); // Boolean at this site, test edi,edi follows.
    }
}

// --- Sound Remapping & Directed E9 Hooks ---

bool efCaller(const Saved* regs) noexcept {
    const auto ret = regs->host[1];
    return ret == reinterpret_cast<DWORD>(gameImage + 0x0A9BAA) ||
           ret == reinterpret_cast<DWORD>(gameImage + 0x0C639A);
}

int __stdcall directedSound(Saved* regs) noexcept {
    if (!efCaller(regs) || !g_introMatch.load.tag) {
        return 0;
    }
    const int s = owner(regs->edi);
    if (s < 0 || !g_prebattle.shouldRestrictE9ToStarter(
                     g_prebattle.starterSlot[s], battleWord(0x1BC324), gameImage[0x1CA79A])) {
        return 0;
    }
    // Once the starter is known, a bad target must never fall back to a scan.
    const auto ef = regs->esi;
    regs->eax = commandIndex(regs->edi, ef, true) >= 0 && ef[0] == 9 && ef[8] != 0 &&
                        static_cast<DWORD>(ef[7]) == regs->edx && opponent(s, regs->edx)
                    ? 1u
                    : 0u;
    return 1;
}

int voiceSlot(unsigned side, const BYTE* b, Cmd ef, int index, DWORD v) noexcept {
    const auto id = g_prebattle.sideVariant[side];
    const unsigned cid = g_prebattle.starterCid[side];
    const bool main = b == tagFighterBody(g_prebattle.starterSlot[side]);
    const auto f = at<DWORD>(b, 0x10);
    const auto p = at<DWORD>(b, 0x0C);
    switch (id) {
    case IntroId::AkihaKohaku_ReactMbac:
    case IntroId::AkihaKohaku_Mb2002: {
        const bool react = id == IntroId::AkihaKohaku_ReactMbac;
        if (cid == 3 && main && p == 50 && f == 17 && !index && v == 52) {
            return react ? 52 : 248;
        }
        // The wildcard V242 can lock the frame before the fallback V57..60.
        if (cid == 6 && !main && p == 49 && f == 1 &&
            ((index == 4 && v == 242 && ef[7] == 255 && ef[8] == 2) ||
             (index == 5 && v >= 57 && v <= 60) || (index == 1 && v == 239 && ef[7] == 3))) {
            return react ? 226 : 225;
        }
        break;
    }
    case IntroId::AkaAkihaShiki_Mb2002:
        if (main && p == 50 && f == 1 && !index && v >= 1 && v <= 4) {
            return 248;
        }
        break;
    case IntroId::ShikiArc_Mb2002:
    case IntroId::ShikiArc_ReactMbac: {
        const bool mb = id == IntroId::ShikiArc_Mb2002;
        if (cid == 7 && !main && p == 49 && f == 1 && !index && v == 240 && ef[7] == 1) {
            return mb ? 248 : 237;
        }
        if (cid == 1 && main && p == 50 && (f == 44 || f == 7) && !index && v == 5 && ef[7] == 7) {
            return mb ? 46 : 248;
        }
        break;
    }
    case IntroId::ShikiNanaya_Mb2002:
    case IntroId::ShikiNanaya_ReactMbac:
        if (cid == 7 && !main && p == 49 && !index &&
            ((f == 9 && v == 138) || (f == 10 && v == 139))) {
            return id == IntroId::ShikiNanaya_Mb2002 ? 249 : 236;
        }
        break;
    case IntroId::HisuiShiki_Legacy:
        if (main && p == 50 && f == 10 && !index && v == 46) {
            return 248;
        }
        break;
    case IntroId::GAkihaShiki_React:
        if (cid == 16 && main && p == 50 && f == 1 && !index && v == 4 && ef[7] == 7) {
            return 95;
        }
        break;
    case IntroId::NeroG666_Mbac:
        if (main && p == 46 && f == 3 && !index && v == 52) {
            return 52;
        }
        break;
    case IntroId::MiyakoRare_Mb2002:
        if (!main && p == 82 && f == 13 && !index && v == 41 &&
            events[side].children[2].body == b) {
            return 41;
        }
        break;
    case IntroId::MechHisuiRare_Legacy:
        if (!main && p == 993 && f == 2 && !index && (v == 45 || v == 46) &&
            events[side].children[0].body == b) {
            return 45 + ((g_prebattle.introSubSeed >> side) & 1);
        }
        break;
    case IntroId::ArchetypeEarthMirror_Unlock:
        if (!main && p == 55 && !index && ((f == 13 && v == 152) || (f == 14 && v == 153))) {
            return static_cast<int>(v);
        }
        break;
    case IntroId::ArchetypeEarth_Ps2BArc:
        if (!main && p == 55 && f == 1 && !index && v <= 5) {
            return 0;
        }
        break;
    case IntroId::CielSerious_Mb2002:
    case IntroId::CielSerious_ReactMbac:
        if (main && p == 50 && f == 36 && !index && v == 56) {
            return 56;
        }
        if (!main && p == 49 && !index &&
            ((f == 2 && v >= 238 && v <= 240) || (f == 3 && v >= 241 && v <= 243))) {
            return id == IntroId::CielSerious_Mb2002 ? 48 : 49;
        }
        break;
    default:
        break;
    }
    return -1;
}

void __stdcall remapSound(Saved* regs) noexcept {
    if (!efCaller(regs)) {
        return;
    }
    const BYTE* b = regs->edi;
    const auto ef = regs->esi;
    const int s = owner(b);
    if (s < 0 || !matches(ef, {9, 1}) || regs->ecx != 250u * b[0] ||
        regs->eax != static_cast<DWORD>(ef[2])) {
        return;
    }
    const int index = commandIndex(b, ef, true);
    if (index < 0) {
        return;
    }
    const int v = voiceSlot(s, b, ef, index, regs->eax + regs->edx);
    if (v < 0 || !hasVoiceCue(b[0], v)) {
        return;
    }
    remember(b[0], v);
    // Both the queue and 4294A0 add this post-draw offset to the unmodified base.
    regs->edx = static_cast<DWORD>(v) - regs->eax;
}

// --- Duo & Rare Intro Effect Dispatch ---

using Effect = int(__fastcall*)(BYTE*, Cmd);

void cue(BYTE* b, int v) noexcept {
    if (v < 0 || !hasVoiceCue(b[0], v)) {
        return;
    }
    alignas(16) const int ef[14] = {9, 1, v};
    remember(b[0], v);
    reinterpret_cast<Effect>(gameImage + 0x0B6370)(b, ef);
}

bool duoEffects(BYTE* b, const BYTE* f) noexcept {
    const unsigned side = b[0x2F0];
    if (side > 1 || !starter(side) || at<DWORD>(b, 0x0C) != 50) {
        return false;
    }
    const unsigned cid = g_prebattle.starterCid[side];
    if (!duo(side, cid)) {
        return false;
    }
    auto* main = tagFighterBody(side);
    auto* partner = tagFighterBody(side + 2);
    if ((b != main && b != partner) || at<BYTE*>(main, 0x328) != partner) {
        return false;
    }
    const auto id = g_prebattle.sideVariant[side];
    const bool ps2 = id == IntroId::DuoMechNeco_Ps2Aa || id == IntroId::DuoKohakuMech_Ps2Aa;
    auto& e = events[side];
    if (b == main && on(b, 50, cid == 34 ? 1 : 0)) {
        const unsigned n = cid == 34 ? 1u : 0u;
        const auto skit = command(f, n);
        if (f[0x41] != n + 1 || !matches(skit, {11, 111, 0, 0, 0, 0, 5, 1}) ||
            (n && !matches(command(f, 0), {9, 1, 32}))) {
            return false;
        }
        if (g_prebattle.sideApplied[side]) {
            return true;
        }
        if (n && ps2) {
            // The same readiness gate as E6.150 at 4B5EEA.
            const auto* pf = at<const BYTE*>(partner, 0x31C);
            const auto* state = pf ? at<const BYTE*>(pf, 0x38) : nullptr;
            if (!state || !state[0x11]) {
                return false;
            }
        }
        if (!g_prebattle.markSideApplied(side, g_introMatch.generation)) {
            return false;
        }
        if (n) {
            reinterpret_cast<Effect>(gameImage + 0x0B6370)(main,
                                                           command(f, 0)); // original V32 first
        }
        alignas(16) int ef[14]{};
        if (!ps2) {
            std::memcpy(ef, skit, sizeof(ef));
            ef[1] =
                111 + static_cast<int>(prebattle::nativeDuoSkit(g_prebattle.introSubSeed, side));
            ef[6] = ef[7] = 1; // Keep E11's selection and position draws in the native streams.
            reinterpret_cast<Effect>(gameImage + 0x0AB7F0)(main, ef);
        } else if (cid == 34) {
            ef[0] = 6;
            ef[1] = 150;
            ef[2] = 50;
            reinterpret_cast<Effect>(gameImage + 0x0B47B0)(main, ef);
        } else {
            cue(main, 200); // 35 retains its own 50.1 E6.150(50).
        }
        return true; // All original events for this frame have been accounted for.
    }
    if (!ps2 || !g_prebattle.sideApplied[side]) {
        return false;
    }
    if (cid == 34 && b == main && on(b, 50, 3) && !f[0x41] && !e.mainCue) {
        e.mainCue = true;
        cue(main, 222);
    }
    if (b == partner && !e.partnerCue && at<BYTE*>(partner, 0x328) == main) {
        if (cid == 34 && on(b, 50, 1) && !f[0x41]) {
            e.partnerCue = true;
            cue(partner, 200);
        }
        if (cid == 35 && on(b, 50, 4) && f[0x41] == 2 && matches(command(f, 0), {6, 254}) &&
            matches(command(f, 1), {6, 105, 1, 1})) {
            e.partnerCue = true;
            cue(partner, 216);
        }
    }
    return false; // Preserve both END and the partner counter used by 35's 50.18.
}

int __stdcall effects(BYTE* b, const BYTE* f) noexcept {
    if (!inRound() || !b || !f || f != at<const BYTE*>(b, 0x31C) || b[0x2F0] > 1) {
        return 0;
    }
    const unsigned side = b[0x2F0];
    const auto cid = g_prebattle.starterCid[side];
    if (isCross()) {
        if (cross.generation && b == tagFighterBody(1)) {
            crossAudio(crossTick());
        }
        return 0; // Both final E6.254 commands still execute in the host.
    }
    if (cid == 34 || cid == 35) {
        return duoEffects(b, f) ? 1 : 0;
    }
    const auto id = g_prebattle.sideVariant[side];
    if ((id != IntroId::MiyakoRare_Mb2002 && id != IntroId::MechHisuiRare_Legacy) ||
        !g_prebattle.sideApplied[side] || !starter(side)) {
        return 0;
    }
    const auto* root = tagFighterBody(g_prebattle.starterSlot[side]);
    auto& e = events[side];
    const bool miyako = id == IntroId::MiyakoRare_Mb2002;
    if (b == root && on(root, 992, miyako ? 16 : 3) && matches(command(f, 0), {6, 254})) {
        e.ended = true;
        releaseChildren(side);
    } else if (!e.ended && on(root, 992, 0) && ownedChild(b, root) &&
               at<const BYTE*>(b, 0x2CC) == root && at<DWORD>(b, 0x10) == 0) {
        // E1 refreshes the new child synchronously, including empty EF frames.
        const auto pat = at<DWORD>(b, 0x0C);
        if (miyako ? pat >= 80 && pat <= 82 : pat == 993) {
            auto& child = e.children[miyako ? pat - 80 : 0];
            if (!child.body) {
                child = {b, pat, b[-3]};
            }
        }
    }
    return 0;
}

void __stdcall closeCurtain(DWORD skip, DWORD scanned) noexcept {
    if (skip || scanned == 4) {
        finishPrebattleIntro(skip != 0);
    } else if (cross.generation && !cross.clock.accept(crossTick())) {
        finishPrebattleIntro(true);
    }
}
} // namespace intro
} // namespace mbaacc
