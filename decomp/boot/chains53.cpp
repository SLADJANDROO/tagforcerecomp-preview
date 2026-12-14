/* BOOT swaps: a fifty-third set of short call chains: reading one of four flags from a record and a check for a
 * fixed list of ten card ids (see small.h, README.md). */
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

const uint32_t tRecordGet53 = off(0x0883F0DC);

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

/* 0883F400 (which): gets the record and returns one flag: 0 -> bit 5 of byte 1, 1 -> bit 6 of byte 1,
 * 2 -> bit 7 of byte 1, 3 -> bit 0 of byte 2, anything else 0 */
static void swap_RecordFlagGet(SwapCtx &x) {
    const uint32_t which = A(x, 0);
    push(x, 16, 12, {{16, 8}});
    x.c->r[16] = which;
    go(x, tRecordGet53);
    const uint32_t rec = x.c->r[2];
    uint32_t &r2 = x.c->r[2], &r3 = x.c->r[3];
    if (which == 3) { r3 = 3; r2 = x.at<uint8_t>(rec + 2) & 1; }
    else if (which == 2) { r3 = 2; r2 = (x.at<uint8_t>(rec + 1) >> 7) & 1; }
    else {
        r3 = 1;
        if (which == 1) r2 = (x.at<uint8_t>(rec + 1) >> 6) & 1;
        else if (which == 0) r2 = (x.at<uint8_t>(rec + 1) >> 5) & 1;
        else r2 = 0;
    }
    pop(x, 16, 12, {{16, 8}});
}
REG(RecordFlagGet, false, nullptr)

/* 0884C430 (id): 1 for the ids 5509 to 5517 and 4893, else 0 */
static void swap_IsSpecialCardId(SwapCtx &x) {
    const uint32_t id = A(x, 0);
    x.c->r[2] = ((id >= 5509 && id <= 5517) || id == 4893) ? 1 : 0;
}
REG(IsSpecialCardId, true, nullptr)
