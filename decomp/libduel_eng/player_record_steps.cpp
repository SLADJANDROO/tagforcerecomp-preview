/* EU mid-size steps over the player records, the request record and the request
 * flag builders. See docs/tf1effects/PLAYER_RECORD_STEPS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t RecordRequest = offsetOf(0x09E99404);
constexpr uint32_t CountOthers = offsetOf(0x09F4C490);
constexpr uint32_t CountWithId = offsetOf(0x09F4C704);
constexpr uint32_t UidStep = offsetOf(0x09F55818);
constexpr uint32_t PlacementStep = offsetOf(0x09F5153C);
constexpr uint32_t CommitStep = offsetOf(0x09E91FE8);
} // namespace fn
namespace site {
constexpr uint32_t Request = 0x09E994B8, RequestB = 0x09E99530;
constexpr uint32_t Others = 0x09E72784, WithId = 0x09E6DEE4, Placement = 0x09E97634, Commit = 0x09E94154;
} // namespace site

constexpr uint32_t kRequestRecordGlobal = 0x09F7D500;   /* first word: the current request's player/serial; see RequestRecord */
constexpr uint32_t kRequestRecordSlotHalf = 0x09F7D50E; /* halfword read by the placement step */
constexpr uint32_t kFlagFieldMask = 0xC0; /* bits 6..7 of the second flag byte */
constexpr uint32_t kFlagByteA = 0x09F788BA, kFlagByteB = 0x09F788A4;
constexpr uint32_t kHandCountLimit = 7, kHandRequestCode = 4999;
constexpr uint32_t kLifePointsPerCard = 500, kCountCardId = 4908;
constexpr uint32_t kRequestAccepted = 2048;
constexpr uint32_t kFieldSlots = 5, kLow16 = 0xFFFF, kCardIdMask = 0x1FFF;
constexpr uint32_t kStateFlagFaceUp = 7;

/** Field-card slot of a player, addressed relative to this module copy. */
FieldCardSlot &slotOf(SwapCtx &x, uint32_t player, int32_t slot) {
    return x.at<FieldCardSlot>(x.moved(kFieldCardSlots, kModuleBase) + step::playerRecordOffset(player) + static_cast<uint32_t>(slot) * kFieldCardSlotStride);
}

/** Hand count at or above 7 gives 1; otherwise 1 when the other-card count for
 * request code 4999 and no excluded slot is zero. */
void handFullOrRequestIsZero(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t count = x.at<uint32_t>(step::playerRecordAddress(x, x.arg(0)) + kRecordHandCount);
    step::writeRecordProduct(x, x.arg(0));
    x.c->r[3] = step::playerRecordOffset(x.arg(0));
    x.c->r[2] = count;
    x.c->r[1] = count < kHandCountLimit;
    if (count >= kHandCountLimit) {
        x.ret(1);
        return;
    }
    x.c->r[5] = kHandRequestCode;
    x.c->r[6] = 0xFFFFFFFF;
    x.ret(step::callWithReturnSite(x, fn::CountOthers, site::Others) == 0);
}
/** True when 500 times the count of active field cards with card id 4908 is below the
 * player's life points (signed). */
void fieldCountBelowLifePoints(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[16] = player;
    x.c->r[4] = kCountCardId;
    const uint32_t count = step::callWithReturnSite(x, fn::CountWithId, site::WithId);
    const uint32_t threshold = count * kLifePointsPerCard;
    x.c->r[4] = threshold;
    step::writeRecordProduct(x, player);
    x.c->r[3] = step::playerRecordOffset(player);
    const int32_t life = x.at<int32_t>(step::playerRecordAddress(x, player) + kRecordLifePoints);
    x.ret(static_cast<int32_t>(threshold) < life);
}
/** 0 when the slot's face-up bit (7 of the state word) is set, otherwise 1 plus
 * whether the slot index is below five (signed). */
void faceDownSlotScore(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    const int32_t slot = static_cast<int32_t>(x.arg(1));
    step::writeRecordProduct(x, player);
    x.c->r[4] = step::playerRecordOffset(player);
    const uint32_t address = x.moved(kFieldCardSlots, kModuleBase) + step::playerRecordOffset(player);
    x.c->r[3] = address + kSlotStateFlags;
    const uint32_t flags = slotOf(x, player, slot).stateFlags;
    if ((flags >> kStateFlagFaceUp) & 1)
        x.ret(0);
    else
        x.ret(1 + (slot < static_cast<int32_t>(kFieldSlots)));
}
/** Decodes the 9-bit UID of hand entry (argument 1) of the player and passes it
 * as argument 1 to the UID step; HI/LO and r6 keep the record offset. */
void handUidStep(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    const DuelCardUidEntry &entry =
        x.at<DuelCardUidEntry>(step::playerRecordAddress(x, player) + kRecordHandUidEntries + x.arg(1) * sizeof(DuelCardUidEntry));
    const uint32_t lowBit = (entry.uidLowSource >> 5) & 1, high = ((entry.uidHighSource >> 6) & 0xFF) << 1;
    step::writeRecordProduct(x, player);
    x.c->r[3] = lowBit;
    x.c->r[2] = high;
    x.ret(contextCall(x, fn::UidStep, player, lowBit + high, step::playerRecordOffset(player), x.arg(3)));
}
/** For the current request's player: 2048 when the slot (arguments 1 + 2, below
 * five signed) holds a card, else 0. */
void requestSlotOccupied(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[5] = sum;
    if (player != x.at<uint32_t>(x.moved(kRequestRecordGlobal, kModuleBase))) {
        x.ret(0);
        return;
    }
    const bool below = static_cast<int32_t>(sum) < static_cast<int32_t>(kFieldSlots);
    x.c->r[1] = below;
    if (!below) {
        x.ret(0);
        return;
    }
    step::writeRecordProduct(x, player);
    x.c->r[3] = step::playerRecordAddress(x, player);
    x.c->r[4] = step::playerRecordOffset(player);
    const uint32_t id = slotOf(x, player, static_cast<int32_t>(sum)).cardIdAndFlags & kCardIdMask;
    x.ret(id ? kRequestAccepted : 0);
}
/** For the current request's player with slot (arguments 1 + 2) below five:
 * asks the placement step with the opposite player, the request halfword, the
 * player and the slot; the result becomes 2048 or 0. */
void requestPlacementAccepted(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[3] = player;
    if (player != x.at<uint32_t>(x.moved(kRequestRecordGlobal, kModuleBase))) {
        x.ret(0);
        return;
    }
    const uint32_t sum = x.arg(1) + x.arg(2);
    x.c->r[7] = sum;
    const bool below = static_cast<int32_t>(sum) < static_cast<int32_t>(kFieldSlots);
    x.c->r[1] = below;
    if (!below) {
        x.ret(0);
        return;
    }
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kRequestRecordGlobal));
    x.c->r[5] = x.at<uint16_t>(x.moved(kRequestRecordSlotHalf, kModuleBase));
    x.c->r[8] = 1;
    x.c->r[4] = 1 - player;
    x.c->r[6] = player;
    x.ret(step::callWithReturnSite(x, fn::PlacementStep, site::Placement) ? kRequestAccepted : 0);
}
/** When bit 1 of flag byte A is set clears bits 6..7 of flag byte B and returns 1;
 * otherwise runs the commit step. */
void clearBitOrCommit(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint8_t gate = x.at<uint8_t>(x.moved(kFlagByteA, kModuleBase));
    const uint32_t bit = (gate >> 1) & 1;
    x.c->r[2] = bit;
    if (!bit) {
        x.ret(step::callWithReturnSite(x, fn::CommitStep, site::Commit));
        return;
    }
    uint8_t &byte = x.at<uint8_t>(x.moved(kFlagByteB, kModuleBase));
    const uint32_t old = byte;
    x.c->r[4] = old;
    byte = old & ~kFlagFieldMask;
    x.c->r[3] = byte;
    x.ret(1);
}

/** Request flags from the selector arguments: bit 0 when argument 2 is 1, bit 1
 * when argument 3 is nonzero, bits 2/3 when argument 2 is 8/7 (the 4-flag
 * variants). Argument 1 supplies the low half of the second word. */
uint32_t flagsFromArguments(uint32_t kind, uint32_t extra, bool withBit1, bool withKinds) {
    uint32_t flags = 0;
    if (kind == 1) flags |= 1;
    if (withBit1 && extra) flags |= 2;
    if (withKinds && kind == 8) flags |= 4;
    if (withKinds && kind == 7) flags |= 8;
    return flags;
}
/** Two flags: argument 2 nonzero (bit 0) and argument 3 nonzero (bit 1). */
void requestWithTwoFlags(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[3] = 0;
    if (!x.arg(1)) return;
    const uint32_t first = x.arg(2) != 0, second = x.arg(3) != 0;
    uint32_t flags = first;
    if (first) x.c->r[2] = 1;
    if (second) {
        flags |= 2;
        x.c->r[2] = flags;
    }
    x.c->r[3] = flags;
    x.c->r[6] = x.arg(1) & kLow16;
    x.c->r[7] = flags;
    x.c->r[5] = 1;
    step::callWithReturnSite(x, fn::RecordRequest, site::Request);
}
/** Four flags: argument 2 equal to 1, argument 3 nonzero, argument 2 equal to 8 or 7. */
void requestWithFourFlags(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[3] = 0;
    if (!x.arg(1)) return;
    const uint32_t kind = x.arg(2);
    const uint32_t flags = flagsFromArguments(kind, x.arg(3), true, true);
    x.c->r[2] = kind == 7 ? flags : 7;
    x.c->r[3] = flags;
    x.c->r[6] = x.arg(1) & kLow16;
    x.c->r[7] = flags;
    x.c->r[5] = 1;
    step::callWithReturnSite(x, fn::RecordRequest, site::RequestB);
}
/** Selector 2 request: kind flags only plus a fixed bit 4; tail-calls the recorder. */
void requestWithKindFlags(SwapCtx &x) {
    const uint32_t kind = x.arg(2);
    const uint32_t flags = flagsFromArguments(kind, 0, false, true);
    x.c->r[3] = flags;
    x.c->r[2] = flags | 0x10;
    x.c->r[6] = x.arg(1) & kLow16;
    x.c->r[7] = flags | 0x10;
    x.ret(contextCall(x, fn::RecordRequest, x.arg(0), 2, x.arg(1) & kLow16, flags | 0x10));
}

// clang-format off
SwapReg rHand({"libduel_eng.HandFullOrRequestIsZero","libduel_eng",offsetOf(0x09E72740),handFullOrRequestIsZero});
SwapReg rLife({"libduel_eng.FieldCountBelowLifePoints","libduel_eng",offsetOf(0x09E6DECC),fieldCountBelowLifePoints});
SwapReg rFace({"libduel_eng.FaceDownSlotScore","libduel_eng",offsetOf(0x09E7E5C8),faceDownSlotScore});
SwapReg rUid({"libduel_eng.HandUidStep","libduel_eng",offsetOf(0x09E7E940),handUidStep});
SwapReg rOcc({"libduel_eng.RequestSlotOccupied","libduel_eng",offsetOf(0x09E972F4),requestSlotOccupied});
SwapReg rPlace({"libduel_eng.RequestPlacementAccepted","libduel_eng",offsetOf(0x09E975F0),requestPlacementAccepted});
SwapReg rClear({"libduel_eng.ClearBitOrCommit","libduel_eng",offsetOf(0x09E94100),clearBitOrCommit});
SwapReg rTwo({"libduel_eng.RequestWithTwoFlags","libduel_eng",offsetOf(0x09E99478),requestWithTwoFlags});
SwapReg rFour({"libduel_eng.RequestWithFourFlags","libduel_eng",offsetOf(0x09E994C4),requestWithFourFlags});
SwapReg rKind({"libduel_eng.RequestWithKindFlags","libduel_eng",offsetOf(0x09E99588),requestWithKindFlags});
// clang-format on
} // namespace
