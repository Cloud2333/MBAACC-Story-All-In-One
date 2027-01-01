#pragma once
// Special/Expansion hook registration: validates stock CSS, menu, win-quote,
// and special-playback signatures, installs system-voice/BGM/giant-attack/
// special sub-hooks, and appends core battle/selection/menu call hooks.
#include "music.h"
#include "../x86/world.h"
#include "../../modes/arcade/openings.h"
#include "../special_adapter.h"
#include "../online_adapter.h"

inline namespace mbaacc {
namespace expansion {
void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using i18n::call;
    const auto pristine = stock.mapped.data();

    // --- Stock instruction and relocated-operand validation ---
    static constexpr struct {
        DWORD rva, size;
    } kMatches[] = {
        {0x084D1B, 9},  // state update before updateInfo
        {0x08524E, 7},  // +78 = 3 on confirmation
        {0x084E93, 8},  // Draw reads +BC before drawing the page
        {0x0858CF, 16}, // +78 == 4 dispatches after Draw
        {0x0E43D5, 19},
        {0x0E4606, 17},
        {0x07EC17, 7},
        {0x07EC60, 17}, // init pulse gates 07E7B0
        {0x082440, 32}, // same-screen fast return
        {0x082536, 2},
        {0x0E6800, 13}, // per-visit player/cursor reset
        {0x082544, 12},
        {0x0E44C4, 16},
        {0x0E45AF, 16},
        {0x07F6C8, 7},  // grid completion -> state 1
        {0x07F744, 10}, // Random, not the last loaded stage
        {0x08268C, 15}, // state 1 -> native carousel and mask
        {0x07FFF9, 7},  // FF -> state 4 after Run
        {0x08010D, 17},
    };
    for (const auto& m : kMatches) {
        stock.match(m.rva, m.size);
    }
    static constexpr struct {
        DWORD rva, target;
    } kOperands[] = {
        {0x0858E1, mbaa::rva::menu::kManager},
        {0x0858F1, mbaa::rva::menu::kManager},
        {0x0E4602, 0x3B433C},
        {0x08B482, mbaa::rva::css::kSelector}, // static CCharaSelect
        {0x08245B, 0x3E9C4C},
        {0x07E939, 0x3B450C},
        {0x07E943, 0x3B4528},
        {0x07EC22, 0x41E928},
        {0x080446, mbaa::rva::css::kGridReady},
        {0x07F740, mbaa::rva::css::kStageClock}, // online stage clock
        {0x0E252C, 0x41E940},
        {0x0E28D4, 0x41E944},
        {0x080109, 0x41E928}, // state 6 exit curtain
        {0x0E587A, mbaa::rva::css::kGridFrame},
        {0x0E0BB7, 0x3D8CF4},
        {0x0E1BB4, 0x41E93C},
        {0x0E58B3, 0x3D8CB4},
        {0x0E32F6, 0x3D8C78},
        {0x0E1F06, 0x3D8C94},
        {0x0E202C, 0x3D8C90},
        {0x0E2022, 0x3D8C9C},
    };
    for (const auto& op : kOperands) {
        stock.operand(op.rva, op.target);
    }
    i18n::require(quotes::native::validate(base), "Special playback signatures");
    i18n::require(grid::validate(pristine) && grid::validate(base) && skin::validate(pristine) &&
                      skin::validate(base),
                  "Special selection and menu signatures");

    // --- Subsystem installers ---
    static_assert(ui::VOICE_DEFAULTId == ui::SYSTEM_VOICEId + 1 &&
                  ui::VOICE_MBAC_NECOId ==
                      ui::SYSTEM_VOICEId + std::size(system_voice::builtinIds));
    system_voice::install(stock, hooks, ui::SYSTEM_VOICEId);
    bgm::install(base, stock, hooks);
    giant_attack::install(base, hooks); // includes both G666 shadow sites
    i18n::require(special::install(base), "Special playback signatures");
    hooks.insert(hooks.end(), special::privateHooks.begin(), special::privateHooks.end());

    // --- Battle, CSS, win-demo, and menu/skin call hooks ---
    hooks.push_back(call(0x07A8B6, 0x0CB3D0, battleTick));
    hooks.push_back(call(0x07A739, 0x08A3D0, customInputGate));
    hooks.push_back(call(0x08B4B1, 0x07A5E0, customBattleScene));
    hooks.push_back(call(grid::confirmCall, grid::confirmTarget, confirm));
    hooks.push_back(call(grid::updateCall, grid::updateTarget, updateSelection));
    hooks.push_back(call(0x091F96, 0x08A560, updateWinDemo));
    hooks.push_back(call(mbaa::rva::sites::kGridStep, 0x080300, onlineGridStep));
    hooks.push_back(call(mbaa::rva::sites::kStageStep, 0x0E29E0, onlineStageStep));
    hooks.push_back(call(0x08B486, 0x07EC60, tickSelection));
    hooks.push_back(call(0x07EAD1, 0x0E3BF0, initPreview));
    hooks.push_back(call(0x08247C, 0x0E3EF0, finishPreview));
    skin::submitQuad = base + skin::trimTarget;
    for (auto site : skin::trimCalls) {
        hooks.push_back(call(site, skin::trimTarget, skin::submitBrackets));
    }
    hooks.push_back(call(0x084D10, 0x035BC0, moveMenu));
    hooks.push_back(call(0x084D24, 0x11EAA0, updateInfo));
    hooks.push_back(call(0x084EF6, 0x128EA0, drawPage));
    hooks.push_back(call(mbaa::rva::sites::kQuotesTransition, mbaa::rva::d3d::kDrawQuad,
                         quotes::drawTransition));
}
} // namespace expansion
} // namespace mbaacc
