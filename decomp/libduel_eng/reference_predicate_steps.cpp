/* Ten EU predicates and small steps over packed references, field slots and special-mode words.
 * See docs/tf1effects/REFERENCE_PREDICATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ModeStep = offsetOf(0x09F0FB30);
constexpr uint32_t QueueStep = offsetOf(0x09F2A3FC);
constexpr uint32_t CountStep = offsetOf(0x09F4DB54);
constexpr uint32_t SlotCheckStep = offsetOf(0x09F537D8);
constexpr uint32_t CardCheckStep = offsetOf(0x09F67950);
constexpr uint32_t OwnerCheckStep = offsetOf(0x09F44114);
constexpr uint32_t CardListStep = offsetOf(0x09F679C0);
constexpr uint32_t ConfirmStep = offsetOf(0x09F538AC);
constexpr uint32_t OwnerFollowStep = offsetOf(0x09ED2FA4);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterModeStep = 0x09F13850, AfterQueueStep = 0x09EF8B0C, AfterCountStep = 0x09F4DBC8;
constexpr uint32_t AfterSlotCheck = 0x09EC3184, AfterCardCheck = 0x09EDDCBC, AfterOwnerCheck = 0x09EE1F54;
constexpr uint32_t AfterCardList = 0x09E6D49C, AfterConfirm = 0x09EBD240, AfterOtherCount = 0x09ED72CC;
constexpr uint32_t AfterOwnerFollow = 0x09ED8F70;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefPackedBytes = 0x14;
constexpr uint32_t kModeFieldShift = 4, kModeFieldMask = 3, kModeFieldValue = 1, kKindFive = 5;
constexpr uint32_t kCardIdA = 0x1694, kCardIdB = 0x1503;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialCountWord = 0x09F7878C;
constexpr uint32_t kSpecialModeA = 0x7F, kSpecialModeB = 0x80, kReturnKeep = 0x7F;
constexpr uint32_t kRecordWord10Offset = 0x10, kRecordWord14Offset = 0x14, kRecordWordCOffset = 0xC;
constexpr uint32_t kCardIdMask = 0x1FFF;
constexpr uint32_t kSlotLimit = 5;
constexpr uint32_t kKindTwentyTwo = 0x16, kKindFlagBit = 6, kPackedKindShift = 3, kPackedKindMask = 0xF, kPackedKindMatch = 0xE;
constexpr uint32_t kValueKeyMask = 0x1FF, kValueTableOffset = 0x1F6C, kValueTableStride = 4;
constexpr uint32_t kPhaseWord = kDuelPhase, kOtherCountCard = 0x178B;
constexpr uint32_t kListedCardIds[] = {0x19BD, 0x152E, 0x1476, 0x13E8, 0x1370, 0x133D, 0x1286};

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }
const FieldCardSlot &slotOf(SwapCtx &x, uint32_t player, uint32_t slot) {
    return x.at<FieldCardSlot>(step::playerRecordAddress(x, player) + kFieldSlotsInRecord + slot * kFieldCardSlotStride);
}

/* True unless a reference of the first mode asks about card 0x1694 or 0x1503, in which case the mode step answers. */
void modeStepForCards(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t mode = (x.at<uint8_t>(referenceAddress + kRefModeByteOffset) >> kModeFieldShift) & kModeFieldMask;
    leaveResidue(x, {{v1, mode}, {v0, 1}});
    if (mode == kModeFieldValue) {
        leaveResidue(x, {{a2, ref.kind()}, {v1, kKindFive}});
        if (ref.kind() == kKindFive) { x.ret(1); return; }
    }
    leaveResidue(x, {{v1, ref.cardId}});
    if (ref.cardId == kCardIdA || ref.cardId == kCardIdB) {
        x.c->r[v0] = ref.cardId == kCardIdA ? kCardIdA : kCardIdB;
        x.ret(callStep(x, fn::ModeStep, return_site::AfterModeStep));
        return;
    }
    x.c->r[v0] = 1;
    x.ret(1);
}

/* Counts down the special-count word while the special-mode word is 0x7F, or 0x80 (which first loads the count from the
 * reference's word at +0x14); queues a step for the reference's owner each time. Returns 0x7F when it ran, otherwise 0. */
void countdownSpecialMode(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    uint32_t &count = x.at<uint32_t>(x.moved(kSpecialCountWord, kModuleBase));
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode != kSpecialModeA) {
        x.c->r[v0] = kSpecialModeB;
        if (mode != kSpecialModeB) { x.ret(0); return; }
        const uint32_t loaded = x.at<uint32_t>(referenceAddress + kRefPackedBytes);
        leaveResidue(x, {{v1, loaded}, {v0, next_callbacks::upperAddress(x, offsetOf(kSpecialCountWord))}});
        count = loaded;
    }
    const uint32_t current = count;
    x.c->r[v0] = current;
    if (current == 0) { x.ret(0); return; }
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}, {a1, 1}});
    callStep(x, fn::QueueStep, return_site::AfterQueueStep);
    const uint32_t reduced = count - 1;
    leaveResidue(x, {{a0, reduced}, {v1, next_callbacks::upperAddress(x, offsetOf(kSpecialCountWord))}});
    count = reduced;
    x.ret(kReturnKeep);
}

/* The count step's result, plus one for each override entry that targets `arg0` and holds a card, while overrides are enabled. */
void countWithOverrideEntries(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[s0] = player;
    uint32_t total = callStep(x, fn::CountStep, return_site::AfterCountStep);
    const uint32_t enabled = guestWord(x, kTargetOverrideEnabled) & 1;
    leaveResidue(x, {{v1, enabled}});
    if (enabled == 0) { x.ret(total); return; }
    const uint32_t playerA = guestWord(x, kTargetOverridePlayerA);
    leaveResidue(x, {{v1, playerA}});
    if (player == playerA) {
        const uint32_t cardA = x.at<uint16_t>(x.moved(kTargetOverrideCardA, kModuleBase)) & kCardIdMask;
        x.c->r[v1] = cardA;
        if (cardA != 0) ++total;
    }
    const uint32_t playerB = guestWord(x, kTargetOverridePlayerB);
    x.c->r[v1] = playerB;
    if (player == playerB) {
        const uint32_t cardB = x.at<uint16_t>(x.moved(kTargetOverrideCardB, kModuleBase)) & kCardIdMask;
        x.c->r[v1] = cardB;
        if (cardB != 0) ++total;
    }
    x.ret(total);
}

/* For (reference, side, slot): the side must be the reference's owner, the slot below 5 and occupied; then true when the slot check fails. */
void slotCheckFails(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{v0, owner}});
    if (owner != side) { x.ret(0); return; }
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const uint32_t product = step::playerRecordOffset(side);
    const uint32_t cardBits = slotOf(x, side, slot).cardIdAndFlags & kCardIdMask;
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {a3, product}, {v0, cardBits}});
    if (cardBits == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::SlotCheckStep, return_site::AfterSlotCheck) == 0);
}

/* For a kind-0x16 reference whose flag (bit 6 of byte +0x15) is set and whose packed kind (+0x16) is 0xE: whether the card
 * check accepts the card id found through the reference's value key. */
void referencedCardAccepted(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v1, ref.kind()}, {v0, kKindTwentyTwo}});
    if (ref.kind() != kKindTwentyTwo) { x.ret(0); return; }
    const uint32_t packed = referenceAddress + kRefPackedBytes;
    const uint32_t flag = (x.at<uint8_t>(packed + 1) >> kKindFlagBit) & 1;
    leaveResidue(x, {{v0, flag}, {a1, packed}});
    if (flag == 0) { x.ret(0); return; }
    const uint32_t packedKind = (x.at<uint8_t>(packed + 2) >> kPackedKindShift) & kPackedKindMask;
    leaveResidue(x, {{v1, packedKind}, {v0, kPackedKindMatch}});
    if (packedKind != kPackedKindMatch) { x.ret(0); return; }
    const uint32_t key = x.at<uint16_t>(packed) & kValueKeyMask;
    const uint32_t tableAddress = x.moved(kDuelPlayerRecords, kModuleBase) + key * kValueTableStride + kValueTableOffset;
    const uint32_t cardBits = x.at<uint16_t>(tableAddress) & kCardIdMask;
    leaveResidue(x, {{v1, key * kValueTableStride}, {v0, x.at<uint16_t>(tableAddress)}, {a0, cardBits}});
    x.ret(callStep(x, fn::CardCheckStep, return_site::AfterCardCheck) != 0);
}

/* A reference of kind 5 is accepted when the owner check passes and the owner's record word at +0x14 is nonzero; other kinds always are. */
void kindFiveOwnerAccepted(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    leaveResidue(x, {{v1, ref.kind()}, {v0, kKindFive}});
    if (ref.kind() != kKindFive) { x.ret(1); return; }
    x.c->r[s0] = referenceAddress;
    const uint32_t owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{v0, x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset)}, {a0, owner}, {a1, owner}});
    if (callStep(x, fn::OwnerCheckStep, return_site::AfterOwnerCheck) == 0) { x.ret(0); return; }
    const uint32_t ownerAfter = referenceOwner(x, referenceAddress);
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, ownerAfter) + kRecordWord14Offset);
    step::writeRecordProduct(x, ownerAfter);
    leaveResidue(x, {{a0, ownerAfter}, {v1, step::playerRecordOffset(ownerAfter)}, {v0, word}});
    x.ret(word != 0 ? 1 : 0);
}

/* True when the card-list step accepts the card id, or the id is one of seven listed ids. */
void cardIdListedOrAccepted(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t cardId = x.arg(0);
    x.c->r[s0] = cardId;
    if (callStep(x, fn::CardListStep, return_site::AfterCardList) != 0) { x.ret(1); return; }
    for (const uint32_t id : kListedCardIds) {
        x.c->r[v0] = id;
        if (cardId == id) { x.ret(1); return; }
    }
    x.ret(0);
}

/* For (reference, side, slot below 5): the slot must have no +8 halfword and a +6 halfword; then true when the confirm step accepts. */
void slotConfirmed(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t side = x.arg(1), slot = x.arg(2);
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const FieldCardSlot &slotData = slotOf(x, side, slot);
    const uint32_t product = step::playerRecordOffset(side);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a3, slot * kFieldCardSlotStride}, {v1, product}, {v0, slotData.unknown08}});
    if (slotData.unknown08 != 0) { x.ret(0); return; }
    x.c->r[v0] = slotData.unknown06;
    if (slotData.unknown06 == 0) { x.ret(0); return; }
    x.ret(callStep(x, fn::ConfirmStep, return_site::AfterConfirm) != 0);
}

/* When the side opposite the reference's marked side has a record word at +0x10, true unless the phase is running and card
 * 0x178B is active on the owner's opponent. */
void sideAllowsWhenNoOtherCard(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t flagBit = (x.at<uint8_t>(referenceAddress + kRefModeByteOffset) >> 6) & 1;
    const uint32_t owner = ownerByte & 1;
    const uint32_t side = (owner ^ flagBit) & 1;
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, side) + kRecordWord10Offset);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{a1, ownerByte}, {a0, owner}, {v1, step::playerRecordOffset(side)}, {v0, word}});
    if (word == 0) { x.ret(0); return; }
    const uint32_t phase = guestWord(x, kPhaseWord);
    x.c->r[v0] = phase;
    if (phase == 0) { x.ret(1); return; }
    leaveResidue(x, {{a0, 1 - owner}, {a1, kOtherCountCard}, {a2, 0xFFFFFFFFu}, {v0, 1}});
    x.ret(callStep(x, duel_eng::fn::CountOtherActiveFieldCardsWithId, return_site::AfterOtherCount) == 0 ? 1 : 0);
}

/* True when both players have their record words (+0x10 for the owner, +0xC for the opponent) and the follow step returns a positive value. */
void ownerFollowPositive(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    const uint32_t ownerWord = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWord10Offset);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a1, owner}, {a2, kPlayerRecordStride}, {v1, step::playerRecordOffset(owner)}, {v0, ownerWord}});
    if (ownerWord == 0) { x.ret(0); return; }
    const uint32_t other = (owner ^ 1) & 1;
    const uint32_t otherWord = x.at<uint32_t>(step::playerRecordAddress(x, other) + kRecordWordCOffset);
    step::writeRecordProduct(x, other);
    leaveResidue(x, {{v1, step::playerRecordOffset(other)}, {v0, otherWord}});
    if (otherWord == 0) { x.ret(0); return; }
    x.ret(static_cast<int32_t>(callStep(x, fn::OwnerFollowStep, return_site::AfterOwnerFollow)) > 0 ? 1 : 0);
}

// clang-format off
SwapReg rMode({"libduel_eng.ModeStepForCards09F137E4","libduel_eng",offsetOf(0x09F137E4),modeStepForCards});
SwapReg rCountdown({"libduel_eng.CountdownSpecialMode09EF8AB4","libduel_eng",offsetOf(0x09EF8AB4),countdownSpecialMode});
SwapReg rOverrides({"libduel_eng.CountWithOverrideEntries09F4DBB4","libduel_eng",offsetOf(0x09F4DBB4),countWithOverrideEntries});
SwapReg rSlotFails({"libduel_eng.SlotCheckFails09EC310C","libduel_eng",offsetOf(0x09EC310C),slotCheckFails});
SwapReg rCardAccepted({"libduel_eng.ReferencedCardAccepted09EDDC40","libduel_eng",offsetOf(0x09EDDC40),referencedCardAccepted});
SwapReg rKindFive({"libduel_eng.KindFiveOwnerAccepted09EE1F20","libduel_eng",offsetOf(0x09EE1F20),kindFiveOwnerAccepted});
SwapReg rListed({"libduel_eng.CardIdListedOrAccepted09E6D488","libduel_eng",offsetOf(0x09E6D488),cardIdListedOrAccepted});
SwapReg rConfirmed({"libduel_eng.SlotConfirmed09EBD1C0","libduel_eng",offsetOf(0x09EBD1C0),slotConfirmed});
SwapReg rSide({"libduel_eng.SideAllowsWhenNoOtherCard09ED725C","libduel_eng",offsetOf(0x09ED725C),sideAllowsWhenNoOtherCard});
SwapReg rFollow({"libduel_eng.OwnerFollowPositive09ED8F00","libduel_eng",offsetOf(0x09ED8F00),ownerFollowPositive});
// clang-format on
} // namespace
