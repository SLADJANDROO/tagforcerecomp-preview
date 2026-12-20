/* Ten EU duel routines that call another function for every player and zone, search a zone list, prune an effect
 * list, or consume one pending record. See docs/tf1effects/ZONE_LOOP_FORWARDERS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t CanSelectZone = offsetOf(0x09F4E2C4), NotifyZone = offsetOf(0x09F2CDC4);
constexpr uint32_t ZoneBlocked = offsetOf(0x09E6FA0C), NotifyKind = offsetOf(0x09F62D88);
constexpr uint32_t RemoveEntry = offsetOf(0x09F442E0), CountTest = offsetOf(0x09F5153C);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCanSelect = 0x09ED7A44, AfterNotifyAll = 0x09F2CE90, AfterNotifyMonsters = 0x09F2D3D8;
constexpr uint32_t AfterZoneBlockedSide = 0x09E6FCE4, AfterZoneBlocked = 0x09E6FA50, AfterNotifyBit = 0x09F4153C, AfterNotifyOverride = 0x09F38EEC;
constexpr uint32_t AfterRemoveCode = 0x09F447B8, AfterRemoveKindCode = 0x09F44844, AfterCountTest = 0x09F520A4;
} // namespace return_site

constexpr uint32_t kPendingRecord = 0x10D0C0, kPendingFlagBit = 0x8000, kPendingPosted = 0x10D8CC;
constexpr uint32_t kPendingNotifyKind = 0x24, kPendingNotifyOverrides = 0x0F;
constexpr uint32_t kDuelModeFlagsOffset = 0x110444;
constexpr uint32_t kZoneListCount = 0x10D8E8, kZoneListFirstCard = 0x10D8EC, kZoneListStride = 4, kZoneListFirstCardBias = 0x10;
constexpr uint32_t kOverrideState = 0x10C5A0, kOverrideFlagWord = 0xA8, kOverrideStride = 20, kOverrideClearWord = 0x9C;
constexpr uint32_t kCardIdMask = 0x1FFF, kEffectKindLimit = 6, kFieldZones = 11, kMonsterZones = 5, kSelectableLimit = 2;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t entryAddress(SwapCtx &x, uint32_t index) { return x.moved(kCardEffectEntries, kModuleBase) + index * sizeof(CardEffectEntry); }
uint32_t upper(SwapCtx &x, uint32_t offset) { return next_callbacks::upperAddress(x, offset); }

/* 09ED7A18(): whether `09F4E2C4(player, zone)` is nonzero for at least two of the five monster zones of the two
 * players. */
void atLeastTwoSelectableMonsterZones(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x);
    uint32_t selectable = 0;
    x.c->r[s0] = 0;
    for (x.c->r[s2] = 0; x.c->r[s2] < 2; ++x.c->r[s2]) {
        x.c->r[a0] = x.c->r[s2];
        for (x.c->r[s1] = 0; x.c->r[s1] < kMonsterZones; ++x.c->r[s1]) {
            x.c->r[a0] = x.c->r[s2];
            x.c->r[a1] = x.c->r[s1];
            if (callStep(x, fn::CanSelectZone, return_site::AfterCanSelect) != 0) x.c->r[s0] = ++selectable;
            x.c->r[at] = x.c->r[s1] + 1 < kMonsterZones;
        }
        x.c->r[v0] = x.c->r[s2] + 1 < 2;
    }
    x.c->r[v0] = selectable < kSelectableLimit;
    x.ret(selectable >= kSelectableLimit ? 1 : 0);
}

/* The two notifying loops: `09F2CDC4(player, zone, (a1 & 0xFF) << 8 | (a0 & 0xFF), 1)` for both players and every
 * zone below `zoneCount`. */
void notifyZonesWithTag(SwapCtx &x, uint32_t zoneCount, uint32_t returnSite, bool innerCountInV1) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t low = x.arg(0) & 0xFFu;
    const uint32_t high = (x.arg(1) & 0xFFu) << 8;
    x.c->r[v0] = high | low;
    x.c->r[v1] = low;
    x.c->r[s0] = (high | low) & 0xFFFFu;
    for (x.c->r[s2] = 0; x.c->r[s2] < 2; ++x.c->r[s2]) {
        for (x.c->r[s1] = 0; x.c->r[s1] < zoneCount; ++x.c->r[s1]) {
            leaveResidue(x, {{a0, x.c->r[s2]}, {a1, x.c->r[s1]}, {a2, x.c->r[s0]}, {a3, 1}});
            callStep(x, fn::NotifyZone, returnSite);
            if (innerCountInV1) x.c->r[v1] = x.c->r[s1] + 1 < zoneCount; else x.c->r[at] = x.c->r[s1] + 1 < zoneCount;
            if (x.c->r[s1] + 1 < zoneCount) x.c->r[a0] = x.c->r[s2];
        }
        x.c->r[v1] = x.c->r[s2] + 1 < 2;
    }
}
void notifyAllZonesWithTag(SwapCtx &x) { notifyZonesWithTag(x, kFieldZones, return_site::AfterNotifyAll, false); }
void notifyMonsterZonesWithTag(SwapCtx &x) { notifyZonesWithTag(x, kMonsterZones, return_site::AfterNotifyMonsters, true); }

/* 09E6FA2C(cardId): the first index of the zone list (count at `10D8E8`) whose entry is not blocked by `09E6FA0C(index)`
 * and whose card id (low 13 bits of the halfword at `10D8EC + 4 * index`) equals `cardId`; -1 when none. */
void findUnblockedZoneListIndex(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    x.c->r[s1] = x.arg(0);
    for (x.c->r[s0] = 0; x.c->r[s0] < x.at<uint32_t>(x.addr(kZoneListCount)); ++x.c->r[s0]) {
        x.c->r[a0] = x.c->r[s0];
        x.c->r[v0] = 1;
        if (callStep(x, fn::ZoneBlocked, return_site::AfterZoneBlocked) != 0) continue;
        const uint32_t cardWord = x.at<uint16_t>(x.addr(kZoneListFirstCard) + x.c->r[s0] * kZoneListStride);
        x.c->r[v1] = x.c->r[s0] << 2;
        x.c->r[v0] = cardWord & kCardIdMask;
        if ((cardWord & kCardIdMask) == x.c->r[s1]) { x.ret(x.c->r[s0]); return; }
    }
    x.c->r[v0] = 0;
    x.ret(0xFFFFFFFFu);
}

/* 09E6FCB8(side, cardId): like 09E6FA2C, and the entry's flag (bit 5 of the byte at `+0x11` of the entry) must equal
 * `side`. */
void findUnblockedZoneListIndexForSide(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    x.c->r[s1] = x.arg(1);
    for (x.c->r[s0] = 0; x.c->r[s0] < x.at<uint32_t>(x.addr(kZoneListCount)); ++x.c->r[s0]) {
        x.c->r[a0] = x.c->r[s0];
        x.c->r[v0] = 1;
        if (callStep(x, fn::ZoneBlocked, return_site::AfterZoneBlockedSide) != 0) continue;
        const uint32_t entry = x.addr(kZoneListFirstCard) + x.c->r[s0] * kZoneListStride;
        x.c->r[v1] = entry - kZoneListFirstCardBias;
        x.c->r[v0] = x.at<uint16_t>(entry) & kCardIdMask;
        if (x.c->r[v0] != x.c->r[s1]) continue;
        x.c->r[v0] = (x.at<uint8_t>(entry + 1) >> 5) & 1u;
        if (x.c->r[v0] != x.c->r[s2]) continue;
        x.ret(x.c->r[s0]);
        return;
    }
    x.c->r[v0] = 0;
    x.ret(0xFFFFFFFFu);
}

/* 09F414CC(): sets or clears the duel mode bit numbered by the pending record's second halfword (set when the third
 * halfword is nonzero), notifies `09F62D88(0x24)` and clears the posted word. */
void applyPendingModeBit(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t bit = x.at<uint16_t>(x.addr(kPendingRecord + 2));
    const uint32_t enable = x.at<uint16_t>(x.addr(kPendingRecord + 4));
    uint32_t &modeFlags = x.at<uint32_t>(x.addr(kDuelModeFlagsOffset));
    x.c->r[v1] = bit;
    x.c->r[v0] = enable;
    if (enable != 0) {
        const uint32_t mask = 1u << (bit & 31);
        x.c->r[v0] = 1;
        x.c->r[a0] = mask;
        x.c->r[v1] = modeFlags | mask;
        modeFlags = x.c->r[v1];
        x.c->r[v0] = upper(x, kDuelModeFlagsOffset);
    } else {
        const uint32_t mask = ~(1u << (bit & 31));
        x.c->r[v0] = 1u << (bit & 31);
        x.c->r[a0] = mask;
        x.c->r[v1] = modeFlags & mask;
        modeFlags = x.c->r[v1];
        x.c->r[v0] = upper(x, kDuelModeFlagsOffset);
    }
    leaveResidue(x, {{a0, kPendingNotifyKind}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::NotifyKind, return_site::AfterNotifyBit);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

/* 09F38E78(): the pending record's first halfword gives a flag (its top bit); clears the first of the two override
 * words (20 bytes apart, at `10C5A0 + 0xA8`) that equals the flag, notifies `09F62D88(0x0F)` and clears the posted
 * word. */
void clearMatchingOverrideWord(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t flag = (x.at<uint16_t>(x.addr(kPendingRecord)) & kPendingFlagBit) != 0;
    x.c->r[v0] = flag ? kPendingFlagBit : 0;
    x.c->r[v1] = x.addr(kOverrideState);
    x.c->r[a1] = flag;
    bool cleared = false;
    for (x.c->r[a2] = 0; static_cast<int32_t>(x.c->r[a2]) < 2; ++x.c->r[a2]) {
        const uint32_t offset = x.c->r[a2] * kOverrideStride;
        x.c->r[a0] = offset;
        x.c->r[v0] = x.at<uint32_t>(x.addr(kOverrideState) + offset + kOverrideFlagWord);
        if (x.c->r[v0] != flag) continue;
        x.c->r[v0] = x.addr(kOverrideState + kOverrideClearWord) + offset;
        x.at<uint32_t>(x.c->r[v0]) = 0;
        cleared = true;
        break;
    }
    if (!cleared) x.c->r[v0] = 0;
    leaveResidue(x, {{a0, kPendingNotifyOverrides}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::NotifyKind, return_site::AfterNotifyOverride);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

/* 09F4475C(index, code, removeAll): walks the effect list from `index`; each plain-kind entry (below 6) whose first
 * halfword equals `code & 0xFFFF` is removed (`09F442E0`), the next link having been read first. Stops after the first
 * removal unless `removeAll` is nonzero. */
void removeEntriesWithCode(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(2);
    x.c->r[s0] = x.arg(1) & 0xFFFFu;
    while (x.c->r[a0] != 0) {
        const uint32_t address = entryAddress(x, x.c->r[a0]);
        const CardEffectEntry &entry = x.at<CardEffectEntry>(address);
        x.c->r[a1] = x.c->r[a0] << 3;
        x.c->r[s1] = entry.next;
        x.c->r[a1] = address;
        x.c->r[v1] = entry.kindAndFlags & 0xFu;
        x.c->r[at] = x.c->r[v1] < kEffectKindLimit;
        if (x.c->r[v1] < kEffectKindLimit) {
            x.c->r[v1] = entry.effectCode;
            if (entry.effectCode == x.c->r[s0]) {
                callStep(x, fn::RemoveEntry, return_site::AfterRemoveCode);
                if (x.c->r[s2] == 0) return;
            }
        }
        x.c->r[a0] = x.c->r[s1];
    }
}

/* 09F447E4(index, code, kind, removeAll): as above for the entries whose kind equals `kind` (not limited to plain
 * kinds). */
void removeEntriesWithKindAndCode(SwapCtx &x) {
    CallbackFrame<4, 32, 28> frame(x);
    x.c->r[s3] = x.arg(2);
    x.c->r[s2] = x.arg(3);
    x.c->r[s0] = x.arg(1) & 0xFFFFu;
    while (x.c->r[a0] != 0) {
        const uint32_t address = entryAddress(x, x.c->r[a0]);
        const CardEffectEntry &entry = x.at<CardEffectEntry>(address);
        x.c->r[s1] = entry.next;
        x.c->r[a1] = address;
        x.c->r[v1] = entry.kindAndFlags & 0xFu;
        if (x.c->r[v1] == x.c->r[s3]) {
            x.c->r[v1] = entry.effectCode;
            if (entry.effectCode == x.c->r[s0]) {
                callStep(x, fn::RemoveEntry, return_site::AfterRemoveKindCode);
                if (x.c->r[s2] == 0) return;
            }
        }
        x.c->r[a0] = x.c->r[s1];
    }
}

/* 09F52058(player, value): the number of the five indices `i` for which `09F5153C(player, value, 1 - player, i, 1)`
 * is nonzero. */
void countPassingIndices(SwapCtx &x) {
    CallbackFrame<5, 32, 28> frame(x);
    x.c->r[s4] = x.arg(0);
    x.c->r[v0] = 1;
    x.c->r[s3] = x.arg(1);
    x.c->r[s1] = 0;
    x.c->r[s0] = 1 - x.c->r[s4];
    for (x.c->r[s2] = 0; static_cast<int32_t>(x.c->r[s2]) < 5; ++x.c->r[s2]) {
        leaveResidue(x, {{a0, x.c->r[s4]}, {a1, x.c->r[s3]}, {a2, x.c->r[s0]}, {a3, x.c->r[s2]}, {t0, 1}});
        if (callStep(x, fn::CountTest, return_site::AfterCountTest) != 0) ++x.c->r[s1];
        x.c->r[at] = x.c->r[s2] + 1 < 5;
    }
    x.ret(x.c->r[s1]);
}

// clang-format off
SwapReg rTwo({"libduel_eng.AtLeastTwoSelectableMonsterZones09ED7A18","libduel_eng",offsetOf(0x09ED7A18),atLeastTwoSelectableMonsterZones});
SwapReg rAll({"libduel_eng.NotifyAllZonesWithTag09F2CE4C","libduel_eng",offsetOf(0x09F2CE4C),notifyAllZonesWithTag});
SwapReg rMonsters({"libduel_eng.NotifyMonsterZonesWithTag09F2D394","libduel_eng",offsetOf(0x09F2D394),notifyMonsterZonesWithTag});
SwapReg rList({"libduel_eng.FindUnblockedZoneListIndex09E6FA2C","libduel_eng",offsetOf(0x09E6FA2C),findUnblockedZoneListIndex});
SwapReg rListSide({"libduel_eng.FindUnblockedZoneListIndexForSide09E6FCB8","libduel_eng",offsetOf(0x09E6FCB8),findUnblockedZoneListIndexForSide});
SwapReg rModeBit({"libduel_eng.ApplyPendingModeBit09F414CC","libduel_eng",offsetOf(0x09F414CC),applyPendingModeBit});
SwapReg rOverrideWord({"libduel_eng.ClearMatchingOverrideWord09F38E78","libduel_eng",offsetOf(0x09F38E78),clearMatchingOverrideWord});
SwapReg rWithCode({"libduel_eng.RemoveEntriesWithCode09F4475C","libduel_eng",offsetOf(0x09F4475C),removeEntriesWithCode});
SwapReg rKindCode({"libduel_eng.RemoveEntriesWithKindAndCode09F447E4","libduel_eng",offsetOf(0x09F447E4),removeEntriesWithKindAndCode});
SwapReg rCount({"libduel_eng.CountPassingIndices09F52058","libduel_eng",offsetOf(0x09F52058),countPassingIndices});
// clang-format on
} // namespace
