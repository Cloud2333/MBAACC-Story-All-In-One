#pragma once
// Native MENU_TAG OptionValueRow submenu construction, DirectInput label formatting, and live keybind capture.
#include "session.h"
#include "../../ui/menu_view.h"
#include <initializer_list>

inline namespace mbaacc {
// ---------------------------------------------------------------------------
// DirectInput Key & Custom Binding Labels
// ---------------------------------------------------------------------------

namespace tag_menu_detail {
struct DikNameEntry {
    uint8_t code;
    const char* name;
};

inline constexpr DikNameEntry kDikEntries[] = {
    {0x02, "1"},       {0x03, "2"},       {0x04, "3"},       {0x05, "4"},
    {0x06, "5"},       {0x07, "6"},       {0x08, "7"},       {0x09, "8"},
    {0x0A, "9"},       {0x0B, "0"},       {0x0C, "-"},       {0x0D, "="},
    {0x0E, "BKSP"},    {0x0F, "TAB"},     {0x10, "Q"},       {0x11, "W"},
    {0x12, "E"},       {0x13, "R"},       {0x14, "T"},       {0x15, "Y"},
    {0x16, "U"},       {0x17, "I"},       {0x18, "O"},       {0x19, "P"},
    {0x1A, "["},       {0x1B, "]"},       {0x1D, "L-CTRL"},  {0x1E, "A"},
    {0x1F, "S"},       {0x20, "D"},       {0x21, "F"},       {0x22, "G"},
    {0x23, "H"},       {0x24, "J"},       {0x25, "K"},       {0x26, "L"},
    {0x27, ";"},       {0x28, "'"},       {0x29, "`"},       {0x2A, "L-SHIFT"},
    {0x2B, "\\"},      {0x2C, "Z"},       {0x2D, "X"},       {0x2E, "C"},
    {0x2F, "V"},       {0x30, "B"},       {0x31, "N"},       {0x32, "M"},
    {0x33, ","},       {0x34, "."},       {0x35, "/"},       {0x36, "R-SHIFT"},
    {0x37, "NUM*"},    {0x38, "L-ALT"},   {0x39, "SPACE"},   {0x3B, "F1"},
    {0x3C, "F2"},      {0x3D, "F3"},      {0x3E, "F4"},      {0x3F, "F5"},
    {0x40, "F6"},      {0x41, "F7"},      {0x42, "F8"},      {0x43, "F9"},
    {0x44, "F10"},     {0x47, "NUM7"},    {0x48, "NUM8"},    {0x49, "NUM9"},
    {0x4A, "NUM-"},    {0x4B, "NUM4"},    {0x4C, "NUM5"},    {0x4D, "NUM6"},
    {0x4E, "NUM+"},    {0x4F, "NUM1"},    {0x50, "NUM2"},    {0x51, "NUM3"},
    {0x52, "NUM0"},    {0x53, "NUM."},    {0x9D, "R-CTRL"},  {0xB5, "NUM/"},
    {0xB8, "R-ALT"},   {0xC7, "HOME"},    {0xC9, "PGUP"},    {0xCF, "END"},
    {0xD1, "PGDN"},    {0xD2, "INS"},     {0xD3, "DEL"},
};

inline constexpr std::array<const char*, 256> kDikNames = [] {
    std::array<const char*, 256> table{};
    for (const auto& e : kDikEntries) {
        table[e.code] = e.name;
    }
    return table;
}();
} // namespace tag_menu_detail

const char* tagDikDisplayName(uint32_t dik, char buf[24]) noexcept {
    if (dik < tag_menu_detail::kDikNames.size() && tag_menu_detail::kDikNames[dik]) {
        return tag_menu_detail::kDikNames[dik];
    }
    sprintf_s(buf, 24, "KEY %02X", dik & 0xFFu);
    return buf;
}

// DBGFNT02 indexes bytes, so non-ASCII words need a sprite even in Japanese.
// Keep only an English fallback and the variable button number in a live row.
// The shared draw/measure resolver chooses the word from the current snapshot.
const char* tagCustomBindLabel(const tag::TagBinding& b, char buf[24]) noexcept {
    if (b.kind == tag::TagBindKind::CustomKey) {
        return tagDikDisplayName(b.dikCode, buf);
    }
    if (b.kind == tag::TagBindKind::CustomPad) {
        sprintf_s(buf, 24,
                  "\x1e"
                  "PAD B%d",
                  b.padButton + 1);
        return buf;
    }
    return "\x1e"
           "CUSTOM";
}

const char* tagBindWord(AppLang lang, bool pad) noexcept {
    static constexpr const char* words[][2] = {{"カスタム", "パッド"},
                                               {"CUSTOM", "PAD"},
                                               {"自定义", "手柄"},
                                               {"사용자 지정", "패드"},
                                               {"СВОЯ", "ГЕЙМПАД"},
                                               {"Perso", "Manette"},
                                               {"Pers.", "Mando"}};
    static_assert(std::size(words) == std::size(i18n::locales));
    const auto idx = static_cast<size_t>(lang);
    return words[idx < std::size(words) ? idx : 1u][pad ? 1 : 0]; // UTF-8, rasterized with the locale's GDI face
}

// ---------------------------------------------------------------------------
// Native OptionValueRow Widget Helpers
// ---------------------------------------------------------------------------

void* createTagOptionRow(const char* label, const char* action, uint32_t initialIdx,
                         DWORD valueOffsetX = 0x160) {
    void* row = mbaaNew(0x64);
    if (!row) {
        return nullptr;
    }
    reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(gameImage + 0x035100)(
        row, label, action, 0);
    auto* bytes = static_cast<BYTE*>(row);
    const DWORD zero = 0, one = 1;
    const DWORD vt = reinterpret_cast<DWORD>(gameImage + 0x1835B4);
    memcpy(bytes + 0x58, &zero, 4);
    memcpy(bytes + 0x5C, &zero, 4);
    memcpy(bytes + 0x60, &zero, 4);
    memcpy(bytes + 0x0C, &one, 4);
    memcpy(bytes + 0x04, &one, 4);
    memcpy(bytes + 0x50, &initialIdx, 4);
    memcpy(bytes + 0x54, &valueOffsetX, 4);
    memcpy(bytes + 0x00, &vt, 4);
    return row;
}

void appendTagOptionChoice(void* row, const char* display, const char* key, int intVal) {
    if (!row) {
        return;
    }
    void* val = mbaaNew(0x34);
    if (!val) {
        return;
    }
    reinterpret_cast<void*(__thiscall*)(void*, const char*, const char*, int)>(
        gameImage + 0x034DB0)(val, display, key, intVal);
    reinterpret_cast<void(__thiscall*)(void*, void*)>(gameImage + 0x034FA0)(row, val);
}

void setTagOptionChoiceDisplay(void* row, int idx, const char* display) {
    if (!row) {
        return;
    }
    reinterpret_cast<void(__thiscall*)(void*, int, const char*)>(gameImage + 0x034FE0)(row, idx,
                                                                                       display);
}

void populateTagKeyRow(void* row, const tag::TagBinding& bind) {
    static constexpr struct {
        const char* display;
        const char* key;
    } kPresets[] = {
        {"B+C", "BC"},  {"C+D", "CD"},     {"D+E", "DE"},     {"22D", "22D"},
        {kTagTokQa, "QA"}, {kTagTokFn1, "FN1"}, {kTagTokFn2, "FN2"},
    };
    static_assert(std::size(kPresets) == tag::kPresetBindCount);
    for (int i = 0; i < static_cast<int>(std::size(kPresets)); ++i) {
        appendTagOptionChoice(row, kPresets[i].display, kPresets[i].key, i);
    }
    char customBuf[24]{};
    appendTagOptionChoice(row, tagCustomBindLabel(bind, customBuf), "CUSTOM",
                          static_cast<int>(tag::kPresetBindCount));
}

// ---------------------------------------------------------------------------
// MENU_TAG Page Construction
// ---------------------------------------------------------------------------

void appendTagSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent) {
    const auto s = i18n::current();
    if (!parent || !s || !s->catalog) {
        return;
    }
    ensureTagConfigLoaded();
    g_tag.clearMenuPointers();
    auto* page = createSubmenu(menuRoot, parent, kTagMenuPage);
    if (!page) {
        return;
    }
    pushMenuItem(parent + 0x40,
                 createMenuPageLink(ui::display(s->lang, ui::MENU_TAGId), kTagMenuPage));
    g_tag.menuPage = page;
    addMenuAllowed(page, kTagStartAction);
    void* itemsVec = page + 0x40;

    const auto disp = [&](unsigned id) {
        return ui::display(s->lang, id);
    };
    struct ChoiceSpec {
        const char* display;
        const char* key;
        int value;
    };
    auto addRow = [&](TagRuntimeState::MenuRow rowId, const char* label, const char* action,
                      uint32_t initialIdx, std::initializer_list<ChoiceSpec> choices) {
        void* row = createTagOptionRow(label, action, initialIdx);
        for (const auto& c : choices) {
            appendTagOptionChoice(row, c.display, c.key, c.value);
        }
        if (row) {
            pushMenuItem(itemsVec, row);
        }
        g_tag.menuRows[rowId] = row;
        g_tag.lastRowIdx[rowId] = initialIdx;
    };

    const auto& cfg = g_tag.session.config;
    const uint32_t matchupIdx = static_cast<uint32_t>(cfg.matchup);
    // Keep matchup hint in info_top only (avoid info_bottom's +30px double-line gap at 0x11EC52).
    addRow(TagRuntimeState::RowMatchup, disp(ui::TAG_MATCHUPId), tagMatchupHintKey(matchupIdx),
           matchupIdx,
           {{disp(ui::TAG_MATCHUP_CPUId), "M0", 0},
            {disp(ui::TAG_MATCHUP_2PId), "M1", 1},
            {disp(ui::TAG_MATCHUP_CVCId), "M2", 2}});

    // Native Options match rules (using stock trilingual tokens: 051 TIMER, 050 WIN COUNT(VS), 038 DIFFICULTY, 044 DAMAGE).
    addRow(TagRuntimeState::RowTimerSpeed, disp(51), kTagTimerSpeedAction, cfg.timerSpeed,
           {{disp(52), "INF", 0},
            {disp(207), "SLOW", 1},
            {disp(179), "NORMAL", 2},
            {disp(170), "FAST", 3},
            {disp(171), "FASTEST", 4}});

    addRow(TagRuntimeState::RowWinCount, disp(50), kTagWinCountAction, cfg.winCount - 1u,
           {{"1", "1", 1}, {"2", "2", 2}, {"3", "3", 3}});

    addRow(TagRuntimeState::RowDifficulty, disp(38), kTagDifficultyAction, cfg.cpuDifficulty,
           {{disp(39), "D0", 0},
            {disp(40), "D1", 1},
            {disp(41), "D2", 2},
            {disp(42), "D3", 3},
            {disp(43), "D4", 4}});

    addRow(TagRuntimeState::RowDamageLevel, disp(44), kTagDamageLevelAction, cfg.damageLevel,
           {{disp(45), "G0", 0},
            {disp(46), "G1", 1},
            {disp(179), "G2", 2},
            {disp(47), "G3", 3},
            {disp(48), "G4", 4}});

    addRow(TagRuntimeState::RowSuddenDeath, disp(ui::TAG_SUDDEN_DEATHId), kTagSuddenDeathAction,
           cfg.suddenDeath ? 1u : 0u, {{kTagTokOff, "OFF", 0}, {kTagTokOn, "ON", 1}});

    for (size_t port = 0; port < 2; ++port) {
        const auto& bind = (port == 0) ? cfg.p1Bind : cfg.p2Bind;
        const auto rowId = static_cast<TagRuntimeState::MenuRow>(TagRuntimeState::RowP1Key + port);
        const uint32_t optIdx = bind.menuOptionIndex();
        void* row = createTagOptionRow(disp(port == 0 ? ui::TAG_P1_KEYId : ui::TAG_P2_KEYId),
                                       port == 0 ? kTagP1KeyAction : kTagP2KeyAction, optIdx);
        populateTagKeyRow(row, bind);
        if (row) {
            pushMenuItem(itemsVec, row);
        }
        g_tag.menuRows[rowId] = row;
        g_tag.lastRowIdx[rowId] = optIdx;
        g_tag.lastSyncedBind[port] = bind;
    }

    if (void* sep = mbaaNew(0x50)) {
        reinterpret_cast<void(__thiscall*)(void*, const char*, const char*, int)>(
            gameImage + 0x035100)(sep, "", "", 0);
        auto* sepBytes = static_cast<BYTE*>(sep);
        const DWORD zero = 0, two = 2;
        const DWORD sepVt = reinterpret_cast<DWORD>(gameImage + 0x184820);
        memcpy(sepBytes + 0x0C, &zero, 4);
        memcpy(sepBytes + 0x04, &two, 4);
        memcpy(sepBytes, &sepVt, 4);
        pushMenuItem(itemsVec, sep);
    }

    addStorySubmenuItem(itemsVec, disp(ui::TAG_STARTId), kTagStartAction);
    addMenuAllowed(page, "VS_REPLAY");
    addStorySubmenuItem(itemsVec, disp(35), "VS_REPLAY");
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
}

// ---------------------------------------------------------------------------
// Live Key/Gamepad Capture & Option Sync
// ---------------------------------------------------------------------------

inline BYTE* tagActiveMenuManager() noexcept {
    if (!g_tag.menuPage || !storyCtxGlobalAddr) {
        return nullptr;
    }
    auto* mgr = *reinterpret_cast<BYTE* const*>(storyCtxGlobalAddr);
    return expui::activePage(mgr) == g_tag.menuPage ? mgr : nullptr;
}

bool isTagMenuPageActive() noexcept {
    return tagActiveMenuManager() != nullptr;
}

inline bool isKeyDisallowedForTagCapture(uint32_t dik) noexcept {
    return dik == 0x1C || dik == 0x9C || dik == 0xDB || dik == 0xDC || dik == 0xB7 || dik == 0xC5;
}

inline void syncTagBindRowDisplay(void* row, int port, const tag::TagBinding& bind) noexcept {
    char buf[24]{};
    setTagOptionChoiceDisplay(row, static_cast<int>(tag::kPresetBindCount),
                              tagCustomBindLabel(bind, buf));
    const uint32_t optIdx = bind.menuOptionIndex();
    mbaa::ref<uint32_t>(row, 0x50) = optIdx;
    g_tag.lastRowIdx[TagRuntimeState::RowP1Key + static_cast<size_t>(port)] = optIdx;
    g_tag.lastSyncedBind[port] = bind;
}

inline void cancelTagMenuCapture(void* row, int port, bool restoreRow) noexcept {
    if (restoreRow && row && (port == 0 || port == 1)) {
        const tag::TagBinding& bind =
            (port == 0) ? g_tag.session.config.p1Bind : g_tag.session.config.p2Bind;
        syncTagBindRowDisplay(row, port, bind);
    }
    g_tag.capturingPort = -1;
    g_tag.captureWaitRelease = false;
}

// Called inside tickMenuWithVn BEFORE stock MainMenu tick: handles active live key/pad capture cleanly.
bool tickTagMenuCapturePre() noexcept {
    if (g_tag.capturingPort < 0) {
        return false;
    }
    const int port = g_tag.capturingPort;
    if (port > 1) {
        cancelTagMenuCapture(nullptr, -1, false);
        return false;
    }
    BYTE* mgr = tagActiveMenuManager();
    if (!mgr || mbaa::load<DWORD>(gameImage, kVnCurrentScreen) != 25u) {
        cancelTagMenuCapture(nullptr, port, false);
        return false;
    }

    void* row = g_tag.menuRows[TagRuntimeState::RowP1Key + static_cast<size_t>(port)];
    if (!row || row != expui::activeRow(g_tag.menuPage)) {
        cancelTagMenuCapture(row, port, true);
        return false;
    }
    // A vanished row leaves this frame entirely to the native menu.
    if (!mbaa::input::MenuDevices(gameImage).poll(i18n::hostAddress)) {
        cancelTagMenuCapture(row, port, true);
        return false;
    }
    const BYTE* dikBuf = gameImage + mbaa::rva::input::kKeys;
    tag::TagBinding& bind = (port == 0) ? g_tag.session.config.p1Bind : g_tag.session.config.p2Bind;

    if (dikBuf[0x01] & 0x80u) {
        // ESC always cancels capture (even while waiting for release) and restores previous binding cleanly.
        cancelTagMenuCapture(row, port, true);
    } else if (g_tag.captureWaitRelease) {
        bool anyHeld = false;
        for (int k = 1; k < 256 && !anyHeld; ++k) {
            anyHeld = (dikBuf[k] & 0x80u) != 0;
        }
        for (unsigned j = 0; j < 16 && !anyHeld; ++j) {
            anyHeld = mbaa::input::buttons(gameImage, j) != 0;
        }
        if (!anyHeld) {
            g_tag.captureWaitRelease = false;
        }
    } else {
        bool captured = false;
        for (uint32_t k = 2; k < 256; ++k) {
            if (!isKeyDisallowedForTagCapture(k) && (dikBuf[k] & 0x80u)) {
                bind = {tag::TagBindKind::CustomKey, k, -1};
                captured = true;
                break;
            }
        }
        for (unsigned j = 0; j < 16 && !captured; ++j) {
            if (const auto mask = mbaa::input::buttons(gameImage, j)) {
                bind = {tag::TagBindKind::CustomPad, 0u, mbaa::input::firstBit(mask)};
                captured = true;
            }
        }
        if (captured) {
            syncTagBindRowDisplay(row, port, bind);
            saveTagConfigNow();
            g_tag.capturingPort = -1;
            gameImage[0x3D4847] = 1;
        }
    }

    // Verified at 0x4858B5: vt[5] (+0x14) is MainMenuManager::UpdateAndDraw(void).
    void** vt = mbaa::load<void**>(mgr);
    reinterpret_cast<void(__thiscall*)(void*)>(vt[5])(mgr);
    return true;
}

// Called inside tickMenuWithVn AFTER stock MainMenu tick: sync OptionValueRow changes & Confirm-to-capture.
void tickTagMenuSyncPost(void* curRow) noexcept {
    // Confirm always belongs to the first port with an active device.
    const int keyPort = (curRow == g_tag.menuRows[TagRuntimeState::RowP1Key])   ? 0
                        : (curRow == g_tag.menuRows[TagRuntimeState::RowP2Key]) ? 1
                                                                                : -1;
    if (keyPort >= 0) {
        if (const BYTE* input = mbaa::load<const BYTE*>(gameImage, mbaa::rva::input::kManager)) {
            const auto readButtons =
                reinterpret_cast<void(__thiscall*)(const BYTE*, DWORD*, DWORD*)>(gameImage +
                                                                                 0x076890);
            const BYTE* p1Port = input + 0x518;
            DWORD edges = 0, held = 0;
            readButtons(p1Port, &edges, &held);
            if (!edges && !held && !((p1Port[0x22] & 0x80u) && (p1Port[0x22] & 0x0Fu))) {
                readButtons(input + 0x544, &edges, &held);
            }
            if ((edges & 3u) == 1u) {
                const size_t rowId = TagRuntimeState::RowP1Key + static_cast<size_t>(keyPort);
                void* row = g_tag.menuRows[rowId];
                setTagOptionChoiceDisplay(row, static_cast<int>(tag::kPresetBindCount),
                                          ui::display(i18n::currentLang(), ui::TAG_PRESS_KEYId));
                mbaa::ref<uint32_t>(row, 0x50) = tag::kPresetBindCount;
                g_tag.lastRowIdx[rowId] = tag::kPresetBindCount;
                g_tag.capturingPort = keyPort;
                g_tag.captureWaitRelease = true;
                gameImage[0x3D4847] = 1;
                return;
            }
        }
    }

    // 2. Sync Left/Right OptionValueRow changes and persist to tag_config.json.
    auto readRow = [](void* row) noexcept -> uint32_t {
        return *reinterpret_cast<const uint32_t*>(static_cast<const BYTE*>(row) + 0x50);
    };
    bool changed = false;
    auto& cfg = g_tag.session.config;
    auto syncRow = [&](TagRuntimeState::MenuRow rowId, auto&& onChange) {
        void* row = g_tag.menuRows[rowId];
        if (!row) {
            return;
        }
        const uint32_t idx = readRow(row);
        if (idx == g_tag.lastRowIdx[rowId]) {
            return;
        }
        g_tag.lastRowIdx[rowId] = idx;
        onChange(row, idx);
        changed = true;
    };

    syncRow(TagRuntimeState::RowMatchup, [&](void* row, uint32_t idx) {
        cfg.matchup = static_cast<tag::Matchup>(idx);
        mbaaStringAssign(static_cast<BYTE*>(row) + 0x38, tagMatchupHintKey(idx));
    });
    syncRow(TagRuntimeState::RowSuddenDeath, [&](void*, uint32_t idx) {
        cfg.suddenDeath = (idx != 0u);
    });
    syncRow(TagRuntimeState::RowTimerSpeed, [&](void*, uint32_t idx) {
        cfg.timerSpeed = idx;
    });
    syncRow(TagRuntimeState::RowWinCount, [&](void*, uint32_t idx) {
        cfg.winCount = idx + 1u;
    });
    syncRow(TagRuntimeState::RowDifficulty, [&](void*, uint32_t idx) {
        cfg.cpuDifficulty = idx;
    });
    syncRow(TagRuntimeState::RowDamageLevel, [&](void*, uint32_t idx) {
        cfg.damageLevel = idx;
    });

    for (int port = 0; port < 2; ++port) {
        const size_t rowId = TagRuntimeState::RowP1Key + static_cast<size_t>(port);
        void* row = g_tag.menuRows[rowId];
        if (!row) {
            continue;
        }
        tag::TagBinding& bind = (port == 0) ? cfg.p1Bind : cfg.p2Bind;
        if (!(bind == g_tag.lastSyncedBind[port])) {
            // Reflect external updates (e.g. online lobby cycleTagBinding while menu was parked).
            syncTagBindRowDisplay(row, port, bind);
            continue;
        }
        const uint32_t idx = readRow(row);
        if (idx == g_tag.lastRowIdx[rowId]) {
            continue;
        }
        g_tag.lastRowIdx[rowId] = idx;
        if (idx < tag::kPresetBindCount) {
            const bool wasCustom = bind.isCustom();
            bind = {static_cast<tag::TagBindKind>(idx), 0u, -1};
            g_tag.lastSyncedBind[port] = bind;
            if (wasCustom) {
                char buf[24]{};
                setTagOptionChoiceDisplay(row, static_cast<int>(tag::kPresetBindCount),
                                          tagCustomBindLabel(bind, buf));
            }
            changed = true;
        }
        // Choice 7 (CUSTOM) does not trap on Left/Right browse; pressing Confirm starts live capture.
    }

    if (changed) {
        gameImage[0x3D4848] = 1;
        saveTagConfigNow();
    }
}
} // namespace mbaacc
