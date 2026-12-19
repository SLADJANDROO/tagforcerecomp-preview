/* EU notification batch boundaries. Request submission is not action completion. */
#include "effect_context.h"

namespace {
using namespace duel_eng;
constexpr const char *MODULE = "libduel_eng";
constexpr uint32_t kBlock = 0x10CFB4, kDepth = 0x10CFA8, kEpoch = 0x10CFAC;
constexpr uint32_t kPending = 0x10CFB0, kScheduler = 0x10D064;
constexpr uint32_t kDeferredEnabled = 0x111C7C, kCurrentSide = 0x111C60, kSideModes = 0x10C088;
constexpr uint32_t kDeferredCommand = 0xEFA80, kPacketQueue = 0xCD700;
constexpr uint32_t kSetMode = 0xD7F84, kSetPlayerMode = 0xD7FD0;
constexpr uint32_t kModeBits = 0x110444, kPlayerModeBits = 0x10E608;
constexpr uint32_t kBatchCommand = 10, kModeChangeCommand = 9, kPlayerModeChangeCommand = 0x22;

enum class Boundary : uint16_t { Close = 0, Open = 1, NestedOpen = 2 };

/* The local block gate precedes deferred routing in all three boundaries.
 * Only ordinary open clears pending state, and only on a zero-depth entry. */
template<Boundary Kind> void batchBoundary(SwapCtx &x) {
    GuestStack frame(x, 32);
    if (x.at<uint32_t>(x.addr(kBlock))) return;
    if (x.at<uint32_t>(x.addr(kDeferredEnabled)) &&
        x.at<uint32_t>(x.addr(kSideModes) + 4u*x.at<uint32_t>(x.addr(kCurrentSide))) == 2) {
        const uint32_t payload = frame.addr()+30;
        x.at<uint16_t>(payload) = static_cast<uint16_t>(Kind);
        if (Kind == Boundary::Open) x.ret(1);
        contextCall(x, kDeferredCommand, kBatchCommand, 0xFFFFFFFFu, payload, 2);
        return;
    }
    auto &depth = x.at<uint32_t>(x.addr(kDepth));
    if (Kind == Boundary::Close) {
        --depth; // an unmatched close wraps, just as in the original
        return;
    }
    const bool startsBatch = depth == 0;
    ++depth;
    if (!startsBatch)
        return;

    // NestedOpen starts an epoch at depth zero but preserves pending work.
    if (Kind == Boundary::Open) {
        x.at<uint32_t>(x.addr(kPending)) = 0;
        x.at<uint32_t>(x.addr(kScheduler)) = 0;
    }
    ++x.at<uint32_t>(x.addr(kEpoch));
}
SwapReg reg_OpenNativeNotificationBatch({"libduel_eng.OpenNativeNotificationBatch", MODULE,
    0xC08C4, batchBoundary<Boundary::Open>});
SwapReg reg_OpenNestedNotificationBatch({"libduel_eng.OpenNestedNotificationBatch", MODULE,
    0xC0974, batchBoundary<Boundary::NestedOpen>});
SwapReg reg_CloseNativeNotificationBatch({"libduel_eng.CloseNativeNotificationBatch", MODULE,
    0xC0A10, batchBoundary<Boundary::Close>});

/* Compare the full requested value against the current single bit. Even
 * a non-Boolean request must pass through the native setter on mismatch. */
void swap_PublishDuelModeChange(SwapCtx &x) {
    const uint32_t bit = x.arg(0), value = x.arg(1);
    GuestStack frame(x, 16);
    if (((x.at<uint32_t>(x.addr(kModeBits)) >> (bit&31u)) & 1u) == value) return;
    contextCall(x, kSetMode, bit, value, x.arg(2), x.arg(3));
    contextCall(x, kPacketQueue, kModeChangeCommand, uint16_t(bit), uint16_t(value), 0);
}
SwapReg reg_PublishDuelModeChange({"libduel_eng.PublishDuelModeChange", MODULE,
    0xC0A94, swap_PublishDuelModeChange});

/* Storage uses the masked side, but the outgoing packet uses nonzero
 * original side for the owner flag. The fourth setter argument is stride. */
void swap_PublishPlayerModeChange(SwapCtx &x) {
    const uint32_t side = x.arg(0), bit = x.arg(1), value = x.arg(2);
    const uint32_t stride = (side&1u)*kPlayerRecordStride;
    GuestStack frame(x, 16);
    if (((x.at<uint32_t>(x.addr(kPlayerModeBits)+stride) >> (bit&31u)) & 1u) == value) return;
    contextCall(x, kSetPlayerMode, side, bit, value, stride);
    const uint32_t command = kPlayerModeChangeCommand | (side ? 0x8000u : 0u);
    x.ret(command);
    contextCall(x, kPacketQueue, command, uint16_t(bit), uint16_t(value), 0);
}
SwapReg reg_PublishPlayerModeChange({"libduel_eng.PublishPlayerModeChange", MODULE,
    0xC0AF4, swap_PublishPlayerModeChange});
} // namespace
