/* Ten small EU duel gates that read a per-player record word, the special-mode word or a card/slot table entry and then
 * answer directly, forward to another step or notify.
 * See docs/tf1effects/OWNER_WORD_GATE_STEPS.md.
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
constexpr uint32_t PendingResultStep = offsetOf(0x09F0FB94);
constexpr uint32_t PairCheckStep = offsetOf(0x09F24428);
constexpr uint32_t ReferenceCheckStep = offsetOf(0x09ED3110);
constexpr uint32_t TurnStateStep = offsetOf(0x09ED3010);
constexpr uint32_t RatingStep = offsetOf(0x09F4D13C);
constexpr uint32_t ConsumeStep = offsetOf(0x09F4C490);
constexpr uint32_t KindStateStep = offsetOf(0x09ED30B8);
constexpr uint32_t ForwardStep = offsetOf(0x09EDBDFC);
constexpr uint32_t PhaseRatingStep = offsetOf(0x09F4C704);
constexpr uint32_t BlockedStateStep = offsetOf(0x09ED2DCC);
constexpr uint32_t CardClassStep = offsetOf(0x09F67950);
constexpr uint32_t OpposingForwardStep = offsetOf(0x09F4735C);
constexpr uint32_t SlotNotifyStep = offsetOf(0x09F56DA8);
constexpr uint32_t DeriveCardStep = offsetOf(0x09F49E18);
constexpr uint32_t ModeNotifyStepA = offsetOf(0x09E9964C);
constexpr uint32_t ModeNotifyStepB = offsetOf(0x09E99478);
constexpr uint32_t CommandStep = offsetOf(0x09F35970);
constexpr uint32_t KindCommandStep = offsetOf(0x09E998C4);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterPendingResult = 0x09EDB3D0, AfterPairCheck = 0x09EDB3E4;
constexpr uint32_t AfterReferenceCheck = 0x09EDE98C, AfterTurnState = 0x09EDE9A4;
constexpr uint32_t AfterRating = 0x09EDD7F0, AfterConsume = 0x09EDD828;
constexpr uint32_t AfterKindState = 0x09EE0498, AfterForward = 0x09EE04AC;
constexpr uint32_t AfterPhaseRating = 0x09ED5A44, AfterBlockedState = 0x09ED5A8C;
constexpr uint32_t AfterCardClass = 0x09EDB44C, AfterOpposingForward = 0x09EDB47C;
constexpr uint32_t AfterSlotNotifyZero = 0x09E6CB28, AfterSlotNotifyNonZero = 0x09E6CB38;
constexpr uint32_t AfterDeriveCardLow = 0x09F16E94, AfterDeriveCardHigh = 0x09F16EA8;
constexpr uint32_t AfterModeNotifyA = 0x09EED2D8, AfterModeNotifyB = 0x09EED2EC;
constexpr uint32_t AfterKindCommand = 0x09EFB4A4, AfterCommand = 0x09EFB4D8;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefFlagsByteOffset = 4, kRefOwnerHalfwordOffset = 8;
constexpr uint32_t kRecordOwnerWordA = 0x10, kRecordOwnerWordB = 0xC, kRecordSlotsOffset = 0x38, kSlotStride = 20;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeA = 0x7F, kSpecialModeB = 0x80, kSpecialModeC = 0x7E;
constexpr uint32_t kKindBlocked = 0x23, kPhaseKey = 0x135D, kRatingKey = 0x178B, kRatingLimit = 2, kNineBitMaskShift = 17;
constexpr uint32_t kCardTable = 0x09F767AC, kCardIndirectA = 0x1716, kCardIndirectB = 0x1698, kCardIdMask = 0x1FFF;
constexpr uint32_t kDeriveModeLow = 2, kDeriveModeHigh = 5, kCounterWord = 0x09F7D51C, kCounterLimit = 6;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t recordWord(SwapCtx &x, uint32_t owner, uint32_t offset) { return x.at<uint32_t>(step::playerRecordAddress(x, owner) + offset); }

/* Owner's record word `+0x10` nonzero: 1. Otherwise whether `09F24428(owner, halfword +0 of the reference, 09F0FB94())`
 * is nonzero. */
void pairCheckUnlessOwnerFlagSet(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t flag = recordWord(x, owner, kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a1, owner}, {v1, step::playerRecordOffset(owner)}, {v0, flag}});
    if (flag != 0) { x.ret(1); return; }
    const uint32_t pending = callStep(x, fn::PendingResultStep, return_site::AfterPendingResult);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v1, ownerByte}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, pending}, {a0, ownerByte & 1}});
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheck) != 0 ? 1 : 0);
}

/* Both reference checks answering nonzero: whether the owner's record word `+0xC` is nonzero; otherwise 0. */
void ownerWordSetAfterChecks(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    if (callStep(x, fn::ReferenceCheckStep, return_site::AfterReferenceCheck) == 0) { x.ret(0); return; }
    x.c->r[a1] = second;
    x.c->r[a0] = referenceAddress;
    if (callStep(x, fn::TurnStateStep, return_site::AfterTurnState) == 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t word = recordWord(x, owner, kRecordOwnerWordB);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {v1, step::playerRecordOffset(owner)}});
    x.ret(word != 0 ? 1 : 0);
}

/* Rating step `09F4D13C(owner, halfword +0, kind bits)` of 2 or more (signed), phase nonzero and `09F4C490(opponent,
 * 0x178B, -1)` nonzero: 0. Every other outcome: 2. */
void ratingGateForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte << 26}, {a0, ownerByte & 1}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, (ownerByte >> 1) & 0x1F}});
    const uint32_t rating = callStep(x, fn::RatingStep, return_site::AfterRating);
    if (static_cast<int32_t>(rating) < static_cast<int32_t>(kRatingLimit)) { x.c->r[v0] = 1; x.ret(2); return; }
    x.c->r[v0] = 0;
    const uint32_t phase = guestWord(x, kDuelPhase);
    x.c->r[v0] = phase;
    if (phase == 0) { x.ret(2); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{v1, owner}, {v0, 1}, {a1, kRatingKey}, {a0, 1 - owner}, {a2, 0xFFFFFFFF}});
    x.ret(callStep(x, fn::ConsumeStep, return_site::AfterConsume) == 0 ? 2 : 0);
}

/* Owner's record word `+0x10` nonzero and `09ED30B8()` nonzero: returns `09EDBDFC(reference, second argument)`;
 * otherwise 0. */
void forwardWhenOwnerWordSet(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t word = recordWord(x, owner, kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a2, owner}, {v1, step::playerRecordOffset(owner)}, {v0, word}});
    if (word == 0) { x.ret(0); return; }
    if (callStep(x, fn::KindStateStep, return_site::AfterKindState) == 0) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::ForwardStep, return_site::AfterForward));
}

/* `09F4C704(0x135D)` zero and kind other than 0x23: whether `09ED2DCC(owner, 2, nine-bit value, 0, 0)` is nonzero.
 * Kind 0x23 gives 1; a nonzero phase step gives 0. */
void stateCheckUnlessBlocked(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    x.c->r[a0] = kPhaseKey;
    if (callStep(x, fn::PhaseRatingStep, return_site::AfterPhaseRating) != 0) { x.ret(0); return; }
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v0, kKindBlocked}, {v1, kind}});
    if (kind == kKindBlocked) { x.ret(1); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, static_cast<uint32_t>(ref.valueAndFlags) << kNineBitMaskShift}, {v1, ownerByte}, {a1, kRatingLimit},
                     {a0, ownerByte & 1}, {a2, ref.nineBitValue()}, {a3, 0}, {t0, 0}});
    x.ret(callStep(x, fn::BlockedStateStep, return_site::AfterBlockedState) != 0 ? 1 : 0);
}

/* Second reference present, with a different owner than the first: forwards it to `09F4735C` when the card class step
 * accepts its card id or its mode field is zero; otherwise 0. Same owner or no second reference: 0. */
void forwardForOpposingReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t first = x.arg(0), other = x.arg(1);
    x.c->r[s0] = other;
    if (other == 0) { x.ret(0); return; }
    const uint32_t firstOwner = ownerByteOf(x, first) & 1, otherOwner = ownerByteOf(x, other) & 1;
    leaveResidue(x, {{v0, firstOwner}, {v1, otherOwner}});
    if (firstOwner == otherOwner) { x.ret(0); return; }
    x.c->r[a0] = x.at<uint16_t>(other);
    if (callStep(x, fn::CardClassStep, return_site::AfterCardClass) == 0) {
        const uint32_t modeByte = x.at<uint8_t>(other + kRefModeByteOffset);
        const uint32_t modeField = (modeByte >> 4) & 3;
        x.c->r[v0] = modeField;
        if (modeField != 0) { x.ret(0); return; }
    }
    x.c->r[a0] = other;
    x.ret(callStep(x, fn::OpposingForwardStep, return_site::AfterOpposingForward));
}

/* Notifies `09F56DA8` for slot `slot` of the side's record; when the slot's halfword at `+0x38 + 20 * slot` is zero it is
 * set to 1 for the duration of the call and cleared afterwards. Returns the notify step's value. */
void notifyWithSlotToggle(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotOffset = slot * kSlotStride;
    const uint32_t slotAddress = step::playerRecordAddress(x, side) + kRecordSlotsOffset + slotOffset;
    x.c->r[s0] = slotAddress;
    const uint32_t value = x.at<uint16_t>(slotAddress);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slotOffset}, {v1, step::playerRecordOffset(side)}, {v0, value}});
    if (value != 0) { x.ret(callStep(x, fn::SlotNotifyStep, return_site::AfterSlotNotifyNonZero)); return; }
    x.c->r[v0] = 1;
    x.at<uint16_t>(slotAddress) = 1;
    const uint32_t result = callStep(x, fn::SlotNotifyStep, return_site::AfterSlotNotifyZero);
    x.at<uint16_t>(slotAddress) = 0;
    x.ret(result);
}

/* Card table entry `index` (word at `09F767AC + 4 * index`): 1 when the card (first argument) equals its 13-bit id at word
 * bits 13..25. For card 0x1716 or 0x1698 returns `09F49E18(low 13 bits of the entry, 5 or 2)`; otherwise 0. */
void cardMatchOrDerive(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t card = x.arg(0), index = x.arg(1);
    const uint32_t entryAddress = x.moved(kCardTable, kModuleBase) + index * 4;
    const uint32_t entry = x.at<uint32_t>(entryAddress);
    leaveResidue(x, {{v1, entryAddress}, {v0, (entry >> 13) & kCardIdMask}});
    if (card == ((entry >> 13) & kCardIdMask)) { x.ret(1); return; }
    x.c->r[v0] = kCardIndirectA;
    uint32_t mode = kDeriveModeHigh, returnSite = return_site::AfterDeriveCardHigh;
    if (card != kCardIndirectA) {
        x.c->r[v0] = kCardIndirectB;
        if (card != kCardIndirectB) { x.ret(0); return; }
        mode = kDeriveModeLow;
        returnSite = return_site::AfterDeriveCardLow;
    }
    const uint32_t half = x.at<uint16_t>(entryAddress);
    x.c->r[v0] = half;
    x.c->r[a1] = mode;
    x.c->r[a0] = half & kCardIdMask;
    x.ret(callStep(x, fn::DeriveCardStep, returnSite));
}

/* Owner-half flag bit 2 of byte `+4` clear: special-mode word 0x7F notifies `09E99478(owner bit of halfword +8, 1, 0, 1)`
 * and returns 0x7E; word 0x80 notifies `09E9964C(owner bit, 1, 1)` and returns 0x7F; otherwise 0. */
void specialModeNotifyPair(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t busy = (x.at<uint8_t>(referenceAddress + kRefFlagsByteOffset) >> 2) & 1;
    const uint32_t ownerHalfword = x.at<uint16_t>(referenceAddress + kRefOwnerHalfwordOffset);
    leaveResidue(x, {{v0, busy}, {v1, ownerHalfword}, {a0, ownerHalfword & 1}});
    if (busy) { x.ret(0); return; }
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        leaveResidue(x, {{a1, 1}, {a2, 0}, {a3, 1}});
        callStep(x, fn::ModeNotifyStepB, return_site::AfterModeNotifyB);
        x.ret(kSpecialModeC);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    leaveResidue(x, {{a1, 1}, {a2, 1}});
    callStep(x, fn::ModeNotifyStepA, return_site::AfterModeNotifyA);
    x.ret(kSpecialModeA);
}

/* Special-mode word 0x7F: the counter halfword at `09F7D51C` equal to 6 gives 0x80; otherwise sends
 * `09F35970(reference, opposing owner, counter - 1)` and returns 0. Word 0x80: sends `09E998C4(owner, kind bits)` and
 * returns 0x7F. Otherwise 0. */
void specialModeCommandForReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        const uint32_t counter = x.at<uint16_t>(x.moved(kCounterWord, kModuleBase));
        leaveResidue(x, {{v1, counter}, {v0, kCounterLimit}});
        if (counter == kCounterLimit) { x.ret(kSpecialModeB); return; }
        const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
        leaveResidue(x, {{a2, counter - 1}, {v1, owner}, {v0, 1}, {a1, 1 - owner}});
        callStep(x, fn::CommandStep, return_site::AfterCommand);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte << 26}, {a0, ownerByte & 1}, {a1, (ownerByte >> 1) & 0x1F}});
    callStep(x, fn::KindCommandStep, return_site::AfterKindCommand);
    x.ret(kSpecialModeA);
}

// clang-format off
SwapReg rPairCheck({"libduel_eng.PairCheckUnlessOwnerFlagSet09EDB38C","libduel_eng",offsetOf(0x09EDB38C),pairCheckUnlessOwnerFlagSet});
SwapReg rOwnerWord({"libduel_eng.OwnerWordSetAfterChecks09EDE970","libduel_eng",offsetOf(0x09EDE970),ownerWordSetAfterChecks});
SwapReg rRating({"libduel_eng.RatingGateForReference09EDD7C8","libduel_eng",offsetOf(0x09EDD7C8),ratingGateForReference});
SwapReg rForwardOwner({"libduel_eng.ForwardWhenOwnerWordSet09EE0444","libduel_eng",offsetOf(0x09EE0444),forwardWhenOwnerWordSet});
SwapReg rStateCheck({"libduel_eng.StateCheckUnlessBlocked09ED5A2C","libduel_eng",offsetOf(0x09ED5A2C),stateCheckUnlessBlocked});
SwapReg rOpposing({"libduel_eng.ForwardForOpposingReference09EDB408","libduel_eng",offsetOf(0x09EDB408),forwardForOpposingReference});
SwapReg rSlotToggle({"libduel_eng.NotifyWithSlotToggle09E6CAD8","libduel_eng",offsetOf(0x09E6CAD8),notifyWithSlotToggle});
SwapReg rCardMatch({"libduel_eng.CardMatchOrDerive09F16E38","libduel_eng",offsetOf(0x09F16E38),cardMatchOrDerive});
SwapReg rModePair({"libduel_eng.SpecialModeNotifyPair09EED280","libduel_eng",offsetOf(0x09EED280),specialModeNotifyPair});
SwapReg rModeCommand({"libduel_eng.SpecialModeCommandForReference09EFB464","libduel_eng",offsetOf(0x09EFB464),specialModeCommandForReference});
// clang-format on
} // namespace
