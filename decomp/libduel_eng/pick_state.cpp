/* Return the zone code stored for the currently selected pick-list entry. */
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

void swap_GetCurrentDuelPickZone(SwapCtx &x) {
    const DuelPickStateHeader &pick = x.at<DuelPickStateHeader>(kDuelPickStateHeader);
    const uint32_t address = kDuelPickLocations + pick.currentIndex * (uint32_t)sizeof(DuelPickLocation);
    x.ret(x.at<DuelPickLocation>(address).zone);
}
SwapReg reg_GetCurrentDuelPickZone({"libduel_eng.GetCurrentDuelPickZone", MODULE, fn::GetCurrentDuelPickZone, swap_GetCurrentDuelPickZone, true});
}
