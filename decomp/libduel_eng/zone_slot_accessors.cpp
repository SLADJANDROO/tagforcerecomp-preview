/* EU accessors over a (player, zone, index) slot reference and one card-id gate.
 * See docs/tf1effects/ZONE_SLOT_ACCESSORS.md. */
#include "duel_data.h"
#include "native_call.h"
#include "slot_value.h"

namespace {
using namespace duel_eng;

constexpr uint32_t kFirstArrayZone = 11, kLastArrayZone = 15;
/* Offsets inside a player record of the word-strided slot arrays for zones 11..15. */
constexpr uint32_t kArrayOffsets[] = {0x120, 0x620, 0x3A0, 0x710, 0xA80};
constexpr uint32_t kArrayStride = 4;
constexpr uint32_t kFirstOverrideIndex = 11; /* indices from here on belong to the override pair */
constexpr uint32_t kCardIdMask = 0x1FFF;
constexpr uint32_t kFieldSlotsInRecord = kFieldCardSlots - kDuelPlayerRecords; /* first field slot inside a player record */

/** Where a (player, zone, index) reference resolves to. */
struct SlotLocation {
    enum Kind { ZoneArray, FieldSlot, Override } kind;
    uint32_t address;  /* guest address of the first halfword of the slot */
    uint32_t record;   /* player record address (not meaningful for Override) */
};

/** Leaves the registers the originals leave behind and returns the slot. The
 * index is advanced by the zone first when the zone is not one of 11..15. */
SlotLocation locate(SwapCtx &x, uint32_t player, uint32_t zone, uint32_t index) {
    const uint32_t records = x.moved(kDuelPlayerRecords, kModuleBase);
    if (zone >= kFirstArrayZone && zone <= kLastArrayZone) {
        const uint32_t playerOffset = (player & 1) * kPlayerRecordStride;
        const uint32_t record = records + playerOffset;
        x.c->r[4] = playerOffset;
        x.c->r[3] = record;
        x.c->hi = 0;
        x.c->lo = playerOffset;
        return {SlotLocation::ZoneArray, record + kArrayOffsets[zone - kFirstArrayZone] + index * kArrayStride, record};
    }
    index += zone;
    x.c->r[6] = index;
    const bool inField = static_cast<int32_t>(index) < static_cast<int32_t>(kFirstOverrideIndex);
    x.c->r[1] = inField;
    if (inField) {
        const uint32_t playerOffset = (player & 1) * kPlayerRecordStride;
        const uint32_t record = records + playerOffset;
        x.c->r[4] = playerOffset;
        x.c->r[3] = record;
        x.c->hi = 0;
        x.c->lo = playerOffset;
        return {SlotLocation::FieldSlot, record + kFieldSlotsInRecord + index * kFieldCardSlotStride, record};
    }
    const bool first = player == x.at<uint32_t>(x.moved(kTargetOverridePlayerA, kModuleBase)) &&
                       zone == x.at<uint32_t>(x.moved(kTargetOverrideZoneA, kModuleBase));
    return {SlotLocation::Override, x.moved(first ? kTargetOverrideCardA : kTargetOverrideCardB, kModuleBase), 0};
}

/** Card id (low 13 bits of the slot's first halfword). */
void slotCardId(SwapCtx &x) {
    const SlotLocation slot = locate(x, x.arg(0), x.arg(1), x.arg(2));
    x.ret(x.at<uint16_t>(slot.address) & kCardIdMask);
}

/** Nine-bit value: bit 5 of the byte at +1 (bit 13 of the first halfword) is the
 * low bit, bits 6..13 of the halfword at +2 are the upper eight. */
void slotNineBitValue(SwapCtx &x) {
    const SlotLocation slot = locate(x, x.arg(0), x.arg(1), x.arg(2));
    const auto value = readSlotValueParts(x, slot.address);
    x.c->r[3] = value.lowBit;
    x.ret(value.combined());
}

constexpr uint32_t kHalfword06Offset = 6;
/** Zones 11..15 have no such field (0). Other zones read the halfword at +6 of
 * the field slot, or of the override entry. */
void slotHalfword06(SwapCtx &x) {
    const uint32_t player = x.arg(0), zone = x.arg(1), index = x.arg(2);
    if (zone >= kFirstArrayZone && zone <= kLastArrayZone) {
        if (zone == kFirstArrayZone) x.c->r[2] = 0; /* the first zone's delay slot loads the result */
        x.ret(0);
        return;
    }
    const SlotLocation slot = locate(x, player, zone, index);
    /* The original folds the +6 into the record base it keeps in r3. */
    if (slot.kind == SlotLocation::FieldSlot) x.c->r[3] = slot.record + kHalfword06Offset + kFieldSlotsInRecord;
    x.ret(x.at<uint16_t>(slot.address + kHalfword06Offset));
}

/* Card ids the gate accepts unconditionally. */
constexpr uint16_t kAlwaysListed[] = {
    0x1992, 0x150A, 0x1636, 0x17A6, 0x166C, 0x15EE, 0x150B, 0x1468, 0x140E, 0x134A, 0x1322, 0x130C, 0x1302, 0x10F4, 0x1284, 0x1281,
    0x1310, 0x172C, 0x1657, 0x10A6, 0x1639, 0x14A4, 0x129A, 0x1855, 0x1770, 0x1598, 0x1596, 0x14AC, 0x1441, 0x1437, 0x12AC, 0x147C};
constexpr uint16_t kListedWhenNoFlag[] = {0x1645, 0x185C, 0x1522, 0x1466}; /* accepted only when argument 1 is zero */

void cardIdListed(SwapCtx &x) {
    const uint32_t id = x.arg(0);
    // Conditional entries take precedence if the lists ever overlap.
    for (const uint16_t entry : kListedWhenNoFlag) {
        if (entry == id) {
            x.ret(x.arg(1) == 0);
            return;
        }
    }
    for (const uint16_t entry : kAlwaysListed) {
        if (entry == id) {
            x.ret(1);
            return;
        }
    }
    x.ret(0);
}

// clang-format off
SwapReg rSlotCardId({"libduel_eng.ZoneSlotCardId","libduel_eng",offsetOf(0x09F42FA8),slotCardId});
SwapReg rSlotNine({"libduel_eng.ZoneSlotNineBitValue","libduel_eng",offsetOf(0x09F43150),slotNineBitValue});
SwapReg rSlotHalf({"libduel_eng.FieldSlotHalfword06","libduel_eng",offsetOf(0x09F433A0),slotHalfword06});
SwapReg rListed({"libduel_eng.CardIdListedGate","libduel_eng",offsetOf(0x09E72150),cardIdListed});
// clang-format on
} // namespace
