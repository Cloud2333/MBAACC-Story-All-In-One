#pragma once
// Main-menu graph extension (Story/Extra/Special/Online submenus) and action dispatch hooks.
#include "../modes/heroine12/host.h"
#include "../modes/vn/preview.h"
#include "../modes/drama/host.h"
#include "menu_items.h"
#include "../i18n/lifecycle.h"

inline namespace mbaacc {
namespace expansion {
// --- Expansion Submenu Builders ---
constexpr char extraPage[] = "MENU_EXTRA", specialPage[] = "MENU_SPECIAL",
               listPage[] = "SPECIAL_LIST";
constexpr char playAction[] = "SPECIAL_PLAY", gridAction[] = "SPECIAL_GRID";
constexpr size_t prevRow = expui::visible, nextRow = prevRow + 1, backRow = nextRow + 1;
constexpr unsigned specialIds[] = {ui::SPECIAL_SCENARIOId, ui::SPECIAL_CGId, ui::SPECIAL_MOVIESId,
    ui::SPECIAL_ARTId, ui::SPECIAL_MUSICId, ui::SPECIAL_WIN_QUOTESId};
static_assert(std::size(specialIds) == std::size(special::entries));

struct OnlineBuilder {
    decltype(&createSubmenu) submenu = createSubmenu;
    decltype(&createMenuPageLink) link = createMenuPageLink;
    decltype(&createTagOptionRow) option = createTagOptionRow;
    decltype(&appendTagOptionChoice) choice = appendTagOptionChoice;
    decltype(&pushMenuItem) push = pushMenuItem;
};

BYTE** findMenuRowByToken(BYTE** rows, BYTE** end, int tokenId) noexcept {
    return std::find_if(rows, end, [tokenId](BYTE* row) {
        return row && i18n::menuTokenId(i18n::stringData(row + 0x20)) == tokenId;
    });
}

void layoutOnlineRoot(BYTE** first, BYTE** end, size_t network) noexcept {
    // The builder appends exactly one link. Move just that pointer, preserving
    // all stock items (including the separator and the network action).
    // 084893 applies the native 24px step afterwards. With the 18px
    // separator the last row starts at 80 + 10*24 + 18 = 338.
    if (!first || end <= first || network >= size_t(end - first)) {
        return;
    }
    std::rotate(first + network, end - 1, end);
}

void appendOnline(void* pages, void* root, BYTE* parent, AppLang lang) {
    const auto rows = i18n::field<BYTE**>(parent, 0x40);
    const auto end = i18n::field<BYTE**>(parent, 0x44);
    if (!rows || end <= rows) {
        return;
    }
    const auto stock = findMenuRowByToken(rows, end, 29);
    if (stock == end) {
        return;
    }
    const size_t priorCount = size_t(end - rows);
    const size_t index = size_t(stock - rows);
    OnlineBuilder builder;
    if (custom_online::ui::appendPages(builder, pages, root, parent,
                                       ui::display(lang, ui::MENU_CUSTOM_ONLINEId))) {
        auto* first = i18n::field<BYTE**>(parent, 0x40);
        auto* nextEnd = i18n::field<BYTE**>(parent, 0x44);
        if (first && nextEnd > first && size_t(nextEnd - first) > priorCount) {
            layoutOnlineRoot(first, nextEnd, index);
        }
    }
}

void appendPages(void* pages, void* root, BYTE* parent) {
    const auto lang = i18n::currentLang();
    if (auto* extra = createSubmenu(root, parent, extraPage)) {
        appendSurvivalSubmenuPage(pages, root, extra);
        appendTagSubmenuPage(pages, root, extra);
        appendTeamSubmenuPage(pages, root, extra);
        giant_attack::appendPage(pages, root, extra, ui::MENU_GIANT_ATTACKId,
                                 ui::GIANT_ATTACK_STARTId, ui::GIANT_ATTACK_RANKINGId);
        appendSubmenuReturn(extra);
        pushMenuItem(pages, extra);
    }
    auto* page = createSubmenu(root, parent, specialPage);
    if (!page) {
        return;
    }
    auto* list = createSubmenu(root, page, listPage);
    if (list) {
        for (size_t i = 0; i < std::size(specialIds); ++i) {
            const auto name = special::entries[i].name;
            addMenuAllowed(page, name);
            addStorySubmenuItem(page + 0x40, ui::display(lang, specialIds[i]), name);
        }
        // Type 3 supplies native drawing and navigation. moveMenu consumes
        // A/B before the widget can reselect this page or pop to its parent.
        for (const auto token : expui::skin::tokens) {
            pushMenuItem(list + 0x40, createMenuPageLink(token, listPage));
        }
        for (const auto label : {"<", ">"}) {
            pushMenuItem(list + 0x40, createMenuPageLink(label, listPage));
        }
        addMenuAllowed(list, playAction);
        addMenuAllowed(list, gridAction);
        appendSubmenuReturn(list, false);
        pushMenuItem(pages, list);
    }
    appendSubmenuReturn(page);
    pushMenuItem(pages, page);
    auto* rows = i18n::field<BYTE**>(parent, 0x40);
    auto* end = i18n::field<BYTE**>(parent, 0x44);
    if (rows && end > rows) {
        const auto option = findMenuRowByToken(rows, end, 27);
        const size_t insertAt = option != end ? size_t(option - rows) + 1 : size_t(end - rows);
        if (auto* link = createMenuPageLink(ui::display(lang, ui::MENU_SPECIALId), specialPage)) {
            pushMenuItem(parent + 0x40, link);
            layoutOnlineRoot(i18n::field<BYTE**>(parent, 0x40), i18n::field<BYTE**>(parent, 0x44),
                             insertAt);
        }
    }
}
}

// --- Story Submenu & Menu Action Dispatch ---

void __stdcall pushExpansionButtons(void* items) {
    const auto s = i18n::current();
    if (!s || !s->catalog) {
        return;
    }
    pushMenuItem(items,
                 createMenuPageLink(ui::display(s->lang, ui::MENU_EXTRAId), expansion::extraPage));
}

void __stdcall appendStorySubmenuPage(void* pagesVec, void* menuRoot) {
    if (!pagesVec) {
        return;
    }
    const auto s = i18n::current();
    void** pages = i18n::field<void**>(pagesVec, 0);
    void** pagesEnd = i18n::field<void**>(pagesVec, 4);
    if (!pages || pagesEnd <= pages || !pages[0] || !s || !s->catalog) {
        return;
    }
    auto* root = static_cast<BYTE*>(pages[0]);
    auto* page = createSubmenu(menuRoot, root, "MENU_STORY");
    if (!page) {
        return;
    }

    addMenuAllowed(page, "ARCADE_REACT");
    addMenuAllowed(page, "ARCADE_MBAC");
    addMenuAllowed(page, "ARCADE_MODE");

    void* itemsVec = page + 0x40;
    if (hasAsset(s, "common/vn/nodes.json") && hasLocalized(s, "vn/story.json")) {
        addMenuAllowed(page, kVnAction);
        addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::STORY_MELTYId), kVnAction);
    }
    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::STORY_REACTId), "ARCADE_REACT");
    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::STORY_MBACId), "ARCADE_MBAC");
    if (bossAvailable(s)) {
        addMenuAllowed(page, boss_rush::action);
        addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::ARCADE_BOSS_RUSHId),
                            boss_rush::action);
    }
    addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::STORY_AACCId), "ARCADE_MODE");

    BYTE* albumPage = nullptr;
    if (hasLocalized(s, "drama/library.json")) {
        albumPage = createSubmenu(menuRoot, page, kDramaMenuPage);
        if (albumPage) {
            pushMenuItem(itemsVec, createMenuPageLink(ui::display(s->lang, ui::STORY_DRAMAId),
                                                      kDramaMenuPage));
        }
    }
    if (hasLocalized(s, "heroine12/manifest.json")) {
        addMenuAllowed(page, kHeroine12Action);
        addStorySubmenuItem(itemsVec, ui::display(s->lang, ui::STORY_HEROINE12Id),
                            kHeroine12Action);
    }
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
    if (albumPage) {
        appendDramaMenu(pagesVec, menuRoot, albumPage);
    }
    expansion::appendPages(pagesVec, menuRoot, root);
    expansion::appendOnline(pagesVec, menuRoot, root, s->lang);
}

int __stdcall handleStoryDispatchAction() {
    const BYTE* ctx = *reinterpret_cast<const BYTE* const*>(storyCtxGlobalAddr);
    if (!ctx) {
        return 0;
    }
    const BYTE* s = ctx + 0x1C;
    const DWORD len = *reinterpret_cast<const DWORD*>(s + 0x10);
    const DWORD cap = *reinterpret_cast<const DWORD*>(s + 0x14);
    const char* text =
        cap >= 0x10 ? *reinterpret_cast<const char* const*>(s) : reinterpret_cast<const char*>(s);
    if (!text) {
        return 0;
    }
    const std::string_view action(text, len);
    if (const int result = expansion::dispatch(action)) {
        return result;
    }
    vsSelected = false;
    g_localBossOwner = LocalBossOwner::None;
    if (isTeamMenuPageActive()) {
        const bool replay = action == "VS_REPLAY";
        if (replay || action == "TEAM_START") {
            beginTeamFromMenu(arcadePlayerSide(), replay);
            return 2;
        }
    }
    if (isTeamActive() || isTeamReplayOwned()) {
        abortTeamSession(false);
    }
    if (action == "TAG_START") {
        setStoryEdition(0);
        beginTagBattleCss(arcadePlayerSide());
        return 2;
    }
    if (action == "VS_REPLAY" && isTagMenuPageActive()) {
        setStoryEdition(0);
        beginTagReplayBrowser(arcadePlayerSide());
        return 2;
    }
    abortTagSession();
    if (action == "SURVIVAL_START") {
        setStoryEdition(0);
        beginSurvivalCss(arcadePlayerSide());
        return 1;
    }
    if (action == "SURVIVAL_RANKING") {
        setStoryEdition(0);
        beginSurvivalRanking();
        return 2;
    }
    abortSurvivalSession();
    for (size_t i = 0; i < _countof(kDramaChapters); ++i) {
        if (action != kDramaChapters[i].action) {
            continue;
        }
        setStoryEdition(0);
        g_drama.waitForRelease = true;
        g_drama.requested = static_cast<int>(i);
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (action == kHeroine12Action) {
        setStoryEdition(0);
        g_heroine12.resetInput();
        g_heroine12.openRequested = true;
        g_heroine12.waitForRelease = true;
        g_heroine12.active.store(true, std::memory_order_release);
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (action == kVnAction) {
        setStoryEdition(0);
        g_vn.resetInput();
        g_vn.waitForPadRelease = true;
        g_vn.openRequested = true;
        g_vn.menuPaused = true;
        // The caller disposes its menu context; let its normal initialization run on return.
        gameImage[kVnMenuInitFlag] = 1;
        return 2;
    }
    if (action == "ARCADE_MODE") {
        setStoryEdition(0);
        return 1;
    }
    if (action == "ARCADE_MBAC") {
        setStoryEdition(1);
        return 1;
    }
    if (action == boss_rush::action) {
        setStoryEdition(boss_rush::edition);
        beginBossSelection();
        return 1;
    }
    if (action == "ARCADE_REACT") {
        setStoryEdition(2);
        return 1;
    }
    // Reset edition whenever entering a non-Arcade mode (VS, Training, Network, Replay, etc.)
    // so g_storyEdition never leaks into non-Story screens.
    struct NonArcadeMode {
        std::string_view name;
        LocalBossOwner owner;
        bool vs;
    };
    static constexpr NonArcadeMode kNonArcadeModes[] = {
        {"VS_PLAYER", LocalBossOwner::Player, true},
        {"VS_CPU", LocalBossOwner::Cpu, true},
        {"VS_CvC", LocalBossOwner::CpuPair, true},
        {"VS_CvC_Auto", LocalBossOwner::None, true},
        {"VS_TEAM", LocalBossOwner::None, true},
        {"VS_REPLAY", LocalBossOwner::Replay, false},
        {"TRAINING_MODE", LocalBossOwner::Training, false},
        {"TRAINING", LocalBossOwner::Training, false},
        {"NETWORK_MODE", LocalBossOwner::None, true},
        {"REPLAY", LocalBossOwner::Replay, false},
        {"TIME_ATTACK", LocalBossOwner::None, false},
        {"SCORE_ATTACK", LocalBossOwner::None, false},
        {"SURVIVAL", LocalBossOwner::None, false},
    };
    for (const auto& m : kNonArcadeModes) {
        if (action == m.name) {
            setStoryEdition(0);
            g_localBossOwner = m.owner;
            vsSelected = m.vs;
            break;
        }
    }
    return 0;
}

void __stdcall launchStoryArcade(DWORD side) {
    const auto launch = reinterpret_cast<void(__stdcall*)(DWORD)>(gameImage + kArcadeMenuLaunch);
    auto* settings = *reinterpret_cast<BYTE**>(gameImage + 0x1BB170);
    const bool survival = isSurvivalActive();
    const bool giant = giant_attack::cssActive();
    const bool needStoryOn = (g_storyEdition == boss_rush::edition) || survival || giant;
    if (giant) {
        giant_attack::setSide(side);
    }
    if (survival) {
        setSurvivalCssSide(side);
    }
    if (!needStoryOn || !settings) {
        launch(side);
        return;
    }
    // Boss Rush and Survival CSS need the story-capable 1P arcade state even when Story is off.
    auto& storyOff = *reinterpret_cast<DWORD*>(settings + 0x14C);
    const auto previous = storyOff;
    storyOff = 0;
    launch(side);
    storyOff = previous;
}
} // namespace mbaacc
