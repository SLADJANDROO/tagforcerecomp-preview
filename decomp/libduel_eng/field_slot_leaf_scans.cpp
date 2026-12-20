/* Ten EU leaf routines of the duel engine that scan small guest tables: the chain records, a sorted lookup table, a
 * text buffer, the card-effect lists hanging off field-card slots, the hand and the five monster zones, plus one flag
 * writer and one record appender. See docs/tf1effects/FIELD_SLOT_LEAF_SCANS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "duel_data.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;

/* Data the routines read, written as the EU addresses and moved to the running module copy where used. */
constexpr uint32_t kChainEntryCount = 0x09F78670;      /* word: number of 24-byte entries at kChainRecords */
constexpr uint32_t kChainEntryStride = 24, kChainEntryValueOffset = 4;
constexpr uint32_t kSortedTable = 0x09F7748C;          /* 24-byte entries ordered by a ten-bit key in their first halfword */
constexpr uint32_t kSortedTableStride = 24, kSortedTableLastIndex = 0x28, kSortedKeyMask = 0x3FF;
constexpr uint32_t kHandMatchCardIds = 0x09F762F0;     /* 25 halfword card ids searched for in the hand */
constexpr uint32_t kHandMatchCount = 25;
constexpr uint32_t kRecordLog = 0x09F788C8;            /* 0x100 eight-byte records of four halfwords */
constexpr uint32_t kRecordLogCount = 0x09F790C8, kRecordLogCapacity = 0x100, kRecordLogStride = 8;
constexpr uint32_t kSlotsInRecord = 0x30;
constexpr uint32_t kSlotEffectHeadInRecord = 0x3A;     /* slot +0x0A; slots start at record +0x30 */
constexpr uint32_t kSlotStateInRecord = 0x40;          /* slot +0x10 */
constexpr uint32_t kSlotUnknown06InRecord = 0x36, kSlotUnknown08InRecord = 0x38;
constexpr uint32_t kRecordHandCountOffset = 0x0C, kHandUidEntriesOffset = 0x120, kCardIdMask = 0x1FFF;
constexpr uint32_t kEffectKindThirteen = 0xD, kEffectKindLimit = 6, kNoSourceResult = 0xFFFF;
constexpr uint32_t kMonsterZoneTotal = 5;
constexpr uint8_t kNewline = '\n';

/* What `lui` leaves for an address once the module is relocated: its high half, rounded for the signed low half. */
uint32_t upperHalf(uint32_t address) { return (address + 0x8000u) & 0xFFFF0000u; }
uint32_t recordBase(SwapCtx &x) { return x.moved(kDuelPlayerRecords, kModuleBase); }
uint32_t entryAddress(SwapCtx &x, uint32_t index) { return x.moved(kCardEffectEntries, kModuleBase) + index * sizeof(CardEffectEntry); }
uint32_t slotRecordOffset(uint32_t player, uint32_t slot) { return (player & 1u) * kPlayerRecordStride + slot * kFieldCardSlotStride; }

/* Registers the entry walkers leave after looking at one effect entry. */
struct EntryVisit {
    uint32_t address = 0, kind = 0, rawKind = 0, code = 0, value = 0, next = 0;
};
EntryVisit visitEntry(SwapCtx &x, uint32_t index) {
    const uint32_t address = entryAddress(x, index);
    const CardEffectEntry &entry = x.at<CardEffectEntry>(address);
    return {address, uint32_t(entry.kindAndFlags & 0xFu), entry.kindAndFlags, entry.effectCode, entry.value, entry.next};
}

/* 09ECF788(value): 1 when one of the chain records has `value` in bits 6..14 of its halfword at +4, else 0. */
void chainHasEntryWithValue(SwapCtx &x) {
    const uint32_t wanted = x.arg(0);
    const uint32_t count = x.at<uint32_t>(x.moved(kChainEntryCount, kModuleBase));
    const uint32_t table = x.moved(kChainRecords, kModuleBase);
    uint32_t index = 0;
    bool found = false;
    for (; index < count && !found; ) {
        const uint32_t half = x.at<uint16_t>(table + index * kChainEntryStride + kChainEntryValueOffset);
        if (((half >> 6) & 0x1FFu) == wanted) found = true; else ++index;
    }
    leaveResidue(x, {{a1, count}, {a2, index}, {v1, table}});
    x.ret(found ? 1 : 0);
}

/* 09F4645C(head, effectCode, kind): number of entries in the effect list that have this code and exactly this kind
 * (a kind below 6). */
void countEffectEntriesOfKind(SwapCtx &x) {
    const uint32_t wantedCode = x.arg(1), wantedKind = x.arg(2);
    uint32_t index = x.arg(0), count = 0;
    EntryVisit last;
    bool visited = false;
    while (index != 0) {
        last = visitEntry(x, index);
        visited = true;
        if (last.kind < kEffectKindLimit && last.code == wantedCode && last.kind == wantedKind) ++count;
        index = last.next;
    }
    leaveResidue(x, {{t1, recordBase(x)}, {a0, 0}});
    if (visited) {
        leaveResidue(x, {{t0, last.address}, {a3, last.kind}, {at, last.kind < kEffectKindLimit ? 1u : 0u},
                         {v1, last.kind < kEffectKindLimit ? last.code : last.rawKind}});
    }
    x.ret(count);
}

/* 09EB18A8(dest, capacity, cursor): copies text from `*cursor` into `dest` up to and including a newline or up to the
 * end of the text, terminates it and advances `*cursor`. Returns the number of bytes copied. When `capacity - 1`
 * bytes are copied without reaching a line end it returns 0 and leaves `*cursor` untouched. */
void readTextLine(SwapCtx &x) {
    const uint32_t dest = x.arg(0), limit = x.arg(1) - 1, cursorAddress = x.arg(2);
    uint32_t text = x.at<uint32_t>(cursorAddress), copied = 0;
    uint32_t pending = 0;
    leaveResidue(x, {{t1, text}, {a3, limit}, {a1, kNewline}});
    for (;;) {
        const int8_t ch = x.at<int8_t>(text);
        if (ch == 0) break;
        pending = dest + copied;
        x.at<uint8_t>(pending) = uint8_t(ch);
        ++copied;
        const bool full = !(static_cast<int32_t>(copied) < static_cast<int32_t>(limit));
        ++text;
        leaveResidue(x, {{t0, pending}, {t1, text}, {v0, copied}});
        if (full) {
            leaveResidue(x, {{v1, 0}});
            x.ret(0);
            return;
        }
        const int8_t previous = x.at<int8_t>(text - 1);
        leaveResidue(x, {{v1, uint32_t(int32_t(previous))}});
        if (previous == int8_t(kNewline)) break;
    }
    x.at<uint8_t>(dest + copied) = 0;
    x.at<uint32_t>(cursorAddress) = text;
    leaveResidue(x, {{v1, dest + copied}, {t1, text}, {a1, kNewline}, {a3, limit}});
    x.ret(copied);
}

/* 09F65940(key): binary search of the 41 sorted 24-byte entries at `kSortedTable` for ten-bit key `key & 0xFFFF`;
 * returns the entry's address or 0. */
void findSortedEntry(SwapCtx &x) {
    const uint32_t wanted = x.arg(0) & 0xFFFFu;
    const uint32_t table = x.moved(kSortedTable, kModuleBase);
    int32_t low = 0, high = int32_t(kSortedTableLastIndex);
    uint32_t mid = 0, key = 0, answer = 0;
    bool anyProbe = false;
    while (low <= high) {
        mid = uint32_t((low + high) / 2);
        const uint32_t entry = table + mid * kSortedTableStride;
        key = x.at<uint16_t>(entry) & kSortedKeyMask;
        anyProbe = true;
        if (key == wanted) { answer = entry; break; }
        if (key < wanted) low = int32_t(mid) + 1; else high = int32_t(mid) - 1;
    }
    leaveResidue(x, {{a0, table}, {a2, wanted}, {a3, uint32_t(high)}, {t0, uint32_t(low)}, {at, answer != 0 ? 0u : 1u}});
    if (anyProbe) leaveResidue(x, {{a1, mid}, {v1, key}});
    x.ret(answer);
}

/* 09F45F74(player, slot): the first halfword of the first kind-13 entry in the slot's effect list (kinds 10 and up keep
 * a packed source player/zone there), or 0xFFFF when there is none. */
void getKindThirteenSource(SwapCtx &x) {
    const uint32_t player = x.arg(0), slot = x.arg(1);
    const uint32_t offset = slotRecordOffset(player, slot);
    x.c->hi = 0;
    x.c->lo = (player & 1u) * kPlayerRecordStride;
    uint32_t index = x.at<uint16_t>(recordBase(x) + kSlotEffectHeadInRecord + offset);
    EntryVisit last;
    bool visited = false;
    uint32_t answer = kNoSourceResult;
    while (index != 0) {
        last = visitEntry(x, index);
        visited = true;
        if (last.kind == kEffectKindThirteen) { answer = last.code; break; }
        index = last.next;
    }
    leaveResidue(x, {{a0, x.c->lo}, {a1, recordBase(x)}, {a2, index}, {v1, recordBase(x) + kSlotEffectHeadInRecord + (player & 1u) * kPlayerRecordStride}});
    if (visited) leaveResidue(x, {{a0, last.address}, {v1, last.kind}, {a2, last.next}, {v0, kEffectKindThirteen}});
    x.ret(answer);
}

/* 09E724FC(player): index in the player's hand of the first card, searching the 25 card ids of `kHandMatchCardIds`
 * in order, whose id equals that card id; -1 when none is in the hand. */
void findHandIndexOfListedCard(SwapCtx &x) {
    const uint32_t record = recordBase(x) + (x.arg(0) & 1u) * kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = (x.arg(0) & 1u) * kPlayerRecordStride;
    const uint32_t ids = x.moved(kHandMatchCardIds, kModuleBase);
    uint32_t listed = 0, handCount = 0, found = 0xFFFFFFFFu, handIndex = 0, handCard = 0, listedId = 0, listedAddress = 0;
    bool counted = false, compared = false;
    for (; listed < kHandMatchCount && found == 0xFFFFFFFFu; ++listed) {
        handCount = x.at<uint32_t>(record + kRecordHandCountOffset);
        counted = true;
        listedAddress = ids + listed * 2;
        for (handIndex = 0; handIndex < handCount; ++handIndex) {
            handCard = x.at<uint16_t>(record + kHandUidEntriesOffset + handIndex * 4) & kCardIdMask;
            listedId = x.at<uint16_t>(listedAddress);
            compared = true;
            if (handCard == listedId) { found = handIndex; break; }
        }
        if (found != 0xFFFFFFFFu) break;
    }
    leaveResidue(x, {{t0, record}, {a3, ids}, {t1, listed}});
    if (counted) leaveResidue(x, {{a1, handCount}, {a2, listedAddress}, {v1, found != 0xFFFFFFFFu ? listedId : 0u}});
    if (compared) leaveResidue(x, {{a0, handCard}});
    x.ret(found);
}

/* 09F46A50(player, slot, effectCode): sum of the 16-bit values of the entries in the slot's effect list that have this
 * code and a kind below 6. */
void sumEffectValuesForCode(SwapCtx &x) {
    const uint32_t player = x.arg(0), slot = x.arg(1), wantedCode = x.arg(2);
    x.c->hi = 0;
    x.c->lo = (player & 1u) * kPlayerRecordStride;
    uint32_t index = x.at<uint16_t>(recordBase(x) + kSlotEffectHeadInRecord + slotRecordOffset(player, slot));
    uint32_t sum = 0;
    EntryVisit last;
    bool visited = false;
    while (index != 0) {
        last = visitEntry(x, index);
        visited = true;
        if (last.kind < kEffectKindLimit && last.code == wantedCode) sum += last.value;
        index = last.next;
    }
    const uint32_t playerHeads = recordBase(x) + kSlotEffectHeadInRecord + (player & 1u) * kPlayerRecordStride;
    leaveResidue(x, {{a0, playerHeads}, {v1, playerHeads + slot * kFieldCardSlotStride}, {a1, recordBase(x)}, {a3, 0}});
    if (visited) {
        leaveResidue(x, {{at, last.kind < kEffectKindLimit ? 1u : 0u}, {a0, last.address}, {v1, last.kind >= kEffectKindLimit ? last.kind : (last.code == wantedCode ? last.value : last.code)}});
    }
    x.ret(sum);
}

/* 09F43844(player, slot, bit, set): sets or clears bit `bit` of the slot's state word at +0x10. */
void writeSlotStateBit(SwapCtx &x) {
    const uint32_t player = x.arg(0), slot = x.arg(1), bit = x.arg(2), set = x.arg(3);
    const uint32_t offset = slotRecordOffset(player, slot);
    const uint32_t stateAddress = recordBase(x) + kSlotStateInRecord + offset;
    const uint32_t mask = 1u << (bit & 31);
    const uint32_t product = (player & 1u) * kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = product;
    uint32_t &state = x.at<uint32_t>(stateAddress);
    if (set != 0) {
        state |= mask;
        leaveResidue(x, {{v1, state}, {a3, mask}});
    } else {
        state &= ~mask;
        leaveResidue(x, {{v1, state}, {a3, ~mask}});
    }
    leaveResidue(x, {{a0, stateAddress}, {a2, product}});
}

/* 09F38FD8(a, b, c, d): appends the four halfwords to the record log unless its 0x100 records are used up. */
void appendRecordToLog(SwapCtx &x) {
    const uint32_t countAddress = x.moved(kRecordLogCount, kModuleBase);
    const uint32_t count = x.at<uint32_t>(countAddress);
    leaveResidue(x, {{v1, count}, {at, count < kRecordLogCapacity ? 1u : 0u}});
    if (count >= kRecordLogCapacity) return;
    const uint32_t log = x.moved(kRecordLog, kModuleBase) + count * kRecordLogStride;
    for (uint32_t field = 0; field < 4; ++field) x.at<uint16_t>(log + field * 2) = uint16_t(x.arg(field));
    x.at<uint32_t>(countAddress) = count + 1;
    leaveResidue(x, {{v1, upperHalf(x.moved(kRecordLogCount, kModuleBase))}, {a0, count + 1},
                     {a1, count * kRecordLogStride}, {t0, count * kRecordLogStride}});
}

/* 09F4DD80(player, requireLive, requireClear): number of the player's five monster zones that hold a card and
 * where (requireLive == 0 or the slot's +8 halfword is nonzero) and (requireClear == 0 or its +6 halfword is zero). */
void countMonsterZonesMatching(SwapCtx &x) {
    const uint32_t player = x.arg(0), requireLive = x.arg(1), requireClear = x.arg(2);
    const uint32_t record = recordBase(x) + (player & 1u) * kPlayerRecordStride;
    x.c->hi = 0;
    x.c->lo = (player & 1u) * kPlayerRecordStride;
    uint32_t count = 0, zone = 0, liveOk = 0, clearOk = 0, slotBase = 0;
    bool anyOccupied = false;
    for (; zone < kMonsterZoneTotal; ++zone) {
        slotBase = record + zone * kFieldCardSlotStride;
        if ((x.at<uint16_t>(slotBase + kSlotsInRecord) & kCardIdMask) == 0) continue;
        anyOccupied = true;
        liveOk = requireLive == 0 || x.at<uint16_t>(slotBase + kSlotUnknown08InRecord) != 0;
        clearOk = requireClear == 0 || x.at<uint16_t>(slotBase + kSlotUnknown06InRecord) == 0;
        if (liveOk && clearOk) ++count;
    }
    leaveResidue(x, {{t0, record}, {t3, zone}, {a0, 1}, {a3, slotBase}, {v1, 0}});
    if (anyOccupied) leaveResidue(x, {{t1, clearOk}, {t2, liveOk}});
    x.ret(count);
}

// clang-format off
SwapReg rChain({"libduel_eng.ChainHasEntryWithValue09ECF788","libduel_eng",offsetOf(0x09ECF788),chainHasEntryWithValue});
SwapReg rCount({"libduel_eng.CountEffectEntriesOfKind09F4645C","libduel_eng",offsetOf(0x09F4645C),countEffectEntriesOfKind});
SwapReg rLine({"libduel_eng.ReadTextLine09EB18A8","libduel_eng",offsetOf(0x09EB18A8),readTextLine});
SwapReg rSorted({"libduel_eng.FindSortedEntry09F65940","libduel_eng",offsetOf(0x09F65940),findSortedEntry});
SwapReg rKind13({"libduel_eng.GetKindThirteenSource09F45F74","libduel_eng",offsetOf(0x09F45F74),getKindThirteenSource});
SwapReg rHand({"libduel_eng.FindHandIndexOfListedCard09E724FC","libduel_eng",offsetOf(0x09E724FC),findHandIndexOfListedCard});
SwapReg rSum({"libduel_eng.SumEffectValuesForCode09F46A50","libduel_eng",offsetOf(0x09F46A50),sumEffectValuesForCode});
SwapReg rBit({"libduel_eng.WriteSlotStateBit09F43844","libduel_eng",offsetOf(0x09F43844),writeSlotStateBit});
SwapReg rLog({"libduel_eng.AppendRecordToLog09F38FD8","libduel_eng",offsetOf(0x09F38FD8),appendRecordToLog});
SwapReg rZones({"libduel_eng.CountMonsterZonesMatching09F4DD80","libduel_eng",offsetOf(0x09F4DD80),countMonsterZonesMatching});
// clang-format on
} // namespace
