/* BOOT swaps: a forty-eighth set of short call chains: finishing a text box and the start-up of the game's
 * systems (see small.h, README.md). */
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

const uint32_t tBoxState48 = off(0x088493CC), tBoxReset48 = off(0x08849AD8), tBoxSend48 = off(0x08848A14);
const uint32_t kTextBox48 = 0x08E3B3B4u, kTextBuffer48 = 0x08E3B2ECu, kTextFlag48 = 0x08E3B2E8u;
const uint32_t tScriptStart48 = off(0x088331F8), tFill48 = off(0x0880E140), tSoundReset48 = off(0x0886363C);
const uint32_t tHeapCreate48 = off(0x088370A8), tInitA48 = off(0x0883CD64), tInitB48 = off(0x0880FFA8);
const uint32_t tPackData48 = off(0x08833540), tInitC48 = off(0x08840420), tSaveDefaults48 = off(0x0883D298);
const uint32_t kStartScripts48[5] = {0x088756A0u, 0x0887DC10u, 0x08897240u, 0x088AD120u, 0x088B3040u};
const uint32_t kSystemState48 = 0x08A65300u, kHeapArea48 = 0x08A61300u, kHeap48 = 0x08A75AB4u;
const uint32_t kPack48 = 0x088AD120u, kPackKey48 = 0x088ECB78u;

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

/* 0886AAF8 (dest): reads the text box's state (-1 none, 2, 3, other), resets it and clears its flag when there is
 * one, sends its text to dest and returns 1 for none, 3 for state 2, 4 for state 3 and 5 for any other */
static void swap_TextBoxFinish(SwapCtx &x) {
    const uint32_t dest = A(x, 0);
    push(x, 32, 28, {{20, 24}, {19, 20}, {18, 16}, {17, 12}, {16, 8}});
    x.c->r[20] = kTextBox48; x.c->r[17] = kTextBuffer48; x.c->r[18] = dest; x.c->r[19] = 1;
    const uint32_t state = go(x, tBoxState48, kTextBox48);
    x.c->r[16] = state;
    uint32_t result = 1;
    if (state != 0xFFFFFFFFu) {
        go(x, tBoxReset48, kTextBox48);
        x.c->r[2] = 0x08E40000u;
        W(x, kTextFlag48) = 0;
        if (state == 3) { result = 4; }
        else if (state == 2) { result = 3; x.c->r[2] = 2; }
        else { result = 5; x.c->r[2] = 1; }
    } else {
        x.c->r[2] = 0xFFFFFFFFu;
    }
    x.c->r[19] = result;
    go(x, tBoxSend48, dest, kTextBuffer48 + 200);
    x.c->r[2] = result;
    pop(x, 32, 28, {{20, 24}, {19, 20}, {18, 16}, {17, 12}, {16, 8}});
}
REG(TextBoxFinish, false, nullptr)

/* 0883D30C (): starts the five start-up scripts, clears the system state, resets the sound channels, makes a
 * 16 KB heap, runs the other start-up steps and stores their results, finds the start-up pack entry and sets the
 * save defaults */
static void swap_GameSystemsInit(SwapCtx &x) {
    push(x, 16, 12, {});
    for (uint32_t s : kStartScripts48) go(x, tScriptStart48, 0, s);
    x.c->r[2] = 0x10000u;
    go(x, tFill48, kSystemState48, 0, 0x107B8);
    go(x, tSoundReset48);
    x.c->r[3] = 0x08A70000u;
    W(x, kHeap48) = go(x, tHeapCreate48, kHeapArea48, 16384);
    go(x, tInitA48);
    x.c->r[3] = 0x08A60000u;
    W(x, kSystemState48 + 4) = go(x, tInitB48);
    x.c->r[3] = 0x08A60000u;
    W(x, kSystemState48 + 36) = go(x, tPackData48, kPack48, kPackKey48, 0);
    go(x, tInitC48);
    go(x, tSaveDefaults48);
    pop(x, 16, 12, {});
}
REG(GameSystemsInit, false, nullptr)
