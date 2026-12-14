/* Search the packed UID entries for one player's Zone F pile. */
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

void swap_FindZoneFIndexByUid(SwapCtx &x) {
    const uint32_t record = playerRecord(x.arg(0));
    const uint32_t requestedUid = x.arg(1);
    const uint32_t count = x.at<uint32_t>(record + kRecordCount1C);

    for (uint32_t index = 0; index < count; ++index) {
        const uint32_t address = record + kRecordZoneFUidEntries + index * sizeof(DuelCardUidEntry);
        const uint32_t uid = decodeDuelCardUid(x.at<DuelCardUidEntry>(address));
        if (uid == requestedUid) {
            x.ret(index);
            return;
        }
    }

    x.ret(0xFFFFFFFFu);
}
SwapReg reg_FindZoneFIndexByUid({"libduel_eng.FindZoneFIndexByUid", MODULE, offsetOf(0x09F4A814), swap_FindZoneFIndexByUid, true});
}
