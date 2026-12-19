/* Helpers for reproducing scratch registers the EU originals leave behind.
 *
 * The replacements keep their behaviour in plain code and use these helpers, in clearly
 * named `leave...` blocks, only to match the original register-for-register at native call
 * boundaries and exits. No caller is claimed to observe these registers. */
#pragma once
#include "../common/swap.h"
#include <initializer_list>

namespace duel_eng {

/** MIPS register numbers by ABI name. */
enum Reg : uint32_t {
    at = 1, v0 = 2, v1 = 3, a0 = 4, a1 = 5, a2 = 6, a3 = 7, t0 = 8, t1 = 9, t2 = 10, t3 = 11,
    s0 = 16, s1 = 17, s2 = 18, s3 = 19, s4 = 20
};
struct RegisterValue {
    Reg reg;
    uint32_t value;
};
inline void leaveResidue(SwapCtx &x, std::initializer_list<RegisterValue> values) {
    for (const RegisterValue &entry : values) x.c->r[entry.reg] = entry.value;
}
/** HI/LO keep the product of the multiplication that located a player record. */
inline void leaveProductResidue(SwapCtx &x, uint32_t product) {
    x.c->hi = 0;
    x.c->lo = product;
}

} // namespace duel_eng
