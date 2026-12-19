/* Ten small EU duel steps that run follow-up native steps for a packed reference or a pair of arguments.
 * See docs/tf1effects/REFERENCE_FOLLOWUP_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ScoreStep = offsetOf(0x09F5A204);
constexpr uint32_t OwnerCheckStep = offsetOf(0x09F43D74);
constexpr uint32_t OwnerFollowStep = offsetOf(0x09ED2FA4);
constexpr uint32_t SearchByCode = offsetOf(0x09F54BF0);
constexpr uint32_t SearchByValue = offsetOf(0x09F4A7A0);
constexpr uint32_t Zone14EntryStep = offsetOf(0x09F2F408);
constexpr uint32_t LowHalfwordStep = offsetOf(0x09F5A690);
constexpr uint32_t DelegateStep = offsetOf(0x09F4ADF4);
constexpr uint32_t KindTwoStep = offsetOf(0x09EFF538);
constexpr uint32_t QueueModeStep = offsetOf(0x09F2BCEC);
constexpr uint32_t PrecheckStep = offsetOf(0x09EB9FC8);
constexpr uint32_t ConfirmStep = offsetOf(0x09F538AC);
constexpr uint32_t ForwardStep = offsetOf(0x09EE6F48);
constexpr uint32_t FieldEffectFollowStep = offsetOf(0x09F35970);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterScoreTurn = 0x09E7E8AC, AfterScoreOther = 0x09E7E8C0;
constexpr uint32_t AfterEffectA = 0x09E9D71C, AfterEffectB = 0x09E9D738;
constexpr uint32_t AfterOwnerCheck = 0x09EDD338, AfterOwnerFollow = 0x09EDD350;
constexpr uint32_t AfterSearchByCode = 0x09EE773C, AfterZone14Code = 0x09EE777C;
constexpr uint32_t AfterSearchByValue = 0x09EFF878, AfterZone14Value = 0x09EFF8B8;
constexpr uint32_t AfterLowHalfword = 0x09F0BD04, AfterDelegate = 0x09F0BD20;
constexpr uint32_t AfterQueueMode = 0x09F0917C, AfterKindTwo = 0x09F0918C;
constexpr uint32_t AfterPrecheck = 0x09EBB050, AfterConfirm = 0x09EBB070;
constexpr uint32_t AfterQueueModeFirst = 0x09EFDCD0, AfterForward = 0x09EFDCDC;
constexpr uint32_t AfterFieldEffect = 0x09F02A6C, AfterFieldEffectFollow = 0x09F02A84;
} // namespace return_site

constexpr uint32_t kScoreOffset = 2000;
constexpr uint32_t kFieldEffectCoordinateKind = 0x0B;
constexpr uint32_t kEffectCodeA = 0x16A1, kEffectCodeB = 0x1502;
constexpr uint32_t kRecordWord10Offset = 0x10;
constexpr uint32_t kSearchCode = 0x12E5;
constexpr uint32_t kZone14Offset = 0x710, kZoneEntryStride = 4;
constexpr uint32_t kSmallValueLimit = 0x15;
constexpr uint32_t kKindTwo = 2, kQueueModeKind = 0x11;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeValue = 0x80;
constexpr uint32_t kQueueModeOnce = 1;
constexpr uint32_t kRefOwnerByteOffset = 2, kPlayerZoneWordOffset = 0x14;
constexpr uint32_t kPackedHalfwordShift = 17, kNineBitShift = 23;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }

/* The value minus 2000 for the turn player's opponent, 2000 minus the value for the turn player. */
void scoreOffsetFromTurnPlayer(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t turnPlayer = guestWord(x, kDuelTurnPlayer);
    leaveResidue(x, {{v0, turnPlayer}});
    if (x.arg(0) == turnPlayer) {
        const uint32_t score = callStep(x, fn::ScoreStep, return_site::AfterScoreTurn);
        x.c->r[v1] = kScoreOffset;
        x.ret(kScoreOffset - score);
    } else {
        x.ret(callStep(x, fn::ScoreStep, return_site::AfterScoreOther) - kScoreOffset);
    }
}

/* True when the player holds a field effect coded 0x16A1, or a kind-1-or-2 field effect coded 0x1502. */
void hasEitherFieldEffect(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    leaveResidue(x, {{s0, player}, {a1, kFieldEffectCoordinateKind}, {a2, kEffectCodeA}});
    if (callStep(x, duel_eng::fn::HasFieldCardEffect, return_site::AfterEffectA) != 0) { x.ret(1); return; }
    leaveResidue(x, {{a0, player}, {a1, kFieldEffectCoordinateKind}, {a2, kEffectCodeB}});
    x.ret(callStep(x, duel_eng::fn::HasFieldCardEffectKind1Or2, return_site::AfterEffectB) != 0);
}

/* For a reference: when the owner check passes, true if the owner's record word at +0x10 plus the follow-up result is nonzero. */
void ownerStepsSumNonzero(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t owner = ownerByte & 1;
    leaveResidue(x, {{s0, referenceAddress}, {v0, ownerByte}, {a0, owner}});
    if (callStep(x, fn::OwnerCheckStep, return_site::AfterOwnerCheck) == 0) { x.ret(0); return; }
    leaveResidue(x, {{v0, ownerByte}, {a0, referenceAddress}, {a1, owner}});
    const uint32_t followResult = callStep(x, fn::OwnerFollowStep, return_site::AfterOwnerFollow);
    const uint32_t recordWord = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWord10Offset);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, step::playerRecordOffset(owner)}, {a1, owner}, {v1, recordWord}});
    x.ret(recordWord + followResult != 0);
}

/* The two zone-14 entry steps share their tail: given the search result `index`, hand the reference, its owner and the
 * address of that entry of the owner's zone-14 array to the entry step. A negative index does nothing. Returns 0. */
void applyToZone14Entry(SwapCtx &x, uint32_t referenceAddress, int32_t index, uint32_t returnSite) {
    if (index < 0) return;
    const uint32_t owner = referenceOwner(x, referenceAddress);
    const uint32_t record = step::playerRecordAddress(x, owner);
    const uint32_t entryBase = record + static_cast<uint32_t>(index) * kZoneEntryStride;
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v0, entryBase}, {v1, record}, {a0, referenceAddress}, {a1, owner}, {a2, entryBase + kZone14Offset}});
    callStep(x, fn::Zone14EntryStep, returnSite);
}
void zone14EntryForSearchCode(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    leaveResidue(x, {{s0, referenceAddress}, {v0, ownerByte}, {a0, ownerByte & 1}, {a1, kSearchCode}});
    const int32_t index = static_cast<int32_t>(callStep(x, fn::SearchByCode, return_site::AfterSearchByCode));
    applyToZone14Entry(x, referenceAddress, index, return_site::AfterZone14Code);
    x.ret(0);
}
void zone14EntryForSearchValue(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t valueShifted = static_cast<uint32_t>(ref.valueAndFlags) << kPackedHalfwordShift;
    leaveResidue(x, {{s0, referenceAddress}, {v0, valueShifted}, {v1, x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset)},
                     {a0, ref.player()}, {a1, ref.nineBitValue()}});
    const int32_t index = static_cast<int32_t>(callStep(x, fn::SearchByValue, return_site::AfterSearchByValue));
    applyToZone14Entry(x, referenceAddress, index, return_site::AfterZone14Value);
    x.ret(0);
}

/* Small values (below 0x15) are compared with the low halfword of one step; larger ones go to another step. */
void valueMatchesOrDelegates(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t value = x.arg(0), first = x.arg(1), second = x.arg(2);
    const bool isSmall = static_cast<int32_t>(value) < static_cast<int32_t>(kSmallValueLimit);
    leaveResidue(x, {{s0, value}, {at, isSmall}, {a0, first}, {a1, second}});
    if (isSmall) {
        const uint32_t low = callStep(x, fn::LowHalfwordStep, return_site::AfterLowHalfword) & 0xFFFF;
        x.ret(value == low);
    } else {
        x.c->r[a2] = value;
        x.ret(callStep(x, fn::DelegateStep, return_site::AfterDelegate));
    }
}

/* For a reference of kind 2 run the kind-two step; otherwise queue the mode step for its owner, card and nine-bit value. */
void queueStepUnlessKindTwo(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v0, kKindTwo}, {v1, ref.kind()}});
    if (ref.kind() == kKindTwo) { x.ret(callStep(x, fn::KindTwoStep, return_site::AfterKindTwo)); return; }
    const uint32_t valueShifted = static_cast<uint32_t>(ref.valueAndFlags) << kPackedHalfwordShift;
    leaveResidue(x, {{v0, valueShifted}, {v1, x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset)}, {a0, ref.player()},
                     {a1, ref.cardId}, {a2, kQueueModeKind}, {a3, ref.nineBitValue()}});
    callStep(x, fn::QueueModeStep, return_site::AfterQueueMode);
    x.ret(0);
}

/* The confirm step only runs, and its truth value only counts, while the precheck step returned exactly 1. */
void queryWhenPrecheckIsOne(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1), third = x.arg(2);
    leaveResidue(x, {{s2, first}, {s1, second}, {s0, third}});
    if (callStep(x, fn::PrecheckStep, return_site::AfterPrecheck) != 1) { x.c->r[v1] = 1; x.ret(0); return; }
    leaveResidue(x, {{v1, 1}, {a0, first}, {a1, second}, {a2, third}});
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirm) != 0);
}

/* While the special-mode word holds 0x80, queue the mode step for the reference first; then forward (reference, a1). */
void forwardStepAfterModeQueue(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{s1, referenceAddress}, {s0, second}, {v0, kSpecialModeValue}, {v1, mode}});
    if (mode == kSpecialModeValue) {
        const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
        leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, kQueueModeOnce}, {a3, 0}});
        callStep(x, fn::QueueModeStep, return_site::AfterQueueModeFirst);
    }
    leaveResidue(x, {{a0, referenceAddress}, {a1, second}});
    x.ret(callStep(x, fn::ForwardStep, return_site::AfterForward));
}

/* For a reference carrying a player byte (+0x14) and a zone byte (+0x15): when that player's field-effect list holds an
 * entry coded with the reference's card id, run the follow-up step. Always returns 0. */
void followUpWhenFieldEffectPresent(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t word = x.at<uint32_t>(referenceAddress + kPlayerZoneWordOffset);
    const uint32_t player = word & 0xFF, zone = (word >> 8) & 0xFF;
    leaveResidue(x, {{s2, referenceAddress}, {s1, player}, {s0, zone}, {v0, word & 0xFFFF}, {a0, player}, {a1, zone},
                     {a2, x.at<uint16_t>(referenceAddress)}});
    if (callStep(x, duel_eng::fn::HasFieldCardEffect, return_site::AfterFieldEffect) != 0) {
        leaveResidue(x, {{a0, referenceAddress}, {a1, player}, {a2, zone}});
        callStep(x, fn::FieldEffectFollowStep, return_site::AfterFieldEffectFollow);
    }
    x.ret(0);
}

// clang-format off
SwapReg rScore({"libduel_eng.ScoreOffsetFromTurnPlayer","libduel_eng",offsetOf(0x09E7E88C),scoreOffsetFromTurnPlayer});
SwapReg rEither({"libduel_eng.HasEitherFieldEffect16A1Or1502","libduel_eng",offsetOf(0x09E9D700),hasEitherFieldEffect});
SwapReg rSum({"libduel_eng.OwnerStepsSumNonzero09EDD31C","libduel_eng",offsetOf(0x09EDD31C),ownerStepsSumNonzero});
SwapReg rZoneCode({"libduel_eng.Zone14EntryForSearchCode09EE771C","libduel_eng",offsetOf(0x09EE771C),zone14EntryForSearchCode});
SwapReg rZoneValue({"libduel_eng.Zone14EntryForSearchValue09EFF850","libduel_eng",offsetOf(0x09EFF850),zone14EntryForSearchValue});
SwapReg rMatch({"libduel_eng.ValueMatchesOrDelegates09F0BCDC","libduel_eng",offsetOf(0x09F0BCDC),valueMatchesOrDelegates});
SwapReg rKind({"libduel_eng.QueueStepUnlessKindTwo09F0913C","libduel_eng",offsetOf(0x09F0913C),queueStepUnlessKindTwo});
SwapReg rPre({"libduel_eng.QueryWhenPrecheckIsOne09EBB02C","libduel_eng",offsetOf(0x09EBB02C),queryWhenPrecheckIsOne});
SwapReg rFwd({"libduel_eng.ForwardStepAfterModeQueue09EFDC88","libduel_eng",offsetOf(0x09EFDC88),forwardStepAfterModeQueue});
SwapReg rFollow({"libduel_eng.FollowUpWhenFieldEffectPresent09F02A34","libduel_eng",offsetOf(0x09F02A34),followUpWhenFieldEffectPresent});
// clang-format on
} // namespace
