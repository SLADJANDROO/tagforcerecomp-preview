/* BOOT swaps: a sixtieth set of short call chains: a third display list run, and the growth progress read from
 * the system save (see small.h, README.md). */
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

const uint32_t tLayer60 = off(0x08839214), tBase60 = off(0x088391E8), tSync60 = off(0x08805838),
               tPush60 = off(0x088391B0), tBegin60 = off(0x08839098), tSetBase60 = off(0x088391DC),
               tSend60 = off(0x08804B48), tStepC60 = off(0x08834DF0);
const uint32_t tSystemSave60 = off(0x0883D698), tGrowthSum60 = off(0x0883D768);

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

/* 08834D3C (a, b): like the sub-list runs of the fifty-ninth set, with 08834DF0(list, a, b) as the step and a
 * 48-byte frame (the list size is kept at sp+44) */
static void swap_SubListRunC(SwapCtx &x) {
    const uint32_t a = A(x, 0), b = A(x, 1);
    push(x, 48, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
    x.c->r[19] = a; x.c->r[18] = b;
    x.c->r[17] = go(x, tLayer60);
    x.c->r[16] = go(x, tBase60);
    const uint32_t sync = go(x, tSync60);
    x.c->r[2] = x.c->r[16] + sync;
    go(x, tPush60, x.c->r[2] - 8);
    const uint32_t list = go(x, tBegin60, x.c->r[17], 0);
    x.c->r[17] = go(x, tStepC60, list, a, b);
    x.c->r[16] = go(x, tLayer60);
    go(x, tPush60, x.c->r[17]);
    const uint32_t sizeSlot = x.c->r[29] + 44;
    x.c->r[16] = go(x, tBegin60, x.c->r[16], sizeSlot);
    go(x, tSetBase60, x.c->r[16]);
    go(x, tSend60, 2, x.c->r[16], W(x, sizeSlot));
    pop(x, 48, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
}
REG(SubListRunC, false, nullptr)

/* 0883D878 (kind): reads the system save's level (+80) and points (+84); the next level's total is
 * 0883D768(level + 1). Kind 0 returns the points, 1 the next total, 2 the points still needed (0 when the next
 * total is 0), anything else 0. */
static void swap_GrowthProgressGet(SwapCtx &x) {
    const uint32_t kind = A(x, 0);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = kind;
    x.c->r[16] = go(x, tSystemSave60);
    const uint32_t next = go(x, tGrowthSum60, W(x, x.c->r[16] + 80) + 1);
    x.c->r[3] = 2;
    if (kind == 2) {
        if (next != 0) {
            x.c->r[3] = W(x, x.c->r[16] + 84);
            x.c->r[2] = next - x.c->r[3];
        } else {
            x.c->r[2] = 0;
        }
    } else {
        x.c->r[3] = 1;
        if (kind == 1) x.c->r[2] = next;
        else if (kind == 0) x.c->r[2] = W(x, x.c->r[16] + 84);
        else x.c->r[2] = 0;
    }
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(GrowthProgressGet, false, nullptr)
