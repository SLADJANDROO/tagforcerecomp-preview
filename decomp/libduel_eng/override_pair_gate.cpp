/* EU gate over the two target-override entries (09E9DFCC).
 * See docs/tf1effects/OVERRIDE_PAIR_GATE.md. */
#include "duel_data.h"
#include "native_call.h"
#include "slot_value.h"

namespace {
using namespace duel_eng;

/* Request/override words, named by address (their meaning is not settled). */
constexpr uint32_t kExpectedA = 0x09F77E8C, kSelectorA = 0x09F77E90;
constexpr uint32_t kExpectedBBase = 0x09F77E94, kSelectorBBase = 0x09F77EA8; /* one word per zone B */
constexpr uint32_t kSkipB = 0x09F77DA8;                                     /* nonzero: entry B is not checked */
constexpr uint32_t kFieldSlotsInRecord = kFieldCardSlots - kDuelPlayerRecords;
constexpr uint32_t kSelectorBytes = 0x1F6C;                                 /* per-id bytes after the two player records */

uint32_t word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }

// The selector occupies bits 5..6 of byte 1 in each four-byte entry.
// Entry A also leaves the entire byte in r5, even on a mismatch.
uint32_t readSelectorByte(SwapCtx &x, uint32_t records, uint32_t index) {
    constexpr uint32_t entryStride = 4;
    return x.at<uint8_t>(records + kSelectorBytes + index * entryStride + 1);
}

uint32_t decodeSelector(uint32_t selectorByte) {
    return (selectorByte >> 5) & 3;
}

// Return 1 on the first mismatch. A uses one expected pair, B uses
// zone-indexed expectations and can be skipped only after A matches.
// Keep the two register sequences separate: their early exits differ.
void overridePairGate(SwapCtx &x) {
    const uint32_t records = x.moved(kDuelPlayerRecords, kModuleBase);
    const uint32_t playerOffsetA = (word(x, kTargetOverridePlayerA) & 1) * kPlayerRecordStride;
    x.c->r[3] = kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = playerOffsetA;
    x.c->r[2] = records;
    x.c->r[7] = records + playerOffsetA;
    const uint32_t zoneA = word(x, kTargetOverrideZoneA);
    const uint32_t expectedA = word(x, kExpectedA);
    x.c->r[6] = expectedA;
    const uint32_t slotA = records + playerOffsetA + zoneA * kFieldCardSlotStride + kFieldSlotsInRecord;
    const auto valueA = readSlotValueParts(x, slotA);
    x.c->r[5] = valueA.lowBit;
    x.c->r[4] = valueA.combined();
    if (expectedA != valueA.combined()) {
        x.ret(1);
        return;
    }

    const uint32_t rawSelectorA = readSelectorByte(x, records, expectedA);
    const uint32_t actualSelectorA = decodeSelector(rawSelectorA);
    const uint32_t expectedSelectorA = word(x, kSelectorA);
    x.c->r[5] = rawSelectorA;
    x.c->r[6] = expectedSelectorA;
    x.c->r[4] = actualSelectorA;
    if (expectedSelectorA != actualSelectorA) {
        x.ret(1);
        return;
    }

    x.c->r[4] = next_callbacks::upperAddress(x, offsetOf(kSkipB));
    const uint32_t skip = word(x, kSkipB);
    x.c->r[4] = skip;
    if (skip != 0) {
        x.ret(0);
        return;
    }

    const uint32_t zoneB = word(x, kTargetOverrideZoneB);
    const uint32_t playerOffsetB = (word(x, kTargetOverridePlayerB) & 1) * kPlayerRecordStride;
    const uint32_t zoneWordOffset = zoneB * 4u;
    x.c->r[6] = records + playerOffsetB + zoneB * kFieldCardSlotStride;
    x.c->r[7] = zoneWordOffset;
    x.c->hi = 0;
    x.c->lo = playerOffsetB;
    const uint32_t expectedB = word(x, kExpectedBBase + zoneWordOffset);
    x.c->r[5] = expectedB;
    const uint32_t slotB = records + playerOffsetB + zoneB * kFieldCardSlotStride + kFieldSlotsInRecord;
    const auto valueB = readSlotValueParts(x, slotB);
    x.c->r[4] = valueB.lowBit;
    x.c->r[3] = valueB.combined();
    if (expectedB != valueB.combined()) {
        x.ret(1);
        return;
    }

    const uint32_t actualSelectorB = decodeSelector(readSelectorByte(x, records, expectedB));
    const uint32_t expectedSelectorB = word(x, kSelectorBBase + zoneWordOffset);
    x.c->r[3] = expectedSelectorB;
    x.ret(expectedSelectorB == actualSelectorB ? 0 : 1);
}

// clang-format off
SwapReg rOverridePairGate({"libduel_eng.OverridePairGate","libduel_eng",offsetOf(0x09E9DFCC),overridePairGate});
// clang-format on
} // namespace
