#pragma once
#include "effect_context.h"

namespace duel_eng::entry_stub {
// Copy all eight arguments before editing them. Inserting a mode can
// otherwise overwrite an argument still needed later in the same call.
struct Arguments {
    uint32_t values[8];

    explicit Arguments(const SwapCtx &x)
        : values{x.arg(0), x.arg(1), x.arg(2), x.arg(3),
                 x.arg(4), x.arg(5), x.arg(6), x.arg(7)} {}

    void forwardTo(SwapCtx &x, uint32_t stepOffset) const {
        x.ret(x.callLocal(stepOffset, values[0], values[1], values[2], values[3],
                          values[4], values[5], values[6], values[7]));
    }
};

template <uint32_t StepOffset, uint32_t RequestCode>
void withSecondArgumentCode(SwapCtx &x) {
    Arguments args(x);
    args.values[1] = RequestCode;
    args.forwardTo(x, StepOffset);
}
} // namespace duel_eng::entry_stub
