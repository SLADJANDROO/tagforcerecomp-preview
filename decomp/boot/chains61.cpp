/* BOOT swaps: a sixty-first set of short call chains: a fourth display list run, and taking an entry out of a
 * ring list by id (see small.h, README.md). */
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

const uint32_t tLayer61 = off(0x08839214), tBase61 = off(0x088391E8), tSync61 = off(0x08805838),
               tPush61 = off(0x088391B0), tBegin61 = off(0x08839098), tSetBase61 = off(0x088391DC),
               tSend61 = off(0x08804B48), tOwner61 = off(0x0883599C), tStepD61 = off(0x0883967C),
               tEntryRelease61 = off(0x08832794);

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

/* 08836620 (a, b, c, d, e): like the sub-list runs of the fifty-ninth set; the step passes the opened list through
 * 0883599C and then calls 0883967C(that, a, b, c, d, e) (the last two in r8 and r9); 48-byte frame, list size at
 * sp+44 */
static void swap_SubListRunD(SwapCtx &x) {
    const uint32_t a = A(x, 0), b = A(x, 1), c = A(x, 2), d = A(x, 3), e = x.c->r[8];
    push(x, 48, 28, {{22, 24}, {21, 20}, {20, 16}, {19, 12}, {18, 8}, {17, 4}, {16, 0}});
    x.c->r[21] = a; x.c->r[20] = b; x.c->r[19] = c; x.c->r[18] = d; x.c->r[17] = e;
    x.c->r[16] = go(x, tLayer61);
    x.c->r[22] = go(x, tBase61);
    const uint32_t sync = go(x, tSync61);
    x.c->r[2] = x.c->r[22] + sync;
    go(x, tPush61, x.c->r[2] - 8);
    const uint32_t list = go(x, tBegin61, x.c->r[16], 0);
    const uint32_t owner = go(x, tOwner61, list);
    x.c->r[8] = d; x.c->r[9] = e;
    x.c->r[16] = go(x, tStepD61, owner, a, b, c);
    x.c->r[17] = go(x, tLayer61);
    go(x, tPush61, x.c->r[16]);
    const uint32_t sizeSlot = x.c->r[29] + 44;
    x.c->r[16] = go(x, tBegin61, x.c->r[17], sizeSlot);
    go(x, tSetBase61, x.c->r[16]);
    go(x, tSend61, 2, x.c->r[16], W(x, sizeSlot));
    pop(x, 48, 28, {{22, 24}, {21, 20}, {20, 16}, {19, 12}, {18, 8}, {17, 4}, {16, 0}});
}
REG(SubListRunD, false, nullptr)

/* 08832704 (head, id): walks the ring list (next at +0, previous at +4) from `head` for the entry whose 16-bit id at
 * +30 matches. Not found: returns head. Found: clears its +8 word, releases it through 08832794 when its +16 word is
 * set, then returns 0 when it was the only entry; otherwise unlinks it and returns the new head (its next when it
 * was the head). */
static void swap_RingRemoveById(SwapCtx &x) {
    const uint32_t head = A(x, 0), id = A(x, 1);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = head; x.c->r[16] = head;
    x.c->r[2] = x.at<uint16_t>(head + 30);
    for (;;) {
        if (x.c->r[2] == id) break;
        x.c->r[16] = W(x, x.c->r[16]);
        if (x.c->r[16] == x.c->r[17]) {
            x.c->r[2] = x.c->r[17];
            pop(x, 16, 12, {{17, 8}, {16, 4}});
            return;
        }
        x.c->r[2] = x.at<uint16_t>(x.c->r[16] + 30);
    }
    const uint32_t node = x.c->r[16];
    x.at<uint32_t>(node + 8) = 0;
    x.c->r[2] = W(x, node + 16);
    if (x.c->r[2] != 0) go(x, tEntryRelease61, node);
    x.c->r[3] = W(x, node + 4);
    if (x.c->r[3] == node) {
        x.c->r[2] = 0;
    } else {
        x.c->r[2] = W(x, node);
        x.at<uint32_t>(x.c->r[3]) = x.c->r[2];
        x.c->r[3] = W(x, node + 4);
        x.c->r[2] = W(x, node);
        x.at<uint32_t>(x.c->r[2] + 4) = x.c->r[3];
        if (node == x.c->r[17]) x.c->r[17] = W(x, node);
        x.c->r[2] = x.c->r[17];
    }
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(RingRemoveById, false, nullptr)
