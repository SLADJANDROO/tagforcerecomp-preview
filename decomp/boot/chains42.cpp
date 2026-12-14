/* BOOT swaps: a forty-second set of short call chains: another fixed card id set, removing an entry from a list of
 * 260-byte entries and a two-mode setup on a handle (see small.h, README.md). */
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

const uint32_t tWordsMove42 = off(0x0880DE40), tModeLookup42 = off(0x0883A534), tModeBind42 = off(0x0883A5AC),
               tModeStart42 = off(0x0883B014);
const uint32_t kEntryCount42 = 0x089020E0u, kEntries42 = 0x089020E4u, kModeArgA42 = 0x08901B34u,
               kModeArgB42 = 0x08901B3Cu, kModeArgC42 = 0x08901B44u;
const uint32_t kGroup66Cards[] = {6668, 6797, 6591, 6578, 6498, 6419, 6392, 6199, 5886};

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

/* 0884E26C (card id): 1 for nine particular cards, else 0 (the last compared id stays in r2 on the way) */
static void swap_CardInGroup66(SwapCtx &x) {
    const uint32_t id = A(x, 0);
    for (uint32_t k : kGroup66Cards) {
        x.c->r[2] = k;
        if (id == k) { x.c->r[2] = 1; return; }
    }
    x.c->r[2] = 0;
}
REG(CardInGroup66, true, nullptr)

/* 08833C24 (value): finds the first 260-byte entry whose first word is `value`, moves the entries after it down
 * over it, and lowers the count by one (also when nothing matched) */
static void swap_ListRemoveEntry(SwapCtx &x) {
    const uint32_t value = A(x, 0);
    push(x, 16, 12, {});
    const uint32_t count = W(x, kEntryCount42);
    x.c->r[6] = count; x.c->r[5] = kEntries42;
    uint32_t i = 0;
    while ((int32_t)i < (int32_t)count && W(x, kEntries42 + i * 260) != value) i++;
    x.c->r[7] = i;
    x.c->r[3] = count - 1;
    const uint32_t n = x.c->r[3] - i;
    x.c->r[6] = n;
    if ((int32_t)n > 0) {
        x.c->r[2] = n * 260;
        go(x, tWordsMove42, kEntries42 + i * 260, kEntries42 + (i + 1) * 260, (n * 260) >> 2);
    }
    x.c->r[3] = 0x08900000u;
    x.c->r[4] = W(x, kEntryCount42) - 1;
    W(x, kEntryCount42) = x.c->r[4];
    pop(x, 16, 12, {});
}
REG(ListRemoveEntry, false, nullptr)

/* 0882BE30 (handle, mode): mode 0 looks the handle up, binds it as kind 2 and starts it with 2; mode 1 binds the
 * handle itself as kind 6 and starts it with 0; answers the started result, or the handle for other modes */
static void swap_HandleModeSetup(SwapCtx &x) {
    const uint32_t mode = A(x, 1);
    push(x, 16, 12, {});
    x.c->r[2] = 1;
    if (mode == 0 || mode == 1) {
        x.c->r[2] = 0x08900000u;
        if (mode == 0) x.c->r[4] = go(x, tModeLookup42, R(x, 4), W(x, kModeArgB42));
        x.c->r[2] = 0x08900000u;
        x.c->r[8] = kModeArgC42;
        const uint32_t b = go(x, tModeBind42, R(x, 4), 0, W(x, kModeArgA42), mode == 0 ? 2 : 6);
        x.c->r[4] = go(x, tModeStart42, b, mode == 0 ? 2 : 0, 0, 0);
    }
    x.c->r[2] = x.c->r[4];
    pop(x, 16, 12, {});
}
REG(HandleModeSetup, false, nullptr)
