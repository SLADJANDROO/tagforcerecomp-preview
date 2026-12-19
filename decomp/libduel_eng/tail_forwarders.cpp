/* EU one-to-five-instruction tail forwarders: each fixes or moves a few
 * argument registers and jumps to a shared native step.
 * See docs/tf1effects/TAIL_FORWARDERS.md. */
#include "entry_stub_forwarders.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ForwardA = offsetOf(0x09F5A224);
constexpr uint32_t QueryStepWithConstant = offsetOf(0x09EAA640);
constexpr uint32_t ZeroSelectorStep = offsetOf(0x09EAD110);
constexpr uint32_t AllBitsSelectorStep = offsetOf(0x09EB49D0);
constexpr uint32_t DualArgumentStepA = offsetOf(0x09F2B0E0);
constexpr uint32_t DualArgumentStepB = offsetOf(0x09F2CCB4);
constexpr uint32_t ModeFourteenStep = offsetOf(0x09F2E9CC);
constexpr uint32_t GlobalAddressStep = offsetOf(0x09F4BAE0);
constexpr uint32_t ForwardB = offsetOf(0x09E73DAC);
constexpr uint32_t ForwardC = offsetOf(0x09E715EC);
} // namespace fn

constexpr uint32_t kUnmappedGlobal = 0x09F7DA84;

using entry_stub::Arguments;

void forwardA(SwapCtx &x) { Arguments(x).forwardTo(x, fn::ForwardA); }
void forwardB(SwapCtx &x) { Arguments(x).forwardTo(x, fn::ForwardB); }
void forwardC(SwapCtx &x) { Arguments(x).forwardTo(x, fn::ForwardC); }

void queryStepWithConstant(SwapCtx &x) {
    Arguments args(x);
    args.values[1] = 5119;
    args.forwardTo(x, fn::QueryStepWithConstant);
}

void zeroSelectorStep(SwapCtx &x) {
    Arguments args(x);
    args.values[1] = 0;
    args.forwardTo(x, fn::ZeroSelectorStep);
}

void allBitsSelectorStep(SwapCtx &x) {
    Arguments args(x);
    args.values[2] = 0xFFFFFFFFu;
    args.forwardTo(x, fn::AllBitsSelectorStep);
}

// Insert mode 11 before the three original arguments at positions 1..3.
// The original argument 4 is discarded. Arguments 5..7 pass through.
void insertDualMode(SwapCtx &x, uint32_t stepOffset) {
    Arguments args(x);
    args.values[1] = 11;
    args.values[2] = x.arg(1);
    args.values[3] = x.arg(2);
    args.values[4] = x.arg(3);
    x.c->r[2] = x.arg(2); // Scratch value visible at callee entry.
    args.forwardTo(x, stepOffset);
}

void dualArgumentStepA(SwapCtx &x) { insertDualMode(x, fn::DualArgumentStepA); }
void dualArgumentStepB(SwapCtx &x) { insertDualMode(x, fn::DualArgumentStepB); }

void modeFourteenStep(SwapCtx &x) {
    Arguments args(x);
    args.values[3] = 14;
    args.values[4] = 0;
    args.values[5] = 0;
    args.forwardTo(x, fn::ModeFourteenStep);
}

void globalAddressStep(SwapCtx &x) {
    Arguments args(x);
    args.values[1] = x.moved(kUnmappedGlobal, kModuleBase);
    args.forwardTo(x, fn::GlobalAddressStep);
}

// clang-format off
SwapReg rA({"libduel_eng.ForwardToStep5A224","libduel_eng",offsetOf(0x09E7E5C0),forwardA});
SwapReg rQ({"libduel_eng.QueryStepWithSelector5119","libduel_eng",offsetOf(0x09EAA77C),queryStepWithConstant});
SwapReg rZ({"libduel_eng.ZeroSelectorStep","libduel_eng",offsetOf(0x09EAE3CC),zeroSelectorStep});
SwapReg rAll({"libduel_eng.AllBitsSelectorStep","libduel_eng",offsetOf(0x09EB49C8),allBitsSelectorStep});
SwapReg rDualA({"libduel_eng.DualArgumentStepA","libduel_eng",offsetOf(0x09F2B990),dualArgumentStepA});
SwapReg rDualB({"libduel_eng.DualArgumentStepB","libduel_eng",offsetOf(0x09F2BCEC),dualArgumentStepB});
SwapReg rMode({"libduel_eng.ModeFourteenStep","libduel_eng",offsetOf(0x09F2F308),modeFourteenStep});
SwapReg rTable({"libduel_eng.GlobalAddressStep","libduel_eng",offsetOf(0x09F623E8),globalAddressStep});
SwapReg rB({"libduel_eng.ForwardToStep73DAC","libduel_eng",offsetOf(0x09F625E4),forwardB});
SwapReg rC({"libduel_eng.ForwardToStep715EC","libduel_eng",offsetOf(0x09F62BDC),forwardC});
// clang-format on
} // namespace
