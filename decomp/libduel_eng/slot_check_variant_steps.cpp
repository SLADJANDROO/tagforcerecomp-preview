/* Ten more small EU duel gates that combine a field-slot test with one check step: slot-check variants, reference flag
 * decoders and nine-bit value matches that notify a step.
 * See docs/tf1effects/SLOT_CHECK_VARIANT_STEPS.md.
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
constexpr uint32_t TurnSlotStep = offsetOf(0x09F4E708);
constexpr uint32_t CardCheckStep = offsetOf(0x09F67950);
constexpr uint32_t RatingStep = offsetOf(0x09F5A244);
constexpr uint32_t ValueMatchStepA = offsetOf(0x09F2C388);
constexpr uint32_t FlagNotifyStep = offsetOf(0x09F358C0);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCardCheck = 0x09EDB70C, AfterValueMatch = 0x09EFFFCC, AfterSlotCheckA = 0x09EBB240;
constexpr uint32_t AfterSlotCheckB = 0x09EBEB74, AfterConfirm = 0x09EC2208, AfterSlotCheckC = 0x09EC33AC;
constexpr uint32_t AfterTurnSlot = 0x09EC4DB0, AfterRating = 0x09ED6858, AfterSlotCheckD = 0x09EC6B04, AfterFlagNotify = 0x09EF30E8;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefPackedBytes = 0x14, kRefFlagByteOffset = 0x15, kRefKindByteOffset = 0x16;
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotLimit = 5;
constexpr uint32_t kKindTwentyTwo = 0x16, kPackedKindMatch = 0xE, kValueKeyMask = 0x1FF;
constexpr uint32_t kValueTableOffset = 0x1F6C, kValueTableStride = 4;
constexpr uint32_t kNotifyMode = 5, kNotifyFlagArgument = 0x04000400, kRatingLimit = 0x7D1;
constexpr uint32_t kSlotHalfword06 = 6, kSlotHalfword08 = 8;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }
uint32_t slotAddressOf(SwapCtx &x, uint32_t side, uint32_t slot) {
    return step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
}
bool slotBelowLimit(uint32_t slot) { return static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit); }
uint32_t cardBitsOf(SwapCtx &x, uint32_t slotAddress) { return x.at<uint16_t>(slotAddress) & kCardIdMask; }

/* Shared decoder of the kind-0x16 reference gates: the flag (bit 1 of byte +0x15) must differ from the owner, the packed
 * kind (byte +0x16 bits 3..6) be 0xE, and `requireBit6` demands bit 6 of the flag byte; then the card check takes the card
 * id stored for the value key. */
bool referencedCardAccepted(SwapCtx &x, bool requireBit6, uint32_t returnSite) {
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v1, ref.kind()}, {v0, kKindTwentyTwo}});
    if (ref.kind() != kKindTwentyTwo) { x.c->r[v0] = 0; return false; }
    const uint32_t packed = referenceAddress + kRefPackedBytes;
    const uint32_t flagByte = x.at<uint8_t>(referenceAddress + kRefFlagByteOffset);
    const uint32_t flag = (flagByte >> 1) & 1, owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{a1, flagByte}, {v1, flag}, {v0, owner}, {a2, packed}});
    if (flag == owner) { x.c->r[v0] = 0; return false; }
    if (requireBit6) {
        const uint32_t bit6 = (flagByte >> 6) & 1;
        x.c->r[v0] = bit6;
        if (bit6 == 0) { x.c->r[v0] = 0; return false; }
    }
    const uint32_t packedKind = (x.at<uint8_t>(packed + 2) >> 3) & 0xF;
    leaveResidue(x, {{v1, packedKind}, {v0, kPackedKindMatch}});
    if (packedKind != kPackedKindMatch) { x.c->r[v0] = 0; return false; }
    const uint32_t key = x.at<uint16_t>(packed) & kValueKeyMask;
    const uint32_t tableAddress = x.moved(kDuelPlayerRecords, kModuleBase) + key * kValueTableStride + kValueTableOffset;
    const uint16_t entry = x.at<uint16_t>(tableAddress);
    leaveResidue(x, {{v1, key * kValueTableStride}, {v0, entry}, {a0, entry & kCardIdMask}});
    const bool accepted = callStep(x, fn::CardCheckStep, returnSite) != 0;
    x.c->r[v0] = accepted;
    return accepted;
}

/* Kind-0x16 reference with the marker bit 6 set, a flag different from the owner and packed kind 0xE: true when the card
 * check takes the card id found through the value key. */
void markedReferenceCardAccepted(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.ret(referencedCardAccepted(x, true, return_site::AfterCardCheck) ? 1 : 0);
}

/* When the slot named by the reference holds the reference's nine-bit value, calls `09F2C388(side, slot, 5, bit 2 of byte
 * +4)`. Always returns 0. */
void notifyValueMatchWithBit(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t side = ownerByte & 1, slot = (ownerByte >> 1) & 0x1F;
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a1, slot}, {a2, view.lowBit}, {a3, ref.nineBitValue()}, {v1, view.nineBitValue}, {v0, side},
                     {t0, view.slotAddress - kFieldSlotsInRecord}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    const uint32_t byte4 = x.at<uint8_t>(referenceAddress + 4);
    const uint32_t bit = (byte4 >> 2) & 1;
    leaveResidue(x, {{v1, byte4 << 29}, {a0, side}, {a2, kNotifyMode}, {a3, bit}});
    callStep(x, fn::ValueMatchStepA, return_site::AfterValueMatch);
    x.ret(0);
}

/* Empty +8 halfword gate: occupied slot below 5 whose halfword +8 is zero, for a side that differs from the reference
 * owner; true when the slot check returns zero. */
void slotCheckClearForEmptyHalfword(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 != 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckA) == 0 ? 1 : 0);
}

/* Slot below 5 and occupied with a nonzero +8 halfword for a side that differs from the reference owner; true when the
 * slot check returns zero. */
void slotCheckClearForHalfword(SwapCtx &x) {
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
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckB) == 0 ? 1 : 0);
}

/* Slot below 5 and occupied whose nine-bit value differs from the reference's: true when the confirm step accepts. */
void confirmedForDifferentValue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const bool inRange = slotBelowLimit(slot);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = cardBitsOf(x, view.slotAddress);
    leaveResidue(x, {{v1, view.recordProduct}, {a3, slot * kFieldCardSlotStride}, {t0, view.slotAddress - kFieldSlotsInRecord}, {v0, cardBits}});
    if (cardBits == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v0, view.nineBitValue}, {v1, view.lowBit}, {a3, ref.nineBitValue()}});
    if (ref.nineBitValue() == view.nineBitValue) { x.ret(0); return; }
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirm) != 0);
}

/* Slot below 5, occupied, for a side that differs from the reference owner and with a nonzero halfword +6: true when the
 * slot check returns zero. */
void slotCheckClearForHalfword06(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner == side) { x.ret(0); return; }
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword06 = x.at<uint16_t>(slotAddress + kSlotHalfword06);
    x.c->r[v0] = halfword06;
    if (halfword06 == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckC) == 0 ? 1 : 0);
}

/* When the turn-slot step accepts the reference's owner for (side, slot): true when the slot's nine-bit value differs
 * from the reference's. */
void valueDiffersAfterTurnSlot(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s2] = referenceAddress;
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}});
    if (callStep(x, fn::TurnSlotStep, return_site::AfterTurnSlot) == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a0, view.lowBit}, {v1, view.nineBitValue}, {v0, ref.nineBitValue() ^ view.nineBitValue}});
    x.ret(ref.nineBitValue() != view.nineBitValue ? 1 : 0);
}

/* For a reference whose flag (bit 1 of byte +0x15) differs from the owner: the flag side's slot (bits 2..5 of that byte)
 * must be occupied with a nonzero halfword +8; then true when the rating step stays below 0x7D1 (signed). */
void ratingBelowLimit(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t flagByte = x.at<uint8_t>(referenceAddress + kRefFlagByteOffset);
    const uint32_t flagSide = (flagByte >> 1) & 1, owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{a1, flagByte}, {v1, flagByte << 30}, {a0, flagSide}, {v0, owner}});
    if (flagSide == owner) { x.ret(0); return; }
    const uint32_t slot = (flagByte >> 2) & 0xF;
    const uint32_t slotAddress = slotAddressOf(x, flagSide, slot);
    step::writeRecordProduct(x, flagSide);
    leaveResidue(x, {{a1, slot}, {a2, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(flagSide)}});
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.ret(static_cast<int32_t>(callStep(x, fn::RatingStep, return_site::AfterRating)) < static_cast<int32_t>(kRatingLimit) ? 1 : 0);
}

/* Slot-check gate: side equal to the reference owner, occupied slot whose nine-bit value differs from the reference's;
 * true when the slot check returns zero. */
void slotCheckClearForOwnedDifferentValue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    x.c->r[v0] = owner;
    if (owner != side) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = cardBitsOf(x, view.slotAddress);
    leaveResidue(x, {{v1, view.recordProduct}, {a3, slot * kFieldCardSlotStride}, {t0, view.slotAddress - kFieldSlotsInRecord}, {v0, cardBits}});
    if (cardBits == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v0, view.nineBitValue}, {v1, view.lowBit}, {a3, ref.nineBitValue()}});
    if (ref.nineBitValue() == view.nineBitValue) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheckD) == 0 ? 1 : 0);
}

/* A reference whose bit 2 of byte +4 is clear and whose slot holds its nine-bit value notifies `09F358C0(reference,
 * 0x04000400)`. Always returns 0. */
void notifyFlagWhenValueMatches(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t flagBit = (x.at<uint8_t>(referenceAddress + 4) >> 2) & 1;
    x.c->r[v0] = flagBit;
    if (flagBit != 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t side = ownerByte & 1, slot = (ownerByte >> 1) & 0x1F;
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, ownerByte}, {v1, view.lowBit}, {a1, ref.nineBitValue()}, {a2, view.record}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    leaveResidue(x, {{v0, 0x04000000}, {a1, kNotifyFlagArgument}});
    callStep(x, fn::FlagNotifyStep, return_site::AfterFlagNotify);
    x.ret(0);
}

// clang-format off
SwapReg rMarkedCard({"libduel_eng.MarkedReferenceCardAccepted09EDB674","libduel_eng",offsetOf(0x09EDB674),markedReferenceCardAccepted});
SwapReg rValueBit({"libduel_eng.NotifyValueMatchWithBit09EFFF34","libduel_eng",offsetOf(0x09EFFF34),notifyValueMatchWithBit});
SwapReg rEmptyHalf({"libduel_eng.SlotCheckClearForEmptyHalfword09EBB1A8","libduel_eng",offsetOf(0x09EBB1A8),slotCheckClearForEmptyHalfword});
SwapReg rHalf({"libduel_eng.SlotCheckClearForHalfword09EBEADC","libduel_eng",offsetOf(0x09EBEADC),slotCheckClearForHalfword});
SwapReg rDifferent({"libduel_eng.ConfirmedForDifferentValue09EC216C","libduel_eng",offsetOf(0x09EC216C),confirmedForDifferentValue});
SwapReg rHalf06({"libduel_eng.SlotCheckClearForHalfword0609EC3314","libduel_eng",offsetOf(0x09EC3314),slotCheckClearForHalfword06});
SwapReg rAfterTurn({"libduel_eng.ValueDiffersAfterTurnSlot09EC4D84","libduel_eng",offsetOf(0x09EC4D84),valueDiffersAfterTurnSlot});
SwapReg rRating({"libduel_eng.RatingBelowLimit09ED67B8","libduel_eng",offsetOf(0x09ED67B8),ratingBelowLimit});
SwapReg rOwned({"libduel_eng.SlotCheckClearForOwnedDifferentValue09EC6A64","libduel_eng",offsetOf(0x09EC6A64),slotCheckClearForOwnedDifferentValue});
SwapReg rFlag({"libduel_eng.NotifyFlagWhenValueMatches09EF3048","libduel_eng",offsetOf(0x09EF3048),notifyFlagWhenValueMatches});
// clang-format on
} // namespace
