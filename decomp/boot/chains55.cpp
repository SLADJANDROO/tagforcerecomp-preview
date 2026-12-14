/* BOOT swaps: a fifty-fifth set of short call chains: one more check for a fixed list of ten card ids and setting
 * a node's horizontal span clipped to the 480-pixel screen (see small.h, README.md). */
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

const uint32_t tCellSize55 = off(0x08839D68), tCellRange55 = off(0x08839B70);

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

/* 0884CCD8 (id): 1 for the ids 6207, 6186 to 6188, 6175, 5239, 4678, 4392, 4068 and 4069, else 0 */
static void swap_IsCardInListD(SwapCtx &x) {
    const uint32_t id = A(x, 0);
    uint32_t hit = 0;
    for (uint32_t v : {6207u, 6188u, 6187u, 6186u, 6175u, 5239u, 4678u, 4392u, 4069u, 4068u}) if (v == id) hit = 1;
    x.c->r[2] = hit;
}
REG(IsCardInListD, true, nullptr)

/* 08857808 (node, x, y, end): when x < end and x < 480, clamps x to 0 and end to 480, sizes the node to the width
 * (end - x) and places it at (x, y); returns the result (else the node) */
static void swap_RowSpanSet(SwapCtx &x) {
    const uint32_t node = A(x, 0), y = A(x, 2), end = A(x, 3);
    int32_t px = (int32_t)A(x, 1);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = (uint32_t)px; x.c->r[16] = y;
    x.c->r[1] = px < (int32_t)end;
    if (!x.c->r[1] || px >= 480) {
        x.c->r[2] = node;
    } else {
        x.c->r[2] = 1;
        if (px < 0) px = 0;
        x.c->r[17] = (uint32_t)px;
        x.c->r[1] = (int32_t)end < 481;
        const uint32_t right = x.c->r[1] ? end : 480;
        x.c->r[8] = 1;
        go(x, tCellSize55, node, 0, 0, right - (uint32_t)px);
        x.c->r[8] = 0; x.c->r[9] = 0; x.c->r[10] = 0; x.c->r[11] = 0;
        go(x, tCellRange55, x.c->r[2], (uint32_t)px, y, 0);
    }
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(RowSpanSet, false, nullptr)
