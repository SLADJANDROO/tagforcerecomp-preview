/* Ten small EU duel probes over packed references and field slots: turn-window gates, slot-guarded forwards,
 * nine-bit value matches and a field-effect lookup.
 * See docs/tf1effects/SLOT_REFERENCE_PROBE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ListStep = offsetOf(0x09F679C0);
constexpr uint32_t ConfirmStep = offsetOf(0x09F538AC);
constexpr uint32_t SlotCheckStep = offsetOf(0x09F4AAF8);
constexpr uint32_t TurnSlotStep = offsetOf(0x09F4E708);
constexpr uint32_t CardCheckStep = offsetOf(0x09F67950);
constexpr uint32_t ValueMatchStepA = offsetOf(0x09F2C388);
constexpr uint32_t ValueMatchStepB = offsetOf(0x09F3592C);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCountOther = 0x09E7784C, AfterConfirmA = 0x09EC53B0, AfterSlotCheck = 0x09ECB5AC;
constexpr uint32_t AfterList = 0x09E7E390, AfterTurnSlot = 0x09E971C0, AfterValueMatchA = 0x09EF1624;
constexpr uint32_t AfterValueMatchB = 0x09F07518, AfterEffectKind = 0x09EBEFE8, AfterCardCheckA = 0x09EDC0F4, AfterCardCheckB = 0x09EE2424;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefPackedBytes = 0x14;
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotLimit = 5;
constexpr uint32_t kKindTwentyTwo = 0x16, kPackedKindMatch = 0xE, kValueKeyMask = 0x1FF;
constexpr uint32_t kValueTableOffset = 0x1F6C, kValueTableStride = 4;
constexpr uint32_t kCardIdTargetGate = 0x1539, kPhaseEnd = 5, kPhaseOpening = 2;
constexpr uint32_t kEffectKindFour = 4;
constexpr uint32_t kKeyMismatchResult = 0x800;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }
uint32_t slotAddressOf(SwapCtx &x, uint32_t side, uint32_t slot) {
    return step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
}

/* The count of card 0x1539 for the owner is nonzero, and either it is the other player's turn in the end phase or it
 * is the owner's turn in the first two phases. */
void turnWindowOpen(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}, {a1, kCardIdTargetGate}, {a2, 0xFFFFFFFFu}});
    if (callStep(x, duel_eng::fn::CountOtherActiveFieldCardsWithId, return_site::AfterCountOther) == 0) { x.ret(0); return; }
    const uint32_t owner = referenceOwner(x, referenceAddress);
    const uint32_t turnPlayer = guestWord(x, kDuelTurnPlayer);
    leaveResidue(x, {{v1, x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset)}, {a0, turnPlayer}, {a1, owner}});
    const uint32_t phase = guestWord(x, kDuelPhase);
    if (turnPlayer != owner) {
        leaveResidue(x, {{v1, phase}, {v0, kPhaseEnd}});
        x.ret(phase == kPhaseEnd ? 1 : 0);
        return;
    }
    const bool opening = phase < kPhaseOpening;
    leaveResidue(x, {{v0, phase}, {at, opening}});
    x.ret(opening ? 1 : 0);
}

/* For (reference, side, slot): the side must differ from the reference owner and the slot be occupied with a zero +8
 * halfword; then true when the confirm step accepts. */
void confirmedForOtherSide(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    if ((x.at<uint16_t>(slotAddress) & kCardIdMask) == 0) { x.ret(0); return; }
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    x.c->r[v0] = ownerByte & 1;
    if ((ownerByte & 1) == side) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 != 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirmA) != 0);
}

/* For (reference, side, slot): the side must own the reference and the slot be occupied with a nonzero +8 halfword; then
 * true when the slot check accepts (side, slot). */
void slotCheckedForOwner(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    if (referenceOwner(x, referenceAddress) != side) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a0, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    if ((x.at<uint16_t>(slotAddress) & kCardIdMask) == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    leaveResidue(x, {{a0, side}, {a1, slot}});
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheck) != 0);
}

/* True when the card-list step accepts the slot's card id and the slot's +8 halfword is zero. */
void listedSlotWithoutHalfword(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    x.c->r[s0] = step::playerRecordOffset(side);
    x.c->r[s1] = slot * kFieldCardSlotStride;
    x.c->r[s2] = 0;
    leaveResidue(x, {{v1, side & 1}, {v0, x.at<uint16_t>(slotAddress)}, {a0, x.at<uint16_t>(slotAddress) & kCardIdMask}});
    if (callStep(x, fn::ListStep, return_site::AfterList) == 0) { x.ret(0); return; }
    x.ret(x.at<uint16_t>(slotAddress + 8) == 0 ? 1 : 0);
}

/* For (side, base slot, offset slot) with their sum below 5: 0x800 when the turn-slot step accepts the turn player and
 * the target slot has a nonzero +8 halfword, else 0. */
void turnSlotKeyGate(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), target = x.arg(1) + x.arg(2);
    x.c->r[s0] = target;
    x.c->r[s1] = side;
    const bool inRange = static_cast<int32_t>(target) < static_cast<int32_t>(kSlotLimit);
    x.c->r[at] = inRange;
    if (!inRange) { x.ret(0); return; }
    leaveResidue(x, {{v0, next_callbacks::upperAddress(x, offsetOf(kDuelTurnPlayer))}, {a0, guestWord(x, kDuelTurnPlayer)}, {a1, side}, {a2, target}});
    if (callStep(x, fn::TurnSlotStep, return_site::AfterTurnSlot) == 0) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, target);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side) + 8 + kFieldSlotsInRecord}, {a0, step::playerRecordOffset(side)}});
    x.ret(x.at<uint16_t>(slotAddress + 8) != 0 ? kKeyMismatchResult : 0);
}

/* True when the reference is of kind 0x16 with the opposite-owner flag, packed kind 0xE, and the card check accepts the
 * card id found through its value key. `matchOwner` selects whether the flag must equal or differ from the owner. */
bool referencedCardAcceptedWithFlag(SwapCtx &x, bool matchOwner, uint32_t returnSite) {
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v1, ref.kind()}, {v0, kKindTwentyTwo}});
    if (ref.kind() != kKindTwentyTwo) { x.c->r[v0] = 0; return false; }
    const uint32_t packed = referenceAddress + kRefPackedBytes;
    const uint32_t flag = (x.at<uint8_t>(packed + 1) >> 1) & 1;
    const uint32_t owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{v1, flag}, {v0, owner}, {a1, packed}});
    if ((flag == owner) != matchOwner) { x.c->r[v0] = 0; return false; }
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

void referencedCardAcceptedOppositeFlag(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const bool accepted = referencedCardAcceptedWithFlag(x, false, return_site::AfterCardCheckA);
    x.ret(accepted ? 1 : 0);
}

void referencedCardAcceptedOwnerFlag(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const bool accepted = referencedCardAcceptedWithFlag(x, true, return_site::AfterCardCheckB);
    x.ret(accepted ? 1 : 0);
}

/* When the slot named by the reference holds the reference's nine-bit value, calls `callee` (side, slot, mode, 1 or 0).
 * Always returns 0. */
void notifyWhenSlotValueMatches(SwapCtx &x, uint32_t callee, uint32_t returnSite, uint32_t mode, uint32_t last) {
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t side = ownerByte & 1, slot = (ownerByte >> 1) & 0x1F;
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a1, slot}, {a0, side}, {a2, ref.nineBitValue()}, {a3, view.recordProduct}, {v1, view.lowBit}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    leaveResidue(x, {{a2, mode}, {a3, last}});
    callStep(x, callee, returnSite);
    x.ret(0);
}

void notifyValueMatchA(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    notifyWhenSlotValueMatches(x, fn::ValueMatchStepA, return_site::AfterValueMatchA, 4, 1);
}

void notifyValueMatchB(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    notifyWhenSlotValueMatches(x, fn::ValueMatchStepB, return_site::AfterValueMatchB, 0, 0);
}

/* For (reference, side, slot below 5): the slot must be occupied and have a nonzero +8 halfword; then true when the
 * field-card effect lookup of kind 4 finds the reference's card id on that slot. */
void slotHasReferencedEffect(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    if ((x.at<uint16_t>(slotAddress) & kCardIdMask) == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + 8);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    const uint32_t cardId = x.at<uint16_t>(referenceAddress);
    leaveResidue(x, {{v0, cardId}, {a0, side}, {a1, slot}, {a2, cardId}, {a3, kEffectKindFour}});
    x.ret(callStep(x, duel_eng::fn::HasFieldCardEffectOfKind, return_site::AfterEffectKind) != 0);
}

// clang-format off
SwapReg rTurnWindow({"libduel_eng.TurnWindowOpen09E77828","libduel_eng",offsetOf(0x09E77828),turnWindowOpen});
SwapReg rConfirmedOther({"libduel_eng.ConfirmedForOtherSide09EC5328","libduel_eng",offsetOf(0x09EC5328),confirmedForOtherSide});
SwapReg rSlotChecked({"libduel_eng.SlotCheckedForOwner09ECB524","libduel_eng",offsetOf(0x09ECB524),slotCheckedForOwner});
SwapReg rListedWithout({"libduel_eng.ListedSlotWithoutHalfword09E7E340","libduel_eng",offsetOf(0x09E7E340),listedSlotWithoutHalfword});
SwapReg rTurnKey({"libduel_eng.TurnSlotKeyGate09E97184","libduel_eng",offsetOf(0x09E97184),turnSlotKeyGate});
SwapReg rCardOpposite({"libduel_eng.ReferencedCardAcceptedOppositeFlag09EDC070","libduel_eng",offsetOf(0x09EDC070),referencedCardAcceptedOppositeFlag});
SwapReg rCardOwner({"libduel_eng.ReferencedCardAcceptedOwnerFlag09EE23A0","libduel_eng",offsetOf(0x09EE23A0),referencedCardAcceptedOwnerFlag});
SwapReg rNotifyA({"libduel_eng.NotifyValueMatchA09EF1598","libduel_eng",offsetOf(0x09EF1598),notifyValueMatchA});
SwapReg rNotifyB({"libduel_eng.NotifyValueMatchB09F0748C","libduel_eng",offsetOf(0x09F0748C),notifyValueMatchB});
SwapReg rEffectOnSlot({"libduel_eng.SlotHasReferencedEffect09EBEF58","libduel_eng",offsetOf(0x09EBEF58),slotHasReferencedEffect});
// clang-format on
} // namespace
