/* BOOT swaps: a forty-first set of short call chains: two more fixed card id sets and a scene pass started only
 * for kind 5 (see small.h, README.md). */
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

const uint32_t tPassPrepare = off(0x08820E2C), tPassRun = off(0x08823BBC);
const uint32_t kPassColour = 0x088EBB00u;
const uint32_t kGroup65Cards[] = {6515, 6512, 6506, 6505, 6504, 6503, 6502, 6501, 6497};
const uint32_t kGroup67Cards[] = {6767, 6766, 6765, 6484, 6483, 5626, 5625, 5556, 5553};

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
/* compares `id` with each listed card in turn (the last compared value stays in r2); `hit` on a match, else `miss` */
void cardSetCheck(SwapCtx &x, const uint32_t (&set)[9], uint32_t hit, uint32_t miss) {
    const uint32_t id = A(x, 0);
    for (uint32_t k : set) {
        x.c->r[2] = k;
        if (id == k) { x.c->r[2] = hit; return; }
    }
    x.c->r[2] = miss;
}
}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 0884CB00 (card id): 1 for nine particular cards, else 0 */
static void swap_CardInGroup65(SwapCtx &x) { cardSetCheck(x, kGroup65Cards, 1, 0); }
REG(CardInGroup65, true, nullptr)

/* 0884DDDC (card id): 0 for nine particular cards, else 1 */
static void swap_CardNotInGroup67(SwapCtx &x) { cardSetCheck(x, kGroup67Cards, 0, 1); }
REG(CardNotInGroup67, true, nullptr)

/* 08823DAC (-, -, target, kind): builds a small pass description on the stack (two pointers, a 3-byte colour from a
 * fixed place); for kind 5 prepares the pass for `target` and runs it with scale 1.0, answering what that answers;
 * any other kind answers 0 */
static void swap_ScenePassKind5(SwapCtx &x) {
    const uint32_t target = A(x, 2), kind = A(x, 3);
    push(x, 64, 12, {});
    const uint32_t sp = x.c->r[29];
    for (uint32_t i = 0; i < 8; i++) x.at<uint8_t>(sp + 56 + i) = 0;
    x.c->r[2] = 0; x.c->r[3] = sp + 64;
    W(x, sp + 56) = sp + 32; W(x, sp + 60) = sp + 16;
    x.c->r[4] = x.at<uint8_t>(kPassColour);
    x.c->r[3] = x.at<uint8_t>(kPassColour + 1);
    x.at<uint8_t>(sp + 52) = (uint8_t)x.c->r[4];
    x.at<uint8_t>(sp + 53) = (uint8_t)x.c->r[3];
    x.c->r[3] = x.at<uint8_t>(kPassColour + 2);
    x.at<uint8_t>(sp + 54) = (uint8_t)x.c->r[3];
    x.c->r[8] = sp + 52;
    x.c->r[2] = 5;
    if (kind != 5) {
        x.c->r[2] = 0;
    } else {
        go(x, tPassPrepare, 0, target, 0, sp + 56);
        x.c->r[2] = 0x3F800000u;
        W(x, sp + 44) = 0x3F800000u;
        W(x, sp + 28) = 0;
        go(x, tPassRun, sp + 32, sp + 16);
    }
    pop(x, 64, 12, {});
}
REG(ScenePassKind5, false, nullptr)
