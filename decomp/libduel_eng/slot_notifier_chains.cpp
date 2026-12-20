/* Ten EU duel routines that look up a slot value or a flag and then notify, forward or loop over native calls: two
 * slot-lookup notifiers, a reference-based lookup with a delayed forward, a lookup-and-retry, a counted retry loop, a
 * mode-flag cleanup, a state dispatch, a slot refresh from the player record, a three-stage reference test and a
 * pending-state toggle. See docs/tf1effects/SLOT_NOTIFIER_CHAINS.md.
 *
 * Each routine reads like its behaviour; scratch-register residue is kept next to the call that leaves it. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ReadSlotA = offsetOf(0x09F46898), ReadSlotB = offsetOf(0x09F4694C), NotifySlotA = offsetOf(0x09F2CEC8);
constexpr uint32_t NotifySlotB = offsetOf(0x09F2CFDC), PostNotify = offsetOf(0x09EB5640), ApplyReference = offsetOf(0x09F3592C);
constexpr uint32_t ForwardValue = offsetOf(0x09F28B88), OwnerReady = offsetOf(0x09F4F01C), ReferenceCheck = offsetOf(0x09EB4918);
constexpr uint32_t ForwardReference = offsetOf(0x09F0FB30), LookupFlag = offsetOf(0x09F4C704), ClearSlotValue = offsetOf(0x09F28A10);
constexpr uint32_t RepeatNotify = offsetOf(0x09F28AE8), RemoveKindCode = offsetOf(0x09F447E4), FlushPending = offsetOf(0x09F44DC8);
constexpr uint32_t ApplyState = offsetOf(0x09E998C4), SelectState = offsetOf(0x09EB481C), StoreState = offsetOf(0x09F358C0);
constexpr uint32_t SlotKnown = offsetOf(0x09F467F0), ClearSlot = offsetOf(0x09F28A68), SetSlotValue = offsetOf(0x09F28AB0);
constexpr uint32_t OwnerPresent = offsetOf(0x09F43D74), FieldTest = offsetOf(0x09F4E708), ReferenceAllowed = offsetOf(0x09F24428);
constexpr uint32_t NotifyKind = offsetOf(0x09F62D88), QueryKind = offsetOf(0x09F62DD0);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterReadA = 0x09EAA950, AfterNotifyA = 0x09EAA970, AfterPostA = 0x09EAA994;
constexpr uint32_t AfterReadB = 0x09EAA9CC, AfterNotifyB = 0x09EAA9EC, AfterPostB = 0x09EAAA10;
constexpr uint32_t AfterReadRef = 0x09F02270, AfterApplyRef = 0x09F02290, AfterForwardValue = 0x09F022A8;
constexpr uint32_t AfterOwnerReady = 0x09F14A6C, AfterReferenceCheck = 0x09F14A88, AfterForwardReference = 0x09F14A9C;
constexpr uint32_t AfterLookup = 0x09F25AA4, AfterClear = 0x09F25ABC, AfterRepeat = 0x09F25ACC;
constexpr uint32_t AfterRemoveFirst = 0x09F3A5FC, AfterRemoveSecond = 0x09F3A614, AfterFlush = 0x09F3A630;
constexpr uint32_t AfterApplyState = 0x09EF711C, AfterSelectState = 0x09EF7134, AfterStoreState = 0x09EF7140;
constexpr uint32_t AfterSlotKnown = 0x09EA8C78, AfterClearSlot = 0x09EA8C8C, AfterSetSlot = 0x09EA8CC4;
constexpr uint32_t AfterOwnerPresent = 0x09EDF35C, AfterFieldTest = 0x09EDF380, AfterAllowed = 0x09EDF3A0;
constexpr uint32_t AfterNotifyFirst = 0x09F416A8, AfterQueryKind = 0x09F416B8, AfterNotifyAgain = 0x09F416D4;
} // namespace return_site

constexpr uint32_t kSlotKind = 0xB, kCodeA = 0x140C, kCodeB = 0x1A02, kNotifyHigh = 0x04500000, kPlayerBit = 0x80000000;
constexpr uint32_t kRetryLimit = 0xBB8, kProbeCode = 0x132C, kRepeatCode = 0x1F4;
constexpr uint32_t kDuelModeFlagsOffset = 0x110444, kKindCode = 0x19B8, kEffectEnableBit = 1;
constexpr uint32_t kFirstCardWord = 0x10E602, kSecondCardWord = 0x10F5AE;
constexpr uint32_t kPendingPosted = 0x10D8CC, kPendingNotifyKind = 0x24;
constexpr uint32_t kStateWord = 0x10CF88, kStateSelect = 0x7F, kStateApply = 0x80, kStateHalfword = 0x111D1C, kStateStoreOffset = 8;
constexpr uint32_t kSlotCode = 0x143D, kPlayerRecords = 0x10E4EC, kPlayerRecordStride = 0xFAC, kRefreshBias = 5, kRefreshDivisor = 10;
constexpr uint32_t kPendingKindWord = 0x10D0C2, kPendingSavedWord = 0x110450, kPendingToggle = 0x10D8D0, kQueryKind = 6;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t upper(SwapCtx &x, uint32_t offset) { return next_callbacks::upperAddress(x, offset); }

/* The tail both slot notifiers share: the packed `player << 31 | 0x04500000 | code` word for `09EB5640`. */
void postNotify(SwapCtx &x, uint32_t player, uint32_t code, uint32_t slotValue, uint32_t returnSite) {
    x.c->r[v1] = (player << 31) & kPlayerBit;
    x.c->r[v0] = kNotifyHigh | code;
    x.c->r[a2] = slotValue;
    x.c->r[a0] = x.c->r[v1] | x.c->r[v0];
    x.c->r[a1] = 0;
    callStep(x, fn::PostNotify, returnSite);
}

/* 09EAA930(player): 1 when `09F46898(player, 0xB, 0x140C)` is negative; otherwise `09F2CEC8(player, 0xB, 0x140C, 0)`,
 * the post-notify with that value, and 0. */
void notifyIfSlotKnownA(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[s1] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kCodeA;
    x.c->r[s0] = callStep(x, fn::ReadSlotA, return_site::AfterReadA);
    if (static_cast<int32_t>(x.c->r[s0]) < 0) { x.ret(1); return; }
    x.c->r[a0] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kCodeA;
    x.c->r[a3] = 0;
    callStep(x, fn::NotifySlotA, return_site::AfterNotifyA);
    postNotify(x, player, kCodeA, x.c->r[s0], return_site::AfterPostA);
    x.ret(0);
}

/* 09EAA9AC(player): the same with `09F4694C` / `09F2CFDC(player, 0xB, 0x1A02, value)` and code 0x1A02. */
void notifyIfSlotKnownB(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[s1] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kCodeB;
    x.c->r[s0] = callStep(x, fn::ReadSlotB, return_site::AfterReadB);
    if (static_cast<int32_t>(x.c->r[s0]) < 0) { x.ret(1); return; }
    x.c->r[a0] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kCodeB;
    x.c->r[a3] = x.c->r[s0];
    callStep(x, fn::NotifySlotB, return_site::AfterNotifyB);
    postNotify(x, player, kCodeB, x.c->r[s0], return_site::AfterPostB);
    x.ret(0);
}

/* 09F02244(reference): `09F46898(owner, field, card id)`, `09F3592C(owner, field, 0, 0)` and, when the first result
 * is not negative, `09F28B88(reference, result, 3000)`; returns 0. */
void applyReferenceSlot(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    uint32_t byte2 = x.at<uint8_t>(reference + 2);
    x.c->r[v0] = byte2;
    x.c->r[a2] = x.at<uint16_t>(reference);
    x.c->r[s1] = reference;
    x.c->r[a0] = byte2 & 1u;
    x.c->r[v0] = byte2 << 26;
    x.c->r[a1] = x.c->r[v0] >> 27;
    x.c->r[s0] = callStep(x, fn::ReadSlotA, return_site::AfterReadRef);
    byte2 = x.at<uint8_t>(reference + 2);
    x.c->r[v0] = byte2;
    x.c->r[a2] = 0;
    x.c->r[a3] = 0;
    x.c->r[a0] = byte2 & 1u;
    x.c->r[v0] = byte2 << 26;
    x.c->r[a1] = x.c->r[v0] >> 27;
    callStep(x, fn::ApplyReference, return_site::AfterApplyRef);
    if (static_cast<int32_t>(x.c->r[s0]) >= 0) {
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s0];
        x.c->r[a2] = kRetryLimit;
        callStep(x, fn::ForwardValue, return_site::AfterForwardValue);
    }
    x.ret(0);
}

/* 09F14A48(reference, a1): -1 when `09F4F01C(owner)` is -1 or `09EB4918(reference)` is zero; otherwise
 * `09F0FB30(reference, a1)`. */
void forwardUnlessOwnerUnready(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s1] = reference;
    x.c->r[s0] = x.arg(1);
    x.c->r[a0] = x.c->r[v0] & 1u;
    const uint32_t ready = callStep(x, fn::OwnerReady, return_site::AfterOwnerReady);
    x.c->r[v1] = 0xFFFFFFFFu;
    if (ready == 0xFFFFFFFFu) { x.ret(0xFFFFFFFFu); return; }
    x.c->r[a0] = x.c->r[s1];
    if (callStep(x, fn::ReferenceCheck, return_site::AfterReferenceCheck) == 0) { x.ret(0xFFFFFFFFu); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardReference, return_site::AfterForwardReference));
}

/* 09F25A84(a0): with `count` = `09F4C704(0x132C)`; when positive, `09F28A10(-1, 0x132C)` and then `09F28AE8(a0, 0x1F4)`
 * `count` times. The result is whatever the last call left. */
void repeatNotifyByLookup(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    x.c->r[a0] = kProbeCode;
    x.c->r[s0] = callStep(x, fn::LookupFlag, return_site::AfterLookup);
    if (static_cast<int32_t>(x.c->r[s0]) <= 0) return;
    x.c->r[a0] = 0xFFFFFFFFu;
    x.c->r[a1] = kProbeCode;
    callStep(x, fn::ClearSlotValue, return_site::AfterClear);
    x.c->r[s1] = 0;
    x.c->r[v1] = static_cast<int32_t>(x.c->r[s1]) < static_cast<int32_t>(x.c->r[s0]);
    while (x.c->r[v1] != 0) {
        x.c->r[a0] = x.c->r[s2];
        x.c->r[a1] = kRepeatCode;
        callStep(x, fn::RepeatNotify, return_site::AfterRepeat);
        ++x.c->r[s1];
        x.c->r[v1] = static_cast<int32_t>(x.c->r[s1]) < static_cast<int32_t>(x.c->r[s0]);
    }
}

/* 09F3A5C8(): when bit 0 of the duel mode flags (`110444`) is set, calls `09F447E4(word, 0x19B8, 1, 1)` for the two
 * card words at `10E602` and `10F5AE`; then always clears the bit, calls `09F44DC8(old flags)` and clears the posted
 * word. */
void clearEffectEnableBit(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[v0] = x.at<uint32_t>(x.addr(kDuelModeFlagsOffset));
    x.c->r[v0] &= kEffectEnableBit;
    if (x.c->r[v0] != 0) {
        x.c->r[v0] = upper(x, kFirstCardWord);
        x.c->r[a0] = x.at<uint16_t>(x.addr(kFirstCardWord));
        x.c->r[a2] = 1;
        x.c->r[a1] = kKindCode;
        x.c->r[a3] = x.c->r[a2];
        callStep(x, fn::RemoveKindCode, return_site::AfterRemoveFirst);
        x.c->r[v0] = upper(x, kSecondCardWord);
        x.c->r[a0] = x.at<uint16_t>(x.addr(kSecondCardWord));
        x.c->r[a2] = 1;
        x.c->r[a1] = kKindCode;
        x.c->r[a3] = x.c->r[a2];
        callStep(x, fn::RemoveKindCode, return_site::AfterRemoveSecond);
    }
    x.c->r[v0] = upper(x, kDuelModeFlagsOffset);
    x.c->r[a0] = x.at<uint32_t>(x.addr(kDuelModeFlagsOffset));
    x.c->r[v1] = 0xFFFFFFFEu;
    x.c->r[v0] = upper(x, kDuelModeFlagsOffset);
    x.c->r[v1] = x.c->r[a0] & x.c->r[v1];
    x.at<uint32_t>(x.addr(kDuelModeFlagsOffset)) = x.c->r[v1];
    callStep(x, fn::FlushPending, return_site::AfterFlush);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

/* 09EF70D8(reference): by the state word at `10CF88`: 0x7F stores the halfword `111D1C` at reference + 8, calls
 * `09EB481C()` and `09F358C0(reference, result)` and returns 0; 0x80 calls `09E998C4(owner, field)` and returns 0x7F;
 * anything else returns 0. */
void dispatchOnState(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v1] = x.at<uint32_t>(x.addr(kStateWord));
    x.c->r[v0] = kStateSelect;
    x.c->r[s0] = reference;
    if (x.c->r[v1] == kStateSelect) {
        x.c->r[v0] = x.at<uint16_t>(x.addr(kStateHalfword));
        x.at<uint16_t>(reference + kStateStoreOffset) = static_cast<uint16_t>(x.c->r[v0]);
        const uint32_t state = callStep(x, fn::SelectState, return_site::AfterSelectState);
        x.c->r[a0] = x.c->r[s0];
        x.c->r[a1] = state;
        callStep(x, fn::StoreState, return_site::AfterStoreState);
        x.ret(0);
        return;
    }
    x.c->r[v0] = kStateApply;
    if (x.c->r[v1] != kStateApply) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[v0] = x.c->r[v0] << 26;
    x.c->r[a1] = x.c->r[v0] >> 27;
    callStep(x, fn::ApplyState, return_site::AfterApplyState);
    x.ret(kStateSelect);
}

/* 09EA8C5C(player): when `09F467F0(player, 0xB, 0x143D)` is nonzero, `09F28A68(player, 0x143D)` and
 * `09F28AB0(player, (word of the player's record + 5) / 10)`; returns 1 either way. */
void refreshSlotFromRecord(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[s0] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kSlotCode;
    if (callStep(x, fn::SlotKnown, return_site::AfterSlotKnown) == 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = kSlotCode;
    callStep(x, fn::ClearSlot, return_site::AfterClearSlot);
    x.c->r[v1] = x.c->r[s0] & 1u;
    x.c->r[v0] = kPlayerRecordStride;
    const uint64_t product = static_cast<uint64_t>(x.c->r[v1]) * x.c->r[v0];
    x.c->hi = static_cast<uint32_t>(product >> 32);
    x.c->lo = static_cast<uint32_t>(product);
    x.c->r[v1] = upper(x, kPlayerRecords);
    x.c->r[a1] = x.c->lo;
    x.c->r[v1] = x.addr(kPlayerRecords) + x.c->r[a1];
    x.c->r[v1] = x.at<uint32_t>(x.c->r[v1]);
    x.c->r[v0] = kRefreshDivisor;
    x.c->r[v1] += kRefreshBias;
    x.c->lo = static_cast<uint32_t>(static_cast<int32_t>(x.c->r[v1]) / static_cast<int32_t>(kRefreshDivisor));
    x.c->hi = static_cast<uint32_t>(static_cast<int32_t>(x.c->r[v1]) % static_cast<int32_t>(kRefreshDivisor));
    x.c->r[a1] = x.c->lo;
    x.c->r[a0] = x.c->r[s0];
    callStep(x, fn::SetSlotValue, return_site::AfterSetSlot);
    x.ret(1);
}

/* 09EDF340(reference): 0 unless `09F43D74(owner)`, `09F4E708(owner, owner, field)` and `09F24428(owner, card id, 0)` are
 * all nonzero; then 2. */
void referenceThreeStage(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s0] = reference;
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (callStep(x, fn::OwnerPresent, return_site::AfterOwnerPresent) == 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[v0] = x.c->r[v0] << 26;
    x.c->r[a2] = x.c->r[v0] >> 27;
    x.c->r[a1] = x.c->r[a0];
    if (callStep(x, fn::FieldTest, return_site::AfterFieldTest) == 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a2] = 0;
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.ret(callStep(x, fn::ReferenceAllowed, return_site::AfterAllowed) != 0 ? 2 : 0);
}

/* 09F41668(): saves the pending kind halfword (`10D0C2`) to `110450`; when the toggle word at `10D8D0` is zero, sets it
 * to 1 and notifies `09F62D88(6)`; otherwise, when `09F62DD0(6)` is zero, notifies `09F62D88(0x24)` and clears the posted
 * word. The result is whatever the last call left. */
void togglePendingState(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[v0] = upper(x, kPendingKindWord);
    x.c->r[a1] = x.at<uint16_t>(x.addr(kPendingKindWord));
    x.c->r[v1] = upper(x, kPendingSavedWord);
    x.c->r[v0] = x.at<uint32_t>(x.addr(kPendingToggle));
    x.at<uint32_t>(x.addr(kPendingSavedWord)) = x.c->r[a1];
    if (x.c->r[v0] == 0) {
        x.c->r[v1] = x.c->r[v0] + 1;
        x.c->r[v0] = upper(x, kPendingToggle);
        x.at<uint32_t>(x.addr(kPendingToggle)) = x.c->r[v1];
        x.c->r[a0] = kQueryKind;
        x.c->r[a2] = 0;
        x.c->r[a3] = 0;
        callStep(x, fn::NotifyKind, return_site::AfterNotifyFirst);
        return;
    }
    x.c->r[a0] = kQueryKind;
    if (callStep(x, fn::QueryKind, return_site::AfterQueryKind) != 0) return;
    x.c->r[a0] = kPendingNotifyKind;
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    x.c->r[a3] = 0;
    callStep(x, fn::NotifyKind, return_site::AfterNotifyAgain);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

// clang-format off
SwapReg rSlotA({"libduel_eng.NotifyIfSlotKnownA09EAA930","libduel_eng",offsetOf(0x09EAA930),notifyIfSlotKnownA});
SwapReg rSlotB({"libduel_eng.NotifyIfSlotKnownB09EAA9AC","libduel_eng",offsetOf(0x09EAA9AC),notifyIfSlotKnownB});
SwapReg rApplyRef({"libduel_eng.ApplyReferenceSlot09F02244","libduel_eng",offsetOf(0x09F02244),applyReferenceSlot});
SwapReg rUnready({"libduel_eng.ForwardUnlessOwnerUnready09F14A48","libduel_eng",offsetOf(0x09F14A48),forwardUnlessOwnerUnready});
SwapReg rRepeat({"libduel_eng.RepeatNotifyByLookup09F25A84","libduel_eng",offsetOf(0x09F25A84),repeatNotifyByLookup});
SwapReg rEnable({"libduel_eng.ClearEffectEnableBit09F3A5C8","libduel_eng",offsetOf(0x09F3A5C8),clearEffectEnableBit});
SwapReg rState({"libduel_eng.DispatchOnState09EF70D8","libduel_eng",offsetOf(0x09EF70D8),dispatchOnState});
SwapReg rRefresh({"libduel_eng.RefreshSlotFromRecord09EA8C5C","libduel_eng",offsetOf(0x09EA8C5C),refreshSlotFromRecord});
SwapReg rThree({"libduel_eng.ReferenceThreeStage09EDF340","libduel_eng",offsetOf(0x09EDF340),referenceThreeStage});
SwapReg rToggle({"libduel_eng.TogglePendingState09F41668","libduel_eng",offsetOf(0x09F41668),togglePendingState});
// clang-format on
} // namespace
