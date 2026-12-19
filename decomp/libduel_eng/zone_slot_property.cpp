/* EU per-zone slot property (09F43470). See docs/tf1effects/ZONE_SLOT_PROPERTY.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "slot_value.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t PlayerStateBit1 = offsetOf(0x09F55CDC);
constexpr uint32_t FieldCardEffectWithValue = offsetOf(0x09F4670C);
} // namespace fn
namespace site {
constexpr uint32_t StateBit = 0x09F435C8, EffectCheck = 0x09F43514;
} // namespace site

constexpr uint32_t kHandZone = 11, kZoneAlwaysFalse = 12, kZoneEffectChecked = 13, kZoneAlwaysTrue = 14, kZoneFlagged = 15;
constexpr uint32_t kChecked13Offset = 0x3A0; /* word-strided array of zone 13 inside a player record */
constexpr uint32_t kFlagged15Offset = 0xDF0; /* halfword array of zone 15 inside a player record */
constexpr uint32_t kEffectCode = 4769;
constexpr uint32_t kFirstOverrideIndex = 11;
constexpr uint32_t kFieldSlotsInRecord = kFieldCardSlots - kDuelPlayerRecords, kHalfword08 = 8;
constexpr uint32_t kTargetOverrideEnabledBit = 2;
constexpr uint32_t kMarkerReadBit9 = 0x40, kMarkerAlwaysFalse = 0x80; /* low byte values of the zone 15 halfword */

uint32_t word(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
void leaveProduct(SwapCtx &x, uint32_t playerOffset) {
    x.c->hi = 0;
    x.c->lo = playerOffset;
}

/** Property of a (player, zone, index) reference, chosen by zone:
 *  11 the player is the local player or the player-state bit is set;
 *  12 false; 14 true; 13 the field-card effect check XOR the override-enabled bit;
 *  15 the zone's halfword array: marker 0x40 gives a bit of its high byte, 0x80 false, anything else true;
 *  anything else the halfword at +8 of the field slot (index + zone) or override entry. */
void zoneSlotProperty(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t player = x.arg(0), zone = x.arg(1);
    uint32_t index = x.arg(2);
    const uint32_t records = x.moved(kDuelPlayerRecords, kModuleBase);
    x.c->r[3] = kHandZone;
    if (zone == kHandZone) {
        x.c->r[2] = player == word(x, kLocalPlayer);
        if (x.c->r[2]) return;
        x.c->r[2] = step::callWithReturnSite(x, fn::PlayerStateBit1, site::StateBit) != 0;
        return;
    }
    if (zone == kZoneFlagged) {
        const uint32_t playerOffset = (player & 1) * kPlayerRecordStride;
        const uint16_t half = x.at<uint16_t>(records + playerOffset + kFlagged15Offset + index * 2);
        x.c->r[4] = half;
        x.c->r[5] = playerOffset;
        leaveProduct(x, playerOffset);
        const uint32_t marker = half & 0xFF;
        x.c->r[3] = marker;
        if (marker == kMarkerReadBit9) x.ret((half >> 9) & 1);
        else x.ret(marker == kMarkerAlwaysFalse ? 0 : 1);
        return;
    }
    if (zone == kZoneAlwaysTrue) {
        x.ret(1);
        return;
    }

    if (zone == kZoneEffectChecked) {
        const uint32_t playerOffset = (player & 1) * kPlayerRecordStride;
        const uint32_t slot = records + playerOffset + kChecked13Offset + index * 4;
        const auto value = readSlotValueParts(x, slot);
        x.c->r[5] = kHandZone;
        leaveProduct(x, playerOffset);
        x.c->r[2] = value.shiftedUpperBits;
        x.c->r[3] = value.lowBit;
        x.c->r[6] = kEffectCode;
        x.c->r[7] = value.combined();
        const uint32_t effect = step::callWithReturnSite(x, fn::FieldCardEffectWithValue, site::EffectCheck);
        const uint32_t enabled = (word(x, kTargetOverrideEnabled) >> kTargetOverrideEnabledBit) & 1;
        x.c->r[3] = enabled;
        x.ret(enabled ^ effect);
        return;
    }
    if (zone == kZoneAlwaysFalse) {
        x.ret(0);
        return;
    }

    index += zone;
    x.c->r[6] = index;
    const bool inField = static_cast<int32_t>(index) < static_cast<int32_t>(kFirstOverrideIndex);
    x.c->r[1] = inField;
    if (inField) {
        const uint32_t playerOffset = (player & 1) * kPlayerRecordStride;
        const uint32_t base = records + kFieldSlotsInRecord + kHalfword08 + playerOffset;
        x.c->r[3] = base;
        x.c->r[4] = playerOffset;
        leaveProduct(x, playerOffset);
        x.ret(x.at<uint16_t>(base + index * kFieldCardSlotStride));
        return;
    }
    const bool first = player == word(x, kTargetOverridePlayerA) && zone == word(x, kTargetOverrideZoneA);
    x.ret(x.at<uint16_t>(x.moved(first ? kTargetOverrideCardA : kTargetOverrideCardB, kModuleBase) + kHalfword08));
}

// clang-format off
SwapReg rZoneSlotProperty({"libduel_eng.ZoneSlotProperty09F43470","libduel_eng",offsetOf(0x09F43470),zoneSlotProperty});
// clang-format on
} // namespace
