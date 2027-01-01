#pragma once
// Thin i18n patch-batch installation aliases over core/hooks.h.
#include "api.h"

namespace i18n {
using mbaa::StockImage;
using mbaa::Write;
using mbaa::validateBatch;

inline bool commitBatch(const std::vector<Write>& writes) {
    return mbaa::commitBatch(image, writes, report);
}
} // namespace i18n
