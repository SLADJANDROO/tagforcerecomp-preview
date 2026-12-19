/* Primary entries of EU functions that consist of consecutive 8-byte stubs, each
 * loading a constant request code and tail-calling a shared step. Only the primary
 * (first) stub is replaced; the secondary stubs stay generated because hooks fire
 * at the primary address only. See docs/tf1effects/ENTRY_STUB_FORWARDERS_B.md. */
#include "entry_stub_forwarders.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t StepA508 = offsetOf(0x09EAA508);
constexpr uint32_t StepB154 = offsetOf(0x09EAB154);
constexpr uint32_t StepB830 = offsetOf(0x09EAB830);
} // namespace fn

/** Argument 0 is inverted (1 - value) and argument 1 is the code; r2 is 1 on entry to the callee. */
template <uint32_t Step, uint32_t Code>
void withInvertedFirstArgument(SwapCtx &x) {
    x.c->r[2] = 1;
    entry_stub::Arguments args(x);
    args.values[0] = 1u - x.arg(0);
    args.values[1] = Code;
    args.forwardTo(x, Step);
}

// clang-format off
#define STUB(NAME, ADDR, FN) SwapReg r##NAME({"libduel_eng." #NAME, "libduel_eng", offsetOf(ADDR), FN})
STUB(ForwardCode5200ToStepA508, 0x09EAAB88, (entry_stub::withSecondArgumentCode<fn::StepA508, 5200>));
STUB(ForwardCode4481ToStepB154, 0x09EAB264, (entry_stub::withSecondArgumentCode<fn::StepB154, 4481>));
STUB(ForwardCode5453ToStepA508, 0x09EAB56C, (entry_stub::withSecondArgumentCode<fn::StepA508, 5453>));
STUB(ForwardInvertedCode4967ToStepB830, 0x09EABA28, (withInvertedFirstArgument<fn::StepB830, 4967>));
STUB(ForwardCode4738ToStepA508, 0x09EABC24, (entry_stub::withSecondArgumentCode<fn::StepA508, 4738>));
#undef STUB
// clang-format on
} // namespace
