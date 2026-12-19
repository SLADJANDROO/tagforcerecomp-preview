/* Shared view of the packed card references and field slots used by the EU command steps.
 * A reference names a field slot (player, slot index) and carries the nine-bit value the slot
 * must still hold, so a stale reference can be told from a live one. */
#pragma once
#include "duel_data.h"
#include "native_call.h"

namespace duel_eng {

/** Packed reference as the originals read it (6 bytes). */
struct PackedReference {
    uint16_t cardId;
    uint16_t playerSlotKind; /* bit 0 player, bits 1..5 slot, bits 6..11 kind */
    uint16_t valueAndFlags;  /* bit 2 flag, bits 6..14 nine-bit value */

    uint32_t player() const { return playerSlotKind & 1; }
    uint32_t slot() const { return (playerSlotKind >> 1) & 0x1F; }
    uint32_t kind() const { return (playerSlotKind >> 6) & 0x3F; }
    uint32_t nineBitValue() const { return (valueAndFlags >> 6) & 0x1FF; }
    bool flagSet() const { return (valueAndFlags >> 2) & 1; }
};
static_assert(sizeof(PackedReference) == 6);

constexpr uint32_t kFieldSlotsInRecord = 0x30; /* first field slot inside a player record */

/** A field slot and the nine-bit value stored in it
 * (`bits 6..13 of the halfword at +2`, doubled, plus `bit 5 of the byte at +1`). */
struct FieldSlotView {
    uint32_t recordProduct; /* player * record stride, also what HI/LO hold after locating the record */
    uint32_t record;        /* address of the player's record */
    uint32_t slotAddress;   /* address of the field slot */
    uint32_t lowBit;
    uint32_t nineBitValue;
};
inline FieldSlotView viewFieldSlot(SwapCtx &x, uint32_t player, uint32_t slot) {
    FieldSlotView view{};
    view.recordProduct = (player & 1) * kPlayerRecordStride;
    view.record = x.moved(kDuelPlayerRecords, kModuleBase) + view.recordProduct;
    view.slotAddress = view.record + kFieldSlotsInRecord + slot * kFieldCardSlotStride;
    view.lowBit = (x.at<uint8_t>(view.slotAddress + 1) >> 5) & 1;
    view.nineBitValue = (((x.at<uint16_t>(view.slotAddress + 2) >> 6) & 0xFF) << 1) + view.lowBit;
    return view;
}
/** Halfword at +8 of a field slot; the command steps only act when it is nonzero. */
inline uint16_t slotHalfword08(SwapCtx &x, const FieldSlotView &view) { return x.at<uint16_t>(view.slotAddress + 8); }
/** Halfword at +6 of a field slot. */
inline uint16_t slotHalfword06(SwapCtx &x, const FieldSlotView &view) { return x.at<uint16_t>(view.slotAddress + 6); }

} // namespace duel_eng
