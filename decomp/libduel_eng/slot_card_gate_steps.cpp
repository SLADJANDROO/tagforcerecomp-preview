/* Ten EU duel gates over a field slot's card id or a packed reference's owner: card-class lookups, owner record word
 * comparisons and packed-command builders.
 * See docs/tf1effects/SLOT_CARD_GATE_STEPS.md.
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
constexpr uint32_t CardClassStep = offsetOf(0x09F67960);
constexpr uint32_t CardStateStep = offsetOf(0x09E6E9F4);
constexpr uint32_t OwnerCountStep = offsetOf(0x09F4DA90);
constexpr uint32_t PendingCheckStep = offsetOf(0x09F538AC);
constexpr uint32_t PairCheckStep = offsetOf(0x09F537D8);
constexpr uint32_t TableCheckStep = offsetOf(0x09F4DC3C);
constexpr uint32_t OwnerCheckStep = offsetOf(0x09ED3044);
constexpr uint32_t ReferenceCountStep = offsetOf(0x09ED2FA4);
constexpr uint32_t PacketIndexStep = offsetOf(0x09F54BF0);
constexpr uint32_t PacketSendStep = offsetOf(0x09ED12E0);
constexpr uint32_t SlotKindStep = offsetOf(0x09F67910);
constexpr uint32_t SlotCheckStep = offsetOf(0x09F49CD8);
constexpr uint32_t OwnerStateStep = offsetOf(0x09F4E3B0);
constexpr uint32_t KindStateStep = offsetOf(0x09F467F0);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCardClassA = 0x09E7E314, AfterCardStateA = 0x09E7E32C;
constexpr uint32_t AfterCountFirst = 0x09E874B4, AfterCountSecond = 0x09E874C0;
constexpr uint32_t AfterPendingCheckA = 0x09EC575C, AfterPairCheckA = 0x09EC5778;
constexpr uint32_t AfterTableCheck = 0x09EE1C18, AfterOwnerCheck = 0x09EE1C68;
constexpr uint32_t AfterReferenceCount = 0x09ED4440;
constexpr uint32_t AfterPacketIndex = 0x09E9CE54, AfterPacketSend = 0x09E9CEB4;
constexpr uint32_t AfterCardClassB = 0x09EC36DC, AfterPairCheckB = 0x09EC36F8;
constexpr uint32_t AfterPendingCheckC = 0x09ED677C, AfterPairCheckC = 0x09ED67A0;
constexpr uint32_t AfterSlotKind = 0x09F49DC0, AfterSlotCheck = 0x09F49DFC;
constexpr uint32_t AfterOwnerState = 0x09F0DCB0, AfterKindState = 0x09F0DD20;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefHalfwordOffset = 0;
constexpr uint32_t kRecordFirstWord = 0, kRecordOwnerWordB = 0xC, kRecordOwnerWordA = 0x10, kRecordOwnerWordC = 0x18;
constexpr uint32_t kRecordSlotsOffset = 0x30, kRecordSecondSlotsOffset = 0x38, kSlotStride = 20, kRecordZoneArrayOffset = 0x710;
constexpr uint32_t kCardIdMask = 0x1FFF, kKindBlocked = 0x23, kKindPairA = 0x12, kKindPairB = 0x13, kSpecialCard = 0x118A;
constexpr uint32_t kSlotKindA = 8, kSlotKindB = 7, kScaleFactor = 300, kPendingTable = 0x09F67B10;
constexpr uint32_t kPlayerSelectionWord = 0x09F77DA0, kPlayerSelectionExtra = 0x09F77DBC, kSecondRecordWordAddress = 0x09F7ACA4;
constexpr uint32_t kPacketBase = 0x4E0000, kPacketFlag = 0x80000000, kPacketMask = 0xFFFF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t recordWord(SwapCtx &x, uint32_t owner, uint32_t offset) { return x.at<uint32_t>(step::playerRecordAddress(x, owner) + offset); }
uint32_t slotHalfword(SwapCtx &x, uint32_t side, uint32_t slot, uint32_t offset) {
    return x.at<uint16_t>(step::playerRecordAddress(x, side & 1) + offset + slot * kSlotStride);
}

/* Slot (side, slot): when its second halfword (`+0x38`) is nonzero and its card is 0x118A the code is 3. Otherwise 2 when
 * the card class step `09F67960(card id)` is nonzero, else whether `09E6E9F4(card id)` is nonzero. */
void classCodeForSlotCard(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotOffset = slot * kSlotStride;
    const uint32_t raw = slotHalfword(x, side, slot, kRecordSlotsOffset);
    const uint32_t second = slotHalfword(x, side, slot, kRecordSecondSlotsOffset);
    const uint32_t card = raw & kCardIdMask;
    x.c->r[s0] = card;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a1, slotOffset}, {a0, step::playerRecordOffset(side & 1)}, {v1, raw}, {v0, second}});
    if (second != 0) {
        x.c->r[v0] = kSpecialCard;
        if (card == kSpecialCard) { x.ret(3); return; }
    }
    x.c->r[a0] = card;
    if (callStep(x, fn::CardClassStep, return_site::AfterCardClassA) != 0) { x.ret(2); return; }
    x.c->r[a0] = card;
    x.ret(callStep(x, fn::CardStateStep, return_site::AfterCardStateA) != 0 ? 1 : 0);
}

/* The opposing owner's first record word is at most 300 times the sum of both owner counts `09F4DA90(0)` and
 * `09F4DA90(1)` and of both players' record words `+0xC` (signed): 1; otherwise 0. */
void recordWithinCountScale(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s1] = referenceAddress;
    x.c->r[a0] = 0;
    const uint32_t first = callStep(x, fn::OwnerCountStep, return_site::AfterCountFirst);
    x.c->r[s0] = first;
    x.c->r[a0] = 1;
    const uint32_t second = callStep(x, fn::OwnerCountStep, return_site::AfterCountSecond);
    const uint32_t ownerWords = recordWord(x, 0, kRecordOwnerWordB) + x.at<uint32_t>(x.moved(kSecondRecordWordAddress, kModuleBase));
    const uint32_t total = first + second + ownerWords;
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - owner) & 1;
    const uint32_t limit = total * kScaleFactor;
    const uint32_t word = recordWord(x, opponent, kRecordFirstWord);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{a1, total}, {a0, total * 15}, {v1, limit}});
    x.ret(static_cast<int32_t>(limit) < static_cast<int32_t>(word) ? 0 : 1);
}

/* A field slot with a card id that passes `09F538AC()` and not `09F537D8(arg0, side, slot)`: 1; otherwise 0. */
void pairCheckForSlotCard(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t card = slotHalfword(x, side, slot, kRecordSlotsOffset) & kCardIdMask;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a3, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, card}});
    x.c->r[s2] = target;
    if (card == 0) { x.ret(0); return; }
    if (callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheckA) == 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheckA) == 0 ? 1 : 0);
}

/* Kind 0x23, or `09F4DC3C(owner, table 09F67B10)` nonzero, and the owner's record word `+0x10` nonzero: returns
 * `09ED3044(reference, second)`; otherwise 0. */
void forwardWhenTableAndWordSet(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s0] = second;
    x.c->r[s1] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    if (kind != kKindBlocked) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v1, kind}, {v0, ownerByte}, {a1, x.moved(kPendingTable, kModuleBase)}, {a0, ownerByte & 1}});
        if (callStep(x, fn::TableCheckStep, return_site::AfterTableCheck) == 0) { x.ret(0); return; }
    }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t word = recordWord(x, owner, kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v1, step::playerRecordOffset(owner)}, {v0, word}, {a0, owner}});
    if (word == 0) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::OwnerCheckStep, return_site::AfterOwnerCheck));
}

/* `09ED2FA4(reference, owner)` counted against the owner's record word `+0x10` (unsigned): above it 0. Otherwise 1 when
 * the count is nonzero, else whether the opposing owner's record word `+0xC` is nonzero. */
void countWithinOwnerWord(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, ownerByte & 1}});
    const uint32_t count = callStep(x, fn::ReferenceCountStep, return_site::AfterReferenceCount);
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByteAgain & 1;
    const uint32_t word = recordWord(x, owner, kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a2, owner}, {a1, 0xFAC}, {a0, step::playerRecordOffset(owner)}, {v1, word}, {at, word < count}});
    if (word < count) { x.ret(0); return; }
    if (count != 0) { x.ret(1); return; }
    const uint32_t opponent = (1 - owner) & 1;
    const uint32_t other = recordWord(x, opponent, kRecordOwnerWordB);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{v1, step::playerRecordOffset(opponent)}, {v0, other}});
    x.ret(other != 0 ? 1 : 0);
}

/* Builds the packed word `0x4E0000 | side bit << 31 | halfword` and looks up its index with `09F54BF0(side, halfword)`; a
 * negative index gives 0. Otherwise sends `09ED12E0(word, value, 0)` where the value is bit 5 of byte `+0x711` plus twice
 * bits 6..13 of halfword `+0x712` of the zone entry `index` in the side's record, and returns its result. */
void sendPacketForZoneEntry(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), second = x.arg(1);
    x.c->r[s0] = side;
    const uint32_t flagBits = (side << 31) & kPacketFlag;
    const uint32_t packet = flagBits | kPacketBase | (second & kPacketMask);
    leaveResidue(x, {{v1, flagBits | kPacketBase}, {v0, second & kPacketMask}});
    x.c->r[s1] = packet;
    const uint32_t index = callStep(x, fn::PacketIndexStep, return_site::AfterPacketIndex);
    if (static_cast<int32_t>(index) < 0) { x.ret(0); return; }
    const uint32_t entry = step::playerRecordAddress(x, side & 1) + kRecordZoneArrayOffset + index * 4;
    const uint32_t flag = (x.at<uint8_t>(entry + 1) >> 5) & 1;
    const uint32_t scaled = ((x.at<uint16_t>(entry + 2) >> 6) & 0xFF) << 1;
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a1, step::playerRecordOffset(side & 1)}, {v1, flag}, {v0, flag + scaled}, {a0, packet}, {a2, 0}});
    x.c->r[a1] = (flag + scaled) & kPacketMask;
    x.ret(callStep(x, fn::PacketSendStep, return_site::AfterPacketSend));
}

/* A field slot with a card id that passes the card class step `09F67960(card id)` and not `09F537D8(arg0, side, slot)`: 1;
 * otherwise 0. */
void classPairCheckForSlotCard(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    x.c->r[s2] = target;
    step::writeRecordProduct(x, side & 1);
    const uint32_t card = slotHalfword(x, side, slot, kRecordSlotsOffset) & kCardIdMask;
    leaveResidue(x, {{a0, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    x.c->r[a0] = card;
    if (callStep(x, fn::CardClassStep, return_site::AfterCardClassB) == 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheckB) == 0 ? 1 : 0);
}

/* Kind 0x12 or 0x13 whose owner is the opposite of selection word `09F77DA0` and for which `09F538AC(reference, selection,
 * extra)` is nonzero and `09F537D8(reference, selection, extra)` zero: 1; otherwise 0. */
void selectionPairCheck(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindPairB}});
    if (kind != kKindPairA && kind != kKindPairB) { x.ret(0); return; }
    const uint32_t selection = guestWord(x, kPlayerSelectionWord);
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{a1, selection}, {v1, owner}, {v0, 1 - owner}});
    if (selection != 1 - owner) { x.ret(0); return; }
    const uint32_t extra = guestWord(x, kPlayerSelectionExtra);
    leaveResidue(x, {{a2, extra}, {a0, referenceAddress}, {v0, next_callbacks::upperAddress(x, offsetOf(kPlayerSelectionExtra))}});
    if (callStep(x, fn::PendingCheckStep, return_site::AfterPendingCheckC) == 0) { x.ret(0); return; }
    x.c->r[v0] = next_callbacks::upperAddress(x, offsetOf(kPlayerSelectionExtra));
    x.c->r[a1] = guestWord(x, kPlayerSelectionWord);
    x.c->r[a2] = guestWord(x, kPlayerSelectionExtra);
    x.c->r[a0] = referenceAddress;
    x.ret(callStep(x, fn::PairCheckStep, return_site::AfterPairCheckC) == 0 ? 1 : 0);
}

/* Slot kind `09F67910(card id)`: 8 gives `09F49CD8(side, slot)` answering zero; 7 gives 1; 0 gives 1; any other 0. */
void slotKindAccepts(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    step::writeRecordProduct(x, side & 1);
    const uint32_t raw = slotHalfword(x, side, slot, kRecordSlotsOffset);
    leaveResidue(x, {{a0, step::playerRecordOffset(side & 1)}, {v1, step::playerRecordAddress(x, side & 1)}, {v0, raw}});
    x.c->r[a0] = raw & kCardIdMask;
    const uint32_t kind = callStep(x, fn::SlotKindStep, return_site::AfterSlotKind);
    x.c->r[v1] = kSlotKindA;
    if (kind == kSlotKindA) {
        x.c->r[a0] = side;
        x.c->r[a1] = slot;
        x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheck) == 0 ? 1 : 0);
        return;
    }
    x.c->r[v1] = kSlotKindB;
    if (kind == kSlotKindB) { x.ret(1); return; }
    x.ret(kind == 0 ? 1 : 0);
}

/* Mode field zero (byte `+3` bits 4..5): `09F4E3B0(owner)` zero gives 0; otherwise whether the owner's record word `+0x10` is
 * nonzero when the word `+0x18` is nonzero (0 when it is zero). With a nonzero mode field: whether `09F467F0(owner, kind
 * bits, halfword +0)` is nonzero. */
void ownerStateForMode(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t modeField = (x.at<uint8_t>(referenceAddress + kRefModeByteOffset) >> 4) & 3;
    x.c->r[v0] = modeField;
    if (modeField != 0) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{a2, x.at<uint16_t>(referenceAddress)}, {v0, ownerByte << 26}, {a0, ownerByte & 1}, {a1, (ownerByte >> 1) & 0x1F}});
        x.ret(callStep(x, fn::KindStateStep, return_site::AfterKindState) != 0 ? 1 : 0);
        return;
    }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}});
    if (callStep(x, fn::OwnerStateStep, return_site::AfterOwnerState) == 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t wordC = recordWord(x, owner, kRecordOwnerWordC);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {v1, step::playerRecordOffset(owner)}, {v0, wordC}});
    if (wordC == 0) { x.ret(0); return; }
    x.ret(recordWord(x, owner, kRecordOwnerWordA) != 0 ? 1 : 0);
}

// clang-format off
SwapReg rClassCode({"libduel_eng.ClassCodeForSlotCard09E7E29C","libduel_eng",offsetOf(0x09E7E29C),classCodeForSlotCard});
SwapReg rWithinScale({"libduel_eng.RecordWithinCountScale09E87498","libduel_eng",offsetOf(0x09E87498),recordWithinCountScale});
SwapReg rPairSlot({"libduel_eng.PairCheckForSlotCard09EC56F4","libduel_eng",offsetOf(0x09EC56F4),pairCheckForSlotCard});
SwapReg rTableWord({"libduel_eng.ForwardWhenTableAndWordSet09EE1BD8","libduel_eng",offsetOf(0x09EE1BD8),forwardWhenTableAndWordSet});
SwapReg rCountWord({"libduel_eng.CountWithinOwnerWord09ED4424","libduel_eng",offsetOf(0x09ED4424),countWithinOwnerWord});
SwapReg rZonePacket({"libduel_eng.SendPacketForZoneEntry09E9CE20","libduel_eng",offsetOf(0x09E9CE20),sendPacketForZoneEntry});
SwapReg rClassPair({"libduel_eng.ClassPairCheckForSlotCard09EC3670","libduel_eng",offsetOf(0x09EC3670),classPairCheckForSlotCard});
SwapReg rSelection({"libduel_eng.SelectionPairCheck09ED6710","libduel_eng",offsetOf(0x09ED6710),selectionPairCheck});
SwapReg rSlotKind({"libduel_eng.SlotKindAccepts09F49D70","libduel_eng",offsetOf(0x09F49D70),slotKindAccepts});
SwapReg rOwnerState({"libduel_eng.OwnerStateForMode09F0DC84","libduel_eng",offsetOf(0x09F0DC84),ownerStateForMode});
// clang-format on
} // namespace
