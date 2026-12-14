/* BOOT swaps: a fortieth set of short call chains: a fixed set of card ids, copying graphics vertices with an
 * offset into a command list and copying a table of nine records (see small.h, README.md). */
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

const uint32_t tMemFill40 = off(0x0880E140), tMemCopy40 = off(0x0880DD1C), tListReserve40 = off(0x0883922C),
               tRecordTableState = off(0x0886749C);
const uint32_t kRecordTable = 0x08E2668Cu;
const uint32_t kSpecialCards[] = {5795, 5790, 5766, 5765, 5718, 5662, 5425, 5184, 5183};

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

/* 0884C584 (card id): 1 for nine particular cards, else 0 */
static void swap_CardInSpecialSet(SwapCtx &x) {
    const uint32_t id = A(x, 0);
    for (uint32_t k : kSpecialCards) {
        x.c->r[2] = k;
        if (id == k) { x.c->r[2] = 1; return; }
    }
    x.c->r[2] = 0;
}
REG(CardInSpecialSet, true, nullptr)

/* 08856144 (list, vertices, count, dx, dy): reserves room for `count` 10-byte vertices in a graphics list, copies them
 * there and moves each one by (dx, dy); answers where they went */
static void swap_GpuVertsCopyMoved(SwapCtx &x) {
    const uint32_t list = A(x, 0), src = A(x, 1), n = A(x, 2), dx = A(x, 3), dy = R(x, 8);
    push(x, 32, 28, {{21, 24}, {20, 20}, {19, 16}, {18, 12}, {17, 8}, {16, 4}});
    x.c->r[19] = n; x.c->r[20] = src; x.c->r[21] = n * 10; x.c->r[18] = dx; x.c->r[17] = dy;
    const uint32_t out = go(x, tListReserve40, list, n * 10);
    x.c->r[16] = out;
    go(x, tMemCopy40, out, src, n * 10);
    x.c->r[4] = (uint32_t)(int32_t)(int16_t)dx;
    x.c->r[3] = (uint32_t)(int32_t)(int16_t)dy;
    x.c->r[6] = 0;
    while ((int32_t)x.c->r[6] < (int32_t)n) {
        x.c->r[5] = out + x.c->r[6] * 10;
        x.at<int16_t>(x.c->r[5] + 4) = (int16_t)(x.at<int16_t>(x.c->r[5] + 4) + x.c->r[4]);
        x.at<int16_t>(x.c->r[5] + 6) = (int16_t)(x.at<int16_t>(x.c->r[5] + 6) + x.c->r[3]);
        x.c->r[6] += 1;
    }
    x.c->r[2] = out;
    pop(x, 32, 28, {{21, 24}, {20, 20}, {19, 16}, {18, 12}, {17, 8}, {16, 4}});
}
REG(GpuVertsCopyMoved, false, nullptr)

/* 088677D8 (dst): clears a 616-byte copy and, when the table is in state 30, copies each of its records (68 bytes:
 * four words, then 50 bytes) into it, leaving the copy's first word 0 */
static void swap_RecordTableCopy(SwapCtx &x) {
    const uint32_t dst = A(x, 0);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = dst;
    go(x, tMemFill40, dst, 0, 616);
    x.c->r[2] = go(x, tRecordTableState);
    x.c->r[3] = 30;
    if (x.c->r[2] == 30) {
        for (x.c->r[16] = 0; ; x.c->r[16] += 1) {
            x.c->r[3] = (int32_t)x.c->r[16] < (int32_t)W(x, kRecordTable) ? 1 : 0;
            if (x.c->r[3] == 0) break;
            const uint32_t off68 = x.c->r[16] * 68, to = dst + off68, from = kRecordTable + off68;
            for (uint32_t w = 4; w <= 16; w += 4) W(x, to + w) = W(x, from + w);
            x.c->r[2] = W(x, from + 16);
            x.c->r[3] = from;
            x.c->r[7] = to;
            go(x, tMemCopy40, to + 20, from + 20, 50);
        }
    }
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(RecordTableCopy, false, nullptr)
