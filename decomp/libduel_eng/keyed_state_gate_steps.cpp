/* Ten EU duel gates that look a card or slot up (a keyed flag lookup, a per-slot table entry or a record word of the
 * opposing owner) and then answer, forward or notify.
 * See docs/tf1effects/KEYED_STATE_GATE_STEPS.md.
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
constexpr uint32_t CardRatingStep = offsetOf(0x09F465C0);
constexpr uint32_t ForwardStep = offsetOf(0x09EDC98C);
constexpr uint32_t SlotRatingStep = offsetOf(0x09F43470);
constexpr uint32_t DirectStep = offsetOf(0x09ED6480);
constexpr uint32_t SlotQueueStep = offsetOf(0x09F2C388);
constexpr uint32_t SlotClearStep = offsetOf(0x09F30664);
constexpr uint32_t KindStateStep = offsetOf(0x09ED30B8);
constexpr uint32_t KeyedFlagStep = offsetOf(0x09F4D2B0);
constexpr uint32_t OpposingStateStep = offsetOf(0x09F55BBC);
constexpr uint32_t CountedStateStep = offsetOf(0x09F44114);
constexpr uint32_t ModeNotifyStep = offsetOf(0x09E998D4);
constexpr uint32_t ScheduleStep = offsetOf(0x09F28B88);
constexpr uint32_t CounterNotifyStep = offsetOf(0x09E99824);
constexpr uint32_t CounterCommandStep = offsetOf(0x09F0E80C);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCardRating = 0x09EDD5F0, AfterForward = 0x09EDD614;
constexpr uint32_t AfterSlotRating = 0x09EB2BF4, AfterDirect = 0x09EE1B28;
constexpr uint32_t AfterSlotQueue = 0x09ECB274, AfterSlotClear = 0x09ECB28C;
constexpr uint32_t AfterKindState = 0x09EDBAC8, AfterKeyedFlagB = 0x09EDBB24;
constexpr uint32_t AfterKeyedFlagC = 0x09EDD194, AfterCardRatingC = 0x09EDD1B4;
constexpr uint32_t AfterKeyedFlagD = 0x09EDA394, AfterOpposingState = 0x09EDA3EC;
constexpr uint32_t AfterCountedStateA = 0x09EDDD34, AfterCountedStateB = 0x09EDDD50;
constexpr uint32_t AfterModeNotify = 0x09F0AA10, AfterSchedule = 0x09F0AA5C;
constexpr uint32_t AfterCounterNotify = 0x09F15420, AfterCounterCommand = 0x09F15450;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefHalfwordOffset = 0, kRefSecondOffset = 0x14, kRefFlagByteOffset = 0x15, kRefStateByteOffset = 0x16;
constexpr uint32_t kRecordOwnerWordB = 0xC, kRecordSlotWords = 0x3C, kSlotStride = 20, kRefWordOffset = 8;
constexpr uint32_t kKindBlocked = 0x23, kKindDirect = 0x16, kKindCounted = 0xF, kKindCounter = 5;
constexpr uint32_t kCardRatingKey = 0xB, kCardRatingValue = 0x1846, kSpecialModeWord = 0x09F78788, kSpecialModeA = 0x7F, kSpecialModeB = 0x80;
constexpr uint32_t kTableFlagWord = 0x09F77DC4, kHeldFlagWord = 0x09F77884, kSlotTable = 0x09F790DC, kSlotModeWord = 0x09F790E0, kSlotModeSix = 4;
constexpr uint32_t kSlotModeOther = 0x4A, kSlotRatingKey = 0xF, kCardIdMask = 0x1FFF, kSlotIdOffset = 0x10, kSlotFlagOffset = 0x11;
constexpr uint32_t kKeyedCardA = 0x169E, kKeyedCardB = 0x167E, kKeyedCardC = 0x15B6, kKeyA = 0x1532, kKeyB = 0x129E, kKeyC = 0x157F;
constexpr uint32_t kKeyedCardD = 0x17F6, kKeyedCardE = 0x175B, kKeyD = 0xFF8, kKeyE = 0xFA7, kKeyF = 0x159D;
constexpr uint32_t kCountedMinimum = 0xBB8, kCounterWord = 0x09F78798, kCounterModeFirst = 1, kCounterModeSecond = 0;
constexpr uint32_t kScheduleCounterA = 0x09F7D51C, kScheduleCounterB = 0x09F7D51E, kScheduleCounterC = 0x09F7D520;
constexpr uint32_t kAnnounceKey = 3, kCommandKey = 0xE;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint16_t guestHalf(SwapCtx &x, uint32_t address) { return x.at<uint16_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t recordWord(SwapCtx &x, uint32_t owner, uint32_t offset) { return x.at<uint32_t>(step::playerRecordAddress(x, owner) + offset); }

/* Opposing owner's record word `+0xC` nonzero: `09F465C0(owner, 0xB, 0x1846)` nonzero gives `09EDC98C(reference,
 * second)`; otherwise the table flag word `09F77DC4` nonzero gives the same forward; else 0. */
void forwardForRatedOrTableFlag(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - ownerBit) & 1;
    const uint32_t word = recordWord(x, opponent, kRecordOwnerWordB);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{a0, ownerBit}, {v1, step::playerRecordOffset(opponent)}, {v0, word}});
    x.c->r[s0] = second;
    if (word == 0) { x.ret(0); return; }
    leaveResidue(x, {{a1, kCardRatingKey}, {a2, kCardRatingValue}});
    if (callStep(x, fn::CardRatingStep, return_site::AfterCardRating) == 0) {
        const uint32_t flag = guestWord(x, kTableFlagWord);
        x.c->r[v0] = flag;
        if (flag == 0) { x.ret(0); return; }
    }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::ForwardStep, return_site::AfterForward));
}

/* Card id (13 bits of the halfword at `+0x10`) of the slot entry `index` of the table at `09F790DC`; 0 when slot mode
 * `09F790E0` is 0x4A, and 0 when it is 4, the held flag `09F77884` is the opposite of the entry's bit 5 flag and
 * `09F43470(flag, 0xF)` answers zero. */
void cardIdForSlotEntry(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t index = x.arg(0);
    x.c->r[a2] = index;
    const uint32_t entry = x.moved(kSlotTable, kModuleBase) + index * 4;
    x.c->r[s0] = entry;
    const uint32_t flag = (x.at<uint8_t>(entry + kSlotFlagOffset) >> 5) & 1;
    const uint32_t mode = guestWord(x, kSlotModeWord);
    leaveResidue(x, {{v1, mode}, {a0, flag}, {v0, kSlotModeSix}});
    if (mode == kSlotModeSix) {
        const uint32_t held = guestWord(x, kHeldFlagWord) ^ 1;
        x.c->r[v0] = held;
        if (flag == held) {
            x.c->r[a1] = kSlotRatingKey;
            if (callStep(x, fn::SlotRatingStep, return_site::AfterSlotRating) == 0) { x.ret(0); return; }
        }
    }
    const uint32_t modeAgain = guestWord(x, kSlotModeWord);
    leaveResidue(x, {{v1, modeAgain}, {v0, kSlotModeOther}});
    if (modeAgain == kSlotModeOther) { x.ret(0); return; }
    x.ret(x.at<uint16_t>(entry + kSlotIdOffset) & kCardIdMask);
}

/* Kind 0x16 whose flag byte `+0x15` bit 1 equals the owner bit, bits 2..5 below 5, bit 7 set and byte `+0x16` bits 3..6
 * equal to 0xE: returns `09ED6480(reference)`; otherwise 0. */
void callWhenKindFieldsMatch(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindDirect}});
    if (kind != kKindDirect) { x.ret(0); return; }
    const uint32_t flags = x.at<uint8_t>(referenceAddress + kRefFlagByteOffset);
    const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{a2, flags}, {a3, referenceAddress + kRefSecondOffset}});
    leaveResidue(x, {{v1, (flags >> 1) & 1}, {v0, ownerBit}});
    if (((flags >> 1) & 1) != ownerBit) { x.ret(0); return; }
    const uint32_t counter = (flags >> 2) & 0xF;
    leaveResidue(x, {{v0, counter}, {at, counter < 5}});
    if (counter >= 5) { x.ret(0); return; }
    const uint32_t armed = (flags >> 7) & 1;
    x.c->r[v0] = armed;
    if (armed == 0) { x.ret(0); return; }
    const uint32_t field = (x.at<uint8_t>(referenceAddress + kRefStateByteOffset) >> 3) & 0xF;
    leaveResidue(x, {{v1, field}, {v0, kCommandKey}});
    if (field != kCommandKey) { x.ret(0); return; }
    x.ret(callStep(x, fn::DirectStep, return_site::AfterDirect));
}

/* Stores the low halfword of the owner's slot word for the reference's kind bits into halfword `+8` of the reference,
 * calls `09F2C388(owner, kind bits, 4, 0)` and `09F30664(owner, kind bits, 0)`. Returns 1. */
void applySlotWordAndNotify(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    const uint32_t kindBits = (ownerByte >> 1) & 0x1F;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordSlotWords + kindBits * kSlotStride);
    step::writeRecordProduct(x, owner);
    x.at<uint16_t>(referenceAddress + kRefWordOffset) = static_cast<uint16_t>(word);
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v1, kindBits}, {v0, ownerByteAgain << 26}, {a0, owner}, {a1, kindBits}, {a2, 4}, {a3, 0}});
    callStep(x, fn::SlotQueueStep, return_site::AfterSlotQueue);
    const uint32_t ownerByteLast = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByteLast << 26}, {a2, 0}, {a0, ownerByteLast & 1}, {a1, (ownerByteLast >> 1) & 0x1F}});
    callStep(x, fn::SlotClearStep, return_site::AfterSlotClear);
    x.ret(1);
}

/* The kind-state step `09ED30B8()` zero: 0. Kind 0x23: 1. Otherwise the key for the card (0x169E: 0x1532, 0x167E: 0x129E,
 * 0x15B6: 0x157F; any other keeps the caller's saved register) is looked up with `09F4D2B0(owner, key)`: nonzero gives 1. */
void flagLookupForKeyedCard(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    if (callStep(x, fn::KindStateStep, return_site::AfterKindState) == 0) { x.ret(0); return; }
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindBlocked}});
    if (kind == kKindBlocked) { x.ret(1); return; }
    const uint32_t card = x.at<uint16_t>(referenceAddress + kRefHalfwordOffset);
    x.c->r[v1] = card;
    x.c->r[v0] = kKeyedCardA;
    if (card == kKeyedCardA) { x.c->r[s0] = kKeyA; }
    else {
        x.c->r[v0] = kKeyedCardB;
        if (card == kKeyedCardB) { x.c->r[s0] = kKeyB; }
        else {
            x.c->r[v0] = kKeyedCardC;
            if (card == kKeyedCardC) x.c->r[s0] = kKeyC;
        }
    }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, x.c->r[s0]}, {a0, ownerByte & 1}});
    x.ret(callStep(x, fn::KeyedFlagStep, return_site::AfterKeyedFlagB) != 0 ? 1 : 0);
}

/* Kind 0x23: 1. Otherwise the key for card 0x17F6 (0xFF8) or 0x175B (0xFA7), else the caller's saved register: when
 * `09F4D2B0(owner, key)` is zero the result is 0; otherwise 1 unless `09F465C0(owner, 0xB, key)` is nonzero. */
void flagThenRatingForKeyedCard(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindBlocked}});
    if (kind == kKindBlocked) { x.ret(1); return; }
    const uint32_t card = x.at<uint16_t>(referenceAddress + kRefHalfwordOffset);
    x.c->r[v1] = card;
    x.c->r[v0] = kKeyedCardD;
    if (card == kKeyedCardD) { x.c->r[s0] = kKeyD; }
    else {
        x.c->r[v0] = kKeyedCardE;
        if (card == kKeyedCardE) x.c->r[s0] = kKeyE;
    }
    const uint32_t key = x.c->r[s0];
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, key}, {a0, ownerByte & 1}});
    if (callStep(x, fn::KeyedFlagStep, return_site::AfterKeyedFlagC) == 0) { x.ret(0); return; }
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByteAgain}, {a2, key}, {a1, kCardRatingKey}, {a0, ownerByteAgain & 1}});
    x.ret(callStep(x, fn::CardRatingStep, return_site::AfterCardRatingC) == 0 ? 1 : 0);
}

/* Kind 0x23, or `09F4D2B0(owner, 0x159D)` nonzero: 1 when the opposing owner's record word `+0xC` is nonzero; otherwise
 * whether `09F55BBC()` is nonzero. Without the flag: 0. */
void stateCodeForOpposingWord(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindBlocked}});
    if (kind != kKindBlocked) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte}, {a1, kKeyF}, {a0, ownerByte & 1}});
        if (callStep(x, fn::KeyedFlagStep, return_site::AfterKeyedFlagD) == 0) { x.ret(0); return; }
    }
    const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - ownerBit) & 1;
    const uint32_t word = recordWord(x, opponent, kRecordOwnerWordB);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{v0, 1}, {a0, ownerBit}, {a1, step::playerRecordOffset(opponent)}, {v1, word}});
    if (word != 0) { x.ret(1); return; }
    x.ret(callStep(x, fn::OpposingStateStep, return_site::AfterOpposingState) != 0 ? 1 : 0);
}

/* Kind 0xF whose state bit (byte `+0x16` bit 5) equals the owner bit and halfword `+0x14` of 0xBB8 or more (signed):
 * whether `09F44114(owner, 0)` and then `09F44114(owner, 1)` are both nonzero (the last answer is returned as 0 or 1);
 * otherwise 0. */
void countedStateForOwner(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindCounted}});
    if (kind != kKindCounted) { x.c->r[s0] = referenceAddress; x.ret(0); return; }
    x.c->r[s0] = referenceAddress;
    const uint32_t stateBit = (x.at<uint8_t>(referenceAddress + kRefStateByteOffset) >> 5) & 1;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    leaveResidue(x, {{v0, stateBit}, {v1, ownerByte}, {a0, owner}, {a1, referenceAddress + kRefSecondOffset}});
    if (stateBit != owner) { x.ret(0); return; }
    const uint32_t count = x.at<uint16_t>(referenceAddress + kRefSecondOffset);
    const bool below = static_cast<int32_t>(count) < static_cast<int32_t>(kCountedMinimum);
    leaveResidue(x, {{v0, count}, {at, below}});
    if (below) { x.ret(0); return; }
    x.c->r[a1] = 0;
    if (callStep(x, fn::CountedStateStep, return_site::AfterCountedStateA) == 0) { x.ret(0); return; }
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByteAgain}, {a1, 1}, {a0, ownerByteAgain & 1}});
    x.ret(callStep(x, fn::CountedStateStep, return_site::AfterCountedStateB) != 0 ? 1 : 0);
}

/* Special-mode word 0x7F: `09F28B88(reference, opponent, 100 * (sum of the three halfwords at 09F7D51C))`, returns 0.
 * Word 0x80: `09E998D4(owner, byte +2 bits 1..5, 3)`, returns 0x7F. Otherwise 0. */
void specialModeScheduleOrNotify(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        const uint32_t sum = guestHalf(x, kScheduleCounterA) + guestHalf(x, kScheduleCounterB) + guestHalf(x, kScheduleCounterC);
        leaveResidue(x, {{a1, 1 - (ownerByte & 1)}, {a2, sum * 100}, {v1, sum * 5}, {v0, sum * 25}});
        callStep(x, fn::ScheduleStep, return_site::AfterSchedule);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte << 26}, {a2, kAnnounceKey}, {a0, ownerByte & 1}, {a1, (ownerByte >> 1) & 0x1F}});
    callStep(x, fn::ModeNotifyStep, return_site::AfterModeNotify);
    x.ret(kSpecialModeA);
}

/* Kind other than 5: 1. Otherwise with the counter word `09F77F98` at 1: `09F0E80C(reference, owner, 0xE, halfword
 * 09F7D51E)` and 1; at 0: `09E99824(opponent, halfword +0, 0)`, the counter incremented and 0; any other value: 1. */
void counterGateForKind5(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindCounter}});
    if (kind != kKindCounter) { x.ret(1); return; }
    const uint32_t counter = guestWord(x, kCounterWord);
    leaveResidue(x, {{v1, 1}, {v0, counter}});
    if (counter == kCounterModeFirst) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v1, ownerByte}, {v0, next_callbacks::upperAddress(x, offsetOf(kScheduleCounterB))},
                         {a3, guestHalf(x, kScheduleCounterB)}, {a1, ownerByte & 1}, {a2, kCommandKey}});
        callStep(x, fn::CounterCommandStep, return_site::AfterCounterCommand);
        x.ret(1);
        return;
    }
    if (counter != kCounterModeSecond) { x.ret(1); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte & 1}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, 0}, {a0, 1 - (ownerByte & 1)}});
    callStep(x, fn::CounterNotifyStep, return_site::AfterCounterNotify);
    const uint32_t next = guestWord(x, kCounterWord) + 1;
    leaveResidue(x, {{v1, next_callbacks::upperAddress(x, offsetOf(kCounterWord))}, {a0, next}, {v0, 0}});
    x.at<uint32_t>(x.moved(kCounterWord, kModuleBase)) = next;
    x.ret(0);
}

// clang-format off
SwapReg rRatedFlag({"libduel_eng.ForwardForRatedOrTableFlag09EDD590","libduel_eng",offsetOf(0x09EDD590),forwardForRatedOrTableFlag});
SwapReg rSlotCard({"libduel_eng.CardIdForSlotEntry09EB2B98","libduel_eng",offsetOf(0x09EB2B98),cardIdForSlotEntry});
SwapReg rKindFields({"libduel_eng.CallWhenKindFieldsMatch09EE1AA4","libduel_eng",offsetOf(0x09EE1AA4),callWhenKindFieldsMatch});
SwapReg rSlotWord({"libduel_eng.ApplySlotWordAndNotify09ECB204","libduel_eng",offsetOf(0x09ECB204),applySlotWordAndNotify});
SwapReg rKeyedFlag({"libduel_eng.FlagLookupForKeyedCard09EDBAB0","libduel_eng",offsetOf(0x09EDBAB0),flagLookupForKeyedCard});
SwapReg rKeyedRating({"libduel_eng.FlagThenRatingForKeyedCard09EDD140","libduel_eng",offsetOf(0x09EDD140),flagThenRatingForKeyedCard});
SwapReg rOpposing({"libduel_eng.StateCodeForOpposingWord09EDA360","libduel_eng",offsetOf(0x09EDA360),stateCodeForOpposingWord});
SwapReg rCounted({"libduel_eng.CountedStateForOwner09EDDCCC","libduel_eng",offsetOf(0x09EDDCCC),countedStateForOwner});
SwapReg rModeSchedule({"libduel_eng.SpecialModeScheduleOrNotify09F0A9CC","libduel_eng",offsetOf(0x09F0A9CC),specialModeScheduleOrNotify});
SwapReg rCounterGate({"libduel_eng.CounterGateForKind509F153C8","libduel_eng",offsetOf(0x09F153C8),counterGateForKind5});
// clang-format on
} // namespace
