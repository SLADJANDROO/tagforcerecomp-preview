/* BOOT swaps: a fifty-ninth set of short call chains: running a step into a fresh display list and sending it
 * to the graphics chip (see small.h, README.md). */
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

const uint32_t tLayer59 = off(0x08839214), tBase59 = off(0x088391E8), tSync59 = off(0x08805838),
               tPush59 = off(0x088391B0), tBegin59 = off(0x08839098), tSetBase59 = off(0x088391DC),
               tSend59 = off(0x08804B48), tStepA59 = off(0x0883599C), tStepB59 = off(0x08835918);
const uint32_t kStepBArg59 = 0x08903984u;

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
/* shared body: close the current list at base + sync - 8, open one on the current layer, run `step` on it,
 * close that, open the layer's list again with its size kept on the stack, make it the base and send it as kind 2 */
template <typename Step>
void subListRun(SwapCtx &x, Step step) {
    push(x, 32, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = go(x, tLayer59);
    x.c->r[16] = go(x, tBase59);
    const uint32_t sync = go(x, tSync59);
    x.c->r[2] = x.c->r[16] + sync;
    go(x, tPush59, x.c->r[2] - 8);
    const uint32_t list = go(x, tBegin59, x.c->r[17], 0);
    x.c->r[17] = step(list);
    x.c->r[16] = go(x, tLayer59);
    go(x, tPush59, x.c->r[17]);
    const uint32_t sizeSlot = x.c->r[29] + 28;
    x.c->r[16] = go(x, tBegin59, x.c->r[16], sizeSlot);
    go(x, tSetBase59, x.c->r[16]);
    go(x, tSend59, 2, x.c->r[16], W(x, sizeSlot));
    pop(x, 32, 12, {{17, 8}, {16, 4}});
}

}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 08835D40: the sub-list step is 0883599C on the opened list */
static void swap_SubListRunA(SwapCtx &x) {
    subListRun(x, [&](uint32_t list) { return go(x, tStepA59, list); });
}
REG(SubListRunA, false, nullptr)

/* 08835C98: the sub-list step is 08835918 on the opened list and the word at 0x08903984 */
static void swap_SubListRunB(SwapCtx &x) {
    subListRun(x, [&](uint32_t list) {
        x.c->r[2] = 0x08900000u;
        return go(x, tStepB59, list, W(x, kStepBArg59));
    });
}
REG(SubListRunB, false, nullptr)
