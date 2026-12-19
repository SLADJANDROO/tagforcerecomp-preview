/* EU thin wrappers that tail-call the request recorder with a selector and up
 * to two packed halfwords. See docs/tf1effects/REQUEST_SELECTOR_WRAPPERS.md. */
#include "callback_frame.h"
#include "effect_context.h"
#include "native_call.h"

namespace {
using namespace duel_eng;
namespace fn {
// Stores (word0, selector, halfword0, halfword1) in a global request record and
// jumps to the next native step. Its purpose beyond that is not established.
constexpr uint32_t RecordRequest = offsetOf(0x09E99404);
} // namespace fn
constexpr uint32_t kLow16 = 0xFFFF;

/** Original wrappers jump to the recorder, so its result and registers are the
 * wrapper's own. Argument 0 and r8..r11 are forwarded unchanged. */
void tailRecord(SwapCtx &x, uint32_t selector, uint32_t half0, uint32_t half1) {
    x.ret(contextCall(x, fn::RecordRequest, x.arg(0), selector, half0, half1));
}
/** (0, low16(arg1)); no scratch register is written. */
void recordSecondOnly(SwapCtx &x, uint32_t selector) {
    tailRecord(x, selector, 0, x.arg(1) & kLow16);
}
/** (low16(arg1), 0); no scratch register is written. */
void recordFirstOnly(SwapCtx &x, uint32_t selector) {
    tailRecord(x, selector, x.arg(1) & kLow16, 0);
}
/** (low16(arg1), low16(arg2)); r2 keeps low16(arg1) as in the originals. */
void recordTwoHalves(SwapCtx &x, uint32_t selector) {
    const uint32_t first = x.arg(1) & kLow16;
    x.c->r[2] = first;
    tailRecord(x, selector, first, x.arg(2) & kLow16);
}

void requestSelector4(SwapCtx &x) { recordSecondOnly(x, 4); }
void requestSelector5(SwapCtx &x) { recordTwoHalves(x, 5); }
void requestSelector6Single(SwapCtx &x) { recordFirstOnly(x, 6); }
void requestSelector6Pair(SwapCtx &x) { recordTwoHalves(x, 6); }
// Selector 8 forwards the full first word. Selectors 11 and 18 truncate
// it and reverse the two bytes of the second word.
void recordBytePair(SwapCtx &x, uint32_t selector, uint32_t firstWord,
                    uint32_t highByte, uint32_t lowByte) {
    const uint32_t packed = ((highByte & 0xFFu) << 8) | (lowByte & 0xFFu);
    x.c->r[2] = packed;
    x.c->r[3] = lowByte & 0xFFu;
    tailRecord(x, selector, firstWord, packed);
}

void requestSelector8(SwapCtx &x) {
    recordBytePair(x, 8, x.arg(1), x.arg(2), x.arg(3));
}
void requestSelector9(SwapCtx &x) { recordTwoHalves(x, 9); }
void requestSelector14(SwapCtx &x) { recordTwoHalves(x, 14); }
void requestSelector15Single(SwapCtx &x) { recordFirstOnly(x, 15); }
void requestSelector15Pair(SwapCtx &x) { recordTwoHalves(x, 15); }

void recordFirstHalfAndByteWord(SwapCtx &x, uint32_t selector) {
    recordBytePair(x, selector, x.arg(1) & kLow16, x.arg(3), x.arg(2));
}
void requestSelector10(SwapCtx &x) { recordFirstOnly(x, 10); }
void requestSelector11(SwapCtx &x) { recordFirstHalfAndByteWord(x, 11); }
void requestSelector12(SwapCtx &x) { recordTwoHalves(x, 12); }
void requestSelector18(SwapCtx &x) { recordFirstHalfAndByteWord(x, 18); }
void requestSelector19Single(SwapCtx &x) { recordFirstOnly(x, 19); }
void requestSelector20(SwapCtx &x) { recordTwoHalves(x, 20); }
/** Selector 19 with argument 2 reduced by one (wrapping) as the second halfword;
 * r2 keeps the reduced word and r3 low16(arg1). */
void requestSelector19Pair(SwapCtx &x) {
    const uint32_t first = x.arg(1) & kLow16, reduced = x.arg(2) - 1u;
    x.c->r[2] = reduced;
    x.c->r[3] = first;
    tailRecord(x, 19, first, reduced & kLow16);
}
/** Selector 17 replaces argument 0 with the live turn-player word and records
 * low16(arg0) as the first halfword. r2 keeps the upper address half used to
 * load the word. */
void requestSelector17(SwapCtx &x) {
    using next_callbacks::kTurnPlayer;
    x.c->r[2] = next_callbacks::upperAddress(x, kTurnPlayer);
    x.ret(contextCall(x, fn::RecordRequest, x.at<uint32_t>(x.addr(kTurnPlayer)), 17,
                      x.arg(0) & kLow16, 0));
}
/** Selector 1 is requested only for a nonzero argument 1, with the constant
 * 128 as the second halfword; otherwise nothing is recorded. */
void requestSelector1(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    if (!x.arg(1))
        return;
    constexpr uint32_t kReturnSite = 0x09E99558;
    x.c->r[6] = x.arg(1) & kLow16;
    x.c->r[5] = 1;
    x.c->r[7] = 128;
    next_callbacks::callAt(x, fn::RecordRequest, offsetOf(kReturnSite));
}
/** Selector 2 builds a flag halfword from argument 2 (bit 0), argument 3 (bit 3)
 * and the constant bit 5; r2 keeps that word. */
void requestSelector2(SwapCtx &x) {
    const uint32_t flags = 0x20u | (x.arg(2) ? 0x1u : 0u) | (x.arg(3) ? 0x8u : 0u);
    x.c->r[2] = flags;
    tailRecord(x, 2, x.arg(1) & kLow16, flags);
}

// clang-format off
SwapReg r4({"libduel_eng.RequestSelector4","libduel_eng",offsetOf(0x09E996C4),requestSelector4});
SwapReg r5({"libduel_eng.RequestSelector5","libduel_eng",offsetOf(0x09E996D4),requestSelector5});
SwapReg r6s({"libduel_eng.RequestSelector6Single","libduel_eng",offsetOf(0x09E996E8),requestSelector6Single});
SwapReg r6p({"libduel_eng.RequestSelector6Pair","libduel_eng",offsetOf(0x09E996F8),requestSelector6Pair});
SwapReg r8({"libduel_eng.RequestSelector8","libduel_eng",offsetOf(0x09E9971C),requestSelector8});
SwapReg r9({"libduel_eng.RequestSelector9","libduel_eng",offsetOf(0x09E9973C),requestSelector9});
SwapReg r14({"libduel_eng.RequestSelector14","libduel_eng",offsetOf(0x09E99810),requestSelector14});
SwapReg r15s({"libduel_eng.RequestSelector15Single","libduel_eng",offsetOf(0x09E997A4),requestSelector15Single});
SwapReg r15p({"libduel_eng.RequestSelector15Pair","libduel_eng",offsetOf(0x09E997B4),requestSelector15Pair});
SwapReg r16({"libduel_eng.RequestSelector16","libduel_eng",offsetOf(0x09E997C8),[](SwapCtx &x) { recordTwoHalves(x, 16); }});
SwapReg r10({"libduel_eng.RequestSelector10","libduel_eng",offsetOf(0x09E99800),requestSelector10});
SwapReg r11({"libduel_eng.RequestSelector11","libduel_eng",offsetOf(0x09E997DC),requestSelector11});
SwapReg r12({"libduel_eng.RequestSelector12","libduel_eng",offsetOf(0x09E99824),requestSelector12});
SwapReg r18({"libduel_eng.RequestSelector18","libduel_eng",offsetOf(0x09E998A0),requestSelector18});
SwapReg r19s({"libduel_eng.RequestSelector19Single","libduel_eng",offsetOf(0x09E998C4),requestSelector19Single});
SwapReg r19p({"libduel_eng.RequestSelector19Pair","libduel_eng",offsetOf(0x09E998D4),requestSelector19Pair});
SwapReg r20({"libduel_eng.RequestSelector20","libduel_eng",offsetOf(0x09E998EC),requestSelector20});
SwapReg r17({"libduel_eng.RequestSelector17","libduel_eng",offsetOf(0x09E99888),requestSelector17});
SwapReg r1({"libduel_eng.RequestSelector1","libduel_eng",offsetOf(0x09E9953C),requestSelector1});
SwapReg r2({"libduel_eng.RequestSelector2","libduel_eng",offsetOf(0x09E99614),requestSelector2});
// clang-format on
} // namespace
