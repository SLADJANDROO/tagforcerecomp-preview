/* Ten EU routines of the duel engine that call no other function: three card-id classifiers, scans over the two
 * chain tables, and walks over the effect lists of the field-card slots that look for, rewrite or fill in the packed
 * source tag (low byte player, high byte zone) kept in the first halfword of kind-6-and-up entries.
 * See docs/tf1effects/SOURCE_TAG_AND_CHAIN_SCANS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "duel_data.h"
#include "scratch_residue.h"
#include "slot_value.h"

namespace {
using namespace duel_eng;

/* MIPS temporaries 4..6 (registers 12..14), which `scratch_residue.h` does not name. */
constexpr Reg t4 = static_cast<Reg>(12), t5 = static_cast<Reg>(13), t6 = static_cast<Reg>(14);

constexpr uint32_t kChainRecordsCount = 0x09F78670, kChainTailRecords = kChainRecords + 0x300, kChainTailCount = 0x09F78660;
constexpr uint32_t kChainEntryStride = 24, kChainOwnerByteOffset = 2, kChainValueOffset = 4;
constexpr uint32_t kSlotsInRecord = 0x30, kSlotEffectHeadOffset = 0x0A;
constexpr uint32_t kSpecialEffectHeads = kDuelSpecialState + 0xCE, kSpecialEntryStride = 20;
constexpr uint32_t kCardIdMask = 0x1FFF, kEffectKindLimit = 6, kEffectKindSourceOnly = 10;
constexpr uint32_t kFlaggedKindA = 6, kFlaggedKindB = 7, kFlaggedKindBit = 4;
constexpr uint32_t kNotFoundPacked = 0xFFFF, kFieldZones = 11;

uint32_t recordBase(SwapCtx &x) { return x.moved(kDuelPlayerRecords, kModuleBase); }
uint32_t playerOffset(uint32_t player) { return (player & 1u) * kPlayerRecordStride; }
uint32_t entryAddress(SwapCtx &x, uint32_t index) { return x.moved(kCardEffectEntries, kModuleBase) + index * sizeof(CardEffectEntry); }
uint32_t slotAddress(SwapCtx &x, uint32_t player, uint32_t zone) { return recordBase(x) + playerOffset(player) + kSlotsInRecord + zone * kFieldCardSlotStride; }
void setProduct(SwapCtx &x, uint32_t player) { x.c->hi = 0; x.c->lo = playerOffset(player); }
uint32_t globalWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t globalByte(SwapCtx &x, uint32_t address) { return x.at<uint8_t>(x.moved(address, kModuleBase)); }

/* 09F4A608(value): packed `(zone << 8) | player` of the first occupied field slot (player 0 first, zones 0..10)
 * whose nine-bit value equals `value`, or 0xFFFFFFFF. */
void findFieldSlotByNineBitValue(SwapCtx &x) {
    const uint32_t wanted = x.arg(0);
    uint32_t player = 0, zone = 0, slot = 0, lowBit = 0, answer = 0xFFFFFFFFu, lastPlayer = 0, lastZone = 0;
    bool anyOccupied = false;
    for (; player < 2; ++player) {
        setProduct(x, player);
        for (zone = 0; zone < kFieldZones; ++zone) {
            slot = slotAddress(x, player, zone);
            lastPlayer = player;
            lastZone = zone;
            if ((x.at<uint16_t>(slot) & kCardIdMask) == 0) continue;
            const SlotValueParts parts = readSlotValueParts(x, slot);
            lowBit = parts.lowBit;
            anyOccupied = true;
            if (parts.combined() == wanted) { answer = (zone << 8) | player; break; }
        }
        if (answer != 0xFFFFFFFFu) break;
    }
    const uint32_t record = recordBase(x) + playerOffset(lastPlayer);
    leaveResidue(x, {{a3, recordBase(x)}, {t0, kPlayerRecordStride}, {t1, zone}, {t2, player}, {a2, record},
                     {a1, record + lastZone * kFieldCardSlotStride}, {at, answer != 0xFFFFFFFFu ? 1u : 0u}});
    if (anyOccupied) leaveResidue(x, {{v1, lowBit}});
    if (answer != 0xFFFFFFFFu) leaveResidue(x, {{v1, player}});
    x.ret(answer);
}

/* 09F4DA90(player): the number of occupied field zones of `player`, plus one for each of the two target overrides
 * (when duel mode bit 0 is set) that names this player and carries a card. */
void countFieldCardsAndOverrides(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    setProduct(x, player);
    uint32_t count = 0;
    for (uint32_t zone = 0; zone < kFieldZones; ++zone) {
        if ((x.at<uint16_t>(slotAddress(x, player, zone)) & kCardIdMask) != 0) ++count;
    }
    uint32_t last = globalWord(x, kDuelModeFlags) & 1u;
    if (last != 0) {
        last = globalWord(x, kTargetOverridePlayerA);
        if (player == last) {
            last = x.at<uint16_t>(x.moved(kTargetOverrideCardA, kModuleBase)) & kCardIdMask;
            if (last != 0) ++count;
        }
        last = globalWord(x, kTargetOverridePlayerB);
        if (player == last) {
            last = x.at<uint16_t>(x.moved(kTargetOverrideCardB, kModuleBase)) & kCardIdMask;
            if (last != 0) ++count;
        }
    }
    leaveResidue(x, {{a1, recordBase(x) + playerOffset(player)}, {a2, kFieldZones}, {at, 0}, {v1, last}});
    x.ret(count);
}

/* A chain-table record names (owner bit, slot in bits 1..5 of its byte at +2, nine-bit value in bits 6..14 of its
 * halfword at +4). */
bool chainRecordNames(SwapCtx &x, uint32_t record, uint32_t owner, uint32_t slot, uint32_t value) {
    const uint32_t ownerAndSlot = x.at<uint8_t>(record + kChainOwnerByteOffset);
    if ((ownerAndSlot & 1u) != owner) return false;
    if (((ownerAndSlot >> 1) & 0x1Fu) != slot) return false;
    return ((x.at<uint16_t>(record + kChainValueOffset) >> 6) & 0x1FFu) == value;
}

/* 09F2449C(owner, slot, value): 1 when a record of the tail chain table (signed count) or of the chain records
 * (unsigned count) names this owner, slot and value; otherwise 0. */
void referenceInChainTables(SwapCtx &x) {
    const uint32_t owner = x.arg(0), slot = x.arg(1), value = x.arg(2);
    const uint32_t tail = x.moved(kChainTailRecords, kModuleBase), chain = x.moved(kChainRecords, kModuleBase);
    const int32_t tailCount = int32_t(globalWord(x, kChainTailCount));
    const uint32_t chainCount = globalWord(x, kChainRecordsCount);
    uint32_t record = 0, count = uint32_t(tailCount), index = 0;
    bool visited = false, found = false;
    for (; int32_t(index) < tailCount && !found; ) {
        record = tail + index * kChainEntryStride;
        visited = true;
        if (chainRecordNames(x, record, owner, slot, value)) found = true; else ++index;
    }
    if (!found) {
        count = chainCount;
        for (index = 0; index < chainCount && !found; ) {
            record = chain + index * kChainEntryStride;
            visited = true;
            if (chainRecordNames(x, record, owner, slot, value)) found = true; else ++index;
        }
    }
    leaveResidue(x, {{t0, chain}, {t1, count}, {t2, index}});
    if (visited) leaveResidue(x, {{a3, record}, {v1, x.at<uint8_t>(record + kChainOwnerByteOffset)}});
    x.ret(found ? 1 : 0);
}

/* The entry-list walkers below read the head index of a slot's effect list and follow `next` links. */
uint32_t slotEffectHead(SwapCtx &x, uint32_t player, uint32_t zone) { return x.at<uint16_t>(slotAddress(x, player, zone) + kSlotEffectHeadOffset); }
CardEffectEntry &entryAt(SwapCtx &x, uint32_t index) { return x.at<CardEffectEntry>(entryAddress(x, index)); }
bool entryHasSourceTag(const CardEffectEntry &entry, uint32_t low, uint32_t high) {
    return (entry.effectCode & 0xFFu) == low && ((entry.effectCode >> 8) & 0xFFu) == high;
}

/* 09F45194(old, new): every kind-6-and-up entry of every occupied field slot (both players, zones 0..10) whose
 * first halfword equals `old & 0xFFFF` gets `new` stored in that halfword. */
void retagEffectSources(SwapCtx &x) {
    const uint32_t oldTag = x.arg(0) & 0xFFFFu, newTag = x.arg(1);
    /* The last values of four scratch registers depend on where the walk ended, so they are followed alongside. */
    uint32_t slotRegister = x.c->r[t4], entryAddressRegister = x.c->r[t5], nextRegister = x.c->r[t6], scratch = x.c->r[t3];
    for (uint32_t player = 0; player < 2; ++player) {
        setProduct(x, player);
        for (uint32_t zone = 0; zone < kFieldZones; ++zone) {
            slotRegister = slotAddress(x, player, zone) - kSlotsInRecord;
            scratch = x.at<uint16_t>(slotRegister + kSlotsInRecord) & kCardIdMask;
            if (scratch == 0) continue;
            for (nextRegister = x.at<uint16_t>(slotRegister + kSlotsInRecord + kSlotEffectHeadOffset); nextRegister != 0;) {
                CardEffectEntry &entry = entryAt(x, nextRegister);
                entryAddressRegister = entryAddress(x, nextRegister);
                nextRegister = entry.next;
                scratch = (entry.kindAndFlags & 0xFu) < kEffectKindLimit;
                if (scratch != 0) continue;
                slotRegister = (entry.effectCode >> 8) & 0xFFu;
                scratch = entry.effectCode & 0xFFu;
                if (entry.effectCode == oldTag) entry.effectCode = uint16_t(newTag);
            }
        }
    }
    leaveResidue(x, {{a0, recordBase(x)}, {a2, kPlayerRecordStride}, {a3, (oldTag >> 8) & 0xFFu}, {t0, oldTag & 0xFFu},
                     {t1, kFieldZones}, {t2, 2}, {v1, 0}, {at, 0}, {t3, scratch}, {t4, slotRegister}, {t5, entryAddressRegister}, {t6, nextRegister}});
}

/* 09F4590C(low, high, player, zone): whether the slot's effect list has an entry tagged with this source whose kind
 * is 10 or more, or is 6 or 7 with bit 4 of its kind byte set. */
void hasSourceTaggedEntry(SwapCtx &x) {
    const uint32_t low = x.arg(0), high = x.arg(1), player = x.arg(2), zone = x.arg(3);
    setProduct(x, player);
    uint32_t index = slotEffectHead(x, player, zone), next = index, eligibleRegister = 0, highRegister = 0, entryRegister = 0;
    bool visited = false, found = false;
    while (index != 0 && !found) {
        const CardEffectEntry &entry = entryAt(x, index);
        const uint32_t kind = entry.kindAndFlags & 0xFu;
        bool eligible = kind >= kEffectKindSourceOnly;
        if ((kind == kFlaggedKindA || kind == kFlaggedKindB) && ((entry.kindAndFlags >> kFlaggedKindBit) & 1u) != 0) eligible = true;
        visited = true;
        entryRegister = entryAddress(x, index);
        eligibleRegister = eligible;
        highRegister = eligible ? (entry.effectCode >> 8) & 0xFFu : kind;
        next = entry.next;
        if (eligible && entryHasSourceTag(entry, low, high)) found = true;
        index = next;
    }
    leaveResidue(x, {{t0, 7}, {a2, 1}, {a3, 6}, {t2, recordBase(x)}, {t4, next},
                     {v1, recordBase(x) + kSlotEffectHeadOffset + kSlotsInRecord + playerOffset(player)}});
    if (visited) leaveResidue(x, {{t1, entryRegister}, {t3, eligibleRegister}, {v1, highRegister}});
    x.ret(found ? 1 : 0);
}

/* 09F45C28(low, high): the two target overrides, A first, each own an effect list; the first kind-6-and-up entry
 * tagged with this source decides, and the answer is that override's packed `(zone << 8) | player` bytes. 0xFFFF
 * when none matches. */
void findOverrideForSourceTag(SwapCtx &x) {
    const uint32_t low = x.arg(0), high = x.arg(1);
    const uint32_t overridePlayers[2] = {kTargetOverridePlayerA, kTargetOverridePlayerB};
    const uint32_t overrideZones[2] = {kTargetOverrideZoneA, kTargetOverrideZoneB};
    uint32_t side = 0, next = 0, shadow = x.c->r[v1];
    uint32_t answer = kNotFoundPacked;
    for (; side < 2 && answer == kNotFoundPacked; ++side) {
        next = x.at<uint16_t>(x.moved(kSpecialEffectHeads + side * kSpecialEntryStride, kModuleBase));
        while (next != 0) {
            const CardEffectEntry &entry = entryAt(x, next);
            const bool plain = (entry.kindAndFlags & 0xFu) < kEffectKindLimit;
            shadow = plain ? entryAddress(x, next) : (entry.effectCode >> 8) & 0xFFu;
            const uint32_t following = entry.next;
            if (!plain && entryHasSourceTag(entry, low, high)) {
                answer = (globalByte(x, overridePlayers[side]) | (globalByte(x, overrideZones[side]) << 8)) & 0xFFFFu;
                shadow = globalByte(x, overridePlayers[side]);
                next = following;
                break;
            }
            next = following;
        }
        if (answer != kNotFoundPacked) break;
    }
    leaveResidue(x, {{a2, recordBase(x)}, {a3, x.moved(kDuelSpecialState, kModuleBase)}, {t0, side}, {t1, next}, {v1, shadow}});
    x.ret(answer);
}

/* 09F450D8(.., .., index, kind, value): gives entry `index` the kind `kind` and `value`. Kind 0 is stored as 1 with
 * a cleared first halfword and cleared flags. An entry that was kind 6 or more and becomes a plain kind (below 6)
 * takes the card id of the field slot its source tag names. */
void setEffectEntryKind(SwapCtx &x) {
    const uint32_t index = x.arg(2), requestedKind = x.arg(3), value = x.arg(4);
    CardEffectEntry &entry = entryAt(x, index);
    uint32_t kind = requestedKind;
    const bool wasSourceKind = (entry.kindAndFlags & 0xFu) >= kEffectKindLimit;
    if (requestedKind == 0) {
        entry.kindAndFlags &= 0x0Fu;
        entry.effectCode = 0;
        kind = 1;
        leaveResidue(x, {{a3, kind}});
    } else if (wasSourceKind) {
        const bool becomesPlain = int32_t(requestedKind) < int32_t(kEffectKindLimit); /* a signed compare in the original */
        leaveResidue(x, {{at, becomesPlain ? 1u : 0u}});
        if (becomesPlain) {
            const uint32_t tag = entry.effectCode;
            setProduct(x, tag);
            entry.effectCode = x.at<uint16_t>(slotAddress(x, tag, (tag >> 8) & 0xFFu)) & kCardIdMask;
        }
    }
    const uint32_t before = entry.kindAndFlags;
    entry.kindAndFlags = uint8_t((before & 0xF0u) | (kind & 0xFu));
    entry.value = uint16_t(value);
    leaveResidue(x, {{v1, entryAddress(x, index)}, {t1, recordBase(x)}, {a0, entry.kindAndFlags}, {a1, kind & 0xFu}, {a2, before}});
}

/* 09EABC4C(cardId): an amount for fourteen card ids, otherwise 0. */
void lookupCardIdAmount(SwapCtx &x) {
    static const struct { uint32_t cardId, amount; } kAmounts[] = {
        {0x1692, 500}, {0x1691, 800}, {0x1690, 500}, {0x168F, 500}, {0x168E, 500}, {0x168D, 900}, {0x168C, 500},
        {0x1639, 1000}, {0x151A, 500}, {0x13F9, 500}, {0x13F4, 1000}, {0x1360, 700}, {0x134A, 100}, {0x1381, 2000}};
    uint32_t result = 0;
    for (const auto &entry : kAmounts) {
        if (x.arg(0) == entry.cardId) { result = entry.amount; break; }
    }
    x.ret(result);
}

/* 09E8E568(cardId): group 1 for eleven card ids, 2 for three, 3 for one, otherwise 0. */
void classifyCardIdGroup(SwapCtx &x) {
    static const uint32_t kGroupOne[] = {0x16E4, 0x16CB, 0x16C9, 0x18B4, 0x16C8, 0x16C7, 0x16C5, 0x1487, 0x1486, 0x1485, 0x1484};
    static const uint32_t kGroupTwo[] = {0x19CA, 0x16C6, 0x1483};
    const uint32_t cardId = x.arg(0);
    uint32_t group = 0;
    for (uint32_t id : kGroupOne) if (cardId == id) group = 1;
    for (uint32_t id : kGroupTwo) if (cardId == id) group = 2;
    if (cardId == 0x1466) group = 3;
    x.ret(group);
}

/* 09E6F1E0(cardId, flagA, flagB): 1 for nine always-true ids and 0x1B2A; `flagA == 0` for four ids; `flagA == 0 &&
 * flagB != 0` for seven ids; otherwise 0. */
void cardIdAllowedByFlags(SwapCtx &x) {
    static const uint32_t kAlways[] = {0x1B2A, 0x1AAA, 0x19FE, 0x197F, 0x17C5, 0x13E3, 0x12A2, 0x1946, 0x16F9, 0x14A5};
    static const uint32_t kWhenFirstClear[] = {0x1969, 0x1968, 0x1966, 0x1965};
    static const uint32_t kWhenFirstClearSecondSet[] = {0x1799, 0x1794, 0x1793, 0x1655, 0x1653, 0x11BC, 0x1175};
    const uint32_t cardId = x.arg(0), flagA = x.arg(1), flagB = x.arg(2);
    uint32_t result = 0;
    for (uint32_t id : kAlways) if (cardId == id) result = 1;
    for (uint32_t id : kWhenFirstClear) if (cardId == id) result = flagA == 0;
    for (uint32_t id : kWhenFirstClearSecondSet) if (cardId == id) result = flagA == 0 && flagB != 0;
    x.ret(result);
}

// clang-format off
SwapReg rSlotValue({"libduel_eng.FindFieldSlotByNineBitValue09F4A608","libduel_eng",offsetOf(0x09F4A608),findFieldSlotByNineBitValue});
SwapReg rOverrides({"libduel_eng.CountFieldCardsAndOverrides09F4DA90","libduel_eng",offsetOf(0x09F4DA90),countFieldCardsAndOverrides});
SwapReg rChainRef({"libduel_eng.ReferenceInChainTables09F2449C","libduel_eng",offsetOf(0x09F2449C),referenceInChainTables});
SwapReg rRetag({"libduel_eng.RetagEffectSources09F45194","libduel_eng",offsetOf(0x09F45194),retagEffectSources});
SwapReg rTagged({"libduel_eng.HasSourceTaggedEntry09F4590C","libduel_eng",offsetOf(0x09F4590C),hasSourceTaggedEntry});
SwapReg rOverride({"libduel_eng.FindOverrideForSourceTag09F45C28","libduel_eng",offsetOf(0x09F45C28),findOverrideForSourceTag});
SwapReg rKind({"libduel_eng.SetEffectEntryKind09F450D8","libduel_eng",offsetOf(0x09F450D8),setEffectEntryKind});
SwapReg rAmount({"libduel_eng.LookupCardIdAmount09EABC4C","libduel_eng",offsetOf(0x09EABC4C),lookupCardIdAmount});
SwapReg rGroup({"libduel_eng.ClassifyCardIdGroup09E8E568","libduel_eng",offsetOf(0x09E8E568),classifyCardIdGroup});
SwapReg rFlags({"libduel_eng.CardIdAllowedByFlags09E6F1E0","libduel_eng",offsetOf(0x09E6F1E0),cardIdAllowedByFlags});
// clang-format on
} // namespace
