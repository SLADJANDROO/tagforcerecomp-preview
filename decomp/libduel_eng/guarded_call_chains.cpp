/* Ten EU duel routines that guard a final native call (or a result) behind one or two earlier calls: flag and count
 * checks on a packed reference, a score threshold, a mode-bit dispatch and a conditional notify.
 * See docs/tf1effects/GUARDED_CALL_CHAINS.md.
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
constexpr uint32_t LookupFlag = offsetOf(0x09F4C704), PlayerCheck = offsetOf(0x09F43AB4), SlotCheck = offsetOf(0x09F465C0);
constexpr uint32_t OwnerBlocked = offsetOf(0x09F4EE6C), ReferenceBlocked = offsetOf(0x09F4D2B0), ForwardReference = offsetOf(0x09ED30B8);
constexpr uint32_t BaseValue = offsetOf(0x09F5A284), ReferenceAllowed = offsetOf(0x09F24428), LimitReached = offsetOf(0x09E7E6E8);
constexpr uint32_t ZoneUsable = offsetOf(0x09F4E3B0), ZoneScore = offsetOf(0x09F55818), ZoneFlagTest = offsetOf(0x09F54DD8), ZoneCodeTest = offsetOf(0x09F4D3B4);
constexpr uint32_t PrepareNotify = offsetOf(0x09EB5640), Notify = offsetOf(0x09F2CEC8);
constexpr uint32_t ModeLookup = offsetOf(0x09F678F0), ModeNine = offsetOf(0x09E92F68), ModeOther = offsetOf(0x09E91FE8);
constexpr uint32_t OwnerReady = offsetOf(0x09F4F01C), ReferenceCode = offsetOf(0x09F0FB94);
constexpr uint32_t NotifySlot = offsetOf(0x09F2BCEC), ApplyReference = offsetOf(0x09EC7CA0), ForwardLast = offsetOf(0x09ECE2C8);
constexpr uint32_t OwnerCheck = offsetOf(0x09F43D74), OwnerLevel = offsetOf(0x09F4E3B0);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterFlag = 0x09ED9738, AfterPlayer = 0x09ED9750, AfterSlot = 0x09ED9774;
constexpr uint32_t AfterOwnerBlocked = 0x09EE20B0, AfterReferenceBlocked = 0x09EE20CC, AfterForward = 0x09EE20E4;
constexpr uint32_t AfterBase = 0x09E7E8F0, AfterAllowed = 0x09E7E904, AfterLimit = 0x09E7E918;
constexpr uint32_t AfterUsableA = 0x09E8EBEC, AfterScoreA = 0x09E8EC00, AfterFlagTest = 0x09E8EC18;
constexpr uint32_t AfterUsableB = 0x09E8ECEC, AfterScoreB = 0x09E8ED00, AfterCodeTest = 0x09E8ED1C;
constexpr uint32_t AfterSlotCheck = 0x09EA80A4, AfterPrepare = 0x09EA80D0, AfterNotify = 0x09EA80E4;
constexpr uint32_t AfterModeLookup = 0x09E940D0, AfterModeNine = 0x09E940E4, AfterModeOther = 0x09E940F4;
constexpr uint32_t AfterReady = 0x09EE0EDC, AfterCode = 0x09EE0EF4, AfterAllowedRef = 0x09EE0F08;
constexpr uint32_t AfterNotifySlot = 0x09ECB874, AfterApply = 0x09ECB880, AfterLast = 0x09ECB88C;
constexpr uint32_t AfterOwnerCheck = 0x09ED9DC4, AfterOwnerLevel = 0x09ED9DDC, AfterAllowedLast = 0x09ED9E00;
} // namespace return_site

constexpr uint32_t kFlagCode = 0x135D, kSlotCode = 0x152A, kSlotCodeNotify = 0x13F5, kSlotKind = 0xB;
constexpr uint32_t kScoreFloor = 5, kFlagTestCode = 0x197F, kCodeTestCode = 0x1AA3, kCodeTestMode = 3;
constexpr uint32_t kFixedScore = 0x64, kScoreCardCode = 0x1A98;
constexpr uint32_t kNotifyHigh = 0x0A500000, kNotifyPlayerBit = 0x80000000;
constexpr uint32_t kModeFlagsByte = 0x10D0BA, kModeValueWord = 0x10D0A4, kModeNine = 9;
constexpr uint32_t kNotifyGate = 0x10CF94, kNotifyCode = 0x16B8, kLevelFloor = 2, kReadyOpponent = 2;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }

/* 09ED9720(reference): 0 when the flag `09F4C704(0x135D)` is set or `09F43AB4(owner)` is zero; otherwise whether
 * `09F465C0(owner, byte at +2 >> 1 & 0x1F, 0x152A)` is zero. */
void allowedUnlessFlagged(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[s0] = reference;
    x.c->r[a0] = kFlagCode;
    if (callStep(x, fn::LookupFlag, return_site::AfterFlag) != 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (callStep(x, fn::PlayerCheck, return_site::AfterPlayer) == 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a2] = kSlotCode;
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[v0] = x.c->r[v0] << 26;
    x.c->r[a1] = x.c->r[v0] >> 27;
    x.ret(callStep(x, fn::SlotCheck, return_site::AfterSlot) == 0 ? 1 : 0);
}

/* 09EE208C(reference, a1): 0 when `09F4EE6C(owner)` or `09F4D2B0(owner, card id)` is nonzero; otherwise
 * `09ED30B8(reference, a1)`. */
void forwardUnlessBlocked(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s1] = reference;
    x.c->r[s0] = x.arg(1);
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (callStep(x, fn::OwnerBlocked, return_site::AfterOwnerBlocked) != 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (callStep(x, fn::ReferenceBlocked, return_site::AfterReferenceBlocked) != 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardReference, return_site::AfterForward));
}

/* 09E7E8D0(a0, a1): the value `09F5A284()` returns, unless `09F24428(a0, 0x1A98, value)` is zero (then 0), or
 * `09E7E6E8(a0, a1)` is nonzero (then 0x64). */
void scoreOrFixed(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    x.c->r[s1] = x.arg(1);
    x.c->r[s0] = callStep(x, fn::BaseValue, return_site::AfterBase);
    x.c->r[a0] = x.c->r[s2];
    x.c->r[a1] = kScoreCardCode;
    x.c->r[a2] = x.c->r[s0];
    if (callStep(x, fn::ReferenceAllowed, return_site::AfterAllowed) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s2];
    x.c->r[a1] = x.c->r[s1];
    if (callStep(x, fn::LimitReached, return_site::AfterLimit) != 0) x.c->r[s0] = kFixedScore;
    x.ret(x.c->r[s0]);
}

/* 09E8EBD0(a0, a1): 1 when `09F4E3B0(a0, a1)` is nonzero, `09F55818(a0, a1)` is at least 5 (signed) and
 * `09F54DD8(a0, 0x197F)` is nonzero; otherwise 0. */
void zoneScoredWithFlag(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s0] = x.arg(1);
    x.c->r[s1] = x.arg(0);
    if (callStep(x, fn::ZoneUsable, return_site::AfterUsableA) == 0) { x.ret(0); return; }
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[s1];
    const uint32_t score = callStep(x, fn::ZoneScore, return_site::AfterScoreA);
    x.c->r[v0] = static_cast<int32_t>(score) < static_cast<int32_t>(kScoreFloor);
    if (x.c->r[v0] != 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = kFlagTestCode;
    x.ret(callStep(x, fn::ZoneFlagTest, return_site::AfterFlagTest) != 0 ? 1 : 0);
}

/* 09E8ECD0(a0, a1): 1 when `09F4E3B0(a0, a1)` is nonzero, `09F55818(a0, a1)` is at least 5 (signed) and
 * `09F4D3B4(a0, 0x1AA3, 3)` is positive (signed); otherwise 0. */
void zoneScoredWithCode(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s0] = x.arg(1);
    x.c->r[s1] = x.arg(0);
    if (callStep(x, fn::ZoneUsable, return_site::AfterUsableB) == 0) { x.ret(0); return; }
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[s1];
    const uint32_t score = callStep(x, fn::ZoneScore, return_site::AfterScoreB);
    x.c->r[v0] = static_cast<int32_t>(score) < static_cast<int32_t>(kScoreFloor);
    if (x.c->r[v0] != 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = kCodeTestCode;
    x.c->r[a2] = kCodeTestMode;
    x.ret(static_cast<int32_t>(callStep(x, fn::ZoneCodeTest, return_site::AfterCodeTest)) > 0 ? 1 : 0);
}

/* 09EA8088(player): 1 when `09F465C0(player, 0xB, 0x13F5)` is zero; otherwise `09EB5640(player << 31 | 0x0A5013F5, 0, 0)`
 * then `09F2CEC8(player, 0xB, 0x13F5, 0)` and 0. */
void notifySlotUnlessChecked(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t player = x.arg(0);
    x.c->r[s0] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kSlotCodeNotify;
    if (callStep(x, fn::SlotCheck, return_site::AfterSlotCheck) == 0) { x.ret(1); return; }
    x.c->r[v1] = (player << 31) & kNotifyPlayerBit;
    x.c->r[v0] = kNotifyHigh | kSlotCodeNotify;
    x.c->r[a0] = x.c->r[v1] | x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callStep(x, fn::PrepareNotify, return_site::AfterPrepare);
    x.c->r[a0] = player;
    x.c->r[a1] = kSlotKind;
    x.c->r[a2] = kSlotCodeNotify;
    x.c->r[a3] = 0;
    callStep(x, fn::Notify, return_site::AfterNotify);
    x.ret(0);
}

/* 09E94098(): 1 when bit 1 of the byte at `10D0BA` is set; otherwise `09F678F0(nineteen-bit field of the word at
 * `10D0A4`)` selects `09E92F68()` (result 9) or `09E91FE8()`. */
void dispatchOnModeValue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[v0] = (static_cast<uint32_t>(x.at<uint8_t>(x.addr(kModeFlagsByte))) << 30) >> 31;
    if (x.c->r[v0] != 0) { x.ret(1); return; }
    x.c->r[v0] = x.at<uint32_t>(x.addr(kModeValueWord)) << 9;
    x.c->r[a0] = x.c->r[v0] >> 17;
    const uint32_t mode = callStep(x, fn::ModeLookup, return_site::AfterModeLookup);
    x.c->r[v1] = kModeNine;
    if (mode == kModeNine) x.ret(callStep(x, fn::ModeNine, return_site::AfterModeNine));
    else x.ret(callStep(x, fn::ModeOther, return_site::AfterModeOther));
}

/* 09EE0EC0(reference): 0 when `09F4F01C(owner)` is negative or `09F24428(owner, card id, 09F0FB94(reference))` is
 * zero; otherwise 2. */
void referenceReadyResult(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s0] = reference;
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (static_cast<int32_t>(callStep(x, fn::OwnerReady, return_site::AfterReady)) < 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s0];
    const uint32_t code = callStep(x, fn::ReferenceCode, return_site::AfterCode);
    x.c->r[v1] = x.at<uint8_t>(reference + 2);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a2] = code;
    x.c->r[a0] = x.c->r[v1] & 1u;
    x.ret(callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedRef) != 0 ? kReadyOpponent : 0);
}

/* 09ECB830(reference, a1): unless the word at `10CF94` is nonzero, notifies `09F2BCEC(owner, 0x16B8, 1, nine-bit
 * field of the halfword at +4)` and `09EC7CA0(reference, a1)`; then returns `09ECE2C8(reference, a1)`. */
void notifyThenForward(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint32_t>(x.addr(kNotifyGate));
    x.c->r[s1] = reference;
    x.c->r[s0] = x.arg(1);
    if (x.c->r[v0] == 0) {
        x.c->r[v0] = x.at<uint8_t>(reference + 2);
        x.c->r[a1] = kNotifyCode;
        x.c->r[a2] = 1;
        x.c->r[a0] = x.c->r[v0] & 1u;
        x.c->r[v0] = x.at<uint16_t>(reference + 4);
        x.c->r[v0] = x.c->r[v0] << 17;
        x.c->r[a3] = x.c->r[v0] >> 23;
        callStep(x, fn::NotifySlot, return_site::AfterNotifySlot);
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s0];
        callStep(x, fn::ApplyReference, return_site::AfterApply);
    }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardLast, return_site::AfterLast));
}

/* 09ED9DA8(reference): whether `09F43D74(owner)` is nonzero, `09F4E3B0(owner)` is at least 2 (signed) and
 * `09F24428(owner, card id, 0)` is at least 2 (signed). */
void ownerLevelAllowed(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[s0] = reference;
    x.c->r[a0] = x.c->r[v0] & 1u;
    if (callStep(x, fn::OwnerCheck, return_site::AfterOwnerCheck) == 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a0] = x.c->r[v0] & 1u;
    const uint32_t level = callStep(x, fn::OwnerLevel, return_site::AfterOwnerLevel);
    x.c->r[at] = static_cast<int32_t>(level) < static_cast<int32_t>(kLevelFloor);
    if (x.c->r[at] != 0) { x.ret(0); return; }
    x.c->r[v0] = x.at<uint8_t>(reference + 2);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a2] = 0;
    x.c->r[a0] = x.c->r[v0] & 1u;
    const uint32_t result = callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedLast);
    x.ret(static_cast<int32_t>(result) >= static_cast<int32_t>(kLevelFloor) ? 1 : 0);
}

// clang-format off
SwapReg rAllowed({"libduel_eng.AllowedUnlessFlagged09ED9720","libduel_eng",offsetOf(0x09ED9720),allowedUnlessFlagged});
SwapReg rUnlessBlocked({"libduel_eng.ForwardUnlessBlocked09EE208C","libduel_eng",offsetOf(0x09EE208C),forwardUnlessBlocked});
SwapReg rScore({"libduel_eng.ScoreOrFixed09E7E8D0","libduel_eng",offsetOf(0x09E7E8D0),scoreOrFixed});
SwapReg rZoneFlag({"libduel_eng.ZoneScoredWithFlag09E8EBD0","libduel_eng",offsetOf(0x09E8EBD0),zoneScoredWithFlag});
SwapReg rZoneCode({"libduel_eng.ZoneScoredWithCode09E8ECD0","libduel_eng",offsetOf(0x09E8ECD0),zoneScoredWithCode});
SwapReg rNotifySlot({"libduel_eng.NotifySlotUnlessChecked09EA8088","libduel_eng",offsetOf(0x09EA8088),notifySlotUnlessChecked});
SwapReg rModeValue({"libduel_eng.DispatchOnModeValue09E94098","libduel_eng",offsetOf(0x09E94098),dispatchOnModeValue});
SwapReg rReady({"libduel_eng.ReferenceReadyResult09EE0EC0","libduel_eng",offsetOf(0x09EE0EC0),referenceReadyResult});
SwapReg rThenForward({"libduel_eng.NotifyThenForward09ECB830","libduel_eng",offsetOf(0x09ECB830),notifyThenForward});
SwapReg rLevel({"libduel_eng.OwnerLevelAllowed09ED9DA8","libduel_eng",offsetOf(0x09ED9DA8),ownerLevelAllowed});
// clang-format on
} // namespace
