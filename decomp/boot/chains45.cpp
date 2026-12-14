/* BOOT swaps: a forty-fifth set of short call chains: finding an entry's data inside a pack file and posting a
 * network entry's message (see small.h, README.md). */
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

const uint32_t tPackValid45 = off(0x08833600), tPackFind45 = off(0x08833530), tPackSize45 = off(0x088338A8);
const uint32_t tNetState45 = off(0x0886749C), tFill45 = off(0x0880E140), tCopy45 = off(0x0880DD1C);
const uint32_t tNetPrepare45 = off(0x0886868C), tNetNext45 = off(0x088669D8);
const uint32_t kNetEntries45 = 0x08E26970u, kNetMessage45 = 0x08E26F3Cu;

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

/* 08833540 (pack, key, sizeOut): the address of entry `key`'s data inside a valid pack, its size written to
 * sizeOut when given; 0 when the pack is missing or invalid or the entry is not found */
static void swap_PackEntryData(SwapCtx &x) {
    const uint32_t pack = A(x, 0), key = A(x, 1), sizeOut = A(x, 2);
    push(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
    x.c->r[18] = pack; x.c->r[16] = key; x.c->r[17] = sizeOut;
    uint32_t result = 0;
    if (pack != 0 && go(x, tPackValid45) != 0) {
        x.c->r[5] = key;
        const uint32_t entry = go(x, tPackFind45, pack);
        x.c->r[16] = entry;
        if (entry != 0) {
            if (sizeOut != 0) W(x, sizeOut) = go(x, tPackSize45, pack, entry);
            x.c->r[2] = W(x, entry + 4);
            result = pack + x.c->r[2];
        }
    }
    x.c->r[2] = result;
    pop(x, 16, 12, {{18, 8}, {17, 4}, {16, 0}});
}
REG(PackEntryData, false, nullptr)

/* 0886766C (index, src): when the network is in state 11 and entry `index` (164 bytes each) is in state 2, puts
 * 50 bytes from src+16 into the cleared message buffer and sends it on; returns 1, else 0 */
static void swap_NetEntryPost(SwapCtx &x) {
    const uint32_t index = A(x, 0), src = A(x, 1);
    push(x, 16, 12, {{17, 8}, {16, 4}});
    x.c->r[17] = index; x.c->r[16] = src;
    uint32_t result = 0;
    const uint32_t state = go(x, tNetState45);
    x.c->r[3] = 11;
    if (state == 11) {
        x.c->r[2] = kNetEntries45 + index * 164;
        x.c->r[3] = W(x, x.c->r[2]);
        x.c->r[2] = 2;
        if (x.c->r[3] == 2) {
            go(x, tFill45, kNetMessage45, 0, 128);
            go(x, tCopy45, kNetMessage45, src + 16, 50);
            go(x, tNetPrepare45, index);
            go(x, tNetNext45, 13);
            result = 1;
        }
    }
    x.c->r[2] = result;
    pop(x, 16, 12, {{17, 8}, {16, 4}});
}
REG(NetEntryPost, false, nullptr)
