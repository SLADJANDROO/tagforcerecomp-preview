#pragma once
#include "native_call.h"

namespace duel_eng::step {
// The callee is already module-relative. The EU return site is an absolute
// address from the reference build. Relocate it exactly once, inside callAt.
inline uint32_t callWithReturnSite(SwapCtx &x, uint32_t calleeOffset, uint32_t euReturnSite) {
    next_callbacks::callAt(x, calleeOffset, offsetOf(euReturnSite));
    return x.c->r[2];
}

constexpr uint32_t playerRecordOffset(uint32_t player) {
    return (player & 1u) * kPlayerRecordStride;
}

inline uint32_t playerRecordAddress(SwapCtx &x, uint32_t player) {
    return x.moved(kDuelPlayerRecords, kModuleBase) + playerRecordOffset(player);
}

// Only the paths that expose the original multiply may change HI/LO.
// Computing an address alone must leave the previous product intact.
inline void writeRecordProduct(SwapCtx &x, uint32_t player) {
    x.c->hi = 0;
    x.c->lo = playerRecordOffset(player);
}
} // namespace duel_eng::step
