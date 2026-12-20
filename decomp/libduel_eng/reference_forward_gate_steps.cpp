/* Ten small EU duel gates that forward a packed reference to another step under a kind, mode, count or range
 * condition.
 * See docs/tf1effects/REFERENCE_FORWARD_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t OwnerCountStep = offsetOf(0x09F4DB54);
constexpr uint32_t ForwardStepA = offsetOf(0x09ED4084);
constexpr uint32_t QueueStep = offsetOf(0x09F2A3FC);
constexpr uint32_t ScheduleStep = offsetOf(0x09F299CC);
constexpr uint32_t ModeForwardStep = offsetOf(0x09EE55C8);
constexpr uint32_t PairQueueStep = offsetOf(0x09F2BCEC);
constexpr uint32_t SlotPairStep = offsetOf(0x09F49CA0);
constexpr uint32_t ForwardStepB = offsetOf(0x09ED5AB0);
constexpr uint32_t ModeCheckStep = offsetOf(0x09EE38D8);
constexpr uint32_t CountdownStep = offsetOf(0x09E99478);
constexpr uint32_t ReferenceCheckStep = offsetOf(0x09ED30B8);
constexpr uint32_t FindIndexStep = offsetOf(0x09F4A7A0);
constexpr uint32_t ListStep = offsetOf(0x09F4DC3C);
constexpr uint32_t ForwardStepC = offsetOf(0x09ED319C);
constexpr uint32_t RangeLookupStep = offsetOf(0x09F678C8);
constexpr uint32_t RangeForwardStepA = offsetOf(0x09F675F0);
constexpr uint32_t RangeForwardStepB = offsetOf(0x09F67600);
constexpr uint32_t BelowLimitStep = offsetOf(0x09F678F0);
constexpr uint32_t AtLimitStep = offsetOf(0x09F67948);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCountA = 0x09EDF980, AfterForwardA = 0x09EDF99C, AfterQueue = 0x09EED168, AfterSchedule = 0x09EED188;
constexpr uint32_t AfterPairQueue = 0x09F02224, AfterModeForward = 0x09F02234, AfterSlotPair = 0x09F11518, AfterForwardB = 0x09F11538;
constexpr uint32_t AfterModeCheck = 0x09F5C224, AfterCountdown = 0x09F5C248, AfterReferenceCheck = 0x09ED9600, AfterFindIndex = 0x09ED9624;
constexpr uint32_t AfterList = 0x09EE2EE4, AfterForwardC = 0x09EE2F00, AfterRangeLookupA = 0x09F62E7C, AfterRangeForwardA = 0x09F62E88;
constexpr uint32_t AfterRangeLookupB = 0x09F62EBC, AfterRangeForwardB = 0x09F62EC8, AfterBelowLimit = 0x09F0BCB8, AfterAtLimit = 0x09F0BCCC;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefFlagByteOffset = 4, kRefKindByteOffset = 0x16;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeA = 0x7F, kSpecialModeB = 0x80;
constexpr uint32_t kKindGateValue = 0x23, kKindReference = 2, kOwnerCountLimit = 2, kScheduleArgument = 0x3E8;
constexpr uint32_t kQueueCardArgument = 5, kSlotLimit = 5, kUpperRangeMask = 0xFFFE0000, kSelectorLimit = 0x15;
constexpr uint32_t kListTable = 0x09F67B20;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }

/* With the packed field (byte +0x16 bits 2..3) zero and the owner count below 2 (signed): returns `09ED4084(reference,
 * second argument)`; otherwise 0. */
void forwardWhenOwnerCountBelowTwo(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const uint32_t field = (x.at<uint8_t>(referenceAddress + kRefKindByteOffset) >> 2) & 3;
    x.c->r[v0] = field;
    if (field != 0) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}});
    const uint32_t count = callStep(x, fn::OwnerCountStep, return_site::AfterCountA);
    const bool below = static_cast<int32_t>(count) < static_cast<int32_t>(kOwnerCountLimit);
    x.c->r[at] = below;
    if (!below) { x.ret(0); return; }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::ForwardStepA, return_site::AfterForwardA));
}

/* With bit 2 of byte +4 clear and `09F2A3FC(owner, 1)` nonzero: schedules `09F299CC(opponent, 0x3E8)`. Always returns 0. */
void scheduleWhenQueued(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t flagBit = (x.at<uint8_t>(referenceAddress + kRefFlagByteOffset) >> 2) & 1;
    x.c->r[v0] = flagBit;
    if (flagBit != 0) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, 1}, {a0, ownerByte & 1}});
    if (callStep(x, fn::QueueStep, return_site::AfterQueue) == 0) { x.ret(0); return; }
    const uint32_t ownerAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v1, ownerAgain & 1}, {v0, 1}, {a1, kScheduleArgument}, {a0, 1 - (ownerAgain & 1)}});
    callStep(x, fn::ScheduleStep, return_site::AfterSchedule);
    x.ret(0);
}

/* Special-mode word 0x7F: forwards (reference, second argument) to `09EE55C8`; word 0x80: queues `09F2BCEC(opponent, card
 * id, 5, halfword at the second argument)` and returns 0x7F. Always 0 otherwise. */
void specialModeForward(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        callStep(x, fn::ModeForwardStep, return_site::AfterModeForward);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t cardId = x.at<uint16_t>(referenceAddress);
    leaveResidue(x, {{a3, x.at<uint16_t>(second)}, {v1, ownerByte & 1}, {v0, 1}, {a1, cardId}, {a2, kQueueCardArgument},
                     {a0, 1 - (ownerByte & 1)}});
    callStep(x, fn::PairQueueStep, return_site::AfterPairQueue);
    x.ret(kSpecialModeA);
}

/* Forwards (first, second, slot) to `09ED5AB0` when the slot is 5 or more, or when `09F49CA0(second, slot)` is nonzero;
 * otherwise 0. */
void forwardUnlessSlotPairRejects(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[s2] = first;
    x.c->r[s1] = second;
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[at] = inRange;
    if (inRange) {
        leaveResidue(x, {{a0, second}, {a1, slot}});
        if (callStep(x, fn::SlotPairStep, return_site::AfterSlotPair) == 0) { x.ret(0); return; }
    }
    leaveResidue(x, {{a0, first}, {a1, second}, {a2, slot}});
    x.ret(callStep(x, fn::ForwardStepB, return_site::AfterForwardB));
}

/* Special-mode word 0x7F: runs `09E99478(owner, 1, 0, 0)` and returns 0; word 0x80: returns 0x7F when
 * `09EE38D8` is nonzero; otherwise 0. */
void specialModeCountdown(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a1, 1}, {a2, 0}, {a0, ownerByte & 1}, {a3, 0}});
        callStep(x, fn::CountdownStep, return_site::AfterCountdown);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    const uint32_t result = callStep(x, fn::ModeCheckStep, return_site::AfterModeCheck);
    x.ret(result != 0 ? kSpecialModeA : 0);
}

/* A kind-2 reference accepted by `09ED30B8`: whether the index lookup of (owner, nine-bit value) is non-negative. */
void indexFoundForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindReference}});
    if (kind != kKindReference) { x.ret(0); return; }
    if (callStep(x, fn::ReferenceCheckStep, return_site::AfterReferenceCheck) == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, static_cast<uint32_t>(ref.valueAndFlags) << 17}, {v1, ownerByte}, {a0, ownerByte & 1}, {a1, ref.nineBitValue()}});
    const uint32_t index = callStep(x, fn::FindIndexStep, return_site::AfterFindIndex);
    x.c->r[v0] = static_cast<int32_t>(index) < 0;
    x.ret(static_cast<int32_t>(index) >= 0 ? 1 : 0);
}

/* Kind 0x23, or the list step for (owner, table) finding nothing: returns `09ED319C(reference, second argument)`;
 * otherwise 0. */
void forwardUnlessListed(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindGateValue}});
    if (kind != kKindGateValue) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a1, x.moved(kListTable, kModuleBase)}, {a0, ownerByte & 1}});
        if (callStep(x, fn::ListStep, return_site::AfterList) != 0) { x.ret(0); return; }
    }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::ForwardStepC, return_site::AfterForwardC));
}

/* Values with bits in 0xFFFE0000 are passed on unchanged; smaller values go through the range lookup first. The result
 * and the first argument then go to the forward step, whose result is returned. */
uint32_t rangeCheckedForward(SwapCtx &x, uint32_t forward, uint32_t lookupReturn, uint32_t forwardReturn) {
    const uint32_t first = x.arg(0), value = x.arg(1);
    x.c->r[s0] = first;
    const uint32_t upper = value & kUpperRangeMask;
    x.c->r[v0] = upper;
    uint32_t forwarded = value;
    if (upper == 0) {
        x.c->r[a0] = value;
        forwarded = callStep(x, fn::RangeLookupStep, lookupReturn);
    }
    leaveResidue(x, {{a1, forwarded}, {a0, first}});
    return callStep(x, forward, forwardReturn);
}

void rangeCheckedForwardA(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.ret(rangeCheckedForward(x, fn::RangeForwardStepA, return_site::AfterRangeLookupA, return_site::AfterRangeForwardA));
}

void rangeCheckedForwardB(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.ret(rangeCheckedForward(x, fn::RangeForwardStepB, return_site::AfterRangeLookupB, return_site::AfterRangeForwardB));
}

/* Selector below 0x15 (signed): whether the selector equals `09F678F0(second argument)`; otherwise returns `09F67948()`. */
void selectorMatchesLimitStep(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t selector = x.arg(0), second = x.arg(1);
    x.c->r[s0] = selector;
    const bool below = static_cast<int32_t>(selector) < static_cast<int32_t>(kSelectorLimit);
    x.c->r[at] = below;
    if (!below) { x.ret(callStep(x, fn::AtLimitStep, return_site::AfterAtLimit)); return; }
    x.c->r[a0] = second;
    const uint32_t looked = callStep(x, fn::BelowLimitStep, return_site::AfterBelowLimit);
    x.c->r[v0] = selector ^ looked;
    x.ret(selector == looked ? 1 : 0);
}

// clang-format off
SwapReg rOwnerCount({"libduel_eng.ForwardWhenOwnerCountBelowTwo09EDF944","libduel_eng",offsetOf(0x09EDF944),forwardWhenOwnerCountBelowTwo});
SwapReg rSchedule({"libduel_eng.ScheduleWhenQueued09EED130","libduel_eng",offsetOf(0x09EED130),scheduleWhenQueued});
SwapReg rSpecialForward({"libduel_eng.SpecialModeForward09F021D8","libduel_eng",offsetOf(0x09F021D8),specialModeForward});
SwapReg rSlotPair({"libduel_eng.ForwardUnlessSlotPairRejects09F114E4","libduel_eng",offsetOf(0x09F114E4),forwardUnlessSlotPairRejects});
SwapReg rSpecialCountdown({"libduel_eng.SpecialModeCountdown09F5C1EC","libduel_eng",offsetOf(0x09F5C1EC),specialModeCountdown});
SwapReg rIndexFound({"libduel_eng.IndexFoundForReference09ED95D4","libduel_eng",offsetOf(0x09ED95D4),indexFoundForReference});
SwapReg rListed({"libduel_eng.ForwardUnlessListed09EE2EA4","libduel_eng",offsetOf(0x09EE2EA4),forwardUnlessListed});
SwapReg rRangeA({"libduel_eng.RangeCheckedForwardA09F62E58","libduel_eng",offsetOf(0x09F62E58),rangeCheckedForwardA});
SwapReg rRangeB({"libduel_eng.RangeCheckedForwardB09F62E98","libduel_eng",offsetOf(0x09F62E98),rangeCheckedForwardB});
SwapReg rSelector({"libduel_eng.SelectorMatchesLimitStep09F0BC94","libduel_eng",offsetOf(0x09F0BC94),selectorMatchesLimitStep});
// clang-format on
} // namespace
