/* Ten EU duel steps over a field slot: six commands sent only while the reference's slot still holds the reference's
 * value and its +8 halfword is nonzero, plus four slot gates and an override-pair check.
 * See docs/tf1effects/LIVE_SLOT_COMMAND_STEPS.md.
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
constexpr uint32_t NotifyLiveSlot = offsetOf(0x09F2DCE4);
constexpr uint32_t CommandSlotA = offsetOf(0x09F30770);
constexpr uint32_t CommandSlotB = offsetOf(0x09F35AFC);
constexpr uint32_t CommandSlotWithKey = offsetOf(0x09F2CCB4);
constexpr uint32_t CommandSlotC = offsetOf(0x09F309A0);
constexpr uint32_t SlotQueryFirst = offsetOf(0x09F538AC);
constexpr uint32_t SlotQuerySecond = offsetOf(0x09F537D8);
constexpr uint32_t SlotQueryAlt = offsetOf(0x09F53358);
constexpr uint32_t CardClassStep = offsetOf(0x09F67960);
constexpr uint32_t SlotFollowStep = offsetOf(0x09F53E44);
constexpr uint32_t PairMatchStep = offsetOf(0x09F5A690);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterNotifyLiveSlot = 0x09EEA25C, AfterCommandA = 0x09EFE93C, AfterCommandB = 0x09EFF1F0;
constexpr uint32_t AfterCommandWithKey = 0x09F01958, AfterCommandC1 = 0x09F02924, AfterCommandC2 = 0x09F075D4;
constexpr uint32_t AfterFirstC = 0x09EBC1F8, AfterSecondC = 0x09EBC214;
constexpr uint32_t AfterFirstD = 0x09EBBF78, AfterSecondD = 0x09EBBF94;
constexpr uint32_t AfterClass = 0x09EC30DC, AfterFollow = 0x09EC30F4;
constexpr uint32_t AfterPairMatchA = 0x09ED6CBC, AfterPairMatchB = 0x09ED6D08;
} // namespace return_site

constexpr uint32_t kSlotLimit = 5, kCardIdMask = 0x1FFF, kRecordSlotsOffset = 0x30, kSlotStride = kFieldCardSlotStride;
constexpr uint32_t kNotifyFlag = 1, kModeNegative = 0xFFFFFFFF, kModeKeyed = 0x16CB, kKeyedArgument = 4, kPairMatched = 0xF;
constexpr uint32_t kPairMask = 0xFFFF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t slotOffset(uint32_t slot) { return slot * kSlotStride; }

/* Shared prologue of the six commands: the reference's slot must still hold the reference's nine-bit value and its
 * +8 halfword must be nonzero. Returns false (with the exit residue left) when the command is not sent. */
bool liveSlotArmed(SwapCtx &x, const PackedReference &ref, FieldSlotView &slot, uint32_t &halfword08) {
    slot = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{v0, slot.nineBitValue}, {v1, slot.lowBit}, {a0, ref.player()}, {a1, ref.slot()},
                     {a2, ref.nineBitValue()}, {a3, slot.recordProduct}, {t0, slotOffset(ref.slot())}});
    if (ref.nineBitValue() != slot.nineBitValue) { x.c->r[v0] = 0; return false; }
    halfword08 = slotHalfword08(x, slot);
    x.c->r[v0] = halfword08;
    return halfword08 != 0;
}

/* Notifies `09F2DCE4(reference, owner, slot, 0, 1)` for a live slot. Always returns 0. */
void notifyLiveSlot(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const FieldSlotView view = viewFieldSlot(x, ref.player(), ref.slot());
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{a1, ref.player()}, {a2, ref.slot()}, {a3, ref.nineBitValue()}, {t0, view.record + slotOffset(ref.slot())},
                     {t1, view.recordProduct}, {t2, slotOffset(ref.slot())}, {v1, view.lowBit}, {v0, view.nineBitValue}});
    if (ref.nineBitValue() != view.nineBitValue) { x.ret(0); return; }
    const uint16_t halfword08 = slotHalfword08(x, view);
    x.c->r[v0] = halfword08;
    if (halfword08 == 0) { x.ret(0); return; }
    leaveResidue(x, {{a3, 0}, {t0, kNotifyFlag}});
    step::callWithReturnSite(x, fn::NotifyLiveSlot, return_site::AfterNotifyLiveSlot);
    x.ret(0);
}

/* Sends a command `callee(owner, slot, argument)` for a live slot. Always returns 0. */
void sendLiveSlotCommand(SwapCtx &x, uint32_t callee, uint32_t returnSite, uint32_t argument, bool keyed) {
    CallbackFrame<0> frame(x);
    const PackedReference &ref = x.at<PackedReference>(x.arg(0));
    FieldSlotView slot;
    uint32_t halfword08;
    if (!liveSlotArmed(x, ref, slot, halfword08)) { x.ret(0); return; }
    x.c->r[a2] = keyed ? kModeKeyed : argument;
    if (keyed) { x.c->r[a3] = kKeyedArgument; x.c->r[t0] = 0; }
    step::callWithReturnSite(x, callee, returnSite);
    x.ret(0);
}
void liveSlotCommandA(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotA, return_site::AfterCommandA, 1, false); }
void liveSlotCommandB(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotB, return_site::AfterCommandB, 0, false); }
void liveSlotCommandKeyed(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotWithKey, return_site::AfterCommandWithKey, 0, true); }
void liveSlotCommandC1(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotC, return_site::AfterCommandC1, 1, false); }
void liveSlotCommandC2(SwapCtx &x) { sendLiveSlotCommand(x, fn::CommandSlotC, return_site::AfterCommandC2, kModeNegative, false); }

/* Slot below 5 with a nonzero card id: `09F538AC(arg0, side, slot)` nonzero gives whether `09F537D8(arg0, side, slot)`
 * is zero; otherwise 0. */
void slotFirstSetSecondClear(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[v0] = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[s2] = target;
    x.c->r[s1] = side;
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side & 1, slot);
    step::writeRecordProduct(x, side & 1);
    const uint32_t card = x.at<uint16_t>(view.slotAddress) & kCardIdMask;
    leaveResidue(x, {{a3, view.recordProduct}, {v1, view.record}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    if (step::callWithReturnSite(x, fn::SlotQueryFirst, return_site::AfterFirstC) == 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.ret(step::callWithReturnSite(x, fn::SlotQuerySecond, return_site::AfterSecondC) == 0 ? 1 : 0);
}

/* Slot below 5 with a nonzero card id: `09F53358(side, slot)` nonzero gives whether `09F537D8(arg0, side, slot)` is zero;
 * otherwise 0. */
void slotAltSetSecondClear(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s0] = slot;
    x.c->r[v0] = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[s2] = target;
    x.c->r[s1] = side;
    if (static_cast<int32_t>(slot) >= static_cast<int32_t>(kSlotLimit)) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side & 1, slot);
    step::writeRecordProduct(x, side & 1);
    const uint32_t card = x.at<uint16_t>(view.slotAddress) & kCardIdMask;
    leaveResidue(x, {{a0, view.recordProduct}, {v1, view.record}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    const uint32_t idHalf = x.at<uint16_t>(target);
    leaveResidue(x, {{a2, idHalf}, {a0, side}, {a1, slot}});
    if (step::callWithReturnSite(x, fn::SlotQueryAlt, return_site::AfterFirstD) == 0) { x.ret(0); return; }
    x.c->r[a0] = target;
    x.c->r[a1] = side;
    x.c->r[a2] = slot;
    x.ret(step::callWithReturnSite(x, fn::SlotQuerySecond, return_site::AfterSecondD) == 0 ? 1 : 0);
}

/* The reference's owner equal to `side` and slot below 5 with a nonzero card id: `09F67960(card id)` nonzero gives 1;
 * otherwise whether `09F53E44(side, slot)` is nonzero. */
void ownerSlotClassOrFollow(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), side = x.arg(1), slot = x.arg(2);
    const uint32_t owner = x.at<uint8_t>(referenceAddress + 2) & 1;
    x.c->r[v0] = owner;
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    if (owner != side) { x.ret(0); return; }
    const bool inRange = static_cast<int32_t>(slot) < static_cast<int32_t>(kSlotLimit);
    x.c->r[v0] = inRange;
    if (!inRange) { x.ret(0); return; }
    const FieldSlotView view = viewFieldSlot(x, side & 1, slot);
    step::writeRecordProduct(x, side & 1);
    const uint32_t card = x.at<uint16_t>(view.slotAddress) & kCardIdMask;
    leaveResidue(x, {{v1, view.record}, {a0, view.recordProduct}, {v0, card}});
    if (card == 0) { x.ret(0); return; }
    x.c->r[a0] = card;
    if (step::callWithReturnSite(x, fn::CardClassStep, return_site::AfterClass) != 0) { x.ret(1); return; }
    x.c->r[a0] = side;
    x.c->r[a1] = slot;
    x.ret(step::callWithReturnSite(x, fn::SlotFollowStep, return_site::AfterFollow) != 0 ? 1 : 0);
}

/* The reference's owner and slot field against the override pairs: (override player A, zone A) matching the
 * reference sends `09F5A690(player B, zone B)`; otherwise (player B, zone B) matching sends `09F5A690(player A, zone A)`.
 * Returns whether the low halfword of that answer is 0xF; 0 when neither pair matches. */
void overridePairComplete(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t byte = x.at<uint8_t>(referenceAddress + 2);
    const uint32_t owner = byte & 1;
    const uint32_t playerA = guestWord(x, kTargetOverridePlayerA);
    x.c->r[a2] = playerA;
    x.c->r[a1] = owner;
    x.c->r[v1] = byte;
    bool firstMatched = false;
    if (playerA == owner) {
        const uint32_t slotField = (byte << 26) >> 27;
        const uint32_t zoneA = guestWord(x, kTargetOverrideZoneA);
        leaveResidue(x, {{v1, slotField}, {v0, zoneA}});
        firstMatched = zoneA == slotField;
    }
    if (firstMatched) {
        const uint32_t playerB = guestWord(x, kTargetOverridePlayerB);
        leaveResidue(x, {{v0, next_callbacks::upperAddress(x, offsetOf(kTargetOverrideZoneB))}, {a0, playerB},
                         {a1, guestWord(x, kTargetOverrideZoneB)}});
        const uint32_t answer = step::callWithReturnSite(x, fn::PairMatchStep, return_site::AfterPairMatchA);
        x.ret(((answer & kPairMask) ^ kPairMatched) == 0 ? 1 : 0);
        return;
    }
    const uint32_t playerB = guestWord(x, kTargetOverridePlayerB);
    x.c->r[v0] = next_callbacks::upperAddress(x, offsetOf(kTargetOverridePlayerB));
    if (playerB != owner) { x.ret(0); return; }
    const uint32_t bytePair = x.at<uint8_t>(referenceAddress + 2);
    const uint32_t zoneB = guestWord(x, kTargetOverrideZoneB);
    const uint32_t slotField = (bytePair << 26) >> 27;
    leaveResidue(x, {{v1, bytePair}, {a0, zoneB}, {v0, slotField}});
    if (zoneB != slotField) { x.ret(0); return; }
    leaveResidue(x, {{v0, next_callbacks::upperAddress(x, offsetOf(kTargetOverrideZoneA))}, {a1, guestWord(x, kTargetOverrideZoneA)},
                     {a0, playerA}});
    const uint32_t answer = step::callWithReturnSite(x, fn::PairMatchStep, return_site::AfterPairMatchB);
    x.ret(((answer & kPairMask) ^ kPairMatched) == 0 ? 1 : 0);
}

// clang-format off
SwapReg rNotify({"libduel_eng.NotifyLiveSlot09EEA1B0","libduel_eng",offsetOf(0x09EEA1B0),notifyLiveSlot});
SwapReg rCommandA({"libduel_eng.LiveSlotCommandA09EFE890","libduel_eng",offsetOf(0x09EFE890),liveSlotCommandA});
SwapReg rCommandB({"libduel_eng.LiveSlotCommandB09EFF144","libduel_eng",offsetOf(0x09EFF144),liveSlotCommandB});
SwapReg rCommandKeyed({"libduel_eng.LiveSlotCommandKeyed09F018AC","libduel_eng",offsetOf(0x09F018AC),liveSlotCommandKeyed});
SwapReg rCommandC1({"libduel_eng.LiveSlotCommandC1On09F02878","libduel_eng",offsetOf(0x09F02878),liveSlotCommandC1});
SwapReg rCommandC2({"libduel_eng.LiveSlotCommandC2Off09F07528","libduel_eng",offsetOf(0x09F07528),liveSlotCommandC2});
SwapReg rFirstSet({"libduel_eng.SlotFirstSetSecondClear09EBC17C","libduel_eng",offsetOf(0x09EBC17C),slotFirstSetSecondClear});
SwapReg rAltSet({"libduel_eng.SlotAltSetSecondClear09EBBEF8","libduel_eng",offsetOf(0x09EBBEF8),slotAltSetSecondClear});
SwapReg rOwnerClass({"libduel_eng.OwnerSlotClassOrFollow09EC3054","libduel_eng",offsetOf(0x09EC3054),ownerSlotClassOrFollow});
SwapReg rPair({"libduel_eng.OverridePairComplete09ED6C70","libduel_eng",offsetOf(0x09ED6C70),overridePairComplete});
// clang-format on
} // namespace
