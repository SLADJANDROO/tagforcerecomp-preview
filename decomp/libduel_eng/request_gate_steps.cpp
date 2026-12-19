/* EU mid-size request gates: record or enqueue a request, or accept a placement
 * against the request globals. See docs/tf1effects/REQUEST_GATE_STEPS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t StartStep = offsetOf(0x09E80034);
constexpr uint32_t PlacementQuery = offsetOf(0x09F4E708);
constexpr uint32_t PlacementStep = offsetOf(0x09F5153C);
constexpr uint32_t EnqueuePacket = offsetOf(0x09F38F00);
constexpr uint32_t OwnerZone = offsetOf(0x09F4AAF8);
constexpr uint32_t ContextOwner = offsetOf(0x09EB4C80);
constexpr uint32_t DrainStep = offsetOf(0x09EB4368);
constexpr uint32_t Revalidate = offsetOf(0x09EB4778);
} // namespace fn
namespace site {
constexpr uint32_t Start = 0x09E9C79C, StartTen = 0x09E9C808, PlacementQuery = 0x09E9F2EC, Placement = 0x09E9E8F4;
constexpr uint32_t Enqueue = 0x09E9DC3C, TurnQuery = 0x09EABD38, OwnerZone = 0x09EABDA4;
constexpr uint32_t Drain = 0x09EB453C, Revalidate = 0x09EB9AC8, ContextOwner = 0x09E8738C;
} // namespace site

/* Request globals; their meaning is not settled, so they are named by address. */
constexpr uint32_t kStartKindTable = 0x09F77888;          /* one word per index; 1 selects the start step */
constexpr uint32_t kRequestKind = 0x09F7D4C0, kRequestWord4F0 = 0x09F7D4F0;
constexpr uint32_t kRequestWord4CC = 0x09F7D4CC, kRequestWord4C8 = 0x09F7D4C8, kRequestWord4D8 = 0x09F7D4D8;
constexpr uint32_t kLastPlayerA = 0x09F77DA0, kLastSlotA = 0x09F77DBC, kEnqueueGate = 0x09F77DB8;
constexpr uint32_t kRequestWord49C = 0x09F7D49C, kRequestWord4A0 = 0x09F7D4A0;
constexpr uint32_t kTurnWord494 = 0x09F7D494, kLastSlotB = 0x09F7D498;
constexpr uint32_t kStartTable = 1, kKindEight = 8, kKindTen = 10;
constexpr uint32_t kFieldSlots = 5, kSelectionLimit = 11, kRequestAccepted = 2048;
constexpr uint32_t kEnqueueCommand = 0x1B, kEnqueueFlag = 0x8000, kLow16 = 0xFFFF;

uint32_t &word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
bool belowFive(uint32_t sum) { return static_cast<int32_t>(sum) < static_cast<int32_t>(kFieldSlots); }

/** Index (argument 0) whose table word is 1 runs the start step; otherwise the
 * request globals receive (kind, argument 2, 0, 0, index). */
void startOrRecord(SwapCtx &x, uint32_t kind, uint32_t startSite) {
    CallbackFrame<0> frame(x);
    const uint32_t index = x.arg(0);
    const uint32_t entry = word(x, kStartKindTable + index * 4);
    x.c->r[7] = entry;
    x.c->r[3] = kStartTable;
    if (entry == kStartTable) {
        step::callWithReturnSite(x, fn::StartStep, startSite);
        return;
    }
    x.c->r[5] = kind;
    x.c->r[3] = next_callbacks::upperAddress(x, offsetOf(kRequestKind));
    word(x, kRequestKind) = kind;
    word(x, kRequestWord4F0) = x.arg(2);
    word(x, kRequestWord4CC) = 0;
    word(x, kRequestWord4C8) = 0;
    word(x, kRequestWord4D8) = index;
}
void recordKindEight(SwapCtx &x) { startOrRecord(x, kKindEight, site::Start); }
void recordKindTen(SwapCtx &x) { startOrRecord(x, kKindTen, site::StartTen); }

/** Marks the request globals, then (gate word nonzero) enqueues command 0x1B,
 * with bit 15 set when argument 0 is nonzero, and the low half of argument 1. */
void enqueueFlaggedCommand(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[6] = 1;
    word(x, kRequestWord49C) = 1;
    word(x, kRequestWord4A0) = 0;
    const uint32_t gate = word(x, kEnqueueGate);
    x.c->r[3] = gate;
    if (!gate) return;
    const uint32_t code = (x.arg(0) ? kEnqueueFlag : 0) | kEnqueueCommand;
    x.c->r[2] = code;
    x.c->r[4] = code & kLow16;
    x.c->r[5] = x.arg(1) & kLow16;
    x.c->r[6] = 1;
    x.c->r[7] = 1;
    step::callWithReturnSite(x, fn::EnqueuePacket, site::Enqueue);
}
/** Not the last player recorded: placement step for (last player word,
 * request halfword, argument 0, slot) with slot (arguments 1 + 2) below five. */
void requestCheckAgainstLastPlayer(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0);
    const uint32_t last = word(x, kLastPlayerA);
    x.c->r[3] = player;
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kLastPlayerA));
    x.c->r[4] = last;
    if (player == last) {
        x.ret(0);
        return;
    }
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[7] = sum;
    x.c->r[1] = belowFive(sum);
    if (!belowFive(sum)) {
        x.ret(0);
        return;
    }
    x.c->r[5] = word(x, kLastSlotA);
    x.c->r[6] = player;
    x.c->r[8] = 1;
    x.ret(step::callWithReturnSite(x, fn::PlacementStep, site::Placement) ? kRequestAccepted : 0);
}
/** Slot (arguments 1 + 2) below five and the placement query for (last player,
 * argument 0, slot) nonzero: accepted unless argument 0 is the last player and
 * the slot is the last slot. */
void requestPlacementUnlessLast(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    const uint32_t player = x.arg(0);
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[16] = sum;
    x.c->r[1] = belowFive(sum);
    x.c->r[17] = player;
    if (!belowFive(sum)) {
        x.ret(0);
        return;
    }
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kLastPlayerA));
    x.c->r[4] = word(x, kLastPlayerA);
    x.c->r[5] = player;
    x.c->r[6] = sum;
    if (!step::callWithReturnSite(x, fn::PlacementQuery, site::PlacementQuery)) {
        x.ret(0);
        return;
    }
    const uint32_t last = word(x, kLastPlayerA);
    if (player != last) {
        x.ret(kRequestAccepted);
        return;
    }
    const uint32_t slot = word(x, kLastSlotA);
    x.ret(slot == sum ? 0 : kRequestAccepted);
}
/** Turn player: slot (arguments 1 + 2) below five, argument 0 is the turn
 * player, the query for (turn player, turn player, slot) is nonzero and the
 * slot differs from the last one: accepted. */
void turnPlayerPlacementUnlessLast(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[16] = sum;
    x.c->r[1] = belowFive(sum);
    if (!belowFive(sum)) {
        x.ret(0);
        return;
    }
    const uint32_t turn = word(x, kDuelTurnPlayer);
    x.c->r[2] = turn;
    if (x.arg(0) != turn) {
        x.ret(0);
        return;
    }
    x.c->r[5] = x.arg(0);
    x.c->r[6] = sum;
    if (!step::callWithReturnSite(x, fn::PlacementQuery, site::TurnQuery)) {
        x.ret(0);
        return;
    }
    const uint32_t last = word(x, kLastSlotB);
    x.ret(last == sum ? 0 : kRequestAccepted);
}
/** Selection check: argument 1 + argument 2 below 11 (signed) and argument 0
 * equal to the turn player xor a second word; then the zone resolver decides. */
void turnPlayerXorSelectionAccepted(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[5] = sum;
    const bool inRange = static_cast<int32_t>(sum) < static_cast<int32_t>(kSelectionLimit);
    x.c->r[1] = inRange;
    if (!inRange) {
        x.ret(0);
        return;
    }
    const uint32_t turn = word(x, kDuelTurnPlayer), other = word(x, kTurnWord494);
    x.c->r[3] = turn;
    x.c->r[2] = turn ^ other;
    if (x.arg(0) != (turn ^ other)) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::OwnerZone, site::OwnerZone) ? kRequestAccepted : 0);
}
/** While word 4CC is set: runs the drain step; clears the word when word 4C8 is
 * zero. Returns 1 whenever the word was set, else 0. */
void drainWhilePending(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t pending = word(x, kRequestWord4CC);
    x.c->r[2] = pending;
    if (!pending) {
        x.ret(0);
        return;
    }
    step::callWithReturnSite(x, fn::DrainStep, site::Drain);
    if (!word(x, kRequestWord4C8)) word(x, kRequestWord4CC) = 0;
    x.ret(1);
}
/** Halfword at +8 of the table (argument 0), element argument 1, holds bit
 * (argument 2): 0; otherwise the revalidation step decides. */
void bitClearThenRevalidate(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t bits = x.at<uint16_t>(x.arg(0) + x.arg(1) * 2 + 8);
    const uint32_t mask = 1u << (x.arg(2) & 31);
    x.c->r[3] = bits;
    x.c->r[2] = bits & mask;
    if (bits & mask) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::Revalidate, site::Revalidate));
}
/** A reference's player bit (byte 2 bit 0) and index (bits 1..5): the context
 * owner query for the opposite player is at least the slot's linked word
 * (unsigned). */
struct ReferenceByte2 { uint8_t unknown00[2]; uint8_t playerAndIndex; };
void ownerQueryAtLeastLink(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint8_t byte = x.at<ReferenceByte2>(x.arg(0)).playerAndIndex;
    const uint32_t player = byte & 1, index = (byte >> 1) & 0x1F;
    const uint32_t offset = player * kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = offset;
    x.c->r[7] = player;
    x.c->r[6] = offset;
    const uint32_t linkBase = x.moved(kFieldCardSlots, kModuleBase) + kSlotLink + offset;
    x.c->r[3] = linkBase;
    const uint32_t link = linkBase + index * kFieldCardSlotStride;
    x.c->r[16] = link;
    x.c->r[2] = 1;
    x.c->r[5] = 1 - player;
    const uint32_t result = step::callWithReturnSite(x, fn::ContextOwner, site::ContextOwner);
    const uint32_t value = x.at<uint32_t>(link);
    x.c->r[3] = value;
    x.ret(!(result < value));
}

// clang-format off
SwapReg rEight({"libduel_eng.RecordKindEightRequest","libduel_eng",offsetOf(0x09E9C76C),recordKindEight});
SwapReg rTen({"libduel_eng.RecordKindTenRequest","libduel_eng",offsetOf(0x09E9C7D8),recordKindTen});
SwapReg rEnq({"libduel_eng.EnqueueFlaggedCommand1B","libduel_eng",offsetOf(0x09E9DBEC),enqueueFlaggedCommand});
SwapReg rLast({"libduel_eng.RequestCheckAgainstLastPlayer","libduel_eng",offsetOf(0x09E9E8B4),requestCheckAgainstLastPlayer});
SwapReg rUnless({"libduel_eng.RequestPlacementUnlessLast","libduel_eng",offsetOf(0x09E9F2B8),requestPlacementUnlessLast});
SwapReg rTurn({"libduel_eng.TurnPlayerPlacementUnlessLast","libduel_eng",offsetOf(0x09EABD00),turnPlayerPlacementUnlessLast});
SwapReg rXor({"libduel_eng.TurnPlayerXorSelectionAccepted","libduel_eng",offsetOf(0x09EABD6C),turnPlayerXorSelectionAccepted});
SwapReg rDrain({"libduel_eng.DrainWhilePending","libduel_eng",offsetOf(0x09EB4514),drainWhilePending});
SwapReg rBit({"libduel_eng.BitClearThenRevalidate","libduel_eng",offsetOf(0x09EB9A90),bitClearThenRevalidate});
SwapReg rLink({"libduel_eng.OwnerQueryAtLeastLink","libduel_eng",offsetOf(0x09E87338),ownerQueryAtLeastLink});
// clang-format on
} // namespace
