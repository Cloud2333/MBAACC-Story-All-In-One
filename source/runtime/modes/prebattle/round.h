#pragma once
// Round-zero intro validation, activation, cleanup, and online agreement handoff.
#include "cross.h"

inline namespace mbaacc {
namespace intro {
// Validate both scripts. Online voice ownership is independent of local playback.
bool available(unsigned side) noexcept {
    const unsigned slot = g_prebattle.starterSlot[side], cid = g_prebattle.starterCid[side];
    const auto id = g_prebattle.sideVariant[side];
    const auto* b = tagFighterBody(slot);
    const auto* partner = tagFighterBody(side + 2);
    switch (id) {
    case IntroId::ArcCielCross_Legacy:
        return isCross() && slot == side && g_introMatch.load.cid[side] == cid &&
               (cid == 1 || cid == 2) && g_prebattle.starterCid[side ^ 1] == 3 - cid &&
               crossScript(b, cid);
    case IntroId::AkihaKohaku_ReactMbac:
    case IntroId::AkihaKohaku_Mb2002: {
        const bool react = id == IntroId::AkihaKohaku_ReactMbac;
        if (cid == 3) {
            return hasVoiceCue(slot, react ? 52 : 248) && frame(b, 50, 8) && ends(b, 50, 26) &&
                   matches(command(frame(b, 50, 0), 0, false), {8, 0, 256, 0, 0, 0, 0, 0, 1});
        }
        return cid == 6 && hasVoiceCue(slot, react ? 226 : 225) && frame(b, 49, 1) && ends(b, 50, 11);
    }
    case IntroId::AkaAkihaShiki_Mb2002:
        return hasVoiceCue(slot, 248) && frame(b, 50, 1);
    case IntroId::ShikiArc_Mb2002:
    case IntroId::ShikiArc_ReactMbac: {
        const bool mb = id == IntroId::ShikiArc_Mb2002;
        if (cid == 7) {
            return hasVoiceCue(slot, mb ? 248 : 237) && frame(b, 49, 1);
        }
        return cid == 1 && hasVoiceCue(slot, mb ? 46 : 248) && frame(b, 50, 44);
    }
    case IntroId::ShikiNanaya_Mb2002:
    case IntroId::ShikiNanaya_ReactMbac:
        if (cid == 15) {
            return hasVoiceCue(slot, 240) && hasVoiceCue(slot, 241) && ends(b, 51, 13);
        }
        return cid == 7 && hasVoiceCue(slot, id == IntroId::ShikiNanaya_Mb2002 ? 249 : 236) &&
               frame(b, 49, 10);
    case IntroId::HisuiShiki_Legacy:
        return hasVoiceCue(slot, 248) && frame(b, 50, 10);
    case IntroId::GAkihaShiki_React:
        return cid == 16 ? hasVoiceCue(slot, 95) && frame(b, 50, 1) : cid == 7 && ends(b, 48, 7);
    case IntroId::NeroG666_Mbac:
        return hasVoiceCue(slot, 52) && frame(b, 50, 17) && ends(b, 46, 10);
    case IntroId::MiyakoRare_Mb2002: {
        const auto* start = frame(b, 992, 0);
        return hasVoiceCue(slot, 41) && start && start[0x41] == 3 && ends(b, 992, 16) &&
               matches(command(start, 0), {1, 80, 0, 0, 0, 1}) &&
               matches(command(start, 1), {1, 81}) &&
               matches(command(start, 2), {1, 82, -128, 0, 0, 1}) && frame(b, 80, 11) &&
               frame(b, 81, 2) && matches(command(frame(b, 82, 13), 0), {9, 1, 41}) &&
               frame(b, 82, 22);
    }
    case IntroId::MechHisuiRare_Legacy:
        return hasVoiceCue(slot, 45) && hasVoiceCue(slot, 46) && ends(b, 992, 3) &&
               matches(command(frame(b, 992, 0), 1), {1, 993, 29, 0, 0, 1}) &&
               matches(command(frame(b, 992, 2), 0, false), {33, 3, 255}) &&
               matches(command(frame(b, 993, 2), 0), {9, 1, 45, 0, 2});
    case IntroId::DuoMechNeco_Ps2Aa:
        return duo(side, cid) && hasVoiceCue(slot, 222) && hasVoiceCue(side + 2, 200) && ends(b, 50, 4) &&
               ends(partner, 50, 4);
    case IntroId::DuoKohakuMech_Ps2Aa:
        return duo(side, cid) && hasVoiceCue(slot, 200) && hasVoiceCue(side + 2, 216) &&
               matches(command(frame(b, 50, 1), 0), {6, 150, 50}) && ends(b, 50, 19) &&
               ends(partner, 50, 4) && matches(command(frame(partner, 50, 4), 1), {6, 105, 1, 1});
    case IntroId::ArchetypeEarthMirror_Unlock:
        return hasVoiceCue(slot, 152) && hasVoiceCue(slot, 153) && frame(b, 55, 14) && frame(b, 50, 1) &&
               matches(command(frame(b, 55, 0), 3, false), {21, 12, 51});
    case IntroId::ArchetypeEarth_Ps2BArc:
        return hasVoiceCue(slot, 0) && frame(b, 55, 1);
    case IntroId::CielSerious_Mb2002:
    case IntroId::CielSerious_ReactMbac:
        return hasVoiceCue(slot, id == IntroId::CielSerious_Mb2002 ? 48 : 49) && hasVoiceCue(slot, 56) &&
               frame(b, 49, 3) && frame(b, 50, 32) && ends(b, 50, 38);
    default:
        return true;
    }
}
} // namespace intro

void finishPrebattleIntro(bool skipped) noexcept {
    intro::finishCross();
    g_introHot = 0;
    for (unsigned s = 0; s < 2; ++s) {
        if (g_prebattle.active) {
            intro::releaseChildren(s);
            if (skipped) {
                intro::stopVoices(s);
            }
        }
        intro::events[s] = {};
    }
    g_prebattle.clearRoundIntro(); // Keep the live record through later rounds and Save Replay.
}

bool beginOnlineIntro(const IntroMatch& match, IntroMode mode) noexcept {
    auto& bridge = online().battle();
    const auto& setup = bridge.setup();
    const auto* cid = match.load.cid;
    netplay::bridge::Intro intro{};
    return bridge.takeIntro(cid[0], cid[1], intro) && intro.subSeed == setup.intro.subSeed &&
           intro.id[0] == setup.intro.id[0] && intro.id[1] == setup.intro.id[1] &&
           g_prebattle.beginAgreedMatch(mode, cid[0], cid[1], match.stage, intro.id[0], intro.id[1],
                                        intro.subSeed);
}

void initPrebattleRound() noexcept {
    auto& m = g_introMatch;
    const bool agreed = online().ownsBattle() && !battleWord(0x1BC324) && !m.consumed;
    if (agreed && !online().battle().setup().intro.subSeed) {
        // Intro extensions disabled. Consume the native/default decision once.
        netplay::bridge::Intro native{};
        if (!online().battle().takeIntro(tagSlotCfg(0)[2], tagSlotCfg(1)[2], native)) {
            online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
        }
        m.consumed = true;
    }
    const auto snap = i18n::active();
    const bool replayReset = !battleWord(0x1BC324) && m.consumed && m.load.recording == 2 &&
                             !m.load.onlineGeneration;
    if (battleWord(0x1BC324) || (m.consumed && !replayReset)) {
        finishPrebattleIntro(false);
    } else {
        if (replayReset) {
            finishPrebattleIntro(true);
        }
        if (m.load.generation && authorizedPrebattle(m.load, false) &&
            m.stage == battleWord(kLoadedStage) && introStage(m.load, m.stage, false) && snap &&
            m.load.locale == snap->epoch && intro::fighter(0, m.load.cid[0]) &&
            intro::fighter(1, m.load.cid[1])) {
            m.consumed = true;
            const auto mode = m.load.tag ? IntroMode::TagLocal : IntroMode::VsLocal;
            const bool started =
                m.load.onlineGeneration ? beginOnlineIntro(m, mode)
                : m.load.recording == 2
                    ? g_prebattle.beginReplayMatch(g_introPlayback.record, 0, 1)
                    : g_prebattle.beginLiveMatch(mode, 0, m.load.cid[0], 1, m.load.cid[1], m.stage);
            if (started && intro::available(0) && intro::available(1) && intro::prepareCross()) {
                m.generation = g_prebattle.matchGeneration;
                m.initializing = m.generation;
                g_introHot = 1;
            } else {
                resetPrebattleMatch();
            }
        } else {
            resetPrebattle();
        }
    }
    g_prebattle.duringRoundInit([]() noexcept {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalRoundInitTarget)();
    });
    m.initializing = 0;
    if (g_prebattle.active &&
        (!intro::inRound() || !intro::starter(0) || !intro::starter(1) ||
         (intro::isCross() &&
          (!intro::crossContext() || !intro::enterCross(intro::setCrossPattern))))) {
        resetPrebattleMatch();
    }
    if (agreed && online().battle().setup().intro.subSeed && !g_prebattle.active) {
        online().battle().requestExit(netplay::bridge::Exit::SetupFailed);
    }
}
} // namespace mbaacc
