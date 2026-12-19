/* Shared native packet and context adapters. Preserve residual register values. */
#pragma once
#include "effect_context.h"
namespace duel_eng {
namespace native_adapter {
constexpr uint32_t kEnqueue = 0xCD700, kOwnerFlag = 0x8000;
constexpr uint32_t kAppendCoordinate = 0xA2D1C, kPersistCoordinate = 0xA2EAC;

inline uint32_t commandFor(uint32_t command, uint32_t owner) {
    return command | (owner ? kOwnerFlag : 0);
}

inline uint32_t pairBytes(uint32_t low, uint32_t high) {
    return (low & 0xFFu) | ((high & 0xFFu) << 8);
}

inline void enqueue(SwapCtx &x, uint32_t command, uint32_t first, uint32_t second,
                    uint32_t third, uint32_t nativeR2) {
    x.ret(nativeR2);
    x.ret(contextCall(x, kEnqueue, command, first, second, third));
}

// All three selection entries report success when the mode skips selection.
// Mode zero here means any nonzero mode, not a match against zero.
inline void selectFieldForMode(SwapCtx &x, uint32_t requiredMode) {
    constexpr uint32_t selectField = 0xA4330;
    GuestStack frame(x, 16);
    const uint32_t mode = x.at<uint16_t>(x.arg(0) + 12);
    if (mode == 0 || (requiredMode != 0 && mode != requiredMode)) {
        x.ret(1);
        return;
    }
    x.ret(mode);
    x.ret(contextCall(x, selectField, x.arg(0), x.arg(1), x.arg(2), x.arg(3)));
}

template<bool Reset>
inline void payloadCoordinate(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t context = x.arg(0);
    if (Reset) {
        x.at<uint8_t>(context + 6) = 0; // coordinate count
        x.at<uint8_t>(context + 7) = 0; // scalar count
    }
    const uint32_t packed = x.at<uint8_t>(context + 21);
    const uint32_t owner = (packed >> 1) & 1u;
    const uint32_t coordinate = (packed >> 2) & 15u;
    x.ret(packed << 26);
    contextCall(x, Reset ? kPersistCoordinate : kAppendCoordinate, context, owner, coordinate, x.arg(3));
    x.ret(1);
}
} // namespace native_adapter
} // namespace duel_eng
