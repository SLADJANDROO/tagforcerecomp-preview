/* libstory: the story script's money gain/loss operations. */
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "story_data.h"
#include "story_functions.h"

#define MODULE "libstory"

namespace {
using namespace story;

constexpr uint32_t kMoneyHandler = 26;

uint16_t currentRegisterValue(SwapCtx &x) {
    const uint32_t table = datum<uint32_t>(x, kScriptRegisterTablePointer);
    const uint32_t index = datum<uint32_t>(x, kScriptRegisterCursor);
    return x.at<ScriptRegister>(table + index * sizeof(ScriptRegister)).value;
}

void runMoneyHandler(SwapCtx &x, int32_t amount) {
    GuestStack argument(x, sizeof(uint32_t));
    x.at<uint32_t>(argument.addr()) = (uint32_t)amount;
    if (x.callNid(field_nid::InvokeHandler, kMoneyHandler, argument.addr()) == 0) { x.ret(0); return; }

    GuestStack result(x, sizeof(uint32_t));
    uint32_t done;
    do {
        done = x.callNid(field_nid::HandlerDone, kMoneyHandler, result.addr());
        if (done == 0) x.callNid(ehsys::nid::WaitFrame);
    } while (done == 0);
    x.ret(done);
}

/* FUN_08f01ad0: pass the active script register to the field's money handler. */
void swap_BeginMoneyGain(SwapCtx &x) { runMoneyHandler(x, (int32_t)currentRegisterValue(x)); }
SwapReg reg_BeginMoneyGain({"libstory.BeginMoneyGain", MODULE, offsetOf(0x08F01AD0), swap_BeginMoneyGain});

/* FUN_08f01b60: pass the negated active script register to the same handler. */
void swap_BeginMoneyLoss(SwapCtx &x) { runMoneyHandler(x, -(int32_t)currentRegisterValue(x)); }
SwapReg reg_BeginMoneyLoss({"libstory.BeginMoneyLoss", MODULE, offsetOf(0x08F01B60), swap_BeginMoneyLoss});

}  // namespace
