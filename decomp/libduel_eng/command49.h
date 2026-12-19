#pragma once
#include "effect_context.h"

namespace duel_eng::command49 {
// The publisher consumes two payload words. Arguments 4..7 pass through.
inline void publish(SwapCtx &x, uint32_t selector, uint32_t firstWord, uint32_t secondWord) {
    constexpr uint32_t publisher = offsetOf(0x09F62D88);
    constexpr uint32_t command = 49;
    x.ret(contextCall(x, publisher, command, selector, firstWord, secondWord));
}

// Selectors 6 and 9 expose the two pieces separately at the call boundary.
inline void publishHalves(SwapCtx &x, uint32_t selector, uint32_t upperHalf) {
    const uint32_t lowerBits = x.arg(1) & 0xFFFFu;
    const uint32_t upperBits = upperHalf << 16;
    x.c->r[2] = upperBits;
    x.c->r[3] = lowerBits;
    publish(x, selector, x.arg(0), upperBits | lowerBits);
}

// Selector 10 has two entry points. Only bits 20..23 differ between them.
// Unlike selectors 6 and 9, the lower bits are in r2 at the jump.
inline void publishSelector10(SwapCtx &x, uint32_t secondNibble) {
    const uint32_t lowerBits = x.arg(1) & 0xFFFFu;
    const uint32_t upperBits = ((x.arg(2) & 0xFu) << 16) |
                               ((secondNibble & 0xFu) << 20) |
                               ((x.arg(3) & 0xFFu) << 24);
    x.c->r[2] = lowerBits;
    x.c->r[3] = upperBits;
    publish(x, 10, x.arg(0), upperBits | lowerBits);
}
} // namespace duel_eng::command49
