#pragma once
// Native CWinDemo hooks for PS2 SURVIVAL MODE RESULT overlay and P07NAM00 Name Entry commit.
#include "battle.h"

inline namespace mbaacc {
// --- CWinDemo Setup & Init Hooks ---

void __fastcall survivalWinDemoSetupHook(void* winDemo) {
    if (isTeamBattleActive()) {
        return teamWinDemoSetup(winDemo);
    }
    if (handleTagWinDemoSetup(winDemo)) {
        return;
    }
    if (g_survival.session.isResultDemoActive()) {
        // Set CWinDemo mode = 1 (Survival Result: suppresses win quote & voice in 0x0931C9).
        *reinterpret_cast<int32_t*>(static_cast<BYTE*>(winDemo) + 0x40) = 1;
        return;
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoSetupTarget)(winDemo);
}

void __fastcall survivalWinDemoInitHook(void* winDemo) {
    if (special::win_quotes::native::initialize(winDemo)) {
        return;
    }
    if (isTeamBattleActive()) {
        return teamWinDemoInit(winDemo);
    }
    if (g_survival.session.isResultDemoActive() && gameImage) {
        // Load PLAYER's own animated win_chara, win_charaR, win_name, waves, and BGMME98!
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC310) = 2u;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC314) =
            g_survival.session.finalSummary.characterId;
        *reinterpret_cast<uint32_t*>(gameImage + 0x3DC318) = 0u;
        reinterpret_cast<void(__stdcall*)(int)>(gameImage + 0x0DD7A0)(0);
        ensureSurvival00Texture();
        return;
    }
    // Set TAG active winner identity BEFORE stock 0x092D20 calls 0x0DD7A0 to load win portraits!
    if (isTagBattleActive()) {
        onTagWinDemoInit(static_cast<BYTE*>(winDemo));
    }
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoInitTarget)(winDemo);
}

// --- PS2 SURVIVAL MODE RESULT Overlay ---

void drawSurvivalResultNumber(void* tex, const SurvivalDigits& digits, int rightEdgeX, int topY,
                              BYTE alpha, int zOrder) noexcept {
    const int len = digits.length;
    if (!tex || alpha == 0 || len <= 0) {
        return;
    }
    const int argb = static_cast<int>((static_cast<DWORD>(alpha) << 24) | 0x00FFFFFFu);
    mbaa::Quad box = {0, topY, 24, 24, 0, 192, 24, 24, argb, 0, zOrder};

    // Each digit glyph in survival00.dds occupies a 24x24 cell at (d * 24, 192, 24, 24),
    // matching the exact 24px height & baseline of the row labels and Count/Hits/Damage units.
    for (int i = 0; i < len; ++i) {
        const int d = digits.text[len - 1 - i] - '0';
        if (d < 0 || d > 9) {
            continue;
        }
        box[0] = rightEdgeX - 24 - i * 15;
        box[4] = d * 24;
        drawQuad(tex, box);
    }
}

void drawPs2SurvivalResultOverlay() noexcept {
    if (!gameImage) {
        return;
    }
    ensureSurvival00Texture();
    void* tex = g_survival.survival00Tex;
    if (!tex) {
        return;
    }

    // Align PS2's f=110/124 start with Steam MBAA.exe's win_aa timing (portrait lands ~f=60, box at f=72).
    const int f = *reinterpret_cast<const int32_t*>(gameImage + 0x3DC3FC) + 50;
    if (f <= 110) {
        return;
    }
    constexpr float kDegToRad = 3.14159265358979323846f / 180.0f;

    i18n::ScopedSpriteState spriteState(gameImage, 2, 0);

    // Layer hierarchy (strictly ascending so same-Z LIFO batching in 0x06D420 never dims border lines):
    //   0x23C: native win_aa portrait/waves
    //   0x23D: semi-transparent dark backdrop band (0xCC000000)
    //   0x23E: crisp 100% white horizontal border lines (y=18, y=279, y=429)
    //   0x23F: header, native MBAACC nameplate, row labels, Count/Hits/Damage units, crimson digits
    // 1. Header "SURVIVAL MODE RESULT" (8400) & native MBAACC win_name: f > 110, 20f (+4.5 deg/frame)
    const float hdrSin =
        f >= 130 ? 1.0f : std::sin(static_cast<float>(f - 110) * 4.5f * kDegToRad);
    const int hdrX = static_cast<int>(-160.0f + 170.0f * hdrSin);
    if (g_survival.rankMode == SurvivalRankMode::GiantAttack) {
        giant_attack::drawResultTitle(tex, hdrX);
    } else {
        const mbaa::Quad hdrBox = {hdrX, 17, 240, 32, 0, 224, 240, 32,
                                   static_cast<int>(0xFFFFFFFFu), 0, 0x23F};
        drawQuad(tex, hdrBox);
    }

    // Native MBAACC win_name (0x7DC450, 256x32, right-aligned inside 256px):
    // lands at Steam MBAA.exe's exact native X=368 (368..624, 16px right margin) and Y=246 (above y=279 line).
    if (void* nameTex = *reinterpret_cast<void**>(gameImage + 0x3DC450)) {
        const int nameX = static_cast<int>(640.0f - 272.0f * hdrSin);
        const mbaa::Quad nameBox = {
            nameX, 246, 256, 32, 0, 0, 256, 32, static_cast<int>(0xFFFFFFFFu), 0, 0x23F
        };
        drawQuad(nameTex, nameBox);
    }

    if (f < 124) {
        return;
    }

    // 2. PS2 Backdrop Band (0, 272, 640, 167, 0xCC000000) & crisp white border lines (y=279, y=429, y=18)
    static constexpr mbaa::Quad bandBox = {
        0, 272, 640, 167, 0, 0, 0, 0, static_cast<int>(0xCC000000u), 0, 0x23D
    };
    static constexpr mbaa::Quad topLine = {
        0, 279, 640, 2, 0, 0, 0, 0, static_cast<int>(0xFFFFFFFFu), 0, 0x23E
    };
    static constexpr mbaa::Quad botLine = {
        0, 429, 640, 2, 0, 0, 0, 0, static_cast<int>(0xFFFFFFFFu), 0, 0x23E
    };
    drawQuad(nullptr, bandBox);
    drawQuad(nullptr, topLine);
    drawQuad(nullptr, botLine);

    const float topHdrAlphaF = (std::min)(static_cast<float>(f - 124) * 0.05f, 1.0f);
    const BYTE topHdrAlpha = static_cast<BYTE>(topHdrAlphaF * 255.0f);
    const DWORD topHdrArgb = (static_cast<DWORD>(topHdrAlpha) << 24) | 0x00FFFFFFu;
    const mbaa::Quad hdrRule = {0, 18, 640, 2, 0, 0, 0, 0, static_cast<int>(topHdrArgb), 0, 0x23E};
    drawQuad(nullptr, hdrRule);

    // 3. Staggered 4 rows: Labels (8401..8404), Units (8406..8408), Crimson Digits (8410..8419)
    struct RowSpec {
        int labelStartF;
        int numStartF;
        int labelV;
        int labelW;
        int unitV;
        int unitW;
        int rowY;
    };

    static constexpr RowSpec rows[] = {
        {124, 129, 0, 96, 120, 48, 294},
        {129, 134, 24, 128, 144, 64, 322},
        {134, 139, 48, 112, 168, 64, 350},
        {139, 144, 72, 64, -1, 0, 378},
    };
    static_assert(std::size(rows) == std::size(g_survival.resultDigits));

    mbaa::Quad rowQuad = {0, 0, 0, 24, 0, 0, 0, 24, static_cast<int>(0xFFFFFFFFu), 0, 0x23F};
    for (size_t i = 0; i < std::size(rows); ++i) {
        const auto& r = rows[i];
        if (f < r.labelStartF) {
            break;
        }
        const int age = f - r.labelStartF;
        const int offX =
            age >= 15
                ? 0
                : static_cast<int>(
                      640.0f * (1.0f - std::sin(static_cast<float>(age) * 6.0f * kDegToRad)));
        rowQuad[0] = 250 + offX;
        rowQuad[1] = r.rowY;
        rowQuad[2] = rowQuad[6] = r.labelW;
        rowQuad[5] = r.labelV;
        drawQuad(tex, rowQuad);
        if (r.unitV >= 0) {
            rowQuad[0] = 560 + offX;
            rowQuad[2] = rowQuad[6] = r.unitW;
            rowQuad[5] = r.unitV;
            drawQuad(tex, rowQuad);
        }
        if (f >= r.numStartF) {
            const float aF = (std::min)(static_cast<float>(f - r.numStartF) * 0.06f, 1.0f);
            const BYTE a = static_cast<BYTE>(aF * 255.0f);
            drawSurvivalResultNumber(tex, g_survival.resultDigits[i], 556, r.rowY, a, 0x23F);
        }
    }
}

// --- CWinDemo Render, Wait & Advance Hooks ---

bool __cdecl shouldSuppressWinHeaderQuad() noexcept {
    return g_survival.session.isResultDemoActive();
}

void silenceSurvivalWaitOverlay() noexcept {
    *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 3u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 3u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4508) = 1u;
    *reinterpret_cast<DWORD*>(gameImage + 0x3B4524) = 1u;
}

void __cdecl survivalWinDemoRenderHook() {
    if (!gameImage) {
        return;
    }
    if (!g_survival.session.isResultDemoActive()) {
        reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalWinDemoRenderTarget)();
        return;
    }
    // Suppress ONLY the giant "1P WIN" splash (0x7DC3C8) and Arcade quote box (0x7DC3D8);
    // keep [0x7DC3F0] intact so win_chara (0x0DE976) & win_charaR (0x0DF599) animate natively,
    // while survivalSuppressWinHeaderQuad suppresses only the 3 top-left win_player00 / Arcade win_name draws!
    auto& splashT = *reinterpret_cast<float*>(gameImage + 0x3DC3C8);
    auto& boxT = *reinterpret_cast<float*>(gameImage + 0x3DC3D8);
    const float savedSplash = splashT, savedBox = boxT;
    splashT = 0.0f;
    boxT = 0.0f;
    reinterpret_cast<void(__cdecl*)()>(gameImage + kSurvivalWinDemoRenderTarget)();
    splashT = savedSplash;
    boxT = savedBox;

    drawPs2SurvivalResultOverlay();
}

void __fastcall survivalWinDemoWaitHook(void* winDemo, void*, DWORD btnMask, DWORD readyFlag,
                                        DWORD forceFlag) {
    if (special::win_quotes::native::wait(winDemo)) {
        return;
    }
    if (g_survival.session.isResultDemoActive() && gameImage) {
        // Never auto-skip SURVIVAL MODE RESULT: hold [esi+0x50] at 0 (disables the 300f timer
        // at 0x093662) and wait for an explicit player button press once all 4 rows finish
        // animating ([0x7DC3FC] >= 105, ~1.75s), polling 0x076130 directly because mode==1
        // skips CWinDemo's own button poll at 0x092622 (edi==0).
        *reinterpret_cast<int32_t*>(static_cast<BYTE*>(winDemo) + 0x50) = 0;
        const int32_t animFrame = *reinterpret_cast<const int32_t*>(gameImage + 0x3DC3FC);
        btnMask = 0u;
        readyFlag = 0u;
        forceFlag = 0u;
        // Giant Attack can finish on a human win. Block the Arcade join
        // path (0948B0) until the last digit fade completes at 144+17-50.
        const bool giant = g_survival.rankMode == SurvivalRankMode::GiantAttack;
        if (giant) {
            silenceSurvivalWaitOverlay();
        }
        if (animFrame >= (giant ? 111 : 105)) {
            BYTE dirEdge = 0;
            uint32_t btnP = 0, btnH = 0;
            reinterpret_cast<void(__stdcall*)(BYTE*, uint32_t*, uint32_t*, int)>(
                gameImage + 0x076130)(&dirEdge, &btnP, &btnH, 0);
            if (btnP != 0u) {
                btnMask = btnP;
                readyFlag = 1u;
            }
        }
    } else if (online().ownsBattle()) {
        // The native poll can skip a CPU side even when this client uses its pad.
        // Feed only fresh button edges through the normal wait and advance hooks.
        const auto input = expui::sample(online().localPort(), false);
        constexpr unsigned buttons =
            expui::Ok | expui::Cancel | expui::Aux | expui::Prev | expui::Next;
        if (const unsigned press = input.edge & buttons) {
            btnMask |= press;
            readyFlag = 1u;
        }
    }
    i18n::host<void(__thiscall*)(void*, DWORD, DWORD, DWORD)>(kSurvivalWinDemoWaitTarget)(
        winDemo, btnMask, readyFlag, forceFlag);
}

survival::Record survivalRunRecord(const survival::FinalSummary& sum) {
    survival::Record rec{};
    rec.score64 = sum.score64;
    rec.characterId = sum.characterId;
    rec.moon = sum.moon;
    rec.color = sum.color;
    rec.wins = sum.wins;
    rec.maxComboHits = sum.maxComboHits;
    rec.maxDamage = sum.maxDamage;
    rec.timeFrames = sum.timeFrames;
    rec.timestamp = sum.timestamp;
    return rec;
}

void __fastcall survivalWinDemoAdvanceHook(void* winDemo) {
    if (online().ownsVictory()) {
        online().dismissVictory();
        return;
    }
    if (!gameImage) {
        return;
    }
    if (!g_survival.session.isResultDemoActive()) {
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage +
                                                   kSurvivalWinDemoAdvanceTarget)(winDemo);
        return;
    }
    releaseSurvivalTextures();

    // Execute MBAA.exe's own native mode == 0x30 path inside 0x093780 (skips Continue straight to
    // State 0x0F native GAME OVER with BGM 0x53), restoring mode = 0x10 immediately afterward.
    auto& modeWord = mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode);
    const DWORD prevMode = modeWord;
    modeWord = 0x30u;
    reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kSurvivalWinDemoAdvanceTarget)(winDemo);
    modeWord = prevMode;

    // If this run qualifies for Survival Top-10, invoke native P07NAM00 3-letter Name Entry!
    const auto& sum = g_survival.session.finalSummary;
    uint32_t rank1 = 0;
    const bool giant = g_survival.rankMode == SurvivalRankMode::GiantAttack;
    if (modDirectory[0] && (giant || sum.wins)) {
        try {
            const auto record = survivalRunRecord(sum);
            rank1 = giant
                        ? giant_attack::rank1Based(modDirectory, record, false)
                        : survival::qualifyRank1Based(survival::recordsPath(modDirectory), record);
        } catch (...) {
            logLine("Local ranking unavailable.\r\n");
        }
    }
    if (rank1 >= 1u && rank1 <= survival::kMaxRecords) {
        NativeNameEntryInit init{};
        init.rank1Based = rank1;
        init.score64 = sum.score64;
        init.charId = sum.characterId;
        init.moonId = sum.moon;
        init.colorId = sum.color;
        const unsigned side = g_survival.session.side & 1u;
        const size_t sideStride = static_cast<size_t>(side) * 0x1Cu;
        const size_t otherStride = static_cast<size_t>(side ^ 1u) * 0x1Cu;
        // Unlock native 0x4E8B00 NameEntry draw & 0x4E8660 input (including after a Draw!) while keeping CPU side quiet.
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4508 + otherStride) = 1u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4510 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4514 + sideStride) = 0u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B450C) = 2u;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B4528) = 2u;

        // Ensure Name Entry slot is in idle state (3) so 0x0F7760 accepts it cleanly.
        BYTE* slot = gameImage + 0x3B4830 + static_cast<size_t>(side) * 0x40;
        *reinterpret_cast<uint32_t*>(slot + 0x30) = 3u;
        reinterpret_cast<void(__fastcall*)(unsigned, const NativeNameEntryInit*)>(
            gameImage + 0x0F7760)(side, &init);
        g_survival.nameEntryPending = true;
    } else {
        // Non-qualifying run: force 0x0E8B00 into case 3 (empty) so "PLEASE WAIT" never renders over GAME OVER.
        silenceSurvivalWaitOverlay();
    }

    g_survival.postLossRankingPending = true;
    g_survival.session.phase = survival::Phase::GameOver;
    syncSurvivalAsmMirrors();
}

// --- Native P07NAM00 Name Entry Commit ---

int __fastcall survivalNameCommitHook(unsigned side) {
    if (!gameImage) {
        return 0;
    }
    if (!g_survival.nameEntryPending || side != g_survival.session.side) {
        return reinterpret_cast<int(__fastcall*)(unsigned)>(gameImage +
                                                            kSurvivalNameCommitTarget)(side);
    }
    char initials[16]{};
    reinterpret_cast<void(__fastcall*)(unsigned, char*)>(gameImage + 0x0F7A00)(side, initials);
    int placed = -1;
    try {
        auto rec = survivalRunRecord(g_survival.session.finalSummary);
        survival::sanitizeInitials(rec.name, initials);
        if (modDirectory[0]) {
            if (g_survival.rankMode == SurvivalRankMode::GiantAttack) {
                placed = static_cast<int>(giant_attack::rank1Based(modDirectory, rec, true)) - 1;
            } else {
                survival::insertAndSaveRecord(survival::recordsPath(modDirectory), rec, &placed);
            }
        }
    } catch (...) {
        placed = -1;
    }
    if (placed < 0) {
        logLine("Local ranking record was not saved.\r\n");
    }
    g_survival.nameEntryPending = false;
    // 0x07564E immediately zeroes [0x7B4508 + side*0x1C] right after this hook returns; setting
    // [0x7B450C/28] = 3 routes 0x0E8B00 into case 3 (empty) so "PLEASE WAIT" never appears over GAME OVER.
    silenceSurvivalWaitOverlay();
    // Return 1 WITHOUT calling 0x0F7C20 so stock Arcade rankings & _AAPlayData.dat stay 100% untouched.
    return 1;
}
} // namespace mbaacc
