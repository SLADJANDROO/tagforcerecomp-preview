#pragma once
#include "effect_context.h"

namespace duel_eng::entry_stub {
// Only the second argument changes. contextCall also preserves arguments
// 4 through 7, which may be live at the shared step's entry.
template <uint32_t StepOffset, uint32_t RequestCode>
void withSecondArgumentCode(SwapCtx &x) {
    x.ret(contextCall(x, StepOffset, x.arg(0), RequestCode, x.arg(2), x.arg(3)));
}
} // namespace duel_eng::entry_stub
