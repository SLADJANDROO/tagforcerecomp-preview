/* Three EU small steps: a statistic difference, a flag-gated request result and a
 * packed command-49 publisher. See docs/tf1effects/CLOSING_SMALL_STEPS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t CalculateFieldCardStatistics = offsetOf(0x09F56DA8);
constexpr uint32_t RequestWithPointer = offsetOf(0x09F17138);
constexpr uint32_t PublishCommand = offsetOf(0x09F62D88);
} // namespace fn
namespace site {
constexpr uint32_t Statistics = 0x09E7E874, Request = 0x09F17908;
}

constexpr uint32_t kFrameBytes = 64, kSavedReturnInFrame = 12;
constexpr uint32_t kOutputInFrame = 20;
constexpr uint32_t kAttackInOutput = 0x14, kDefenseInOutput = 0x18;
constexpr uint32_t kRequestAccepted = 2048;
constexpr uint32_t kCommand49 = 49, kSelectorTen = 10;
constexpr uint32_t kNibble = 0xF, kByte = 0xFF, kLow16 = 0xFFFF;

/** Output of the field-statistics calculator: only the two statistics used here
 * are named; the rest of the buffer is left as the calculator wrote it. */
struct StatisticsOutput {
    uint8_t unknown00[kAttackInOutput];
    uint32_t attack;
    uint32_t defense;
};
static_assert(offsetof(StatisticsOutput, attack) == kAttackInOutput);
static_assert(offsetof(StatisticsOutput, defense) == kDefenseInOutput);

/** Calculated defense minus calculated attack of (player, position). The
 * original keeps the return address at +12 of its 64-byte frame and hands the
 * calculator the output buffer at +20. */
void statisticDifference(SwapCtx &x) {
    GuestStack frame(x, kFrameBytes);
    // Reload from guest memory after the call, including any callee writes.
    x.at<uint32_t>(frame.addr() + kSavedReturnInFrame) = x.c->r[31];
    const uint32_t output = frame.addr() + kOutputInFrame;
    x.c->r[6] = output;
    step::callWithReturnSite(x, fn::CalculateFieldCardStatistics, site::Statistics);
    const StatisticsOutput &stats = x.at<StatisticsOutput>(output);
    x.c->r[3] = stats.defense;
    x.c->r[2] = stats.attack;
    x.c->r[31] = x.at<uint32_t>(frame.addr() + kSavedReturnInFrame);
    x.ret(stats.defense - stats.attack);
}

/** Forwards the optional pointer global with (arg0, arg1, arg2) to the shared
 * request; the result is 2048 when it is nonzero and 0 otherwise. */
void requestAcceptedFlag(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1), third = x.arg(2);
    x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kDuel47DCValuePointer));
    x.c->r[4] = x.at<uint32_t>(x.moved(kDuel47DCValuePointer, kModuleBase));
    x.c->r[5] = first;
    x.c->r[6] = second;
    x.c->r[7] = third;
    const uint32_t requestResult = step::callWithReturnSite(x, fn::RequestWithPointer, site::Request);
    x.ret(requestResult != 0 ? kRequestAccepted : 0);
}

// Command 49, selector 10. The first payload word is argument 0.
// The second word holds arg1[15:0], arg2[3:0], arg4[3:0], arg3[7:0]
// from least to most significant. Keep both pieces visible to the publisher.
void publishSelectorTenNibbles(SwapCtx &x) {
    const uint32_t lowHalf = x.arg(1) & kLow16;
    const uint32_t upperFields = ((x.arg(2) & kNibble) << 16) |
                                 ((x.arg(4) & kNibble) << 20) |
                                 ((x.arg(3) & kByte) << 24);
    x.c->r[2] = lowHalf;
    x.c->r[3] = upperFields;
    x.ret(contextCall(x, fn::PublishCommand, kCommand49, kSelectorTen, x.arg(0), lowHalf | upperFields));
}

// clang-format off
SwapReg rDiff({"libduel_eng.CalculatedDefenseMinusAttack","libduel_eng",offsetOf(0x09E7E864),statisticDifference});
SwapReg rAccept({"libduel_eng.RequestAcceptedFlag","libduel_eng",offsetOf(0x09F178E4),requestAcceptedFlag});
SwapReg rPublish({"libduel_eng.PublishCommand49Selector10Nibbles","libduel_eng",offsetOf(0x09EB1380),publishSelectorTenNibbles});
// clang-format on
} // namespace
