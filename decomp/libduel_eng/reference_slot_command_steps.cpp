/* EU steps that act on a packed card reference only while its field slot still holds the value the
 * reference names, then queue a command through an already-swapped callee.
 * See docs/tf1effects/REFERENCE_SLOT_COMMAND_STEPS.md.
 *
 * Each step reads like its behaviour; `leave...` calls only reproduce scratch registers. */
#include "callback_frame.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t QueueCommand36 = offsetOf(0x09F2CCB4);
constexpr uint32_t QueueCommand3A = offsetOf(0x09F30664);
constexpr uint32_t ResetReferenceStep = offsetOf(0x09F2DCE4);
} // namespace fn
namespace return_site {
constexpr uint32_t Queue3AFromDeckStep = 0x09EE8728, Queue36WithScaledAmount = 0x09EF676C, Queue36WithOwnerMode = 0x09EF1800;
constexpr uint32_t Queue36ForOverrideB = 0x09EF1B00, ResetForOverrideValue = 0x09F08398, ResetForSecondForm = 0x09F01CE8;
} // namespace return_site

constexpr uint32_t kStepResult = 0;            /* every step reports 0 */
constexpr uint32_t kHeaderByteOffset = 2;
constexpr uint32_t kQueueModeAmount = 18;      /* "mode" argument of QueueCommand36 for the scaled-amount step */
constexpr uint32_t kQueueModeOwner = 2;        /* low nibble of the mode for the owner-tagged step */
constexpr uint32_t kQueueModeOverride = 2;     /* mode argument of QueueCommand36 for the override step */
constexpr uint32_t kAmountScale = 300;
constexpr uint32_t kHalfword08Offset = 0x38; /* +8 inside the first field slot, as the original addresses it */
constexpr uint32_t kOwnerModeShift = 4;
constexpr uint32_t kOverrideWordsStride = 56;  /* one block of words per override entry */
constexpr uint32_t kOverrideExpectedBase = 0x09F77DD8, kOverridePlayerBase = 0x09F77DCC, kOverrideZoneBase = 0x09F77DD0;
constexpr uint32_t kDeckStepWordTurnCount = 0x09F7D464;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t slotOffset(uint32_t slot) { return slot * kFieldCardSlotStride; }

/** Queue command 3A with the reference's player, slot and the turn count (+1 when the turn player is the reference's).
 * Acts only while the reference's slot still holds the reference's value and its +8 halfword is nonzero. */
void queueCommand3AForLiveReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const PackedReference &ref = x.at<PackedReference>(x.arg(0));
    const FieldSlotView slot = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{v0, slot.nineBitValue}, {v1, slot.lowBit}, {a0, ref.player()}, {a1, ref.slot()},
                     {a2, ref.nineBitValue()}, {a3, slot.recordProduct}, {t0, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    const uint16_t slotValue08 = slotHalfword08(x, slot);
    x.c->r[v0] = slotValue08;
    if (slotValue08 == 0) {
        x.ret(kStepResult);
        return;
    }
    const uint32_t turnCount = guestWord(x, kDeckStepWordTurnCount) + 1;
    const uint32_t turnIsReferencePlayer = guestWord(x, kDuelTurnPlayer) == ref.player();
    leaveResidue(x, {{v0, turnIsReferencePlayer}, {v1, turnCount}, {a2, turnCount + turnIsReferencePlayer}});
    step::callWithReturnSite(x, fn::QueueCommand3A, return_site::Queue3AFromDeckStep);
    x.ret(kStepResult);
}

/** Queue command 36 (mode 18) with the reference's player, slot, card id and 300 times its +8 halfword.
 * Acts only while the reference's slot still holds the reference's value and its +8 halfword is nonzero. */
void queueCommand36ScaledAmount(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView slot = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{v0, referenceAddress}, {v1, slot.nineBitValue}, {a0, ref.player()}, {a1, ref.slot()},
                     {a2, slot.lowBit}, {a3, ref.nineBitValue()}, {t0, slot.recordProduct}, {t1, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    const uint16_t slotValue08 = slotHalfword08(x, slot);
    x.c->r[v1] = slotValue08;
    if (slotValue08 == 0) {
        x.ret(kStepResult);
        return;
    }
    const uint32_t amount = x.at<uint16_t>(referenceAddress + 8);
    const uint32_t scaledAmount = amount * kAmountScale;
    leaveResidue(x, {{v0, scaledAmount}, {v1, amount * (kAmountScale / 20)}, {a2, ref.cardId},
                     {a3, kQueueModeAmount}, {t0, scaledAmount & 0xFFFF}});
    step::callWithReturnSite(x, fn::QueueCommand36, return_site::Queue36WithScaledAmount);
    x.ret(kStepResult);
}

/** Queue command 36 with the reference's player, slot, card id and a mode tagging whether the turn player is the
 * reference's player (`((match + 1) << 4) | 2`). Acts only while the reference's slot still holds the reference's
 * value and its +8 halfword is nonzero. */
void queueCommand36WithOwnerMode(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView slot = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{v0, ref.player()}, {v1, slot.nineBitValue}, {a1, ref.slot()}, {a2, slot.lowBit},
                     {a3, ref.nineBitValue()}, {t0, slot.recordProduct}, {t1, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    const uint16_t slotValue08 = slotHalfword08(x, slot);
    x.c->r[v1] = slotValue08;
    if (slotValue08 == 0) {
        x.ret(kStepResult);
        return;
    }
    const uint32_t turnPlayer = guestWord(x, kDuelTurnPlayer);
    const uint32_t ownerTag = turnPlayer == ref.player() ? 2u : 1u;
    const uint32_t mode = (ownerTag << kOwnerModeShift) | kQueueModeOwner;
    leaveResidue(x, {{v0, mode}, {v1, turnPlayer}, {a0, ref.player()}, {a2, ref.cardId}, {a3, mode & 0xFFFF}, {t0, 0}});
    step::callWithReturnSite(x, fn::QueueCommand36, return_site::Queue36WithOwnerMode);
    x.ret(kStepResult);
}

/** Override entry B (player word `09F77DA4`, zone word `09F77DC0`) must hold the value expected for the side opposite
 * entry A (`09F77DD8 + 56 * (1 - A player)`); then, when its +8 halfword is nonzero, queue command 36 for it. */
void queueCommand36ForOverrideB(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t zone = guestWord(x, kTargetOverrideZoneB), player = guestWord(x, kTargetOverridePlayerB);
    const FieldSlotView slot = viewFieldSlot(x, player, zone);
    const uint32_t oppositeEntry = 1 - guestWord(x, kTargetOverridePlayerA);
    const uint32_t expectedAddress = x.moved(kOverrideExpectedBase, kModuleBase);
    const uint32_t expected = x.at<uint32_t>(expectedAddress + oppositeEntry * kOverrideWordsStride);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{v0, slot.recordProduct}, {v1, slotOffset(zone)}, {a0, player}, {a1, zone}, {a2, referenceAddress},
                     {a3, slot.nineBitValue}, {t0, expected}, {t1, expectedAddress}, {t2, oppositeEntry},
                     {t3, slot.slotAddress - kFieldSlotsInRecord}});
    if (expected != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    leaveResidue(x, {{a3, x.moved(kDuelPlayerRecords, kModuleBase) + kHalfword08Offset}});
    const uint16_t slotValue08 = slotHalfword08(x, slot);
    x.c->r[v0] = slotValue08;
    if (slotValue08 == 0) {
        x.ret(kStepResult);
        return;
    }
    leaveResidue(x, {{a2, x.at<PackedReference>(referenceAddress).cardId}, {a3, kQueueModeOverride}, {t0, 0}});
    step::callWithReturnSite(x, fn::QueueCommand36, return_site::Queue36ForOverrideB);
    x.ret(kStepResult);
}

/** The override entry block selected by the reference's nine-bit value (`09F77DD8` equal to it picks the second block of
 * words, 56 bytes on) names a player and zone; its field slot must hold the block's expected value and have a zero
 * halfword at +6, and then the reset step runs for (reference, player, zone). */
void resetStepForOverrideBlock(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t blockOffset = (guestWord(x, kOverrideExpectedBase) == ref.nineBitValue()) ? kOverrideWordsStride : 0;
    const uint32_t player = guestWord(x, kOverridePlayerBase + blockOffset);
    const uint32_t zone = guestWord(x, kOverrideZoneBase + blockOffset);
    const uint32_t expected = guestWord(x, kOverrideExpectedBase + blockOffset);
    const FieldSlotView slot = viewFieldSlot(x, player, zone);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{v0, slot.nineBitValue}, {v1, slot.lowBit}, {a1, player}, {a2, zone}, {a3, expected},
                     {t0, slot.slotAddress - kFieldSlotsInRecord}, {t1, slot.recordProduct}, {t2, slotOffset(zone)}});
    if (expected != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    x.c->r[v0] = slotHalfword06(x, slot);
    if (x.c->r[v0] != 0) {
        x.ret(kStepResult);
        return;
    }
    leaveResidue(x, {{a3, 0}, {t0, 1}});
    step::callWithReturnSite(x, fn::ResetReferenceStep, return_site::ResetForOverrideValue);
    x.ret(kStepResult);
}

/** A reference stored 20 bytes into a larger record (nine-bit value in the low bits of the halfword at +20, player in
 * bit 1 and slot in bits 2..5 of the byte at +21). While its slot still holds that value, has a nonzero +8 halfword and
 * a zero +6 halfword, the reset step runs for (record, player, slot). */
void resetStepForTrailingReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t recordAddress = x.arg(0);
    const uint32_t byte21 = x.at<uint8_t>(recordAddress + 21);
    const uint32_t player = (byte21 >> 1) & 1, slotIndex = (byte21 >> 2) & 0xF;
    const uint32_t referenceValue = x.at<uint16_t>(recordAddress + 20) & 0x1FF;
    const FieldSlotView slot = viewFieldSlot(x, player, slotIndex);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{v0, slotOffset(slotIndex)}, {v1, slot.nineBitValue}, {a1, player}, {a2, slotIndex}, {a3, slot.lowBit},
                     {t0, referenceValue}, {t1, slot.recordProduct}});
    if (referenceValue != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }
    const uint16_t slotValue08 = slotHalfword08(x, slot);
    x.c->r[v1] = slotValue08;
    if (slotValue08 == 0) {
        x.ret(kStepResult);
        return;
    }
    leaveResidue(x, {{v1, slot.record + kFieldSlotsInRecord + 6}, {v0, slotHalfword06(x, slot)}});
    if (x.c->r[v0] != 0) {
        x.ret(kStepResult);
        return;
    }
    leaveResidue(x, {{a3, 0}, {t0, 0}});
    step::callWithReturnSite(x, fn::ResetReferenceStep, return_site::ResetForSecondForm);
    x.ret(kStepResult);
}

// clang-format off
SwapReg rQueue3A({"libduel_eng.QueueCommandStep09EE8668","libduel_eng",offsetOf(0x09EE8668),queueCommand3AForLiveReference});
SwapReg rScaled({"libduel_eng.QueueCommandStep09EF66A4","libduel_eng",offsetOf(0x09EF66A4),queueCommand36ScaledAmount});
SwapReg rOwnerMode({"libduel_eng.QueueCommandStep09EF1730","libduel_eng",offsetOf(0x09EF1730),queueCommand36WithOwnerMode});
SwapReg rOverrideB({"libduel_eng.QueueCommandStep09EF1A38","libduel_eng",offsetOf(0x09EF1A38),queueCommand36ForOverrideB});
SwapReg rResetOverride({"libduel_eng.ResetStep09F082BC","libduel_eng",offsetOf(0x09F082BC),resetStepForOverrideBlock});
SwapReg rResetTrailing({"libduel_eng.ResetStep09F01C28","libduel_eng",offsetOf(0x09F01C28),resetStepForTrailingReference});
// clang-format on
} // namespace
