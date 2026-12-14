/* BOOT swaps: a forty-ninth set of short call chains: removing a network entry from the list and a binary search
 * in a fixed table of 101 entries keyed by 16-bit codes (see small.h, README.md). */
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

const uint32_t tFill49 = off(0x0880E140), tCopy49 = off(0x0880DD1C);
const uint32_t kNetEntries49 = 0x08E26970u, kNetEntrySize49 = 164, kNetCount49 = 0x08E272D8u;
const uint32_t kWordTable49 = 0x088ECEE4u;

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

/* 08868A78 (index): clears entry `index`, moves the later entries (up to the spare ninth) one place down, clears
 * the spare, lowers the entry count and returns 0 */
static void swap_NetEntryRemove(SwapCtx &x) {
    const uint32_t index = A(x, 0);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[16] = index;
    const uint32_t entry = kNetEntries49 + index * kNetEntrySize49;
    x.c->r[17] = entry;
    x.c->r[2] = 0x08E20000u + 26992u; x.c->r[3] = index * kNetEntrySize49;
    go(x, tFill49, entry, 0, kNetEntrySize49);
    W(x, entry) = 0;
    for (uint32_t i = index; (int32_t)i < 8; i++) {
        x.c->r[16] = i;
        x.c->r[3] = i + 1;
        x.c->r[2] = (i + 1) * kNetEntrySize49;
        go(x, tCopy49, kNetEntries49 + i * kNetEntrySize49, kNetEntries49 + (i + 1) * kNetEntrySize49, kNetEntrySize49);
    }
    const uint32_t spare = kNetEntries49 + 8 * kNetEntrySize49;
    x.c->r[16] = (int32_t)index < 8 ? 8 : index;
    x.c->r[2] = 0;
    go(x, tFill49, spare, 0, kNetEntrySize49);
    W(x, spare) = 0;
    x.c->r[4] = W(x, kNetCount49) - 1;
    W(x, kNetCount49) = x.c->r[4];
    x.c->r[3] = 0x08E20000u;
    x.c->r[2] = 0;
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(NetEntryRemove, false, nullptr)

/* 08840758 (code, out): binary search of the 101 sorted 6-byte entries (16-bit code, three bytes); when found copies
 * the first two bytes to out[0..1], puts the low four bits of the third into out[2]'s low four bits and returns 1,
 * else returns 0 */
static void swap_WordKeyTableFind(SwapCtx &x) {
    const uint32_t code = A(x, 0), out = A(x, 1);
    uint32_t &r1 = x.c->r[1], &r2 = x.c->r[2], &r3 = x.c->r[3], &r4 = x.c->r[4], &r6 = x.c->r[6];
    uint32_t &mid = x.c->r[7], &hi = x.c->r[8], &lo = x.c->r[9];
    r3 = kWordTable49; lo = 0; hi = 100;
    for (;;) {
        r1 = (int32_t)hi < (int32_t)lo;
        if (r1) { r2 = 0; return; }
        r2 = lo + hi;
        if ((int32_t)r2 < 0) r2 += 1;
        mid = (uint32_t)((int32_t)r2 >> 1);
        r2 = mid * 6;
        r6 = kWordTable49 + r2;
        r2 = x.at<uint16_t>(r6);
        if (r2 == code) break;
        r1 = (int32_t)r2 < (int32_t)code;
        if (r1) lo = mid + 1; else hi = mid - 1;
    }
    x.at<uint8_t>(out) = x.at<uint8_t>(r6 + 2);
    r4 = x.at<uint8_t>(r6 + 3);
    x.at<uint8_t>(out + 1) = (uint8_t)r4;
    const uint32_t low = x.at<uint8_t>(r6 + 4) & 15;
    r4 = x.at<uint8_t>(out + 2);
    r6 = low;
    r3 = (r4 & 0xFFFFFFF0u) | low;
    x.at<uint8_t>(out + 2) = (uint8_t)r3;
    r2 = 1;
}
/* out[2] is read before it is written, so verify must reset the three output bytes between its two runs */
REG(WordKeyTableFind, false, [](SwapCtx &x, Regions &out) { out.push_back({x.arg(1), 3}); })
