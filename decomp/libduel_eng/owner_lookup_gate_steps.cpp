/* Ten EU duel helpers over a packed reference's owner: owner-rank and owner-query gates, a table-scaled count, a
 * posting step that cycles a counter, and two command senders.
 * See docs/tf1effects/OWNER_LOOKUP_GATE_STEPS.md.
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
constexpr uint32_t TablePointerStep = offsetOf(0x09F674A0);
constexpr uint32_t TableIndexStep = offsetOf(0x09F624A0);
constexpr uint32_t OwnerRankStep = offsetOf(0x09EB4C80);
constexpr uint32_t CardLookupStep = offsetOf(0x09F4D2B0);
constexpr uint32_t OwnerQueryStep = offsetOf(0x09F4EC5C);
constexpr uint32_t NineBitLookupStep = offsetOf(0x09F4A7A0);
constexpr uint32_t EntryCommandStep = offsetOf(0x09F2F408);
constexpr uint32_t OwnerStateStep = offsetOf(0x09F44114);
constexpr uint32_t PostEventStep = offsetOf(0x09F62D88);
constexpr uint32_t PendingLookupStep = offsetOf(0x09F45A8C);
constexpr uint32_t OwnerCommandStep = offsetOf(0x09F2BCEC);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterTablePointer = 0x09F625A0, AfterTableIndex = 0x09F625AC;
constexpr uint32_t AfterRankA = 0x09ED46C0, AfterRankB = 0x09ED46E8;
constexpr uint32_t AfterRankC = 0x09EDB278, AfterRankD = 0x09EDB298;
constexpr uint32_t AfterLookupA = 0x09ED7BEC, AfterLookupB = 0x09ED7C08;
constexpr uint32_t AfterQueryA = 0x09ED58F0, AfterQueryB = 0x09ED5918;
constexpr uint32_t AfterNineBit = 0x09F04880, AfterEntryCommand = 0x09F048C0;
constexpr uint32_t AfterStateA = 0x09ED54B8, AfterStateB = 0x09ED54E8;
constexpr uint32_t AfterPostEvent = 0x09F42474;
constexpr uint32_t AfterPendingLookup = 0x09EDF0D4, AfterOwnerCommand = 0x09EF0674;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefNineBitOffset = 4;
constexpr uint32_t kKindTagged = 0x23, kKindPairA = 0x12, kKindPairCount = 2, kModeShift = 4, kModeMask = 3;
constexpr uint32_t kTableStep = 30, kRankAccepted = 2, kRankAnswer = 2;
constexpr uint32_t kLookupFirstKey = 0x1532, kLookupSecondKey = 0x1686, kPendingLookupKey = 0x1318;
constexpr uint32_t kRecordZoneEntries = 0x710, kRecordWordTwelve = 0xC, kRecordWordTwenty = 0x14;
constexpr uint32_t kSecondRecordWord = 0x09F7ACAC; /* record-area word read by 09ED5498; module-relative 0x10F4AC */
constexpr uint32_t kFlagsHalfword = 0x09F788C0, kFlagsBit = 0x8000, kPostedFlag = 0x09F790CC, kPostedCounter = 0x09F790D0;
constexpr uint32_t kCounterLimit = 0x21, kPostedKind = 7, kPostedMode = 0xB, kRecordMinimum = 2;
constexpr uint32_t kRefIdHalfword = 0, kIdTwin = 0x14FD, kIdPhased = 0x137E, kPhaseOffset = 0x6C;
constexpr uint32_t kPhasedCodeLow = 0xF, kPhasedShift = 4, kPhasedBase = 1;
constexpr uint32_t kPendingOwnerWord = kTargetOverridePlayerB, kPendingWord = 0x09F77DA8;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t ref) { return x.at<uint8_t>(ref + kRefOwnerByteOffset); }

/* A table pointer from `09F674A0(reference)` plus the entry selected by `09F624A0(reference)`: a positive entry gives
 * `entry / 30 + 1`, any other entry is returned unchanged. */
void scaledTableEntry(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[s0] = reference;
    const uint32_t table = callStep(x, fn::TablePointerStep, return_site::AfterTablePointer);
    x.c->r[a0] = reference;
    x.c->r[s0] = table;
    const uint32_t index = callStep(x, fn::TableIndexStep, return_site::AfterTableIndex);
    const int32_t entry = static_cast<int32_t>(x.at<uint32_t>(table + (index << 2)));
    x.c->r[v0] = static_cast<uint32_t>(entry);
    if (entry > 0) {
        x.c->r[v1] = kTableStep;
        x.c->lo = static_cast<uint32_t>(entry / static_cast<int32_t>(kTableStep));
        x.c->hi = static_cast<uint32_t>(entry % static_cast<int32_t>(kTableStep));
        x.ret(x.c->lo + 1);
        return;
    }
}

/* Ranks the reference for its own owner and for the opposing owner through `09EB4C80(reference, owner)`: both a rank of
 * at least 2 for the first owner and a positive rank for the second give 2, anything else 0. */
void rankedForBothOwners(SwapCtx &x, bool ownFirst, uint32_t firstSite, uint32_t secondSite) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[s0] = reference;
    uint32_t byte = ownerByteOf(x, reference);
    x.c->r[v0] = byte;
    if (ownFirst) {
        x.c->r[a1] = byte & 1;
    } else {
        x.c->r[v0] = 1;
        x.c->r[v1] = byte & 1;
        x.c->r[a1] = 1 - (byte & 1);
    }
    const uint32_t first = callStep(x, fn::OwnerRankStep, firstSite);
    x.c->r[at] = static_cast<int32_t>(first) < static_cast<int32_t>(kRankAccepted);
    if (static_cast<int32_t>(first) < static_cast<int32_t>(kRankAccepted)) { x.ret(0); return; }
    byte = ownerByteOf(x, reference);
    x.c->r[a0] = reference;
    if (ownFirst) {
        x.c->r[v0] = 1;
        x.c->r[v1] = byte & 1;
        x.c->r[a1] = 1 - (byte & 1);
    } else {
        x.c->r[v0] = byte;
        x.c->r[a1] = byte & 1;
    }
    const uint32_t second = callStep(x, fn::OwnerRankStep, secondSite);
    x.ret(static_cast<int32_t>(second) > 0 ? kRankAnswer : 0);
}
void rankedOwnerThenOpponent(SwapCtx &x) { rankedForBothOwners(x, true, return_site::AfterRankA, return_site::AfterRankB); }
void rankedOpponentThenOwner(SwapCtx &x) { rankedForBothOwners(x, false, return_site::AfterRankC, return_site::AfterRankD); }

/* A reference of kind 0x23 gives 1; otherwise both `09F4D2B0(owner, 0x1532)` and `09F4D2B0(owner, 0x1686)` must be
 * nonzero for 1, else 0. */
void taggedOrBothLookups(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    const uint32_t kind = x.at<PackedReference>(reference).kind();
    x.c->r[v1] = kind;
    x.c->r[v0] = kKindTagged;
    x.c->r[s0] = reference;
    if (kind == kKindTagged) { x.ret(1); return; }
    uint32_t byte = ownerByteOf(x, reference);
    x.c->r[v0] = byte;
    x.c->r[a1] = kLookupFirstKey;
    x.c->r[a0] = byte & 1;
    if (callStep(x, fn::CardLookupStep, return_site::AfterLookupA) == 0) { x.ret(0); return; }
    byte = ownerByteOf(x, reference);
    x.c->r[v0] = byte;
    x.c->r[a1] = kLookupSecondKey;
    x.c->r[a0] = byte & 1;
    x.ret(callStep(x, fn::CardLookupStep, return_site::AfterLookupB) != 0 ? 1 : 0);
}

/* `09F4EC5C(owner, -1)` and `09F4EC5C(opponent, -1)` both nonzero give 1, anything else 0; a reference of kind 0x23
 * skips the owner query. */
void ownerAndOpponentQueries(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    const uint32_t kind = x.at<PackedReference>(reference).kind();
    x.c->r[v1] = kind;
    x.c->r[v0] = kKindTagged;
    x.c->r[s0] = reference;
    if (kind != kKindTagged) {
        const uint32_t byte = ownerByteOf(x, reference);
        x.c->r[v0] = byte;
        x.c->r[a1] = 0xFFFFFFFF;
        x.c->r[a0] = byte & 1;
        if (callStep(x, fn::OwnerQueryStep, return_site::AfterQueryA) == 0) { x.ret(0); return; }
    }
    const uint32_t byte = ownerByteOf(x, reference);
    x.c->r[v1] = byte & 1;
    x.c->r[v0] = 1;
    x.c->r[a1] = 0xFFFFFFFF;
    x.c->r[a0] = 1 - (byte & 1);
    x.ret(callStep(x, fn::OwnerQueryStep, return_site::AfterQueryB) != 0 ? 1 : 0);
}

/* Looks up the reference's nine-bit value with `09F4A7A0(owner, value)`; a non-negative answer is the zone entry index
 * of the owner's record and `09F2F408(reference, owner, &entry)` is called for it. Always returns 0. */
void commandForNineBitEntry(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    const PackedReference &packed = x.at<PackedReference>(reference);
    const uint32_t valueHalf = x.at<uint16_t>(reference + kRefNineBitOffset);
    const uint32_t byte = ownerByteOf(x, reference);
    x.c->r[v1] = byte;
    x.c->r[s0] = reference;
    x.c->r[v0] = valueHalf << 17;
    x.c->r[a0] = byte & 1;
    x.c->r[a1] = (valueHalf << 17) >> 23;
    (void)packed;
    const uint32_t index = callStep(x, fn::NineBitLookupStep, return_site::AfterNineBit);
    if (static_cast<int32_t>(index) >= 0) {
        const uint32_t owner = ownerByteOf(x, reference) & 1;
        step::writeRecordProduct(x, owner);
        const uint32_t record = step::playerRecordAddress(x, owner);
        leaveResidue(x, {{a1, owner}, {v1, record}, {v0, record + (index << 2)}, {a0, reference},
                         {a2, record + (index << 2) + kRecordZoneEntries}});
        callStep(x, fn::EntryCommandStep, return_site::AfterEntryCommand);
    }
    x.ret(0);
}

/* Both `09F44114(owner, 0)` with the owner's record word `+0x14` set and `09F44114(owner, 1)` with the record word at
 * `0x10F4AC` set give 1: a set first word answers 1 immediately; otherwise the second pair decides. */
void stateQueryWithRecordWords(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    uint32_t byte = ownerByteOf(x, reference);
    x.c->r[s0] = reference;
    x.c->r[a1] = 0;
    x.c->r[v0] = byte;
    x.c->r[a0] = byte & 1;
    if (callStep(x, fn::OwnerStateStep, return_site::AfterStateA) != 0) {
        const uint32_t word = guestWord(x, kDuelPlayerRecords + kRecordWordTwenty);
        x.c->r[v0] = word;
        if (word != 0) { x.ret(1); return; }
    }
    byte = ownerByteOf(x, reference);
    x.c->r[v0] = byte;
    x.c->r[a1] = 1;
    x.c->r[a0] = byte & 1;
    if (callStep(x, fn::OwnerStateStep, return_site::AfterStateB) == 0) { x.ret(0); return; }
    const uint32_t word = guestWord(x, kSecondRecordWord);
    x.c->r[v0] = word;
    x.ret(word != 0 ? 1 : 0);
}

/* Counter step: with the flags halfword's bit 15 choosing the side and that side's record word `+0xC` at least 2 and the
 * counter `09F790D0` below 0x21, the counter is incremented and event 7 is posted through `09F62D88(7, side, 0xB,
 * (counter / 2) % word)`. Otherwise the posted flag `09F790CC` is cleared (or left when the counter is out of range). */
void cycleCounterEvent(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flags = x.at<uint16_t>(x.moved(kFlagsHalfword, kModuleBase));
    const uint32_t side = (flags & kFlagsBit) != 0 ? 1 : 0;
    step::writeRecordProduct(x, side);
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, side) + kRecordWordTwelve);
    x.c->r[v1] = x.moved(kDuelPlayerRecords, kModuleBase) + step::playerRecordOffset(side) + kRecordWordTwelve;
    x.c->r[a1] = side;
    x.c->r[a0] = step::playerRecordOffset(side);
    x.c->r[a2] = word;
    x.c->r[at] = word < kRecordMinimum;
    if (word < kRecordMinimum) {
        x.c->r[v1] = next_callbacks::upperAddress(x, offsetOf(kPostedFlag));
        x.at<uint32_t>(x.moved(kPostedFlag, kModuleBase)) = 0;
        return;
    }
    x.c->r[v1] = next_callbacks::upperAddress(x, offsetOf(kPostedFlag));
    const uint32_t counter = x.at<uint32_t>(x.moved(kPostedCounter, kModuleBase));
    x.c->r[a0] = counter;
    x.c->r[at] = counter < kCounterLimit;
    if (counter >= kCounterLimit) {
        x.at<uint32_t>(x.moved(kPostedFlag, kModuleBase)) = 0;
        return;
    }
    const uint32_t half = counter >> 1;
    x.c->lo = half / word;
    x.c->hi = half % word;
    x.c->r[v0] = next_callbacks::upperAddress(x, offsetOf(kPostedCounter));
    x.c->r[v1] = counter + 1;
    x.at<uint32_t>(x.moved(kPostedCounter, kModuleBase)) = counter + 1;
    leaveResidue(x, {{a0, kPostedKind}, {a3, x.c->hi}, {a2, kPostedMode}});
    x.ret(callStep(x, fn::PostEventStep, return_site::AfterPostEvent));
}

/* Whether a reference counts as unconstrained. A second reference whose card id equals the first answers 0. Otherwise
 * kind 0x12/0x13 owned by the pending owner word `0x10C5A4` with the pending word `0x10C5A8` clear and
 * `09F45A8C(owner, 0x1318)` zero answers 2; any other reference answers whether its mode field is zero. */
void pendingOwnerAnswer(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1);
    x.c->r[s0] = first;
    uint32_t hw2;
    if (second != 0) {
        const uint32_t secondId = x.at<uint16_t>(second);
        const uint32_t firstId = x.at<uint16_t>(first);
        x.c->r[v1] = secondId;
        x.c->r[v0] = firstId;
        if (secondId == firstId) { x.ret(0); return; }
    }
    hw2 = x.at<uint16_t>(first + 2);
    x.c->r[v0] = hw2;
    const uint32_t kind = x.at<PackedReference>(first).kind();
    const uint32_t kindOffset = kind - kKindPairA;
    x.c->r[v0] = kindOffset;
    x.c->r[at] = kindOffset < kKindPairCount;
    if (kindOffset < kKindPairCount) {
        const uint32_t pendingOwner = guestWord(x, kPendingOwnerWord);
        x.c->r[a0] = pendingOwner;
        x.c->r[v0] = ownerByteOf(x, first) & 1;
        if (pendingOwner == (ownerByteOf(x, first) & 1)) {
            const uint32_t pending = guestWord(x, kPendingWord);
            x.c->r[v0] = pending;
            if (pending == 0) {
                x.c->r[a1] = kPendingLookupKey;
                if (callStep(x, fn::PendingLookupStep, return_site::AfterPendingLookup) == 0) { x.ret(2); return; }
            }
        }
    }
    const uint32_t mode = (x.at<uint8_t>(first + kRefModeByteOffset) >> kModeShift) & kModeMask;
    x.c->r[v0] = mode;
    x.ret(mode == 0 ? 1 : 0);
}

/* Builds the command code for the reference's card id (0x14FD: whether its owner is the turn player, plus 1; 0x137E:
 * 1 for the other owner, else 2 outside the phase 0; any other id keeps the caller's v1), then sends
 * `09F2BCEC(owner, id, code << 4 | 1, nine-bit value)`. Always returns 0. */
void sendCodeForCardId(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0);
    const uint32_t id = x.at<uint16_t>(reference + kRefIdHalfword);
    x.c->r[a1] = id;
    x.c->r[v0] = kIdTwin;
    uint32_t code;
    if (id == kIdTwin) {
        const uint32_t byte = ownerByteOf(x, reference);
        const uint32_t turn = guestWord(x, kDuelTurnPlayer);
        const uint32_t same = (byte & 1) == turn ? 1 : 0;
        x.c->r[v1] = same + 1;
        x.c->r[v0] = same;
        code = same + 1;
    } else {
        x.c->r[v0] = kIdPhased;
        if (id == kIdPhased) {
            const uint32_t byte = ownerByteOf(x, reference);
            const uint32_t turn = guestWord(x, kDuelTurnPlayer);
            x.c->r[v1] = byte & 1;
            x.c->r[v0] = turn;
            if ((byte & 1) != turn) {
                x.c->r[v1] = 1;
            } else {
                const uint32_t phase = guestWord(x, kDuelPhase);
                const uint32_t inPhase = phase != 0 ? 1 : 0;
                x.c->r[v0] = inPhase;
                x.c->r[v1] = inPhase << 1;
            }
            code = x.c->r[v1];
        } else {
            code = x.c->r[v1];
        }
    }
    code &= kPhasedCodeLow;
    x.c->r[v0] = code;
    const uint32_t packed = ((code << kPhasedShift) | kPhasedBase) & 0xFFFF;
    const uint32_t nineBitHalf = x.at<uint16_t>(reference + kRefNineBitOffset);
    const uint32_t byte = ownerByteOf(x, reference);
    leaveResidue(x, {{v0, nineBitHalf << 17}, {v1, byte}, {a2, packed}, {a0, byte & 1}, {a3, (nineBitHalf << 17) >> 23}});
    callStep(x, fn::OwnerCommandStep, return_site::AfterOwnerCommand);
    x.ret(0);
}

// clang-format off
SwapReg rScaled({"libduel_eng.ScaledTableEntry09F6258C","libduel_eng",offsetOf(0x09F6258C),scaledTableEntry});
SwapReg rRankA({"libduel_eng.RankedOwnerThenOpponent09ED46A4","libduel_eng",offsetOf(0x09ED46A4),rankedOwnerThenOpponent});
SwapReg rRankB({"libduel_eng.RankedOpponentThenOwner09EDB254","libduel_eng",offsetOf(0x09EDB254),rankedOpponentThenOwner});
SwapReg rTagged({"libduel_eng.TaggedOrBothLookups09ED7BB8","libduel_eng",offsetOf(0x09ED7BB8),taggedOrBothLookups});
SwapReg rQueries({"libduel_eng.OwnerAndOpponentQueries09ED58BC","libduel_eng",offsetOf(0x09ED58BC),ownerAndOpponentQueries});
SwapReg rNineBit({"libduel_eng.CommandForNineBitEntry09F04858","libduel_eng",offsetOf(0x09F04858),commandForNineBitEntry});
SwapReg rState({"libduel_eng.StateQueryWithRecordWords09ED5498","libduel_eng",offsetOf(0x09ED5498),stateQueryWithRecordWords});
SwapReg rCycle({"libduel_eng.CycleCounterEvent09F423F0","libduel_eng",offsetOf(0x09F423F0),cycleCounterEvent});
SwapReg rPending({"libduel_eng.PendingOwnerAnswer09EDF05C","libduel_eng",offsetOf(0x09EDF05C),pendingOwnerAnswer});
SwapReg rSend({"libduel_eng.SendCodeForCardId09EF05D8","libduel_eng",offsetOf(0x09EF05D8),sendCodeForCardId});
// clang-format on
} // namespace
