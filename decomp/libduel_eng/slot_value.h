#pragma once
#include "duel_data.h"

namespace duel_eng {
// Some callers expose both parts in scratch registers. Keep the upper
// eight bits in their final positions so those callers need no extra shifts.
struct SlotValueParts {
    uint32_t lowBit;
    uint32_t shiftedUpperBits;

    uint32_t combined() const { return shiftedUpperBits | lowBit; }
};

inline SlotValueParts readSlotValueParts(SwapCtx &ctx, uint32_t slotAddress) {
    // Preserve the two guest reads, including their widths and order.
    const uint32_t lowBit = (ctx.at<uint8_t>(slotAddress + 1) >> 5) & 1;
    const uint32_t upperBits = (ctx.at<uint16_t>(slotAddress + 2) >> 6) & 0xFF;
    return {lowBit, upperBits << 1};
}
} // namespace duel_eng
