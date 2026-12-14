/* BOOT swaps: a fifty-eighth set of short call chains: writing a number as 16-bit text (see small.h,
 * README.md). */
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

const uint32_t tReverseWide58 = off(0x08840B3C);

/* the CPU's signed divide: quotient in lo, remainder in hi */
void divide58(SwapCtx &x, int32_t n, int32_t d) {
    x.c->lo = (uint32_t)(n / d); x.c->hi = (uint32_t)(n % d);
}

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

/* 08840CC0 (buf, value, width, letter): writes the digits of `value` into the 16-bit text `buf`, lowest first, then
 * pads with '0' up to `width`, ends it with 0, reverses it and returns its length. Each digit is the remainder by 15
 * (10 to 14 become `letter` + remainder) while the value steps down by tens, exactly as the game does. */
static void swap_NumberToWideText(SwapCtx &x) {
    const uint32_t buf = A(x, 0), width = A(x, 2);
    push(x, 16, 12, {{16, 8}});
    x.c->r[9] = A(x, 3) & 0xFFFFu;
    x.c->r[16] = 0; x.c->r[2] = 10; x.c->r[8] = 15;
    divide58(x, (int32_t)x.c->r[5], 15);
    for (;;) {
        x.c->r[3] = x.c->hi;
        x.c->r[1] = (int32_t)x.c->r[3] < 10 ? 1u : 0u;
        x.c->r[7] = x.c->r[3] + (x.c->r[1] ? 48u : x.c->r[9]);
        x.c->r[3] = buf + (x.c->r[16] << 1);
        x.at<uint16_t>(x.c->r[3]) = (uint16_t)x.c->r[7];
        x.c->r[16] += 1;
        divide58(x, (int32_t)x.c->r[5], 10);
        x.c->r[5] = x.c->lo;
        if ((int32_t)x.c->r[5] <= 0) break;
        divide58(x, (int32_t)x.c->r[5], 15);
    }
    x.c->r[3] = 48;
    while ((int32_t)x.c->r[16] < (int32_t)width) {
        x.at<uint16_t>(buf + (x.c->r[16] << 1)) = 48;
        x.c->r[16] += 1;
    }
    x.c->r[2] = buf + (x.c->r[16] << 1);
    x.at<uint16_t>(x.c->r[2]) = 0;
    go(x, tReverseWide58, buf);
    x.c->r[2] = x.c->r[16];
    pop(x, 16, 12, {{16, 8}});
}
REG(NumberToWideText, false, nullptr)
