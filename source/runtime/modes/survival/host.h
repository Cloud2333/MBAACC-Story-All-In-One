#pragma once
// Shared two-action (Start + Ranking) submenu builder and Survival Mode umbrella include.
#include "ranking.h"

inline namespace mbaacc {
inline void appendTwoActionSubmenu(void* pagesVec, void* menuRoot, BYTE* parent,
                                   const char* pageName, unsigned pageLabelId,
                                   const char* startAction, unsigned startLabelId,
                                   const char* rankAction, unsigned rankLabelId) {
    const auto s = i18n::current();
    if (!parent || !s || !s->catalog) {
        return;
    }
    auto* page = createSubmenu(menuRoot, parent, pageName);
    if (!page) {
        return;
    }
    addMenuAllowed(page, startAction);
    addMenuAllowed(page, rankAction);
    void* itemsVec = page + 0x40;
    addStorySubmenuItem(itemsVec, ui::display(s->lang, startLabelId), startAction);
    addStorySubmenuItem(itemsVec, ui::display(s->lang, rankLabelId), rankAction);
    appendSubmenuReturn(page);
    pushMenuItem(pagesVec, page);
    pushMenuItem(parent + 0x40, createMenuPageLink(ui::display(s->lang, pageLabelId), pageName));
}

void appendSurvivalSubmenuPage(void* pagesVec, void* menuRoot, BYTE* parent) {
    appendTwoActionSubmenu(pagesVec, menuRoot, parent, kSurvivalMenuPage, ui::MENU_SURVIVALId,
                           kSurvivalStartAction, ui::SURVIVAL_STARTId, kSurvivalRankingAction,
                           ui::SURVIVAL_RANKINGId);
}
} // namespace mbaacc
