/* Ten small EU duel gates that combine a slot test with one confirmation step: owner/side comparisons, occupancy and
 * the +8 halfword of the slot, nine-bit value matches, and phase or record-word comparisons.
 * See docs/tf1effects/SLOT_CONFIRMATION_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t SlotCheckStep = offsetOf(0x09F537D8);
constexpr uint32_t ConfirmStep = offsetOf(0x09F538AC);
constexpr uint32_t ValueQueryStep = offsetOf(0x09F45B50);
constexpr uint32_t TurnSlotStep = offsetOf(0x09F4E708);
constexpr uint32_t SelectableZoneStep = offsetOf(0x09F4E2C4);
constexpr uint32_t CardAcceptStep = offsetOf(0x09F67970);
constexpr uint32_t SlotPairStep = offsetOf(0x09F49CA0);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterSlotCheckA = 0x09EC1C10, AfterSlotCheckB = 0x09EC55E0, AfterConfirmC = 0x09EBECE8;
constexpr uint32_t AfterValueQuery = 0x09ED8768, AfterTurnSlot = 0x09EDCEC0, AfterSelectableZone = 0x09F12AB0;
constexpr uint32_t AfterConfirmG = 0x09EBD9E0, AfterConfirmH = 0x09EC1FF0, AfterCardAccept = 0x09EC2C44, AfterSlotPair = 0x09EC393C;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 7, kRefEntryTableOffset = 6;
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotLimit = 5, kPhaseSecond = 2, kRecordWordZeroOffset = 0;
constexpr uint32_t kQueryNoResult = 0xFFFF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }
uint32_t slotAddressOf(SwapCtx &x, uint32_t side, uint32_t slot) {
    return step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
}
bool slotBelowLimit(uint32_t slot) { return static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit); }

/* Side differs from the reference owner and slot is below 5; false for a nonzero slot check; else true when the slot is occupied. */
void occupiedUnlessSlotCheck(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    if (callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckA) != 0) { x.ret(0); return; }
    const uint32_t cardBits = x.at<uint16_t>(slotAddressOf(x, side, slot)) & kCardIdMask;
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a0, step::playerRecordOffset(side)}, {v1, step::playerRecordAddress(x, side)}});
    x.ret(cardBits != 0 ? 1 : 0);
}

/* Occupied slot whose nine-bit value differs from the reference's (halfword +4, bits 6..14): true when the slot check
 * returns zero. 0 for an empty slot or a matching value. */
void slotCheckClearForDifferentValue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = x.at<uint16_t>(view.slotAddress) & kCardIdMask;
    leaveResidue(x, {{v1, view.recordProduct}, {t0, view.slotAddress - kFieldSlotsInRecord}, {a3, slot * kFieldCardSlotStride}});
    if (cardBits == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v0, view.nineBitValue}, {v1, view.lowBit}, {a3, ref.nineBitValue()}});
    if (ref.nineBitValue() == view.nineBitValue) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckB) == 0 ? 1 : 0);
}

/* Slot below 5 and occupied, the confirm step accepts, and the slot's +8 halfword is nonzero. */
void occupiedConfirmedWithHalfword(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(1), slot = x.arg(2);
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    x.c->r[s1] = slot * kFieldCardSlotStride;
    x.c->r[s0] = step::playerRecordOffset(side);
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    leaveResidue(x, {{v1, side & 1}, {v0, cardBits}});
    if (cardBits == 0) { x.ret(0); return; }
    if (callStep(x, fn::ConfirmStep, return_site::AfterConfirmC) == 0) { x.ret(0); return; }
    x.ret(x.at<uint16_t>(slotAddress + 8) != 0 ? 1 : 0);
}

/* When the slot named by the reference holds the reference's nine-bit value: whether the value query for (side, slot,
 * value) returns something other than 0xFFFF. */
void valueQueryFound(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t side = ownerByte & 1, slot = (ownerByte >> 1) & 0x1F;
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a1, slot}, {a0, side}, {a2, ref.nineBitValue()}, {a3, view.recordProduct}, {v1, view.lowBit}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    const uint32_t result = callStep(x, fn::ValueQueryStep, return_site::AfterValueQuery) & 0xFFFF;
    x.ret(result != kQueryNoResult ? 1 : 0);
}

/* In the second phase, when the turn-slot step accepts the reference's (owner, slot): true when the opponent's record
 * word at +0 is below the owner's (signed). */
void opponentWordBelowOwner(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t phase = guestWord(x, kDuelPhase);
    leaveResidue(x, {{v1, phase}, {v0, kPhaseSecond}});
    if (phase != kPhaseSecond) { x.ret(0); return; }
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t owner = ownerByte & 1;
    leaveResidue(x, {{v0, ownerByte << 26}, {a0, owner}, {a1, owner}, {a2, (ownerByte >> 1) & 0x1F}});
    if (callStep(x, fn::TurnSlotStep, return_site::AfterTurnSlot) == 0) { x.ret(0); return; }
    const uint32_t other = (1 - owner) & 1;
    const uint32_t ownerWord = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWordZeroOffset);
    const uint32_t otherWord = x.at<uint32_t>(step::playerRecordAddress(x, other) + kRecordWordZeroOffset);
    step::writeRecordProduct(x, other);
    leaveResidue(x, {{a0, x.moved(kDuelPlayerRecords, kModuleBase)}, {a1, kPlayerRecordStride}, {a2, owner},
                     {v1, ownerWord}, {v0, otherWord}});
    x.ret(static_cast<int32_t>(otherWord) < static_cast<int32_t>(ownerWord) ? 1 : 0);
}

/* Slot below 5 whose selectable-zone step accepts (side, slot); then 1 unless the reference's table entry (indexed by
 * its byte +7) differs from (side | slot << 8). */
void zoneEntryMatches(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[s2] = referenceAddress;
    x.c->r[s1] = side;
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    leaveResidue(x, {{a0, side}, {a1, slot}});
    if (callStep(x, fn::SelectableZoneStep, return_site::AfterSelectableZone) == 0) { x.ret(0); return; }
    const uint32_t index = x.at<uint8_t>(referenceAddress + kRefModeByteOffset);
    x.c->r[v0] = index;
    if (index == 0) { x.ret(1); return; }
    const uint32_t entry = x.at<uint16_t>(referenceAddress + kRefEntryTableOffset + 2 * index);
    const uint32_t key = ((side & 0xFF) | ((slot & 0xFF) << 8)) & 0xFFFF;
    leaveResidue(x, {{a0, entry}, {v1, side & 0xFF}, {v0, key}});
    x.ret(entry != key ? 1 : 0);
}

/* Slot below 5 and occupied with a nonzero +8 halfword for a side that differs from the reference owner: true when the
 * confirm step accepts. */
void confirmedForForeignSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirmG) != 0);
}

/* Occupied slot with a zero +8 halfword for a side that differs from the reference owner, slot below 5: true when the
 * confirm step accepts. */
void confirmedForEmptyHalfword(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 != 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirmH) != 0);
}

/* Side differs from the reference owner, slot below 5, occupied with a nonzero +8 halfword: true when the card-accept
 * step takes the slot's card id. */
void cardAcceptedForForeignSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    leaveResidue(x, {{v1, cardBits}, {a1, slot * kFieldCardSlotStride}, {a0, step::playerRecordOffset(side)}});
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.c->r[a0] = cardBits;
    x.ret(callStep(x, fn::CardAcceptStep, return_site::AfterCardAccept) != 0);
}

/* Side differs from the reference owner; when the slot is below 5 the slot-pair step must accept (side, slot); then
 * true when the slot is occupied. */
void occupiedAfterPairStep(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (inRange) {
        leaveResidue(x, {{a0, side}, {a1, slot}});
        if (callStep(x, fn::SlotPairStep, return_site::AfterSlotPair) == 0) { x.ret(0); return; }
    }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {a0, step::playerRecordOffset(side)}, {v0, cardBits}});
    x.ret(cardBits != 0 ? 1 : 0);
}

// clang-format off
SwapReg rOccupiedUnless({"libduel_eng.OccupiedUnlessSlotCheck09EC1BC8","libduel_eng",offsetOf(0x09EC1BC8),occupiedUnlessSlotCheck});
SwapReg rClearForDifferent({"libduel_eng.SlotCheckClearForDifferentValue09EC5554","libduel_eng",offsetOf(0x09EC5554),slotCheckClearForDifferentValue});
SwapReg rConfirmedWith({"libduel_eng.OccupiedConfirmedWithHalfword09EBEC7C","libduel_eng",offsetOf(0x09EBEC7C),occupiedConfirmedWithHalfword});
SwapReg rQueryFound({"libduel_eng.ValueQueryFound09ED86DC","libduel_eng",offsetOf(0x09ED86DC),valueQueryFound});
SwapReg rWordBelow({"libduel_eng.OpponentWordBelowOwner09EDCE80","libduel_eng",offsetOf(0x09EDCE80),opponentWordBelowOwner});
SwapReg rZoneEntry({"libduel_eng.ZoneEntryMatches09F12A74","libduel_eng",offsetOf(0x09F12A74),zoneEntryMatches});
SwapReg rForeign({"libduel_eng.ConfirmedForForeignSlot09EBD948","libduel_eng",offsetOf(0x09EBD948),confirmedForForeignSlot});
SwapReg rEmptyHalfword({"libduel_eng.ConfirmedForEmptyHalfword09EC1F58","libduel_eng",offsetOf(0x09EC1F58),confirmedForEmptyHalfword});
SwapReg rCardAccepted({"libduel_eng.CardAcceptedForForeignSlot09EC2BAC","libduel_eng",offsetOf(0x09EC2BAC),cardAcceptedForForeignSlot});
SwapReg rAfterPair({"libduel_eng.OccupiedAfterPairStep09EC38F8","libduel_eng",offsetOf(0x09EC38F8),occupiedAfterPairStep});
// clang-format on
} // namespace
