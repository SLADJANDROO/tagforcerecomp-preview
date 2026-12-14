/* libduel_draw: the duel's presentation (the field, cards, effects, HUD). This module reads the rules engine's state (libduel_eng) and the
 * duel's scene data; it owns almost no rules. Typed names for what the swaps in this directory touch. */
#pragma once
#include "../common/swap.h"
#include <stddef.h>
#include <stdint.h>

namespace duel_draw {

constexpr uint32_t kModuleBase = 0x09A15300;
constexpr uint32_t offsetOf(uint32_t address) { return address - kModuleBase; }

/* Drawing options kept as bits in one global word; SetDrawFlags changes and queries them. */
constexpr uint32_t kDrawFlagsWord = 0x09E4CAE4;

/* The two screen sides (0 and 1) map to the engine's player index through this table. The viewer's side is not always player 0. */
constexpr uint32_t kSideToDuelPlayer = 0x09E6B6A8;
/* A word the drawing code tests for "not zero"; its meaning is not mapped yet. */
constexpr uint32_t kDrawStateWord09E6B6F4 = 0x09E6B6F4;
constexpr uint32_t kDuelDrawHeapHandle = 0x09E67180;
constexpr uint32_t kViewStateToClear = 0x09E4CF58;
constexpr uint32_t kDuelAnimationSpeeds = 0x09A847A8;
constexpr uint32_t kDuelistRecordBaseOffset = 0x130;
constexpr uint32_t kDuelistRecordStride = 0x18C;

/* Fields in ehsys::GetSettingsBlock used by these scene helpers. */
struct DuelSceneSettings {
    uint8_t unknown000[0x118];
    uint8_t duelKind;    /* +0x118: 2 = tag duel */
    uint8_t resultMode;  /* +0x119: 2 = show the duel outcome banner */
};
static_assert(offsetof(DuelSceneSettings, duelKind) == 0x118, "Duel scene settings layout");
static_assert(offsetof(DuelSceneSettings, resultMode) == 0x119, "Duel scene settings layout");

/* Result bytes in the record returned by ehsys::GetStartRequest. */
struct DuelSeriesResults {
    uint8_t unknown000[0x34];
    uint16_t duelCount;  /* +0x34 */
    int16_t outcomes[3]; /* +0x36: 1 = won, 2 = lost, 3 = draw */
};
static_assert(offsetof(DuelSeriesResults, duelCount) == 0x34, "Duel series results layout");
static_assert(offsetof(DuelSeriesResults, outcomes) == 0x36, "Duel series results layout");
static_assert(sizeof(DuelSeriesResults) == 0x3C, "Duel series results layout");

/* Per-slot scene records: 0xB00 bytes per player, 0xB0 bytes per slot, starting at kSceneRecords + kSceneRecordsFieldOffset. Slots 0xB..0xD
 * are shared "special" records, found through the player's entry in kSpecialSlotPlayerIndex. */
constexpr uint32_t kSceneRecords = 0x09E4D660;
constexpr uint32_t kSceneRecordPlayerStride = 0xB00;
constexpr uint32_t kSceneRecordSlotStride = 0xB0;
constexpr uint32_t kSceneRecordsFieldOffset = 0x13CF0;
constexpr uint32_t kSpecialSlotPlayerIndex = 0x09E63F54;
constexpr uint32_t kSpecialSlotFirst = 0xB, kSpecialSlotLast = 0xD;

/* Duel state that libduel_eng exposes through a getter. */
constexpr uint32_t kNeutralTurnPlayer = 2;   /* the engine's turn-player value when nobody is the turn player (guess) */

/* Exports of libduel_eng that the drawing code calls (by NID; names are what the function returns or does). */
namespace eng_export {
constexpr uint32_t IsDuelTargetAllowed = 0x331C6B94;
constexpr uint32_t GetPlayerWord14 = 0x5150628D;       /* word at +0x14 of the player's duel record */
constexpr uint32_t GetPlayerWord1C = 0xC16BC388;       /* word at +0x1C of the player's duel record */
constexpr uint32_t IsPlayerActing = 0xDD6E593F;        /* true while the player can act in the current phase (guess) */
constexpr uint32_t GetTurnPlayer = 0x488D2E16;
constexpr uint32_t IsViewPlayer = 0xA2E0910B;
constexpr uint32_t IsPlayerType0 = 0x46FF14F7;
constexpr uint32_t FindHandUid = 0xABC739C2;
constexpr uint32_t CanAttackAny = 0x43595669;
constexpr uint32_t GetSlotCounter1A90 = 0xB401022D;
constexpr uint32_t GetSlotCounter1513 = 0xE54F14CE;
constexpr uint32_t GetSlotCounter1439 = 0x52550FBD;
constexpr uint32_t GetZoneCount = 0xB4829A57;
constexpr uint32_t GetListCardLevel = 0xC5CE7413;
}

namespace fn {
constexpr uint32_t GetDuelDrawHeapHandle = offsetOf(0x09A2D8DC);
constexpr uint32_t SetDrawFlags = offsetOf(0x09A1779C);
constexpr uint32_t FindSortedTableIndex = offsetOf(0x09A16494);
constexpr uint32_t GetSceneRecord = offsetOf(0x09A21638);
constexpr uint32_t GetSideWord14 = offsetOf(0x09A76514);
constexpr uint32_t GetSideWord1C = offsetOf(0x09A7652C);
constexpr uint32_t IsSideTargetAllowed = offsetOf(0x09A76808);
constexpr uint32_t IsSideActing = offsetOf(0x09A76644);
constexpr uint32_t IsDrawStateWordSet = offsetOf(0x09A7AB70);
constexpr uint32_t GetNeutralTurnCode = offsetOf(0x09A765A4);
constexpr uint32_t GetDuelPadState = offsetOf(0x09A17CD8);
constexpr uint32_t ClearViewState = offsetOf(0x09A17CE0);
constexpr uint32_t IsResultBannerNotMode2 = offsetOf(0x09A17D14);
constexpr uint32_t GetSeriesResultForPlayer = offsetOf(0x09A17D3C);
constexpr uint32_t GetDuelistSlotAddress = offsetOf(0x09A17EB0);
constexpr uint32_t IsTagDuel = offsetOf(0x09A18050);
constexpr uint32_t GetDuelAnimationSpeed = offsetOf(0x09A18380);
constexpr uint32_t IsViewSide = offsetOf(0x09A765D0);
constexpr uint32_t IsSideType0 = offsetOf(0x09A765E8);
constexpr uint32_t FindHandUid = offsetOf(0x09A76718);
constexpr uint32_t CanAttackAny = offsetOf(0x09A76730);
constexpr uint32_t GetSlotCounter1A90 = offsetOf(0x09A767A8);
constexpr uint32_t GetSlotCounter1513 = offsetOf(0x09A767C0);
constexpr uint32_t GetSlotCounter1439 = offsetOf(0x09A767D8);
constexpr uint32_t GetZoneCount = offsetOf(0x09A76868);
constexpr uint32_t GetListCardLevel = offsetOf(0x09A76898);

}

}  // namespace duel_draw
