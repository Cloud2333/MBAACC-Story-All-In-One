#pragma once
// TEAM & TAG shared overlay dispatch, device-loss fan-out, and VS/HUD geometry hooks.
#include "session.h"

inline namespace mbaacc {
TeamHudState onlineNameHud{};

void teamDeviceLost() noexcept {
    teamHudOnDeviceLost(onlineNameHud);
    team_outline::onDeviceLost();
    g_team.device = nullptr;
    teamHudOnDeviceLost(g_team.hud);
    teamHudOnDeviceLost(g_tagNameHud);
}

void teamDeviceReset() noexcept {
    if (isTeamCssActive() || isTeamBattleActive()) {
        teamHudEnsureIcons(g_team.hud);
    } else if (g_tagBattleFlag) {
        teamHudEnsureIcons(g_tagNameHud);
    }
}

TeamHudRenderContext teamHudContext() noexcept {
    return {g_team.device, static_cast<int>(i18n::currentLang()),
            static_cast<uint32_t>(i18n::currentDeviceEpoch())};
}

// TAG clears the entire cache on session exit. It has no TEAM takeover clock.
void drawTagCssTeamNameOverlay(const BYTE* css) noexcept {
    using namespace team_hud_detail;
    if (!gameImage || !css || !isTagCssActive() || deviceLost || !g_team.device ||
        !atlas(mbaa::rva::css::kGridReady) || !(read<float>(gameImage, 0x41E954) >= 1.f)) {
        return;
    }
    const auto ctx = teamHudContext();
    if (!beginNameDraw(g_tagNameHud, ctx)) {
        return;
    }
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (unsigned side = 0; side < 2; ++side) {
        const auto step = g_tag.session.cssStep[side];
        const auto& pair = g_tag.session.picks[side];
        if (!step || !pair[0].isReady()) {
            continue;
        }
        uint32_t second;
        if (step == 1) {
            const auto live = hover(side);
            if (!live.valid || !tag::isTagPlayableChar(live.charId)) {
                continue;
            }
            second = live.charId;
        } else {
            if (!pair[1].isReady()) {
                continue;
            }
            second = pair[1].charId;
        }
        team_hud::drawTeamNameCssBanner(g_tagNameHud, ctx, side, pair[0].charId, second,
                                        step == 1 ? 224 : 255);
    }
}

void drawTagVsTeamNameOverlay() noexcept {
    using namespace team_hud_detail;
    int slide = 0;
    const auto alpha = vsAlpha(read<float>(gameImage, 0x3B60D4), read<float>(gameImage, 0x3B60E0),
                               read<float>(gameImage, 0x3B61E8), &slide);
    const auto ctx = teamHudContext();
    if (!alpha || !beginDraw(g_tagNameHud, ctx)) {
        return;
    }
    i18n::ScopedSpriteState state(gameImage, 2, 1);
    for (unsigned side = 0; side < 2; ++side) {
        const auto& pair = g_tag.session.picks[side];
        const auto& partner = pair[1];
        if (!pair[0].isReady() || !partner.isReady()) {
            continue;
        }
        const bool cpu = online().ownsBattle() ? online().battle().ports().slotPort[side + 2] < 0
                                               : activeTagSideIsCpu(side);
        const team::SlotControl control{cpu, static_cast<int8_t>(side)};
        const int dx = side ? slide : -slide;
        drawVsPartner(g_tagNameHud, side != 0, partner.charId, partner.moon, alpha, control, dx);
        team_hud::drawTeamNameVsBanner(g_tagNameHud, ctx, side, pair[0].charId, partner.charId,
                                       static_cast<uint8_t>(alpha), dx);
    }
}

bool beginTagBattleHud() noexcept {
    return !deviceLost && !g_teamCircuit &&
           team_hud_detail::beginDraw(g_tagNameHud, teamHudContext());
}

void drawTagBattleTeamName(uint32_t side, uint32_t first, uint32_t second, int dx) noexcept {
    team_hud::drawTeamNameBattleTop(g_tagNameHud, teamHudContext(), side, first, second, dx);
}

void drawTagPartnerVitals(const BYTE* body, unsigned side, int dx, int cap, bool ready) noexcept {
    team_hud_detail::drawPartnerVitals(g_tagNameHud, body, side, dx, cap, ready, 0);
}

void teamCssDraw(const BYTE* css) noexcept {
    if (deviceLost || !g_team.device) {
        return;
    }
    teamHudEnsureIcons(g_team.hud);
    drawTeamCssOrderOverlay(g_team.hud, g_team.session, teamHudContext(), css);
}

void teamBattleDraw() noexcept {
    if (deviceLost || !g_team.device || !g_teamCircuit) {
        return;
    }
    drawTeamBattleHud(g_team.hud, g_team.session, teamHudContext(), online().localTeamSlot(),
                      g_team.raidMode);
}

void __cdecl teamVsDrawHook() {
    reinterpret_cast<void(__cdecl*)()>(gameImage + kTeamVsDrawTarget)();
    if (gameRef(kVnCurrentScreen) != 8 || deviceLost || !g_team.device) {
        return;
    }
    if (g_teamCircuit) {
        drawTeamVsScreenOverlay(g_team.hud, g_team.session, teamHudContext(), g_team.raidMode);
    } else if (g_tagBattleFlag) {
        drawTagVsTeamNameOverlay();
    }
}

struct TeamRotationArgs {
    int x, y, z, w, h;
    float pivotX, pivotY;
    int u, v, uw, vh;
    float rx, ry, rz;
    DWORD diffuse, specular, bucket;
};

static_assert(sizeof(TeamRotationArgs) == 0x44);

void __fastcall teamClampRing(TeamRotationArgs* a) noexcept {
    if (!g_tagBattleFlag && (!g_teamCircuit || !isTeamBattleActive())) {
        return;
    }
    // Both sources are square. The unscaled UV span is the resting diameter.
    a->w = a->h = a->uw;
    a->pivotX = a->pivotY = static_cast<float>(a->uw) * .5f;
}

DWORD g_tmRotate{}, g_tmSubmit{};
// 102BC4 uses x=160 instead of 256 in English. The bottom of the 2P
// name then crosses the 1P ribbon. Keep the native right-hand anchor
// for the VS header only, leaving command text and the locale untouched.
using TeamCssNode = team_outline::detail::Node;

void __fastcall teamFitOverlayGeometry(TeamCssNode* node, DWORD /*bucket*/) noexcept {
    if ((!g_teamCircuit && !g_tagBattleFlag) || deviceLost || !g_team.device ||
        gameRef(kVnCurrentScreen) != 8 || node->v[0].y >= 84.f) {
        return;
    }
    const auto* settings = gameRef<const BYTE*>(0x1BB170);
    if (settings && i18n::readUnaligned<DWORD>(settings + 0x17C) == 1) {
        for (auto& p : node->v) {
            p.x += 96.f;
        }
    }
}
} // namespace mbaacc
