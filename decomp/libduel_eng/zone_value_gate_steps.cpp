/* Nine small EU duel helpers: zone-array value steps, field-spell-zone gates, a slot-occupancy step, a bounded entry
 * lookup, a reference-kind gate and an encoded-request tail wrapper.
 * See docs/tf1effects/ZONE_VALUE_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t FindZone13Index = offsetOf(0x09F4B01C);
constexpr uint32_t FindZone12Index = offsetOf(0x09F4B0A8);
constexpr uint32_t ZoneValueStep = offsetOf(0x09E8F790);
constexpr uint32_t SpellZoneStepA = offsetOf(0x09EE3B7C);
constexpr uint32_t SpellZoneStepB = offsetOf(0x09E9964C);
constexpr uint32_t OccupiedSlotStep = offsetOf(0x09F49A94);
constexpr uint32_t EntryLookup = offsetOf(0x09F65940);
constexpr uint32_t AdmitRequest = offsetOf(0x09EB5640);
constexpr uint32_t PackedLookup = offsetOf(0x09F4A214);
constexpr uint32_t Zone14EntryStep = offsetOf(0x09F2F408);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterZone13Search = 0x09E9CEDC, AfterZone13Value = 0x09E9CF34;
constexpr uint32_t AfterZone12Search = 0x09E9CF58, AfterZone12Value = 0x09E9CFB0;
constexpr uint32_t AfterSpellZoneA = 0x09F036CC, AfterSpellZoneB = 0x09F04080;
constexpr uint32_t AfterPackedLookup = 0x09F605F4, AfterZone14Entry = 0x09F60640;
constexpr uint32_t AfterOccupiedSlotStep = 0x09EE1EC8, AfterEntryLookup = 0x09F659C8;
} // namespace return_site

constexpr uint32_t kZone13Offset = 0x3A0, kZone12Offset = 0x620, kZoneEntryStride = 4; /* inside a player record */
constexpr uint32_t kRefOwnerByteOffset = 2;
constexpr uint32_t kFieldSpellSlot = static_cast<uint32_t>(kFieldSpellZone);
constexpr uint32_t kCardIdMask = 0x1FFF, kSlotHalfword04Offset = 4;
constexpr uint32_t kSpellZoneCardA = 0x175E, kSpellZoneCardB = 0x169F;
constexpr uint32_t kStepArgumentOpponent = 1, kStepArgumentMode = 3;
constexpr uint32_t kKindNibbleMask = 0xF, kKindFlagBit = 4, kKindCardMatch = 0x1598;
constexpr uint32_t kKindA = 7, kKindB = 6, kKindAlwaysTrue1 = 0xB, kKindAlwaysTrue2 = 0xA, kKindCardCheck = 2;
constexpr uint32_t kEntryCountShift = 5, kEntryCountMask = 3, kEntryTableOffset = 0x10, kEntryFlagByte = 1;
constexpr uint32_t kRequestCodeA = 0x50, kRequestCodeShift = 16, kOwnerBitShift = 31;
constexpr uint32_t kNoEntry = 0xFFFFFFFFu;
constexpr uint32_t kPackedHalfwordOffset = 0x14, kLookupKeyMask = 0x1FF, kPackedKindMatch = 0x0E, kZone14Offset = 0x710;

uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }

/* Search the player's zone array for an entry index, then hand the nine-bit value of that entry to the value step.
 * A negative index returns 0. The two entries differ in the search and the array. */
void zoneValueStep(SwapCtx &x, uint32_t search, uint32_t arrayOffset, uint32_t afterSearch, uint32_t afterValue) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t argument = x.arg(0), owner = argument & 1;
    x.c->r[s0] = argument;
    const int32_t index = static_cast<int32_t>(step::callWithReturnSite(x, search, afterSearch));
    if (index < 0) { x.ret(0); return; }
    const uint32_t slotAddress = step::playerRecordAddress(x, owner) + arrayOffset + static_cast<uint32_t>(index) * kZoneEntryStride;
    step::writeRecordProduct(x, owner);
    const SlotValueParts value = readSlotValueParts(x, slotAddress);
    leaveResidue(x, {{v0, value.shiftedUpperBits}, {v1, value.lowBit}, {a0, argument}, {a1, value.combined()}});
    x.ret(step::callWithReturnSite(x, fn::ZoneValueStep, afterValue));
}
void zone13ValueStep(SwapCtx &x) { zoneValueStep(x, fn::FindZone13Index, kZone13Offset, return_site::AfterZone13Search, return_site::AfterZone13Value); }
void zone12ValueStep(SwapCtx &x) { zoneValueStep(x, fn::FindZone12Index, kZone12Offset, return_site::AfterZone12Search, return_site::AfterZone12Value); }

/* The owner's field-spell-zone slot, as the two gates below read it. */
const FieldCardSlot &fieldSpellSlot(SwapCtx &x, uint32_t owner) {
    return x.at<FieldCardSlot>(step::playerRecordAddress(x, owner) + kFieldSlotsInRecord + kFieldSpellSlot * kFieldCardSlotStride);
}

/* For a reference: when the owner's field-spell-zone slot is occupied (its +8 halfword is nonzero) by card 0x175E, run the step. */
void spellZoneStepForCardA(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t owner = referenceOwner(x, x.arg(0));
    const FieldCardSlot &slot = fieldSpellSlot(x, owner);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a2, owner}, {v1, step::playerRecordOffset(owner)}});
    if (slot.unknown08 == 0) { x.ret(0); return; }
    const uint32_t cardBits = slot.cardIdAndFlags & kCardIdMask;
    leaveResidue(x, {{v0, kSpellZoneCardA}, {v1, cardBits}});
    if (cardBits != kSpellZoneCardA) { x.ret(0); return; }
    x.ret(step::callWithReturnSite(x, fn::SpellZoneStepA, return_site::AfterSpellZoneA));
}

/* Same gate with card 0x169F; then runs the step for the opponent. Always returns 0. */
void spellZoneStepForCardB(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t owner = referenceOwner(x, x.arg(0));
    const FieldCardSlot &slot = fieldSpellSlot(x, owner);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {a2, owner}, {v1, step::playerRecordOffset(owner)}});
    if (slot.unknown08 == 0) { x.ret(0); return; }
    const uint32_t cardBits = slot.cardIdAndFlags & kCardIdMask;
    leaveResidue(x, {{v0, kSpellZoneCardB}, {v1, cardBits}});
    if (cardBits != kSpellZoneCardB) { x.ret(0); return; }
    leaveResidue(x, {{a0, kStepArgumentOpponent - owner}, {a1, kStepArgumentOpponent}, {a2, kStepArgumentMode}});
    step::callWithReturnSite(x, fn::SpellZoneStepB, return_site::AfterSpellZoneB);
    x.ret(0);
}

/* For a reference with a nonzero `arg1`: when the slot it names (owner bit 0, slot bits 1..5 of byte +2) is occupied
 * (its +4 halfword is nonzero), run the step with `arg1` and the reference's nine-bit value; otherwise 0. */
void occupiedSlotStep(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    if (second == 0) { x.ret(0); return; }
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t slotBase = step::playerRecordAddress(x, ref.player()) + kFieldSlotsInRecord;
    const uint32_t slotAddress = slotBase + ref.slot() * kFieldCardSlotStride;
    const FieldCardSlot &slot = x.at<FieldCardSlot>(slotAddress);
    step::writeRecordProduct(x, ref.player());
    leaveResidue(x, {{t0, ownerByte}, {v1, ref.slot()}, {a2, slotBase + kSlotHalfword04Offset}, {a3, step::playerRecordOffset(ref.player())}});
    if (slot.unknown04 == 0) { x.ret(0); return; }
    leaveResidue(x, {{v0, ref.nineBitValue()}, {a0, second}, {a1, ref.nineBitValue()}});
    x.ret(step::callWithReturnSite(x, fn::OccupiedSlotStep, return_site::AfterOccupiedSlotStep));
}

/* The value at entry `index` of the table found by the lookup, or -1 when there is no entry or the index is out of range.
 * Index 0 is always in range; otherwise it must be below the two-bit count kept in the entry. */
void indexedEntryValue(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[s0] = x.arg(1);
    const uint32_t entry = step::callWithReturnSite(x, fn::EntryLookup, return_site::AfterEntryLookup);
    if (entry == 0) { x.ret(kNoEntry); return; }
    const uint32_t index = x.c->r[s0] & 0xFFFF;
    x.c->r[a0] = index;
    const uint32_t table = x.at<uint32_t>(entry + kEntryTableOffset);
    if (index != 0) {
        const uint32_t count = (x.at<uint8_t>(entry + kEntryFlagByte) >> kEntryCountShift) & kEntryCountMask;
        const bool inRange = static_cast<int32_t>(index) < static_cast<int32_t>(count);
        x.c->r[v1] = inRange;
        if (!inRange) { x.ret(kNoEntry); return; }
    }
    x.ret(table + index);
}

/* Kind nibble (low four bits of byte +2) gate: kinds 6 and 7 test flag bit 4; 10 and 11 always hold; kind 2 holds for
 * card 0x1598; everything else does not. */
void referenceKindGate(SwapCtx &x) {
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t byte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t kind = byte & kKindNibbleMask;
    x.c->r[v1] = kind;
    bool holds = false;
    switch (kind) {
    case kKindA:
    case kKindB: holds = (byte >> kKindFlagBit) & 1; break;
    case kKindAlwaysTrue1:
    case kKindAlwaysTrue2: holds = true; break;
    case kKindCardCheck: holds = x.at<uint16_t>(referenceAddress) == kKindCardMatch; break;
    default: break;
    }
    x.ret(holds);
}

/* The lookup's result packs three fields: low byte (owner in bit 0), second byte (must be 0x0E for the step to run)
 * and the upper halfword (an index into the owner's zone-14 array). For a reference whose halfword at +0x14 keys the
 * lookup, hand the reference, the low byte and the address of that zone-14 entry to the entry step. Returns 0. */
void zone14EntryForPackedResult(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t key = x.at<uint16_t>(referenceAddress + kPackedHalfwordOffset);
    leaveResidue(x, {{s0, referenceAddress}, {v0, key}, {a0, key & kLookupKeyMask}});
    const uint32_t result = step::callWithReturnSite(x, fn::PackedLookup, return_site::AfterPackedLookup);
    const uint32_t lowByte = result & 0xFF, secondByte = (result >> 8) & 0xFF, index = result >> 16;
    leaveResidue(x, {{v0, kPackedKindMatch}, {v1, secondByte}, {a0, index}, {a1, lowByte}});
    if (secondByte != kPackedKindMatch) { x.ret(0); return; }
    const uint32_t owner = lowByte & 1;
    const uint32_t record = step::playerRecordAddress(x, owner);
    const uint32_t entryBase = record + index * kZoneEntryStride;
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v0, entryBase}, {v1, record}, {a0, referenceAddress}, {a1, lowByte}, {a2, entryBase + kZone14Offset}});
    step::callWithReturnSite(x, fn::Zone14EntryStep, return_site::AfterZone14Entry);
    x.ret(0);
}

/* Encoded request: the owner bit goes to bit 31, a request code to bits 16..23 and the value halfword below. */
uint32_t encodeRequest(uint32_t owner, uint32_t code, uint32_t value) {
    return ((owner & 1) << kOwnerBitShift) | (code << kRequestCodeShift) | (value & 0xFFFF);
}
/* Only the primary entry is swapped; the sibling entry at 09E9CFE8 lies inside this function's bounds and stays generated. */
void admitRequestCodeA(SwapCtx &x) {
    const uint32_t value = x.arg(1) & 0xFFFF;
    leaveResidue(x, {{v0, value}, {v1, (x.arg(0) & 1) << kOwnerBitShift | (kRequestCodeA << kRequestCodeShift)}});
    x.ret(contextCall(x, fn::AdmitRequest, encodeRequest(x.arg(0), kRequestCodeA, x.arg(1)), 0, 0, x.arg(3)));
}

// clang-format off
SwapReg rZ13({"libduel_eng.Zone13ValueStep09E9CEC8","libduel_eng",offsetOf(0x09E9CEC8),zone13ValueStep});
SwapReg rZ12({"libduel_eng.Zone12ValueStep09E9CF44","libduel_eng",offsetOf(0x09E9CF44),zone12ValueStep});
SwapReg rSpellA({"libduel_eng.SpellZoneStepForCard175E","libduel_eng",offsetOf(0x09F03660),spellZoneStepForCardA});
SwapReg rSpellB({"libduel_eng.SpellZoneStepForCard169F","libduel_eng",offsetOf(0x09F04010),spellZoneStepForCardB});
SwapReg rOcc({"libduel_eng.OccupiedSlotStep09EE1E54","libduel_eng",offsetOf(0x09EE1E54),occupiedSlotStep});
SwapReg rEntry({"libduel_eng.IndexedEntryValue09F659B4","libduel_eng",offsetOf(0x09F659B4),indexedEntryValue});
SwapReg rKind({"libduel_eng.ReferenceKindGate09F27560","libduel_eng",offsetOf(0x09F27560),referenceKindGate});
SwapReg rPacked({"libduel_eng.Zone14EntryForPackedResult09F605D8","libduel_eng",offsetOf(0x09F605D8),zone14EntryForPackedResult});
SwapReg rReqA({"libduel_eng.AdmitRequestCode50","libduel_eng",offsetOf(0x09E9CFC0),admitRequestCodeA});
// clang-format on
} // namespace
