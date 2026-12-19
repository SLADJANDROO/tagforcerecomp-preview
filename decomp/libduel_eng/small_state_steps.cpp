/* Ten small EU duel helpers over global state words and player records: a step runner that clears a pending word,
 * count/compare gates, a staging writer with its queue append, flag setters and a few lookups.
 * See docs/tf1effects/SMALL_STATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ExecuteStep = offsetOf(0x09E91D28);
constexpr uint32_t SearchStep = offsetOf(0x09F4A888);
constexpr uint32_t PairCheckStep = offsetOf(0x09EB4778);
constexpr uint32_t CountStep = offsetOf(0x09E99404);
constexpr uint32_t ReferenceCheckStep = offsetOf(0x09EB471C);
constexpr uint32_t CardLookup = offsetOf(0x09F0BC54);
constexpr uint32_t QueueAppend = offsetOf(0x09F62C68);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterExecute = 0x09E91FD0, AfterSearch = 0x09ED2FCC, AfterPairCheck = 0x09F03C60;
constexpr uint32_t AfterCount = 0x09E996B8, AfterReferenceCheck = 0x09F12760, AfterCardLookup = 0x09F0BD64;
} // namespace return_site

/* Global words and bytes, as absolute addresses of the EU build. */
constexpr uint32_t kPendingStepWord = 0x09F7D4C8, kStepArgumentWordA = 0x09F7D4DC, kStepArgumentWordB = 0x09F7D4BC;
constexpr uint32_t kCountGateActive = 0x09F7D4FC, kCountGateKey = 0x09F7D500, kCountGateMode = 0x09F7D504, kCountGateTotal = 0x09F7D50E;
constexpr uint32_t kStatePointerWord = 0x09F7866C;
constexpr uint32_t kStagingByte = 0x09F781D0, kStagingHalfwords = 0x09F781D4, kStagingTail = 0x09F781DC;
constexpr uint32_t kQueueModeWord = 0x09F7E004, kQueueCountWord = 0x09F7E008, kQueueBasePointer = 0x09F7E00C;
constexpr uint32_t kBlockFlagsByte = 0x09F788BA, kBlockClearedBytes = 0x09F788BC;

constexpr uint32_t kStepModeSecond = 2, kRecordWord08Offset = 0xC;
constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 7, kRefNineBitShift = 17, kNineBitFromShifted = 23;
constexpr uint32_t kPairCardKind = 0x0B, kPairResultFound = 0x800;
constexpr uint32_t kCountStepMode = 3;
constexpr uint32_t kQueueModeActive = 1, kQueueCapacity = 0x7FF, kQueueEntryShift = 3, kQueuePayloadOffset = 4;
constexpr uint32_t kStagingFlagBit = 4, kClassCardA = 0x19EF, kClassCardB = 0x157E, kClassValueA = 4, kClassValueB = 5;
constexpr uint32_t kClassLookupHit = 3, kClassLookupMiss = 2, kLookupHalfwordOffset = 6;
constexpr uint8_t kBlockFlagsSetA = 0x40, kBlockFlagsSetB = 0x80;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t &guestWordRef(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t upper(SwapCtx &x, uint32_t absoluteAddress) { return next_callbacks::upperAddress(x, offsetOf(absoluteAddress)); }

/* Runs the step with the two pending argument words, a mode and `arg2`, then clears the pending word. Returns 1. */
void runStepWithPendingWords(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t first = x.arg(0), selector = x.arg(1), third = x.arg(2);
    const uint32_t mode = selector != 0 ? kStepModeSecond : first;
    leaveResidue(x, {{a0, guestWord(x, kStepArgumentWordA)}, {a1, guestWord(x, kStepArgumentWordB)}, {a2, mode}, {a3, third},
                     {v0, upper(x, kStepArgumentWordB)}});
    callStep(x, fn::ExecuteStep, return_site::AfterExecute);
    guestWordRef(x, kPendingStepWord) = 0;
    x.ret(1);
}

/* The record word at +0xC of the reference owner's player record, minus one when the search for (a1, nine-bit value) found something. */
void ownerWordMinusSearchHit(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), searchKey = x.arg(1);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t nine = ref.nineBitValue();
    leaveResidue(x, {{s0, referenceAddress}, {v0, nine}, {a0, searchKey}, {a1, nine}});
    const int32_t found = static_cast<int32_t>(callStep(x, fn::SearchStep, return_site::AfterSearch));
    const uint32_t owner = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWord08Offset);
    const uint32_t hit = found >= 0;
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v1, step::playerRecordOffset(owner)}, {a0, hit}});
    x.ret(word - hit);
}

/* Gate on the side recorded in the state structure: `kind == 0xB` answers 0x800, smaller kinds ask the pair check. */
void pairCheckGate(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t side = x.arg(0), kind = x.arg(1), amount = x.arg(2);
    const uint32_t state = guestWord(x, kStatePointerWord);
    const uint32_t stateOwner = x.at<uint8_t>(state + kRefOwnerByteOffset) & 1;
    leaveResidue(x, {{v1, side}, {a0, state}, {v0, stateOwner}});
    if (side == stateOwner) { x.ret(0); return; }
    x.c->r[v0] = kPairCardKind;
    if (kind == kPairCardKind) { x.ret(kPairResultFound); return; }
    const bool smaller = static_cast<int32_t>(kind) < static_cast<int32_t>(kPairCardKind);
    x.c->r[at] = smaller;
    if (!smaller) { x.ret(0); return; }
    leaveResidue(x, {{a2, kind + amount}, {a1, side}});
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheck) != 0 ? kPairResultFound : 0);
}

/* Adds `arg2` to the running total when the gate words say a count of mode 3 for `arg0` is already active;
 * otherwise runs the count step (arg0, 3, arg1, arg2) and returns its result. */
void accumulateOrCount(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t key = x.arg(0), amount = x.arg(1), extra = x.arg(2);
    const uint32_t active = guestWord(x, kCountGateActive);
    leaveResidue(x, {{v1, active}});
    bool accumulate = false;
    if (active != 0) {
        const uint32_t storedKey = guestWord(x, kCountGateKey);
        leaveResidue(x, {{v1, storedKey}});
        if (storedKey == key) {
            const uint32_t mode = guestWord(x, kCountGateMode);
            leaveResidue(x, {{a3, mode}, {v1, kCountStepMode}});
            accumulate = mode == kCountStepMode;
        }
    }
    if (accumulate) {
        uint16_t &total = x.at<uint16_t>(x.moved(kCountGateTotal, kModuleBase));
        const uint32_t added = total + (extra & 0xFFFF);
        leaveResidue(x, {{a0, added}, {a1, extra & 0xFFFF}, {v1, upper(x, kCountGateTotal)}});
        total = static_cast<uint16_t>(added);
        return;
    }
    leaveResidue(x, {{v0, amount & 0xFFFF}, {a3, extra & 0xFFFF}, {a2, amount & 0xFFFF}, {a1, kCountStepMode}});
    x.ret(callStep(x, fn::CountStep, return_site::AfterCount));
}

/* For a reference with a nonzero check: its mode byte (+7) 1 asks "owner equals `arg1`", 0 asks "owner differs", any other mode holds. */
void referenceSideMatches(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1);
    leaveResidue(x, {{s1, referenceAddress}, {s0, side}});
    if (callStep(x, fn::ReferenceCheckStep, return_site::AfterReferenceCheck) == 0) { x.ret(0); return; }
    const uint32_t mode = x.at<uint8_t>(referenceAddress + kRefModeByteOffset);
    const uint32_t owner = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1;
    leaveResidue(x, {{v1, mode}, {v0, 1}});
    if (mode == 1) { x.ret(side == owner); return; }
    if (mode == 0) { x.ret(side != owner); return; }
    x.ret(1);
}

/* Two card ids map straight to a class; others go through a card lookup whose entry's halfword (+6) picks 3 or 2. */
void cardIdClassOrLookup(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t cardId = x.arg(0);
    leaveResidue(x, {{v0, kClassCardA}});
    if (cardId == kClassCardA) { x.ret(kClassValueA); return; }
    leaveResidue(x, {{v0, kClassCardB}});
    if (cardId == kClassCardB) { x.ret(kClassValueB); return; }
    const uint32_t entry = callStep(x, fn::CardLookup, return_site::AfterCardLookup);
    if (entry == 0) { x.ret(0); return; }
    const uint32_t halfword = x.at<uint16_t>(entry + kLookupHalfwordOffset);
    x.ret(halfword != 0 ? kClassLookupHit : kClassLookupMiss);
}

/* Stages four halfwords (arg0..arg3) in global memory, marks the staging byte, clears its tail byte and hands the
 * staged halfwords to the queue append. */
void stageHalfwordsAndAppend(SwapCtx &x) {
    const uint32_t staged = x.moved(kStagingHalfwords, kModuleBase);
    for (int i = 0; i < 4; ++i) x.at<uint16_t>(staged + 2 * i) = static_cast<uint16_t>(x.arg(i));
    uint8_t &flags = x.at<uint8_t>(x.moved(kStagingByte, kModuleBase));
    const uint8_t before = flags;
    flags = static_cast<uint8_t>((before & ~kStagingFlagBit) | kStagingFlagBit);
    x.at<uint8_t>(x.moved(kStagingTail, kModuleBase)) = 0;
    leaveResidue(x, {{v0, upper(x, kStagingTail)}, {v1, flags}});
    x.ret(contextCall(x, fn::QueueAppend, staged, x.arg(1), x.arg(2), x.arg(3)));
}

/* Appends the four signed halfwords at `arg0` to the queue (8-byte entries, payload at +4) while the queue is
 * active and holds fewer than 0x7FF entries. */
void appendHalfwordQuad(SwapCtx &x) {
    const uint32_t source = x.arg(0);
    const uint32_t mode = guestWord(x, kQueueModeWord);
    leaveResidue(x, {{a1, mode}, {v1, 1}});
    if (mode != kQueueModeActive) return;
    const uint32_t count = guestWord(x, kQueueCountWord);
    leaveResidue(x, {{a3, count}, {v1, upper(x, kQueueCountWord)}});
    const bool hasRoom = static_cast<int32_t>(count) < static_cast<int32_t>(kQueueCapacity);
    x.c->r[at] = hasRoom;
    if (!hasRoom) return;
    const uint32_t base = guestWord(x, kQueueBasePointer);
    const uint32_t entry = (count << kQueueEntryShift) + base;
    guestWordRef(x, kQueueCountWord) = count + 1;
    int16_t quad[4];
    for (int i = 0; i < 4; ++i) quad[i] = x.at<int16_t>(source + 2 * i);
    leaveResidue(x, {{v1, static_cast<uint32_t>(static_cast<int32_t>(quad[3]))}, {a1, static_cast<uint32_t>(static_cast<int32_t>(quad[2]))},
                     {a2, static_cast<uint32_t>(static_cast<int32_t>(quad[1]))}, {a3, static_cast<uint32_t>(static_cast<int32_t>(quad[0]))},
                     {t0, entry}});
    for (int i = 0; i < 4; ++i) x.at<int16_t>(entry + kQueuePayloadOffset + 2 * i) = quad[i];
}

/* Clears four state bytes and sets two flag bits in the byte before them. */
void setBlockFlags(SwapCtx &x) {
    for (uint32_t i = 0; i < 4; ++i) x.at<uint8_t>(x.moved(kBlockClearedBytes, kModuleBase) + i) = 0;
    uint8_t &flags = x.at<uint8_t>(x.moved(kBlockFlagsByte, kModuleBase));
    flags = static_cast<uint8_t>((flags & ~kBlockFlagsSetA) | kBlockFlagsSetA);
    const uint32_t afterFirst = flags;
    flags = static_cast<uint8_t>((flags & ~kBlockFlagsSetB) | kBlockFlagsSetB);
    leaveResidue(x, {{v1, upper(x, kBlockFlagsByte)}, {a1, afterFirst}, {a0, flags}});
}

/* Sets (`arg2` nonzero) or clears bit `arg1` of the player's state-flags word. */
void setPlayerStateFlag(SwapCtx &x) {
    const uint32_t player = x.arg(0), mask = 1u << (x.arg(1) & 31);
    uint32_t &flags = x.at<DuelPlayerStateFlags>(step::playerRecordAddress(x, player)).flags;
    const uint32_t flagsAddress = step::playerRecordAddress(x, player) + offsetof(DuelPlayerStateFlags, flags);
    step::writeRecordProduct(x, player);
    if (x.arg(2) != 0) {
        flags |= mask;
        leaveResidue(x, {{a1, mask}, {a0, flagsAddress}, {v1, flags}});
    } else {
        flags &= ~mask;
        leaveResidue(x, {{a1, ~mask}, {a0, flagsAddress}, {v1, flags}});
    }
}

// clang-format off
SwapReg rRun({"libduel_eng.RunStepWithPendingWords09E91FA0","libduel_eng",offsetOf(0x09E91FA0),runStepWithPendingWords});
SwapReg rWord({"libduel_eng.OwnerWordMinusSearchHit09ED2FA4","libduel_eng",offsetOf(0x09ED2FA4),ownerWordMinusSearchHit});
SwapReg rPair({"libduel_eng.PairCheckGate09F03C14","libduel_eng",offsetOf(0x09F03C14),pairCheckGate});
SwapReg rCount({"libduel_eng.AccumulateOrCount09E9964C","libduel_eng",offsetOf(0x09E9964C),accumulateOrCount});
SwapReg rSide({"libduel_eng.ReferenceSideMatches09F12744","libduel_eng",offsetOf(0x09F12744),referenceSideMatches});
SwapReg rClass({"libduel_eng.CardIdClassOrLookup09F0BD30","libduel_eng",offsetOf(0x09F0BD30),cardIdClassOrLookup});
SwapReg rStage({"libduel_eng.StageHalfwordsAndAppend09F39070","libduel_eng",offsetOf(0x09F39070),stageHalfwordsAndAppend});
SwapReg rAppend({"libduel_eng.AppendHalfwordQuad09F62C68","libduel_eng",offsetOf(0x09F62C68),appendHalfwordQuad});
SwapReg rBlock({"libduel_eng.SetBlockFlags09E8CDB8","libduel_eng",offsetOf(0x09E8CDB8),setBlockFlags});
SwapReg rFlag({"libduel_eng.SetPlayerStateFlag09F437D0","libduel_eng",offsetOf(0x09F437D0),setPlayerStateFlag});
// clang-format on
} // namespace
