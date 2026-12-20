/* Ten EU duel routines built around a packed reference: seven walk every zone of both players, test the reference
 * against each zone with `09EB4778` and notify another step for the zones that pass; three evaluate or search with it.
 * See docs/tf1effects/REFERENCE_ZONE_NOTIFIERS.md.
 *
 * Each routine reads like its behaviour; the register writes that only reproduce scratch residue are kept next to the
 * loop counters they belong to. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ReferenceMatchesZone = offsetOf(0x09EB4778);
constexpr uint32_t NotifyZoneCode = offsetOf(0x09F2CCE4), CommandSlotKeyed = offsetOf(0x09F30A80);
constexpr uint32_t NotifyTurnZone = offsetOf(0x09F2E210), NotifyZoneKind = offsetOf(0x09F30770);
constexpr uint32_t ReferenceValue = offsetOf(0x09EC72B8), ReferenceTest = offsetOf(0x09ED2DCC);
constexpr uint32_t RecordMatch = offsetOf(0x09E7C420), TableFallback = offsetOf(0x09E881A4);
constexpr uint32_t OwnerValue = offsetOf(0x09F54D0C), ApplyToOpponent = offsetOf(0x09F2A7EC);
} // namespace fn
namespace return_site {
constexpr uint32_t Match2 = 0x09EEAB14, Notify2 = 0x09EEAB38, Match3 = 0x09EFE790, Notify3 = 0x09EFE7B4;
constexpr uint32_t Match5 = 0x09F0825C, Notify5 = 0x09F08280, Match5Owner = 0x09EF8158, Notify5Owner = 0x09EF8180;
constexpr uint32_t MatchKeyed = 0x09F61808, NotifyKeyed = 0x09F61824, MatchTurn = 0x09F08C10, NotifyTurn = 0x09F08C28;
constexpr uint32_t MatchKind = 0x09EFE98C, NotifyKind = 0x09EFE9A4, AfterValue = 0x09ED3070, AfterTest = 0x09ED3094;
constexpr uint32_t AfterRecordMatch = 0x09E7C82C, AfterFallback = 0x09E7C850, AfterOwnerValue = 0x09EE80E0, AfterApply = 0x09EE80F8;
} // namespace return_site

constexpr uint32_t kMonsterZones = 5, kFieldZones = 11, kPlayers = 2;
constexpr uint32_t kTurnWord = 0x111C60, kLastReference = 0x10C384;
constexpr uint32_t kRecordTable = 0xFE1C0, kRecordTableEntries = 0x101;
constexpr uint32_t kKeyedFirst = 2, kKeyedSecond = 0x1A90, kNotifyKindArg = 1;
constexpr uint32_t kSkippedKind = 0x23;
constexpr uint32_t kCardValueOwnerBased = 0x19D0, kCardValueTwo = 0x1744, kCardValueFive = 0x11D8;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }

/* Registers of one zone walk: the reference, the player counter and the zone counter, and which scratch register
 * receives the "more zones" comparison of the original. */
struct Walk {
    Reg reference, counter, zone;
    uint32_t zoneCount;
    uint32_t matchSite;
    Reg innerFlag;
};

/* Both players, every zone below `zoneCount`: `onMatch` runs when `09EB4778(reference, player, zone)` is nonzero. The
 * 11-zone walks pass the player as `turn word ^ counter` in `player`. The routines return 0. */
template <class OnMatch>
void walkZones(SwapCtx &x, const Walk &w, bool xorWithTurn, Reg player, OnMatch onMatch) {
    for (x.c->r[w.counter] = 0; x.c->r[w.counter] < kPlayers; ++x.c->r[w.counter]) {
        x.c->r[w.zone] = 0;
        if (xorWithTurn) {
            x.c->r[v0] = x.at<uint32_t>(x.addr(kTurnWord));
            x.c->r[player] = x.c->r[v0] ^ x.c->r[w.counter];
        } else {
            x.c->r[player] = x.c->r[w.counter];
        }
        for (; x.c->r[w.zone] < w.zoneCount; ++x.c->r[w.zone]) {
            x.c->r[a0] = x.c->r[w.reference];
            x.c->r[a1] = x.c->r[player];
            x.c->r[a2] = x.c->r[w.zone];
            if (callStep(x, fn::ReferenceMatchesZone, w.matchSite) != 0) onMatch();
            x.c->r[w.innerFlag] = x.c->r[w.zone] + 1 < w.zoneCount;
            if (x.c->r[w.zone] + 1 < w.zoneCount) x.c->r[a0] = x.c->r[w.reference];
        }
        x.c->r[v0] = x.c->r[w.counter] + 1 < kPlayers;
    }
    x.ret(0);
}

/* `09F2CCE4(reference, player, zone, card id, code, owner)` for each matching monster zone. The routines differ in
 * `code` (2, 3 or 5), in the flag register of their loop, and in whether `owner` (bit 0 of the byte at +2) is passed. */
void notifyMatchingMonsterZones(SwapCtx &x, uint32_t code, bool passOwner, Reg flag, uint32_t matchSite, uint32_t notifySite) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    walkZones(x, {s2, s1, s0, kMonsterZones, matchSite, flag}, false, s1, [&] {
        const uint32_t reference = x.c->r[s2];
        if (passOwner) x.c->r[v0] = x.at<uint8_t>(reference + 2);
        x.c->r[a3] = x.at<PackedReference>(reference).cardId;
        x.c->r[a0] = reference;
        x.c->r[a1] = x.c->r[s1];
        x.c->r[t1] = passOwner ? (x.c->r[v0] & 1u) : 0;
        x.c->r[a2] = x.c->r[s0];
        x.c->r[t0] = code;
        callStep(x, fn::NotifyZoneCode, notifySite);
    });
}
void notifyMatchingZonesCode2(SwapCtx &x) { notifyMatchingMonsterZones(x, 2, false, v0, return_site::Match2, return_site::Notify2); }
void notifyMatchingZonesCode3(SwapCtx &x) { notifyMatchingMonsterZones(x, 3, false, at, return_site::Match3, return_site::Notify3); }
void notifyMatchingZonesCode5(SwapCtx &x) { notifyMatchingMonsterZones(x, 5, false, at, return_site::Match5, return_site::Notify5); }
void notifyMatchingZonesCode5Owner(SwapCtx &x) { notifyMatchingMonsterZones(x, 5, true, at, return_site::Match5Owner, return_site::Notify5Owner); }

/* 09F617D8(reference): `09F30A80(player, zone, 2, 0x1A90)` for each matching monster zone. */
void commandMatchingMonsterZones(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    x.c->r[s2] = x.arg(0);
    walkZones(x, {s2, s1, s0, kMonsterZones, return_site::MatchKeyed, at}, false, s1, [&] {
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s0];
        x.c->r[a2] = kKeyedFirst;
        x.c->r[a3] = kKeyedSecond;
        callStep(x, fn::CommandSlotKeyed, return_site::NotifyKeyed);
    });
}

/* 09F08BD0(reference): `09F2E210(reference, player, zone)` for each matching zone of all eleven, the player being the
 * counter xor the turn word. */
void notifyMatchingFieldZonesWithTurn(SwapCtx &x) {
    CallbackFrame<4, 32, 28> frame(x);
    x.c->r[s1] = x.arg(0);
    walkZones(x, {s1, s0, s2, kFieldZones, return_site::MatchTurn, at}, true, s3, [&] {
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a1] = x.c->r[s3];
        x.c->r[a2] = x.c->r[s2];
        callStep(x, fn::NotifyTurnZone, return_site::NotifyTurn);
    });
}

/* 09EFE94C(reference): `09F30770(player, zone, 1)` for each matching zone of all eleven, same player rule. */
void notifyMatchingFieldZonesWithKind(SwapCtx &x) {
    CallbackFrame<4, 32, 28> frame(x);
    x.c->r[s0] = x.arg(0);
    walkZones(x, {s0, s1, s2, kFieldZones, return_site::MatchKind, at}, true, s3, [&] {
        x.c->r[a0] = x.c->r[s3];
        x.c->r[a1] = x.c->r[s2];
        x.c->r[a2] = kNotifyKindArg;
        callStep(x, fn::NotifyZoneKind, return_site::NotifyKind);
    });
}

/* 09ED3044(reference): 1 for kind 0x23; otherwise whether `09ED2DCC(owner, 09EC72B8(), nine-bit field, 0, 0)` is
 * nonzero, the owner being bit 0 of the byte at +2 and the field bits 22..14 of the halfword at +4. */
void referenceTestResult(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    x.c->r[v1] = (static_cast<uint32_t>(x.at<uint16_t>(reference + 2)) << 20) >> 26;
    x.c->r[s0] = reference;
    if (x.c->r[v1] == kSkippedKind) {
        x.c->r[v0] = 1;
        x.ret(1);
        return;
    }
    x.c->r[v0] = kSkippedKind;
    const uint32_t value = callStep(x, fn::ReferenceValue, return_site::AfterValue);
    x.c->r[v1] = x.at<uint16_t>(reference + 4);
    x.c->r[a0] = x.at<uint8_t>(reference + 2) & 1u;
    x.c->r[a1] = value;
    x.c->r[v0] = x.c->r[v1] << 17;
    x.c->r[a2] = x.c->r[v0] >> 23;
    x.c->r[a3] = 0;
    x.c->r[t0] = 0;
    x.ret(callStep(x, fn::ReferenceTest, return_site::AfterTest) != 0 ? 1 : 0);
}

/* 09E7C7F0(reference): remembers the reference at `10C384`, then returns 1 when `09E7C420(reference, entry, 0)` is
 * nonzero for any of the 0x101 eight-byte entries of the table at module offset 0xFE1C0; otherwise whether
 * `09E881A4(reference)` is nonzero. */
void referenceInTableOrFallback(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    x.c->r[s1] = x.arg(0);
    x.at<uint32_t>(x.addr(kLastReference)) = x.c->r[s1];
    for (x.c->r[s0] = 0; x.c->r[s0] < kRecordTableEntries; ++x.c->r[s0]) {
        x.c->r[v1] = x.c->r[s0] << 3;
        x.c->r[v0] = x.addr(kRecordTable);
        x.c->r[a1] = x.c->r[v0] + x.c->r[v1];
        x.c->r[a0] = x.c->r[s1];
        x.c->r[a2] = 0;
        if (callStep(x, fn::RecordMatch, return_site::AfterRecordMatch) != 0) {
            x.ret(1);
            return;
        }
    }
    x.c->r[v0] = 0;
    x.c->r[a0] = x.c->r[s1];
    x.ret(callStep(x, fn::TableFallback, return_site::AfterFallback) != 0 ? 1 : 0);
}

/* 09EE8094(reference): picks a value from the card id (0x19D0: `09F54D0C(owner)`, 0x1744: 2, 0x11D8: 5, else 1) and
 * calls `09F2A7EC(1 - owner, value, 1)`; returns 0. */
void applyCardValueToOpponent(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t reference = x.arg(0);
    const uint32_t cardId = x.at<uint16_t>(reference);
    x.c->r[a1] = cardId;
    x.c->r[v1] = kCardValueOwnerBased;
    x.c->r[s0] = reference;
    x.c->r[v0] = 1;
    if (cardId == kCardValueOwnerBased) {
        x.c->r[v0] = x.at<uint8_t>(reference + 2);
        x.c->r[a0] = x.c->r[v0] & 1u;
        x.c->r[v0] = callStep(x, fn::OwnerValue, return_site::AfterOwnerValue);
    } else {
        x.c->r[v1] = kCardValueTwo;
        if (cardId == kCardValueTwo) x.c->r[v0] = 2;
        else {
            x.c->r[v1] = kCardValueFive;
            if (cardId == kCardValueFive) x.c->r[v0] = 5;
        }
    }
    x.c->r[v1] = x.at<uint8_t>(reference + 2);
    x.c->r[a1] = x.c->r[v0];
    x.c->r[a2] = 1;
    x.c->r[v0] = x.c->r[v1] & 1u;
    x.c->r[a0] = x.c->r[a2] - x.c->r[v0];
    callStep(x, fn::ApplyToOpponent, return_site::AfterApply);
    x.ret(0);
}

// clang-format off
SwapReg rCode2({"libduel_eng.NotifyMatchingZonesCode2_09EEAAE4","libduel_eng",offsetOf(0x09EEAAE4),notifyMatchingZonesCode2});
SwapReg rCode3({"libduel_eng.NotifyMatchingZonesCode3_09EFE760","libduel_eng",offsetOf(0x09EFE760),notifyMatchingZonesCode3});
SwapReg rCode5({"libduel_eng.NotifyMatchingZonesCode5_09F0822C","libduel_eng",offsetOf(0x09F0822C),notifyMatchingZonesCode5});
SwapReg rCode5Owner({"libduel_eng.NotifyMatchingZonesCode5Owner_09EF8128","libduel_eng",offsetOf(0x09EF8128),notifyMatchingZonesCode5Owner});
SwapReg rKeyed({"libduel_eng.CommandMatchingMonsterZones_09F617D8","libduel_eng",offsetOf(0x09F617D8),commandMatchingMonsterZones});
SwapReg rTurn({"libduel_eng.NotifyMatchingFieldZonesWithTurn_09F08BD0","libduel_eng",offsetOf(0x09F08BD0),notifyMatchingFieldZonesWithTurn});
SwapReg rKind({"libduel_eng.NotifyMatchingFieldZonesWithKind_09EFE94C","libduel_eng",offsetOf(0x09EFE94C),notifyMatchingFieldZonesWithKind});
SwapReg rTest({"libduel_eng.ReferenceTestResult_09ED3044","libduel_eng",offsetOf(0x09ED3044),referenceTestResult});
SwapReg rTable({"libduel_eng.ReferenceInTableOrFallback_09E7C7F0","libduel_eng",offsetOf(0x09E7C7F0),referenceInTableOrFallback});
SwapReg rValue({"libduel_eng.ApplyCardValueToOpponent_09EE8094","libduel_eng",offsetOf(0x09EE8094),applyCardValueToOpponent});
// clang-format on
} // namespace
