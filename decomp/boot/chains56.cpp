/* BOOT swaps: a fifty-sixth set of short call chains: sending a network entry's message with a 16-bit tag
 * (see small.h, README.md). */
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

const uint32_t tNetState56 = off(0x0886749C), tFill56 = off(0x0880E140), tCopy56 = off(0x0880DD1C);
const uint32_t tNetPrepare56 = off(0x0886868C), tNetNext56 = off(0x088669D8);
const uint32_t kNetEntries56 = 0x08E26970u, kNetMessage56 = 0x08E26F3Cu, kNetTag56 = 0x08E26FCEu;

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

/* 0886771C (index, src): when the network is in state 11 and entry `index` (164 bytes each) is in state 2, puts
 * 50 bytes from src+4 into the cleared message buffer, stores the 16-bit tag from src after it and sends it on;
 * returns 1, else 0 */
static void swap_NetEntrySend(SwapCtx &x) {
    const uint32_t index = A(x, 0), src = A(x, 1);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = index; x.c->r[16] = src;
    uint32_t result = 0;
    const uint32_t state = go(x, tNetState56);
    x.c->r[3] = 11;
    if (state == 11) {
        x.c->r[2] = kNetEntries56 + index * 164;
        x.c->r[3] = W(x, x.c->r[2]);
        x.c->r[2] = 2;
        if (x.c->r[3] == 2) {
            go(x, tFill56, kNetMessage56, 0, 128);
            go(x, tCopy56, kNetMessage56, src + 4, 50);
            x.c->r[3] = x.at<uint16_t>(src);
            x.at<uint16_t>(kNetTag56) = (uint16_t)x.c->r[3];
            x.c->r[2] = 0x08E20000u;
            go(x, tNetPrepare56, index);
            go(x, tNetNext56, 13);
            result = 1;
        }
    }
    x.c->r[2] = result;
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(NetEntrySend, false, nullptr)
