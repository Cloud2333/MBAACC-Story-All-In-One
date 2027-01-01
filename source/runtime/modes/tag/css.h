#pragma once
// In-place 2-step native AACC TAG Character Select, shared UI quad/font primitives,
// replay browser partner portraits/matchup line, and CSS commit/launch handoff.
#include "replay_host.h"
#include "menu.h"

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// CSS Launch & Local Grid Index
// ---------------------------------------------------------------------------

void beginTagBattleCss(uint32_t side) noexcept {
    ensureTagConfigLoaded();
    abortSurvivalSession();
    abortTagReplayAll(false);
    g_tag.session.beginCss(side);
    g_tag.session.returnToTagMenu = false;
    g_tag.resetBattleInput();
    syncTagPodFlags();

    const auto matchup = activeTagConfig().matchup;
    if (matchup == tag::Matchup::P1VsP2) {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083F60)(side); // VS_PLAYER (ret 4)
    } else if (matchup == tag::Matchup::CpuVsCpu) {
        reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage +
                                                         0x084020)(side, 0u); // VS_CvC (ret 8)
    } else {
        reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + 0x083FC0)(side); // VS_CPU (ret 4)
    }

    // Keep native recording enabled. Only the TAG save hooks redirect the output.
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kRecording) = 1u;
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x101u;
    syncTagSuddenDeathFlag();
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 20u;
    gameImage[kVnMenuInitFlag] = 1u;
}

struct TagCssCell {
    int32_t index;   // +00
    int32_t delay;   // +04
    int32_t charId;  // +08 (-1 = empty/removed)
    int32_t x;       // +0C
    int32_t y;       // +10
    float animation; // +14
};

static_assert(sizeof(TagCssCell) == 24, "TagCssCell stride must be 24 bytes");

inline TagCssCell* tagCssCells() noexcept {
    return *reinterpret_cast<TagCssCell**>(gameImage + 0x3D8CA4);
}

// Only the local selector owns this index. Invalidate before native, online
// or Special can repopulate the same storage. Other grids keep first-hit scanning.
const TagCssCell* indexedCells{};
fighters::GridIndex localCells;

inline int32_t tagFindCssGridCell(uint32_t charId) noexcept {
    const auto* cells = tagCssCells();
    if (!cells) {
        return -1;
    }
    if (cells == indexedCells) {
        return localCells.find(charId);
    }
    // VS reselect also uses this lookup and its grid includes native duos.
    if (charId < 100u) {
        for (int i = 0; i < 63; ++i) {
            if (cells[i].charId == static_cast<int32_t>(charId)) {
                return i;
            }
        }
    }
    return -1;
}

// ---------------------------------------------------------------------------
// Cursor Repair, Random Roll & Solo Pick Helpers
// ---------------------------------------------------------------------------

inline void resetTagMoonWheel(uint32_t side, bool fullReset) noexcept {
    BYTE* base = *reinterpret_cast<BYTE**>(gameImage + 0x3D8C80);
    if (!base) {
        return;
    }
    BYTE* wheel = base + side * 0x38;
    if (fullReset) {
        std::memset(wheel, 0, 0x30); // preserve +30/+34 screen anchors
    } else {
        *reinterpret_cast<DWORD*>(wheel + 0x04) =
            0u; // clear confirmed Moon badge phase (1000/1001)
    }
}

// The host passes a copy of the cursor index to 080FF0. Empty rows and
// columns have no stopping cell in the stock 081740/081780 movement loops.
inline bool repairTagCssCursor(uint32_t side) noexcept {
    const auto* cells = tagCssCells();
    if (!cells || side >= 2u) {
        return false;
    }
    DWORD* cur = tagCssCursor(side);
    const DWORD cid = cur[5];
    const int cell = cur[4] < 63u ? cells[cur[4]].charId : -1;
    if (cell == 99) {
        // Random can keep the result while the Moon/color selector is open.
        if (!tag::isRandomEligibleChar(cid)) {
            cur[5] = 99u;
        }
        if (cur[6] >= tag::kMoonCount) {
            cur[6] = 0;
        }
        if (cur[7] >= tag::kColorCount) {
            cur[7] = 0;
        }
        return true;
    }
    if (!tag::isTagPlayableChar(cid) || static_cast<DWORD>(cell) != cid) {
        int index = cid == 99u || tag::isTagPlayableChar(cid) ? tagFindCssGridCell(cid) : -1;
        if (index < 0) {
            index = tagFindCssGridCell(side ? 11u : 0u);
        }
        if (index < 0) {
            for (int i = 0; i < 63; ++i) {
                if (tag::isTagPlayableChar(cells[i].charId)) {
                    index = i;
                    break;
                }
            }
        }
        if (index < 0) {
            return false;
        }
        cur[4] = static_cast<DWORD>(index);
        cur[5] = static_cast<DWORD>(cells[index].charId);
        if (cur[5] != cid) {
            cur[6] = tag::defaultMoonForChar(cur[5]);
            cur[7] = 0u;
            resetTagMoonWheel(side, true);
        }
    }
    if (cur[5] == 99u) {
        if (cur[6] >= tag::kMoonCount) {
            cur[6] = 0;
        }
    } else if (!tag::isAllowedMoonForChar(cur[5], cur[6])) {
        cur[6] = tag::defaultMoonForChar(cur[5]);
    }
    if (tag::isGiantBossChar(cur[5]) || cur[7] >= tag::kColorCount) {
        cur[7] = 0u;
    }
    return true;
}

bool prepareSoloGridInput(DWORD side, DWORD indexPtr) noexcept {
    if (!indexPtr || !repairTagCssCursor(side)) {
        return false;
    }
    *reinterpret_cast<DWORD*>(indexPtr) = tagCssCursor(side)[4];
    return true;
}

inline size_t tagRandomIndex(size_t count) noexcept {
    return count ? static_cast<size_t>((uint64_t(nextRandom()) * count) >> 32) : 0u;
}

void checkSoloGridRoll(DWORD side, DWORD indexPtr, DWORD cidPtr, DWORD confirmedPtr) noexcept {
    // 081892 resolves Random once, then 082230 writes these locals back.
    // Keep ordinary results intact. Never carry a boss/E choice across a roll.
    if (side >= 2u || !confirmedPtr || !indexPtr || !cidPtr ||
        !*reinterpret_cast<const DWORD*>(confirmedPtr)) {
        return;
    }
    const DWORD index = *reinterpret_cast<const DWORD*>(indexPtr);
    const auto* cells = tagCssCells();
    if (!cells || index >= 63u || cells[index].charId != 99) {
        return;
    }
    auto& cid = *reinterpret_cast<DWORD*>(cidPtr);
    if (!tag::isRandomEligibleChar(cid)) {
        cid = tag::kSoloRandomRoster[tagRandomIndex(tag::kSoloRandomRoster.size())];
    }
    auto* cur = tagCssCursor(side);
    if (cur[6] >= tag::kMoonCount) {
        cur[6] = static_cast<DWORD>(tagRandomIndex(tag::kMoonCount));
    }
}

tag::FighterPick soloCssLockPick(DWORD side) noexcept {
    if (side >= 2u) {
        return {};
    }
    const auto* cells = tagCssCells();
    auto* cur = tagCssCursor(side);
    if (!cells || cur[4] >= 63u || !tag::isTagPlayableChar(cur[5])) {
        return {};
    }
    const int cell = cells[cur[4]].charId;
    if (cell == 99) {
        if (!tag::isRandomEligibleChar(cur[5])) {
            return {};
        }
        if (cur[6] >= tag::kMoonCount) {
            cur[6] = static_cast<DWORD>(tagRandomIndex(tag::kMoonCount));
        }
    } else if (static_cast<DWORD>(cell) != cur[5]) {
        return {};
    }
    if (tag::isGiantBossChar(cur[5])) {
        cur[7] = 0u;
    }
    return {cur[5], cur[6], cur[7], static_cast<uint32_t>(tagFindCssGridCell(cur[5])), true};
}

void restoreSoloMainCursor(DWORD side, uint32_t cid, uint32_t moon, uint32_t color, DWORD indexPtr,
                           DWORD cidPtr, DWORD confirmedPtr) noexcept {
    auto* cur = tagCssCursor(side);
    cur[4] = static_cast<DWORD>(tagFindCssGridCell(cid));
    cur[5] = cid;
    cur[6] = moon;
    cur[7] = color;
    repairTagCssCursor(side);
    *reinterpret_cast<DWORD*>(indexPtr) = cur[4];
    *reinterpret_cast<DWORD*>(cidPtr) = cur[5];
    *reinterpret_cast<DWORD*>(confirmedPtr) = 0;
    // 0E44A9 resets Moon and color when the portrait changes.
    if (auto* art = *reinterpret_cast<BYTE**>(gameImage + 0x3B433C)) {
        auto& cached = *reinterpret_cast<DWORD*>(art + side * 0x1DC + 0x16C);
        if (cached != cur[5]) {
            cached = MAXDWORD;
        } else {
            reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
        }
    }
    resetTagMoonWheel(side, false);
}

void configureTagCssCursors(bool preserveMains) noexcept {
    const auto matchup = activeTagConfig().matchup;
    const uint32_t hSide = g_tag.session.humanSide & 1u;
    const bool keepHuman =
        preserveMains && matchup != tag::Matchup::P1VsP2 && g_tag.session.cssStep[hSide] == 2u &&
        g_tag.session.picks[hSide][0].isReady() && g_tag.session.picks[hSide][1].isReady();

    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x101u;
    syncTagSuddenDeathFlag();

    for (uint32_t s = 0; s < 2u; ++s) {
        DWORD* cur = tagCssCursor(s);
        DWORD* cfg = tagSlotCfg(s);
        const bool keepThis = keepHuman && s == hSide;
        const bool handoffOpp = keepHuman && s != hSide;
        cfg[0] = activeTagSideIsCpu(s) ? 1u : 0u;
        cfg[4] = s;
        cfg[6] = keepThis ? 1u : 0u;
        cfg[7] = 100u;
        cur[1] = keepThis ? 5u : 0u;
        cur[2] = handoffOpp ? hSide
                            : ((matchup == tag::Matchup::P1VsP2) ? s
                               : (s == hSide)                    ? hSide
                                                                 : 0xFFFFFFFFu);
        cur[3] = handoffOpp ? hSide : 0xFFFFFFFFu;
        *reinterpret_cast<DWORD*>(gameImage + 0x3B44B0 + s * 4) =
            (matchup == tag::Matchup::P1VsP2 || s == hSide) ? 1u : 0u;

        if (!preserveMains) {
            g_tag.session.cssStep[s] = 0u;
            g_tag.session.picks[s][0] = {};
            g_tag.session.picks[s][1] = {};
        } else {
            // Stage Select B-cancel: native 0x0E6800(1) already preserved CID/Moon/Color & cells.
            if (!keepThis) {
                g_tag.session.cssStep[s] = g_tag.session.picks[s][0].valid ? 1u : 0u;
                g_tag.session.picks[s][1].valid = false;
            }
            resetTagMoonWheel(s, false);
        }
        repairTagCssCursor(s);
    }
}

// ---------------------------------------------------------------------------
// Native AACC 2-Step CSS Hooks
// ---------------------------------------------------------------------------

void __fastcall tagCssStageCancelHook(int preserveFlag) {
    reinterpret_cast<void(__fastcall*)(int)>(gameImage + kTagCssStageCancelTarget)(preserveFlag);
    if (isTeamCssActive()) {
        return configureTeamCss(true);
    }
    if (isTagCssActive()) {
        configureTagCssCursors(true);
    }
}

int __fastcall tagCssGridUpdateHook(void* css, void*, DWORD side, DWORD pad, DWORD a3, DWORD a4,
                                    DWORD a5, DWORD a6) {
    if (online().ownsNativeCss()) {
        return online().onNativeCssGridUpdate(css, side, pad, a3, a4, a5, a6);
    }
    if (expansion::cssOwned()) {
        return expansion::gridUpdate(css, side, pad, a3, a4, a5, a6);
    }
    if (isTeamCssActive()) {
        return teamGridUpdate(css, side, pad, a3, a4, a5, a6);
    }
    const auto orig =
        reinterpret_cast<int(__thiscall*)(void*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD)>(
            gameImage + kTagCssGridUpdateTarget);
    if (!isTagCssActive()) {
        return orig(css, side, pad, a3, a4, a5, a6);
    }
    if (side >= 2 || pad >= 2 || !prepareSoloGridInput(side, a3)) {
        return 1;
    }

    DWORD* cur = tagCssCursor(side);
    const DWORD savedPrev = cur[3];
    const bool onPartnerStep = (g_tag.session.cssStep[side] == 1u);
    if (onPartnerStep) {
        cur[3] = 0xFFFFFFFFu;
    }

    const int ret = orig(css, side, pad, a3, a4, a5, a6);
    if (ret) {
        checkSoloGridRoll(side, a3, a5, a6);
    }
    if (onPartnerStep) {
        cur[3] = savedPrev;
        if (ret == 0) {
            // B-cancel on 2nd Grid -> restore 1st fighter cleanly without letting 0x082230 or 0x0E44A9 clobber it!
            g_tag.session.cssStep[side] = 0u;
            auto& m = g_tag.session.picks[side][0];
            m.valid = false;
            restoreSoloMainCursor(side, m.charId, m.moon, m.color, a3, a5, a6);
            return 1;
        }
    } else if (savedPrev < 2u && cur[2] == 0xFFFFFFFFu) {
        // Native 0x481920 handed control back to human side: drop it to 2nd Grid & consume pad dir + btn edge!
        g_tag.session.cssStep[savedPrev] = 1u;
        g_tag.session.picks[savedPrev][1].valid = false;
        resetTagMoonWheel(savedPrev, false);
        repairTagCssCursor(savedPrev);
        auto* padIn = static_cast<BYTE*>(css) + pad * 0x10;
        padIn[0x18] = 0u;
        *reinterpret_cast<DWORD*>(padIn + 0x1C) = 0u;
    }
    return ret;
}

void __stdcall tagCssState4LockHook(DWORD side, DWORD a2) {
    if (online().onNativeCssLock(side)) {
        return;
    }
    if (isTeamCssActive()) {
        return teamCssLock(side, a2);
    }
    const auto orig =
        reinterpret_cast<void(__stdcall*)(DWORD, DWORD)>(gameImage + kTagCssState4LockTarget);
    if (!isTagCssActive()) {
        orig(side, a2);
        return;
    }

    if (side >= 2u || g_tag.session.cssStep[side] >= 2u) {
        return;
    }
    DWORD* cur = tagCssCursor(side);
    const auto pick = soloCssLockPick(side);
    if (!pick.isReady()) {
        // Reject stale Random rolls or invalid cursors without entering native lock/handoff.
        tagSlotCfg(side)[6] = 0u;
        cur[1] = cur[6] = cur[7] = 0u;
        resetTagMoonWheel(side, true);
        repairTagCssCursor(side);
        return;
    }

    if (g_tag.session.cssStep[side] == 0u) {
        // Step 1 (1st fighter) confirmed -> save 1st and cleanly reset Moon/Color/MoonWheel for 2nd fighter!
        g_tag.session.picks[side][0] = pick;
        g_tag.session.cssStep[side] = 1u;
        tagSlotCfg(side)[6] = 0u;
        cur[1] = cur[7] = 0u;
        cur[6] = tag::defaultMoonForChar(pick.charId);
        resetTagMoonWheel(side, true);
        reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E67B0)(side);
        return;
    }

    // Step 2 (2nd fighter) confirmed -> save 2nd and invoke native State 4 Lock + CPU handoff!
    g_tag.session.picks[side][1] = pick;
    g_tag.session.cssStep[side] = 2u;
    orig(side, a2);
}

void __fastcall tagCssState5UnlockHook(void* css, void*, DWORD side, DWORD a2) {
    reinterpret_cast<void(__thiscall*)(void*, DWORD, DWORD)>(gameImage + kTagCssState5UnlockTarget)(
        css, side, a2);
    if (isTeamCssActive()) {
        return teamCssUnlock(side);
    }
    if (isTagCssActive() && side < 2u && tagCssCursor(side)[1] == 0u) {
        g_tag.session.cssStep[side] = 1u;
        g_tag.session.picks[side][1].valid = false;
        resetTagMoonWheel(side, false);
        repairTagCssCursor(side);
    }
}

// ---------------------------------------------------------------------------
// Shared UI Quad & Font Primitives
// ---------------------------------------------------------------------------
// Note: host 0x1CB62E = filter (1=Point, 2=Linear), 0x1CB62F = blend (1=Alpha, 2=Additive).
// All helpers below inherit the enclosing pass's sprite state.
void tagDrawGauge01Text(int x, int y, std::string_view text, int glyphW, int glyphH, int stride,
                        DWORD argb, int zLayer, bool rightAlign = false) noexcept {
    if (text.empty()) {
        return;
    }
    void* fontTex = *reinterpret_cast<void* const*>(gameImage + 0x1BC334);
    if (!fontTex) {
        return;
    }
    const int len = static_cast<int>(text.size());
    int drawX = rightAlign ? (x - ((len - 1) * stride + glyphW)) : x;
    for (int i = 0; i < len; ++i) {
        const unsigned char c = static_cast<unsigned char>(text[i]);
        if (c >= 0x20u && c <= 0x7Eu) {
            const int idx = static_cast<int>(c - 0x20u);
            const mbaa::Quad box = {drawX,
                                    y,
                                    glyphW,
                                    glyphH,
                                    (idx & 31) * 16,
                                    ((idx >> 5) + 1) * 16,
                                    16,
                                    16,
                                    static_cast<int>(argb),
                                    0,
                                    zLayer};
            drawQuad(fontTex, box);
        }
        drawX += stride;
    }
}

inline void tagUiQuad(void* tex, int x, int y, int w, int h, int u, int v, int uw, int vh,
                      DWORD argb, int zLayer) noexcept {
    if (!tex || w <= 0 || h <= 0) {
        return;
    }
    const mbaa::Quad box = {x, y, w, h, u, v, uw, vh, static_cast<int>(argb), 0, zLayer};
    drawQuad(tex, box);
}

inline void tagSolidRect(int x, int y, int w, int h, DWORD argb, int zLayer) noexcept {
    if (w <= 0 || h <= 0 || !(argb >> 24)) {
        return;
    }
    const mbaa::Quad box = {x, y, w, h, 0, 0, w, h, static_cast<int>(argb), 0, zLayer};
    drawQuad(nullptr, box);
}

// ---------------------------------------------------------------------------
// Replay Browser Row Portraits & Matchup Line
// ---------------------------------------------------------------------------
// Browser entries contain the host's x86 MSVC string at +0x20. Never cast it to
// the DLL's std::string or retain host pointers after releasing the cache lock.
bool tagReplayEntryMeta(const BYTE* entry, tag::TagReplayFooter& meta) noexcept {
    if (!g_tag.replay.browserOwned || !entry) {
        return false;
    }
    const BYTE* str = entry + 0x20;
    const char* path = *reinterpret_cast<const DWORD*>(str + 0x14) >= 16u
                           ? *reinterpret_cast<const char* const*>(str)
                           : reinterpret_cast<const char*>(str);
    if (!path || !*path) {
        return false;
    }
    std::lock_guard<std::mutex> lock(g_tag.replay.cacheMutex);
    if (g_tag.replay.browserMetaCache.empty() ||
        !tag::normalizeReplayPathKeyInto(path, g_tag.replay.lookupKey)) {
        return false;
    }
    const auto it = g_tag.replay.browserMetaCache.find(g_tag.replay.lookupKey);
    if (it == g_tag.replay.browserMetaCache.end()) {
        return false;
    }
    meta = it->second;
    return true;
}

// 095A4C/098C00 resize the vector at +9C/+A0 to 100 records of 0x14.
// 09646D empties it on teardown. Check the live span before the unchecked
// stock 098540 writes its request bits, including the two main portraits.
BYTE* soloReplayPortraitRecord(BYTE* filer, uint32_t cid) noexcept {
    if (!filer || cid >= 100u) {
        return nullptr;
    }
    const auto begin = i18n::readUnaligned<uintptr_t>(filer + 0x9C);
    const auto end = i18n::readUnaligned<uintptr_t>(filer + 0xA0);
    if (!begin || end < begin || (end - begin) / 0x14u <= cid) {
        return nullptr;
    }
    return reinterpret_cast<BYTE*>(begin + cid * 0x14u);
}

void drawSoloReplayPartners(BYTE* filer, int y, uint32_t first, uint32_t second) noexcept {
    auto* recP1 = soloReplayPortraitRecord(filer, first);
    auto* recP2 = soloReplayPortraitRecord(filer, second);
    if (!recP1 || !recP2) {
        return;
    }
    *reinterpret_cast<DWORD*>(recP1) |= 1u;
    *reinterpret_cast<DWORD*>(recP2) |= 2u;
    void* texP1 = *reinterpret_cast<void**>(recP1 + 0x0C);
    void* texP2 = *reinterpret_cast<void**>(recP2 + 0x10);
    // Missing rip_cha art is legal. tagUiQuad skips only the absent half.
    // Match stock 0x098540 diagonal-slash compositing: draw P2 (left-alpha diagonal)
    // first at baseX + trunc(w * 0.45f), then P1 (opaque left strip) second at baseX.
    // Fits strictly inside [564, 607) between stock main pair [504, 562) and scrollbar [607, 625).
    constexpr int kBaseX = 564;
    constexpr int kW = 30;
    constexpr int kH = 12;
    constexpr int kOverlap = 13; // trunc(30 * 0.45f) matching host 0x0985D9 (-0.45f)
    const int depth = *reinterpret_cast<const int*>(filer + 8);
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagUiQuad(texP2, kBaseX + kOverlap, y + 2, kW, kH, 0, 0, 40, 16, 0xFFFFFFFFu, depth);
    tagUiQuad(texP1, kBaseX, y + 2, kW, kH, 0, 0, 40, 16, 0xFFFFFFFFu, depth);
}

void __fastcall tagReplayRowPortraitsImpl(BYTE* filer, void*, BYTE* entry, int y, int p1, int p2,
                                          float scale) {
    const bool teamOwned = isTeamReplayOwned();
    if ((teamOwned || g_tag.replay.browserOwned) &&
        (!soloReplayPortraitRecord(filer, p1) || !soloReplayPortraitRecord(filer, p2))) {
        return;
    }
    reinterpret_cast<void(__thiscall*)(BYTE*, int, int, int, int, float)>(
        gameImage + kTagReplayRowPortraitsTarget)(filer, 0, y, p1, p2, scale);
    if (teamOwned) {
        return teamReplayPortraits(filer, entry, y);
    }
    tag::TagReplayFooter meta{};
    if (tagReplayEntryMeta(entry, meta)) {
        drawSoloReplayPartners(filer, y, meta.slots[2].charId, meta.slots[3].charId);
    }
}

void __fastcall tagReplaySetMatchup(const BYTE* entry, const char** text) noexcept {
    if (isTeamReplayOwned()) {
        return teamReplayMatchup(entry, text);
    }
    tag::TagReplayFooter meta{};
    if (!tagReplayEntryMeta(entry, meta)) {
        return;
    }
    static thread_local char line[160];
    tag::formatTagReplayMatchupLine(meta, line, sizeof(line));
    *text = line;
}

// ---------------------------------------------------------------------------
// Native CSS Bottom Order Overlay
// ---------------------------------------------------------------------------
// Native charId -> csel_icon00 tile index table at MBAA.exe RVA 0x1897E8 (verified at 0x0E5982 & 0x0E5B26).
inline int tagFindCssTileIndex(uint32_t charId) noexcept {
    if (charId == 99u) {
        return 29;
    }
    if (charId == 27u) {
        return 36;
    }
    // 0E5978 accepts IDs through 100. Keep this lookup within the solo ID range.
    if (!gameImage || charId >= 64u) {
        return -1;
    }
    return reinterpret_cast<const int32_t*>(gameImage + 0x1897E8)[charId];
}

// 100% Native AACC CSS Bottom Order Display:
//   - Zero custom templates/boxes/bars: uses csel_icon00 framed portraits directly
//   - Native gauge03 red/blue 1/2 order digits (fallback csel_Part00) at bottom-left
//   - Native csel_style00 blue-outlined C/F/H/E Moon icon (fallback csel_Cursor00) at top-right of every portrait
//   - Fixed horizontal row, hidden during Moon Wheel & Stage Select
void drawTagCssNativeOrder() noexcept {
    if (!isTagCssActive()) {
        return;
    }

    const auto ptr = [](DWORD rva) noexcept -> void* {
        return *reinterpret_cast<void* const*>(gameImage + rva);
    };
    const auto f32 = [](const BYTE* p) noexcept {
        return *reinterpret_cast<const float*>(p);
    };

    void* icons = ptr(0x3D8CC0);  // csel_icon00.png (framed portraits v>=256)
    void* digits = ptr(0x1BC33C); // gauge03.png (1P red 1/2 v=32, 2P blue 1/2 v=80)
    void* parts = ptr(0x1B5A60);  // csel_Part00.png (white 1/2 fallback v=96)
    void* style = ptr(0x3D8C8C);  // csel_style00.png (blue-outlined C/F/H/E u=272+moon*32, v=128)
    void* cursor = ptr(0x1B5A58); // csel_Cursor00.png (Moon fallback)

    const auto* wheel = static_cast<const BYTE*>(ptr(0x3D8C80));
    const auto* cells = tagCssCells();
    if (!icons || !wheel || !cells) {
        return;
    }
    if (!mbaa::load<DWORD>(gameImage, mbaa::rva::css::kGridReady)) {
        return;
    }
    if (f32(gameImage + 0x41E954) < 1.0f) {
        return; // Stage Select transition curtain
    }

    if (f32(wheel + 0x18) > 0.0f || f32(wheel + 0x38 + 0x18) > 0.0f) {
        return; // hide while either Moon Wheel animates
    }

    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    for (unsigned s = 0; s < 2u; ++s) {
        const DWORD* cur = tagCssCursor(s);
        const unsigned step = g_tag.session.cssStep[s];

        for (unsigned r = 0; r < 2u; ++r) {
            const auto& pick = g_tag.session.picks[s][r];
            const bool locked = (step > r);
            const bool active = (step == r) && (cur[2] != 0xFFFFFFFFu);
            if (!locked && !active) {
                continue;
            }

            // Use the live cell so Random shows '?' even after a previous roll.
            if (active && cur[1] == 0u && cur[4] >= 63u) {
                continue;
            }
            const uint32_t cid =
                locked ? pick.charId
                       : (cur[1] == 0u ? static_cast<uint32_t>(cells[cur[4]].charId) : cur[5]);
            if (!tag::isTagPlayableChar(cid) && !(active && cid == 99u)) {
                continue;
            }

            const int t = tagFindCssTileIndex(cid);
            if (t < 0 || t > 36) {
                continue;
            }
            const int x = s ? (364 - static_cast<int>(r) * 40) : (240 + static_cast<int>(r) * 40);
            const int y = 407;
            const int w = 36;
            const int h = 42;

            // Native framed portrait icon (exact 46x54 crop trimming transparent padding)
            tagUiQuad(icons, x, y, w, h, (t % 10) * 48 + 1, (t / 10) * 64 + 261, 46, 54,
                      locked ? 0xFFFFFFFFu : 0xCCFFFFFFu, 0x1C4);

            // Native 1 / 2 order marker (1P Red / 2P Blue) at bottom-left corner
            const int d = 14;
            const int du = 16 * (static_cast<int>(r) + 1);
            tagUiQuad(digits ? digits : parts, x - 4, y + h - d + 1, d, d, du,
                      digits ? (s ? 80 : 32) : 96, 16, 16, 0xFFFFFFFFu, 0x1C5);

            // Native Moon Style icon anchored at TOP-RIGHT corner of portrait (both 1P & 2P!)
            if (!locked && cur[1] < 1u) {
                continue;
            }
            const uint32_t moon = tag::moonDisplayIndex(locked ? pick.moon : cur[6]);
            if (moon >= tag::kDisplayMoonCount) {
                continue;
            }
            const int m = 16;
            const int mx = x + w - m + 4;
            const int my = y - 3;
            if (style) {
                tagUiQuad(style, mx, my, m, m, 272 + static_cast<int>(moon) * 32, 128, 32, 32,
                          0xFFFFFFFFu, 0x1C6);
            } else if (cursor && moon < tag::kMoonCount) {
                static constexpr int kMoonU[3] = {112, 0, 224};
                tagUiQuad(cursor, mx, my, m, m, kMoonU[moon], 288, 56, 56, 0xFFFFFFFFu, 0x1C6);
            } else {
                tagUiQuad(ptr(0x1BC348), mx, my, m, m, static_cast<int>(moon) * 48, 0, 48, 48,
                          0xFFFFFFFFu, 0x1C6);
            }
        }
    }
}

void __fastcall tagCssDrawSceneHook(void* css, void*) {
    const auto original =
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kTagCssDrawSceneTarget);
    if (online().onNativeCssScene([&] {
            original(css);
        })) {
        return;
    }
    original(css);
    if (isTeamCssActive()) {
        return teamCssDraw(static_cast<const BYTE*>(css));
    }
    if (!isTagCssActive()) {
        return;
    }
    drawTagCssNativeOrder();
    // Only the order cards yield to the wheel. A locked side retains its name.
    drawTagCssTeamNameOverlay(static_cast<const BYTE*>(css));
}

// ---------------------------------------------------------------------------
// CSS Commit & Battle Launch
// ---------------------------------------------------------------------------

bool handleTagCssCommit() noexcept {
    if (!isTagCssActive()) {
        return false;
    }

    // Consume incomplete TAG commits: returning false would run the stock two-player commit.
    if (!g_tag.session.readyToCommit()) {
        return true;
    }
    tag::FighterPick flat[4] = {
        g_tag.session.picks[0][0], // Slot 0: P1 Main
        g_tag.session.picks[1][0], // Slot 1: P2 Main
        g_tag.session.picks[0][1], // Slot 2: P1 Partner
        g_tag.session.picks[1][1], // Slot 3: P2 Partner
    };
    tag::resolveFourWayColors(flat);
    if (!tag::validCommittedSoloSlots(flat)) {
        return true;
    }
    g_tag.session.picks[0][0] = flat[0];
    g_tag.session.picks[1][0] = flat[1];
    g_tag.session.picks[0][1] = flat[2];
    g_tag.session.picks[1][1] = flat[3];

    const unsigned fighterOption =
        reinterpret_cast<unsigned(__cdecl*)()>(gameImage + kFighterOption)();
    for (uint32_t s = 0; s < 4u; ++s) {
        const uint32_t side = s & 1u;
        DWORD* cfg = tagSlotCfg(s);
        std::memset(cfg, 0, sizeof(DWORD) * 11);
        cfg[0] = activeTagSideIsCpu(side) ? 1u : 0u;
        cfg[1] = flat[s].color;
        cfg[2] = flat[s].charId;
        cfg[4] = side;
        cfg[5] = flat[s].moon;
        cfg[6] = 1u;
        cfg[7] = 100u;
        cfg[8] = fighterOption;
    }

    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kMode) = 0x101u;
    syncTagSuddenDeathFlag();
    mbaa::ref<DWORD>(gameImage, mbaa::rva::battle::kRecording) = 1u;
    for (unsigned side = 0; side < 2u; ++side) {
        auto* route = reinterpret_cast<DWORD*>(gameImage + 0x3D5EE0 + side * 0x12A0);
        reinterpret_cast<void(__thiscall*)(void*)>(gameImage + kVnArcadeRouteReset)(route);
        resetNativeRunStats(side);
        route[1] = 1u; // prevents WinDemo 0x004929B0 from branching to Arcade Ending
        route[0x1230 / 4] = flat[side].charId;
        route[0x1234 / 4] = flat[side].color;
        route[0x1238 / 4] = flat[side].moon;
    }
    return true;
}

bool handleTagCssExit() noexcept {
    if (!isTagCssActive()) {
        return false;
    }
    if (!g_tag.session.readyToCommit()) {
        configureTagCssCursors(false);
        return true;
    }
    saveHostBattleRules();
    g_tag.session.beginBattle();
    g_tag.resetBattleInput();
    syncTagPodFlags();
    applyTagBattleRules();

    *reinterpret_cast<int32_t*>(gameImage + 0x1C5108) = tag::kTagMaxHp;
    *reinterpret_cast<DWORD*>(gameImage + kVnCurrentScreen) = 8u;
    gameImage[kVnMenuInitFlag] = 1u;

    char msg[240];
    sprintf_s(
        msg,
        "TAG BATTLE launch: P1=(%u/M%u + %u/M%u) vs P2=(%u/M%u + %u/M%u) SD=%d T=%u W=%u D=%u DMG=%u\r\n",
        g_tag.session.picks[0][0].charId, g_tag.session.picks[0][0].moon,
        g_tag.session.picks[0][1].charId, g_tag.session.picks[0][1].moon,
        g_tag.session.picks[1][0].charId, g_tag.session.picks[1][0].moon,
        g_tag.session.picks[1][1].charId, g_tag.session.picks[1][1].moon,
        activeTagConfig().suddenDeath ? 1 : 0, activeTagConfig().timerSpeed,
        activeTagConfig().winCount, activeTagConfig().cpuDifficulty, activeTagConfig().damageLevel);
    logLine(msg);
    return true;
}
} // namespace mbaacc
