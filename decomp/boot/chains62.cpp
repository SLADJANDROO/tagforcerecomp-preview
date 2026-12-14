/* BOOT swaps: a sixty-second set of short call chains: a fifth display list run, and a duelist's short value from
 * the game state (see small.h, README.md). */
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

const uint32_t tLayer62 = off(0x08839214), tBase62 = off(0x088391E8), tSync62 = off(0x08805838),
               tPush62 = off(0x088391B0), tBegin62 = off(0x08839098), tSetBase62 = off(0x088391DC),
               tSend62 = off(0x08804B48), tOwner62 = off(0x0883599C), tStepE62 = off(0x088398A8),
               tGameState62 = off(0x0883F4EC);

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

/* 088368F8 (a, b, c, d, e): the same run as 08836620 (sixty-first set) with 088398A8 as the step */
static void swap_SubListRunE(SwapCtx &x) {
    const uint32_t a = A(x, 0), b = A(x, 1), c = A(x, 2), d = A(x, 3), e = x.c->r[8];
    push(x, 48, 28, {{22, 24}, {21, 20}, {20, 16}, {19, 12}, {18, 8}, {17, 4}, {16, 0}});
    x.c->r[21] = a; x.c->r[20] = b; x.c->r[19] = c; x.c->r[18] = d; x.c->r[17] = e;
    x.c->r[16] = go(x, tLayer62);
    x.c->r[22] = go(x, tBase62);
    const uint32_t sync = go(x, tSync62);
    x.c->r[2] = x.c->r[22] + sync;
    go(x, tPush62, x.c->r[2] - 8);
    const uint32_t list = go(x, tBegin62, x.c->r[16], 0);
    const uint32_t owner = go(x, tOwner62, list);
    x.c->r[8] = d; x.c->r[9] = e;
    x.c->r[16] = go(x, tStepE62, owner, a, b, c);
    x.c->r[17] = go(x, tLayer62);
    go(x, tPush62, x.c->r[16]);
    const uint32_t sizeSlot = x.c->r[29] + 44;
    x.c->r[16] = go(x, tBegin62, x.c->r[17], sizeSlot);
    go(x, tSetBase62, x.c->r[16]);
    go(x, tSend62, 2, x.c->r[16], W(x, sizeSlot));
    pop(x, 48, 28, {{22, 24}, {21, 20}, {20, 16}, {19, 12}, {18, 8}, {17, 4}, {16, 0}});
}
REG(SubListRunE, false, nullptr)

/* 0886C888 (side): side 0 uses the game state's entries at +288 and +1080, side 1 at +684 and +1476 (any other side
 * gives 4). When the first entry's count (16-bit) is below 2 the answer is its 16-bit value at +8; otherwise, in a
 * tag duel (byte +282 is 2), the same test on the partner's entry; anything else gives 4. r1 keeps the last
 * "below 2" test, as in the original. */
static void swap_DuelistShortValueGet(SwapCtx &x) {
    const uint32_t side = A(x, 0);
    push(x, 16, 12, {{16, 8}});
    x.c->r[16] = side;
    const uint32_t gs = go(x, tGameState62);
    uint32_t first, partner;
    if (side == 1) { first = 684; partner = 1476; }
    else if (side == 0) { first = 288; partner = 1080; }
    else { x.c->r[3] = 1; x.c->r[2] = 4; pop(x, 16, 12, {{16, 8}}); return; }
    x.c->r[3] = x.at<uint16_t>(gs + first);
    x.c->r[4] = gs + first;
    x.c->r[1] = (int32_t)x.c->r[3] < 2;
    if (x.c->r[1]) {
        x.c->r[2] = x.at<uint16_t>(x.c->r[4] + 8);
    } else {
        x.c->r[4] = x.at<uint8_t>(gs + 282);
        x.c->r[3] = 2;
        x.c->r[2] = 4;
        if (x.c->r[4] == 2) {
            x.c->r[3] = gs + partner;
            const uint32_t n = x.at<uint16_t>(gs + partner);
            x.c->r[1] = (int32_t)n < 2;
            if (x.c->r[1]) x.c->r[2] = x.at<uint16_t>(x.c->r[3] + 8);
        }
    }
    pop(x, 16, 12, {{16, 8}});
}
REG(DuelistShortValueGet, false, nullptr)
