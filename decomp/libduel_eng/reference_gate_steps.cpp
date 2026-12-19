/* EU mid-size gates over a card reference (card id, packed kind/player halfwords)
 * and the request globals. See docs/tf1effects/REFERENCE_GATE_STEPS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t PlacementQuery = offsetOf(0x09F4E708);
constexpr uint32_t RunStep = offsetOf(0x09F2DD6C);
constexpr uint32_t ReferenceNative = offsetOf(0x09EC7CD8);
constexpr uint32_t TableStep = offsetOf(0x09EBCB40);
constexpr uint32_t ReferenceCount = offsetOf(0x09ED2DF0);
constexpr uint32_t OpponentCount = offsetOf(0x09ED2FA4);
constexpr uint32_t OpponentHandStep = offsetOf(0x09F4DD80);
constexpr uint32_t OpponentSum = offsetOf(0x09F4DA90);
} // namespace fn
namespace site {
constexpr uint32_t Query = 0x09EBD3D4, Run = 0x09E9B62C, Native = 0x09ECAA70, Table = 0x09ECD730;
constexpr uint32_t Count = 0x09ED705C, Opponent = 0x09ED7F0C, HandStep = 0x09ED80B0, Sum = 0x09EDAF14;
} // namespace site

/* Request globals; their meaning is not settled, so they are named by address. */
constexpr uint32_t kRunKindEight = 8, kRunKindNine = 9;
constexpr uint32_t kWord4DC = 0x09F7D4DC, kWord4E0 = 0x09F7D4E0, kWord4E4 = 0x09F7D4E4, kWord4C8 = 0x09F7D4C8;
constexpr uint32_t kKindNative = 5, kSelectorNative = 1, kIdNative = 5379;
constexpr uint32_t kKindThirtyFive = 35, kPhaseMainOne = 2;
constexpr uint32_t kFieldSlots = 5, kLow16 = 0xFFFF, kCardIdMask = 0x1FFF;

/** Reference as read by the originals: card id, then two packed halfwords. */
struct Reference {
    uint16_t cardId;
    uint16_t header02; /* bit 0 player, bits 6..11 kind, bits 12..13 selector */
    uint16_t header04; /* bits 6..14 an index */
};
static_assert(sizeof(Reference) == 6);
uint32_t kindOf(const Reference &r) { return (r.header02 >> 6) & 0x3F; }
uint32_t playerOf(const Reference &r) { return r.header02 & 1; }
uint32_t selectorOf(const Reference &r) { return (r.header02 >> 12) & 3; }

uint32_t &word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
FieldCardSlot &slotOf(SwapCtx &x, uint32_t player, uint32_t slot) {
    return x.at<FieldCardSlot>(x.moved(kFieldCardSlots, kModuleBase) + step::playerRecordOffset(player) + slot * kFieldCardSlotStride);
}
bool belowFive(uint32_t value) { return static_cast<int32_t>(value) < static_cast<int32_t>(kFieldSlots); }

/** Kind (low half of argument 0) 8 or 9 runs the step with (word 4DC, word 4E0 +
 * word 4E4, 0, 0, 0, 0); in every case word 4C8 is cleared afterwards. */
void runStepForKindEightOrNine(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t kind = x.arg(0) & kLow16;
    x.c->r[4] = kind;
    x.c->r[3] = kind == kRunKindEight ? kRunKindEight : kRunKindNine;
    if (kind == kRunKindEight || kind == kRunKindNine) {
        const uint32_t second = word(x, kWord4E4);
        x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kWord4DC));
        x.c->r[3] = second;
        x.c->r[4] = word(x, kWord4DC);
        x.c->r[5] = word(x, kWord4E0) + second;
        x.c->r[6] = x.c->r[7] = x.c->r[8] = x.c->r[9] = 0;
        step::callWithReturnSite(x, fn::RunStep, site::Run);
    }
    x.c->r[3] = next_callbacks::upperAddress(x, offsetOf(kWord4C8));
    word(x, kWord4C8) = 0;
}
/** The placement query for (turn player, argument 1, argument 2) is nonzero and
 * the player's slot (argument 2) has a nonzero word at +8. */
void queryThenSlotWordNonzero(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    const uint32_t player = x.arg(1), slot = x.arg(2);
    x.c->r[4] = word(x, kDuelTurnPlayer);
    x.c->r[17] = player;
    x.c->r[16] = slot;
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kDuelTurnPlayer));
    if (!step::callWithReturnSite(x, fn::PlacementQuery, site::Query)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[3] = player & 1;
    step::writeRecordProduct(x, player);
    x.c->r[4] = step::playerRecordOffset(player);
    x.c->r[3] = x.moved(kFieldCardSlots, kModuleBase) + kSlotFaceUp + step::playerRecordOffset(player);
    x.ret(x.at<uint16_t>(x.c->r[3] + slot * kFieldCardSlotStride) != 0);
}
/** Card id tiers of a reference: 2 for 6575, 6407 and 5354; 1 for 6540, 5729,
 * 5727 and 5617; otherwise 0. */
void referenceCardIdTier(SwapCtx &x) {
    const uint32_t id = x.at<Reference>(x.arg(0)).cardId;
    x.c->r[3] = id;
    uint32_t tier = 0;
    switch (id) {
    case 6575: case 6407: case 5354: tier = 2; break;
    case 6540: case 5729: case 5727: case 5617: tier = 1; break;
    default: break;
    }
    x.ret(tier);
}
/** The reference's player bit equals argument 1, argument 2 is below five and
 * the player's slot (argument 2) holds a card. */
void referencePlayerSlotOccupied(SwapCtx &x) {
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t player = x.arg(1), slot = x.arg(2);
    const uint32_t bit = playerOf(ref);
    x.c->r[2] = bit;
    if (bit != player) {
        x.ret(0);
        return;
    }
    x.c->r[1] = belowFive(slot);
    if (!belowFive(slot)) {
        x.ret(0);
        return;
    }
    x.c->r[3] = player & 1;
    step::writeRecordProduct(x, player);
    x.c->r[4] = step::playerRecordOffset(player);
    x.c->r[3] = step::playerRecordAddress(x, player);
    x.ret((slotOf(x, player, slot).cardIdAndFlags & kCardIdMask) != 0);
}
/** Selector 1 with kind 5: 1. Otherwise a reference whose card id is 5379 asks
 * the native step; any other id gives 1. */
void referenceIdGate5379(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    x.c->r[3] = selectorOf(ref);
    x.c->r[2] = 1;
    if (selectorOf(ref) == kSelectorNative) {
        const uint32_t kind = kindOf(ref);
        x.c->r[6] = kind;
        x.c->r[3] = kKindNative;
        if (kind == kKindNative) {
            x.ret(1);
            return;
        }
    }
    x.c->r[3] = ref.cardId;
    x.c->r[2] = kIdNative;
    if (ref.cardId != kIdNative) {
        x.ret(1);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::ReferenceNative, site::Native));
}
/** The table step is nonzero and bit (argument 2) of the halfword at +12 of
 * element (argument 1) of the table (argument 0) is clear. */
void tableStepThenBitClear(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    const uint32_t table = x.arg(0), element = x.arg(1), bit = x.arg(2);
    x.c->r[18] = table;
    x.c->r[17] = element;
    x.c->r[16] = bit;
    if (!step::callWithReturnSite(x, fn::TableStep, site::Table)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[2] = element << 1;
    const uint32_t bits = x.at<uint16_t>(table + (element << 1) + 12);
    x.c->r[3] = bits;
    x.ret((bits & (1u << (bit & 31))) == 0);
}
/** Kind 35 gives 1; otherwise the reference-count step for (player bit, 1, index,
 * 1, 0) decides (1 when nonzero). */
void referenceKindOrCount(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    x.c->r[3] = kindOf(ref);
    x.c->r[2] = 1;
    if (kindOf(ref) == kKindThirtyFive) {
        x.ret(1);
        return;
    }
    const uint32_t half = ref.header04;
    x.c->r[2] = static_cast<uint32_t>(half) << 17;
    x.c->r[3] = ref.header02 & 0xFF;
    x.c->r[5] = 1;
    x.c->r[4] = playerOf(ref);
    x.c->r[6] = (half >> 6) & 0x1FF;
    x.c->r[7] = 1;
    x.c->r[8] = 0;
    x.ret(step::callWithReturnSite(x, fn::ReferenceCount, site::Count) != 0);
}
/** The opponent of the reference's player has cards in hand and the opponent
 * step returns a positive (signed) value. */
void opponentHandAndStepPositive(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t bit = playerOf(ref), opponent = 1 - bit;
    x.c->r[5] = bit;
    step::writeRecordProduct(x, opponent);
    x.c->r[3] = step::playerRecordOffset(opponent);
    const uint32_t count = x.at<uint32_t>(step::playerRecordAddress(x, opponent) + kRecordHandCount);
    x.c->r[2] = count;
    if (!count) {
        x.ret(0);
        return;
    }
    x.ret(static_cast<int32_t>(step::callWithReturnSite(x, fn::OpponentCount, site::Opponent)) > 0);
}
/** Kind 35, or the duel phase is Main 1: the opponent step for (1 - player bit,
 * 1, 0) is positive (signed); otherwise 0. */
void kindOrPhaseOpponentStep(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t kind = kindOf(ref);
    x.c->r[3] = kind;
    x.c->r[2] = kKindThirtyFive;
    if (kind != kKindThirtyFive) {
        const uint32_t phase = word(x, kDuelPhase);
        x.c->r[3] = phase;
        x.c->r[2] = kPhaseMainOne;
        if (phase != kPhaseMainOne) {
            x.c->r[2] = 0;
            x.ret(0);
            return;
        }
    }
    x.c->r[5] = 1;
    x.c->r[6] = 0;
    x.c->r[2] = playerOf(ref);
    x.c->r[4] = 1 - playerOf(ref);
    x.ret(static_cast<int32_t>(step::callWithReturnSite(x, fn::OpponentHandStep, site::HandStep)) > 0);
}
/** The opponent sum step for (1 - the reference's player bit) plus the
 * opponent's hand count is positive (signed). */
void opponentSumPositive(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t ref = x.arg(0);
    x.c->r[16] = ref;
    const uint32_t bit = x.at<Reference>(ref).header02 & 1;
    x.c->r[3] = bit;
    x.c->r[2] = 1;
    x.c->r[4] = 1 - bit;
    const uint32_t step = step::callWithReturnSite(x, fn::OpponentSum, site::Sum);
    const uint32_t bitAgain = x.at<Reference>(ref).header02 & 1, opponent = 1 - bitAgain;
    x.c->r[5] = bitAgain;
    step::writeRecordProduct(x, opponent);
    x.c->r[4] = step::playerRecordOffset(opponent);
    const uint32_t count = x.at<uint32_t>(step::playerRecordAddress(x, opponent) + kRecordHandCount);
    x.c->r[3] = count;
    x.ret(static_cast<int32_t>(count + step) > 0);
}

// clang-format off
SwapReg rRun({"libduel_eng.RunStepForKindEightOrNine","libduel_eng",offsetOf(0x09E9B5D4),runStepForKindEightOrNine});
SwapReg rQuery({"libduel_eng.QueryThenSlotWordNonzero","libduel_eng",offsetOf(0x09EBD3B0),queryThenSlotWordNonzero});
SwapReg rTier({"libduel_eng.ReferenceCardIdTier","libduel_eng",offsetOf(0x09EC763C),referenceCardIdTier});
SwapReg rOcc({"libduel_eng.ReferencePlayerSlotOccupied","libduel_eng",offsetOf(0x09EC99F8),referencePlayerSlotOccupied});
SwapReg rGate({"libduel_eng.ReferenceIdGate5379","libduel_eng",offsetOf(0x09ECAA10),referenceIdGate5379});
SwapReg rBit({"libduel_eng.TableStepThenBitClear","libduel_eng",offsetOf(0x09ECD70C),tableStepThenBitClear});
SwapReg rCount({"libduel_eng.ReferenceKindOrCount","libduel_eng",offsetOf(0x09ED7018),referenceKindOrCount});
SwapReg rHand({"libduel_eng.OpponentHandAndStepPositive","libduel_eng",offsetOf(0x09ED7EC4),opponentHandAndStepPositive});
SwapReg rPhase({"libduel_eng.KindOrPhaseOpponentStep","libduel_eng",offsetOf(0x09ED805C),kindOrPhaseOpponentStep});
SwapReg rSum({"libduel_eng.OpponentSumPositive","libduel_eng",offsetOf(0x09EDAEF0),opponentSumPositive});
// clang-format on
} // namespace
