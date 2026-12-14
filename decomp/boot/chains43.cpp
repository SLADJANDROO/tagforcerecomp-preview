/* BOOT swaps: a forty-third set of short call chains: reading three values of a table entry and freeing four held
 * blocks back to their pool (see small.h, README.md). */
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

const uint32_t tEntryTable43 = off(0x0883D9C4), tPoolFree43 = off(0x08837404);
const uint32_t kPool43 = 0x08E26630u, kHeldBlocks43 = 0x08E26634u;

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

/* 0883D9E4 (which, out): copies three values of the table into out[0..2]: for 0 the table's first three words, for
 * 1 its 16-bit values at +28/+30/+32, for any other `which` those of entry `which` (8 bytes apart) */
static void swap_EntryTripleGet(SwapCtx &x) {
    const uint32_t which = A(x, 0), out = A(x, 1);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = which; x.c->r[16] = out;
    const uint32_t p = go(x, tEntryTable43);
    if (which == 0) {
        for (uint32_t i = 0; i < 3; i++) { x.c->r[3] = W(x, p + 4 * i); W(x, out + 4 * i) = x.c->r[3]; }
    } else {
        uint32_t e = p;
        if (which != 1) { x.c->r[3] = which << 3; e = x.c->r[3] + p; x.c->r[4] = e; }
        for (uint32_t i = 0; i < 3; i++) { x.c->r[3] = x.at<uint16_t>(e + 28 + 2 * i); W(x, out + 4 * i) = x.c->r[3]; }
    }
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(EntryTripleGet, false, nullptr)

/* 08863E30 (): frees each of four held blocks that is set back to the pool and clears it */
static void swap_SlotsRelease4(SwapCtx &x) {
    push(x, 16, 12, {});
    for (uint32_t i = 0; i < 4; i++) {
        const uint32_t slot = kHeldBlocks43 + 4 * i;
        x.c->r[3] = 0x08E20000u;
        x.c->r[5] = W(x, slot);
        if (x.c->r[5] == 0) continue;
        x.c->r[2] = 0x08E20000u;
        go(x, tPoolFree43, W(x, kPool43), x.c->r[5]);
        x.c->r[3] = 0x08E20000u;
        W(x, slot) = 0;
    }
    pop(x, 16, 12, {});
}
REG(SlotsRelease4, false, nullptr)
