/* Ten small EU duel gates over the slot a packed reference names: six that forward the reference to a step when the slot
 * still holds the reference's nine-bit value and a +8 halfword, and four slot-check or value-query variants.
 * See docs/tf1effects/SLOT_VALUE_FORWARD_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ForwardStepA = offsetOf(0x09EF8030);
constexpr uint32_t ForwardStepB = offsetOf(0x09EE55C8);
constexpr uint32_t ForwardStepC = offsetOf(0x09EE8094);
constexpr uint32_t ForwardStepD = offsetOf(0x09EE54E4);
constexpr uint32_t ForwardStepE = offsetOf(0x09EE3B5C);
constexpr uint32_t ForwardStepF = offsetOf(0x09EE56A0);
constexpr uint32_t SlotCheckStep = offsetOf(0x09F537D8);
constexpr uint32_t ReferenceStep = offsetOf(0x09ED2F9C);
constexpr uint32_t ModeStep = offsetOf(0x09F26030);
constexpr uint32_t ValueStep = offsetOf(0x09F5A204);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterForwardA = 0x09EF8648, AfterForwardB = 0x09F06220, AfterForwardC = 0x09F5D980;
constexpr uint32_t AfterForwardD = 0x09F5EAC8, AfterForwardE = 0x09F5FC08, AfterForwardF = 0x09F5FDBC;
constexpr uint32_t AfterReferenceStep = 0x09EDFDB8, AfterModeStep = 0x09EEF93C, AfterValueStep = 0x09EC6468, AfterSlotCheck = 0x09EC3A44;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 7, kRefFlagByteOffset = 4, kRefWordHalfwordOffset = 8;
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotLimit = 5, kSlotHalfword06 = 6, kSlotHalfword08 = 8;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t slotAddressOf(SwapCtx &x, uint32_t side, uint32_t slot) {
    return step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
}
bool slotBelowLimit(uint32_t slot) { return static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit); }
uint32_t cardBitsOf(SwapCtx &x, uint32_t slotAddress) { return x.at<uint16_t>(slotAddress) & kCardIdMask; }

/* The slot a reference names: owner = bit 0 of byte +2, slot = bits 1..5, with the reference's nine-bit value and the
 * value the slot holds. */
struct NamedSlot {
    uint32_t ownerByte, side, slot;
    uint32_t referenceValue;
    FieldSlotView view;
    bool valueMatches() const { return referenceValue == view.nineBitValue; }
};
NamedSlot readNamedSlot(SwapCtx &x, uint32_t referenceAddress) {
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    NamedSlot named{};
    named.ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    named.side = named.ownerByte & 1;
    named.slot = (named.ownerByte >> 1) & 0x1F;
    named.referenceValue = ref.nineBitValue();
    named.view = viewFieldSlot(x, named.side, named.slot);
    step::writeRecordProduct(x, named.side);
    return named;
}

/* When the named slot holds the reference's value and a nonzero +8 halfword, returns what `callee(reference)` returns;
 * otherwise 0. */
void forwardWhenValueAndHalfword(SwapCtx &x, uint32_t callee, uint32_t returnSite) {
    CallbackFrame<0> frame(x);
    const NamedSlot named = readNamedSlot(x, x.arg(0));
    leaveResidue(x, {{v0, named.view.nineBitValue}, {v1, named.view.lowBit}, {a2, named.referenceValue},
                     {a3, named.view.slotAddress - kFieldSlotsInRecord}, {t0, named.view.recordProduct},
                     {t1, named.slot * kFieldCardSlotStride}});
    if (!named.valueMatches()) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(named.view.slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.ret(callStep(x, callee, returnSite));
}

void forwardStepA(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepA, return_site::AfterForwardA); }
void forwardStepB(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepB, return_site::AfterForwardB); }
void forwardStepC(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepC, return_site::AfterForwardC); }
void forwardStepD(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepD, return_site::AfterForwardD); }
void forwardStepE(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepE, return_site::AfterForwardE); }
void forwardStepF(SwapCtx &x) { forwardWhenValueAndHalfword(x, fn::ForwardStepF, return_site::AfterForwardF); }

/* When the named slot holds the reference's value and a nonzero +8 halfword: whether `09ED2F9C(reference)` is nonzero. */
void referenceStepWhenValueAndHalfword(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const NamedSlot named = readNamedSlot(x, x.arg(0));
    leaveResidue(x, {{a1, named.side}, {v0, named.view.nineBitValue}, {v1, named.view.lowBit}, {a2, named.referenceValue},
                     {a3, named.view.slotAddress - kFieldSlotsInRecord}, {t0, named.view.recordProduct},
                     {t1, named.slot * kFieldCardSlotStride}});
    if (!named.valueMatches()) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(named.view.slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::ReferenceStep, return_site::AfterReferenceStep) != 0);
}

/* A reference whose bit 2 of byte +4 is clear and whose named slot holds its value calls `09F26030(side, slot)`.
 * Always returns 0. */
void notifyModeWhenValueMatches(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t flagBit = (x.at<uint8_t>(referenceAddress + kRefFlagByteOffset) >> 2) & 1;
    x.c->r[v0] = flagBit;
    if (flagBit != 0) { x.ret(0); return; }
    const NamedSlot named = readNamedSlot(x, referenceAddress);
    leaveResidue(x, {{a0, named.side}, {v0, named.view.nineBitValue}, {v1, named.view.lowBit}, {a1, named.slot}, {a2, named.referenceValue},
                     {a3, named.view.recordProduct}});
    if (!named.valueMatches()) { x.ret(0); return; }
    callStep(x, fn::ModeStep, return_site::AfterModeStep);
    x.ret(0);
}

/* Slot below 5 and occupied with a nonzero +8 halfword; then 1 when the reference's mode byte (+7) is 0, otherwise
 * whether its halfword +8 equals `09F5A204(side, slot)`. */
void valueStepEqualsReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = referenceAddress;
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a0, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    const uint32_t mode = x.at<uint8_t>(referenceAddress + kRefModeByteOffset);
    x.c->r[v0] = mode;
    if (mode == 0) { x.ret(1); return; }
    leaveResidue(x, {{a0, side}, {a1, slot}});
    const uint32_t value = callStep(x, fn::ValueStep, return_site::AfterValueStep);
    const uint32_t expected = x.at<uint16_t>(referenceAddress + kRefWordHalfwordOffset);
    leaveResidue(x, {{v1, expected}, {v0, expected ^ value}});
    x.ret(expected == value ? 1 : 0);
}

/* Slot below 5, occupied with a nonzero +8 halfword and a zero +6 halfword: true when the slot check returns zero. */
void slotCheckClearForCleanSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t side = x.arg(1), slot = x.arg(2);
    const bool inRange = slotBelowLimit(slot);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t slotAddress = slotAddressOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, step::playerRecordOffset(side)}});
    const uint32_t cardBits = cardBitsOf(x, slotAddress);
    x.c->r[v0] = cardBits;
    if (cardBits == 0) { x.ret(0); return; }
    const uint32_t halfword08 = x.at<uint16_t>(slotAddress + kSlotHalfword08);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    const uint32_t halfword06 = x.at<uint16_t>(slotAddress + kSlotHalfword06);
    x.c->r[v0] = halfword06;
    if (halfword06 != 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheck) == 0 ? 1 : 0);
}

// clang-format off
SwapReg rForwardA({"libduel_eng.ForwardWhenValueAndHalfwordA09EF85A8","libduel_eng",offsetOf(0x09EF85A8),forwardStepA});
SwapReg rForwardB({"libduel_eng.ForwardWhenValueAndHalfwordB09F06180","libduel_eng",offsetOf(0x09F06180),forwardStepB});
SwapReg rForwardC({"libduel_eng.ForwardWhenValueAndHalfwordC09F5D8E0","libduel_eng",offsetOf(0x09F5D8E0),forwardStepC});
SwapReg rForwardD({"libduel_eng.ForwardWhenValueAndHalfwordD09F5EA28","libduel_eng",offsetOf(0x09F5EA28),forwardStepD});
SwapReg rForwardE({"libduel_eng.ForwardWhenValueAndHalfwordE09F5FB68","libduel_eng",offsetOf(0x09F5FB68),forwardStepE});
SwapReg rForwardF({"libduel_eng.ForwardWhenValueAndHalfwordF09F5FD1C","libduel_eng",offsetOf(0x09F5FD1C),forwardStepF});
SwapReg rReference({"libduel_eng.ReferenceStepWhenValueAndHalfword09EDFD10","libduel_eng",offsetOf(0x09EDFD10),referenceStepWhenValueAndHalfword});
SwapReg rMode({"libduel_eng.NotifyModeWhenValueMatches09EEF898","libduel_eng",offsetOf(0x09EEF898),notifyModeWhenValueMatches});
SwapReg rValueStep({"libduel_eng.ValueStepEqualsReference09EC63D0","libduel_eng",offsetOf(0x09EC63D0),valueStepEqualsReference});
SwapReg rCleanSlot({"libduel_eng.SlotCheckClearForCleanSlot09EC39A0","libduel_eng",offsetOf(0x09EC39A0),slotCheckClearForCleanSlot});
// clang-format on
} // namespace
