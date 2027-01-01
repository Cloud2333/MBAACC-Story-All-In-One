#pragma once
// The existing Options lifecycle owns save/rollback and the two DEFAULT paths.
// No separate hook at a site already claimed by i18n::optionsHooks.
#include "options.h"

namespace system_voice {
inline void install(const i18n::StockImage& stock, std::vector<i18n::Hook>& hooks,
                    unsigned firstLabel = 354) {
    i18n::require(firstLabel >= i18n::kFirstExtensionLabelId &&
                      firstLabel < i18n::menuTokens.size() - std::size(builtinIds),
                  "System voice token range");
    labelBase = firstLabel;
    layoutHooks(stock, hooks);
    hooks.push_back(i18n::call(0x074EFC, 0x121110, loadNormalSe));
    hooks.push_back(i18n::call(0x120EC4, 0x120B80, unloadNormalSe));
}
} // namespace system_voice
