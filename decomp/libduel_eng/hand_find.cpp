/* Search the packed UID entries for one player's hand. */
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

void swap_FindHandIndexByUid(SwapCtx &x) {
    const uint32_t record = playerRecord(x.arg(0));
    const uint32_t requestedUid = x.arg(1);
    const uint32_t count = x.at<uint32_t>(record + kRecordHandCount);

    for (uint32_t index = 0; index < count; ++index) {
        const uint32_t address = record + kRecordHandUidEntries + index * sizeof(DuelCardUidEntry);
        const uint32_t uid = decodeDuelCardUid(x.at<DuelCardUidEntry>(address));
        if (uid == requestedUid) {
            x.ret(index);
            return;
        }
    }

    x.ret(0xFFFFFFFFu);
}
SwapReg reg_FindHandIndexByUid({"libduel_eng.FindHandIndexByUid", MODULE, offsetOf(0x09F4A888), swap_FindHandIndexByUid, true});
}
