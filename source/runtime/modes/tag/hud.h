#pragma once
// Battle HUD partner mini-bar, portrait redirection, giant-boss Z-layering,
// fighter bench visibility filtering, and 4-slot 16:9 side-panel bezels.
#include "round.h"
#include "../team/session.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// Partner Mini-HUD Overlay
// ---------------------------------------------------------------------------

struct HostFaceSlot {
    void* faceTex;
    void* palTex;
    void* cutins[6];
};

static_assert(sizeof(HostFaceSlot) == 0x20, "HostFaceSlot stride must be 0x20");

void drawTagPartnerHud() noexcept {
    const float slide = i18n::readUnaligned<float>(gameImage + 0x1C5124);
    if (!(slide < 1.f) || !beginTagBattleHud()) {
        return;
    }
    const int dx = static_cast<int>(320.f * (std::max)(0.f, slide));
    const int rawMax = i18n::readUnaligned<int32_t>(gameImage + 0x1C5108);
    const int cap = rawMax > 0 ? rawMax : tag::kTagMaxHp;
    void* gauge = i18n::readUnaligned<void*>(gameImage + 0x1BC330);
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    for (uint32_t side = 0; side < 2; ++side) {
        if (!i18n::readUnaligned<DWORD>(gameImage + 0x3B4508 + side * 0x1C)) {
            continue;
        }
        const bool right = side != 0;
        const int slideX = right ? dx : -dx;
        // The pair is in committed order even when the active member changes.
        const auto& picks = g_tag.session.picks[side];
        const auto first = picks[0].valid ? picks[0].charId : tagFighterBody(side)[1];
        const auto second = picks[1].valid ? picks[1].charId : tagFighterBody(side + 2)[1];
        drawTagBattleTeamName(side, first, second, slideX);

        const auto* info = tagTeamInfo(side);
        const unsigned bench = (info[0] & 3u) ^ 2u;
        if (!tagFighterSlot(bench)[0]) {
            continue;
        }
        const BYTE* body = tagFighterBody(bench);
        const bool ko = body[0x1B2] != 0;
        const bool ready = !ko && info[1] == 0;
        drawTagPartnerVitals(body, side, slideX, cap, ready);

        using namespace std::string_view_literals;
        const auto status = ko                 ? "KO"sv
                            : ready            ? "OK"sv
                            : info[1] == 0x65u ? tag::cooldownLabel(info[2])
                                               : "WAIT"sv;
        constexpr int width = 84;
        const int bar = (right ? 367 : 189) + slideX;
        tagDrawGauge01Text(bar + (right ? 0 : width), 3, status, 8, 12, 7,
                           ko      ? 0xFFFF666Au
                           : ready ? 0xFFB5EFFFu
                                   : 0xFFEDD5B0u,
                           0x2BF, !right);

        // The outer timer ring (0x2C2) reaches the clock-side ends of both meters.
        // Sample only the flat six rows of gauge00, with two clear rows above and below.
        tagSolidRect(bar, 26, width, 3, 0xFF101624u, 0x2C3);
        if (ko || (!ready && info[1] != 0x65u)) {
            continue;
        }
        const uint32_t elapsed =
            ready ? tag::kCooldownTicks
                  : (std::min)(static_cast<uint32_t>(info[2]), tag::kCooldownTicks);
        const int pixels =
            static_cast<int>((elapsed * width + tag::kCooldownTicks / 2) / tag::kCooldownTicks);
        if (!pixels) {
            continue;
        }
        const int source = (pixels * 116 + width / 2) / width;
        // Dark edge at the portrait, light edge toward the timer on both sides.
        tagUiQuad(gauge, bar + (right ? width - pixels : 0), 26, pixels, 3,
                  right ? 436 - source : 320, right ? 105 : 73, source, 6,
                  ready ? 0xFF8CE8FFu : 0xFF6B86AAu, 0x2C4);
    }
}

// ---------------------------------------------------------------------------
// Battle Gauge & Portrait Redirection
// ---------------------------------------------------------------------------
// 07C784 reads the face/name and 07CF61 reads the palette index. Only one
// side can be local. Keep cut-ins and all four physical fighters untouched.
struct ScopedTeamHudPortrait {
    HostFaceSlot* target{};
    DWORD* color{};
    void* savedFace{};
    void* savedPal{};
    DWORD savedColor{};

    ScopedTeamHudPortrait() noexcept {
        if (!isTeamBattleActive() || !online().ownsBattle()) {
            return;
        }
        const int local = online().localTeamSlot();
        const int side = local & 1;
        const int mainSlot = team_hud_detail::mainSlotFor(side, local);
        if (mainSlot == side || !*tagFighterSlot(mainSlot)) {
            return;
        }
        auto* faces = reinterpret_cast<HostFaceSlot*>(gameImage + 0x1CB530);
        target = &faces[side];
        color = reinterpret_cast<DWORD*>(gameImage + 0x1CB3C0 + side * 0x5C + 0x48);
        savedFace = target->faceTex;
        savedPal = target->palTex;
        savedColor = *color;
        target->faceTex = faces[mainSlot].faceTex;
        target->palTex = faces[mainSlot].palTex;
        *color = teamPick(mainSlot).color;
    }

    ~ScopedTeamHudPortrait() noexcept {
        if (target) {
            target->faceTex = savedFace;
            target->palTex = savedPal;
            *color = savedColor;
        }
    }
};

void __cdecl tagDrawBattleGaugesHook() {
    const auto orig = i18n::host<void(__cdecl*)()>(kTagDrawBattleGaugesTarget);
    if (g_teamCircuit) {
        {
            ScopedTeamHudPortrait portrait;
            orig();
        }
        return teamBattleDraw();
    }
    if (!isTagBattleActive()) {
        orig();
        return;
    }

    // Preserve 100% stock Battle UI verbatim; temporarily project activeSlot's faceTex & palTex into slots 0..1!
    auto* faceSlots = reinterpret_cast<HostFaceSlot*>(gameImage + 0x1CB530);
    void* savedFace[2]{};
    void* savedPal[2]{};
    uint8_t redirectMask = 0u;

    for (uint32_t t = 0; t < 2u; ++t) {
        const uint32_t activeSlot = tagTeamInfo(t)[0] & 3u;
        if (activeSlot != t) {
            redirectMask |= static_cast<uint8_t>(1u << t);
            savedFace[t] = faceSlots[t].faceTex;
            savedPal[t] = faceSlots[t].palTex;
            faceSlots[t].faceTex = faceSlots[activeSlot].faceTex;
            faceSlots[t].palTex = faceSlots[activeSlot].palTex;
        }
        *reinterpret_cast<DWORD*>(gameImage + 0x1CB3C0 + t * 0x5C + 0x48) =
            tagSlotColor(activeSlot);
    }

    orig();

    if (redirectMask) {
        for (uint32_t t = 0; t < 2u; ++t) {
            if (!(redirectMask & (1u << t))) {
                continue;
            }
            faceSlots[t].faceTex = savedFace[t];
            faceSlots[t].palTex = savedPal[t];
        }
    }

    drawTagPartnerHud();
}

// ---------------------------------------------------------------------------
// Giant-Boss Disjoint Z-Layering & Fighter Draw Filter
// ---------------------------------------------------------------------------

bool g_giantBossLayerRemapActive = false;

inline int giantBossSpeciesTier(uint32_t cid) noexcept {
    switch (cid) {
    case 16u:
        return 0; // Giant Akiha (backmost)
    case 27u:
        return 1; // Black G666 (middle)
    case 32u:
        return 2; // Dust of Osiris (frontmost giant)
    default:
        return -1;
    }
}

void __fastcall giantBossSpriteDispatchHook(DWORD* param) noexcept {
    if (g_giantBossLayerRemapActive && param && param[0x34 / 4] == 0x10Du) {
        // G-Akiha (GiantFlag == 2) normally redirects PRPR >= 0x80 parts into
        // fixed bucket 0x10D, interleaving with other giant bosses. Keep her
        // back parts inside her own disjoint slot slice [frontZ - 2, frontZ].
        const DWORD frontZ = param[0x04 / 4];
        if (frontZ >= 0x142u && frontZ <= 0x16Au) {
            param[0x34 / 4] = frontZ - 2u;
        }
    }
    reinterpret_cast<void(__thiscall*)(DWORD*)>(gameImage + kGiantBossSpriteDispatchTarget)(param);
}

// When 2+ Giant Bosses (16/27/32) are simultaneously visible, assign each active
// giant boss its own strictly disjoint 8-bucket slice in 0x140..0x15A (back to
// front: G-Akiha < Black G666 < Dust of Osiris; mirrors ordered by living then
// native attack priority), eliminating cross-boss and mirror interpenetration
// while leaving 1-Giant-Boss matches and gameplay/replay state untouched.
struct ScopedGiantBossLayering {
    struct Entry {
        uint32_t slot;
        uint32_t cid;
        int tier;
        int living;
        int16_t origZ;
    };

    Entry entries[4];
    uint32_t count = 0;

    explicit ScopedGiantBossLayering(const uint32_t* visArr) noexcept {
        if (!gameImage || !visArr) {
            return;
        }
        for (uint32_t i = 0; i < 4u; ++i) {
            if (!tagFighterSlot(i)[0] || !visArr[i]) {
                continue;
            }
            const BYTE* body = tagFighterBody(i);
            const uint32_t cid = body[1];
            const int tier = giantBossSpeciesTier(cid);
            if (tier < 0) {
                continue;
            }
            entries[count++] = {i, cid, tier, body[0x1B2] == 0u ? 1 : 0,
                                *reinterpret_cast<const int16_t*>(body + 0x160)};
        }
        if (count < 2u) {
            return;
        }
        for (uint32_t a = 0; a < count; ++a) {
            for (uint32_t b = a + 1u; b < count; ++b) {
                const auto& ea = entries[a];
                const auto& eb = entries[b];
                const bool swap = (eb.tier != ea.tier)       ? (eb.tier < ea.tier)
                                  : (eb.living != ea.living) ? (eb.living < ea.living)
                                  : (eb.origZ != ea.origZ)   ? (eb.origZ < ea.origZ)
                                                             : (eb.slot < ea.slot);
                if (swap) {
                    std::swap(entries[a], entries[b]);
                }
            }
        }
        for (uint32_t r = 0; r < count; ++r) {
            BYTE* body = tagFighterBody(entries[r].slot);
            const int16_t basePrio = static_cast<int16_t>(0x40 + static_cast<int>(r) * 8);
            *reinterpret_cast<int16_t*>(body + 0x160) =
                entries[r].cid == 16u ? static_cast<int16_t>(basePrio + 2) : basePrio;
        }
        g_giantBossLayerRemapActive = true;
    }

    ~ScopedGiantBossLayering() noexcept {
        if (count < 2u) {
            return;
        }
        g_giantBossLayerRemapActive = false;
        for (uint32_t r = 0; r < count; ++r) {
            BYTE* body = tagFighterBody(entries[r].slot);
            *reinterpret_cast<int16_t*>(body + 0x160) = entries[r].origZ;
        }
    }
};

// Override only the draw pass. Native sprite visibility and afterimages use independent gates.
void __cdecl tagDrawFightersHook() {
    if (g_teamCircuit) {
        return teamDrawFighters();
    }
    const auto orig = reinterpret_cast<void(__cdecl*)()>(gameImage + kTagDrawFightersTarget);
    auto* visArr = reinterpret_cast<uint32_t*>(gameImage + 0x3CDD90);
    if (!isTagBattleActive()) {
        ScopedGiantBossLayering giantLayers(visArr);
        orig();
        return;
    }
    DWORD savedVis[2]{};
    BYTE savedAfter[2]{};
    int16_t savedZ[2]{};
    uint32_t benchSlot[2]{};
    uint8_t benchMask = 0u;
    for (uint32_t t = 0; t < 2u; ++t) {
        const DWORD* team = tagTeamInfo(t);
        const DWORD st = team[1];
        // 0xC8 is still waiting for entry. 0x0BD47B sets FF when the partner spawns.
        if (st != 0u && st != 0x65u && st != 0xC8u) {
            continue;
        }
        const uint32_t partner = (team[0] & 3u) ^ 2u;
        if (!tagFighterSlot(partner)[0]) {
            continue;
        }
        BYTE* pBody = tagFighterBody(partner);
        auto& z = *reinterpret_cast<int16_t*>(pBody + 0x160);
        const bool fallen = pBody[0x1B2] != 0u;
        benchMask |= static_cast<uint8_t>(1u << t);
        benchSlot[t] = partner;
        savedVis[t] = visArr[partner];
        savedAfter[t] = pBody[0x1E2];
        savedZ[t] = z;
        visArr[partner] = fallen ? 1u : 0u;
        pBody[0x1E2] = 0u;
        if (fallen) {
            z = 0x70; // Above shadows (0x6E), behind normal fighters (0x71..0x80).
        }
    }
    {
        ScopedGiantBossLayering giantLayers(visArr);
        orig();
    }
    if (benchMask) {
        for (uint32_t t = 0; t < 2u; ++t) {
            if (!(benchMask & (1u << t))) {
                continue;
            }
            const uint32_t partner = benchSlot[t];
            BYTE* pBody = tagFighterBody(partner);
            visArr[partner] = savedVis[t];
            pBody[0x1E2] = savedAfter[t];
            *reinterpret_cast<int16_t*>(pBody + 0x160) = savedZ[t];
        }
    }
}

// ---------------------------------------------------------------------------
// 4-Slot 16:9 Side Bezels
// ---------------------------------------------------------------------------

void loadTagSideBezels() noexcept {
    releaseTagBezels();
    const char* langFolder = (i18n::current()->nativeSlot == 1) ? "eng" : "jpn";
    const auto match = online().activeMatchSetup();
    const bool teamMode = match && match->mode == netplay::bridge::Mode::Team;
    for (uint32_t slot = 0; slot < 4u; ++slot) {
        if (teamMode && (slot < 2u || (match->bossRaid && slot == 3u))) {
            continue;
        }
        char path[96];
        sprintf_s(path, ".\\apm_com\\%s\\apm_com_%02u_%01up_%01u", langFolder,
                  teamMode ? unsigned(match->seats[slot].cid) : tagSlotChar(slot), (slot & 1u) + 1u,
                  teamMode ? unsigned(match->seats[slot].moon) : tagSlotMoon(slot));
        auto& bezel = g_tag.bezels[slot];
        bezel = i18n::nativeTexture(path, 0, 0);
        // Missing E/giant command panels must not display the previous fighter.
        if (!bezel) {
            sprintf_s(path, ".\\apm_com\\%s\\apm_com_default_%up", langFolder, (slot & 1u) + 1u);
            bezel = i18n::nativeTexture(path, 0, 0);
        }
    }
}

void __stdcall tagBezelDrawHook(DWORD a1, DWORD a2, DWORD a3, DWORD a4) {
    const auto orig = reinterpret_cast<void(__stdcall*)(DWORD, DWORD, DWORD, DWORD)>(
        gameImage + kTagBezelDrawTarget);
    const auto local = online().localTeamSlot();
    const bool teamLocal = local >= 2 && local < 4;
    if ((!teamLocal && !isTagBattleActive()) ||
        !*reinterpret_cast<const DWORD*>(gameImage + 0x1CB5C0)) {
        orig(a1, a2, a3, a4);
        return;
    }
    auto** slots = reinterpret_cast<void**>(gameImage + 0x1BC368);
    void* saved[2]{};
    uint8_t redirectMask = 0u;
    for (uint32_t t = 0; t < 2u; ++t) {
        if (teamLocal && (unsigned(local) & 1u) != t) {
            continue;
        }
        void* bezel = g_tag.bezels[teamLocal ? unsigned(local) : (tagTeamInfo(t)[0] & 3u)];
        if (!bezel || bezel == slots[t]) {
            continue;
        }
        redirectMask |= static_cast<uint8_t>(1u << t);
        saved[t] = slots[t];
        slots[t] = bezel;
    }
    orig(a1, a2, a3, a4);
    if (redirectMask) {
        for (uint32_t t = 0; t < 2u; ++t) {
            if (redirectMask & (1u << t)) {
                slots[t] = saved[t];
            }
        }
    }
}
} // namespace mbaacc
