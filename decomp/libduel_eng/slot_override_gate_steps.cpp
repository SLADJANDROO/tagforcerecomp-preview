/* Ten EU duel gates over a field slot's card id, the target-override words and the turn player: slot class chains,
 * pending-target comparisons and a reset helper that clears the target-override flag.
 * See docs/tf1effects/SLOT_OVERRIDE_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t PairStateStep = offsetOf(0x09EDD064);
constexpr uint32_t SlotRatingStep = offsetOf(0x09F53A90);
constexpr uint32_t PendingCheckStep = offsetOf(0x09F538AC);
constexpr uint32_t PairCheckStep = offsetOf(0x09F537D8);
constexpr uint32_t SlotKeyStep = offsetOf(0x09F45878);
constexpr uint32_t SlotFollowStep = offsetOf(0x09F53E44);
constexpr uint32_t OverrideCommandStep = offsetOf(0x09F5153C);
constexpr uint32_t CardClassStep = offsetOf(0x09F679C8);
constexpr uint32_t OwnerNotifyStep = offsetOf(0x09F2BDF8);
constexpr uint32_t PendingNotifyStep = offsetOf(0x09F35D34);
constexpr uint32_t ResetStep = offsetOf(0x09F52C00);
constexpr uint32_t PostEventStep = offsetOf(0x09F62D88);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterPairState = 0x09ED8CC8;
constexpr uint32_t AfterSlotRatingA = 0x09EBBDE8, AfterPendingCheckA = 0x09EBBE04;
constexpr uint32_t AfterSlotKey = 0x09EBEDA4, AfterSlotFollow = 0x09EBEDBC;
constexpr uint32_t AfterPendingCheckB = 0x09EBF954, AfterOverrideCommand = 0x09EBF9A8;
constexpr uint32_t AfterPendingCheckC = 0x09EBFB4C, AfterCardClass = 0x09EBFB64;
constexpr uint32_t AfterPairCheckD = 0x09EBBC64, AfterSlotRatingD = 0x09EBBC84;
constexpr uint32_t AfterOwnerNotifyA = 0x09EFC30C, AfterOwnerNotifyB = 0x09EFC350;
constexpr uint32_t AfterPairCheckE = 0x09ED8578, AfterPendingNotify = 0x09EECE64;
constexpr uint32_t AfterReset = 0x09F3A6F0, AfterPostEvent = 0x09F3A71C;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefSecondOffset = 0x14, kRefWordC = 0xC;
constexpr uint32_t kRecordSlotsOffset = 0x30, kRecordSecondSlotsOffset = 0x38, kRecordOwnerWordA = 0x10, kSlotStride = 20;
constexpr uint32_t kSlotLimit = 5, kCardIdMask = 0x1FFF, kKindPairA = 0x12, kKindPairB = 0x13, kKindTargeted = 0xD;
constexpr uint32_t kOverrideBlockStride = 56, kOverrideBlockBase = 0x2C, kOverrideBlockCheck = 8, kOverrideBlockPending = 0x58;
constexpr uint32_t kOverrideTable = 0x09F77DA0, kOverrideTableHigh = 0x09F77DBC, kOverrideTablePlayerB = 0x09F77DA4, kOverrideTableZoneB = 0x09F77DC0;
constexpr uint32_t kEventFlags = 0x09F788C0, kEventArg = 0x09F788C2, kPostedFlag = 0x09F790CC, kPendingState = 0x09F7D47C;
constexpr uint32_t kOverrideFlagsWord = 0x09F7BC44, kOverrideFlagClear = ~2u, kPendingValueA = 0x09F7D49C, kPendingValueB = 0x09F7D4A0;
constexpr uint32_t kPendingTable = 0x09F77888, kPendingDefault = 0xB, kPendingTwo = 2, kPostEventKind = 0x24, kEventFlagBit = 0x8000;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint16_t guestHalf(SwapCtx &x, uint32_t address) { return x.at<uint16_t>(x.moved(address, kModuleBase)); }
uint32_t &guestRef(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t slotHalfword(SwapCtx &x, uint32_t side, uint32_t slot, uint32_t offset) {
    return x.at<uint16_t>(step::playerRecordAddress(x, side & 1) + offset + slot * kSlotStride);
}

/* Kind 0x12 or 0x13 whose owner is the turn player and the override pair: (override player A, zone A) or (override player B,
 * zone B) equal to (owner, kind bits) forwards to `09EDD064(reference, second)`; otherwise 0. */
void overridePairForTurnOwner(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t kindOffset = referenceKind(x, referenceAddress) - kKindPairA;
    x.c->r[v0] = kindOffset;
    x.c->r[at] = kindOffset < 2;
    if (kindOffset >= 2) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    const uint32_t turn = guestWord(x, kDuelTurnPlayer);
    leaveResidue(x, {{v1, ownerByte}, {v0, turn}, {a2, owner}});
    if (turn != owner) { x.ret(0); return; }
    const uint32_t kindBits = (ownerByte >> 1) & 0x1F;
    const uint32_t playerA = guestWord(x, kOverrideTable);
    x.c->r[v0] = playerA;
    bool matched = false;
    if (playerA == owner) {
        const uint32_t zoneA = guestWord(x, kOverrideTableHigh);
        leaveResidue(x, {{v1, kindBits}, {v0, zoneA}});
        matched = zoneA == kindBits;
    }
    if (!matched) {
        const uint32_t playerB = guestWord(x, kOverrideTablePlayerB);
        x.c->r[v0] = playerB;
        if (playerB != owner) { x.ret(0); return; }
        const uint32_t zoneB = guestWord(x, kOverrideTableZoneB);
        const uint32_t kindBitsAgain = (ownerByteOf(x, referenceAddress) >> 1) & 0x1F;
        leaveResidue(x, {{v1, zoneB}, {v0, kindBitsAgain}});
        if (zoneB != kindBitsAgain) { x.ret(0); return; }
    }
    x.ret(callStep(x, fn::PairStateStep, return_site::AfterPairState));
}

/* Slot (side, slot) below 5 with a nonzero card id: `09F53A90(arg0, side, slot, 1)` nonzero gives whether `09F538AC(arg0,
 * side, slot)` is nonzero; a zero answer gives 0. */
void slotRatingThenPending(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[v0] = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[s2] = target;
    x.c->r[s1] = side;
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    const uint32_t card = slotHalfword(x, side, slot, kRecordSlotsOffset) & kCardIdMask;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a3, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    x.c->r[a3] = 1;
    if (callStep(x, fn::SlotRatingStep, return_site::AfterSlotRatingA) == 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.ret(callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheckA) != 0 ? 1 : 0);
}

/* Slot (side, slot) at or above 5 (signed; a lower slot answers 0) with a nonzero card id: `09F45878(side, slot, owner, kind bits)` nonzero gives whether
 * `09F53E44(side, slot)` is nonzero; otherwise 0. */
void slotKeyThenFollow(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[s1] = side;
    const bool belowLimit = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[at] = belowLimit;
    if (belowLimit) { x.ret(0); return; }
    const uint32_t card = slotHalfword(x, side, slot, kRecordSlotsOffset) & kCardIdMask;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a1, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, reference);
    leaveResidue(x, {{v0, ownerByte << 26}, {a1, slot}, {a2, ownerByte & 1}, {a3, (ownerByte >> 1) & 0x1F}, {a0, side}});
    if (callStep(x, fn::SlotKeyStep, return_site::AfterSlotKey) == 0) { x.ret(0); return; }
    x.c->r[a0] = side;
    x.c->r[a1] = slot;
    x.ret(callStep(x, fn::SlotFollowStep, return_site::AfterSlotFollow) != 0 ? 1 : 0);
}

/* Slot (side, slot) below 5 whose owner is `side` and `09F538AC()` nonzero: 0 when the pending pair (override player B,
 * zone B) equals (side, slot); otherwise `09F5153C(override player A, override zone A, side, slot, 0)`. */
void overrideCommandForSlot(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    x.c->r[s1] = side;
    if (!inRange) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, reference) & 1;
    x.c->r[v0] = owner;
    if (owner != side) { x.ret(0); return; }
    if (callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheckB) == 0) { x.ret(0); return; }
    const uint32_t playerB = guestWord(x, kOverrideTablePlayerB);
    x.c->r[v0] = playerB;
    if (playerB == side) {
        const uint32_t zoneB = guestWord(x, kOverrideTableZoneB);
        x.c->r[v0] = zoneB;
        if (zoneB == slot) { x.ret(0); return; }
    }
    leaveResidue(x, {{v0, next_callbacks::upperAddress(x, offsetOf(kOverrideTableHigh))}, {a0, guestWord(x, kOverrideTable)},
                     {a2, side}, {a3, slot}, {a1, guestWord(x, kOverrideTableHigh)}, {t0, 0}});
    x.ret(callStep(x, fn::OverrideCommandStep, return_site::AfterOverrideCommand));
}

/* Slot (side, slot) below 5 with a nonzero card id and a nonzero second halfword (`+0x38`): `09F538AC()` nonzero gives
 * whether the card class step `09F679C8(card id)` is nonzero; otherwise 0. */
void classWhenPendingForSlot(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t side = x.arg(1), slot = x.arg(2);
    const uint32_t slotOffset = slot * kSlotStride;
    const uint32_t raw = slotHalfword(x, side, slot, kRecordSlotsOffset);
    step::writeRecordProduct(x, side & 1);
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[t0] = slotOffset;
    x.c->r[a3] = step::playerRecordOffset(side & 1);
    x.c->r[v1] = raw;
    x.c->r[v0] = inRange;
    x.c->r[s0] = raw & kCardIdMask;
    if (!inRange) { x.ret(0); return; }
    if ((raw & kCardIdMask) == 0) { x.ret(0); return; }
    const uint32_t second = slotHalfword(x, side, slot, kRecordSecondSlotsOffset);
    x.c->r[v0] = second;
    if (second == 0) { x.ret(0); return; }
    if (callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheckC) == 0) { x.ret(0); return; }
    x.c->r[a0] = raw & kCardIdMask;
    x.ret(callStep(x, fn::CardClassStep, return_site::AfterCardClass) != 0 ? 1 : 0);
}

/* Slot (side, slot) below 5 with a nonzero card id: `09F537D8(arg0, side, slot)` zero gives whether
 * `09F53A90(arg0, side, slot, 0)` is nonzero; otherwise 0. */
void pairCheckThenSlotRating(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[v0] = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[s2] = target;
    x.c->r[s1] = side;
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    const uint32_t card = slotHalfword(x, side, slot, kRecordSlotsOffset) & kCardIdMask;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a3, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    if (callStep(x, fn::PairCheckStep, return_site::AfterPairCheckD) != 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.c->r[a3] = 0;
    x.ret(callStep(x, fn::SlotRatingStep, return_site::AfterSlotRatingD) != 0 ? 1 : 0);
}

/* Halfword `+0xC` of 2: when the opposing owner's record word `+0x10` is nonzero calls `09F2BDF8()`. Of 1: the same for the
 * owner's own record word. Returns 0 in all cases. */
void notifyWhenOwnerWordSet(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = x.at<uint16_t>(referenceAddress + kRefWordC);
    leaveResidue(x, {{v1, mode}, {v0, 2}});
    if (mode == 2) {
        const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
        const uint32_t opponent = 1 - ownerBit;
        const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, opponent & 1) + kRecordOwnerWordA);
        step::writeRecordProduct(x, opponent & 1);
        leaveResidue(x, {{a0, opponent}, {v1, step::playerRecordOffset(opponent & 1)}, {v0, word}});
        if (word != 0) callStep(x, fn::OwnerNotifyStep, return_site::AfterOwnerNotifyB);
        x.ret(0);
        return;
    }
    x.c->r[v0] = 1;
    if (mode != 1) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {a1, owner}, {v1, step::playerRecordOffset(owner)}, {v0, word}});
    if (word != 0) callStep(x, fn::OwnerNotifyStep, return_site::AfterOwnerNotifyA);
    x.ret(0);
}

/* A kind 0xD reference owned by the other side of the turn player, whose override block `+8` word is nonzero and whose
 * halfword `+0x14` is below halfword `+0x16` (signed): 1 when `09F537D8(reference, override player A, override zone A)`
 * answers zero; otherwise 0. */
void overrideBlockAllowsReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t turn = guestWord(x, kDuelTurnPlayer);
    const uint32_t opponent = 1 - turn;
    const uint32_t block = x.moved(kOverrideTable, kModuleBase) + opponent * kOverrideBlockStride + kOverrideBlockBase;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{a2, opponent}, {a1, block}, {v1, kind}, {v0, kKindTargeted}, {a3, referenceAddress + kRefSecondOffset}});
    if (kind != kKindTargeted) { x.ret(0); return; }
    const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
    x.c->r[v0] = ownerBit;
    if (ownerBit != opponent) { x.ret(0); return; }
    const uint32_t blockWord = x.at<uint32_t>(block + kOverrideBlockCheck);
    x.c->r[v0] = blockWord;
    if (blockWord == 0) { x.ret(0); return; }
    const uint32_t low = x.at<uint16_t>(referenceAddress + kRefSecondOffset), high = x.at<uint16_t>(referenceAddress + kRefSecondOffset + 2);
    leaveResidue(x, {{v1, low}, {v0, high}, {at, static_cast<int32_t>(low) < static_cast<int32_t>(high)}});
    if (static_cast<int32_t>(low) >= static_cast<int32_t>(high)) { x.ret(0); return; }
    leaveResidue(x, {{v0, next_callbacks::upperAddress(x, offsetOf(kOverrideTableZoneB))}, {a1, guestWord(x, kOverrideTable)},
                     {a2, guestWord(x, kOverrideTableHigh)}});
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheckE) != 0 ? 0 : 1);
}

/* The turn player's override block word `+0x58` zero: when its pending side/slot entry (`+0x2C`..) matches the packed key of
 * the side's record zone entry, calls `09F35D34()`. Always returns 0. */
void notifyWhenOverrideKeyMatches(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t turn = guestWord(x, kDuelTurnPlayer);
    const uint32_t block = x.moved(kOverrideTable, kModuleBase) + turn * kOverrideBlockStride;
    const uint32_t entry = block + kOverrideBlockBase;
    const uint32_t pendingWord = x.at<uint32_t>(block + kOverrideBlockPending);
    leaveResidue(x, {{a1, turn}, {v1, entry}, {v0, pendingWord}});
    if (pendingWord != 0) { x.ret(0); return; }
    const uint32_t side = x.at<uint32_t>(entry), slot = x.at<uint32_t>(entry + 4), expected = x.at<uint32_t>(entry + 0xC);
    const uint32_t recordOffset = (side & 1) * kPlayerRecordStride;
    const uint32_t slotAddress = step::playerRecordAddress(x, side & 1) + slot * kSlotStride;
    const uint32_t flag = (x.at<uint8_t>(slotAddress + kRecordSlotsOffset + 1) >> 5) & 1;
    const uint32_t scaled = ((x.at<uint16_t>(slotAddress + kRecordSlotsOffset + 2) >> 6) & 0xFF) << 1;
    (void)recordOffset;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a2, slot}, {a1, side}, {a3, expected}, {t0, step::playerRecordOffset(side & 1)}, {v1, flag}, {v0, flag + scaled}});
    if (expected == flag + scaled) callStep(x, fn::PendingNotifyStep, return_site::AfterPendingNotify);
    x.ret(0);
}

/* Resets the pending override state. Unless the pending flag `09F7D47C` is set and the turn player's entry of the table at
 * `09F77888` is 2, stores 0xB to `09F7D49C` and 0 to `09F7D4A0`. Then calls `09F52C00()`, clears bit 1 of the override
 * flag word `09F7BC44`, posts event 0x24 through `09F62D88()` and clears `09F790CC`. Returns the posting call's result. */
void resetOverrideState(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flags = guestHalf(x, kEventFlags), argument = guestHalf(x, kEventArg);
    const uint32_t flagBit = (flags & kEventFlagBit) != 0 ? 1 : 0;
    leaveResidue(x, {{v1, flags}, {a1, argument}, {a0, flagBit}});
    const uint32_t pending = guestWord(x, kPendingState);
    x.c->r[v0] = pending;
    bool store = true;
    uint32_t value = kPendingDefault;
    if (pending != 0) {
        const uint32_t turn = guestWord(x, kDuelTurnPlayer);
        const uint32_t entry = x.moved(kPendingTable, kModuleBase) + turn * 4;
        const uint32_t entryValue = x.at<uint32_t>(entry);
        leaveResidue(x, {{a2, turn << 2}, {v1, entryValue}, {v0, kPendingTwo}});
        if (entryValue == kPendingTwo) store = false;
        else x.c->r[v1] = kPendingDefault;
    } else {
        x.c->r[v1] = kPendingDefault;
    }
    if (store) {
        x.c->r[v0] = next_callbacks::upperAddress(x, offsetOf(kPendingValueB));
        guestRef(x, kPendingValueA) = value;
        guestRef(x, kPendingValueB) = 0;
    }
    callStep(x, fn::ResetStep, return_site::AfterReset);
    const uint32_t overrideFlags = guestWord(x, kOverrideFlagsWord);
    leaveResidue(x, {{a0, overrideFlags}, {v0, next_callbacks::upperAddress(x, offsetOf(kOverrideFlagsWord))}, {v1, overrideFlags & kOverrideFlagClear}, {a1, 0}, {a2, 0}, {a3, 0}});
    guestRef(x, kOverrideFlagsWord) = overrideFlags & kOverrideFlagClear;
    x.c->r[a0] = kPostEventKind;
    callStep(x, fn::PostEventStep, return_site::AfterPostEvent);
    x.c->r[v1] = next_callbacks::upperAddress(x, offsetOf(kPostedFlag));
    guestRef(x, kPostedFlag) = 0;
}

// clang-format off
SwapReg rOverridePair({"libduel_eng.OverridePairForTurnOwner09ED8C20","libduel_eng",offsetOf(0x09ED8C20),overridePairForTurnOwner});
SwapReg rSlotRating({"libduel_eng.SlotRatingThenPending09EBBD6C","libduel_eng",offsetOf(0x09EBBD6C),slotRatingThenPending});
SwapReg rSlotKey({"libduel_eng.SlotKeyThenFollow09EBED20","libduel_eng",offsetOf(0x09EBED20),slotKeyThenFollow});
SwapReg rOverrideCommand({"libduel_eng.OverrideCommandForSlot09EBF90C","libduel_eng",offsetOf(0x09EBF90C),overrideCommandForSlot});
SwapReg rClassPending({"libduel_eng.ClassWhenPendingForSlot09EBFAC4","libduel_eng",offsetOf(0x09EBFAC4),classWhenPendingForSlot});
SwapReg rPairRating({"libduel_eng.PairCheckThenSlotRating09EBBBE8","libduel_eng",offsetOf(0x09EBBBE8),pairCheckThenSlotRating});
SwapReg rNotifyWord({"libduel_eng.NotifyWhenOwnerWordSet09EFC2AC","libduel_eng",offsetOf(0x09EFC2AC),notifyWhenOwnerWordSet});
SwapReg rBlockAllows({"libduel_eng.OverrideBlockAllowsReference09ED84E8","libduel_eng",offsetOf(0x09ED84E8),overrideBlockAllowsReference});
SwapReg rKeyMatches({"libduel_eng.NotifyWhenOverrideKeyMatches09EECDC4","libduel_eng",offsetOf(0x09EECDC4),notifyWhenOverrideKeyMatches});
SwapReg rReset({"libduel_eng.ResetOverrideState09F3A67C","libduel_eng",offsetOf(0x09F3A67C),resetOverrideState});
// clang-format on
} // namespace
