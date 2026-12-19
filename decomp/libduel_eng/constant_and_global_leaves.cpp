/* EU leaf functions: constant results and plain reads or clears of module globals.
 * See docs/tf1effects/CONSTANT_AND_GLOBAL_LEAVES.md. */
#include "../common/swap.h"
#include "duel_data.h"

namespace {
using namespace duel_eng;

// Module-relative globals; their purpose is not established.
constexpr uint32_t kConditionalValueBlock = 0x111CC0;   // see ConditionalValueBlock
constexpr uint32_t kUnknownHalfword = 0x111D1E; // 16-bit global read by one leaf
constexpr uint32_t kUnknownWord = 0x10CF8C;     // 32-bit global read by one leaf

/** Three words of a global block; the bytes between are never touched here. */
struct ConditionalValueBlock {
    uint32_t value;
    uint32_t readEnabled;
    uint8_t untouched08[8];
    uint32_t clearedWord10;
};
static_assert(offsetof(ConditionalValueBlock, readEnabled) == 0x04 && offsetof(ConditionalValueBlock, clearedWord10) == 0x10);

/** The originals are two instructions: load a small constant into r2 and return. */
void alwaysFalse(SwapCtx &x) { x.ret(0); }
void alwaysTrue(SwapCtx &x) { x.ret(1); }

/** Returns the unsigned halfword global. */
void readUnknownHalfword(SwapCtx &x) { x.ret(x.at<uint16_t>(x.addr(kUnknownHalfword))); }
/** Returns the 32-bit global. */
void readUnknownWord(SwapCtx &x) { x.ret(x.at<uint32_t>(x.addr(kUnknownWord))); }
/** Reset leaves the enable word and intervening bytes intact. r3 keeps the upper half of the relocated
 * address used by the last store. */
void clearConditionalValueBlock(SwapCtx &x) {
    auto &block = x.at<ConditionalValueBlock>(x.addr(kConditionalValueBlock));
    block.value = 0;
    block.clearedWord10 = 0;
    x.c->r[3] = (x.addr(kConditionalValueBlock + offsetof(ConditionalValueBlock, clearedWord10)) + 0x8000u) & 0xFFFF0000u;
}
/** Returns value when readEnabled is nonzero, otherwise 0. */
void readValueIfEnabled(SwapCtx &x) {
    const auto &block = x.at<ConditionalValueBlock>(x.addr(kConditionalValueBlock));
    x.ret(block.readEnabled ? block.value : 0);
}

// clang-format off
SwapReg rF1({"libduel_eng.AlwaysFalseStubA","libduel_eng",offsetOf(0x09E6B800),alwaysFalse});
SwapReg rF2({"libduel_eng.AlwaysFalseStubB","libduel_eng",offsetOf(0x09EECC10),alwaysFalse});
SwapReg rT1({"libduel_eng.AlwaysTrueStubA","libduel_eng",offsetOf(0x09E72798),alwaysTrue});
SwapReg rT2({"libduel_eng.AlwaysTrueStubB","libduel_eng",offsetOf(0x09E830AC),alwaysTrue});
SwapReg rT3({"libduel_eng.AlwaysTrueStubC","libduel_eng",offsetOf(0x09E9822C),alwaysTrue});
SwapReg rT4({"libduel_eng.AlwaysTrueStubD","libduel_eng",offsetOf(0x09EB18A0),alwaysTrue});
SwapReg rHalf({"libduel_eng.ReadUnknownHalfword111D1E","libduel_eng",offsetOf(0x09E99AB4),readUnknownHalfword});
SwapReg rWord({"libduel_eng.ReadUnknownWord10CF8C","libduel_eng",offsetOf(0x09F17920),readUnknownWord});
SwapReg rClear({"libduel_eng.ClearUnknownBlock111CC0","libduel_eng",offsetOf(0x09E9CDAC),clearConditionalValueBlock});
SwapReg rGate({"libduel_eng.ReadUnknown00IfUnknown04","libduel_eng",offsetOf(0x09E9C6A8),readValueIfEnabled});
// clang-format on
} // namespace
