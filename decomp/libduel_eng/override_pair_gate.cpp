/* EU gate over the two target-override entries (09E9DFCC).
 * See docs/tf1effects/OVERRIDE_PAIR_GATE.md. */
#include "duel_data.h"
#include "native_call.h"

namespace {
using namespace duel_eng;

/* Request/override words, named by address (their meaning is not settled). */
constexpr uint32_t kExpectedA = 0x09F77E8C, kSelectorA = 0x09F77E90;
constexpr uint32_t kExpectedBBase = 0x09F77E94, kSelectorBBase = 0x09F77EA8; /* one word per zone B */
constexpr uint32_t kSkipB = 0x09F77DA8;                                     /* nonzero: entry B is not checked */
constexpr uint32_t kFieldSlotsInRecord = 0x30;
constexpr uint32_t kSlotValueOffset = 1; /* byte +1 / halfword +2 of a field slot */
constexpr uint32_t kSelectorBytes = 0x1F6C;                                 /* per-id bytes after the two player records */

uint32_t word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }

/** Nine-bit value of a field slot: bits 6..13 of the halfword at +2, doubled, plus bit 5 of the byte at +1. */
uint32_t nineBit(SwapCtx &x, uint32_t slot, uint32_t &lowBit) {
    lowBit = (x.at<uint8_t>(slot + kSlotValueOffset) >> 5) & 1;
    return (((x.at<uint16_t>(slot + kSlotValueOffset + 1) >> 6) & 0xFF) << 1) + lowBit;
}
/** Two-bit selector (bits 5..6) of the byte stored for `index`. */
uint32_t selectorByte(SwapCtx &x, uint32_t records, uint32_t index, uint32_t &raw) {
    raw = x.at<uint8_t>(records + kSelectorBytes + 1 + index * 4);
    return (raw >> 5) & 3;
}

/** 0 when both override entries (A: player `09F77DA0`, zone `09F77DBC`; B: player `09F77DA4`, zone `09F77DC0`)
 * carry the expected nine-bit value and selector, 1 otherwise. Entry B is skipped (0) when `09F77DA8` is nonzero
 * once A matched. The scratch registers the original leaves behind are reproduced. */
void overridePairGate(SwapCtx &x) {
    const uint32_t records = x.moved(kDuelPlayerRecords, kModuleBase);
    const uint32_t productA = (word(x, kTargetOverridePlayerA) & 1) * kPlayerRecordStride;
    x.c->r[3] = kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = productA;
    x.c->r[2] = records;
    x.c->r[7] = records + productA;
    const uint32_t zoneA = word(x, kTargetOverrideZoneA);
    const uint32_t expectedA = word(x, kExpectedA);
    x.c->r[6] = expectedA;
    const uint32_t slotA = records + productA + zoneA * kFieldCardSlotStride + kFieldSlotsInRecord;
    uint32_t low = 0;
    uint32_t value = nineBit(x, slotA, low);
    x.c->r[5] = low;
    x.c->r[4] = value;
    if (expectedA != value) { x.ret(1); return; }
    uint32_t raw = 0;
    const uint32_t selector = selectorByte(x, records, expectedA, raw);
    const uint32_t selectorA = word(x, kSelectorA);
    x.c->r[5] = raw;
    x.c->r[6] = selectorA;
    x.c->r[4] = selector;
    if (selectorA != selector) { x.ret(1); return; }
    x.c->r[4] = next_callbacks::upperAddress(x, offsetOf(kSkipB));
    const uint32_t skip = word(x, kSkipB);
    x.c->r[4] = skip;
    if (skip != 0) { x.ret(0); return; }
    const uint32_t zoneB = word(x, kTargetOverrideZoneB);
    const uint32_t productB = (word(x, kTargetOverridePlayerB) & 1) * kPlayerRecordStride;
    const uint32_t zoneBytes = zoneB << 2;
    x.c->r[6] = records + productB + zoneB * kFieldCardSlotStride;
    x.c->r[7] = zoneBytes;
    x.c->hi = 0;
    x.c->lo = productB;
    const uint32_t expectedB = word(x, kExpectedBBase + zoneBytes);
    x.c->r[5] = expectedB;
    const uint32_t slotB = records + productB + zoneB * kFieldCardSlotStride + kFieldSlotsInRecord;
    value = nineBit(x, slotB, low);
    x.c->r[4] = low;
    x.c->r[3] = value;
    if (expectedB != value) { x.ret(1); return; }
    const uint32_t selectorB = selectorByte(x, records, expectedB, raw);
    const uint32_t wantB = word(x, kSelectorBBase + zoneBytes);
    x.c->r[3] = wantB;
    x.ret(wantB == selectorB ? 0 : 1);
}

// clang-format off
SwapReg rOverridePairGate({"libduel_eng.OverridePairGate","libduel_eng",offsetOf(0x09E9DFCC),overridePairGate});
// clang-format on
} // namespace
