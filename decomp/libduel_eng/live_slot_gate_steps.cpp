/* Ten EU duel steps over a packed reference's field slot: five commands sent only while the slot is live, a kind
 * check and a table forward over a live slot, an owner-command chain, a permission flag gate and an opponent word check.
 * See docs/tf1effects/LIVE_SLOT_GATE_STEPS.md.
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
constexpr uint32_t CommandSlotZero = offsetOf(0x09F360C8);
constexpr uint32_t CommandSlotPlain = offsetOf(0x09F35E08);
constexpr uint32_t CommandSlotKeyed = offsetOf(0x09F30A80);
constexpr uint32_t OwnerCommandStep = offsetOf(0x09F2BCEC);
constexpr uint32_t ChainStep = offsetOf(0x09EE54E4);
constexpr uint32_t CardCommandStep = offsetOf(0x09F2CCB4);
constexpr uint32_t DelayedCommandStep = offsetOf(0x09F28B88);
constexpr uint32_t KindFiveCommandStep = offsetOf(0x09F3592C);
constexpr uint32_t OtherKindStep = offsetOf(0x09EE56A0);
constexpr uint32_t TableForwardStep = offsetOf(0x09E7E988);
constexpr uint32_t TableFallbackStep = offsetOf(0x09F0FA40);
constexpr uint32_t OwnerCountStep = offsetOf(0x09ED2FA4);
constexpr uint32_t PermissionFlagsStep = offsetOf(0x09F43F00);
constexpr uint32_t CardClassStep = offsetOf(0x09F67950);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCommandZero = 0x09F5FD0C, AfterCommandPlain = 0x09F60DB0, AfterCommandKeyed = 0x09F617C8;
constexpr uint32_t AfterOwnerCommand = 0x09F034F4, AfterChain = 0x09F0356C, AfterCardCommand = 0x09EF1588;
constexpr uint32_t AfterDelayed = 0x09EF3EAC, AfterKindFive = 0x09F0A424, AfterOtherKind = 0x09F0A434;
constexpr uint32_t AfterTableForward = 0x09F10B68, AfterTableFallback = 0x09F10B78;
constexpr uint32_t AfterCountA = 0x09ED624C, AfterCountB = 0x09ED626C;
constexpr uint32_t AfterPermissionFlags = 0x09F43FD0, AfterCardClass = 0x09F4400C;
} // namespace return_site

constexpr uint32_t kRefIdOffset = 0, kRefOwnerByteOffset = 2, kRefFlagByteOffset = 4, kRefAmountOffset = 8;
constexpr uint32_t kFlagByteShift = 2, kKindFive = 5, kDelayArgument = 0x1F4, kCardCommandArgument = 4;
constexpr uint32_t kTurnModeTable = 0x09F77888, kTableForwardValue = 1, kMismatchAnswer = 0xFFFFFFFF;
constexpr uint32_t kChainCardId = 0x175E, kChainCardOffset = 0xF8, kChainWordOffset = 0x100, kCardIdMask = 0x1FFF;
constexpr uint32_t kRecordWordSix = 0xC, kRecordWordSeven = 0x10, kRankLimit = 6, kRankCeiling = 3, kRankBase = 5;
constexpr uint32_t kFlagFirst = 1, kFlagSecond = 2, kFlagThird = 4, kFlagFourth = 8, kIndexedHalfwords = 0x1F6C;

uint32_t slotOffset(uint32_t slot) { return slot * kFieldCardSlotStride; }
uint32_t ownerByteOf(SwapCtx &x, uint32_t ref) { return x.at<uint8_t>(ref + kRefOwnerByteOffset); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }

/* Shared prologue of the commands: the reference's slot must still hold the reference's nine-bit value; the
 * slot's `+8` halfword is read afterwards where the original does. */
FieldSlotView liveSlotView(SwapCtx &x, const PackedReference &ref) {
    const FieldSlotView view = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    return view;
}

/* Live slot with a nonzero `+8` halfword: `callee(owner, slot, a2, a3)`. Always returns 0. */
void sendLiveSlotCommand(SwapCtx &x, uint32_t callee, uint32_t returnSite, uint32_t commandA2, uint32_t commandA3) {
    CallbackFrame<0> frame(x);
    const PackedReference &ref = x.at<PackedReference>(x.arg(0));
    const FieldSlotView view = liveSlotView(x, ref);
    leaveResidue(x, {{v0, view.nineBitValue}, {v1, view.lowBit}, {a0, ref.player()}, {a1, ref.slot()},
                     {a2, ref.nineBitValue()}, {a3, view.recordProduct}, {t0, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != view.nineBitValue) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint16_t halfword08 = slotHalfword08(x, view);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    leaveResidue(x, {{a2, commandA2}, {a3, commandA3}});
    callStep(x, callee, returnSite);
    x.ret(0);
}
void liveSlotCommandZero(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotZero, return_site::AfterCommandZero, 0, 0); }
void liveSlotCommandKeyed(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotKeyed, return_site::AfterCommandKeyed, 1, 0x1A90); }

/* Live slot with a nonzero `+8` halfword: `09F35E08(reference, owner, slot, nine-bit value)`. Always returns 0. */
void liveSlotCommandPlain(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView view = liveSlotView(x, ref);
    leaveResidue(x, {{a1, ref.player()}, {a2, ref.slot()}, {a3, ref.nineBitValue()}, {t0, view.record + slotOffset(ref.slot())},
                     {t1, view.recordProduct}, {t2, slotOffset(ref.slot())}, {v1, view.lowBit}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint16_t halfword08 = slotHalfword08(x, view);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.c->r[v0] = 0; x.ret(0); return; }
    callStep(x, fn::CommandSlotPlain, return_site::AfterCommandPlain);
    x.ret(0);
}

/* Live slot with a nonzero `+8` halfword: `09F2CCB4(owner, slot, card id, 4, 1)`. Always returns 0. */
void liveSlotCardCommand(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView view = liveSlotView(x, ref);
    leaveResidue(x, {{v0, referenceAddress}, {a0, ref.player()}, {a1, ref.slot()}, {a2, view.lowBit}, {a3, ref.nineBitValue()},
                     {v1, view.nineBitValue}, {t0, view.recordProduct}, {t1, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != view.nineBitValue) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint16_t halfword08 = slotHalfword08(x, view);
    x.c->r[v1] = halfword08;
    if (halfword08 == 0) { x.c->r[v0] = 0; x.ret(0); return; }
    leaveResidue(x, {{a2, ref.cardId}, {a3, kCardCommandArgument}, {t0, 1}});
    callStep(x, fn::CardCommandStep, return_site::AfterCardCommand);
    x.ret(0);
}

/* Live slot whose reference carries no flag (byte `+4` bit 2) and a nonzero amount (`+8`): `09F28B88(reference, other
 * owner, 500)`. Always returns 0. */
void delayedCommandForLiveSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t flagByte = x.at<uint8_t>(referenceAddress + kRefFlagByteOffset);
    const uint32_t flagBit = (flagByte << 29) >> 31;
    x.c->r[v0] = flagBit;
    if (flagBit != 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t byte = ownerByteOf(x, referenceAddress);
    x.c->r[a2] = byte;
    const FieldSlotView view = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{a1, view.lowBit}, {a3, view.record + slotOffset(ref.slot())}, {a2, ref.nineBitValue()}, {v0, ref.player()},
                     {v1, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    const uint32_t amount = x.at<uint16_t>(referenceAddress + kRefAmountOffset);
    x.c->r[v1] = amount;
    if (amount == 0) { x.ret(0); return; }
    leaveResidue(x, {{v1, 1}, {a1, 1 - ref.player()}, {a2, kDelayArgument}});
    callStep(x, fn::DelayedCommandStep, return_site::AfterDelayed);
    x.ret(0);
}

/* Kind 5 and a live slot: `09F3592C(owner, slot, 0, 0)` and 0; kind 5 with a stale slot: 0. Any other kind returns
 * `09EE56A0()` unchanged. */
void kindFiveLiveSlotCommand(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t kind = ref.kind();
    x.c->r[v1] = kind;
    x.c->r[v0] = kKindFive;
    if (kind != kKindFive) { x.ret(callStep(x, fn::OtherKindStep, return_site::AfterOtherKind)); return; }
    const FieldSlotView view = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{a0, ref.player()}, {a1, ref.slot()}, {a2, ref.nineBitValue()}, {a3, view.recordProduct},
                     {v1, view.lowBit}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    leaveResidue(x, {{a2, 0}, {a3, 0}});
    callStep(x, fn::KindFiveCommandStep, return_site::AfterKindFive);
    x.ret(0);
}

/* A stale slot answers -1. A live slot forwards `09E7E988(reference, ..., card id)` when the owner's table entry
 * (`+0x88`) is 1, otherwise `09F0FA40(reference)`; the callee's answer is returned. */
void liveSlotTableForward(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView view = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{a3, ref.nineBitValue()}, {a2, view.lowBit}, {v1, view.nineBitValue}, {v0, ref.player()},
                     {t0, view.record + slotOffset(ref.slot())}});
    if (ref.nineBitValue() != view.nineBitValue) { x.c->r[v0] = kMismatchAnswer; x.ret(kMismatchAnswer); return; }
    const uint32_t entry = x.at<uint32_t>(x.addr(offsetOf(kTurnModeTable)) + ref.player() * 4);
    leaveResidue(x, {{v0, kTableForwardValue}, {v1, entry}});
    if (entry == kTableForwardValue) {
        x.c->r[a2] = ref.cardId;
        x.ret(callStep(x, fn::TableForwardStep, return_site::AfterTableForward));
        return;
    }
    x.ret(callStep(x, fn::TableFallbackStep, return_site::AfterTableFallback));
}

/* Sends `09F2BCEC(owner, card id, 1, 0)` first. Then, unless the flag bit (byte `+4` bit 2) is set, the owner record's
 * halfword `+0x100` is nonzero and its halfword `+0xF8` holds card `0x175E`, answers `09EE54E4(reference, second)`;
 * otherwise 0. */
void chainAfterOwnerCommand(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    const uint32_t byte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, byte}, {a1, x.at<uint16_t>(referenceAddress + kRefIdOffset)}, {a2, 1}, {a0, byte & 1}, {a3, 0}});
    callStep(x, fn::OwnerCommandStep, return_site::AfterOwnerCommand);
    const uint32_t flagByte = x.at<uint8_t>(referenceAddress + kRefFlagByteOffset);
    const uint32_t flagBit = (flagByte << 29) >> 31;
    x.c->r[v0] = flagBit;
    if (flagBit != 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    step::writeRecordProduct(x, owner);
    const uint32_t record = step::playerRecordAddress(x, owner);
    const uint32_t word = x.at<uint16_t>(record + kChainWordOffset);
    leaveResidue(x, {{a0, owner}, {v1, step::playerRecordOffset(owner)}, {v0, word}});
    if (word == 0) { x.ret(0); return; }
    const uint32_t card = x.at<uint16_t>(record + kChainCardOffset) & kCardIdMask;
    leaveResidue(x, {{v0, kChainCardId}, {v1, card}});
    if (card != kChainCardId) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::ChainStep, return_site::AfterChain));
}

/* Rank gate for the opponent of the reference's owner: the opponent's record word `+0xC` below 6 gives 0; counts
 * `09ED2FA4(reference, owner)` of 3 or more give 0; otherwise 1 when the owner's record word `+0x10` is at least
 * `5 - count(reference, owner)`, else 0. */
void opponentRankWithinBudget(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t byte = ownerByteOf(x, referenceAddress);
    const uint32_t opponent = (1 - (byte & 1)) & 1;
    step::writeRecordProduct(x, opponent);
    const uint32_t word = x.at<uint32_t>(step::playerRecordAddress(x, opponent) + kRecordWordSix);
    x.c->r[v1] = step::playerRecordOffset(opponent);
    x.c->r[v0] = word;
    x.c->r[a1] = byte & 1;
    x.c->r[at] = word < kRankLimit;
    x.c->r[s0] = referenceAddress;
    if (word < kRankLimit) { x.c->r[v0] = 0; x.ret(0); return; }
    const uint32_t first = callStep(x, fn::OwnerCountStep, return_site::AfterCountA);
    x.c->r[at] = static_cast<int32_t>(first) < static_cast<int32_t>(kRankCeiling);
    if (static_cast<int32_t>(first) >= static_cast<int32_t>(kRankCeiling)) { x.ret(0); return; }
    x.c->r[v0] = ownerByteOf(x, referenceAddress);
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = x.c->r[v0] & 1;
    const uint32_t count = callStep(x, fn::OwnerCountStep, return_site::AfterCountB);
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    step::writeRecordProduct(x, owner);
    const uint32_t budget = kRankBase - count;
    const uint32_t spent = x.at<uint32_t>(step::playerRecordAddress(x, owner) + kRecordWordSeven);
    leaveResidue(x, {{a0, budget}, {v1, step::playerRecordOffset(owner)}});
    x.ret(spent < budget ? 0 : 1);
}

/* Permission flags from `09F43F00(index)`: bit 0 refuses; bit 1 refuses when `09F67950(card id of the table entry at
 * 4 * index)` is nonzero; bit 2 refuses an even index; bit 3 refuses an odd index; otherwise 1. */
void permissionFlagsGate(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t index = x.arg(0);
    x.c->r[s1] = index;
    const uint32_t flags = callStep(x, fn::PermissionFlagsStep, return_site::AfterPermissionFlags);
    x.c->r[s0] = flags;
    x.c->r[v0] = flags & kFlagFirst;
    if ((flags & kFlagFirst) != 0) { x.ret(0); return; }
    x.c->r[v0] = flags & kFlagSecond;
    if ((flags & kFlagSecond) != 0) {
        const uint32_t cardHalf = x.at<uint16_t>(x.addr(offsetOf(kDuelPlayerRecords)) + index * 4 + kIndexedHalfwords);
        x.c->r[v1] = index << 2;
        x.c->r[v0] = cardHalf;
        x.c->r[a0] = cardHalf & kCardIdMask;
        if (callStep(x, fn::CardClassStep, return_site::AfterCardClass) != 0) { x.ret(0); return; }
    }
    x.c->r[v0] = flags & kFlagThird;
    if ((flags & kFlagThird) != 0) {
        x.c->r[v0] = index & 1;
        if ((index & 1) == 0) { x.ret(0); return; }
    }
    x.c->r[v0] = flags & kFlagFourth;
    if ((flags & kFlagFourth) != 0) {
        x.c->r[v1] = index & 1;
        x.c->r[v0] = 1;
        x.ret((index & 1) == 1 ? 0 : 1);
        return;
    }
    x.ret(1);
}

// clang-format off
SwapReg rZero({"libduel_eng.LiveSlotCommandZero09F5FC60","libduel_eng",offsetOf(0x09F5FC60),liveSlotCommandZero});
SwapReg rPlain({"libduel_eng.LiveSlotCommandPlain09F60D04","libduel_eng",offsetOf(0x09F60D04),liveSlotCommandPlain});
SwapReg rKeyed({"libduel_eng.LiveSlotCommandKeyed09F6171C","libduel_eng",offsetOf(0x09F6171C),liveSlotCommandKeyed});
SwapReg rChain({"libduel_eng.ChainAfterOwnerCommand09F034C4","libduel_eng",offsetOf(0x09F034C4),chainAfterOwnerCommand});
SwapReg rCard({"libduel_eng.LiveSlotCardCommand09EF14D8","libduel_eng",offsetOf(0x09EF14D8),liveSlotCardCommand});
SwapReg rDelayed({"libduel_eng.DelayedCommandForLiveSlot09EF3DFC","libduel_eng",offsetOf(0x09EF3DFC),delayedCommandForLiveSlot});
SwapReg rKindFive({"libduel_eng.KindFiveLiveSlotCommand09F0A380","libduel_eng",offsetOf(0x09F0A380),kindFiveLiveSlotCommand});
SwapReg rForward({"libduel_eng.LiveSlotTableForward09F10AC4","libduel_eng",offsetOf(0x09F10AC4),liveSlotTableForward});
SwapReg rRank({"libduel_eng.OpponentRankWithinBudget09ED61F4","libduel_eng",offsetOf(0x09ED61F4),opponentRankWithinBudget});
SwapReg rFlags({"libduel_eng.PermissionFlagsGate09F43FB8","libduel_eng",offsetOf(0x09F43FB8),permissionFlagsGate});
// clang-format on
} // namespace
