/* BOOT swaps: a fifty-seventh set of short call chains: freeing the buffers of a library context's open streams,
 * and loading a deck recipe's name in the game's language (see small.h, README.md). */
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

const uint32_t tFree57 = off(0x0880C4D0), tFormat57 = off(0x08810C94), tOpen57 = off(0x08833540);
const uint32_t tCopyText57 = off(0x0881128C), tLanguage57 = off(0x088403FC), tEntry57 = off(0x08841664);
/* "jegfis": one letter per language; "RCP%03d.ydc"; "recipe_name_x.bin"; the archive the files are read from */
const uint32_t kLetters57 = 0x088ED6F0u, kRecipeFile57 = 0x088ED6F8u, kNameFile57 = 0x088ED704u,
               kArchive57 = 0x08897240u;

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

/* 0881064C (ctx): walks the chain of stream blocks at ctx+604 (next, count, first stream; streams are 92 bytes)
 * and, for each stream whose flags at +12 have bit 0x80 (its buffer was allocated), frees the buffer at +16
 * through ctx and clears the pointer */
static void swap_StreamBuffersFree(SwapCtx &x) {
    const uint32_t ctx = A(x, 0);
    push(x, 32, 16, {{19, 12}, {18, 8}, {17, 4}, {16, 0}});
    x.c->r[18] = ctx + 604; x.c->r[19] = ctx;
    if (x.c->r[18] != 0) {
        x.c->r[17] = W(x, x.c->r[18] + 4);
        for (;;) {
            x.c->r[17] -= 1;
            x.c->r[16] = W(x, x.c->r[18] + 8);
            if ((int32_t)x.c->r[17] >= 0) {
                do {
                    x.c->r[2] = x.at<uint16_t>(x.c->r[16] + 12) & 0x80u;
                    x.c->r[17] -= 1;
                    if (x.c->r[2] != 0) {
                        x.c->r[2] = W(x, x.c->r[16] + 16);
                        x.c->r[4] = x.c->r[19]; x.c->r[5] = x.c->r[2];
                        if (x.c->r[2] != 0) {
                            go(x, tFree57, x.c->r[19], x.c->r[5]);
                            x.at<uint32_t>(x.c->r[16] + 16) = 0;
                        }
                    }
                    x.c->r[16] += 92;
                } while ((int32_t)x.c->r[17] >= 0);
            }
            x.c->r[18] = W(x, x.c->r[18]);
            if (x.c->r[18] == 0) break;
            x.c->r[17] = W(x, x.c->r[18] + 4);
        }
    }
    pop(x, 32, 16, {{19, 12}, {18, 8}, {17, 4}, {16, 0}});
}
REG(StreamBuffersFree, false, nullptr)

/* 0884A5CC (id): when the recipe file "RCPnnn.ydc" for `id` exists in the archive, opens "recipe_name_x.bin" with
 * x replaced by the language letter and returns its entry for `id`; else 0 */
static void swap_RecipeNameGet(SwapCtx &x) {
    const uint32_t id = A(x, 0);
    push(x, 64, 12, {{16, 8}});
    x.c->r[16] = id;
    const uint32_t sp = x.c->r[29], letters = sp + 24, name = sp + 32;
    for (uint32_t i = 0; i < 8; i += 2) {
        x.c->r[3] = (uint32_t)(int32_t)x.at<int8_t>(kLetters57 + i);
        x.c->r[2] = (uint32_t)(int32_t)x.at<int8_t>(kLetters57 + i + 1);
        x.at<uint8_t>(letters + i) = (uint8_t)x.c->r[3];
        x.at<uint8_t>(letters + i + 1) = (uint8_t)x.c->r[2];
    }
    x.c->r[4] = 0; x.c->r[6] = kLetters57 + 8; x.c->r[5] = letters + 8;
    go(x, tFormat57, name, kRecipeFile57, id);
    if (go(x, tOpen57, kArchive57, name, 0) != 0) {
        x.c->r[5] = 0x088F0000u;
        go(x, tCopyText57, name, kNameFile57);
        const uint32_t lang = go(x, tLanguage57);
        x.c->r[2] = (uint32_t)(int32_t)x.at<int8_t>(lang + sp + 24);
        x.at<uint8_t>(name + 12) = (uint8_t)x.c->r[2];
        const uint32_t table = go(x, tOpen57, kArchive57, name, 0);
        go(x, tEntry57, table, id);
    } else {
        x.c->r[2] = 0;
    }
    pop(x, 64, 12, {{16, 8}});
}
REG(RecipeNameGet, false, nullptr)
