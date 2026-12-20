/* Ten small EU duel gates that look something up for a side, slot or card id and either answer directly or hand the
 * result to a follow-up step: special-mode dispatchers, per-key table lookups and packed-command senders.
 * See docs/tf1effects/REFERENCE_LOOKUP_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ModeCheckStep = offsetOf(0x09EE38D8);
constexpr uint32_t QueueStep = offsetOf(0x09F2A7EC);
constexpr uint32_t KeyLookupStep = offsetOf(0x09F0E8AC);
constexpr uint32_t ForwardStep = offsetOf(0x09ED5AB0);
constexpr uint32_t EffectiveCardStep = offsetOf(0x09F4ABF0);
constexpr uint32_t CardKindStep = offsetOf(0x09F67AE8);
constexpr uint32_t OwnerRatingStep = offsetOf(0x09F4F01C);
constexpr uint32_t FindIndexStep = offsetOf(0x09F4A7A0);
constexpr uint32_t PendingRatingStep = offsetOf(0x09EC763C);
constexpr uint32_t PairMatchStep = offsetOf(0x09ED2DF0);
constexpr uint32_t CardClassStepA = offsetOf(0x09F67AF0);
constexpr uint32_t CardClassStepB = offsetOf(0x09F67950);
constexpr uint32_t SendCommandStep = offsetOf(0x09F240B4);
constexpr uint32_t RangeStepA = offsetOf(0x09F67900);
constexpr uint32_t RangeStepB = offsetOf(0x09F679D8);
constexpr uint32_t ZoneCommandStep = offsetOf(0x09F2F8F4);
constexpr uint32_t PacketBuildStep = offsetOf(0x09EB5640);
constexpr uint32_t PacketSendStep = offsetOf(0x09F2CFDC);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterModeCheck = 0x09F09104, AfterQueue = 0x09F0912C, AfterKeyLookup = 0x09F114AC, AfterForward = 0x09F114CC;
constexpr uint32_t AfterEffectiveCard = 0x09F4AB84, AfterCardKind = 0x09F4AB8C, AfterOwnerRating = 0x09ED7F64, AfterFindIndexA = 0x09ED7F88;
constexpr uint32_t AfterPendingRating = 0x09EDB890, AfterPairMatch = 0x09EDB8B4, AfterClassA = 0x09F1DB48, AfterSendA = 0x09F1DB60;
constexpr uint32_t AfterClassB = 0x09F2064C, AfterSendB = 0x09F20664, AfterRangeA = 0x09E7E4B8, AfterRangeB = 0x09E7E4D0;
constexpr uint32_t AfterFindIndexB = 0x09ECF73C, AfterZoneCommand = 0x09ECF774, AfterPacketBuild = 0x09E9D0C0, AfterPacketSend = 0x09E9D0DC;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefKindShift = 6, kRefKindMask = 0x3F;
constexpr uint32_t kSpecialModeWord = 0x09F78788, kSpecialModeA = 0x7F, kSpecialModeB = 0x80;
constexpr uint32_t kSlotLimit = 5, kCardIdMask = 0x1FFF, kKindGate = 0x23, kModeField = 2;
constexpr uint32_t kRecordKeyTableOffset = 0x120, kRecordKeyTableStride = 4, kRecordZoneArrayOffset = 0x710, kRecordSlotWordOffset = 0x3C;
constexpr uint32_t kRangeLimit = 5, kSendKind = 0xB, kPacketCommand = 0x464E0000, kPacketFlag = 0x80000000, kPacketKind = 0xB, kPacketCode = 0x1A04;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }

/* Special-mode word 0x7F: queues `09F2A7EC(opponent, 2, 1)` and returns 0; word 0x80: returns 0x7F when `09EE38D8` is
 * nonzero, else 0; otherwise 0. */
void specialModeQueue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = guestWord(x, kSpecialModeWord);
    leaveResidue(x, {{v1, mode}, {v0, kSpecialModeA}});
    if (mode == kSpecialModeA) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{a2, 1}, {a1, 2}, {v0, ownerByte & 1}, {a0, 1 - (ownerByte & 1)}});
        callStep(x, fn::QueueStep, return_site::AfterQueue);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kSpecialModeB;
    if (mode != kSpecialModeB) { x.ret(0); return; }
    x.ret(callStep(x, fn::ModeCheckStep, return_site::AfterModeCheck) != 0 ? kSpecialModeA : 0);
}

/* Slot (third argument) below 5 (signed) and the key lookup for the first argument returning the second argument as a
 * byte: returns `09ED5AB0(first, second, slot)`; otherwise 0. */
void forwardWhenKeyLookupMatches(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    x.c->r[s1] = second;
    x.c->r[s2] = first;
    if (!inRange) { x.ret(0); return; }
    x.c->r[a1] = 0;
    const uint32_t looked = callStep(x, fn::KeyLookupStep, return_site::AfterKeyLookup) & 0xFF;
    x.c->r[v0] = looked;
    if (second != looked) { x.ret(0); return; }
    leaveResidue(x, {{a0, first}, {a1, second}, {a2, slot}});
    x.ret(callStep(x, fn::ForwardStep, return_site::AfterForward));
}

/* When the card kind step accepts the effective card id of (side, slot): the slot's word at `+0xC`; otherwise 0. */
void slotWordForKnownCard(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t card = callStep(x, fn::EffectiveCardStep, return_site::AfterEffectiveCard);
    x.c->r[a0] = card;
    const uint32_t known = callStep(x, fn::CardKindStep, return_site::AfterCardKind);
    if (known == 0) { x.ret(0); return; }
    const uint32_t record = step::playerRecordAddress(x, side);
    const uint32_t slotWord = x.at<uint32_t>(record + kFieldSlotsInRecord + slot * kFieldCardSlotStride + 0xC);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, record + kRecordSlotWordOffset}, {a0, step::playerRecordOffset(side)}});
    x.ret(slotWord);
}

/* A reference whose mode field (byte +3 bits 4..5) is 2 and whose owner rating step is not negative: whether the index
 * lookup of (owner, nine-bit value) is not negative. */
void indexFoundForModeTwo(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t field = (x.at<uint8_t>(referenceAddress + kRefModeByteOffset) >> 4) & 3;
    leaveResidue(x, {{v1, static_cast<uint32_t>(x.at<uint8_t>(referenceAddress + kRefModeByteOffset)) << 26 >> 30}, {v0, kModeField}});
    if (field != kModeField) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a0, ownerByte & 1}});
    const uint32_t rating = callStep(x, fn::OwnerRatingStep, return_site::AfterOwnerRating);
    if (static_cast<int32_t>(rating) < 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, static_cast<uint32_t>(ref.valueAndFlags) << 17}, {v1, ownerAgain}, {a0, ownerAgain & 1}, {a1, ref.nineBitValue()}});
    const uint32_t index = callStep(x, fn::FindIndexStep, return_site::AfterFindIndexA);
    x.c->r[v0] = static_cast<int32_t>(index) < 0;
    x.ret(static_cast<int32_t>(index) >= 0 ? 1 : 0);
}

/* True for kind 0x23; otherwise whether the pair match step accepts (owner, pending rating, nine-bit value). */
void pairMatchForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kKindGate}});
    if (kind == kKindGate) { x.ret(1); return; }
    const uint32_t rating = callStep(x, fn::PendingRatingStep, return_site::AfterPendingRating);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v1, ref.valueAndFlags}, {a0, ownerByte & 1}, {a1, rating}, {v0, static_cast<uint32_t>(ref.valueAndFlags) << 17},
                     {a2, ref.nineBitValue()}, {a3, 0}, {t0, 0}});
    x.ret(callStep(x, fn::PairMatchStep, return_site::AfterPairMatch) != 0 ? 1 : 0);
}

/* Looks up the card id in the side's key table entry `slot`; when the class step accepts it, sends command 0xB for (side,
 * slot) and returns its result; otherwise returns the class step's result. */
uint32_t sendWhenClassAccepted(SwapCtx &x, uint32_t classStep, uint32_t classReturn, uint32_t sendReturn) {
    const uint32_t side = x.arg(0), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t entry = x.at<uint16_t>(step::playerRecordAddress(x, side) + slot * kRecordKeyTableStride + kRecordKeyTableOffset);
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {a0, step::playerRecordOffset(side)}, {v0, entry}});
    x.c->r[a0] = entry & kCardIdMask;
    const uint32_t accepted = callStep(x, classStep, classReturn);
    if (accepted == 0) return accepted;
    leaveResidue(x, {{a0, side}, {a2, slot}, {a1, kSendKind}});
    return callStep(x, fn::SendCommandStep, sendReturn);
}

void sendWhenClassAcceptedA(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.ret(sendWhenClassAccepted(x, fn::CardClassStepA, return_site::AfterClassA, return_site::AfterSendA));
}

void sendWhenClassAcceptedB(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.ret(sendWhenClassAccepted(x, fn::CardClassStepB, return_site::AfterClassB, return_site::AfterSendB));
}

/* For the card id of (side, slot): 1 when the first range step gives 5 or more (signed); otherwise whether the second
 * range step is nonzero. */
void rangeOrSecondStep(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(1);
    const uint32_t slotAddress = step::playerRecordAddress(x, side) + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
    step::writeRecordProduct(x, side);
    const uint32_t rawWord = x.at<uint16_t>(slotAddress);
    const uint32_t cardBits = rawWord & kCardIdMask;
    x.c->r[s0] = cardBits;
    leaveResidue(x, {{v1, step::playerRecordAddress(x, side)}, {v0, rawWord}, {a0, step::playerRecordOffset(side)}});
    x.c->r[a0] = cardBits;
    const uint32_t range = callStep(x, fn::RangeStepA, return_site::AfterRangeA);
    const bool high = !(static_cast<int32_t>(range) < static_cast<int32_t>(kRangeLimit));
    x.c->r[v0] = high;
    if (high) { x.ret(1); return; }
    x.c->r[a0] = cardBits;
    x.ret(callStep(x, fn::RangeStepB, return_site::AfterRangeB) != 0 ? 1 : 0);
}

/* Looks up the index of (owner, nine-bit value), then passes the zone array entry at `+0x710 + 4 * index` of the owner's
 * record to the zone command step (owner, entry, 0). Always returns 1. */
void zoneCommandForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, static_cast<uint32_t>(ref.valueAndFlags) << 17}, {v1, ownerByte}, {a0, ownerByte & 1}, {a1, ref.nineBitValue()}});
    const uint32_t index = callStep(x, fn::FindIndexStep, return_site::AfterFindIndexB);
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t entry = step::playerRecordAddress(x, owner) + (index << 2) + kRecordZoneArrayOffset;
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {a1, entry}, {a2, 0}, {v0, entry - kRecordZoneArrayOffset}, {v1, step::playerRecordAddress(x, owner)}});
    callStep(x, fn::ZoneCommandStep, return_site::AfterZoneCommand);
    x.ret(1);
}

/* Builds the packed command word (`0x464E0000 | side bit << 31 | halfword`) and, when the build step accepts it, sends
 * `09F2CFDC(side, 0xB, 0x1A04, count)`; returns 1 when sent, otherwise 0. */
void sendPackedCommand(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), halfword = x.arg(1), count = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = count;
    const uint32_t command = ((side << 31) & kPacketFlag) | kPacketCommand | (halfword & 0xFFFF);
    leaveResidue(x, {{v1, ((side << 31) & kPacketFlag) | kPacketCommand}, {v0, halfword & 0xFFFF}, {a0, command}, {a1, count & 0xFFFF}, {a2, 0}});
    if (callStep(x, fn::PacketBuildStep, return_site::AfterPacketBuild) == 0) { x.ret(0); return; }
    leaveResidue(x, {{a0, side}, {a3, count}, {a1, kPacketKind}, {a2, kPacketCode}});
    callStep(x, fn::PacketSendStep, return_site::AfterPacketSend);
    x.ret(1);
}

// clang-format off
SwapReg rModeQueue({"libduel_eng.SpecialModeQueue09F090CC","libduel_eng",offsetOf(0x09F090CC),specialModeQueue});
SwapReg rKeyLookup({"libduel_eng.ForwardWhenKeyLookupMatches09F11474","libduel_eng",offsetOf(0x09F11474),forwardWhenKeyLookupMatches});
SwapReg rSlotWord({"libduel_eng.SlotWordForKnownCard09F4AB68","libduel_eng",offsetOf(0x09F4AB68),slotWordForKnownCard});
SwapReg rModeTwo({"libduel_eng.IndexFoundForModeTwo09ED7F2C","libduel_eng",offsetOf(0x09ED7F2C),indexFoundForModeTwo});
SwapReg rPairMatch({"libduel_eng.PairMatchForReference09EDB864","libduel_eng",offsetOf(0x09EDB864),pairMatchForReference});
SwapReg rSendA({"libduel_eng.SendWhenClassAcceptedA09F1DB00","libduel_eng",offsetOf(0x09F1DB00),sendWhenClassAcceptedA});
SwapReg rSendB({"libduel_eng.SendWhenClassAcceptedB09F20604","libduel_eng",offsetOf(0x09F20604),sendWhenClassAcceptedB});
SwapReg rRange({"libduel_eng.RangeOrSecondStep09E7E470","libduel_eng",offsetOf(0x09E7E470),rangeOrSecondStep});
SwapReg rZoneCommand({"libduel_eng.ZoneCommandForReference09ECF714","libduel_eng",offsetOf(0x09ECF714),zoneCommandForReference});
SwapReg rPacked({"libduel_eng.SendPackedCommand09E9D080","libduel_eng",offsetOf(0x09E9D080),sendPackedCommand});
// clang-format on
} // namespace
