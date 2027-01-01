#pragma once
// TEAM mode (2v2 / BossRaid) call-site table, inline-jump signature checks,
// continuation wiring, and optional 4-hook battle-outline registration.
#include "team_outline.h"
#include "../x86/team_effects.h"
#include "../x86/team_texture.h"

inline namespace mbaacc {
const mbaa::CallSpec teamCalls[] = {
    // --- Menu, VS, HUD, input, camera, script, and visual hooks ---
    {kTeamMenuHintCalls, kTeamMenuHintTarget, teamMenuHintHook},
    {kTeamVsDrawCalls, kTeamVsDrawTarget, teamVsDrawHook},
    {kTeamHeatTimerCalls, kTeamHeatTimerTarget, teamHeatTimerHook},
    {kTeamWinSlotCalls, kTeamWinSlotTarget, teamWinSlotHook},
    {kTeamPerfectCalls, kTeamPerfectTarget, teamPerfectHook},
    {kTeamPollCalls, kTeamPollTarget, teamPollHook},
    {kTeamInputFrameCalls, kTeamInputFrameTarget, teamInputFrameHook},
    {kTeamPauseCalls, kTeamPauseTarget, teamPauseHook},
    {kTeamPushboxCalls, kTeamPushboxTarget, teamPushboxHook},
    {kTeamCameraCalls, kTeamCameraTarget, teamCameraHook},
    {kTeamScriptCalls, kTeamScriptTarget, teamScriptHook},
    {kTeamTargetCalls, kTeamTargetTarget, teamTargetHook},
    {kTeamCommandTargetCalls, kTeamCommandTargetTarget, teamCommandTargetHook},
    {kTeamDisposeCalls, kTeamDisposeTarget, teamDisposeHook},
    {kTeamVsPostInitCalls, kTeamVsPostInitTarget, teamVsPostInitHook},
    {kTeamRingCalls, kTeamRingTarget, teamRingHook},
    {kTeamCssSubmitCalls, kTeamCssSubmitTarget, teamCssSubmitHook},

    // --- Replay recording, filer, and locked texture creation ---
    {kTeamRngCalls, kTeamRngAppend, teamRngAppendHook},
    {kTeamRecorderCalls, kTeamResetRecorder, teamRecorderResetHook},
    {kTeamResizeCalls, kTeamResizeRounds, teamResizeRoundsHook},
    {kTeamReaderCalls, kTeamCloseReader, teamReaderCloseHook},
    {kTeamFilerCalls, kTeamClearFiler, teamFilerRescanHook},
    {kTeamLockedTextureCalls, kTeamLockedTextureTarget, teamLockedTextureHook},

    // --- Verified native check-only call sites ---
    {kTeamFlatSubmitCalls, kTeamFlatSubmitTarget, mbaa::CheckOnly{}},
    {kTeamChargedVisualCalls, kTeamChargedVisualTarget, mbaa::CheckOnly{}},
    {kTeamWrapCalls, kTeamWrapTarget, mbaa::CheckOnly{}},
    {kTeamReplayRowCalls, kTeamReplayRowTarget, mbaa::CheckOnly{}},
    {kTeamFreeShellCalls, kTeamFreeShellTarget, mbaa::CheckOnly{}},
    {kTeamRngStepCalls, kTeamRngStepTarget, mbaa::CheckOnly{}},
};

struct TeamSiteSpec {
    static constexpr DWORD kMaxSignatureBytes = 16;
    DWORD site;
    const BYTE* stock;
    DWORD size;
    const void* hook;
    DWORD* next;

    template <size_t N>
    constexpr TeamSiteSpec(DWORD rva, const BYTE (&bytes)[N]) noexcept
        : site(rva), stock(bytes), size(static_cast<DWORD>(N)), hook(nullptr), next(nullptr) {
        static_assert(N > 0 && N <= kMaxSignatureBytes);
    }
    template <size_t N, class F>
    TeamSiteSpec(DWORD rva, const BYTE (&bytes)[N], F fn, DWORD* cont = nullptr) noexcept
        : site(rva), stock(bytes), size(static_cast<DWORD>(N)),
          hook(reinterpret_cast<const void*>(fn)), next(cont) {
        static_assert(N > 0 && N <= kMaxSignatureBytes);
    }
};

#define TEAM_MASK_SITE(name) \
    {kTeamMask##name##Site, kStockTeamMask##name, teamMask##name##Hook, &g_tmMask##name##Next}
#define TEAM_EFFECT_SITE(name) \
    {kTeam##name##Site, kStockTeam##name, team##name##Hook}
#define TEAM_VISUAL_SITE(name) \
    {kTeam##name##Site, kStockTeam##name, team##name##Hook, &g_tm##name##Drop}

const TeamSiteSpec teamSites[] = {
    // --- Mode 0x200 mask hooks and main HUD body ---
    TEAM_MASK_SITE(HeatQuery),
    {kTeamMainHudBodySite, kStockTeamMainHudBody, teamMainHudBodyHook, &g_tmMainHudBodyNext},
    TEAM_MASK_SITE(Hud),
    TEAM_MASK_SITE(Ai),
    TEAM_MASK_SITE(Script),
    TEAM_MASK_SITE(Tick),
    TEAM_MASK_SITE(BreakOwner),
    TEAM_MASK_SITE(BreakWrite),
    TEAM_MASK_SITE(Gain),
    TEAM_MASK_SITE(Owner),
    TEAM_MASK_SITE(Activate),
    TEAM_MASK_SITE(SetState),
    TEAM_MASK_SITE(GetState),
    TEAM_MASK_SITE(Spark),
    TEAM_MASK_SITE(CanActivate),
    TEAM_MASK_SITE(CanHeat),
    TEAM_MASK_SITE(AltSpark),
    TEAM_MASK_SITE(CanSpend),
    TEAM_MASK_SITE(QueueSpend),
    TEAM_MASK_SITE(CommitSpend),
    TEAM_MASK_SITE(BreakState),
    TEAM_MASK_SITE(Multiplier),
    TEAM_MASK_SITE(BreakLock),
    TEAM_MASK_SITE(SetBreak),
    TEAM_MASK_SITE(FullCharge),
    TEAM_MASK_SITE(LastArc),

    // --- Script ownership, heat, moon, CSS/pad/XInput, damage, KO, freeze, and side checks ---
    {kTeamScriptOwnerSite, kStockTeamScriptOwner, teamScriptOwnerHook, &g_tmScriptOwnerNext},
    {kTeamScriptSideSite, kStockTeamScriptSide, teamScriptSideHook, &g_tmScriptSideNext},
    {kTeamLocalHeatSite, kStockTeamLocalHeat, teamLocalHeatHook, &g_tmLocalHeatNext},
    {kTeamMoonSite, kStockTeamMoon, teamMoonHook, &g_tmMoonNext},
    {kTeamCssInputSite, kStockTeamCssInput, teamCssInputHook, &g_tmCssInputNext},
    {kTeamPadStatusSite, kStockTeamPadStatus, teamPadStatusHook, &g_tmPadStatusNext},
    {kTeamPadMapSite, kStockTeamPadMap, teamMapPadsHook},
    {kTeamXInputSite, kStockTeamXInput, teamXInputHook, &g_tmXInputNext},
    {kTeamRaidDamageSite, kStockTeamRaidDamage, teamRaidDamageHook, &g_tmRaidDamageNext},
    {kTeamRaidScriptDamageSite, kStockTeamRaidScriptDamage, teamRaidScriptDamageHook,
     &g_tmRaidScriptDamageNext},
    {kTeamKoHitSite, kStockTeamKoHit, teamKoHitHook, &g_tmKoHitNext},
    {kTeamKoScriptSite, kStockTeamKoScript, teamKoScriptHook, &g_tmKoScriptNext},
    {kTeamRevivalSite, kStockTeamRevival, teamRevivalHook, &g_tmRevivalNext},
    {kTeamFaceSite, kStockTeamFace, teamFaceHook, &g_tmFaceNext},
    {kTeamUpdateSite, kStockTeamUpdate, teamUpdateHook, &g_tmUpdateNext},
    {kTeamActionSite, kStockTeamAction, teamActionHook, &g_tmActionNext},
    {kTeamHitSideSite, kStockTeamHitSide, teamHitSideHook, &g_tmHitSideNext},
    {kTeamThrowSideSite, kStockTeamThrowSide, teamThrowSideHook, &g_tmThrowSideNext},

    // --- Effect/impact and transient visual pool-exhaustion guards ---
    TEAM_EFFECT_SITE(EffectA),
    TEAM_EFFECT_SITE(EffectB),
    TEAM_EFFECT_SITE(EffectC),
    TEAM_EFFECT_SITE(Impact),
    TEAM_VISUAL_SITE(Visual),
    TEAM_VISUAL_SITE(VisualA),
    TEAM_VISUAL_SITE(VisualB),
    TEAM_VISUAL_SITE(VisualC),
    TEAM_VISUAL_SITE(VisualD),
    TEAM_VISUAL_SITE(VisualE),
    TEAM_VISUAL_SITE(VisualF),
    {kTeamAcquirePadSite, kStockTeamAcquirePad, teamAcquirePadHook},
    {kTeamAcquireKeyboardSite, kStockTeamAcquireKeyboard, teamAcquireKeyboardHook},
    {kTeamAcquireMouseSite, kStockTeamAcquireMouse, teamAcquireMouseHook},
    {kTeamVisualChargeSite, kStockTeamVisualCharge, teamVisualChargeHook, &g_tmVisualChargeNext},

    // --- Texture leak/null guards, replay seek, and check-only native anchors ---
    {kTeamTextureShellSite, kStockTeamTextureShell, teamTextureShellHook},
    {kTeamTextureInnerSite, kStockTeamTextureInner, teamTextureInnerHook},
    {kTeamHeaderTextureSite, kStockTeamHeaderTexture, teamHeaderTextureHook, &g_tmHeaderOK},
    {kTeamDetailTextureSite, kStockTeamDetailTexture, teamDetailTextureHook, &g_tmDetailOK},
    {kTeamRowTextureSite, kStockTeamRowTexture, teamRowTextureHook, &g_tmRowOK},
    {kTeamReplaySeekSite, kStockTeamReplaySeek, teamReplaySeekHook, &g_tmSeekNext},
    {kTeamBatchCountSite, kStockTeamBatchCount},
    {kTeamBatchChargeSite, kStockTeamBatchCharge},
    {kTeamRoundDestroySite, kStockTeamRoundDestroy},
    {kTeamRngRetASite, kStockTeamRngRetA},
    {kTeamRngRetBSite, kStockTeamRngRetB},
};

#undef TEAM_VISUAL_SITE
#undef TEAM_EFFECT_SITE
#undef TEAM_MASK_SITE

bool checkTeamPatch(const BYTE* base, const i18n::StockImage& stock) {
    // Compare complete preferred-image signatures even under ASLR without
    // copying the code section. validateBatch separately matches every live,
    // relocated instruction against StockImage.
    if (!base || !mbaa::checkCalls(base, teamCalls)) {
        return false;
    }
    const DWORD delta = reinterpret_cast<DWORD>(base) - 0x400000u;
    if (!delta) {
        for (const auto& spec : teamSites) {
            if (spec.site > stock.codeEnd || spec.size > stock.codeEnd - spec.site ||
                memcmp(base + spec.site, spec.stock, spec.size) != 0) {
                return false;
            }
        }
        return true;
    }
    const auto& relocs = stock.relocations;
    for (const auto& spec : teamSites) {
        if (spec.site > stock.codeEnd || spec.size > stock.codeEnd - spec.site) {
            return false;
        }
        BYTE buf[TeamSiteSpec::kMaxSignatureBytes];
        memcpy(buf, base + spec.site, spec.size);
        const DWORD siteEnd = spec.site + spec.size;
        const DWORD searchStart = spec.site >= 3u ? spec.site - 3u : 0u;
        for (auto it = std::lower_bound(relocs.begin(), relocs.end(), searchStart);
             it != relocs.end() && *it < siteEnd; ++it) {
            const DWORD rva = *it;
            if (rva > stock.codeEnd || 4u > stock.codeEnd - rva) {
                break;
            }
            const DWORD value = i18n::readUnaligned<DWORD>(base + rva) - delta;
            BYTE raw[4];
            memcpy(raw, &value, 4);
            const DWORD lo = (std::max)(rva, spec.site);
            const DWORD hi = (std::min)(rva + 4u, siteEnd);
            memcpy(buf + (lo - spec.site), raw + (lo - rva), hi - lo);
        }
        if (memcmp(buf, spec.stock, spec.size) != 0) {
            return false;
        }
    }
    return true;
}

void installTeamHooks(BYTE* base, std::vector<i18n::Hook>& hooks) {
    using namespace i18n;
    const auto va = [base](DWORD rva) noexcept {
        return reinterpret_cast<DWORD>(base + rva);
    };
    mbaa::appendCalls(hooks, teamCalls);

    // --- Visual, input, texture, and fighter-control continuations ---
    g_tmRotate = va(kTeamRingTarget);
    g_tmSubmit = va(kTeamCssSubmitTarget);
    g_tmPadNext = va(0x068479);
    g_tmKeysExit = va(0x06851D);
    g_tmMouseExit = va(0x06860D);
    g_tmCreateTexture = va(kTeamLockedTextureTarget);
    g_tmFreeShell = va(kTeamFreeShellTarget);
    g_tmWrapperReturn = va(0x10E61B);
    g_tmShellOK = va(0x10E622);
    g_tmInnerOK = va(0x10E646);
    g_tmHeaderFail = va(0x096A4D);
    g_tmDetailFail = va(0x0981AA);
    g_tmRowFail = va(0x0988DE);
    g_teamOriginalInput = va(kTagBattleInputTarget);
    for (unsigned i = 0; i != 4; ++i) {
        g_teamDirections[i] = tagFighterBody(i) + 0x2E6;
    }
    g_tmMode = va(mbaa::rva::battle::kMode);
    g_tmXRead = va(0x16B3A4);
    g_tmXNormalized = va(0x068057);
    g_tmHitReject = va(0x0C7774);
    g_tmThrowReject = va(0x0C7BFB);
    g_tmFaceSkip = va(0x0C5ADB);
    g_tmUpdateSkip = va(0x0C5D0D);
    g_tmActionSkip = va(0x0C6526);

    // --- Effect/impact and transient visual scan continuations ---
    g_tmVisualChecked1 = va(0x0AC19F);
    g_tmVisualChecked2 = va(0x0AC1F8);
    g_tmVisualChecked3 = va(0x0AC261);
    g_tmEffectALoop = va(0x0AB770);
    g_tmEffectAStock = va(0x0AB792);
    g_tmEffectADrop = va(0x0AB7AB);
    g_tmEffectBLoop = va(0x0ABBD0);
    g_tmEffectBStock = va(0x0ABBF1);
    g_tmEffectBDrop = va(0x0ABC18);
    g_tmEffectCLoop = va(0x0ABC43);
    g_tmEffectCStock = va(0x0ABC65);
    g_tmEffectCDrop = va(0x0ABD7E);
    g_tmImpactLoop = va(0x0C9A51);
    g_tmImpactStock = va(0x0C9A72);
    g_tmImpactDrop = va(0x0C9A9D);
    g_tmVisualLoop = va(0x0AC068);
    g_tmVisualALoop = va(0x0ACF67);
    g_tmVisualAStock = va(0x0ACF88);
    g_tmVisualBLoop = va(0x0AD0B7);
    g_tmVisualBStock = va(0x0AD0D8);
    g_tmVisualCLoop = va(0x0AD660);
    g_tmVisualCStock = va(0x0AD681);
    g_tmVisualDLoop = va(0x0AD6D0);
    g_tmVisualDStock = va(0x0AD6F1);
    g_tmVisualELoop = va(0x0AD767);
    g_tmVisualEStock = va(0x0AD788);
    g_tmVisualFLoop = va(0x0AEA28);
    g_tmVisualFStock = va(0x0AEA49);

    for (const auto& spec : teamSites) {
        if (spec.next) {
            *spec.next = va(spec.site + spec.size);
        }
        if (spec.hook) {
            hooks.push_back(jump(spec.site, spec.size, spec.hook));
        }
    }

    g_teamOutlineEnabled = team_outline::registerOutlineHooks(
        base, hooks,
        [](DWORD site, DWORD target, auto proc) {
            return i18n::call(site, target, proc);
        },
        teamOutlineBattleGate);
}
} // namespace mbaacc
