/* BOOT swaps: a fifty-first set of short call chains: a request that only runs for kind 5, and a binary search in
 * a sorted table of ids (see small.h, README.md). */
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

const uint32_t tRequest51 = off(0x08820E2C), tPrepare51 = off(0x088364F4), tBuild51 = off(0x0882CC28),
               tSend51 = off(0x08836190);
const uint32_t kHeader51 = 0x088EBB08u;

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

/* 0882402C (-, -, value, kind): copies a three-byte header to the stack; for kind 5 asks for two results (through
 * a pair of pointers to stack words), prepares, builds a message from them and sends it, returning 2; else 0 */
static void swap_KindFiveRequest(SwapCtx &x) {
    const uint32_t value = A(x, 2), kind = A(x, 3);
    push(x, 112, 12, {});
    const uint32_t sp = R(x, 29);
    for (uint32_t i = 0; i < 8; i++) x.at<uint8_t>(sp + 100 + i) = 0;
    x.c->r[3] = sp + 108;
    W(x, sp + 100) = sp + 80;
    W(x, sp + 104) = sp + 108;
    x.c->r[4] = x.at<uint8_t>(kHeader51);
    x.c->r[8] = sp + 96;
    x.at<uint8_t>(sp + 96) = (uint8_t)x.c->r[4];
    x.at<uint8_t>(sp + 97) = x.at<uint8_t>(kHeader51 + 1);
    x.c->r[3] = x.at<uint8_t>(kHeader51 + 2);
    x.at<uint8_t>(sp + 98) = (uint8_t)x.c->r[3];
    x.c->r[2] = 5;
    if (kind != 5) {
        x.c->r[2] = 0;
    } else {
        go(x, tRequest51, 0, value, 0, sp + 100);
        go(x, tPrepare51);
        go(x, tBuild51, W(x, sp + 80), sp + 16, W(x, sp + 108));
        go(x, tSend51, sp + 16);
        x.c->r[2] = 2;
    }
    pop(x, 112, 12, {});
}
REG(KindFiveRequest, false, nullptr)

/* 0883794C (table, id): binary search over the table's sorted entries (count: halfword at +14, entry list: word at
 * +8), comparing each entry without its top bit; returns the address of the matching slot or 0. The search starts
 * with the upper bound at the count and stops when the lower bound reaches the middle, as the original does. */
static void swap_SortedIdTableFind(SwapCtx &x) {
    const uint32_t table = A(x, 0), id = A(x, 1);
    uint32_t &r1 = x.c->r[1], &r2 = x.c->r[2], &r3 = x.c->r[3];
    uint32_t &mid = x.c->r[6], &hi = x.c->r[7], &lo = x.c->r[8];
    hi = x.at<uint16_t>(table + 14);
    lo = 0;
    mid = (uint32_t)((int32_t)hi >> 1);
    while ((int32_t)lo < (int32_t)mid) {
        r2 = W(x, table + 8) + mid * 4;
        r3 = W(x, r2) & 0x7FFFFFFFu;
        r1 = r3 < id;
        if (r1) {
            lo = mid;
        } else {
            r1 = id < r3;
            if (!r1) return;
            hi = mid;
        }
        r2 = lo + hi;
        if ((int32_t)r2 < 0) r2 += 1;
        mid = (uint32_t)((int32_t)r2 >> 1);
    }
    r2 = 0;
}
REG(SortedIdTableFind, true, nullptr)
