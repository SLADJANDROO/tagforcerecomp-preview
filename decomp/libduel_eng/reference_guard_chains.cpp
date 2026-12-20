/* Ten EU duel routines that guard a packed reference through two or three native tests: kind-dependent level checks,
 * field-bit decoders, a per-player scan, a count gate and a byte-flag setter.
 * See docs/tf1effects/REFERENCE_GUARD_CHAINS.md.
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
constexpr uint32_t ReferenceLevel = offsetOf(0x09ED2F9C), OwnerPresent = offsetOf(0x09F43D74), ForwardReference = offsetOf(0x09ED30B8);
constexpr uint32_t OwnerReady = offsetOf(0x09F44114), ReferenceAllowed = offsetOf(0x09F24428), TypeLookup = offsetOf(0x09F4A214);
constexpr uint32_t SlotOwned = offsetOf(0x09F4670C), TestCountSet = offsetOf(0x09ED5870), ScoreCount = offsetOf(0x09F52058);
constexpr uint32_t ScoreDetail = offsetOf(0x09F52524), ReferenceTest = offsetOf(0x09ED2DCC), ReferenceReady = offsetOf(0x09ED3010);
constexpr uint32_t ForwardIfFewer = offsetOf(0x09ED3110), FieldLookup = offsetOf(0x09F469D0), FieldScore = offsetOf(0x09F4A7A0);
constexpr uint32_t BaseOffsetA = offsetOf(0x09F67278), BaseOffsetB = offsetOf(0x09F674A0), BaseState = offsetOf(0x09F67188);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterLevel = 0x09ED7144, AfterOwnerPresent = 0x09ED7160, AfterForwardA = 0x09ED717C;
constexpr uint32_t AfterReady = 0x09EDA890, AfterAllowedB = 0x09EDA8B0, AfterForwardB = 0x09EDA8CC;
constexpr uint32_t AfterTypeFirst = 0x09EDB914, AfterTypeSecond = 0x09EDB938;
constexpr uint32_t AfterSlotOwned = 0x09EDBE90, AfterReadyC = 0x09EDBEAC, AfterAllowedC = 0x09EDBECC;
constexpr uint32_t AfterLevelD = 0x09EDCA24, AfterPresentD = 0x09EDCA34, AfterAllowedD = 0x09EDCA4C;
constexpr uint32_t AfterTestSet = 0x09EDD51C, AfterScoreCount = 0x09EDD538, AfterScoreDetail = 0x09EDD56C;
constexpr uint32_t AfterTest = 0x09EE0CF0, AfterReadyE = 0x09EE0D08, AfterForwardIfFewer = 0x09EE0D1C;
constexpr uint32_t AfterFieldLookup = 0x09ED6AEC, AfterForwardF = 0x09ED6B04, AfterFieldScore = 0x09ED6B28;
constexpr uint32_t AfterOffsetA = 0x09F63654, AfterOffsetB = 0x09F6365C, AfterBaseState = 0x09F63668;
constexpr uint32_t AfterAllowedG = 0x09EDBFAC;
} // namespace return_site

constexpr uint32_t kPlayers = 2, kSkippedKind = 0x23, kLevelFloor = 2, kLevelPass = 2;
constexpr uint32_t kTypeMask = 2, kTypeAllFields = 0xF;
constexpr uint32_t kSlotKind = 0xB, kSlotCode = 0x16B8;
constexpr uint32_t kSpecialState = 0x10C5A0, kSpecialStateSecond = 0x10C5BC, kScoreFloor = 2;
constexpr uint32_t kPlayerRecords = 0x10E4EC, kPlayerRecordStride = 0xFAC, kRecordCountOffset = 0xC;
constexpr uint32_t kBaseSlack = 0x3C, kFlagOffset = 0x120, kMirrorOffset = 0x1EC, kBaseStateArg = 7;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t upper(SwapCtx &x, uint32_t offset) { return next_callbacks::upperAddress(x, offset); }
uint32_t byte2(SwapCtx &x, uint32_t reference) { return x.at<uint8_t>(reference + 2); }

/* 09ED7114(reference, a1): for kind 0x23, 0 when `09ED2F9C(reference, owner) < 2` (signed), else 2 when
 * `09F43D74(owner)` is nonzero and 0 otherwise; for any other kind `09ED30B8(reference, a1)`. */
void levelForKind(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v1] = (static_cast<uint32_t>(x.at<uint16_t>(reference + 2)) << 20) >> 26;
    x.c->r[v0] = kSkippedKind;
    x.c->r[s0] = reference;
    if (x.c->r[v1] != kSkippedKind) { x.ret(callStep(x, fn::ForwardReference, return_site::AfterForwardA)); return; }
    x.c->r[v0] = byte2(x, reference);
    x.c->r[a1] = x.c->r[v0] & 1u;
    const uint32_t level = callStep(x, fn::ReferenceLevel, return_site::AfterLevel);
    x.c->r[at] = static_cast<int32_t>(level) < static_cast<int32_t>(kLevelFloor);
    if (x.c->r[at] != 0) { x.ret(0); return; }
    x.c->r[v0] = byte2(x, reference);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.ret(callStep(x, fn::OwnerPresent, return_site::AfterOwnerPresent) != 0 ? kLevelPass : 0);
}

/* 09EDA868(reference, a1): 0 unless `09F44114(owner, owner)` is nonzero and `09F24428(owner, card id, 0) >= 2`
 * (signed); then `09ED30B8(reference, a1)`. */
void forwardWhenAllowed(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = byte2(x, reference);
    x.c->r[s1] = reference;
    x.c->r[s0] = x.arg(1);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[a1] = x.c->r[a0];
    if (callStep(x, fn::OwnerReady, return_site::AfterReady) == 0) { x.ret(0); return; }
    x.c->r[v0] = byte2(x, reference);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a2] = 0;
    x.c->r[a0] = x.c->r[v0] & 1u;
    const uint32_t level = callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedB);
    x.c->r[at] = static_cast<int32_t>(level) < static_cast<int32_t>(kLevelFloor);
    if (x.c->r[at] != 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardReference, return_site::AfterForwardB));
}

/* 09EDB8D8(record): 0 unless bits 5..4 of the byte at +3 are 2; then whether the four-bit field 8..11 of
 * `09F4A214(halfword 16..31 of the word at +0x14 >> 3)` is 0xF, or else of `09F4A214(halfword at +0x14 >> 3)` is 0xF. */
void typeFieldIsAll(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t record = x.arg(0);
    x.c->r[v1] = (static_cast<uint32_t>(x.at<uint8_t>(record + 3)) << 26) >> 30;
    x.c->r[v0] = kTypeMask;
    x.c->r[s0] = record;
    if (x.c->r[v1] != kTypeMask) { x.ret(0); return; }
    x.c->r[v0] = (x.at<uint32_t>(record + 0x14) >> 16) & 0xFFFFu;
    x.c->r[a0] = static_cast<uint32_t>(static_cast<int32_t>(x.c->r[v0]) >> 3);
    x.c->r[v0] = callStep(x, fn::TypeLookup, return_site::AfterTypeFirst);
    x.c->r[v0] &= 0xFFFFu;
    x.c->r[v1] = (x.c->r[v0] >> 8) & 0xFFu;
    x.c->r[v0] = kTypeAllFields;
    if (x.c->r[v1] == kTypeAllFields) { x.ret(1); return; }
    x.c->r[v0] = x.at<uint16_t>(record + 0x14);
    x.c->r[a0] = static_cast<uint32_t>(static_cast<int32_t>(x.c->r[v0]) >> 3);
    x.c->r[v0] = callStep(x, fn::TypeLookup, return_site::AfterTypeSecond);
    x.c->r[v0] &= 0xFFFFu;
    x.c->r[v0] = (x.c->r[v0] >> 8) & 0xFFu;
    x.c->r[v0] ^= kTypeAllFields;
    x.ret(x.c->r[v0] < 1 ? 1 : 0);
}

/* 09EDBE60(reference): 0 when `09F4670C(owner, 0xB, 0x16B8, nine-bit field)` is nonzero or `09F44114(owner, owner)` is
 * zero; otherwise whether `09F24428(owner, card id, 0) >= 2` (signed). */
void slotFreeAndAllowed(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = static_cast<uint32_t>(x.at<uint16_t>(reference + 4));
    x.c->r[v1] = byte2(x, reference);
    x.c->r[s0] = reference;
    x.c->r[v0] = x.c->r[v0] << 17;
    x.c->r[a1] = kSlotKind;
    x.c->r[a0] = x.c->r[v1] & 1u;
    x.c->r[a3] = x.c->r[v0] >> 23;
    x.c->r[a2] = kSlotCode;
    if (callStep(x, fn::SlotOwned, return_site::AfterSlotOwned) != 0) { x.ret(0); return; }
    x.c->r[v0] = byte2(x, reference);
    x.c->r[a0] = x.c->r[v0] & 1u;
    x.c->r[a1] = x.c->r[a0];
    if (callStep(x, fn::OwnerReady, return_site::AfterReadyC) == 0) { x.ret(0); return; }
    x.c->r[v0] = byte2(x, reference);
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[a2] = 0;
    x.c->r[a0] = x.c->r[v0] & 1u;
    const uint32_t level = callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedC);
    x.c->r[v0] = static_cast<int32_t>(level) < static_cast<int32_t>(kLevelFloor);
    x.ret(static_cast<int32_t>(level) >= static_cast<int32_t>(kLevelFloor) ? 1 : 0);
}

/* 09EDCA00(reference): 1 when, for either player 0 or 1, `09ED2F9C(reference, player)`, `09F43D74(player)` and
 * `09F24428(player, card id, 0)` are all nonzero; otherwise 0. */
void anyPlayerQualifies(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s1] = x.arg(0);
    for (x.c->r[s0] = 0; x.c->r[s0] < kPlayers; ++x.c->r[s0]) {
        x.c->r[v0] = x.c->r[s0] < kPlayers;
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s0];
        if (callStep(x, fn::ReferenceLevel, return_site::AfterLevelD) == 0) continue;
        x.c->r[a0] = x.c->r[s0];
        if (callStep(x, fn::OwnerPresent, return_site::AfterPresentD) == 0) continue;
        x.c->r[a1] = x.at<uint16_t>(x.c->r[s1]);
        x.c->r[a0] = x.c->r[s0];
        x.c->r[a2] = 0;
        if (callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedD) == 0) continue;
        x.ret(1);
        return;
    }
    x.c->r[v0] = 0;
    x.ret(0);
}

/* 09EDD50C(): 0 unless `09ED5870()` is nonzero; then with `n = 09F52058(special state words)`: 1 when n >= 2, 0 when
 * n is 0, and for n = 1 whether `09F52524(words, 1)` returns exactly 1. */
void scoreCountAccepted(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    if (callStep(x, fn::TestCountSet, return_site::AfterTestSet) == 0) { x.ret(0); return; }
    x.c->r[v0] = upper(x, kSpecialState);
    x.c->r[a0] = x.at<uint32_t>(x.addr(kSpecialState));
    x.c->r[v0] = upper(x, kSpecialStateSecond);
    x.c->r[a1] = x.at<uint32_t>(x.addr(kSpecialStateSecond));
    const uint32_t count = callStep(x, fn::ScoreCount, return_site::AfterScoreCount);
    x.c->r[v1] = static_cast<int32_t>(count) < static_cast<int32_t>(kScoreFloor);
    if (x.c->r[v1] == 0) { x.ret(1); return; }
    if (count == 0) { x.ret(0); return; }
    x.c->r[v0] = upper(x, kSpecialState);
    x.c->r[a0] = x.at<uint32_t>(x.addr(kSpecialState));
    x.c->r[v0] = upper(x, kSpecialStateSecond);
    x.c->r[a1] = x.at<uint32_t>(x.addr(kSpecialStateSecond));
    x.c->r[a2] = 1;
    const uint32_t detail = callStep(x, fn::ScoreDetail, return_site::AfterScoreDetail);
    x.c->r[v1] = 1;
    x.ret(detail == 1 ? 1 : 0);
}

/* 09EE0CB4(reference, a1): 0 unless `09ED2DCC(owner, 1, nine-bit field, 0, 1)` and `09ED3010(reference, a1)` are
 * nonzero; then `09ED3110(reference, a1)`. */
void forwardWhenTested(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v0] = static_cast<uint32_t>(x.at<uint16_t>(reference + 4));
    x.c->r[v1] = byte2(x, reference);
    x.c->r[s0] = x.arg(1);
    x.c->r[s1] = reference;
    x.c->r[a1] = 1;
    x.c->r[v0] = x.c->r[v0] << 17;
    x.c->r[a0] = x.c->r[v1] & 1u;
    x.c->r[a2] = x.c->r[v0] >> 23;
    x.c->r[a3] = 0;
    x.c->r[t0] = x.c->r[a1];
    if (callStep(x, fn::ReferenceTest, return_site::AfterTest) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    if (callStep(x, fn::ReferenceReady, return_site::AfterReadyE) == 0) { x.ret(0); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::ForwardIfFewer, return_site::AfterForwardIfFewer));
}

/* 09ED6AC0(reference, a1): 0 when `09F469D0(nine-bit field, card id)` is nonzero or `09ED30B8(reference, a1)` is
 * zero; otherwise whether `09F4A7A0(owner, nine-bit field)` is not negative. */
void fieldScoreNonNegative(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[s0] = x.arg(1);
    x.c->r[v0] = static_cast<uint32_t>(x.at<uint16_t>(reference + 4));
    x.c->r[a1] = x.at<uint16_t>(reference);
    x.c->r[s1] = reference;
    x.c->r[v0] = x.c->r[v0] << 17;
    x.c->r[a0] = x.c->r[v0] >> 23;
    if (callStep(x, fn::FieldLookup, return_site::AfterFieldLookup) != 0) { x.ret(0); return; }
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[s1];
    if (callStep(x, fn::ForwardReference, return_site::AfterForwardF) == 0) { x.ret(0); return; }
    x.c->r[v0] = static_cast<uint32_t>(x.at<uint16_t>(reference + 4));
    x.c->r[v1] = byte2(x, reference);
    x.c->r[v0] = x.c->r[v0] << 17;
    x.c->r[a0] = x.c->r[v1] & 1u;
    x.c->r[a1] = x.c->r[v0] >> 23;
    const uint32_t score = callStep(x, fn::FieldScore, return_site::AfterFieldScore);
    x.c->r[v0] = static_cast<int32_t>(score) < 0;
    x.ret(static_cast<int32_t>(score) >= 0 ? 1 : 0);
}

/* 09F63638(base): when `09F67188(7)` is nonzero, sets the byte at `base + 09F67278() + 0x120` and its mirror at
 * `base + 09F674A0() + 0x3C + 0x1EC` to 1, unless the first byte is already nonzero; returns 1 when set, else 0. */
void setFlagPair(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    callStep(x, fn::BaseOffsetA, return_site::AfterOffsetA);
    x.c->r[s1] = x.c->r[v0];
    const uint32_t second = callStep(x, fn::BaseOffsetB, return_site::AfterOffsetB);
    x.c->r[s0] = second + kBaseSlack;
    x.c->r[a0] = kBaseStateArg;
    if (callStep(x, fn::BaseState, return_site::AfterBaseState) == 0) { x.ret(0); return; }
    x.c->r[v0] = x.c->r[s2] + x.c->r[s1];
    x.c->r[a0] = x.c->r[v0] + kFlagOffset;
    x.c->r[v0] = x.at<uint8_t>(x.c->r[v0] + kFlagOffset);
    if (x.c->r[v0] != 0) { x.ret(0); return; }
    x.c->r[v0] = 1;
    x.c->r[v1] = x.c->r[s2] + x.c->r[s0];
    x.at<uint8_t>(x.c->r[a0]) = static_cast<uint8_t>(x.c->r[v0]);
    x.at<uint8_t>(x.c->r[v1] + kMirrorOffset) = static_cast<uint8_t>(x.c->r[v0]);
    x.ret(1);
}

/* 09EDBF88(reference): 1 when `09F24428(owner, card id, index)` is nonzero for any index below the count word at
 * offset 0xC of the owner's player record; otherwise 0. */
void anyIndexAllowed(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s1] = x.arg(0);
    x.c->r[s0] = 0;
    for (;;) {
        x.c->r[v1] = byte2(x, x.c->r[s1]);
        x.c->r[v0] = kPlayerRecordStride;
        x.c->r[a0] = x.c->r[v1] & 1u;
        x.c->r[v1] = x.c->r[a0] & 1u;
        x.c->hi = 0;
        x.c->lo = x.c->r[v1] * x.c->r[v0];
        x.c->r[v1] = x.c->lo;
        x.c->r[v0] = x.addr(kPlayerRecords) + x.c->r[v1];
        x.c->r[v0] = x.at<uint32_t>(x.c->r[v0] + kRecordCountOffset);
        x.c->r[v0] = x.c->r[s0] < x.c->r[v0];
        x.c->r[a2] = x.c->r[s0];
        if (x.c->r[v0] == 0) break;
        x.c->r[a1] = x.at<uint16_t>(x.c->r[s1]);
        if (callStep(x, fn::ReferenceAllowed, return_site::AfterAllowedG) != 0) { x.ret(1); return; }
        ++x.c->r[s0];
    }
    x.ret(0);
}

// clang-format off
SwapReg rLevelKind({"libduel_eng.LevelForKind09ED7114","libduel_eng",offsetOf(0x09ED7114),levelForKind});
SwapReg rForwardAllowed({"libduel_eng.ForwardWhenAllowed09EDA868","libduel_eng",offsetOf(0x09EDA868),forwardWhenAllowed});
SwapReg rTypeField({"libduel_eng.TypeFieldIsAll09EDB8D8","libduel_eng",offsetOf(0x09EDB8D8),typeFieldIsAll});
SwapReg rSlotFree({"libduel_eng.SlotFreeAndAllowed09EDBE60","libduel_eng",offsetOf(0x09EDBE60),slotFreeAndAllowed});
SwapReg rAnyPlayer({"libduel_eng.AnyPlayerQualifies09EDCA00","libduel_eng",offsetOf(0x09EDCA00),anyPlayerQualifies});
SwapReg rScoreCount({"libduel_eng.ScoreCountAccepted09EDD50C","libduel_eng",offsetOf(0x09EDD50C),scoreCountAccepted});
SwapReg rTested({"libduel_eng.ForwardWhenTested09EE0CB4","libduel_eng",offsetOf(0x09EE0CB4),forwardWhenTested});
SwapReg rFieldScore({"libduel_eng.FieldScoreNonNegative09ED6AC0","libduel_eng",offsetOf(0x09ED6AC0),fieldScoreNonNegative});
SwapReg rFlagPair({"libduel_eng.SetFlagPair09F63638","libduel_eng",offsetOf(0x09F63638),setFlagPair});
SwapReg rAnyIndex({"libduel_eng.AnyIndexAllowed09EDBF88","libduel_eng",offsetOf(0x09EDBF88),anyIndexAllowed});
// clang-format on
} // namespace
