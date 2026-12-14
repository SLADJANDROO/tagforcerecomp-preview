/* BOOT swaps: a thirty-eighth set of short call chains: totals of a heap's used and free space, setting a level
 * on an "EHF" object and closing an entry found by its id (see small.h, README.md). */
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

const uint32_t tEhfFromHandle = off(0x0882F924), tEhfLevelLimit = off(0x0882FC94), tEhfApply = off(0x0883246C),
               tEntryById = off(0x0885BD90), tEntryFlush = off(0x0885FAF4);
const uint32_t kEhfMagic = 0x1A464845u, kEhfLastLevel = 0x089020C8u;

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

/* 08837480 (heap, usedOut, freeOut): adds up the lengths of the heap's blocks - marked (top bit set) ones count as
 * free, the others as used - and stores the two totals where asked (a null pointer skips one) */
static void swap_HeapTotalsGet(SwapCtx &x) {
    const uint32_t heap = A(x, 0), usedOut = A(x, 1), freeOut = A(x, 2);
    auto *r = x.c->r;
    r[3] = W(x, heap + 8);
    r[9] = 0; r[10] = 0;
    r[4] = (uint32_t)x.at<uint16_t>(heap + 14) << 2;
    r[8] = r[3] + r[4];
    while (r[3] < r[8]) {
        const bool marked = (x.at<uint8_t>(r[3] + 3) >> 7) != 0;
        r[7] = W(x, r[3] + 4) << 1 >> 1;
        r[4] = r[7] - (W(x, r[3]) << 1 >> 1);
        if (marked) r[9] += r[4]; else r[10] += r[4];
        r[3] += 4;
    }
    r[4] = 0;
    if (usedOut != 0) W(x, usedOut) = r[10];
    if (freeOut != 0) W(x, freeOut) = r[9];
}
REG(HeapTotalsGet, true, nullptr)

/* 0882FCD4 (obj, level): for an object (looked up first when it starts with the "EHF" mark), sets its level -
 * 1 when the asked level is above the object's limit - remembering it globally and keeping the first level at +36,
 * then applies it */
static void swap_EhfLevelSet(SwapCtx &x) {
    const uint32_t obj = A(x, 0);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = obj; x.c->r[16] = A(x, 1);
    if (obj == 0) { pop(x, 16, 12, {{17, 8}, {16, 4}}); return; }
    x.c->r[3] = W(x, obj);
    x.c->r[2] = 0x1A460000u | 0x4845u;
    const uint32_t p = x.c->r[3] == kEhfMagic ? go(x, tEhfFromHandle, obj) : obj;
    x.c->r[17] = p;
    const uint32_t limit = go(x, tEhfLevelLimit, obj);
    x.c->r[1] = (int32_t)limit < (int32_t)x.c->r[16] ? 1 : 0;
    if (x.c->r[1] != 0) x.c->r[16] = 1;
    const uint32_t level = x.c->r[16];
    W(x, kEhfLastLevel) = level;
    x.c->r[2] = (uint32_t)(int32_t)x.at<int16_t>(p + 36);
    if (x.c->r[2] == 0) {
        x.c->r[2] = x.at<uint16_t>(p + 32);
        x.at<uint16_t>(p + 36) = (uint16_t)x.c->r[2];
    }
    x.at<uint16_t>(p + 32) = (uint16_t)level;
    go(x, tEhfApply, p, W(x, p), 0);
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(EhfLevelSet, false, nullptr)

/* 0885F7E0 (id, flush): finds the entry; 0 when there is none. With flush and data present it flushes the data
 * first, unless the entry is marked busy (0x40), when it only adds the 0x08 "close later" flag; otherwise it clears
 * the flags and both data words. Answers 1 */
static void swap_EntryClose(SwapCtx &x) {
    const uint32_t flush = A(x, 1);
    push(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
    x.c->r[18] = flush; x.c->r[17] = 0;
    const uint32_t p = go(x, tEntryById);
    x.c->r[16] = p;
    if (p == 0) { x.c->r[2] = 0; pop(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}}); return; }
    x.c->r[4] = W(x, p + 4);
    bool clear = true;
    if (flush != 0 && x.c->r[4] != 0) {
        x.c->r[3] = x.at<uint8_t>(p + 12);
        x.c->r[2] = x.c->r[3] & 0x40;
        if (x.c->r[2] != 0) {
            x.c->r[2] = x.c->r[3] | 0x8;
            x.at<uint8_t>(p + 12) = (uint8_t)x.c->r[2];
            clear = false;
        } else {
            go(x, tEntryFlush, x.c->r[4]);
        }
    }
    if (clear) {
        x.at<uint8_t>(p + 12) = 0;
        W(x, p + 4) = 0; W(x, p) = 0;
    }
    x.c->r[17] = 1; x.c->r[2] = 1;
    pop(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
}
REG(EntryClose, false, nullptr)
