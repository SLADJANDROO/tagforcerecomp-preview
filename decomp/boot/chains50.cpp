/* BOOT swaps: a fiftieth set of short call chains: building a two-part panel on the current layer and drawing a
 * text line at a given row with the default colours (see small.h, README.md). */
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

const uint32_t tCtx50 = off(0x088340D4), tNodeFind50 = off(0x0883A9E4), tNodeChild50 = off(0x0883AE34),
               tLayerAttach50 = off(0x08834D34), tCellSize50 = off(0x08839D68), tCellRange50 = off(0x08839B70);
const uint32_t tColour50 = off(0x08840E6C), tModeGet50 = off(0x08846A7C), tFontSet50 = off(0x08846D4C),
               tSpacing50 = off(0x0884474C), tWidth50 = off(0x0884479C), tAlign50 = off(0x08846B6C),
               tDraw50 = off(0x08844F40), tFinish50 = off(0x08846D98), tModeSet50 = off(0x08846A64);
const uint32_t kLayer50 = 0x08BF0CE0u, kColours50 = 0x088EE880u;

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

/* 0885A1BC (node): with a current layer and bit 3 of the context flags set, finds the node, takes its first child,
 * attaches it to the layer, sizes it 23 x 11 cells and sets two cell ranges; returns the last result (else the node) */
static void swap_LayerPanelBuild(SwapCtx &x) {
    push(x, 16, 12, {{16, 8}});
    x.c->r[2] = W(x, kLayer50);
    x.c->r[16] = A(x, 0);
    if (x.c->r[2] != 0) {
        go(x, tCtx50);
        x.c->r[2] = (W(x, x.c->r[2]) >> 3) & 1;
        if (x.c->r[2] != 0) {
            go(x, tNodeFind50, x.c->r[16], 0xFFFFFFFFu);
            x.c->r[16] = x.c->r[2];
            go(x, tNodeChild50, x.c->r[16], 0, 0);
            const uint32_t child = x.c->r[2];
            x.c->r[2] = 0x08BF0000u;
            go(x, tLayerAttach50, child, W(x, kLayer50));
            x.c->r[8] = 11;
            go(x, tCellSize50, x.c->r[2], 23, 11, 23);
            x.c->r[8] = 65; x.c->r[9] = 79; x.c->r[10] = 0; x.c->r[11] = 0;
            go(x, tCellRange50, x.c->r[2], 4, 3, 0);
            x.c->r[8] = 65; x.c->r[9] = 90; x.c->r[10] = 0; x.c->r[11] = 0;
            go(x, tCellRange50, x.c->r[2], 92, 3, 0);
            x.c->r[16] = x.c->r[2];
        }
    }
    x.c->r[2] = x.c->r[16];
    pop(x, 16, 12, {{16, 8}});
}
REG(LayerPanelBuild, false, nullptr)

/* 08856A24 (text, x, y, colour): copies the four default colours to the stack, builds the draw colours from them,
 * saves the text mode, sets the font, spacing 9/11, no width limit and alignment 1, draws at (x*64, y*64) with width
 * (480-x)*64, finishes, restores the mode and returns the finish result */
static void swap_TextDrawAtRow(SwapCtx &x) {
    const uint32_t text = A(x, 0), px = A(x, 1), py = A(x, 2), colour = A(x, 3);
    push(x, 80, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
    const uint32_t sp = R(x, 29);
    x.c->r[18] = text; x.c->r[17] = px; x.c->r[16] = py;
    for (uint32_t i = 0; i < 4; i++) x.at<uint16_t>(sp + 72 + 2 * i) = x.at<uint16_t>(kColours50 + 2 * i);
    x.c->r[3] = (uint32_t)(int32_t)x.at<int16_t>(kColours50 + 4);
    x.c->r[2] = (uint32_t)(int32_t)x.at<int16_t>(kColours50 + 6);
    go(x, tColour50, sp + 40, sp + 72, colour);
    go(x, tModeGet50);
    x.c->r[19] = x.c->r[2] & 0xFFFF;
    go(x, tFontSet50, text);
    go(x, tSpacing50, 9, 11);
    go(x, tWidth50, 0xFFFFFFFFu);
    go(x, tAlign50, 1);
    x.c->r[2] = 480 - px;
    go(x, tDraw50, px << 6, py << 6, (480 - px) << 6, sp + 40);
    go(x, tFinish50);
    x.c->r[18] = x.c->r[2];
    go(x, tModeSet50, x.c->r[19] & 0xFFFF);
    x.c->r[2] = x.c->r[18];
    pop(x, 80, 28, {{19, 24}, {18, 20}, {17, 16}, {16, 12}});
}
REG(TextDrawAtRow, false, nullptr)
