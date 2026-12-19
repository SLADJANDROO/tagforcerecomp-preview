/* EU callers of the shared "may target" predicate that check a field slot or
 * the target-override state first. See docs/tf1effects/TARGET_GATE_CALLERS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
// (reference, player, zone) -> nonzero when the predicate accepts. Upstream
// inventory label "May target?"; its body is not part of this change.
constexpr uint32_t MayTargetFieldSlot = offsetOf(0x09F538AC);
} // namespace fn

/** Target reference as these callers read it. Bit 0 of byte 2 holds the player
 * and bits 6..11 of the halfword at +2 a six-bit kind; the read at +20 depends
 * on the kind. Everything else is unmapped. */
struct TargetRef {
    uint8_t unknown00[2];
    uint16_t header02;
    uint8_t unknown04[16];
    uint16_t half14;
    uint16_t unknown16;
};
static_assert(sizeof(TargetRef) == 24 && offsetof(TargetRef, half14) == 20);

constexpr uint32_t kDuelSpecialStateWord08 = kDuelSpecialState + 8; // unmapped
constexpr uint32_t kCardIdMask = 0x1FFF;
constexpr uint32_t kMonsterSlotLimit = 5; // signed, exclusive
constexpr uint32_t kKindShift = 6, kKindMask = 0x3F;
constexpr uint32_t kOppositeSideKind = 18, kSameSideKind = 15;

namespace site {
constexpr uint32_t SlotThenPredicate = 0x09EBD3A0;
constexpr uint32_t RefSlotPredicate = 0x09EB9E68;
constexpr uint32_t SlotRefPredicate = 0x09EC44DC;
constexpr uint32_t OverrideKindA = 0x09ED4354;
constexpr uint32_t OverrideKindB = 0x09ED6A00;
} // namespace site

uint32_t specialUpper(SwapCtx &x) { return next_callbacks::upperAddress(x, offsetOf(kDuelSpecialState)); }
uint32_t specialWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t playerOf(SwapCtx &x, uint32_t ref) { return x.at<TargetRef>(ref).header02 & 1; }

/** Reads the card id of (side, slot) leaving the registers the originals leave
 * in r2, r3, r7 and HI/LO from the player-stride multiply. */
uint32_t slotCardId(SwapCtx &x, uint32_t side, uint32_t slot) {
    const uint32_t playerOffset = step::playerRecordOffset(side);
    const uint32_t firstSlot = x.moved(kFieldCardSlots, kModuleBase) + playerOffset;
    const auto &card = x.at<FieldCardSlot>(firstSlot + slot * kFieldCardSlotStride);
    const uint32_t id = card.cardIdAndFlags & kCardIdMask;
    step::writeRecordProduct(x, side);
    x.c->r[7] = playerOffset;
    x.c->r[3] = step::playerRecordAddress(x, side);
    x.c->r[2] = id;
    return id;
}

bool mayTarget(SwapCtx &x, uint32_t reference, uint32_t player, uint32_t zone, uint32_t returnSite) {
    x.c->r[4] = reference;
    x.c->r[5] = player;
    x.c->r[6] = zone;
    return step::callWithReturnSite(x, fn::MayTargetFieldSlot, returnSite) != 0;
}

// Native code compares a signed slot against 5 without a lower bound.
bool belowMonsterLimit(uint32_t slot) {
    return static_cast<int32_t>(slot) < static_cast<int32_t>(kMonsterSlotLimit);
}

// Short-circuit order matters. Reading a slot changes HI/LO and scratch
// registers even if a later check rejects the target.
void targetOccupiedMonster(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0), player = x.arg(1), slot = x.arg(2);
    x.ret(belowMonsterLimit(slot) &&
          slotCardId(x, player, slot) != 0 &&
          mayTarget(x, reference, player, slot, site::SlotThenPredicate));
}

void targetOpponentMonster(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0), player = x.arg(1), slot = x.arg(2);
    x.ret(playerOf(x, reference) != player &&
          belowMonsterLimit(slot) &&
          slotCardId(x, player, slot) != 0 &&
          mayTarget(x, reference, player, slot, site::RefSlotPredicate));
}

void targetReferencePlayersMonster(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0), player = x.arg(1), slot = x.arg(2);
    if (slotCardId(x, player, slot) == 0 || playerOf(x, reference) != player || !belowMonsterLimit(slot)) {
        x.ret(0);
        return;
    }
    x.c->r[2] = 1; // The last signed comparison is visible to the predicate.
    x.ret(mayTarget(x, reference, player, slot, site::SlotRefPredicate));
}

uint32_t referenceKind(SwapCtx &x, uint32_t reference) {
    const auto &target = x.at<TargetRef>(reference);
    return (target.header02 >> kKindShift) & kKindMask;
}

bool mayTargetOverride(SwapCtx &x, uint32_t reference, uint32_t player, uint32_t returnSite) {
    x.c->r[2] = specialUpper(x);
    const uint32_t zone = specialWord(x, kTargetOverrideZoneA);
    return mayTarget(x, reference, player, zone, returnSite);
}

// Kind 18 requires the full word at +20 before consulting the opposite side.
void targetOppositeOverride(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0);
    const uint32_t kind = referenceKind(x, reference);
    x.c->r[3] = kind;
    if (kind != kOppositeSideKind || x.at<uint32_t>(reference + offsetof(TargetRef, half14)) == 0) {
        x.ret(0);
        return;
    }

    const uint32_t overridePlayer = specialWord(x, kTargetOverridePlayerA);
    const uint32_t player = playerOf(x, reference);
    x.c->r[5] = overridePlayer;
    x.c->r[3] = player;
    x.ret(overridePlayer == 1u - player &&
          mayTargetOverride(x, reference, overridePlayer, site::OverrideKindA));
}

// Kind 15 checks only the low halfword at +20. Read it after the predicate,
// which can change the reference while it runs.
void targetSameSideOverride(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[16] = reference + offsetof(TargetRef, half14);
    const uint32_t kind = referenceKind(x, reference);
    x.c->r[3] = kind;
    if (kind != kSameSideKind) {
        x.ret(0);
        return;
    }

    const uint32_t overridePlayer = specialWord(x, kTargetOverridePlayerA);
    x.c->r[5] = overridePlayer;
    x.ret(overridePlayer == playerOf(x, reference) &&
          specialWord(x, kDuelSpecialStateWord08) != 0 &&
          mayTargetOverride(x, reference, overridePlayer, site::OverrideKindB) &&
          x.at<TargetRef>(reference).half14 != 0);
}

// clang-format off
SwapReg rSlot({"libduel_eng.MayTargetOccupiedMonsterSlot","libduel_eng",offsetOf(0x09EBD33C),targetOccupiedMonster});
SwapReg rRefSlot({"libduel_eng.MayTargetOppositeOccupiedMonsterSlot","libduel_eng",offsetOf(0x09EB9DF0),targetOpponentMonster});
SwapReg rSlotRef({"libduel_eng.MayTargetOccupiedMonsterSlotOfReferencePlayer","libduel_eng",offsetOf(0x09EC4464),targetReferencePlayersMonster});
SwapReg rKindA({"libduel_eng.MayTargetOverrideKind18","libduel_eng",offsetOf(0x09ED42F0),targetOppositeOverride});
SwapReg rKindB({"libduel_eng.MayTargetOverrideKind15","libduel_eng",offsetOf(0x09ED6998),targetSameSideOverride});
// clang-format on
} // namespace
