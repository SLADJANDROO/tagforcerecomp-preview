/* EU gates that test one field-slot reference and then ask the shared "no effect
 * 4022" predicate. See docs/tf1effects/FIELD_REF_EFFECT_GATES.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
// (reference) -> true when the referenced field card does not carry effect code
// 4022 (it asks the shared effect lookup with that code and negates the result).
constexpr uint32_t LacksEffect4022 = offsetOf(0x09ED3010);
} // namespace fn

/** Reference to one field slot: byte 2 holds the player in bit 0 and the slot in
 * bits 1..5. The other bytes are not read by these gates. */
struct FieldSlotRef {
    uint8_t unknown00[2];
    uint8_t coordinate;
};
static_assert(sizeof(FieldSlotRef) == 3);

/** Per-player record head read by one gate. */
struct PlayerRecordHead {
    uint8_t unknown00[0x10];
    uint32_t unknown10;
};
static_assert(sizeof(PlayerRecordHead) == 0x14);

// Return sites after the native calls (EU addresses, relocated by offsetOf()).
namespace site {
constexpr uint32_t UnknownSlotWordZero = 0x09EDF240;
constexpr uint32_t PreflightThenWord = 0x09EE13E0;
constexpr uint32_t StateFlagsClear = 0x09EDC1B0;
constexpr uint32_t PreflightThenRecord = 0x09EDA2C0;
constexpr uint32_t PlayerFlagClear = 0x09EE24D0;
} // namespace site

constexpr uint32_t kPlayerBit = 1;
constexpr uint32_t kSlotShift = 1;
constexpr uint32_t kSlotMask = 0x1F;
constexpr uint32_t kPlayerFlagBit19 = 1u << 19;
constexpr uint32_t kRecordWordOffset = offsetof(PlayerRecordHead, unknown10);
constexpr uint32_t kFieldSlotWord0COffset = offsetof(FieldCardSlot, unknown0C);
constexpr uint32_t kFieldSlotUnknown06Offset = offsetof(FieldCardSlot, unknown06);

struct SlotCoordinate {
    uint32_t packed;
    uint32_t player;
    uint32_t slot;

    uint32_t playerOffset() const { return step::playerRecordOffset(player); }
    uint32_t slotOffset() const { return slot * kFieldCardSlotStride; }

    uint32_t fieldBase(SwapCtx &x, uint32_t memberOffset) const {
        return x.moved(kFieldCardSlots, kModuleBase) + playerOffset() + memberOffset;
    }
};

SlotCoordinate decodeSlot(SwapCtx &x, uint32_t reference) {
    const uint32_t packed = x.at<FieldSlotRef>(reference).coordinate;
    return {packed, packed & kPlayerBit, (packed >> kSlotShift) & kSlotMask};
}

uint32_t recordsBase(SwapCtx &x) { return x.moved(kDuelPlayerRecords, kModuleBase); }

// These two checks leave the same address calculation visible to the
// effect callback. The other entries have different scratch registers.
void exposeSlotLookup(SwapCtx &x, SlotCoordinate coordinate, uint32_t base, uint32_t comparison) {
    x.c->r[8] = coordinate.packed;
    x.c->r[7] = coordinate.playerOffset();
    x.c->r[6] = base;
    x.c->r[3] = comparison;
    step::writeRecordProduct(x, coordinate.player);
    x.c->r[2] = 0;
}

// Some callers forward the full result. Only the two preflight checks
// below treat it as a boolean and read the reference again on success.
uint32_t callLacksEffect(SwapCtx &x, uint32_t reference, uint32_t returnSite) {
    x.c->r[4] = reference;
    return step::callWithReturnSite(x, fn::LacksEffect4022, returnSite);
}

// The meaning of the halfword at +6 is unresolved. A nonzero value
// short-circuits the effect check.
void unknown06ZeroThenLacksEffect(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0);
    const auto coordinate = decodeSlot(x, reference);
    const uint32_t base = coordinate.fieldBase(x, kFieldSlotUnknown06Offset);
    const auto halfword = x.at<uint16_t>(base + coordinate.slotOffset());
    exposeSlotLookup(x, coordinate, base, coordinate.slot);
    x.ret(halfword == 0 ? callLacksEffect(x, reference, site::UnknownSlotWordZero) : 0);
}

void stateFlagsClearThenLacksEffect(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0);
    const auto coordinate = decodeSlot(x, reference);
    const uint32_t base = coordinate.fieldBase(x, offsetof(FieldCardSlot, stateFlags));
    const uint32_t flags = x.at<uint32_t>(base + coordinate.slotOffset());
    constexpr uint32_t blockingFlags = (1u << 22) | (1u << 23);
    exposeSlotLookup(x, coordinate, base, (flags >> 22) & 1u);
    x.ret((flags & blockingFlags) == 0 ? callLacksEffect(x, reference, site::StateFlagsClear) : 0);
}

void playerFlagClearThenLacksEffect(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t reference = x.arg(0);
    const auto coordinate = decodeSlot(x, reference);
    const uint32_t record = step::playerRecordAddress(x, coordinate.player);
    const auto flags = x.at<DuelPlayerStateFlags>(record).flags;
    x.c->r[7] = coordinate.packed;
    x.c->r[6] = coordinate.playerOffset();
    x.c->r[3] = kPlayerRecordStride;
    step::writeRecordProduct(x, coordinate.player);
    if (flags & kPlayerFlagBit19) {
        x.ret(0);
        return;
    }

    const uint32_t base = coordinate.fieldBase(x, kFieldSlotUnknown06Offset);
    x.c->r[3] = coordinate.slotOffset();
    x.c->r[2] = 0;
    const auto halfword = x.at<uint16_t>(base + coordinate.slotOffset());
    x.ret(halfword == 0 ? callLacksEffect(x, reference, site::PlayerFlagClear) : 0);
}

void lacksEffectAndSlotWord0CNonzero(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[16] = reference;
    if (!callLacksEffect(x, reference, site::PreflightThenWord)) {
        x.ret(0);
        return;
    }

    const auto coordinate = decodeSlot(x, reference);
    const uint32_t base = coordinate.fieldBase(x, kFieldSlotWord0COffset);
    x.c->r[6] = coordinate.packed;
    x.c->r[5] = coordinate.playerOffset();
    x.c->r[4] = base;
    x.c->r[3] = coordinate.slot;
    step::writeRecordProduct(x, coordinate.player);
    x.ret(x.at<uint32_t>(base + coordinate.slotOffset()) != 0);
}

bool recordWordIsSet(SwapCtx &x, uint32_t player) {
    step::writeRecordProduct(x, player);
    return x.at<PlayerRecordHead>(step::playerRecordAddress(x, player)).unknown10 != 0;
}

void lacksEffectAndEitherRecordWordNonzero(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[16] = reference;
    if (!callLacksEffect(x, reference, site::PreflightThenRecord)) {
        x.ret(0);
        return;
    }

    const uint32_t player = decodeSlot(x, reference).player;
    x.c->r[3] = recordsBase(x) + kRecordWordOffset;
    x.c->r[4] = kPlayerRecordStride;
    x.c->r[5] = player;
    // HI/LO identify the last record inspected. Stop at the first match.
    x.ret(recordWordIsSet(x, player) || recordWordIsSet(x, 1u - player));
}

// clang-format off
SwapReg rUnknown06({"libduel_eng.FieldSlotUnknown06ZeroAndLacksEffect4022","libduel_eng",offsetOf(0x09EDF1E0),unknown06ZeroThenLacksEffect});
SwapReg rWord0C({"libduel_eng.LacksEffect4022AndSlotWord0CNonzero","libduel_eng",offsetOf(0x09EE13CC),lacksEffectAndSlotWord0CNonzero});
SwapReg rStateFlags({"libduel_eng.FieldSlotStateFlagsClearAndLacksEffect4022","libduel_eng",offsetOf(0x09EDC144),stateFlagsClearThenLacksEffect});
SwapReg rRecordWord({"libduel_eng.LacksEffect4022AndEitherRecordWordNonzero","libduel_eng",offsetOf(0x09EDA2AC),lacksEffectAndEitherRecordWordNonzero});
SwapReg rPlayerFlag({"libduel_eng.PlayerFlag19ClearAndLacksEffect4022","libduel_eng",offsetOf(0x09EE2450),playerFlagClearThenLacksEffect});
// clang-format on
} // namespace
