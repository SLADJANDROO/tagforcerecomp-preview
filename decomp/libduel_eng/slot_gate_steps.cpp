/* Ten small EU duel helpers over field slots and packed references: a card-id set test, a bit counter, slot value
 * comparisons, record-word gates and slot-guarded forwards to other steps.
 * See docs/tf1effects/SLOT_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t PendingStep = offsetOf(0x09EDC8E8);
constexpr uint32_t SlotNotifyStep = offsetOf(0x09F38F00);
constexpr uint32_t CardListStep = offsetOf(0x09F679C0);
constexpr uint32_t SlotCheckStep = offsetOf(0x09F49CD8);
constexpr uint32_t ConfirmStep = offsetOf(0x09F538AC);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterEffectLookup = 0x09ED9AEC, AfterPendingStep = 0x09EE01BC, AfterNotify = 0x09F2DCD8;
constexpr uint32_t AfterCardList = 0x09E7E42C, AfterSlotCheck = 0x09EBD4AC, AfterConfirm = 0x09EC0C4C;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefSlotShift = 1, kRefSlotMask = 0x1F;
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotLimit = 5, kFieldSpellSlot = 10;
constexpr uint32_t kRecordWordCOffset = 0xC, kRecordKeyTableOffset = 0x120, kRecordKeyTableStride = 4;
constexpr uint32_t kKeyGateByte = 0x09F788A4, kKeyGateHalfword = 0x09F788A6, kKeyGateKind = 0x0B, kKeyMismatch = 0x800;
constexpr uint32_t kKeyGateHalfwordShift = 7, kKeyGateHalfwordMask = 0x1FF;
constexpr uint32_t kBlockerWord = 0x09F77DA8;
constexpr uint32_t kNotifyCode = 0x35, kNotifyOpponentFlag = 0x8000, kNotifyMode = 4;
constexpr uint32_t kAnchorCardId = 0x17BC;
constexpr uint32_t kListedCardIds[] = {0x19B7, 0x198F, 0x183E, 0x15AB, 0x15A7, 0x14E6};

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }
uint32_t slotAddressOf(SwapCtx &x, uint32_t side, uint32_t slot) {
    return step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
}

/* True when the reference's card id is 0x17BC or the given card id is one of six listed ids. */
void anchorOrListedCard(SwapCtx &x) {
    const uint32_t anchor = x.at<uint16_t>(x.arg(0)), cardId = x.arg(1);
    x.c->r[v1] = anchor;
    uint32_t found = anchor == kAnchorCardId;
    for (const uint32_t id : kListedCardIds) found |= cardId == id;
    x.c->r[v0] = found;
    x.ret(found);
}

/* While the pending-key byte matches `side` and `kind` is 0xB: 0x800 when the nine-bit value stored in the side's key
 * table entry `index` differs from the pending key halfword, else 0. */
void keyMismatchGate(SwapCtx &x) {
    const uint32_t side = x.arg(0), kind = x.arg(1), index = x.arg(2);
    const uint32_t pending = x.at<uint8_t>(x.moved(kKeyGateByte, kModuleBase)) & 1;
    if (side != pending || kind != kKeyGateKind) { x.ret(0); return; }
    const uint32_t entry = step::playerRecordAddress(x, side) + kRecordKeyTableOffset + index * kRecordKeyTableStride;
    step::writeRecordProduct(x, side);
    const SlotValueParts stored = readSlotValueParts(x, entry);
    const uint32_t key = (x.at<uint16_t>(x.moved(kKeyGateHalfword, kModuleBase)) >> kKeyGateHalfwordShift) & kKeyGateHalfwordMask;
    leaveResidue(x, {{a0, key}, {a1, entry - kRecordKeyTableOffset}, {v1, stored.lowBit}, {v0, stored.combined()}});
    x.ret(key == stored.combined() ? 0 : kKeyMismatch);
}

/* Number of set bits in a 32-bit word. */
void countSetBits(SwapCtx &x) {
    const uint32_t value = x.arg(0);
    const uint32_t high = __builtin_popcount(value >> 16), low = __builtin_popcount(value & 0xFFFF);
    leaveResidue(x, {{a0, (high << 16) | low}, {v1, high}});
    x.ret(high + low);
}

/* For (reference, side, slot): 0 when the side is the reference's owner and the slot is the field spell slot; otherwise true when
 * the slot is occupied and its stored nine-bit value differs from the reference's. */
void slotValueDiffersFromReference(SwapCtx &x) {
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    if (referenceOwner(x, referenceAddress) == side && slot == kFieldSpellSlot) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = x.at<uint16_t>(view.slotAddress) & kCardIdMask;
    leaveResidue(x, {{a1, slot * kFieldCardSlotStride}, {v1, view.slotAddress - kFieldSlotsInRecord}});
    if (cardBits == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{a0, view.lowBit}, {v1, view.nineBitValue}, {v0, ref.nineBitValue() ^ view.nineBitValue}});
    x.ret(ref.nineBitValue() != view.nineBitValue ? 1 : 0);
}

/* True when the reference's effect lookup finds nothing, the blocker word is zero and the slot named by the second
 * override entry holds a nonzero halfword at +6. */
void overrideSlotUnlessBlocked(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t cardId = x.at<uint16_t>(referenceAddress);
    leaveResidue(x, {{v0, ownerByte << 26}, {a0, ownerByte & 1}, {a1, (ownerByte >> kRefSlotShift) & kRefSlotMask}, {a2, cardId}});
    if (callStep(x, duel_eng::fn::HasFieldCardEffect, return_site::AfterEffectLookup) != 0) { x.ret(0); return; }
    if (guestWord(x, kBlockerWord) != 0) { x.ret(0); return; }
    const uint32_t player = guestWord(x, kTargetOverridePlayerB), zone = guestWord(x, kTargetOverrideZoneB);
    const FieldCardSlot &slot = x.at<FieldCardSlot>(slotAddressOf(x, player, zone));
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{a0, step::playerRecordAddress(x, player) + kFieldSlotsInRecord + 6}, {a1, step::playerRecordOffset(player)}, {v1, zone}});
    x.ret(slot.unknown06 != 0 ? 1 : 0);
}

/* After the pending step accepts the reference: 2 when either side's record word at +0xC is nonzero (owner first), else 1; 0 when refused. */
void recordWordLevel(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    if (callStep(x, fn::PendingStep, return_site::AfterPendingStep) == 0) { x.ret(0); return; }
    const uint32_t owner = referenceOwner(x, referenceAddress);
    const uint32_t ownerWord = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWordCOffset);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, x.moved(kDuelPlayerRecords, kModuleBase) + kRecordWordCOffset}, {a1, kPlayerRecordStride}, {v1, owner}, {v0, ownerWord}});
    if (ownerWord != 0) { x.ret(2); return; }
    x.c->r[v0] = 1;
    const uint32_t other = (1 - owner) & 1;
    const uint32_t otherWord = x.at<uint32_t>(step::playerRecordAddress(x, other) + kRecordWordCOffset);
    step::writeRecordProduct(x, other);
    x.c->r[v1] = otherWord;
    x.ret(otherWord != 0 ? 2 : 1);
}

/* For an occupied slot: forwards (code 0x35, 0x8000 added for a nonzero side, slot, whether the slot's +8 halfword is
 * zero, mode 4) to the notify step and returns its result. An empty slot leaves the result register untouched. */
void notifyOccupiedSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kCardIdMask;
    leaveResidue(x, {{a2, step::playerRecordOffset(side)}, {a3, slot * kFieldCardSlotStride}, {v1, cardBits}});
    if (cardBits == 0) return;
    const uint32_t code = (side != 0 ? kNotifyOpponentFlag : 0) | kNotifyCode;
    const uint32_t empty = x.at<uint16_t>(slotAddress + 8) == 0;
    leaveResidue(x, {{v0, empty}, {a0, code & 0xFFFF}, {a1, slot & 0xFFFF}, {a2, empty}, {a3, kNotifyMode}});
    x.ret(callStep(x, fn::SlotNotifyStep, return_site::AfterNotify));
}

/* True when the card-list step accepts the slot's card id and the slot's +8 halfword is nonzero. */
void listedSlotWithHalfword(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    x.c->r[s0] = step::playerRecordOffset(side);
    x.c->r[s1] = slot * kFieldCardSlotStride;
    x.c->r[s2] = 0;
    leaveResidue(x, {{v1, side & 1}, {v0, x.at<uint16_t>(slotAddress)}, {a0, x.at<uint16_t>(slotAddress) & kCardIdMask}});
    if (callStep(x, fn::CardListStep, return_site::AfterCardList) == 0) { x.ret(0); return; }
    x.ret(x.at<uint16_t>(slotAddress + 8) != 0 ? 1 : 0);
}

/* For (side, slot): the slot must be below 5, occupied and have a +8 halfword; then true when the slot check passes. */
void occupiedSlotChecked(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t side = x.arg(1), slot = x.arg(2);
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a0, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    if ((x.at<uint16_t>(slotAddress) & kCardIdMask) == 0) { x.ret(0); return; }
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    if (x.at<uint16_t>(slotAddress + 8) == 0) { x.ret(0); return; }
    leaveResidue(x, {{v0, x.at<uint16_t>(slotAddress + 8)}, {a0, side}, {a1, slot}});
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheck) != 0);
}

/* For (reference, side, slot below 5): the side must own the reference and the confirm step accept; then true unless the
 * slot is the second override entry's own (same side and zone). */
void confirmedUnlessOverrideSlot(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[s1] = side;
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    if (referenceOwner(x, referenceAddress) != side) { x.ret(0); return; }
    x.c->r[v0] = referenceOwner(x, referenceAddress);
    if (callStep(x, fn::ConfirmStep, return_site::AfterConfirm) == 0) { x.ret(0); return; }
    if (guestWord(x, kTargetOverridePlayerB) != side) { x.ret(1); return; }
    x.ret(guestWord(x, kTargetOverrideZoneB) == slot ? 0 : 1);
}

// clang-format off
SwapReg rAnchor({"libduel_eng.AnchorOrListedCard09F15E2C","libduel_eng",offsetOf(0x09F15E2C),anchorOrListedCard});
SwapReg rKeyGate({"libduel_eng.KeyMismatchGate09E91A50","libduel_eng",offsetOf(0x09E91A50),keyMismatchGate});
SwapReg rBits({"libduel_eng.CountSetBits09F46E7C","libduel_eng",offsetOf(0x09F46E7C),countSetBits});
SwapReg rValueDiffers({"libduel_eng.SlotValueDiffersFromReference09EC5D40","libduel_eng",offsetOf(0x09EC5D40),slotValueDiffersFromReference});
SwapReg rOverrideSlot({"libduel_eng.OverrideSlotUnlessBlocked09ED9ACC","libduel_eng",offsetOf(0x09ED9ACC),overrideSlotUnlessBlocked});
SwapReg rWordLevel({"libduel_eng.RecordWordLevel09EE01A8","libduel_eng",offsetOf(0x09EE01A8),recordWordLevel});
SwapReg rNotify({"libduel_eng.NotifyOccupiedSlot09F2DC54","libduel_eng",offsetOf(0x09F2DC54),notifyOccupiedSlot});
SwapReg rListedSlot({"libduel_eng.ListedSlotWithHalfword09E7E3DC","libduel_eng",offsetOf(0x09E7E3DC),listedSlotWithHalfword});
SwapReg rSlotChecked({"libduel_eng.OccupiedSlotChecked09EBD428","libduel_eng",offsetOf(0x09EBD428),occupiedSlotChecked});
SwapReg rConfirmedUnless({"libduel_eng.ConfirmedUnlessOverrideSlot09EC0C04","libduel_eng",offsetOf(0x09EC0C04),confirmedUnlessOverrideSlot});
// clang-format on
} // namespace
