/* Primary entries of EU functions that consist of consecutive 8-byte stubs, each
 * loading a constant request code and tail-calling a shared step. Only the primary
 * (first) stub is replaced; the secondary stubs stay generated because hooks fire
 * at the primary address only. See docs/tf1effects/ENTRY_STUB_FORWARDERS.md. */
#include "entry_stub_forwarders.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t Step6850 = offsetOf(0x09EA6850);
constexpr uint32_t Step772C = offsetOf(0x09EA772C);
constexpr uint32_t Step78D4 = offsetOf(0x09EA78D4);
constexpr uint32_t Step7A04 = offsetOf(0x09EA7A04);
constexpr uint32_t Step6D54 = offsetOf(0x09EA6D54);
constexpr uint32_t Step6C0C = offsetOf(0x09EA6C0C);
constexpr uint32_t Step8A90 = offsetOf(0x09EA8A90);
constexpr uint32_t StepA640 = offsetOf(0x09EAA640);
constexpr uint32_t StepA508 = offsetOf(0x09EAA508);
} // namespace fn

/** Argument 0 becomes the constant request code instead. */
template <uint32_t Step, uint32_t Code>
void withFirstArgumentCode(SwapCtx &x) {
    entry_stub::Arguments args(x);
    args.values[0] = Code;
    args.forwardTo(x, Step);
}
/** Argument 1 is the code and argument 2 a constant count. */
template <uint32_t Step, uint32_t Code, uint32_t Count>
void withCodeAndCount(SwapCtx &x) {
    entry_stub::Arguments args(x);
    args.values[1] = Code;
    args.values[2] = Count;
    args.forwardTo(x, Step);
}

// clang-format off
#define STUB(NAME, ADDR, FN) SwapReg r##NAME({"libduel_eng." #NAME, "libduel_eng", offsetOf(ADDR), FN})
STUB(ForwardCode4559ToStep6850, 0x09EA7340, (entry_stub::withSecondArgumentCode<fn::Step6850, 4559>));
STUB(ForwardCode0ToStep772C, 0x09EA78C4, (entry_stub::withSecondArgumentCode<fn::Step772C, 0>));
STUB(ForwardCode5657ToStep78D4, 0x09EA79F4, (entry_stub::withSecondArgumentCode<fn::Step78D4, 5657>));
STUB(ForwardCode5129ToStep7A04, 0x09EA7B24, (entry_stub::withSecondArgumentCode<fn::Step7A04, 5129>));
STUB(ForwardCode5796ToStep7A04, 0x09EA7B94, (entry_stub::withSecondArgumentCode<fn::Step7A04, 5796>));
STUB(ForwardCode5222ToStep6D54, 0x09EA82A4, (entry_stub::withSecondArgumentCode<fn::Step6D54, 5222>));
STUB(ForwardFirstCode6066ToStep6C0C, 0x09EA84C8, (withFirstArgumentCode<fn::Step6C0C, 6066>));
STUB(ForwardCode4667Count3ToStep8A90, 0x09EA8B80, (withCodeAndCount<fn::Step8A90, 4667, 3>));
STUB(ForwardCode5268ToStepA640, 0x09EAA910, (entry_stub::withSecondArgumentCode<fn::StepA640, 5268>));
STUB(ForwardCode4559ToStepA508, 0x09EAAA28, (entry_stub::withSecondArgumentCode<fn::StepA508, 4559>));
#undef STUB
// clang-format on
} // namespace
