/* EU mid-size steps that look up a card id and ask a libehsys import about it
 * (or enqueue / query around such a lookup). See docs/tf1effects/CARD_IMPORT_STEPS.md. */
#include "../common/ehsys.h"
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace nid {
constexpr uint32_t Import98E07D26 = 0x98E07D26; /* unnamed libehsys import taking a card id */
constexpr uint32_t Import747753B8 = 0x747753B8; /* unnamed libehsys import taking a card id */
constexpr uint32_t Import0A67ED6C = 0x0A67ED6C; /* unnamed libehsys import taking a card id */
constexpr uint32_t ImportA64E402F = 0xA64E402F; /* unnamed libehsys import returning an offset */
} // namespace nid
namespace fn {
constexpr uint32_t EnqueuePacket = offsetOf(0x09F38F00);
constexpr uint32_t Resolve16 = offsetOf(0x09F45FEC);
constexpr uint32_t EffectiveCardId = offsetOf(0x09F4ABF0);
constexpr uint32_t SlotStep = offsetOf(0x09F537D8);
} // namespace fn
namespace site {
constexpr uint32_t HandImport = 0x09E727E4, SlotImport = 0x09E7E7E4, HandRequestImport = 0x09E9A328, HandRequestMonster = 0x09E9A39C;
constexpr uint32_t ReferenceMonster = 0x09EDC9F0, OffsetImport = 0x09F6360C, Enqueue = 0x09EB3284;
constexpr uint32_t Resolve = 0x09EB9F80, Effective = 0x09EC3C80, SlotStep = 0x09EC5800;
} // namespace site

constexpr uint32_t kRequestRecordGlobal = 0x09F7D500;
constexpr uint32_t kOnceWord = 0x09F7BC54, kStartWord = 0x09F7D474;
constexpr uint32_t kHandSelector = 11, kExpectedHandCard = 22, kSlotSpecialCard = 6110;
constexpr uint32_t kSlotSpecialResult = 20000, kSlotBaseResult = 10000, kRequestAccepted = 2048;
constexpr uint32_t kCardIdMask = 0x1FFF, kLow16 = 0xFFFF;
constexpr uint32_t kReferenceKind = 22, kReferenceMode = 14, kHandTableOffset = 0x1F6C, kHandTableIndexMask = 0x1FF;
constexpr uint32_t kFlagOffset = 204, kEnqueueCommand = 0x23, kEnqueueFlag = 0x8000, kEnqueueKind = 11;
constexpr uint32_t kUnknownKey = 0xFFFF;

uint32_t &word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
/** Import with the argument registers as left by the caller; the return site is
 * where the original resumes. */
uint32_t callImport(SwapCtx &x, uint32_t importNid, uint32_t returnSite) {
    x.c->r[31] = x.addr(offsetOf(returnSite));
    return x.callNidKeepRegs(importNid);
}
FieldCardSlot &slotOf(SwapCtx &x, uint32_t player, uint32_t slot) {
    return x.at<FieldCardSlot>(x.moved(kFieldCardSlots, kModuleBase) + step::playerRecordOffset(player) + slot * kFieldCardSlotStride);
}
/** Card id of hand entry (index) of a player's record (low 13 bits of the entry's first halfword). */
uint32_t handCard(SwapCtx &x, uint32_t player, uint32_t index, uint32_t &halfword) {
    halfword = x.at<uint16_t>(step::playerRecordAddress(x, player) + kRecordHandUidEntries + index * sizeof(DuelCardUidEntry));
    return halfword & kCardIdMask;
}

/** Selector 11 only: the card of hand entry (arg 2) of player arg 0 is asked of
 * an import; the answer must equal 22. */
void handCardIsImportValue(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    if (x.arg(1) != kHandSelector) {
        x.c->r[2] = 0;
        x.ret(0);
        return;
    }
    uint32_t half;
    const uint32_t card = handCard(x, x.arg(0), x.arg(2), half);
    step::writeRecordProduct(x, x.arg(0));
    x.c->r[3] = step::playerRecordAddress(x, x.arg(0));
    x.c->r[2] = half;
    x.c->r[4] = card;
    x.ret(callImport(x, nid::Import98E07D26, site::HandImport) == kExpectedHandCard);
}
/** 20000 for the special slot card; otherwise 10000 minus the import's answer for the card. */
void slotCardImportDistance(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0), slot = x.arg(1);
    step::writeRecordProduct(x, player);
    const uint32_t half = slotOf(x, player, slot).cardIdAndFlags;
    x.c->r[3] = half;
    x.c->r[2] = kSlotSpecialCard;
    x.c->r[4] = half & kCardIdMask;
    if ((half & kCardIdMask) == kSlotSpecialCard) {
        x.ret(kSlotSpecialResult);
        return;
    }
    const uint32_t answer = callImport(x, nid::Import747753B8, site::SlotImport);
    x.c->r[3] = kSlotBaseResult;
    x.ret(kSlotBaseResult - answer);
}
/** Request-record gate with hand selector 11: the import decides (2048 or 0). */
template <uint32_t Import, uint32_t Site> void requestHandImportGate(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0);
    if (player == word(x, kRequestRecordGlobal)) {
        x.ret(0);
        return;
    }
    x.c->r[2] = kHandSelector;
    if (x.arg(1) != kHandSelector) {
        x.ret(0);
        return;
    }
    uint32_t half;
    const uint32_t card = handCard(x, player, x.arg(2), half);
    step::writeRecordProduct(x, player);
    x.c->r[3] = step::playerRecordAddress(x, player);
    x.c->r[2] = half;
    x.c->r[4] = card;
    x.ret(callImport(x, Import, Site) ? kRequestAccepted : 0);
}
/** Reference of kind 22 and mode 14: the card in the hand table entry named by
 * its halfword at +20 is asked of the card-is-monster import; true when nonzero. */
struct Reference {
    uint8_t unknown00[2];
    uint16_t header02;
    uint8_t unknown04[16];
    uint16_t handIndex;   /* +20 */
    uint8_t unknown22;    /* +22: bits 3..6 hold the mode */
};
static_assert(offsetof(Reference, handIndex) == 20 && offsetof(Reference, unknown22) == 22);
void referenceCardIsMonster(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const Reference &ref = x.at<Reference>(x.arg(0));
    const uint32_t kind = (ref.header02 >> 6) & 0x3F;
    x.c->r[3] = kind;
    x.c->r[2] = kReferenceKind;
    if (kind != kReferenceKind) {
        x.ret(0);
        return;
    }
    const uint32_t mode = (ref.unknown22 >> 3) & 0xF;
    x.c->r[3] = mode;
    x.c->r[2] = kReferenceMode;
    x.c->r[5] = x.arg(0) + 20;
    if (mode != kReferenceMode) {
        x.ret(0);
        return;
    }
    const uint32_t index = ref.handIndex & kHandTableIndexMask;
    x.c->r[3] = index << 2;
    const uint32_t half = x.at<uint16_t>(step::playerRecordAddress(x, 0) + kHandTableOffset + (index << 2));
    x.c->r[2] = half;
    x.c->r[4] = half & kCardIdMask;
    x.ret(callImport(x, ehsys::nid::CardIsMonster, site::ReferenceMonster) != 0);
}
/** Sets the byte (argument 0 + import answer + 204) to 1 when it is zero. */
void claimOffsetFlag(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t base = x.arg(0);
    x.c->r[16] = base;
    const uint32_t offset = callImport(x, nid::ImportA64E402F, site::OffsetImport);
    const uint32_t address = base + offset + kFlagOffset;
    x.c->r[3] = address;
    uint8_t &flag = x.at<uint8_t>(address);
    x.c->r[2] = flag;
    if (flag) {
        x.ret(0);
        return;
    }
    x.c->r[2] = 1;
    flag = 1;
    x.ret(1);
}
/** First call only (guard word `09F7BC54`): records 1 (or 2 when the player is
 * the local one) in `09F7D474` and enqueues command 0x23, with bit 15 when
 * argument 0 is nonzero. */
void enqueueCommandOnce(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t guard = word(x, kOnceWord);
    x.c->r[3] = guard;
    if (guard) return;
    word(x, kOnceWord) = 1;
    const uint32_t mark = x.arg(0) == word(x, kLocalPlayer) ? 2 : 1;
    x.c->r[3] = mark;
    word(x, kStartWord) = mark;
    const uint32_t code = (x.arg(0) ? kEnqueueFlag : 0) | kEnqueueCommand;
    x.c->r[2] = code;
    x.c->r[4] = code & kLow16;
    x.c->r[5] = kEnqueueKind;
    x.c->r[6] = 0;
    x.c->r[7] = 0;
    step::callWithReturnSite(x, fn::EnqueuePacket, site::Enqueue);
}
/** Resolves (arguments 1, 2) to a 16-bit key and compares it with the key built
 * from the reference at argument 0 (player bit and index): 1 for the unknown
 * key 0xFFFF or a match, otherwise 0. */
void resolvedKeyMatchesReference(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[16] = reference;
    x.c->r[4] = x.arg(1);
    x.c->r[5] = x.arg(2);
    x.c->r[6] = 0;
    const uint32_t result = step::callWithReturnSite(x, fn::Resolve16, site::Resolve);
    const uint32_t key = result & kLow16;
    x.c->r[5] = key;
    x.c->r[3] = kUnknownKey;
    x.c->r[2] = 1;
    if (key == kUnknownKey) {
        x.ret(1);
        return;
    }
    const uint8_t byte = x.at<uint8_t>(reference + 2);
    const uint32_t expected = ((byte & 1) | (((byte >> 1) & 0x1F) << 8)) & kLow16;
    x.c->r[4] = byte & 1;
    x.c->r[3] = expected;
    x.ret(key == expected);
}
/** The slot's second halfword group is nonzero and the effective card id of
 * (player = argument 1, slot = argument 2) equals the halfword at argument 0. */
void effectiveCardMatchesHalfword(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t player = x.arg(1), slot = x.arg(2);
    const uint32_t halfwordAt = x.arg(0);
    step::writeRecordProduct(x, player);
    x.c->r[16] = halfwordAt;
    x.c->r[4] = step::playerRecordOffset(player);
    const uint32_t group = x.moved(kFieldCardSlots, kModuleBase) + kSlotFaceUp + step::playerRecordOffset(player);
    x.c->r[3] = group;
    const uint32_t value = x.at<uint16_t>(group + slot * kFieldCardSlotStride);
    x.c->r[2] = value;
    if (!value) {
        x.ret(0);
        return;
    }
    x.c->r[4] = player;
    x.c->r[5] = slot;
    const uint32_t id = step::callWithReturnSite(x, fn::EffectiveCardId, site::Effective);
    const uint32_t expected = x.at<uint16_t>(halfwordAt);
    x.c->r[3] = expected;
    x.ret((expected ^ id) == 0);
}
/** Player (argument 1) differs from the reference's player bit and the slot
 * (argument 2) holds a card: the slot step decides (true when it returns 0). */
void slotStepReturnsZero(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t refPlayer = x.at<uint8_t>(x.arg(0) + 2) & 1;
    x.c->r[2] = refPlayer;
    if (x.arg(1) == refPlayer) {
        x.ret(0);
        return;
    }
    const uint32_t player = x.arg(1);
    x.c->r[3] = player & 1;
    step::writeRecordProduct(x, player);
    x.c->r[7] = step::playerRecordOffset(player);
    x.c->r[3] = step::playerRecordAddress(x, player);
    const uint32_t id = slotOf(x, player, x.arg(2)).cardIdAndFlags & kCardIdMask;
    x.c->r[2] = id;
    if (!id) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::SlotStep, site::SlotStep) == 0);
}

// clang-format off
SwapReg rHand({"libduel_eng.HandCardIsImportValue","libduel_eng",offsetOf(0x09E727A0),handCardIsImportValue});
SwapReg rSlot({"libduel_eng.SlotCardImportDistance","libduel_eng",offsetOf(0x09E7E78C),slotCardImportDistance});
SwapReg rGateA({"libduel_eng.RequestHandImportGateA","libduel_eng",offsetOf(0x09E9A2D4),(requestHandImportGate<nid::Import0A67ED6C, site::HandRequestImport>)});
SwapReg rGateB({"libduel_eng.RequestHandMonsterGate","libduel_eng",offsetOf(0x09E9A348),(requestHandImportGate<ehsys::nid::CardIsMonster, site::HandRequestMonster>)});
SwapReg rRef({"libduel_eng.ReferenceCardIsMonster","libduel_eng",offsetOf(0x09EDC98C),referenceCardIsMonster});
SwapReg rClaim({"libduel_eng.ClaimOffsetFlag","libduel_eng",offsetOf(0x09F635F8),claimOffsetFlag});
SwapReg rOnce({"libduel_eng.EnqueueCommand23Once","libduel_eng",offsetOf(0x09EB321C),enqueueCommandOnce});
SwapReg rKey({"libduel_eng.ResolvedKeyMatchesReference","libduel_eng",offsetOf(0x09EB9F60),resolvedKeyMatchesReference});
SwapReg rEff({"libduel_eng.EffectiveCardMatchesHalfword","libduel_eng",offsetOf(0x09EC3C2C),effectiveCardMatchesHalfword});
SwapReg rStep({"libduel_eng.SlotStepReturnsZero","libduel_eng",offsetOf(0x09EC5798),slotStepReturnsZero});
// clang-format on
} // namespace
