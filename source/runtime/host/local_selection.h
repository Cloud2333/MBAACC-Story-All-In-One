#pragma once
// Local character/edition CSS hooks: moon wheel, palette, giant previews, command list, and arcade routes.
#include "../modes/arcade/edition_ui.h"
#include "scene_router.h"
#include "../modes/arcade/css_music.h"

inline namespace mbaacc {
// --- Edition Rosters & Grids ---
constexpr int kMbacRoster[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18, 20, 22, 23, 25, 28,
};
constexpr int kReactRoster[] = {
    0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 17, 18,
};

constexpr int kMbacGrid[63] = {
    -1, -1, 22,  7,  0, 15, 28, -1, -1,
    -1, -1,  8,  2,  1, 11,  9, -1, -1,
    -1, -1,  4,  3, 12, 13, 14, -1, -1,
    -1, -1, 17, 18, 23, 10, 25, -1, -1,
    -1, -1, -1,  5, 20,  6, -1, -1, -1,
    -1, -1, -1, -1, 99, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
};
constexpr int kReactGrid[63] = {
    -1, -1, -1,  7,  0, 15, -1, -1, -1,
    -1, -1,  8,  2,  1, 11,  9, -1, -1,
    -1, -1,  4,  3, 12, 13, 14, -1, -1,
    -1, -1, 17,  5, 18,  6, 10, -1, -1,
    -1, -1, -1, -1, 99, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
    -1, -1, -1, -1, -1, -1, -1, -1, -1,
};

BOOL __stdcall shouldDrawEditionCss() {
    if (online().ownsNativeCss() || expansion::cssOwned()) {
        return FALSE;
    }
    return (isArcadeMode() && (g_storyEdition == 1 || g_storyEdition == 2)) ? TRUE : FALSE;
}

// --- Moon Wheel Hooks ---
// The stock selector and confirmation renderer already map wheel index 3
// to raw 9 and draw its own description and badge. Never index them with 9.
struct LocalMoonWheel {
    DWORD pending, phase, display, ticks;
    float angle, delta;
};

static_assert(offsetof(LocalMoonWheel, display) == 8 && offsetof(LocalMoonWheel, delta) == 0x14);

bool isRandomSlot(const TagCssCell* slots, const DWORD* cur) noexcept {
    return slots && cur[4] < 63u && slots[cur[4]].charId == 99;
}

bool randomCell(DWORD side) noexcept {
    return isRandomSlot(tagCssCells(), tagCssCursor(side));
}

bool validWheelChoice(DWORD side, DWORD display) noexcept {
    const DWORD cid = tagCssCursor(side)[5];
    const DWORD rawMoon = tag::displayIndexToRawMoon(display);
    if (auto& coord = online(); coord.ownsNativeCss()) {
        return coord.nativeCssMoon(side, cid, rawMoon);
    }
    return (!randomCell(side) || display < tag::kMoonCount) &&
           tag::isAllowedMoonForChar(cid, rawMoon);
}

void __stdcall initLocalWheel(DWORD side, LocalMoonWheel* wheel) {
    if (!wheel || !isAuthorizedBossCssMode() || side > 1) {
        return reinterpret_cast<void(__stdcall*)(DWORD, LocalMoonWheel*)>(gameImage +
                                                                          0x0E7ED0)(side, wheel);
    }
    DWORD* cur = tagCssCursor(side);
    const DWORD cid = cur[5];
    auto& coord = online();
    wheel->display = tag::moonDisplayIndex(coord.ownsNativeCss() ? coord.nativeCssDefaultMoon(cid)
                                                                 : tag::defaultMoonForChar(cid));
    wheel->angle = wheel->delta = 0;
    if (tag::isGiantBossChar(cid)) {
        cur[7] = 0;
    }
    // 4E7E64 writes [0,1,2,9][display] to the live cursor after this call.
}

void __stdcall cycleLocalWheel(DWORD side, LocalMoonWheel* wheel, int direction) {
    if (!wheel || !isAuthorizedBossCssMode() || side > 1) {
        return reinterpret_cast<void(__stdcall*)(DWORD, LocalMoonWheel*, int)>(
            gameImage + 0x0E8070)(side, wheel, direction);
    }
    const unsigned step = direction > 0 ? 1u : (tag::kDisplayMoonCount - 1u);
    DWORD candidate = wheel->display;
    for (unsigned i = 0; i < tag::kDisplayMoonCount; ++i) {
        candidate = (candidate + step) % tag::kDisplayMoonCount;
        if (!validWheelChoice(side, candidate)) {
            continue;
        }
        if (candidate == wheel->display) {
            return; // G-Akiha has only Eclipse.
        }
        wheel->display = candidate;
        wheel->delta = direction > 0 ? 1.f : -1.f;
        wheel->angle += wheel->delta * 60.f;
        tagCssCursor(side)[6] = tag::displayIndexToRawMoon(candidate);
        gameImage[0x3D4848] = 1;
        return;
    }
}

int __stdcall confirmLocalWheel(DWORD side, LocalMoonWheel* wheel, DWORD buttons) {
    if (wheel && side < 2 && isAuthorizedBossCssMode()) {
        if (!validWheelChoice(side, wheel->display)) {
            wheel->phase = 0;
            wheel->display = 0;
            return -1;
        }
        auto* cur = tagCssCursor(side);
        cur[6] = tag::displayIndexToRawMoon(wheel->display);
        if (tag::isGiantBossChar(cur[5])) {
            cur[7] = 0;
        }
    }
    return reinterpret_cast<int(__stdcall*)(DWORD, LocalMoonWheel*, DWORD)>(gameImage + 0x0E8220)(
        side, wheel, buttons);
}

int __stdcall drawLocalWheels(void* cursor, void* part) {
    if (isAuthorizedBossCssMode()) {
        if (auto* base = *reinterpret_cast<BYTE**>(gameImage + 0x3D8C80)) {
            for (unsigned side = 0; side < 2; ++side) {
                auto* wheel = reinterpret_cast<LocalMoonWheel*>(base + side * 0x38);
                const DWORD* cur = tagCssCursor(side);
                if (wheel->phase && tag::isAllowedMoonForChar(cur[5], cur[6])) {
                    wheel->display = tag::moonDisplayIndex(cur[6]);
                }
                if (wheel->display >= tag::kDisplayMoonCount) {
                    wheel->display = 0;
                }
            }
        }
    }
    return reinterpret_cast<int(__stdcall*)(void*, void*)>(gameImage + 0x0E7090)(cursor, part);
}

// --- Cursor Repair, Palette & Selection Commit ---
void repairLocalCursors() noexcept {
    const auto* slots = tagCssCells();
    if (!slots || !isAuthorizedBossCssMode() || online().ownsNativeCss() ||
        expansion::cssOwned() || isTeamCssActive() || isTagActive()) {
        return;
    }
    for (unsigned side = 0; side < 2; ++side) {
        DWORD* cur = tagCssCursor(side);
        const DWORD cid = cur[5];
        const bool giant = tag::isGiantBossChar(cid);
        if (isRandomSlot(slots, cur) && cur[1] && !giant && tag::isAllowedMoonForChar(cid, 0)) {
            if (cur[6] >= tag::kMoonCount) {
                cur[6] = 0;
            }
            continue;
        }
        // VS also admits the three built-in duos that TAG excludes.
        const int cell = fighters::kVsIndex.find(cid);
        if (cell < 0) {
            cur[4] = side ? 14 : 12;
            cur[5] = side ? 11 : 0;
            cur[6] = cur[7] = 0;
            resetTagMoonWheel(side, true);
            continue;
        }
        cur[4] = static_cast<DWORD>(cell);
        if (!tag::isAllowedMoonForChar(cid, cur[6])) {
            cur[6] = tag::defaultMoonForChar(cid);
        }
        if (giant || cur[7] >= tag::kColorCount) {
            cur[7] = 0;
        }
    }
}

void __fastcall localStageCancel(int flag) {
    if (online().ownsNativeCss()) {
        return;
    }
    tagCssStageCancelHook(flag);
    repairLocalCursors();
}

int __stdcall localPaletteInput(DWORD side, DWORD direction, DWORD buttons) {
    if (side < 2 && isAuthorizedBossCssMode() && tag::isGiantBossChar(tagCssCursor(side)[5])) {
        tagCssCursor(side)[7] = 0;
        // A single legal color skips the palette picker, including mirror
        // collision resolution. Keep the native cancel result available.
        return (buttons & 2) && !(buttons & 1) ? -1 : 0xFF;
    }
    return reinterpret_cast<int(__stdcall*)(DWORD, DWORD, DWORD)>(gameImage + 0x0E49E0)(
        side, direction, buttons);
}

void __stdcall localPaletteDraw(DWORD side, DWORD active, void* part) {
    if (side < 2 && isAuthorizedBossCssMode() && tag::isGiantBossChar(tagCssCursor(side)[5])) {
        return;
    }
    reinterpret_cast<void(__stdcall*)(DWORD, DWORD, void*)>(gameImage + 0x0E4FE0)(side, active,
                                                                                  part);
}

void __fastcall commitLocalSelection(void* css) {
    if (online().ownsNativeCss() || giant_attack::copyCss()) {
        return;
    }
    if (isAuthorizedBossCssMode() && !isTeamCssActive() && !isTagActive()) {
        const auto* slots = tagCssCells();
        for (unsigned side = 0; side < 2; ++side) {
            auto* cur = tagCssCursor(side);
            const DWORD cid = cur[5];
            if (tag::isGiantBossChar(cid)) {
                cur[7] = 0;
            }
            if (isRandomSlot(slots, cur) && cur[6] >= tag::kMoonCount) {
                cur[6] = 0;
            }
            if (!tag::isAllowedMoonForChar(cid, cur[6])) {
                cur[6] = tag::defaultMoonForChar(cid);
            }
        }
    }
    survivalCssCommitHook(css);
    if (inBossRush()) {
        bindBossSelection();
    }
}

// --- Grid / Tile / Name & Giant Portrait Preview ---

int __fastcall localTile(DWORD cid) noexcept {
    if (online().ownsNativeCss() || expansion::cssOwned()) {
        return expui::grid::tables(gameImage).tile(cid);
    }
    if (cid == 27 && isAuthorizedBossCssMode()) {
        return 36;
    }
    return cid <= 100 ? reinterpret_cast<const int*>(gameImage + 0x1897E8)[cid] : -1;
}

int __fastcall localName(DWORD cid) noexcept {
    if (online().ownsNativeCss()) {
        return expui::grid::tables(gameImage).name(cid);
    }
    if (expansion::cssOwned()) {
        return expansion::cssName(cid);
    }
    if ((cid == 16 || cid == 27) && isAuthorizedBossCssMode()) {
        return cid == 16 ? 32 : 33;
    }
    return cid <= 100 ? reinterpret_cast<const int*>(gameImage + 0x189980)[cid] : -1;
}

int __fastcall localGridEntry(DWORD index) noexcept {
    if (online().ownsNativeCss()) {
        return online().nativeCssEntry(index);
    }
    if (expansion::cssOwned()) {
        return expansion::gridEntry(index);
    }
    if (index >= 63u) {
        return -1;
    }
    if (isAuthorizedBossCssMode()) {
        if (const auto* slots = tagCssCells()) {
            return slots[index].charId;
        }
    }
    return reinterpret_cast<const int*>(gameImage + 0x1895F0)[index];
}

// Each original MOV is replaced by a call. The saved register offsets refer
// to PUSHAD's EDI, EDX and EAX, respectively. Keep the live XMM animation state.
// The three giants ship without data/_csel projects. Keep the real portrait
// texture, leave the animation inactive, and retain the FF "ready" sentinel
// required by 4DFA90 to notice the next cursor change.
bool __fastcall staticGiantPreview(BYTE* record) noexcept {
    if (!record || !tag::isGiantBossChar(*reinterpret_cast<DWORD*>(record + 4)) ||
        !isAuthorizedBossCssMode()) {
        return false;
    }
    *reinterpret_cast<DWORD*>(record + 0x160) = 0;
    *reinterpret_cast<DWORD*>(record + 0x170) = 0xFF;
    return true;
}

DWORD previewProjectStart{}, previewProjectDone{}, nativePreviewDraw{};

void __fastcall refreshLocalPreview(DWORD side) {
    auto* art = *reinterpret_cast<BYTE**>(gameImage + 0x3B433C);
    if (art && side < 2 && staticGiantPreview(art + side * 0x1DC)) {
        return;
    }
    reinterpret_cast<void(__fastcall*)(DWORD)>(gameImage + 0x0E36C0)(side);
}

bool __fastcall drawGiantPreview(BYTE* preview, DWORD side) noexcept {
    if (!preview) {
        return false;
    }
    BYTE* record = preview - 0x160;
    if (!tag::isGiantBossChar(*reinterpret_cast<DWORD*>(record + 4)) ||
        !isAuthorizedBossCssMode()) {
        return false;
    }
    void* portrait = *reinterpret_cast<void**>(record + 0x1C4);
    if (!portrait) {
        return true;
    }
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagUiQuad(portrait, side ? 512 : 0, 320, 128, 128, 0, 0, 512, 512, 0xFFFFFFFFu, 0xBE);
    return true;
}

// --- Command List & Replay Display ---
// The host passes ECX/EDX plus three caller-cleaned stack arguments.
__declspec(noinline) int callNativeCommandList(const char* path, DWORD edxArg, DWORD a1, DWORD a2,
                                               DWORD a3) {
    const auto fn = gameImage + 0x0A6390;
    int result;
    __asm {
        push a3
        push a2
        push a1
        mov edx, edxArg
        mov ecx, path
        call fn
        add esp, 0Ch
        mov result, eax
    }
    return result;
}

int __stdcall loadLocalCommandListImpl(const char* path, DWORD edxArg, DWORD a1, DWORD a2,
                                       DWORD a3) {
    const DWORD cid = battleWord(0x1CB6B8);
    if (!path || !isAuthorizedBossPlayMode() || battleWord(0x1CB6BC) != tag::kEclipseRawMoon ||
        tag::isGiantBossChar(cid) || cid == 30) {
        return callNativeCommandList(path, edxArg, a1, a2, a3);
    }
    // Generated profiles inherit Crescent inputs. P_ARC's native 9 has the
    // same 34 input strings as 0. Keep RIES separate (no 624A/B/C on 9).
    // Substitute before the native pack lookup, also for stock JPN/ENG files.
    char alias[MAX_PATH]{};
    const size_t n = strnlen_s(path, sizeof(alias));
    if (n < 6 || n >= sizeof(alias) || _stricmp(path + n - 6, "_9.txt")) {
        return callNativeCommandList(path, edxArg, a1, a2, a3);
    }
    memcpy(alias, path, n);
    alias[n - 5] = '0';
    return callNativeCommandList(alias, edxArg, a1, a2, a3);
}

void __cdecl drawLocalScrollBar() {
    if (isAuthorizedBossPlayMode() && !battleWord(0x1CB694)) {
        // There is no native _cl_ries_9. Show the special inputs present in
        // ries_9_c.txt, without populating a fake row or invoking 4A5F83.
        if (battleWord(0x1CB6B8) == 30 && battleWord(0x1CB6BC) == tag::kEclipseRawMoon) {
            const int layer = static_cast<int>(battleWord(0x1CB6B0)) + 0x100;
            i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
            int y = 132;
            for (auto input :
                 {"236 + A / B / C", "623 + A / B / C", "214 + A / B / C", "41236 + C"}) {
                tagDrawGauge01Text(64, y, input, 16, 22, 13, 0xFFFFFFFFu, layer);
                y += 48;
            }
        }
        return;
    }
    reinterpret_cast<void(__cdecl*)()>(gameImage + 0x0A5F60)();
}

bool __cdecl drawEclipseHeader() noexcept {
    if (battleWord(0x1CB6BC) != tag::kEclipseRawMoon || !isAuthorizedBossPlayMode()) {
        return false;
    }
    // Even display slot 3 lies beyond sys_com00's 512x256 surface.
    const int layer = static_cast<int>(battleWord(0x1CB6B0)) + 0x100;
    i18n::ScopedSpriteState spriteState(gameImage, 2, 1);
    tagDrawGauge01Text(402, 64, "ECLIPSE STYLE", 14, 22, 12, 0xFFFFFFFFu, layer);
    tagUiQuad(*reinterpret_cast<void**>(gameImage + 0x1BC348), 560, 24, 64, 64, 144, 0, 48, 48,
              0xFFFFFFFFu, layer);
    return true;
}

DWORD commandHeaderOriginal{}, commandHeaderDone{};

// Native replay strings are consumed by the active Windows text bridge.
const char* giantReplayName(AppLang lang, DWORD cid) noexcept {
    static constexpr const char* names[][3] = {
        {"\x47\x8F\x48\x97\x74", "\x8D\x95\x47\x36\x36\x36",
         "\x83\x49\x83\x56\x83\x8A\x83\x58\x82\xCC\x8D\xBB"}, // jpn
        {"G-Akiha", "Black G666", "Dust of Osiris"},          // eng
        {"\x47\xC7\xEF\xD2\xB6", "\xBA\xDA\x47\x36\x36\x36",
         "\xB0\xC2\xCE\xF7\xC0\xEF\xCB\xB9\xD6\xAE\xC9\xB0"}, // zh
        {"\x47\x20\xBE\xC6\xC5\xB0\xC7\xCF", "\xBA\xED\xB7\xA2\x20\x47\x36\x36\x36",
         "\xBF\xC0\xBD\xC3\xB8\xAE\xBD\xBA\xC0\xC7\x20\xB8\xF0\xB7\xA1"}, // kor
        {"\x47\x2D\xC0\xEA\xE8\xF5\xE0", "\xD7\xB8\xF0\xED\xFB\xE9\x20\x47\x36\x36\x36",
         "\xCF\xF0\xE0\xF5\x20\xCE\xF1\xE8\xF0\xE8\xF1\xE0"}, // rus
        {"\x47\x2D\x41\x6B\x69\x68\x61", "\x47\x36\x36\x36\x20\x6E\x6F\x69\x72",
         "\x50\x6F\x75\x73\x73\x69\xE8\x72\x65\x20\x64\x27\x4F\x73\x69\x72\x69\x73"}, // fra
        {"\x47\x2D\x41\x6B\x69\x68\x61", "\x47\x36\x36\x36\x20\x6E\x65\x67\x72\x6F",
         "\x50\x6F\x6C\x76\x6F\x20\x64\x65\x20\x4F\x73\x69\x72\x69\x73"}, // spa
    };
    static_assert(std::size(names) == std::size(i18n::locales));
    const size_t langIdx =
        unsigned(lang) < std::size(names) ? size_t(lang) : size_t(AppLang::Eng);
    return names[langIdx][cid == 16 ? 0 : cid == 27 ? 1 : 2];
}

void* __fastcall localReplayName(void* dst, DWORD cid) {
    void* result =
        reinterpret_cast<void*(__fastcall*)(void*, DWORD)>(gameImage + 0x096A80)(dst, cid);
    // Native 497A40 appends [E] for raw 9. Only the three missing names need
    // replacements. Browsing never authorizes gameplay or private assets.
    if (tag::isGiantBossChar(cid) && battleWord(kVnCurrentScreen) == 26 && offlineBattleContext() &&
        (g_localBossOwner == LocalBossOwner::Replay || isTeamReplayOwned() ||
         g_tag.replay.browserOwned)) {
        mbaaStringAssign(result, giantReplayName(i18n::currentLang(), cid));
    }
    return result;
}

// --- Grid Application, Random Pick & Arcade Route Hooks ---
bool g_expandedGrid = false;

void applyLocalGrid(TagCssCell* slots, const int* layout) noexcept {
    // Icons and both cursors read the same Y. Only VS/Training needs all seven rows.
    static_assert(offsetof(TagCssCell, y) == 0x10);
    const bool sevenRows = layout == tag::kVsBossGrid;
    localCells = {};
    for (int i = 0; i < 63; ++i) {
        slots[i].charId = layout[i];
        localCells.add(layout[i], i);
        slots[i].y = sevenRows ? 30 + (i / 9) * 42 : 38 + (i / 9) * 45;
    }
    indexedCells = slots;
}

void __fastcall resetLocalSelection(int flag) {
    // 47F02B has switched to Story-OFF Arcade without rebuilding the grid.
    if (g_expandedGrid) {
        if (auto* slots = tagCssCells()) {
            const auto* stock = reinterpret_cast<const int*>(gameImage + 0x1895F0);
            applyLocalGrid(slots, stock);
            // The preserve flag keeps the human cursor, including its previous
            // index. Rebase it before 4E6800 searches the original 63 cells.
            for (unsigned side = 0; side < 2; ++side) {
                auto* cur = tagCssCursor(side);
                if (tag::isGiantBossChar(cur[5])) {
                    cur[5] = side ? 11 : 0;
                    cur[7] = 0;
                }
                if (cur[6] >= tag::kMoonCount) {
                    cur[6] = 0;
                }
                resetTagMoonWheel(side, true);
            }
        }
        g_expandedGrid = false;
        g_localBossOwner = LocalBossOwner::None;
    }
    indexedCells = nullptr;
    reinterpret_cast<void(__fastcall*)(int)>(gameImage + kCssRouteInitTarget)(flag);
}

void __stdcall filterCssGrid() {
    indexedCells = nullptr;
    if (online().ownsNativeCss() && online().onNativeCssGrid(tagCssCells())) {
        return;
    }
    if (expansion::applyGrid()) {
        return;
    }
    auto* slots = tagCssCells();
    if (!slots) {
        return;
    }
    g_expandedGrid = isAuthorizedBossCssMode();
    if (g_expandedGrid) {
        applyLocalGrid(slots, isTagActive() || isTeamCssActive() ? tag::kTagTeamBossGrid
                                                                 : tag::kVsBossGrid);
    } else if (isArcadeMode() && (g_storyEdition == 1 || g_storyEdition == 2)) {
        const int* layout = g_storyEdition == 1 ? kMbacGrid : kReactGrid;
        for (int i = 0; i < 63; ++i) {
            slots[i].charId = layout[i];
        }
    }
}

DWORD nextRandom() {
    if (g_rngState == 0) {
        g_rngState = GetTickCount() ^ GetCurrentProcessId() ^ 0x9E3779B9u;
    }
    g_rngState = g_rngState * 1664525u + 1013904223u;
    return g_rngState;
}

int __stdcall pickEditionRandomCid() {
    if (online().ownsNativeCss()) {
        return 99;
    }
    // Use high LCG bits so even-sized rosters do not alternate parity.
    const auto randomIndex = [](size_t count) noexcept -> size_t {
        return static_cast<size_t>((uint64_t(nextRandom()) * count) >> 32);
    };
    if (isAuthorizedBossCssMode()) {
        if (isTeamCssActive() || isTagCssActive()) {
            const auto& roster = fighters::kSoloRandomRoster;
            return static_cast<int>(roster[randomIndex(roster.size())]);
        }
        static_assert(survival::kPlayableRoster.size() == 31);
        return static_cast<int>(
            survival::kPlayableRoster[randomIndex(survival::kPlayableRoster.size())]);
    }
    if (!isArcadeMode() || (g_storyEdition != 1 && g_storyEdition != 2)) {
        return -1;
    }
    if (g_storyEdition == 1) {
        return kMbacRoster[randomIndex(_countof(kMbacRoster))];
    }
    return kReactRoster[randomIndex(_countof(kReactRoster))];
}

BOOL __stdcall shouldRollExRoute(int cid) {
    if (online().ownsNativeCss() || giant_attack::active() || special::active()) {
        return FALSE;
    }
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive()) {
        return FALSE;
    }
    if (isArcadeMode()) {
        if (g_storyEdition == boss_rush::edition) {
            return FALSE;
        }
        if (g_storyEdition == 1) {
            // MBAC Ver.B: only Neco-Arc Chaos (cid 25) has an Ex route (nechaosex -> DAMIEN / G_CHAOS).
            return (cid == 25) ? TRUE : FALSE;
        }
        if (g_storyEdition == 2) {
            // Re-ACT: strictly isolated — no Ex routes exist in Re-ACT.
            return FALSE;
        }
    }
    // AACC (g_storyEdition == 0) and non-Arcade modes preserve stock AACC Ex routes (NECO=20, RIES=30).
    return (cid == 20 || cid == 30) ? TRUE : FALSE;
}

int __cdecl tryArcadeIntrusion() {
    if (giant_attack::active() || special::active()) {
        return 0;
    }
    if (inBossRush()) {
        return requestBossIntrusion();
    }
    // Preserve the AACC-only challenger, including its native qualification.
    // AC's EX table and Re-ACT's Aoko finale are part of their own routes.
    if (g_vn.battle.active() || isSurvivalActive() || isTagActive() || isTeamActive() ||
        g_storyEdition != 0) {
        return 0;
    }
    return reinterpret_cast<int(__cdecl*)()>(gameImage + kArcadeIntrusionTarget)();
}

void __stdcall onPauseCharacterSelect() {
    resetPrebattle();
    if (isTeamBattleActive() && !isTeamReplayPlayback()) {
        teamBeginCssPhase();
    }
    giant_attack::pauseSelect();
    onSurvivalPauseCharaSelect();
    onTagPauseCharaSelect();
    if (inBossRush()) {
        resetBossRush();
        g_bossRush.beginSelection();
    }
    if (isArcadeMode()) {
        g_resetArcadeRouteOnNextSelect = true;
    }
    gameImage[kVnMenuInitFlag] = 1;
}

void __fastcall initCssArcadeState(int flag) {
    edition_ui::beginCssVisit();
    // Pause -> Character Select leaves [0x7D7110] set to the previous fighter,
    // causing 0x482EB1 to skip reloading *_table.txt when re-picking that fighter.
    // Reset only when entering CSS from the Pause Menu so Continue preserves stage.
    if (g_resetArcadeRouteOnNextSelect) {
        g_resetArcadeRouteOnNextSelect = false;
        if (isArcadeMode()) {
            reinterpret_cast<void(__fastcall*)(int)>(gameImage + kArcadeRouteStateReset)(-1);
        }
    }
    reinterpret_cast<void(__fastcall*)(int)>(gameImage + kCssRouteInitTarget)(flag);
    if (online().onNativeCssStart() || expansion::restoreCursor()) {
        return;
    }
    if (isTeamCssActive()) {
        configureTeamCss(false);
    } else {
        onTagCssEnter();
    }
    repairLocalCursors();
}

int __stdcall rollArcadeRouteTableIndex(int tableCount, DWORD sideOffset) {
    const int nativeRoll = reinterpret_cast<int(__cdecl*)()>(gameImage + kArcadeRouteRngTarget)();
    if (!isArcadeMode() || tableCount <= 1) {
        return nativeRoll;
    }
    // Preserve native RNG determinism during replay playback and netplay.
    if (!offlineBattleContext()) {
        return nativeRoll;
    }
    const unsigned side = (sideOffset == kArcadeRouteStride) ? 1u : 0u;
    const DWORD cid = arcadeFighter(side)[2];
    const DWORD isEx = arcadeRoute(side)[2] == 1 ? 1u : 0u;
    const uint32_t key =
        (static_cast<uint32_t>(g_storyEdition) << 16) | ((cid & 0xFFu) << 1) | isEx;

    uint32_t entropy = static_cast<uint32_t>(nativeRoll) ^ nextRandom();
    LARGE_INTEGER qpc{};
    if (QueryPerformanceCounter(&qpc)) {
        entropy ^= static_cast<uint32_t>(qpc.LowPart) ^
                   (static_cast<uint32_t>(qpc.HighPart) * 2654435761u);
    }
    entropy ^= entropy >> 16;
    entropy *= 0x85EBCA6Bu;
    entropy ^= entropy >> 13;
    entropy *= 0xC2B2AE35u;
    entropy ^= entropy >> 16;

    int pick = 0;
    auto& previous = g_lastArcadeTable.try_emplace(key, -1).first->second;
    if (previous >= 0 && previous < tableCount) {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount - 1));
        if (pick >= previous) {
            ++pick;
        }
    } else {
        pick = static_cast<int>(entropy % static_cast<uint32_t>(tableCount));
    }
    previous = pick;
    return pick;
}
} // namespace mbaacc
