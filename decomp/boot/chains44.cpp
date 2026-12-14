/* BOOT swaps: a forty-fourth set of short call chains: building a small request for kinds 1, 2 and 5, and passing
 * two values scaled from 0..58 to 0..10 on (see small.h, README.md). */
#include "small.h"
#include <initializer_list>
#include <utility>

#define MODULE "BOOT"
using namespace boot;

namespace {
uint32_t A(SwapCtx &x, int i) { return x.arg(i); }
uint32_t &W(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(address); }
uint32_t R(SwapCtx &x, int n) { return x.c->r[n]; }
uint16_t H(SwapCtx &x, uint32_t address) { return x.at<uint16_t>(address); }

void open(SwapCtx &x, uint32_t size, uint32_t raSlot, int keepSlot = -1, uint32_t keep = 0) {
    x.c->r[29] -= size; W(x, x.c->r[29] + raSlot) = x.c->r[31];
    if (keepSlot >= 0) { W(x, x.c->r[29] + keepSlot) = x.c->r[16]; x.c->r[16] = keep; }
}
void close(SwapCtx &x, uint32_t size, uint32_t raSlot, int keepSlot = -1) {
    x.c->r[31] = W(x, x.c->r[29] + raSlot);
    if (keepSlot >= 0) x.c->r[16] = W(x, x.c->r[29] + keepSlot);
    x.c->r[29] += size;
}
uint32_t go(SwapCtx &x, uint32_t target, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3) {
    x.callLocal(target, a0, a1, a2, a3, R(x, 8), R(x, 9), R(x, 10), R(x, 11));
    return x.c->r[2];
}
uint32_t go(SwapCtx &x, uint32_t target) { return go(x, target, R(x, 4), R(x, 5), R(x, 6), R(x, 7)); }
uint32_t go(SwapCtx &x, uint32_t target, uint32_t a0) { return go(x, target, a0, R(x, 5), R(x, 6), R(x, 7)); }
uint32_t go(SwapCtx &x, uint32_t target, uint32_t a0, uint32_t a1) { return go(x, target, a0, a1, R(x, 6), R(x, 7)); }
uint32_t go(SwapCtx &x, uint32_t target, uint32_t a0, uint32_t a1, uint32_t a2) { return go(x, target, a0, a1, a2, R(x, 7)); }
/* the MIPS divide's rules, also for 0 and the one overflowing case */
void divide(SwapCtx &x, int32_t n, int32_t d) {
    if (d == 0) { x.c->lo = n < 0 ? 1u : 0xFFFFFFFFu; x.c->hi = (uint32_t)n; }
    else if (n == INT32_MIN && d == -1) { x.c->lo = 0x80000000u; x.c->hi = 0; }
    else { x.c->lo = (uint32_t)(n / d); x.c->hi = (uint32_t)(n % d); }
}

/* the MIPS unsigned divide's rules, also for 0 */
void divideU(SwapCtx &x, uint32_t n, uint32_t d) {
    if (d == 0) { x.c->lo = 0xFFFFFFFFu; x.c->hi = n; }
    else { x.c->lo = n / d; x.c->hi = n % d; }
}

const uint32_t tKindSend44 = off(0x08820E2C), tScaledBase44 = off(0x0885F2DC), tScaledSend44 = off(0x0885DE84);
const uint32_t kKindBytes44 = 0x088EBB7Cu;

/* a stack frame of `size` bytes keeping ra and the listed (register, slot) pairs */
void push(SwapCtx &x, uint32_t size, uint32_t raSlot, std::initializer_list<std::pair<int, uint32_t>> regs) {
    x.c->r[29] -= size; W(x, x.c->r[29] + raSlot) = x.c->r[31];
    for (auto &p : regs) W(x, x.c->r[29] + p.second) = x.c->r[p.first];
}
void pop(SwapCtx &x, uint32_t size, uint32_t raSlot, std::initializer_list<std::pair<int, uint32_t>> regs) {
    x.c->r[31] = W(x, x.c->r[29] + raSlot);
    for (auto &p : regs) x.c->r[p.first] = W(x, x.c->r[29] + p.second);
    x.c->r[29] += size;
}
}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 08824FD8 (?, ?, obj, kind): for kinds 1, 2 and 5 sends obj's word at +16 together with two fixed bytes; returns 0 */
static void swap_KindCallBuild(SwapCtx &x) {
    const uint32_t obj = A(x, 2), kind = A(x, 3);
    push(x, 32, 12, {});
    if (kind != 5 && kind != 2 && kind != 1) { x.c->r[2] = 0; pop(x, 32, 12, {}); return; }
    const uint32_t sp = x.c->r[29], value = W(x, obj + 16);
    x.c->r[4] = value;
    W(x, sp + 28) = 0;
    x.c->r[2] = 0; x.c->r[3] = 0x088F0000u;
    const uint8_t b0 = x.at<uint8_t>(kKindBytes44), b1 = x.at<uint8_t>(kKindBytes44 + 1);
    W(x, sp + 28) = value;
    x.at<uint8_t>(sp + 24) = b0; x.at<uint8_t>(sp + 25) = b1;
    x.c->r[3] = b0; x.c->r[2] = b1;
    x.c->r[8] = sp + 24;
    go(x, tKindSend44, 0, obj, 1, sp + 28);
    x.c->r[2] = 0;
    pop(x, 32, 12, {});
}
REG(KindCallBuild, false, nullptr)

/* 0885DFEC (?, a, p, q, e): scales p and q by 10/58 (86 when negative), then sends the base value without bit 20
 * with a, the two scaled values and e */
static void swap_ScaledPairCall(SwapCtx &x) {
    const uint32_t a = A(x, 1), p = A(x, 2), q = A(x, 3), e = x.c->r[8];
    push(x, 32, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
    x.c->r[18] = a; x.c->r[17] = e;
    uint32_t sp_ = 86, sq = 86;
    if ((int32_t)p >= 0) { x.c->r[3] = p * 10; x.c->r[2] = 58; divide(x, (int32_t)x.c->r[3], 58); sp_ = x.c->lo; }
    if ((int32_t)q >= 0) { x.c->r[2] = q * 4; x.c->r[3] = q * 10; x.c->r[2] = 58; divide(x, (int32_t)x.c->r[3], 58); sq = x.c->lo; }
    x.c->r[16] = sp_; x.c->r[19] = sq;
    const uint32_t base = go(x, tScaledBase44);
    x.c->r[3] = 0xFFEFFFFFu;
    x.c->r[8] = e;
    go(x, tScaledSend44, base & 0xFFEFFFFFu, a, sp_, sq);
    pop(x, 32, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
}
REG(ScaledPairCall, false, nullptr)
