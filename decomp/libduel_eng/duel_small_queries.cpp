/* Ten small EU duel helpers: effect-list lookups on field cards, override-target card forwarding, and a few
 * guarded queue steps. See docs/tf1effects/DUEL_SMALL_QUERIES.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "next_callbacks.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ScanWithCardHalfword = offsetOf(0x09F4525C);
constexpr uint32_t FindCardEffectEntry = offsetOf(0x09F462C8);
constexpr uint32_t FindCardEffectEntryOfKind = offsetOf(0x09F4631C);
constexpr uint32_t FindCardEffectEntryByValue = offsetOf(0x09F46378);
constexpr uint32_t IsDuelTargetAllowed = offsetOf(0x09F4DF78);
constexpr uint32_t StepStart09E6EB94 = offsetOf(0x09E6EB94);
constexpr uint32_t StepFinish09E6EEC4 = offsetOf(0x09E6EEC4);
constexpr uint32_t RunWhenStateMatches = offsetOf(0x09F0C1F4);
constexpr uint32_t NotifyPlayerStep = offsetOf(0x09EB28F0);
constexpr uint32_t QueueModeStep = offsetOf(0x09F2BCEC);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterEffectEntryLookup = 0x09F46668, AfterKindLookup = 0x09F46934, AfterKind1Or2Lookup = 0x09F46990;
constexpr uint32_t AfterTargetAllowed = 0x09F4F00C, AfterFirstStep = 0x09E6EEA0, AfterSecondStep = 0x09E6EEB0;
constexpr uint32_t AfterStateMatchStep = 0x09F0C454, AfterNotifyStep = 0x09EFEDF4, AfterModeStep = 0x09EEAFD0;
} // namespace return_site

constexpr uint32_t kOverrideCardHalfwordOffset = 0x0A; /* inside an override-target block */
constexpr uint32_t kOverrideBlockStride = 20;
constexpr uint32_t kRecordWord10Offset = 0x10;         /* unmapped word of each player record */
constexpr uint32_t kNoEntry = 0xFFFFFFFFu;             /* "absent" result of the value lookups */
constexpr uint32_t kEffectEntryValueOffset = 4;
constexpr uint32_t kCardIdMask = 0x1FFF;
constexpr uint32_t kScanModeFirst = 0, kScanModeSecond = 1;
constexpr uint32_t kNotifyStepKind = 5;
constexpr uint32_t kModeSelf = 1, kModeOtherPlayer = 0x11;
constexpr uint32_t kPlayerStateTable = 0x09F77888, kStatePointerWord = 0x09F7866C;
constexpr uint32_t kRefByteWithOwner = 2, kRefFlagsByte = 4, kRefHalfwordOwner = 8, kStateByteLow = 2, kStateByteHigh = 3;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }

/* The override-target block that describes (player, zone): entry A when both words match it, otherwise entry B.
 * Only its card halfword is used here. */
struct OverrideCard {
    uint32_t blockOffset; /* 0 for entry A, one block stride for entry B */
    uint32_t halfwordAddress;
};
OverrideCard selectOverrideCard(SwapCtx &x, uint32_t player, uint32_t zone) {
    const bool isEntryA = player == guestWord(x, kTargetOverridePlayerA) && zone == guestWord(x, kTargetOverrideZoneA);
    const uint32_t blockOffset = isEntryA ? 0 : kOverrideBlockStride;
    const OverrideCard card{blockOffset, x.moved(kTargetOverrideCardA, kModuleBase) + kOverrideCardHalfwordOffset + blockOffset};
    leaveResidue(x, {{v0, card.halfwordAddress}, {v1, card.blockOffset}});
    return card;
}

/* Both entries hand the selected override card halfword to the same scan; they differ only in its mode argument. */
void scanWithOverrideCard(SwapCtx &x, uint32_t mode) {
    const OverrideCard card = selectOverrideCard(x, x.arg(0), x.arg(1));
    leaveResidue(x, {{t0, 0}, {t1, 0}});
    x.ret(contextCall(x, fn::ScanWithCardHalfword, x.arg(0), x.at<uint16_t>(card.halfwordAddress), x.arg(2), mode));
}
void scanWithOverrideCardFirstMode(SwapCtx &x) { scanWithOverrideCard(x, kScanModeFirst); }
void scanWithOverrideCardSecondMode(SwapCtx &x) { scanWithOverrideCard(x, kScanModeSecond); }

/* Does the effect list of the override-target card hold an entry for effect code `arg2`? */
void overrideCardHasEffectEntry(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const OverrideCard card = selectOverrideCard(x, x.arg(0), x.arg(1));
    leaveResidue(x, {{a0, x.at<uint16_t>(card.halfwordAddress)}, {a1, x.arg(2)}});
    const uint32_t entry = step::callWithReturnSite(x, fn::FindCardEffectEntry, return_site::AfterEffectEntryLookup);
    x.ret(entry != 0);
}

/* Value of the first effect entry a lookup finds in a field card's effect list, or -1 when there is none.
 * `lastArgument` is the lookup's third argument. */
void effectEntryValueOrAbsent(SwapCtx &x, uint32_t lookup, uint32_t lastArgument, uint32_t returnSite) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0), slot = x.arg(1), effectCode = x.arg(2);
    const uint32_t recordBase = step::playerRecordAddress(x, player);
    const uint32_t slotAddress = recordBase + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
    const uint32_t listHeadAddress = slotAddress + offsetof(FieldCardSlot, effectListHead);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{v0, listHeadAddress}, {v1, listHeadAddress - slot * kFieldCardSlotStride},
                     {a0, x.at<FieldCardSlot>(slotAddress).effectListHead}, {a1, effectCode}, {a2, lastArgument}});
    const uint32_t entry = step::callWithReturnSite(x, lookup, returnSite);
    x.ret(entry == 0 ? kNoEntry : x.at<uint16_t>(entry + kEffectEntryValueOffset));
}
/* Entry of exactly the kind passed as the fourth argument. */
void fieldCardEffectValueOfKind(SwapCtx &x) {
    effectEntryValueOrAbsent(x, fn::FindCardEffectEntryOfKind, x.arg(3), return_site::AfterKindLookup);
}
/* Entry of kind 1 or 2 with any value. */
void fieldCardEffectValueKind1Or2(SwapCtx &x) {
    effectEntryValueOrAbsent(x, fn::FindCardEffectEntryByValue, kNoEntry, return_site::AfterKind1Or2Lookup);
}

/* True for an empty field slot (no card id bits) that the duel's target rule allows. */
void emptyFieldSlotTargetAllowed(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0), slot = x.arg(1);
    const uint32_t recordBase = step::playerRecordAddress(x, player);
    const uint32_t slotAddress = recordBase + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
    const uint32_t cardBits = x.at<FieldCardSlot>(slotAddress).cardIdAndFlags & kCardIdMask;
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{v0, cardBits}, {v1, recordBase}, {a2, step::playerRecordOffset(player)}});
    if (cardBits != 0) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::IsDuelTargetAllowed, return_site::AfterTargetAllowed) != 0);
}

/* Run the first step, then hand its result to the second one together with the same two arguments. */
void chainTwoSteps(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1);
    x.c->r[s1] = first;
    x.c->r[s0] = second;
    const uint32_t intermediate = step::callWithReturnSite(x, fn::StepStart09E6EB94, return_site::AfterFirstStep);
    leaveResidue(x, {{a0, first}, {a1, second}, {a2, intermediate}});
    x.ret(step::callWithReturnSite(x, fn::StepFinish09E6EEC4, return_site::AfterSecondStep));
}

/* Runs a step only while `arg0` equals the xor of two state bits read through a global pointer; returns the step's
 * result, or 0 when they differ. */
void runStepWhenStateBitsMatch(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t state = guestWord(x, kStatePointerWord);
    const uint32_t lowBit = x.at<uint8_t>(state + kStateByteLow) & 1;
    const uint32_t highBit = (x.at<uint8_t>(state + kStateByteHigh) >> 6) & 1;
    const uint32_t expected = lowBit ^ highBit;
    leaveResidue(x, {{v0, expected}, {v1, lowBit}});
    if (x.arg(0) != expected) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::RunWhenStateMatches, return_site::AfterStateMatchStep));
}

/* For a reference (owner in the low bit of byte +2, card id halfword at +0): when the other player's record
 * word at +0x10 is nonzero and the owner's state word is zero, notify the owner. Always returns 0. */
void notifyOwnerWhenOtherSideActive(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefByteWithOwner);
    const uint32_t owner = ownerByte & 1, other = (1 - owner) & 1;
    const uint32_t otherProduct = step::playerRecordOffset(other);
    const uint32_t otherWord = x.at<uint32_t>(step::playerRecordAddress(x, other) + kRecordWord10Offset);
    step::writeRecordProduct(x, other);
    leaveResidue(x, {{a1, ownerByte}, {t0, owner}, {v0, otherWord}, {v1, otherProduct}});
    if (otherWord == 0) {
        x.ret(0);
        return;
    }

    const uint32_t ownerState = x.at<uint32_t>(x.moved(kPlayerStateTable, kModuleBase) + owner * 4);
    leaveResidue(x, {{v0, ownerState}, {v1, owner * 4}});
    if (ownerState == 0) {
        const uint32_t cardId = x.at<uint16_t>(referenceAddress);
        leaveResidue(x, {{a0, owner}, {a1, kNotifyStepKind}, {a2, cardId}, {a3, 0}});
        step::callWithReturnSite(x, fn::NotifyPlayerStep, return_site::AfterNotifyStep);
    }
    x.ret(0);
}

/* For a reference whose flag bit (bit 2 of byte +4) is clear, queue a step for its owner (halfword +8, bit 0)
 * tagged with whether the turn player is that owner. Always returns 0. */
void queueModeStepForReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const bool flagSet = (x.at<uint8_t>(referenceAddress + kRefFlagsByte) >> 2) & 1;
    const uint32_t owner = x.at<uint16_t>(referenceAddress + kRefHalfwordOwner) & 1;
    leaveResidue(x, {{v0, flagSet}, {v1, owner}});
    if (!flagSet) {
        const uint32_t turnPlayer = guestWord(x, kDuelTurnPlayer);
        const uint32_t mode = (turnPlayer != owner ? kModeOtherPlayer : kModeSelf);
        leaveResidue(x, {{v0, mode}, {a0, owner}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, mode}, {a3, 0}});
        step::callWithReturnSite(x, fn::QueueModeStep, return_site::AfterModeStep);
    }
    x.ret(0);
}

// clang-format off
SwapReg rScan0({"libduel_eng.ScanWithOverrideCardFirstMode","libduel_eng",offsetOf(0x09F45460),scanWithOverrideCardFirstMode});
SwapReg rScan1({"libduel_eng.ScanWithOverrideCardSecondMode","libduel_eng",offsetOf(0x09F454F8),scanWithOverrideCardSecondMode});
SwapReg rHasEntry({"libduel_eng.OverrideCardHasEffectEntry","libduel_eng",offsetOf(0x09F46610),overrideCardHasEffectEntry});
SwapReg rOfKind({"libduel_eng.GetFieldCardEffectValueOfKind","libduel_eng",offsetOf(0x09F468F0),fieldCardEffectValueOfKind});
SwapReg rKind12({"libduel_eng.GetFieldCardEffectValueKind1Or2","libduel_eng",offsetOf(0x09F4694C),fieldCardEffectValueKind1Or2});
SwapReg rEmpty({"libduel_eng.EmptyFieldSlotTargetAllowed","libduel_eng",offsetOf(0x09F4EFB8),emptyFieldSlotTargetAllowed});
SwapReg rChain({"libduel_eng.ChainTwoSteps09E6EE84","libduel_eng",offsetOf(0x09E6EE84),chainTwoSteps});
SwapReg rState({"libduel_eng.RunStepWhenStateBitsMatch09F0C414","libduel_eng",offsetOf(0x09F0C414),runStepWhenStateBitsMatch});
SwapReg rNotify({"libduel_eng.NotifyStep09EFED84","libduel_eng",offsetOf(0x09EFED84),notifyOwnerWhenOtherSideActive});
SwapReg rMode({"libduel_eng.QueueModeStep09EEAF7C","libduel_eng",offsetOf(0x09EEAF7C),queueModeStepForReference});
// clang-format on
} // namespace
