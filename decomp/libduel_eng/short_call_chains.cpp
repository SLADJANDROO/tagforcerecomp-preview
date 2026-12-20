/* Ten short EU duel routines that chain two or three native calls: first-success checks, a guarded forward, a
 * three-way conjunction, a flush of the pending record and two helpers built around a packed reference.
 * See docs/tf1effects/SHORT_CALL_CHAINS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t LookupFlag = offsetOf(0x09F4C704), ForwardWithCode = offsetOf(0x09EA7A04);
constexpr uint32_t CheckSlot = offsetOf(0x09F465C0), ClearSlot = offsetOf(0x09F28A68), NotifySlot = offsetOf(0x09F2BCEC);
constexpr uint32_t PrepareMode = offsetOf(0x09EB14F4), SetMode = offsetOf(0x09F4B900);
constexpr uint32_t PlayerHasKind = offsetOf(0x09F4D838), ForwardReference = offsetOf(0x09EDC1BC);
constexpr uint32_t ProbeSlot = offsetOf(0x09F4FAEC), ForwardOnly = offsetOf(0x09F67A40);
constexpr uint32_t NotifyRecord = offsetOf(0x09F450D8), NotifyKind = offsetOf(0x09F62D88);
constexpr uint32_t TestCondition = offsetOf(0x09F0E974), ReadCondition = offsetOf(0x09F0E8AC), ApplyCondition = offsetOf(0x09F2DCE4);
constexpr uint32_t FirstCheck = offsetOf(0x09ED30B8), SecondCheck = offsetOf(0x09ED3010), ThirdCheck = offsetOf(0x09EDD064);
constexpr uint32_t OwnerCount = offsetOf(0x09F54018), ReferenceCount = offsetOf(0x09EC76B4), ForwardIfFewer = offsetOf(0x09ED3110);
constexpr uint32_t ReferenceValue = offsetOf(0x09EC763C), ReferenceTest = offsetOf(0x09ED2DF0), ForwardTested = offsetOf(0x09EE3264);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterLookupFirst = 0x09EA7B54, AfterLookupSecond = 0x09EA7B6C, AfterForwardCode = 0x09EA7B84;
constexpr uint32_t AfterCheckSlot = 0x09EA88C0, AfterClearSlot = 0x09EA88D4, AfterNotifySlot = 0x09EA88E8;
constexpr uint32_t AfterPrepare = 0x09EB16EC, AfterSetFirst = 0x09EB16FC, AfterSetSecond = 0x09EB1714;
constexpr uint32_t AfterKindOwner0 = 0x09EDE1F4, AfterKindOwner1 = 0x09EDE208, AfterForwardReference = 0x09EDE21C;
constexpr uint32_t AfterCheckSlotAlt = 0x09F49C60, AfterProbe = 0x09F49C78, AfterForwardOnly = 0x09F49C90;
constexpr uint32_t AfterNotifyRecord = 0x09F3CE38, AfterNotifyKind = 0x09F3CE4C;
constexpr uint32_t AfterTestCondition = 0x09EEA39C, AfterReadCondition = 0x09EEA3B0, AfterApplyCondition = 0x09EEA3CC;
constexpr uint32_t AfterFirst = 0x09EDF58C, AfterSecond = 0x09EDF5A4, AfterThird = 0x09EDF5BC;
constexpr uint32_t AfterOwnerCount = 0x09EDB5A4, AfterReferenceCount = 0x09EDB5B0, AfterForwardIfFewer = 0x09EDB5CC;
constexpr uint32_t AfterValue = 0x09EE053C, AfterTest = 0x09EE0560, AfterForwardTested = 0x09EE0574;
} // namespace return_site

constexpr uint32_t kCodeA = 0x148E, kCodeB = 0x14DA, kForwardCode = 0x1481;
constexpr uint32_t kSlotKind = 0xB, kSlotCode = 0x151E, kSlotNotifyMode = 5;
constexpr uint32_t kModeWordOffset = 0x10C090, kModeStateOffset = 0x111C78, kModeStateValue = 2;
constexpr uint32_t kKindSix = 6;
constexpr uint32_t kProbeCode = 0x1407;
constexpr uint32_t kPendingRecord = 0x10D0C0, kPendingFlagBit = 0x8000, kPendingPosted = 0x10D8CC, kPendingNotifyKind = 0x24;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t upper(SwapCtx &x, uint32_t offset) { return next_callbacks::upperAddress(x, offset); }

/* 09EA7B3C(a0): 1 when `09F4C704(0x148E)` or `09F4C704(0x14DA)` is nonzero; otherwise `09EA7A04(a0, 0x1481)`. */
void anyCodeOrForward(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[a0] = kCodeA;
    if (callStep(x, fn::LookupFlag, return_site::AfterLookupFirst) != 0) { x.ret(1); return; }
    x.c->r[a0] = kCodeB;
    if (callStep(x, fn::LookupFlag, return_site::AfterLookupSecond) != 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = kForwardCode;
    x.ret(callStep(x, fn::ForwardWithCode, return_site::AfterForwardCode));
}

/* 09EA88A4(a0): 1 when `09F465C0(a0, 0xB, 0x151E)` is zero; otherwise clears and notifies slot 0x151E of `a0`
 * (`09F28A68`, `09F2BCEC(.., 5, 0)`) and returns 0. */
void clearSlotUnlessChecked(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kSlotCode;
    if (callStep(x, fn::CheckSlot, return_site::AfterCheckSlot) == 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = kSlotCode;
    callStep(x, fn::ClearSlot, return_site::AfterClearSlot);
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = kSlotCode;
    x.c->r[a2] = kSlotNotifyMode;
    x.c->r[a3] = 0;
    callStep(x, fn::NotifySlot, return_site::AfterNotifySlot);
    x.ret(0);
}

/* 09EB16D8(a0): `09EB14F4()`, then `09F4B900(mode word, a0)` and `09F4B900(1 - mode word, a0)`, sets the mode state
 * word at `111C78` to 2 and returns 1. */
void setBothModes(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    callStep(x, fn::PrepareMode, return_site::AfterPrepare);
    x.c->r[v0] = upper(x, kModeWordOffset);
    x.c->r[a0] = x.at<uint32_t>(x.addr(kModeWordOffset));
    x.c->r[a1] = x.c->r[s0];
    callStep(x, fn::SetMode, return_site::AfterSetFirst);
    x.c->r[v0] = x.at<uint32_t>(x.addr(kModeWordOffset));
    x.c->r[v1] = 1;
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[v1] - x.c->r[v0];
    callStep(x, fn::SetMode, return_site::AfterSetSecond);
    x.c->r[v1] = kModeStateValue;
    x.c->r[v0] = upper(x, kModeStateOffset);
    x.at<uint32_t>(x.addr(kModeStateOffset)) = kModeStateValue;
    x.ret(1);
}

/* 09EDE1D0(a0, a1): when `09F4D838(0, 6)` or `09F4D838(1, 6)` is nonzero, `09EDC1BC(a0, a1)`; otherwise 0. */
void forwardIfEitherPlayerHasKind(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s1] = x.arg(0);
    x.c->r[s0] = x.arg(1);
    x.c->r[a0] = 0;
    x.c->r[a1] = kKindSix;
    bool has = callStep(x, fn::PlayerHasKind, return_site::AfterKindOwner0) != 0;
    if (!has) {
        x.c->r[a0] = 1;
        x.c->r[a1] = kKindSix;
        has = callStep(x, fn::PlayerHasKind, return_site::AfterKindOwner1) != 0;
        if (!has) { x.ret(0); return; }
    }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardReference, return_site::AfterForwardReference));
}

/* 09F49C40(a0): 1 when `09F465C0(0, 0xB, 0x1407)` or `09F4FAEC(a0, -1)` is nonzero; otherwise `09F67A40(a0)`. */
void checkProbeOrForward(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[a0] = 0;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kProbeCode;
    if (callStep(x, fn::CheckSlot, return_site::AfterCheckSlotAlt) != 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = 0xFFFFFFFFu;
    if (callStep(x, fn::ProbeSlot, return_site::AfterProbe) != 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardOnly, return_site::AfterForwardOnly));
}

/* 09F3CDFC(): forwards the pending record (`10D0C0`: flag word, halfword, low byte and byte 1 of the second
 * halfword, third and fourth halfwords) to `09F450D8`, notifies `09F62D88(0x24)` and clears the posted word. */
void flushPendingRecord(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flagWord = x.at<uint16_t>(x.addr(kPendingRecord));
    const uint32_t second = x.at<uint16_t>(x.addr(kPendingRecord + 2));
    x.c->r[v1] = flagWord & kPendingFlagBit;
    x.c->r[v0] = second;
    x.c->r[a1] = second & 0xFFu;
    x.c->r[a2] = (second >> 8) & 0xFFu;
    x.c->r[a3] = x.at<uint16_t>(x.addr(kPendingRecord + 4));
    x.c->r[v0] = upper(x, kPendingRecord + 4);
    x.c->r[t0] = x.at<uint16_t>(x.addr(kPendingRecord + 6));
    x.c->r[v0] = upper(x, kPendingRecord + 6);
    x.c->r[a0] = x.c->r[v1] != 0;
    callStep(x, fn::NotifyRecord, return_site::AfterNotifyRecord);
    leaveResidue(x, {{a0, kPendingNotifyKind}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::NotifyKind, return_site::AfterNotifyKind);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

/* 09EEA380(a0): when `09F0E974(a0, 0, 0)` is nonzero, passes the low byte and the next byte of the halfword
 * `09F0E8AC(a0, 0)` returns to `09F2DCE4(a0, byte0, byte1, 0, 0)`; returns 0. */
void applyConditionWhenTested(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    if (callStep(x, fn::TestCondition, return_site::AfterTestCondition) != 0) {
        x.c->r[a0] = x.c->r[s0];
        x.c->r[a1] = 0;
        const uint32_t value = callStep(x, fn::ReadCondition, return_site::AfterReadCondition);
        x.c->r[a1] = value & 0xFFu;
        x.c->r[v0] = value & 0xFFFFu;
        x.c->r[a0] = x.c->r[s0];
        x.c->r[a2] = (x.c->r[v0] >> 8) & 0xFFu;
        x.c->r[a3] = 0;
        x.c->r[t0] = 0;
        callStep(x, fn::ApplyCondition, return_site::AfterApplyCondition);
    }
    x.ret(0);
}

/* 09EDF570(a0, a1): whether `09ED30B8(a0)`, `09ED3010(a0, a1)` and `09EDD064(a0, a1)` are all nonzero. */
void allThreeChecksPass(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s1] = x.arg(0);
    x.c->r[s0] = x.arg(1);
    if (callStep(x, fn::FirstCheck, return_site::AfterFirst) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    if (callStep(x, fn::SecondCheck, return_site::AfterSecond) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ThirdCheck, return_site::AfterThird) != 0 ? 1 : 0);
}

/* 09EDB57C(reference, a1): 0 unless the owner's count `09F54018(owner)` is below `09EC76B4(reference)` (signed);
 * then `09ED3110(reference, a1)`. */
void forwardWhenOwnerCountBelow(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s2] = reference;
    x.c->r[s1] = x.arg(1);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[s0] = callStep(x, fn::OwnerCount, return_site::AfterOwnerCount);
    x.c->r[a0] = x.c->r[s2];
    const uint32_t limit = callStep(x, fn::ReferenceCount, return_site::AfterReferenceCount);
    x.c->r[at] = static_cast<int32_t>(x.c->r[s0]) < static_cast<int32_t>(limit);
    if (x.c->r[at] == 0) {
        x.c->r[a0] = x.c->r[s2];
        x.c->r[a1] = x.c->r[s1];
        x.ret(callStep(x, fn::ForwardIfFewer, return_site::AfterForwardIfFewer));
        return;
    }
    x.ret(0);
}

/* 09EE0520(reference, a1): when `09ED2DF0(owner, 09EC763C(reference), nine-bit field of the halfword at +4, 0, 0)`
 * is nonzero, `09EE3264(reference, a1)`; otherwise 0. */
void forwardWhenReferenceTested(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[s0] = x.arg(1);
    x.c->r[s1] = reference;
    const uint32_t value = callStep(x, fn::ReferenceValue, return_site::AfterValue);
    x.c->r[v1] = x.at<uint16_t>(reference + 4);
    x.c->r[a0] = x.at<uint8_t>(reference + 2) & 1u;
    x.c->r[a1] = value;
    x.c->r[v0] = x.c->r[v1] << 17;
    x.c->r[a2] = x.c->r[v0] >> 23;
    x.c->r[a3] = 0;
    x.c->r[t0] = 0;
    if (callStep(x, fn::ReferenceTest, return_site::AfterTest) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardTested, return_site::AfterForwardTested));
}

// clang-format off
SwapReg rAnyCode({"libduel_eng.AnyCodeOrForward09EA7B3C","libduel_eng",offsetOf(0x09EA7B3C),anyCodeOrForward});
SwapReg rClearSlot({"libduel_eng.ClearSlotUnlessChecked09EA88A4","libduel_eng",offsetOf(0x09EA88A4),clearSlotUnlessChecked});
SwapReg rBothModes({"libduel_eng.SetBothModes09EB16D8","libduel_eng",offsetOf(0x09EB16D8),setBothModes});
SwapReg rKindFwd({"libduel_eng.ForwardIfEitherPlayerHasKind09EDE1D0","libduel_eng",offsetOf(0x09EDE1D0),forwardIfEitherPlayerHasKind});
SwapReg rProbe({"libduel_eng.CheckProbeOrForward09F49C40","libduel_eng",offsetOf(0x09F49C40),checkProbeOrForward});
SwapReg rFlush({"libduel_eng.FlushPendingRecord09F3CDFC","libduel_eng",offsetOf(0x09F3CDFC),flushPendingRecord});
SwapReg rCondition({"libduel_eng.ApplyConditionWhenTested09EEA380","libduel_eng",offsetOf(0x09EEA380),applyConditionWhenTested});
SwapReg rThree({"libduel_eng.AllThreeChecksPass09EDF570","libduel_eng",offsetOf(0x09EDF570),allThreeChecksPass});
SwapReg rCountBelow({"libduel_eng.ForwardWhenOwnerCountBelow09EDB57C","libduel_eng",offsetOf(0x09EDB57C),forwardWhenOwnerCountBelow});
SwapReg rTested({"libduel_eng.ForwardWhenReferenceTested09EE0520","libduel_eng",offsetOf(0x09EE0520),forwardWhenReferenceTested});
// clang-format on
} // namespace
