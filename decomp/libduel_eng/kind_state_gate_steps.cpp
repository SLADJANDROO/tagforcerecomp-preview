/* Ten small EU duel gates: card/kind dispatchers, opposing-owner record checks and the pending-event counter helpers
 * that post or poll an event through `09F62D88`/`09F62DD0`.
 * See docs/tf1effects/KIND_STATE_GATE_STEPS.md.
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
constexpr uint32_t CardStateStepA = offsetOf(0x09ED91D4);
constexpr uint32_t CardStateStepB = offsetOf(0x09ED988C);
constexpr uint32_t ReferenceCheckStep = offsetOf(0x09ED3010);
constexpr uint32_t OwnerCheckStep = offsetOf(0x09ED3044);
constexpr uint32_t OwnerPendingStep = offsetOf(0x09F2A3FC);
constexpr uint32_t SendResultStep = offsetOf(0x09F2BCEC);
constexpr uint32_t FindIndexStep = offsetOf(0x09F4A7A0);
constexpr uint32_t FollowUpStep = offsetOf(0x09F2E90C);
constexpr uint32_t LowRangeStep = offsetOf(0x09F659B4);
constexpr uint32_t HighRangeStep = offsetOf(0x09F675B0);
constexpr uint32_t PostEventStep = offsetOf(0x09F62D88);
constexpr uint32_t PollEventStep = offsetOf(0x09F62DD0);
constexpr uint32_t FlagLookupStep = offsetOf(0x09F4D2B8);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCardStateA = 0x09ED91B8, AfterCardStateB = 0x09ED91C8;
constexpr uint32_t AfterReferenceCheck = 0x09EE3158, AfterOwnerCheck = 0x09EE3170;
constexpr uint32_t AfterOwnerPending = 0x09EFB698, AfterSendResult = 0x09EFB6D8;
constexpr uint32_t AfterFindIndex = 0x09EFBF78, AfterFollowUp = 0x09EFBF9C;
constexpr uint32_t AfterLowRange = 0x09F64AF8, AfterHighRange = 0x09F64B0C;
constexpr uint32_t AfterPollForEvent42EC = 0x09EB42FC, AfterPostEvent42EC = 0x09EB4348;
constexpr uint32_t AfterPostEvent40FB4 = 0x09F41000, AfterPollEvent40FB4 = 0x09F41020;
constexpr uint32_t AfterPostEvent41CFC = 0x09F41D44, AfterPollEvent41CFC = 0x09F41D64;
constexpr uint32_t AfterPostEvent41F88 = 0x09F41FD4, AfterPollEvent41F88 = 0x09F41FF0;
constexpr uint32_t AfterFlagLookupA = 0x09EDC4AC, AfterFlagLookupB = 0x09EDC4BC;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefFlagsByteOffset = 4, kRefSecondWordOffset = 0x14;
constexpr uint32_t kRecordOwnerWordB = 0xC, kRecordLimitWord = 0x1C, kKindDirect = 5, kKindBlocked = 0x23, kKindIndirect = 0x16;
constexpr uint32_t kCardA = 0x1694, kCardB = 0x1506, kFlagKeyA = 0x16CB, kFlagKeyB = 0x16E4;
constexpr uint32_t kPairScope = 2, kLowRangeLimit = 0x29, kNineBitMask = 0x1FF, kTurnAnnounce = 3;
constexpr uint32_t kSnapshotWord = 0x09F7D464, kPendingWord = 0x09F7D468, kPendingEventA = 0x09F7D4C0, kPendingEventB = 0x09F7D4C4;
constexpr uint32_t kPostedCount = 0x09F790D0, kPostedFlag = 0x09F790CC;
constexpr uint32_t kEventFlags = 0x09F788C0, kEventArgA = 0x09F788C2, kEventArgB = 0x09F788C4, kEventArgC = 0x09F788C6;
constexpr uint32_t kEventKind15 = 0x15, kEventKind3D = 0x3D, kEventKind3E = 0x3E, kEventThree = 3, kEventFlagBit = 0x8000;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint16_t &guestHalf(SwapCtx &x, uint32_t address) { return x.at<uint16_t>(x.moved(address, kModuleBase)); }
uint32_t &guestRef(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t upperOf(SwapCtx &x, uint32_t address) { return next_callbacks::upperAddress(x, offsetOf(address)); }

/* Mode field (byte +3 bits 4..5) 1 with kind 5: 2. Card id (halfword +0) 0x1694: `09ED988C(reference)`; card 0x1506:
 * `09ED91D4(reference)`; any other: 1. */
void cardStateForReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t modeField = (x.at<uint8_t>(referenceAddress + kRefModeByteOffset) >> 4) & 3;
    leaveResidue(x, {{v1, modeField}, {v0, 1}});
    if (modeField == 1) {
        const uint32_t kind = referenceKind(x, referenceAddress);
        leaveResidue(x, {{v1, kind}, {v0, kKindDirect}});
        if (kind == kKindDirect) { x.ret(2); return; }
    }
    const uint32_t card = x.at<uint16_t>(referenceAddress);
    leaveResidue(x, {{v1, card}, {v0, kCardA}});
    if (card == kCardA) { x.ret(callStep(x, fn::CardStateStepB, return_site::AfterCardStateB)); return; }
    x.c->r[v0] = kCardB;
    if (card == kCardB) { x.ret(callStep(x, fn::CardStateStepA, return_site::AfterCardStateA)); return; }
    x.ret(1);
}

/* Both `09ED3010(reference, second)` and `09ED3044(reference, second)` nonzero: whether the opposing owner's record
 * word `+0xC` is nonzero; otherwise 0. */
void opposingWordSetAfterChecks(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    if (callStep(x, fn::ReferenceCheckStep, return_site::AfterReferenceCheck) == 0) { x.ret(0); return; }
    x.c->r[a1] = second;
    x.c->r[a0] = referenceAddress;
    if (callStep(x, fn::OwnerCheckStep, return_site::AfterOwnerCheck) == 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - owner) & 1;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, opponent) + kRecordOwnerWordB);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{a0, owner}, {v1, step::playerRecordOffset(opponent)}});
    x.ret(word != 0 ? 1 : 0);
}

/* Byte `+4` bit 2 clear and `09F2A3FC(owner, 2)` nonzero: calls `09F2BCEC(owner, halfword +0, (3 + whether it is the
 * owner's turn) << 4 | 1, 0)`. Always returns 0. */
void announceTurnForOwner(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t busy = (x.at<uint8_t>(referenceAddress + kRefFlagsByteOffset) >> 2) & 1;
    x.c->r[v0] = busy;
    if (busy) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, kPairScope}, {a0, ownerByte & 1}});
    if (callStep(x, fn::OwnerPendingStep, return_site::AfterOwnerPending) == 0) { x.ret(0); return; }
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByteAgain & 1;
    const uint32_t ownersTurn = guestWord(x, kDuelTurnPlayer) == owner ? 1 : 0;
    const uint32_t announce = (((ownersTurn + kTurnAnnounce) & 0xFF) << 4) | 1;
    leaveResidue(x, {{v1, ownerByteAgain}, {v0, announce}, {a0, owner}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, announce & 0xFFFF}, {a3, 0}});
    callStep(x, fn::SendResultStep, return_site::AfterSendResult);
    x.ret(0);
}

/* Kind 0x16: when `09F4A7A0(opponent, nine-bit value of the word at +0x14)` is non-negative, calls
 * `09F2E90C(opponent, the same value)`. Always returns 0. */
void followUpWhenIndexFound(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindIndirect}});
    if (kind != kKindIndirect) { x.ret(0); return; }
    const uint32_t word = x.at<uint16_t>(referenceAddress + kRefSecondWordOffset);
    const uint32_t opponent = 1 - (ownerByteOf(x, referenceAddress) & 1);
    x.c->r[s0] = referenceAddress + kRefSecondWordOffset;
    leaveResidue(x, {{v0, word}, {v1, 1}, {a0, opponent}, {a1, word & kNineBitMask}});
    const uint32_t index = callStep(x, fn::FindIndexStep, return_site::AfterFindIndex);
    if (static_cast<int32_t>(index) >= 0) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        const uint32_t wordAgain = x.at<uint16_t>(referenceAddress + kRefSecondWordOffset);
        leaveResidue(x, {{v1, ownerByte & 1}, {v0, wordAgain}, {a2, 1}, {a0, 1 - (ownerByte & 1)}, {a1, wordAgain & kNineBitMask}});
        callStep(x, fn::FollowUpStep, return_site::AfterFollowUp);
    }
    x.ret(0);
}

/* Signed argument below 0x29: whether `09F659B4(value, 0)` is positive (signed). Otherwise whether `09F675B0(value,
 * &local)` leaves a positive local word (initialised to 0 before the call). */
void positiveRangeAnswer(SwapCtx &x) {
    CallbackFrame<0, 32, 12> frame(x);
    const uint32_t value = x.arg(0);
    const bool low = static_cast<int32_t>(value) < static_cast<int32_t>(kLowRangeLimit);
    x.c->r[at] = low;
    if (low) {
        x.c->r[a1] = 0;
        const uint32_t answer = callStep(x, fn::LowRangeStep, return_site::AfterLowRange);
        x.ret(static_cast<int32_t>(answer) > 0 ? 1 : 0);
        return;
    }
    const uint32_t local = x.c->r[29] + 0x1C;
    x.c->r[a1] = local;
    x.at<uint32_t>(local) = 0;
    callStep(x, fn::HighRangeStep, return_site::AfterHighRange);
    const uint32_t answer = x.at<uint32_t>(local);
    x.ret(static_cast<int32_t>(answer) > 0 ? 1 : 0);
}

/* The poll step `09F62DD0(3)` nonzero: 1. Otherwise with word `09F7D4C0` zero the event latch `09F7D4C4` is cleared and the
 * result is 0; with it nonzero and the latch clear the latch is set, `09F62D88(3, 0, 0, 0)` posts the event and the result
 * is 1. */
void postEventOnce(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[a0] = kEventThree;
    if (callStep(x, fn::PollEventStep, return_site::AfterPollForEvent42EC) != 0) { x.ret(1); return; }
    leaveResidue(x, {{v0, upperOf(x, kPendingEventA)}});
    const uint32_t pending = guestWord(x, kPendingEventA);
    x.c->r[v0] = pending;
    if (pending == 0) {
        x.c->r[v0] = upperOf(x, kPendingEventB);
        guestRef(x, kPendingEventB) = 0;
        x.ret(0);
        return;
    }
    const uint32_t latch = guestWord(x, kPendingEventB);
    x.c->r[v0] = latch;
    if (latch != 0) { x.ret(1); return; }
    leaveResidue(x, {{v1, 1}, {v0, upperOf(x, kPendingEventB)}});
    guestRef(x, kPendingEventB) = 1;
    leaveResidue(x, {{a0, kEventThree}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::PostEventStep, return_site::AfterPostEvent42EC);
    x.ret(1);
}

/* With the posted-event counter `09F790D0` at 0 posts event 0x15 (flag bit 0x8000 of halfword `09F788C0`, halfword
 * `09F788C2`) and counts it; at 1 polls `09F62DD0(0x15)` and clears the flag `09F790CC` when it answers zero. */
void postOrPollEvent15(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flags = guestHalf(x, kEventFlags), argument = guestHalf(x, kEventArgA);
    const uint32_t flagBit = (flags & kEventFlagBit) != 0 ? 1 : 0;
    const uint32_t counter = guestWord(x, kPostedCount);
    leaveResidue(x, {{a0, counter}, {v1, 1}, {a1, flagBit}, {a2, argument}});
    if (counter == 1) {
        x.c->r[a0] = kEventKind15;
        if (callStep(x, fn::PollEventStep, return_site::AfterPollEvent40FB4) == 0) {
            x.c->r[v1] = upperOf(x, kPostedFlag);
            guestRef(x, kPostedFlag) = 0;
        }
        return;
    }
    if (counter != 0) return;
    x.c->r[a0] = kEventKind15;
    x.c->r[a3] = 0;
    callStep(x, fn::PostEventStep, return_site::AfterPostEvent40FB4);
    const uint32_t next = guestWord(x, kPostedCount) + 1;
    leaveResidue(x, {{v1, upperOf(x, kPostedCount)}, {a0, next}});
    guestRef(x, kPostedCount) = next;
}

/* Same with event 0x3D: while the counter is zero and halfword `09F788C2` is zero the snapshot word `09F7D464` is copied to
 * the pending word `09F7D468` first; the event is posted with that halfword and the counter incremented. */
void postOrPollEvent3D(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t argument = guestHalf(x, kEventArgA);
    const uint32_t counter = guestWord(x, kPostedCount);
    leaveResidue(x, {{a1, argument}, {v0, counter}});
    if (counter != 0) {
        x.c->r[a0] = kEventKind3D;
        if (callStep(x, fn::PollEventStep, return_site::AfterPollEvent41CFC) == 0) {
            x.c->r[v1] = upperOf(x, kPostedFlag);
            guestRef(x, kPostedFlag) = 0;
        }
        return;
    }
    if (argument == 0) {
        const uint32_t snapshot = guestWord(x, kSnapshotWord);
        leaveResidue(x, {{v1, snapshot}, {v0, upperOf(x, kPendingWord)}});
        guestRef(x, kPendingWord) = snapshot;
    }
    leaveResidue(x, {{a0, kEventKind3D}, {a2, 0}, {a3, 0}});
    callStep(x, fn::PostEventStep, return_site::AfterPostEvent41CFC);
    const uint32_t next = guestWord(x, kPostedCount) + 1;
    leaveResidue(x, {{v1, upperOf(x, kPostedCount)}, {a0, next}});
    guestRef(x, kPostedCount) = next;
}

/* Event 0x3E: while the counter is zero posts it with flag bit 0x8000 of halfword `09F788C0`, halfword `09F788C2` and the
 * word built from halfwords `09F788C4`/`09F788C6`, and counts it; then always polls `09F62DD0(0x3E)` and clears the flag
 * `09F790CC` when it answers zero. */
void postEvent3EAndPoll(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flags = guestHalf(x, kEventFlags);
    const uint32_t counter = guestWord(x, kPostedCount);
    const uint32_t flagBit = (flags & kEventFlagBit) != 0 ? 1 : 0;
    leaveResidue(x, {{v1, flags & kEventFlagBit}, {v0, counter}, {a1, flagBit}});
    if (counter == 0) {
        const uint32_t argument = guestHalf(x, kEventArgA);
        const uint32_t low = guestHalf(x, kEventArgB), high = guestHalf(x, kEventArgC);
        leaveResidue(x, {{a2, argument}, {a0, kEventKind3E}, {v1, low}, {v0, high << 16}, {a3, low | (high << 16)}});
        callStep(x, fn::PostEventStep, return_site::AfterPostEvent41F88);
        const uint32_t next = guestWord(x, kPostedCount) + 1;
        leaveResidue(x, {{v0, upperOf(x, kPostedCount)}, {v1, next}});
        guestRef(x, kPostedCount) = next;
    }
    x.c->r[a0] = kEventKind3E;
    if (callStep(x, fn::PollEventStep, return_site::AfterPollEvent41F88) == 0) {
        x.c->r[v1] = upperOf(x, kPostedFlag);
        guestRef(x, kPostedFlag) = 0;
    }
}

/* The owner's record word `+0x1C` below 2 gives 0; kind 0x23 gives 1; otherwise 1 when the flag lookup `09F4D2B8` answers
 * nonzero for key 0x16CB or key 0x16E4, else 0. */
void flagLookupForReference(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordLimitWord);
    step::writeRecordProduct(x, owner);
    const bool below = word < 2;
    leaveResidue(x, {{a1, owner}, {v1, step::playerRecordOffset(owner)}, {v0, word}, {at, below}});
    if (below) { x.ret(0); return; }
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v0, kKindBlocked}, {v1, kind}});
    if (kind == kKindBlocked) { x.ret(1); return; }
    x.c->r[a0] = kFlagKeyA;
    if (callStep(x, fn::FlagLookupStep, return_site::AfterFlagLookupA) != 0) { x.ret(1); return; }
    x.c->r[a0] = kFlagKeyB;
    x.ret(callStep(x, fn::FlagLookupStep, return_site::AfterFlagLookupB) != 0 ? 1 : 0);
}

// clang-format off
SwapReg rCardState({"libduel_eng.CardStateForReference09ED914C","libduel_eng",offsetOf(0x09ED914C),cardStateForReference});
SwapReg rOpposing({"libduel_eng.OpposingWordSetAfterChecks09EE313C","libduel_eng",offsetOf(0x09EE313C),opposingWordSetAfterChecks});
SwapReg rAnnounce({"libduel_eng.AnnounceTurnForOwner09EFB660","libduel_eng",offsetOf(0x09EFB660),announceTurnForOwner});
SwapReg rFollowUp({"libduel_eng.FollowUpWhenIndexFound09EFBF30","libduel_eng",offsetOf(0x09EFBF30),followUpWhenIndexFound});
SwapReg rRange({"libduel_eng.PositiveRangeAnswer09F64AE0","libduel_eng",offsetOf(0x09F64AE0),positiveRangeAnswer});
SwapReg rPostOnce({"libduel_eng.PostEventOnce09EB42EC","libduel_eng",offsetOf(0x09EB42EC),postEventOnce});
SwapReg rEvent15({"libduel_eng.PostOrPollEvent1509F40FB4","libduel_eng",offsetOf(0x09F40FB4),postOrPollEvent15});
SwapReg rEvent3D({"libduel_eng.PostOrPollEvent3D09F41CFC","libduel_eng",offsetOf(0x09F41CFC),postOrPollEvent3D});
SwapReg rEvent3E({"libduel_eng.PostEvent3EAndPoll09F41F88","libduel_eng",offsetOf(0x09F41F88),postEvent3EAndPoll});
SwapReg rFlagLookup({"libduel_eng.FlagLookupForReference09EDC44C","libduel_eng",offsetOf(0x09EDC44C),flagLookupForReference});
// clang-format on
} // namespace
