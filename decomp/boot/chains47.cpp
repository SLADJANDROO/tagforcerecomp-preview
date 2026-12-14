/* BOOT swaps: a forty-seventh set of short call chains: whether a character is an upper-case or a lower-case
 * letter, for plain Latin, Latin-1 and the Latin Extended-A pairs (see small.h, README.md). */
#include "small.h"

#define MODULE "BOOT"
using namespace boot;

namespace {

/* the shared letter test: ASCII letters from `a1` below `a2`, Latin-1 letters from `l1` below `l2`, and in
 * Latin Extended-A (256..383) the code points whose lowest bit is `odd`; r1, r2 and r3 end as the game leaves them */
void letterTest(SwapCtx &x, uint32_t a1, uint32_t a2, uint32_t l1, uint32_t l2, uint32_t odd) {
    uint32_t &r1 = x.c->r[1], &r2 = x.c->r[2], &r3 = x.c->r[3];
    const int32_t ch = (int32_t)(x.c->r[4] & 0xFFFFu);
    r3 = (uint32_t)ch;
    if (ch >= (int32_t)a1) {
        r1 = ch < (int32_t)a2;
        if (r1) { r2 = 1; return; }
    }
    r2 = ch < (int32_t)l1;
    if (!r2) {
        r1 = ch < (int32_t)l2;
        if (r1) { r2 = 1; return; }
    }
    r2 = ch < 256;
    if (r2) { r2 = 0; return; }
    r1 = ch < 384;
    if (!r1) { r2 = 0; return; }
    r2 = (uint32_t)ch & 1;
    r2 = r2 == odd ? 1 : 0;
}

}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 0884145C (ch): 1 for A-Z, the Latin-1 capitals 0xC0-0xDE and the even Latin Extended-A code points */
static void swap_CharIsUpper(SwapCtx &x) { letterTest(x, 65, 91, 192, 223, 0); }
REG(CharIsUpper, true, nullptr)

/* 08841560 (ch): 1 for a-z, the Latin-1 small letters 0xE0-0xFF and the odd Latin Extended-A code points */
static void swap_CharIsLower(SwapCtx &x) { letterTest(x, 97, 123, 224, 256, 1); }
REG(CharIsLower, true, nullptr)
