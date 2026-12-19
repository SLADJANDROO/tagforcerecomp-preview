/* EU mid-size gates over a card reference and the zone counts of the players.
 * See docs/tf1effects/REFERENCE_ZONE_GATES.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "native_call.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t GraveyardStep = offsetOf(0x09ED3110);
constexpr uint32_t DeckStep = offsetOf(0x09F4EC5C);
constexpr uint32_t PhaseStep = offsetOf(0x09EDD064);
constexpr uint32_t DeckKindStep = offsetOf(0x09F44078);
constexpr uint32_t HandKindStep = offsetOf(0x09F4F4BC);
constexpr uint32_t SlotStep = offsetOf(0x09F5A284);
constexpr uint32_t IdMappedStep = offsetOf(0x09F4D2B0);
constexpr uint32_t PendingStep = offsetOf(0x09F4ADF4);
constexpr uint32_t PointerRequest = offsetOf(0x09F24428);
constexpr uint32_t KindFiveRequest = offsetOf(0x09EB28F0);
} // namespace fn
namespace site {
constexpr uint32_t Graveyard = 0x09EDC534, Deck = 0x09EDD210, Phase = 0x09EDFEF8, DeckKind = 0x09EE0104, HandKind = 0x09EE096C;
constexpr uint32_t Slot = 0x09EE14B0, IdMapped = 0x09EE1760, Pending = 0x09EE17D8, Pointer = 0x09EE5ABC, KindFive = 0x09EEC41C;
} // namespace site

/* Request words; their meaning is not settled, so they are named by address. */
constexpr uint32_t kWord77DA4 = 0x09F77DA4, kWord77DA8 = 0x09F77DA8, kWord77DC0 = 0x09F77DC0;
constexpr uint32_t kStartKindTable = 0x09F77888;
constexpr uint32_t kKindThirtyFive = 35, kKindEighteen = 18, kPhaseMainOne = 2;
constexpr uint32_t kDeckStepArgument = 0xFFFFFFFF, kHandKindArgument = 22, kDeckKindArgument = 1;
constexpr uint32_t kPendingArgument = 6312, kKindFiveCode = 5, kPointerKindEleven = 11, kPointerCard = 6206;
constexpr uint32_t kRequestAccepted = 2048, kSlotLimit = 4, kPhaseResult = 2;
constexpr uint32_t kBackStep = 24;

/** Reference as read by the originals: card id then a packed halfword. */
struct Reference {
    uint16_t cardId;
    uint16_t header02; /* bit 0 player, bits 6..11 kind, bit 14 a second player flag */
    uint16_t header04;
};
static_assert(sizeof(Reference) == 6);
uint32_t kindOf(const Reference &r) { return (r.header02 >> 6) & 0x3F; }
uint32_t playerOf(const Reference &r) { return r.header02 & 1; }
uint32_t flagOf(const Reference &r) { return (r.header02 >> 14) & 1; }
uint32_t byte2Of(const Reference &r) { return r.header02 & 0xFF; }

uint32_t recordOffset(uint32_t player) { return (player & 1) * kPlayerRecordStride; }
uint32_t recordAddr(SwapCtx &x, uint32_t player) { return x.moved(kDuelPlayerRecords, kModuleBase) + recordOffset(player); }
void leaveRecordProduct(SwapCtx &x, uint32_t player) { x.c->hi = 0; x.c->lo = recordOffset(player); }
uint32_t &word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t call(SwapCtx &x, uint32_t callee, uint32_t returnSite) {
    next_callbacks::callAt(x, callee, offsetOf(returnSite));
    return x.c->r[2];
}
uint32_t countOf(SwapCtx &x, uint32_t player, uint32_t field) { return x.at<uint32_t>(recordAddr(x, player) + field); }

/** Kind 35, or an empty graveyard for the reference's player: the graveyard step decides; otherwise 0. */
void kindOrEmptyGraveyard(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    x.c->r[3] = kindOf(ref);
    x.c->r[2] = kKindThirtyFive;
    if (kindOf(ref) != kKindThirtyFive) {
        const uint32_t player = playerOf(ref);
        x.c->r[6] = player;
        leaveRecordProduct(x, player);
        x.c->r[3] = recordOffset(player);
        const uint32_t count = countOf(x, player, kRecordGraveyardCount);
        x.c->r[2] = count;
        if (count) {
            x.c->r[2] = 0;
            x.ret(0);
            return;
        }
    }
    x.ret(call(x, fn::GraveyardStep, site::Graveyard));
}
/** (Kind 35, or the deck step for (player, -1) nonzero) and the player's deck is not empty. */
void deckStepAndNonEmptyDeck(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t refAddress = x.arg(0);
    x.c->r[16] = refAddress;
    const Reference &ref = x.at<Reference>(refAddress);
    x.c->r[3] = kindOf(ref);
    x.c->r[2] = kKindThirtyFive;
    if (kindOf(ref) != kKindThirtyFive) {
        x.c->r[2] = byte2Of(ref);
        x.c->r[5] = kDeckStepArgument;
        x.c->r[4] = playerOf(ref);
        if (!call(x, fn::DeckStep, site::Deck)) {
            x.c->r[2] = 0;
            x.ret(0);
            return;
        }
    }
    const uint32_t player = playerOf(x.at<Reference>(refAddress));
    x.c->r[4] = player;
    leaveRecordProduct(x, player);
    x.c->r[3] = recordOffset(player);
    x.ret(countOf(x, player, kRecordDeckCount) != 0);
}
/** Kind other than 35, duel phase Main 1 and the phase step nonzero: 2; otherwise 0. */
void phaseStepGate(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    x.c->r[3] = kindOf(ref);
    x.c->r[2] = kKindThirtyFive;
    if (kindOf(ref) == kKindThirtyFive) {
        x.ret(0);
        return;
    }
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kDuelPhase));
    const uint32_t phase = word(x, kDuelPhase);
    x.c->r[3] = phase;
    x.c->r[2] = kPhaseMainOne;
    if (phase != kPhaseMainOne) {
        x.ret(0);
        return;
    }
    x.ret(call(x, fn::PhaseStep, site::Phase) ? kPhaseResult : 0);
}
/** The deck-kind step for (player bit, 1) is nonzero and the deck of the player
 * (player bit xor flag bit 14) is not empty. */
void deckKindStepAndFlaggedDeck(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t refAddress = x.arg(0);
    const Reference &ref = x.at<Reference>(refAddress);
    x.c->r[2] = byte2Of(ref);
    x.c->r[16] = refAddress;
    x.c->r[5] = kDeckKindArgument;
    x.c->r[4] = playerOf(ref);
    if (!call(x, fn::DeckKindStep, site::DeckKind)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    const uint32_t player = (playerOf(ref) ^ flagOf(ref)) & 1;
    x.c->r[4] = playerOf(ref);
    leaveRecordProduct(x, player);
    x.c->r[3] = recordOffset(player);
    x.ret(countOf(x, player, kRecordDeckCount) != 0);
}
/** The hand-kind step for (player bit, 22) is nonzero and the player's hand is empty. */
void handKindStepAndEmptyHand(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t refAddress = x.arg(0);
    const Reference &ref = x.at<Reference>(refAddress);
    x.c->r[2] = byte2Of(ref);
    x.c->r[16] = refAddress;
    x.c->r[5] = kHandKindArgument;
    x.c->r[4] = playerOf(ref);
    if (!call(x, fn::HandKindStep, site::HandKind)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    const uint32_t player = playerOf(x.at<Reference>(refAddress));
    x.c->r[4] = player;
    leaveRecordProduct(x, player);
    x.c->r[3] = recordOffset(player);
    x.ret(countOf(x, player, kRecordHandCount) == 0);
}
/** Word 77DA8 is zero and the slot (word 77DC0) of the player (word 77DA4) has a
 * nonzero word at +8: the slot step below 4 (signed). */
void slotWordThenStepBelowFour(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t gate = word(x, kWord77DA8);
    x.c->r[2] = gate;
    if (gate) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    const uint32_t slot = word(x, kWord77DC0), player = word(x, kWord77DA4);
    x.c->r[5] = slot;
    x.c->r[4] = player;
    const uint32_t base = x.moved(kFieldCardSlots, kModuleBase) + kSlotFaceUp;
    leaveRecordProduct(x, player);
    x.c->r[6] = recordOffset(player);
    x.c->r[3] = base + recordOffset(player);
    const uint32_t half = x.at<uint16_t>(base + recordOffset(player) + slot * kFieldCardSlotStride);
    x.c->r[2] = half;
    if (!half) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.ret(static_cast<int32_t>(call(x, fn::SlotStep, site::Slot)) < static_cast<int32_t>(kSlotLimit));
}
/** Kind other than 35: card ids 6538, 6536, 5989 and 5984 select the second argument of the
 * mapped step (6393, 6311, 5948, 5948); others keep argument 1. Kind 35 gives 1. */
void mappedIdStep(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    x.c->r[3] = kindOf(ref);
    x.c->r[2] = kKindThirtyFive;
    if (kindOf(ref) == kKindThirtyFive) {
        x.ret(1);
        return;
    }
    x.c->r[3] = ref.cardId;
    switch (ref.cardId) {
    case 6538: x.c->r[5] = 6393; break;
    case 6536: x.c->r[5] = 6311; break;
    case 5989: case 5984: x.c->r[5] = 5948; break;
    default: break;
    }
    x.c->r[2] = byte2Of(ref);
    x.c->r[4] = playerOf(ref);
    x.ret(call(x, fn::IdMappedStep, site::IdMapped) != 0);
}
/** Kind 18 with word 77DA8 zero and word 77DA4 equal to the reference's player bit: the pending
 * step for (word 77DA4, word 77DC0, 6312) nonzero gives 1. */
void kindEighteenPending(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t kind = kindOf(ref);
    x.c->r[3] = kind;
    x.c->r[2] = kKindEighteen;
    if (kind != kKindEighteen) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kWord77DA8));
    if (word(x, kWord77DA8)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[3] = byte2Of(ref);
    const uint32_t player = word(x, kWord77DA4);
    x.c->r[4] = player;
    x.c->r[2] = playerOf(ref);
    if (player != playerOf(ref)) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kWord77DC0));
    x.c->r[5] = word(x, kWord77DC0);
    x.c->r[6] = kPendingArgument;
    x.ret(call(x, fn::PendingStep, site::Pending) ? 1 : 0);
}
/** The reference pointed to by the optional pointer global: its player (bit 0 xor bit 14) must
 * equal argument 0; with argument 1 equal to 11, a pointer request for (argument 0, the card id
 * or, for card 6206, the halfword 24 bytes earlier, argument 2) gives 2048 when nonzero. */
void pointerReferenceRequest(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t pointer = word(x, kDuel47DCValuePointer);
    x.c->r[7] = pointer;
    const Reference &ref = x.at<Reference>(pointer);
    const uint32_t player = playerOf(ref) ^ flagOf(ref);
    x.c->r[3] = playerOf(ref);
    x.c->r[2] = player;
    if (x.arg(0) != player) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    x.c->r[2] = kPointerKindEleven;
    if (x.arg(1) != kPointerKindEleven) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    uint32_t card = ref.cardId;
    x.c->r[5] = card;
    x.c->r[2] = kPointerCard;
    if (card == kPointerCard) {
        card = x.at<uint16_t>(pointer - kBackStep);
        x.c->r[5] = card;
    }
    x.ret(call(x, fn::PointerRequest, site::Pointer) ? kRequestAccepted : 0);
}
/** Always 0. When the opponent of the reference's player still has a deck and the
 * table entry for the player is zero, asks the kind-5 request for (player, 5, card id, 0). */
void requestKindFiveForOpponentDeck(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t bit = playerOf(ref), opponent = 1 - bit;
    x.c->r[5] = byte2Of(ref);
    x.c->r[8] = bit;
    leaveRecordProduct(x, opponent);
    x.c->r[3] = recordOffset(opponent);
    const uint32_t deck = countOf(x, opponent, kRecordDeckCount);
    x.c->r[2] = deck;
    if (deck) {
        x.c->r[3] = bit << 2;
        const uint32_t entry = word(x, kStartKindTable + bit * 4);
        x.c->r[2] = entry;
        if (!entry) {
            x.c->r[6] = ref.cardId;
            x.c->r[5] = kKindFiveCode;
            x.c->r[7] = 0;
            x.c->r[4] = bit;
            call(x, fn::KindFiveRequest, site::KindFive);
        }
    }
    x.c->r[2] = 0;
}

// clang-format off
SwapReg rGrave({"libduel_eng.KindOrEmptyGraveyard","libduel_eng",offsetOf(0x09EDC4D4),kindOrEmptyGraveyard});
SwapReg rDeck({"libduel_eng.DeckStepAndNonEmptyDeck","libduel_eng",offsetOf(0x09EDD1DC),deckStepAndNonEmptyDeck});
SwapReg rPhase({"libduel_eng.PhaseStepGate","libduel_eng",offsetOf(0x09EDFEB0),phaseStepGate});
SwapReg rFlag({"libduel_eng.DeckKindStepAndFlaggedDeck","libduel_eng",offsetOf(0x09EE00E4),deckKindStepAndFlaggedDeck});
SwapReg rHand({"libduel_eng.HandKindStepAndEmptyHand","libduel_eng",offsetOf(0x09EE094C),handKindStepAndEmptyHand});
SwapReg rSlot({"libduel_eng.SlotWordThenStepBelowFour","libduel_eng",offsetOf(0x09EE143C),slotWordThenStepBelowFour});
SwapReg rMap({"libduel_eng.MappedIdStep","libduel_eng",offsetOf(0x09EE1700),mappedIdStep});
SwapReg rPend({"libduel_eng.KindEighteenPending","libduel_eng",offsetOf(0x09EE1780),kindEighteenPending});
SwapReg rPtr({"libduel_eng.PointerReferenceRequest","libduel_eng",offsetOf(0x09EE5A64),pointerReferenceRequest});
SwapReg rFive({"libduel_eng.RequestKindFiveForOpponentDeck","libduel_eng",offsetOf(0x09EEC3AC),requestKindFiveForOpponentDeck});
// clang-format on
} // namespace
