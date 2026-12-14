/* Read packed duel-instance UIDs from the player's card lists and field slots. */
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

void pileCardUid(SwapCtx &x, uint32_t entryOffset) {
    const uint32_t address = playerRecord(x.arg(0)) + entryOffset + x.arg(1) * sizeof(DuelCardUidEntry);
    x.ret(decodeDuelCardUid(x.at<DuelCardUidEntry>(address)));
}

void swap_GetHandCardUid(SwapCtx &x) { pileCardUid(x, kRecordHandUidEntries); }
SwapReg reg_GetHandCardUid({"libduel_eng.GetHandCardUid", MODULE, fn::GetHandCardUid, swap_GetHandCardUid, true});

void swap_GetDeckCardUid(SwapCtx &x) { pileCardUid(x, kRecordDeckUidEntries); }
SwapReg reg_GetDeckCardUid({"libduel_eng.GetDeckCardUid", MODULE, fn::GetDeckCardUid, swap_GetDeckCardUid, true});

void swap_GetExtraDeckCardUid(SwapCtx &x) { pileCardUid(x, kRecordExtraDeckUidEntries); }
SwapReg reg_GetExtraDeckCardUid({"libduel_eng.GetExtraDeckCardUid", MODULE, fn::GetExtraDeckCardUid, swap_GetExtraDeckCardUid, true});

void swap_GetGraveyardCardUid(SwapCtx &x) { pileCardUid(x, kRecordGraveyardUidEntries); }
SwapReg reg_GetGraveyardCardUid({"libduel_eng.GetGraveyardCardUid", MODULE, fn::GetGraveyardCardUid, swap_GetGraveyardCardUid, true});

void swap_GetZoneFCardUid(SwapCtx &x) { pileCardUid(x, kRecordZoneFUidEntries); }
SwapReg reg_GetZoneFCardUid({"libduel_eng.GetZoneFCardUid", MODULE, fn::GetZoneFCardUid, swap_GetZoneFCardUid, true});

void swap_GetFieldSlotUid(SwapCtx &x) {
    const uint32_t address = kFieldCardSlots + (x.arg(0) & 1u) * kPlayerRecordStride + x.arg(1) * kFieldCardSlotStride;
    x.ret(decodeDuelCardUid(x.at<DuelCardUidEntry>(address)));
}
SwapReg reg_GetFieldSlotUid({"libduel_eng.GetFieldSlotUid", MODULE, fn::GetFieldSlotUid, swap_GetFieldSlotUid, true});
}
