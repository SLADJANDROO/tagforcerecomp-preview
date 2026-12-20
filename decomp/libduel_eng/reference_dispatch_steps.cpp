/* Ten small EU duel dispatchers over a packed reference: kind and mode gates that forward the reference to another
 * step, phase and special-mode gates, and owner-relative count comparisons.
 * See docs/tf1effects/REFERENCE_DISPATCH_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ForwardStepA = offsetOf(0x09ED319C);
constexpr uint32_t ForwardStepB = offsetOf(0x09EE5ADC);
constexpr uint32_t ForwardStepC = offsetOf(0x09EDA614);
constexpr uint32_t CardGateStep = offsetOf(0x09F4D2B8);
constexpr uint32_t OwnerCountStep = offsetOf(0x09F4DB54);
constexpr uint32_t PhaseStep = offsetOf(0x09ED3010);
constexpr uint32_t PhaseFollowStep = offsetOf(0x09ED3044);
constexpr uint32_t OwnerQueryStep = offsetOf(0x09E9D5DC);
constexpr uint32_t ListStep = offsetOf(0x09F4DC3C);
constexpr uint32_t ReferenceStep = offsetOf(0x09EB4918);
constexpr uint32_t OwnerFollowStep = offsetOf(0x09ED2FA4);
constexpr uint32_t PairCountStep = offsetOf(0x09F4F550);
constexpr uint32_t CountdownStepA = offsetOf(0x09F2E210);
constexpr uint32_t CountdownStepB = offsetOf(0x09F2FEBC);
constexpr uint32_t AccumulateStep = offsetOf(0x09E9964C);
constexpr uint32_t QueueStep = offsetOf(0x09F2A7EC);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterGate = 0x09ED43F4, AfterForwardA = 0x09ED4410, AfterGateB = 0x09EEAAB4, AfterForwardB = 0x09EEAAD0;
constexpr uint32_t AfterCountMode = 0x09EFAE78, AfterForwardMode = 0x09EFAE94, AfterPhaseStep = 0x09ED8D0C, AfterPhaseFollow = 0x09ED8D24;
constexpr uint32_t AfterEffectLookup = 0x09EDAA28, AfterForwardC = 0x09EDAA44, AfterOwnerCount = 0x09EDB054, AfterOwnerQuery = 0x09EDB084;
constexpr uint32_t AfterList = 0x09EE25D8, AfterReferenceStep = 0x09EE25EC, AfterOwnerFollow = 0x09EDD3AC, AfterPairCount = 0x09EDD3C0;
constexpr uint32_t AfterCountdownA = 0x09EFA7AC, AfterCountdownB = 0x09EFA7C0, AfterQueue = 0x09EFAA80, AfterAccumulate = 0x09EFAA68;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefCountHalfwordOffset = 0xC;
constexpr uint32_t kKindGateValue = 0x23, kGateCardId = 0x128B, kEffectCardId = 0x15D3;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeA = 0x7F, kSpecialModeB = 0x80, kSpecialArgument = 0x1F;
constexpr uint32_t kPhaseSecond = 2, kSlotLimit = 5;
constexpr uint32_t kListTable = 0x09F67AD0, kListRejected = 2;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }

/* Kind-gated forward: kind 0x23, or a nonzero gate step for card 0x128B, forwards (reference, second argument) to `step`
 * and returns its result; otherwise 0. */
void forwardUnlessGateRejects(SwapCtx &x, uint32_t gateReturn, uint32_t forward, uint32_t forwardReturn) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindGateValue}});
    if (kind != kKindGateValue) {
        x.c->r[a0] = kGateCardId;
        if (callStep(x, fn::CardGateStep, gateReturn) == 0) { x.ret(0); return; }
    }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, forward, forwardReturn));
}

void forwardUnlessGateRejectsA(SwapCtx &x) { forwardUnlessGateRejects(x, return_site::AfterGate, fn::ForwardStepA, return_site::AfterForwardA); }
void forwardUnlessGateRejectsB(SwapCtx &x) { forwardUnlessGateRejects(x, return_site::AfterGateB, fn::ForwardStepB, return_site::AfterForwardB); }

/* Unless the special-mode word is 0x80 and the owner-count step is nonzero for the owner: forwards (reference, second
 * argument) to `09EE5ADC` and returns its result; otherwise 0. */
void forwardUnlessSpecialOwnerCount(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v0, kSpecialModeB}, {v1, mode}});
    if (mode == kSpecialModeB) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}});
        if (callStep(x, fn::OwnerCountStep, return_site::AfterCountMode) != 0) { x.ret(0); return; }
    }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::ForwardStepB, return_site::AfterForwardMode));
}

/* In the second phase, true when the phase step is nonzero and the phase-follow step accepts (reference, second argument). */
void phaseFollowAccepted(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    const uint32_t phase = guestWord(x, kDuelPhase);
    leaveResidue(x, {{v1, phase}, {v0, kPhaseSecond}});
    if (phase != kPhaseSecond) { x.ret(0); return; }
    if (callStep(x, fn::PhaseStep, return_site::AfterPhaseStep) == 0) { x.ret(0); return; }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::PhaseFollowStep, return_site::AfterPhaseFollow) != 0);
}

/* Forwards (reference, second argument) to `09EDA614` when the slot named by the reference is below 5, or when the effect
 * lookup of card 0x15D3 finds something; otherwise returns 2. */
void forwardOrRejectByEffect(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t slot = (ownerByte >> 1) & 0x1F;
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    leaveResidue(x, {{v1, ownerByte}, {a1, slot}, {v0, inRange}});
    if (!inRange) {
        leaveResidue(x, {{a0, ownerByte & 1}, {a2, kEffectCardId}});
        if (callStep(x, duel_eng::fn::HasFieldCardEffect, return_site::AfterEffectLookup) == 0) { x.ret(2); return; }
    }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::ForwardStepC, return_site::AfterForwardC));
}

/* In the second phase, when the owner count step for the opponent is nonzero: whether the owner query step is nonzero. */
void ownerQueryInSecondPhase(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    leaveResidue(x, {{v0, 1}, {v1, owner}, {a0, 1 - owner}});
    if (callStep(x, fn::OwnerCountStep, return_site::AfterOwnerCount) == 0) { x.ret(0); return; }
    const uint32_t phase = guestWord(x, kDuelPhase);
    leaveResidue(x, {{v1, phase}, {v0, kPhaseSecond}});
    if (phase != kPhaseSecond) { x.ret(0); return; }
    const uint32_t ownerAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerAgain}, {a0, ownerAgain & 1}});
    x.ret(callStep(x, fn::OwnerQueryStep, return_site::AfterOwnerQuery) != 0);
}

/* 0 when the list step for the owner finds nothing; otherwise 2 unless the reference step's result is below the list
 * step's. */
void listCountCompared(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t table = x.moved(kListTable, kModuleBase);
    leaveResidue(x, {{v0, ownerByte}, {a1, table}, {a0, ownerByte & 1}});
    const uint32_t listed = callStep(x, fn::ListStep, return_site::AfterList);
    x.c->r[s0] = listed;
    if (listed == 0) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    const uint32_t value = callStep(x, fn::ReferenceStep, return_site::AfterReferenceStep);
    const bool below = static_cast<int32_t>(value) < static_cast<int32_t>(listed);
    x.c->r[v0] = below;
    x.ret(below ? 0 : kListRejected);
}

/* True when the owner follow step's result is not above the pair count step's (both nonzero). */
void followNotAbovePairCount(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, ownerByte & 1}});
    const uint32_t follow = callStep(x, fn::OwnerFollowStep, return_site::AfterOwnerFollow);
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    x.c->r[s0] = follow;
    leaveResidue(x, {{v1, ownerByteAgain}, {a1, 1}, {a0, ownerByteAgain & 1}});
    const uint32_t pairCount = callStep(x, fn::PairCountStep, return_site::AfterPairCount);
    if (pairCount == 0) { x.ret(0); return; }
    x.c->r[v0] = follow;
    if (follow == 0) { x.ret(0); return; }
    x.ret(static_cast<int32_t>(pairCount) >= static_cast<int32_t>(follow) ? 1 : 0);
}

/* Special-mode word 0x80: runs the countdown step for the reference and returns 0x7F; word 0x7F: runs the second
 * countdown step for the owner with argument 0x1F and returns 0; otherwise 0. */
void specialModeCountdown(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a1, kSpecialArgument}, {a0, ownerByte & 1}});
        callStep(x, fn::CountdownStepB, return_site::AfterCountdownB);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte << 26}, {a1, ownerByte & 1}, {a2, (ownerByte >> 1) & 0x1F}});
    callStep(x, fn::CountdownStepA, return_site::AfterCountdownA);
    x.ret(kSpecialModeA);
}

/* By the reference's halfword at +0xC (2 or 1): queues a step (2) or accumulates (1) for the opponent of the owner.
 * Always returns 0. */
void queueByCountHalfword(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = x.at<uint16_t>(referenceAddress + kRefCountHalfwordOffset);
    x.c->r[v0] = mode;
    x.c->r[a1] = 2;
    if (mode == 2) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{a2, 1}, {v0, ownerByte & 1}, {a0, 1 - (ownerByte & 1)}});
        callStep(x, fn::QueueStep, return_site::AfterQueue);
        x.ret(0);
        return;
    }
    x.c->r[a1] = 1;
    if (mode != 1) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{a2, 1}, {v0, ownerByte & 1}, {a0, 1 - (ownerByte & 1)}});
    callStep(x, fn::AccumulateStep, return_site::AfterAccumulate);
    x.ret(0);
}

// clang-format off
SwapReg rGateA({"libduel_eng.ForwardUnlessGateRejectsA09ED43C0","libduel_eng",offsetOf(0x09ED43C0),forwardUnlessGateRejectsA});
SwapReg rGateB({"libduel_eng.ForwardUnlessGateRejectsB09EEAA80","libduel_eng",offsetOf(0x09EEAA80),forwardUnlessGateRejectsB});
SwapReg rSpecialCount({"libduel_eng.ForwardUnlessSpecialOwnerCount09EFAE44","libduel_eng",offsetOf(0x09EFAE44),forwardUnlessSpecialOwnerCount});
SwapReg rPhaseFollow({"libduel_eng.PhaseFollowAccepted09ED8CD4","libduel_eng",offsetOf(0x09ED8CD4),phaseFollowAccepted});
SwapReg rEffect({"libduel_eng.ForwardOrRejectByEffect09EDA9F0","libduel_eng",offsetOf(0x09EDA9F0),forwardOrRejectByEffect});
SwapReg rOwnerQuery({"libduel_eng.OwnerQueryInSecondPhase09EDB030","libduel_eng",offsetOf(0x09EDB030),ownerQueryInSecondPhase});
SwapReg rListCompared({"libduel_eng.ListCountCompared09EE25B0","libduel_eng",offsetOf(0x09EE25B0),listCountCompared});
SwapReg rPairCount({"libduel_eng.FollowNotAbovePairCount09EDD390","libduel_eng",offsetOf(0x09EDD390),followNotAbovePairCount});
SwapReg rSpecialMode({"libduel_eng.SpecialModeCountdown09EFA76C","libduel_eng",offsetOf(0x09EFA76C),specialModeCountdown});
SwapReg rQueueByHalfword({"libduel_eng.QueueByCountHalfword09EFAA2C","libduel_eng",offsetOf(0x09EFAA2C),queueByCountHalfword});
// clang-format on
} // namespace
