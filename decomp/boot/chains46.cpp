/* BOOT swaps: a forty-sixth set of short call chains: a binary search in a fixed table of 111 keyed entries and
 * setting the drawing scissor and region (see small.h, README.md). */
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

const uint32_t tGpuSend46 = off(0x08834A14);
const uint32_t kKeyTable46 = 0x088ECC48u, kScissor46 = 0x08903EE4u, kScissorOn46 = 0x08903EF4u;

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

/* 08840664 (key, flagsOut): binary search of the 111 sorted 6-byte entries (key byte, flags byte, 16-bit value);
 * returns the value and writes the low four flag bits to flagsOut when given, or -1 when the key is not there */
static void swap_KeyTableFind(SwapCtx &x) {
    const uint32_t key = A(x, 0), flagsOut = A(x, 1);
    uint32_t &r1 = x.c->r[1], &r2 = x.c->r[2], &r3 = x.c->r[3], &mid = x.c->r[7], &hi = x.c->r[8], &lo = x.c->r[9];
    x.c->r[6] = kKeyTable46; lo = 0; hi = 110;
    for (;;) {
        r1 = (int32_t)hi < (int32_t)lo;
        if (r1) { r2 = 0xFFFFFFFFu; return; }
        r2 = lo + hi;
        if ((int32_t)r2 < 0) r2 += 1;
        mid = (uint32_t)((int32_t)r2 >> 1);
        r2 = mid * 6;
        r3 = kKeyTable46 + r2;
        r2 = x.at<uint8_t>(r3);
        if (r2 == key) break;
        r1 = (int32_t)r2 < (int32_t)key;
        if (r1) lo = mid + 1; else hi = mid - 1;
    }
    if (flagsOut != 0) { r2 = x.at<uint8_t>(r3 + 1) & 15; W(x, flagsOut) = r2; }
    r2 = x.at<uint16_t>(r3 + 2);
}
REG(KeyTableFind, true, nullptr)

/* 0883B3E4 (target, x, y, w, h): remembers the rectangle and, when sending is switched on, sends the four scissor
 * and region commands to target; returns the send's result, else target */
static void swap_ScissorRegionSet(SwapCtx &x) {
    const uint32_t target = A(x, 0), px = A(x, 1), py = A(x, 2), w = A(x, 3), h = x.c->r[8];
    push(x, 32, 12, {});
    const uint32_t sp = x.c->r[29];
    for (uint32_t i = 0; i < 16; i += 4) W(x, sp + 16 + i) = 0;
    const uint32_t top = py << 10, right = px + w - 1, bottom = (py + h - 1) << 10;
    W(x, sp + 16) = 0xD4000000u | top | px;
    W(x, sp + 20) = 0xD5000000u | bottom | right;
    W(x, sp + 24) = 0x15000000u | top | px;
    W(x, sp + 28) = 0x16000000u | bottom | right;
    x.c->r[10] = top; x.c->r[9] = right; x.c->r[3] = bottom;
    W(x, kScissor46) = px; W(x, kScissor46 + 4) = py; W(x, kScissor46 + 8) = w; W(x, kScissor46 + 12) = h;
    const uint32_t on = W(x, kScissorOn46);
    uint32_t result = target;
    if (on != 0) result = go(x, tGpuSend46, target, sp + 16, 4);
    x.c->r[4] = result; x.c->r[2] = result;
    pop(x, 32, 12, {});
}
REG(ScissorRegionSet, false, nullptr)
