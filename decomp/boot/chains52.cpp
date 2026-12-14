/* BOOT swaps: a fifty-second set of short call chains: drawing a two-part count badge and resetting the screen
 * state block to its defaults (see small.h, README.md). */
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

const uint32_t tLayerAttach52 = off(0x08834D34), tSpriteSet52 = off(0x08856208), tNodeFind52 = off(0x0883A9E4),
               tFill52 = off(0x0880E140);
const uint32_t kBadgeLayers52 = 0x08BF07BCu, kBadgeFrame52 = 0x088EE378u, kBadgeDigits52 = 0x088EE528u;
const uint32_t kScreenState52 = 0x08903EDCu;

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

/* 08855470 (node, x, y, count, child): for a positive count, attaches the node to the first badge layer and sets
 * its frame sprite at (x, y+1), finds the child, attaches it to the second layer and sets the sprite for the count
 * (clamped to 1..12) at (x+9, y); returns the last result (else the node) */
static void swap_CountBadgeDraw(SwapCtx &x) {
    const uint32_t node = A(x, 0), px = A(x, 1), py = A(x, 2), count = A(x, 3), child = x.c->r[8];
    push(x, 32, 28, {{20, 24}, {19, 20}, {18, 16}, {17, 12}, {16, 8}});
    x.c->r[16] = kBadgeLayers52; x.c->r[19] = px; x.c->r[18] = py; x.c->r[17] = child;
    if ((int32_t)count <= 0) {
        x.c->r[2] = node;
    } else {
        const int32_t atLeast1 = (int32_t)count > 1 ? (int32_t)count : 1;
        x.c->r[3] = (uint32_t)atLeast1;
        x.c->r[2] = 12;
        x.c->r[20] = (uint32_t)(atLeast1 < 12 ? atLeast1 : 12);
        go(x, tLayerAttach52, node, W(x, kBadgeLayers52));
        go(x, tSpriteSet52, x.c->r[2], px, py + 1, kBadgeFrame52);
        go(x, tNodeFind52, x.c->r[2], child);
        go(x, tLayerAttach52, x.c->r[2], W(x, kBadgeLayers52 + 4));
        x.c->r[3] = kBadgeDigits52;
        go(x, tSpriteSet52, x.c->r[2], px + 9, py, kBadgeDigits52 + (x.c->r[20] + 55) * 8);
    }
    pop(x, 32, 28, {{20, 24}, {19, 20}, {18, 16}, {17, 12}, {16, 8}});
}
REG(CountBadgeDraw, false, nullptr)

/* 0883BC14: clears the 92-byte screen state block and sets its defaults: 480 x 272 for both the screen and the
 * scissor size, flag 1, the values 50000 and 10000, and four 16s at the end */
static void swap_ScreenStateReset(SwapCtx &x) {
    push(x, 16, 12, {});
    go(x, tFill52, kScreenState52, 0, 92);
    static const uint32_t defaults[23] = {480, 272, 0, 0, 480, 272, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0,
                                          50000, 10000, 0, 16, 16, 16, 16};
    for (uint32_t i = 0; i < 23; i++) W(x, kScreenState52 + 4 * i) = defaults[i];
    x.c->r[3] = 0x08900000u; x.c->r[4] = 16; x.c->r[5] = 480;
    pop(x, 16, 12, {});
}
REG(ScreenStateReset, false, [](SwapCtx &, Regions &out) { out.push_back({kScreenState52, 92}); })
