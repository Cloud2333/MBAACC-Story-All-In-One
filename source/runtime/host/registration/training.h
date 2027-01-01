#pragma once
// Training Mode hook registration: 4 validated inline-jump observers/overrides,
// 6 TRAINING DISPLAY submenu hooks, and 13 battle sampling/collision/render calls.
#include <type_traits>
#include "../../modes/training/locale.h"
#include "../../modes/training/state.h"
#include "../../modes/training/config.h"
#include "../../modes/training/collision.h"
#include "../../modes/training/timeline.h"
#include "../../modes/training/sites.h"
#include "../../modes/training/render.h"
#include "../../modes/training/menu.h"
#include "../../modes/training/sample.h"

namespace training {

inline void install(BYTE* base, const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks) {
    using i18n::call;
    using i18n::jump;
    using i18n::pointer;
    using i18n::require;

    // Verify all inline jump sites against both stock and live image and register them.
    const auto addJump = [&](DWORD site, const auto& sigBytes, DWORD& retAddr,
                             void (*hookProc)(), const char* errMsg) {
        static_assert(std::is_array_v<std::remove_reference_t<decltype(sigBytes)>>);
        constexpr DWORD len = static_cast<DWORD>(sizeof(sigBytes));
        stock.match(site, len);
        require(std::memcmp(base + site, sigBytes, len) == 0, errMsg);
        retAddr = reinterpret_cast<DWORD>(base + site + len);
        hooks.push_back(jump(site, len, hookProc));
    };
    addJump(rva::kAttackDispPosSite, sig::kAttackDispPos, g_attackDispReturn, hookAttackDisplayPos,
            "Training attack display position signature mismatch");
    addJump(rva::kShieldObsSite, sig::kShieldObs, g_shieldObsReturn, hookShieldObserver,
            "Training shield observer signature mismatch");
    addJump(rva::kStrikeObsSite, sig::kStrikeObs, g_strikeObsReturn, hookStrikeObserver,
            "Training strike observer signature mismatch");
    addJump(rva::kThrowObsSite, sig::kThrowObs, g_throwObsReturn, hookThrowObserver,
            "Training throw observer signature mismatch");

    // TRAINING DISPLAY submenu integration (zero atlas/manifest edits).
    hooks.push_back(call(rva::kMenuInfoLoadSite, rva::kMenuInfoLoadTarget, hookLoadTrainingInfo));
    hooks.push_back(call(rva::kMenuAppendSite, rva::kMenuAppendTarget, hookAppendRows));
    hooks.push_back(pointer(rva::kMenuUpdateVt, hookUpdatePage, rva::kMenuUpdateTarget));
    hooks.push_back(pointer(rva::kMenuApplyVt, hookApplyPage, rva::kMenuApplyVtTarget));
    hooks.push_back(call(rva::kMenuDefaultSite, rva::kMenuDefaultTarget, hookDefaultRows));
    hooks.push_back(call(rva::kMenuDtorApplySite, rva::kMenuDtorApplyTarget, hookApplyPage));

    // Training battle sampling, suppression, collision observation, and rendering.
    hooks.push_back(call(rva::kTrainInitSite, rva::kTrainInitTarget, hookTrainInit));
    hooks.push_back(call(rva::kStockInputSite, rva::kStockInputTarget, hookStockInputDisplay));
    hooks.push_back(call(rva::kObjCollSite, rva::kObjCollTarget, hookObjCollision));
    hooks.push_back(call(rva::kContactResolveSite, rva::kContactResolveTarget, hookContactResolve));
    hooks.push_back(call(rva::kBattleStepSite, rva::kBattleStepTarget, hookBattleStep));
    hooks.push_back(call(rva::kQaExpandSite1, rva::kQaExpandTarget, hookQaExpand));
    hooks.push_back(call(rva::kQaExpandSite2, rva::kQaExpandTarget, hookQaExpand));
    hooks.push_back(call(rva::kFighterStepSite, rva::kFighterStepTarget, hookFighterStep));
    hooks.push_back(call(rva::kFighterCollSite, rva::kFighterCollTarget, hookFighterCollision));
    hooks.push_back(call(rva::kClashApplySite1, rva::kClashApplyTarget, hookApplyAttackClash));
    hooks.push_back(call(rva::kClashApplySite2, rva::kClashApplyTarget, hookApplyMutualClash));
    hooks.push_back(call(rva::kBattlePostSite, rva::kBattlePostTarget, hookBattlePost));
    hooks.push_back(call(rva::kBattleDrawSite, rva::kBattleDrawTarget, hookBattleDraw));
}

} // namespace training
