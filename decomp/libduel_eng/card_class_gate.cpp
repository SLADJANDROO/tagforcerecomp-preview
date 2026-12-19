/* EU gate classifying an indexed card by its id and by a native step (09E6EF5C).
 * See docs/tf1effects/CARD_CLASS_GATE.md.
 *
 * The behaviour is in cardClassGate(); `leave...Residue` functions only reproduce
 * scratch registers the original leaves behind and say which register holds what. */
#include "callback_frame.h"
#include "duel_data.h"
#include "native_call.h"
#include <initializer_list>

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t UidStep = offsetOf(0x09F55818);
constexpr uint32_t RequestFlagsStep = offsetOf(0x09E8EDF4);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterUidStep = 0x09E6EFA0, AfterRequestFlagsStep = 0x09E6F060;
} // namespace return_site

/* Per-id halfwords follow the two player records, four bytes apart. */
constexpr uint32_t kIdHalfwordsInRecords = 0x1F6C, kIdStride = 4;
constexpr uint32_t kCardIdMask = 0x1FFF;
/* Card ids that always classify as 3. */
constexpr uint16_t kClassThreeCardIds[] = {6959, 6958, 6534, 6533, 5929, 5925, 5868, 5000, 4999, 4998};
constexpr uint32_t kClassThree = 3;
constexpr uint32_t kMinimumStep = 5, kUpperStepLimit = 7;        /* thresholds on the first step's result */
constexpr uint32_t kRequestKind = 2;                              /* third argument of the flags step */
constexpr uint32_t kFlagWhenSecondZero = 16, kFlagWhenSecondSet = 64; /* mask applied to the flags step's result */
constexpr uint32_t kSpecialCardId = 0x1864;

/** MIPS register numbers the residue helpers refer to. */
enum Reg : uint32_t { at = 1, v0 = 2, v1 = 3, a0 = 4, a1 = 5, a2 = 6, a3 = 7, s0 = 16, s1 = 17, s2 = 18, s3 = 19, s4 = 20 };
struct RegisterValue {
    Reg reg;
    uint32_t value;
};
/** Writes scratch registers the original leaves behind (kept for register-exact parity). */
void leaveResidue(SwapCtx &x, std::initializer_list<RegisterValue> values) {
    for (const RegisterValue &entry : values) x.c->r[entry.reg] = entry.value;
}
uint32_t callNative(SwapCtx &x, uint32_t callee, uint32_t returnSite) {
    next_callbacks::callAt(x, callee, offsetOf(returnSite));
    return x.c->r[2];
}

/** Class of the card at index `slot` of the per-id table, `secondFlag` selects which request bit matters:
 *  3 for a listed card id; 0 when the first step's result is below 5; otherwise the flags step decides: with its
 *  masked bit set the class is 1 only for card id 0x1864 (else 0); with it clear the class is 1 (first result below 7) or 2. */
void cardClassGate(SwapCtx &x) {
    CallbackFrame<5, 32, 28> frame(x); /* saves s0..s4 and ra */
    const uint32_t first = x.arg(0), slot = x.arg(1), secondFlag = x.arg(2);
    const uint32_t idAddress = x.moved(kDuelPlayerRecords, kModuleBase) + kIdHalfwordsInRecords + slot * kIdStride;
    const uint32_t rawIdHalfword = x.at<uint16_t>(idAddress);
    const uint32_t cardId = rawIdHalfword & kCardIdMask;
    leaveResidue(x, {{v0, rawIdHalfword}, {v1, slot << 2}, {s1, cardId}, {s2, secondFlag}, {s3, slot}, {s4, first}});
    const uint32_t stepResult = callNative(x, fn::UidStep, return_site::AfterUidStep);
    x.c->r[s0] = stepResult;

    for (const uint16_t listed : kClassThreeCardIds) {
        x.c->r[v0] = listed;
        if (cardId == listed) { x.ret(kClassThree); return; }
    }
    const bool belowMinimum = static_cast<int32_t>(stepResult) < static_cast<int32_t>(kMinimumStep);
    x.c->r[at] = belowMinimum;
    if (belowMinimum) { x.ret(0); return; }

    const uint32_t flagMask = secondFlag == 0 ? kFlagWhenSecondZero : kFlagWhenSecondSet;
    x.c->r[s2] = flagMask;
    leaveResidue(x, {{a0, first}, {a1, slot}, {a2, kRequestKind}, {a3, 0}});
    const uint32_t requestFlags = callNative(x, fn::RequestFlagsStep, return_site::AfterRequestFlagsStep) & flagMask;
    x.c->r[v0] = requestFlags;
    if (requestFlags != 0) { x.ret(cardId == kSpecialCardId); return; }
    const bool belowUpperLimit = static_cast<int32_t>(stepResult) < static_cast<int32_t>(kUpperStepLimit);
    x.c->r[at] = belowUpperLimit;
    x.ret(belowUpperLimit ? 1 : 2);
}

// clang-format off
SwapReg rCardClassGate({"libduel_eng.CardClassGate09E6EF5C","libduel_eng",offsetOf(0x09E6EF5C),cardClassGate});
// clang-format on
} // namespace
