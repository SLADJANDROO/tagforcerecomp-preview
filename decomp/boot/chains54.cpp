/* BOOT swaps: a fifty-fourth set of short call chains: two more checks for fixed lists of ten card ids
 * (see small.h, README.md). */
#include "small.h"
#include <initializer_list>

#define MODULE "BOOT"
using namespace boot;

namespace {
/* 1 when id is in the list, else 0 */
uint32_t inList(uint32_t id, std::initializer_list<uint32_t> ids) {
    for (uint32_t v : ids) if (v == id) return 1;
    return 0;
}
}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 0884C604 (id): 1 for the ids 5645 to 5647, 5296, 5295, 5291, 5286, 5284, 5195 and 5182, else 0 */
static void swap_IsCardInListB(SwapCtx &x) {
    x.c->r[2] = inList(x.arg(0), {5647, 5646, 5645, 5296, 5295, 5291, 5286, 5284, 5195, 5182});
}
REG(IsCardInListB, true, nullptr)

/* 0884C9A4 (id): 1 for the ids 6752 to 6757 and 6658 to 6661, else 0 */
static void swap_IsCardInListC(SwapCtx &x) {
    x.c->r[2] = inList(x.arg(0), {6757, 6756, 6755, 6754, 6753, 6752, 6661, 6660, 6659, 6658});
}
REG(IsCardInListC, true, nullptr)
