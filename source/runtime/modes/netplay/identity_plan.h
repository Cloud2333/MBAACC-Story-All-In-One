#pragma once
// Gameplay manifest hashing, HostHooks contract, and room-to-match planning helpers.
#include "css_sync.h"
#include "steam_transport.h"
#include "match_runtime.h"
#include "../../i18n/catalog.h"
#include <d3d9.h>
#include <mutex>
#include <optional>
#include <utility>

namespace netplay {
// === Gameplay Manifest Verification ===

// The loaded Catalog has already validated the release and every listed file.
// Recheck the simulation subset on admission. Language, release revision,
// sprite sheets, palettes, text-only command lists and audio are not inputs.
inline bool gameplayPath(std::string_view path) noexcept {
    const auto begins = [path](std::string_view s) {
        return path.substr(0, s.size()) == s;
    };
    const auto ends = [path](std::string_view s) {
        return path.size() >= s.size() && path.substr(path.size() - s.size()) == s;
    };
    return ends(".ha6") || ends(".cpf") || ends(".pat") ||
           (begins("bg/") && (ends(".dat") || ends(".ini"))) ||
           (begins("eboss/data/") && ends(".txt")) ||
           (begins("data/") && ends(".txt") && !ends("_selist.txt"));
}
using mbaa::hexDigest;
template <class Records>
inline std::string gameplayRecords(const Records& records) {
    std::map<std::string, std::string_view> entries;
    size_t manifestBytes = sizeof("MCN1 gameplay v1\n") - 1;
    for (const auto& item : records) {
        const auto& file = item.second;
        if (file.mode != "base" && file.mode != "vs") {
            continue;
        }
        const size_t langLen = file.lang.size();
        const size_t modeLen = file.mode.size();
        const size_t prefixLen = langLen + 1 + modeLen + 1;
        if (file.rel_path.size() < prefixLen ||
            file.rel_path.compare(0, langLen, file.lang) != 0 ||
            file.rel_path[langLen] != '/' ||
            file.rel_path.compare(langLen + 1, modeLen, file.mode) != 0 ||
            file.rel_path[langLen + 1 + modeLen] != '/') {
            return {};
        }
        const std::string_view path(file.rel_path.data() + prefixLen,
                                    file.rel_path.size() - prefixLen);
        if (!gameplayPath(path)) {
            continue;
        }
        uint8_t hash[32]{};
        if (!transport::sha256File(file.physical.c_str(), hash) || file.sha256 != hexDigest(hash)) {
            return {};
        }
        std::string key;
        key.reserve(modeLen + 1 + path.size());
        key.append(file.mode);
        key.push_back('/');
        key.append(path);
        const std::string_view digest(file.sha256);
        const auto [it, inserted] = entries.emplace(std::move(key), digest);
        if (!inserted) {
            if (it->second != digest) {
                return {};
            }
        } else {
            manifestBytes += digest.size() + 2 + it->first.size() + 1;
        }
    }
    if (entries.empty()) {
        return {};
    }
    std::string manifest;
    manifest.reserve(manifestBytes);
    manifest.append("MCN1 gameplay v1\n");
    for (const auto& [pathKey, digest] : entries) {
        manifest.append(digest);
        manifest.append("  ", 2);
        manifest.append(pathKey);
        manifest.push_back('\n');
    }
    return manifest;
}
inline std::string buildGameplayManifest(const i18n::Catalog& catalog) {
    return gameplayRecords(catalog.records());
}

// === Host Runtime Hooks ===

struct HostHooks {
    rollback::Ports runtime{};
    bridge::Host battle{};
    // Sample local hardware only. Include the local external F level, if used.
    sync::CanonicalInput (*sample)(void*, unsigned port) noexcept = nullptr;
    // Sample local physical Cancel/Escape for spectators without reading 0x3D8890..0x3D8A9F.
    bool (*spectatorCancel)(void*, unsigned port, bool* focused) noexcept = nullptr;
    sync::TagBinding binding = sync::TagBinding::External;
    bridge::CustomModeSnapshot (*snapshot)(void*) noexcept = nullptr;
    // Supply the original 07A5E0 wrapper, or leave null to use the image RVA.
    void (*scene)(void* self) = nullptr;
    // Bind the same team_hud::drawTeamNameCssBanner used on the offline screen.
    CssSync::TeamBanner cssTeamBanner = nullptr;
    const char* tagLabel = nullptr;
    uint32_t teamOutlineUi = 1; // 0=Off, 1=Auto, 2=On
    void (*cycleTagBinding)(unsigned port, int delta) noexcept = nullptr;
    void (*cycleTeamOutline)(int delta) noexcept = nullptr;
    bool (*heatAvailable)(unsigned side) noexcept = nullptr;
    uint64_t (*clockUs)() noexcept = nullptr;
    const wchar_t* modDir = nullptr;
    void (*route)(unsigned seat, unsigned raw, unsigned ping, unsigned jitter, unsigned samples,
                  uint64_t nowMs, const steam::SessionState*, transport::TransportPolicy,
                  transport::LinkRoute) noexcept = nullptr;
    void (*p2pDiag)(unsigned seat, uint64_t nowMs, const char* event, transport::TransportPolicy,
                    const transport::DirectDiag&) noexcept = nullptr;
};
// === Room Wire Encoding & Match Planning ===

namespace coordinator_detail {
using wire::Id;
using Role = wire::SeatRole;
inline wire::Room encode(const menu::Room& source, menu::Phase phase,
                         menu::Status reason) noexcept {
    wire::Room r{};
    const auto& s = source.rules;
    r.flags = uint8_t(wire::kScoped | (s.cpu ? wire::kCpuEmpty : 0));
    r.revision = source.revision;
    r.serial = source.serial;
    r.phase = uint8_t(phase);
    r.notice = uint8_t(reason);
    r.rules = {wire::NetMode(s.mode),
               s.bossMoon,
               s.bossMoon,
               s.stages,
               s.intros,
               s.delay ? uint8_t(s.delay - 1) : wire::kAutoDelay,
               2,
               2,
               0,
               0,
               s.mode == menu::Mode::BossRaid ? s.bossChoice : uint8_t{0},
               0,
               s.syncMode,
               s.audioPolicy,
               0};
    const bool inCssOrLaunch =
        phase == menu::Phase::SyncingCss || phase == menu::Phase::LaunchingMatch;
    for (unsigned i = 0; i < 4; ++i) {
        const auto& p = source.seats[i];
        auto& target = r.seats[i];
        target.member = p.id;
        target.ready = p.ready;
        if (p.id) {
            target.role = Role::Human;
        } else if (s.mode == menu::Mode::BossRaid && i >= 2) {
            target.role = inCssOrLaunch ? Role::Cpu : Role::Empty;
        } else if (menu::cpuSeat(source, i)) {
            target.role = Role::Cpu;
        } else if (s.mode == menu::Mode::Tag && source.seats[i ^ 1].id) {
            target.role = Role::Shared;
        }
        if (p.vote != menu::Choice::None) {
            r.voteMask |= sync::seatBit(i);
        }
    }
    for (unsigned i = 0; i < wire::kSpectators; ++i) {
        r.spectators[i] = source.spectators[i].id;
    }
    return r;
}
inline void copyChoices(wire::Room& out, const wire::Room& from) noexcept {
    out.rules.stageId = from.rules.stageId;
    out.rules.matchSeed64 = from.rules.matchSeed64;
    for (unsigned i = 0; i < 4; ++i) {
        auto& p = out.seats[i];
        const auto& s = from.seats[i];
        p.character = s.character;
        p.moon = s.moon;
        p.color = s.color;
        p.committed = s.committed;
    }
}
struct Plan {
    bridge::MatchSetup setup{};
    Id peers[4]{}; // Engine order. No later seat conversion in the input gate.
    uint8_t self{};
    bool spectator{};
    int seat(Id peer) const noexcept {
        if (!peer) {
            return -1;
        }
        for (int i = 0; i < 4; ++i) {
            if (peer == peers[i]) {
                return i;
            }
        }
        return -1;
    }
};
inline bool plan(const wire::Room& r, Id local, Plan& out) noexcept {
    if (!css::valid(r) || !css::allLocked(r) || !r.rules.stageId) {
        return false;
    }
    Plan p{};
    auto& m = p.setup;
    const auto& rules = r.rules;
    m.mode = rules.mode == wire::NetMode::Vs1v1    ? bridge::Mode::Duel
             : rules.mode == wire::NetMode::Tag2v2 ? bridge::Mode::Tag
                                                   : bridge::Mode::Team;
    m.matchSeed64 = rules.matchSeed64;
    m.rounds = rules.rounds;
    m.stageId = uint8_t(rules.stageId);
    m.timerSpeed = rules.timerSpeed;
    m.damageLevel = m.difficulty = 2;
    m.stageAnimation = 1;
    m.allowBoss = rules.allowHiddenBoss;
    m.allowEclipse = rules.allowEMoon;
    m.bossRaid = rules.mode == wire::NetMode::BossRaid ? 1u : 0u;
    for (uint8_t i = 0; i < 4; ++i) {
        const uint8_t slot = wire::physicalSeat(r, i);
        const auto& s = r.seats[i];
        m.seats[slot] = {uint8_t(s.character), s.moon, s.color};
        if (s.member) {
            p.peers[slot] = s.member;
            m.humanMask |= sync::seatBit(slot);
        }
        if (s.role == Role::Cpu && m.mode == bridge::Mode::Tag) {
            m.tagCpuMask |= sync::seatBit(slot);
        }
    }
    if (const int idx = p.seat(local); idx >= 0) {
        p.self = uint8_t(idx);
        p.spectator = false;
    } else if (wire::isSpectator(r, local)) {
        p.self = wire::kSpectatorSeat;
        p.spectator = true;
    } else {
        return false;
    }
    if (rules.allowPrebattleIntro && m.mode != bridge::Mode::Team) {
        const auto mode = m.mode == bridge::Mode::Tag ? prebattle::IntroModeKind::TagLocal
                                                      : prebattle::IntroModeKind::VsLocal;
        const auto a = m.seats[0].cid, b = m.seats[2].cid;
        prebattle::IntroSelector rng(wire::syncMatchId(m.matchSeed64) ^ 0x5C315ADBu);
        const auto intro = prebattle::selectMatchIntro(rng, mode, a, b);
        if (!intro.introSubSeed) {
            return false;
        }
        m.intro = {{uint16_t(intro.sideVariant[0]), uint16_t(intro.sideVariant[1])},
                   intro.introSubSeed};
    }
    if (!bridge::validSetup(m)) {
        return false;
    }
    out = p;
    return true;
}
inline bridge::SeatInput unpack(sync::CanonicalInput x) noexcept {
    return {sync::direction(x),
            uint8_t(sync::mappedButtons(x, sync::Bank::Battle)),
            uint8_t(!!(x.bits & sync::VirtualTagF)),
            uint8_t(!!(x.bits & sync::Start)),
            uint8_t((x.bits >> 21) & 3),
            uint8_t((x.bits >> 16) & 15),
            uint8_t(!!(x.bits & sync::ExtraButton))};
}
} // namespace coordinator_detail
} // namespace netplay
