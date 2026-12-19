/* EU thin wrappers that tail-call the shared command publisher with command 49
 * and a selector. See docs/tf1effects/HOST_COMMAND49_WRAPPERS.md. */
#include "command49.h"

namespace {
using namespace duel_eng;

// Each entry below describes the two words sent for that selector.
// Preserve separate entry points even when the payload layout is identical.
void publishSelector1(SwapCtx &x)  { command49::publish(x, 1, x.arg(0), 0); }
void publishSelector2(SwapCtx &x)  { command49::publish(x, 2, x.arg(0), x.arg(1)); }
void publishSelector4(SwapCtx &x)  { command49::publish(x, 4, 231, x.arg(0)); }
void publishSelector5(SwapCtx &x)  { command49::publish(x, 5, x.arg(0), x.arg(1)); }
void publishSelector6(SwapCtx &x)  { command49::publishHalves(x, 6, x.arg(2)); }
void publishSelector8(SwapCtx &x)  { command49::publish(x, 8, x.arg(0), 0); }

// The flagged variant fixes bits 16..23 and clears bits 24..31.
void publishSelector9Flagged(SwapCtx &x) { command49::publishHalves(x, 9, 0x00FF); }
void publishSelector9Packed(SwapCtx &x)  { command49::publishHalves(x, 9, x.arg(2)); }

void publishSelector10(SwapCtx &x) { command49::publishSelector10(x, 1); }
void publishSelector11(SwapCtx &x) { command49::publish(x, 11, 0, 0); }
void publishSelector12(SwapCtx &x) { command49::publish(x, 12, x.arg(0), 0); }
void publishSelector13(SwapCtx &x) { command49::publish(x, 13, x.arg(0), x.arg(1)); }

// clang-format off
SwapReg rS1({"libduel_eng.PublishCommand49Selector1","libduel_eng",offsetOf(0x09EB1138),publishSelector1});
SwapReg rS2({"libduel_eng.PublishCommand49Selector2","libduel_eng",offsetOf(0x09EB114C),publishSelector2});
SwapReg rS4({"libduel_eng.PublishCommand49Selector4","libduel_eng",offsetOf(0x09EB1290),publishSelector4});
SwapReg rS5({"libduel_eng.PublishCommand49Selector5","libduel_eng",offsetOf(0x09EB12A4),publishSelector5});
SwapReg rS6({"libduel_eng.PublishCommand49Selector6","libduel_eng",offsetOf(0x09EB12B8),publishSelector6});
SwapReg rS8({"libduel_eng.PublishCommand49Selector8","libduel_eng",offsetOf(0x09EB12F8),publishSelector8});
SwapReg rS9F({"libduel_eng.PublishCommand49Selector9Flagged","libduel_eng",offsetOf(0x09EB130C),publishSelector9Flagged});
SwapReg rS9P({"libduel_eng.PublishCommand49Selector9Packed","libduel_eng",offsetOf(0x09EB1328),publishSelector9Packed});
SwapReg rS11({"libduel_eng.PublishCommand49Selector11","libduel_eng",offsetOf(0x09EB13C0),publishSelector11});
SwapReg rS12({"libduel_eng.PublishCommand49Selector12","libduel_eng",offsetOf(0x09EB13D4),publishSelector12});
SwapReg rS10({"libduel_eng.PublishCommand49Selector10","libduel_eng",offsetOf(0x09EB1348),publishSelector10});
SwapReg rS13({"libduel_eng.PublishCommand49Selector13","libduel_eng",offsetOf(0x09EB13E8),publishSelector13});
// clang-format on
} // namespace
