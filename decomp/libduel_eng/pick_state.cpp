/* Return the address of the four-byte card entry at the current pick index. */
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

void swap_GetCurrentDuelPickCardAddress(SwapCtx &x) {
    const DuelPickStateHeader &pick = x.at<DuelPickStateHeader>(kDuelPickStateHeader);
    x.ret(kDuelPickCardEntries + pick.currentIndex * 4u);
}
SwapReg reg_GetCurrentDuelPickCardAddress({"libduel_eng.GetCurrentDuelPickCardAddress", MODULE, fn::GetCurrentDuelPickCardAddress, swap_GetCurrentDuelPickCardAddress, true});
}
