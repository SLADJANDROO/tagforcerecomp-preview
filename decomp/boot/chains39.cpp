/* BOOT swaps: a thirty-ninth set of short call chains: drawing formatted text in a box (two forms) and adding
 * experience with level-ups (see small.h, README.md). */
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

const uint32_t tTextFormat = off(0x0881635C), tTextClear = off(0x0880E140), tTextConvert = off(0x08843D98),
               tTextBoxDraw = off(0x08843DC0), tExpBlock = off(0x0883D698), tExpForLevel = off(0x0883D768);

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
/* shared by both text forms: formats the text (the extra arguments wait in the frame's top words), clears a
 * 2 KB buffer, converts the text into it and draws it in the box, with the box values shifted left by `shift` */
void textDrawFmt(SwapCtx &x, int shift) {
    const uint32_t a = A(x, 0), b = A(x, 1), cc = A(x, 2), d = A(x, 3), fmt = R(x, 8);
    push(x, 3200, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
    const uint32_t sp = x.c->r[29];
    W(x, sp + 3188) = R(x, 9); W(x, sp + 3192) = R(x, 10); W(x, sp + 3196) = R(x, 11);
    x.c->r[19] = a; x.c->r[18] = b; x.c->r[17] = cc; x.c->r[16] = d;
    x.c->r[3] = 12; x.c->r[2] = sp + 3200;
    go(x, tTextFormat, sp + 2080, fmt, sp + 3188);
    go(x, tTextClear, sp + 32, 0, 2048);
    go(x, tTextConvert, sp + 32, 2048, sp + 2080);
    x.c->r[8] = sp + 32;
    go(x, tTextBoxDraw, a << shift, b << shift, cc << shift, d << shift);
    pop(x, 3200, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
}
}  // namespace

#define REG(Name, pure, regions) static SwapReg reg_##Name({"BOOT." #Name, MODULE, fn::Name, swap_##Name, pure, regions});

/* 08844038 (x, y, w, h, format, ...): formatted text in a box given in whole pixels (turned into 1/64 units) */
static void swap_TextDrawFmtFine(SwapCtx &x) { textDrawFmt(x, 6); }
REG(TextDrawFmtFine, false, nullptr)

/* 088441A4 (x, y, w, h, format, ...): the same with the box already in 1/64 units */
static void swap_TextDrawFmt(SwapCtx &x) { textDrawFmt(x, 0); }
REG(TextDrawFmt, false, nullptr)

/* 0883D7E4 (amount): unless the level is already 99, adds experience and raises the level while the total reaches
 * the next level's need; answers how many levels were gained */
static void swap_ExpAddLevelUp(SwapCtx &x) {
    const uint32_t amount = A(x, 0);
    push(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
    x.c->r[18] = amount;
    const uint32_t p = go(x, tExpBlock);
    x.c->r[16] = W(x, p + 80); x.c->r[17] = p;
    if (x.c->r[16] == 99) {
        x.c->r[2] = 0;
    } else {
        W(x, p + 84) = W(x, p + 84) + amount;
        x.c->r[2] = go(x, tExpForLevel, W(x, p + 80) + 1);
        x.c->r[3] = W(x, p + 84);
        while (!((int32_t)x.c->r[3] < (int32_t)x.c->r[2])) {
            x.c->r[2] = W(x, p + 80) + 1;
            W(x, p + 80) = x.c->r[2];
            x.c->r[2] = go(x, tExpForLevel, x.c->r[2] + 1);
            x.c->r[3] = W(x, p + 84);
        }
        x.c->r[1] = 1;
        x.c->r[2] = W(x, p + 80) - x.c->r[16];
    }
    pop(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
}
REG(ExpAddLevelUp, false, nullptr)
