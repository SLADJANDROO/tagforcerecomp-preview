/* Ten small EU duel gates that branch on a packed reference's kind, owner or mode (or on a duel global) and then answer
 * directly, forward to another step or send a command.
 * See docs/tf1effects/REFERENCE_BRANCH_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t PhaseRatingStep = offsetOf(0x09F4C704);
constexpr uint32_t ForwardStep = offsetOf(0x09EDA614);
constexpr uint32_t TurnStateStep = offsetOf(0x09ED3010);
constexpr uint32_t ReferenceStateStep = offsetOf(0x09EB4918);
constexpr uint32_t ReferenceTableStep = offsetOf(0x09EB49C8);
constexpr uint32_t OwnerLookupStep = offsetOf(0x09F4EC5C);
constexpr uint32_t OwnerNotifyStep = offsetOf(0x09E9970C);
constexpr uint32_t CardClassStep = offsetOf(0x09F67948);
constexpr uint32_t SendCommandStep = offsetOf(0x09F240B4);
constexpr uint32_t ResultStep = offsetOf(0x09EF32C0);
constexpr uint32_t ScheduleStep = offsetOf(0x09F28B88);
constexpr uint32_t KindStateStep = offsetOf(0x09ED30B8);
constexpr uint32_t FindIndexStep = offsetOf(0x09F4A7A0);
constexpr uint32_t ResolveCardStep = offsetOf(0x09F469A8);
constexpr uint32_t ValidateCardStep = offsetOf(0x09F4FAEC);
constexpr uint32_t KeyIndexStep = offsetOf(0x09E7DEB0);
constexpr uint32_t KeyCheckStep = offsetOf(0x09E6DF2C);
constexpr uint32_t PendingCheckStep = offsetOf(0x09F5BC74);
constexpr uint32_t PostEventStep = offsetOf(0x09F38F00);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterPhaseRating = 0x09EDA984, AfterForward = 0x09EDA9A0, AfterTurnState = 0x09EDB2E4, AfterReferenceState = 0x09EDB2F4;
constexpr uint32_t AfterOwnerStateA = 0x09EE09E4, AfterReferenceTable = 0x09EE0A04, AfterOwnerLookup = 0x09EECFB4, AfterOwnerNotify = 0x09EECFD8;
constexpr uint32_t AfterCardClass = 0x09F1E578, AfterSend = 0x09F1E590, AfterResult = 0x09F61A74, AfterSchedule = 0x09F61ABC;
constexpr uint32_t AfterKindState = 0x09ED6DE0, AfterFindIndex = 0x09ED6E04, AfterResolveCard = 0x09F4ADB4, AfterValidateCard = 0x09F4ADCC;
constexpr uint32_t AfterKeyIndex = 0x09E7289C, AfterKeyCheck = 0x09E728E0, AfterPendingCheck = 0x09EB31C8, AfterPostEvent = 0x09EB3210;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefFlagsByteOffset = 4, kRefWordOffset = 0xE;
constexpr uint32_t kKindThreshold = 5, kKindIndirect = 0x16, kKindLookup = 2, kKindRangeBase = 8, kKindRangeCount = 2;
constexpr uint32_t kPhaseMain1 = 2, kPhaseRatingKey = 0x13F2, kForwardFlag = 2;
constexpr uint32_t kModeFieldShift = 4, kModeFieldMask = 3, kModeFieldClear = 3;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeSeven = 0x7E, kScheduleDelay = 0x7D0;
constexpr uint32_t kKeyTableOffset = 0x120, kKeyTableStride = 4, kCardIdMask = 0x1FFF, kClassKey = 0x12EC, kSendKind = 0xB;
constexpr uint32_t kIndirectCard = 0x1A74, kNoIndex = 0xFFFFFFFF;
constexpr uint32_t kReferenceTable = 0x09EC4464, kKeyIndexTable = 0x09E727A0;
constexpr uint32_t kPendingWord = 0x09F7D468, kPendingNone = 0xFFFF, kStateSnapshot = 0x09F7D464, kSavedFlagWord = 0x09F77884;
constexpr uint32_t kEventFlagSet = 0x8000, kEventBase = 0xB, kEventMask = 0xFFFF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t keyEntryOf(SwapCtx &x, uint32_t side, uint32_t index) {
    return x.at<uint16_t>(step::playerRecordAddress(x, side) + index * kKeyTableStride + kKeyTableOffset);
}

/* Reference kind bits (byte +2 bits 1..5) below 5, or the phase not Main 1, or the phase step answering nonzero:
 * returns `09EDA614(reference, second argument)`; otherwise 2. */
void forwardUnlessPhaseRejects(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const uint32_t kindBits = (ownerByteOf(x, referenceAddress) >> 1) & 0x1F;
    bool forward = true;
    if (kindBits < kKindThreshold) {
        x.c->r[v0] = 1;
    } else {
        const uint32_t phase = guestWord(x, kDuelPhase);
        leaveResidue(x, {{v1, phase}, {v0, kPhaseMain1}});
        if (phase == kPhaseMain1) {
            x.c->r[a0] = kPhaseRatingKey;
            forward = callStep(x, fn::PhaseRatingStep, return_site::AfterPhaseRating) != 0;
        }
    }
    if (!forward) { x.ret(kForwardFlag); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::ForwardStep, return_site::AfterForward));
}

/* When it is the reference owner's turn and the turn-state step and the reference-state step both answer nonzero: 2.
 * Otherwise 3 when the mode field (byte +3 bits 4..5) is zero, else 0. */
void modeCodeForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t turn = guestWord(x, kDuelTurnPlayer);
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{v1, turn}, {v0, owner}});
    if (turn == owner && callStep(x, fn::TurnStateStep, return_site::AfterTurnState) != 0) {
        x.c->r[a0] = referenceAddress;
        if (callStep(x, fn::ReferenceStateStep, return_site::AfterReferenceState) != 0) { x.ret(kForwardFlag); return; }
    }
    const uint32_t modeByte = x.at<uint8_t>(referenceAddress + kRefModeByteOffset);
    x.ret(((modeByte >> kModeFieldShift) & kModeFieldMask) != 0 ? 0 : kModeFieldClear);
}

/* Kind 8 or 9, the reference-state step answering exactly 1 and the table step accepting the reference: 2; otherwise 0. */
void tableCodeForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kindOffset = referenceKind(x, referenceAddress) - kKindRangeBase;
    const bool inRange = kindOffset < kKindRangeCount;
    leaveResidue(x, {{at, inRange}, {v0, kindOffset}});
    if (!inRange) { x.ret(0); return; }
    const uint32_t state = callStep(x, fn::ReferenceStateStep, return_site::AfterOwnerStateA);
    x.c->r[v1] = 1;
    if (state != 1) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = x.moved(kReferenceTable, kModuleBase);
    x.ret(callStep(x, fn::ReferenceTableStep, return_site::AfterReferenceTable) != 0 ? kForwardFlag : 0);
}

/* Flag bit 2 of byte +4 clear and the owner lookup answering nonzero for the opponent: notifies the opponent through
 * `09E9970C(opponent, 0xFFFF)`. Always returns 0. */
void notifyOpponentWhenIdle(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t busy = (x.at<uint8_t>(referenceAddress + kRefFlagsByteOffset) >> 2) & 1;
    x.c->r[v0] = busy;
    if (busy) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{v0, 1}, {v1, owner}, {a1, kNoIndex}, {a0, 1 - owner}});
    if (callStep(x, fn::OwnerLookupStep, return_site::AfterOwnerLookup) != 0) {
        const uint32_t ownerAgain = ownerByteOf(x, referenceAddress) & 1;
        leaveResidue(x, {{v0, ownerAgain}, {a2, 1}, {a1, kEventMask}, {a0, 1 - ownerAgain}});
        callStep(x, fn::OwnerNotifyStep, return_site::AfterOwnerNotify);
    }
    x.ret(0);
}

/* Looks up the card id in the side's key table entry `slot`; when the class step accepts it, sends command 0xB for (side,
 * slot) and returns its result; otherwise returns the class step's result (0). */
void sendWhenCardClassAccepted(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t entry = keyEntryOf(x, side, slot);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {a0, step::playerRecordOffset(side)}, {v0, entry}, {a1, kClassKey}});
    x.c->r[a0] = entry & kCardIdMask;
    if (callStep(x, fn::CardClassStep, return_site::AfterCardClass) == 0) { x.ret(0); return; }
    leaveResidue(x, {{a0, side}, {a2, slot}, {a1, kSendKind}});
    x.ret(callStep(x, fn::SendCommandStep, return_site::AfterSend));
}

/* Runs the result step for the reference; special-mode word 0x7E marks the reference word at `+0xE` as 1. A zero result
 * with that word still zero schedules `09F28B88(reference, owner, 0x7D0)`. Returns the result step's value. */
void resultWithScheduleFallback(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    const uint32_t result = callStep(x, fn::ResultStep, return_site::AfterResult);
    x.c->r[s0] = result;
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeSeven}});
    if (mode == kSpecialModeSeven) {
        x.c->r[v0] = 1;
        x.at<uint16_t>(referenceAddress + kRefWordOffset) = 1;
    }
    if (result != 0) { x.ret(result); return; }
    const uint32_t word = x.at<uint16_t>(referenceAddress + kRefWordOffset);
    x.c->r[v0] = word;
    if (word == 0) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a0, referenceAddress}, {a2, kScheduleDelay}, {a1, ownerByte & 1}});
        callStep(x, fn::ScheduleStep, return_site::AfterSchedule);
    }
    x.ret(result);
}

/* Kind 0x16: 1. Kind 2 with a nonzero kind-state step: whether `09F4A7A0(owner, nine-bit value of halfword +4)` is
 * non-negative. Otherwise 0. */
void indexFoundForIndirectKind(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindIndirect}});
    if (kind == kKindIndirect) { x.ret(1); return; }
    x.c->r[v0] = kKindLookup;
    if (kind != kKindLookup) { x.ret(0); return; }
    if (callStep(x, fn::KindStateStep, return_site::AfterKindState) == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v1, ownerByte}, {v0, static_cast<uint32_t>(ref.valueAndFlags) << 17}, {a0, ownerByte & 1}, {a1, ref.nineBitValue()}});
    const uint32_t index = callStep(x, fn::FindIndexStep, return_site::AfterFindIndex);
    x.ret(static_cast<int32_t>(index) >= 0 ? 1 : 0);
}

/* Card id of the reference's halfword at `+0`; anything but the indirect card 0x1A74 is returned unchanged. For 0x1A74 the
 * resolver `09F469A8(reference, 0x1A74)` gives a replacement: 0x1A74 again when it is -1 or the validate step accepts it,
 * otherwise the replacement. */
void resolveIndirectCard(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t raw = x.at<uint16_t>(referenceAddress);
    const uint32_t card = raw & kCardIdMask;
    x.c->r[s0] = card;
    leaveResidue(x, {{v1, raw}, {v0, kIndirectCard}});
    if (card != kIndirectCard) { x.ret(card); return; }
    x.c->r[a1] = card;
    const uint32_t replacement = callStep(x, fn::ResolveCardStep, return_site::AfterResolveCard);
    x.c->r[s0] = replacement;
    x.c->r[a1] = kNoIndex;
    if (replacement == kNoIndex) { x.ret(kIndirectCard); return; }
    x.c->r[a0] = replacement;
    x.ret(callStep(x, fn::ValidateCardStep, return_site::AfterValidateCard) != 0 ? kIndirectCard : replacement);
}

/* Finds the key index of the side with `09E7DEB0(side, table, 1, 1)`; a negative index gives 0. Otherwise 1 when the key
 * check `09E6DF2C(side, 1, card id of the side's key entry at that index)` answers zero, else 0. */
void keyCheckAnswersZero(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t side = x.arg(0);
    x.c->r[s0] = side;
    leaveResidue(x, {{a1, x.moved(kKeyIndexTable, kModuleBase)}, {a2, 1}, {a3, 1}});
    const uint32_t index = callStep(x, fn::KeyIndexStep, return_site::AfterKeyIndex);
    if (static_cast<int32_t>(index) < 0) { x.ret(0); return; }
    const uint32_t entry = keyEntryOf(x, side, index);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {v0, entry}, {a0, side}, {a1, 1}, {a2, entry & kCardIdMask}});
    x.ret(callStep(x, fn::KeyCheckStep, return_site::AfterKeyCheck) == 0 ? 1 : 0);
}

/* With the pending word at `09F7D468` equal to 0xFFFF and the pending check answering zero: stores the snapshot word
 * `09F7D464` into the pending word and posts event `0xB` (flag 0x8000 added when the word at `09F77884` is nonzero).
 * Otherwise returns whatever the register holds (no value is produced). */
void postEventWhenPendingClear(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t pending = guestWord(x, kPendingWord);
    leaveResidue(x, {{a0, pending}, {v1, kPendingNone}});
    if (pending != kPendingNone) return;
    if (callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheck) != 0) return;
    const uint32_t snapshot = guestWord(x, kStateSnapshot);
    x.at<uint32_t>(x.moved(kPendingWord, kModuleBase)) = snapshot;
    const uint32_t flagged = guestWord(x, kSavedFlagWord);
    const uint32_t event = ((flagged != 0 ? kEventFlagSet : 0) | kEventBase) & kEventMask;
    leaveResidue(x, {{v1, next_callbacks::upperAddress(x, offsetOf(kPendingWord))}, {v0, event}, {a0, event}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::PostEventStep, return_site::AfterPostEvent);
}

// clang-format off
SwapReg rForwardPhase({"libduel_eng.ForwardUnlessPhaseRejects09EDA93C","libduel_eng",offsetOf(0x09EDA93C),forwardUnlessPhaseRejects});
SwapReg rModeCode({"libduel_eng.ModeCodeForReference09EDB2B8","libduel_eng",offsetOf(0x09EDB2B8),modeCodeForReference});
SwapReg rTableCode({"libduel_eng.TableCodeForReference09EE09B4","libduel_eng",offsetOf(0x09EE09B4),tableCodeForReference});
SwapReg rNotify({"libduel_eng.NotifyOpponentWhenIdle09EECF74","libduel_eng",offsetOf(0x09EECF74),notifyOpponentWhenIdle});
SwapReg rSendClass({"libduel_eng.SendWhenCardClassAccepted09F1E52C","libduel_eng",offsetOf(0x09F1E52C),sendWhenCardClassAccepted});
SwapReg rResult({"libduel_eng.ResultWithScheduleFallback09F61A5C","libduel_eng",offsetOf(0x09F61A5C),resultWithScheduleFallback});
SwapReg rIndirectKind({"libduel_eng.IndexFoundForIndirectKind09ED6DA0","libduel_eng",offsetOf(0x09ED6DA0),indexFoundForIndirectKind});
SwapReg rResolveCard({"libduel_eng.ResolveIndirectCard09F4AD84","libduel_eng",offsetOf(0x09F4AD84),resolveIndirectCard});
SwapReg rKeyCheck({"libduel_eng.KeyCheckAnswersZero09E72878","libduel_eng",offsetOf(0x09E72878),keyCheckAnswersZero});
SwapReg rPostEvent({"libduel_eng.PostEventWhenPendingClear09EB31A4","libduel_eng",offsetOf(0x09EB31A4),postEventWhenPendingClear});
// clang-format on
} // namespace
