/* The duel manager's small ring buffer for 16-byte events. */
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "result_screen.h"

#include <stddef.h>
#include <stdint.h>

#define MODULE "libduel_mgr"

namespace {
using namespace duel_mgr;
namespace nid = ehsys::nid;

constexpr uint32_t kEventQueue = 0x09A148B8;
constexpr uint32_t kEventQueueCapacity = 16;
constexpr uint32_t kResetDuelManagerEventQueueAddress = 0x08EFEAA4;
constexpr uint32_t kEnqueueDuelManagerEventAddress = 0x08EFEAB8;
constexpr uint32_t kTryCopyNextDuelManagerEventAddress = 0x08EFEB10;
constexpr uint32_t kUpdateCurrentDuelManagerEventAddress = 0x08EFEB58;
constexpr uint32_t off(uint32_t address) { return address - kModuleBase; }

struct DuelManagerEvent {
    uint8_t unknown00[16];
};

struct DuelManagerEventQueue {
    uint16_t readIndex;
    uint16_t writeIndex;
    DuelManagerEvent events[kEventQueueCapacity];
};
static_assert(offsetof(DuelManagerEventQueue, events) == 4, "event entries follow the two indexes");
static_assert(sizeof(DuelManagerEvent) == 16, "event record size");
static_assert(sizeof(DuelManagerEventQueue) == 260, "event queue size");

uint32_t eventAddress(uint16_t index) {
    return kEventQueue + offsetof(DuelManagerEventQueue, events) + index * sizeof(DuelManagerEvent);
}

void swap_ResetDuelManagerEventQueue(SwapCtx &x) {
    x.c->r[4] = kEventQueue;
    x.c->r[5] = 0;
    x.c->r[6] = sizeof(DuelManagerEventQueue);
    x.ret(x.callNidKeepRegs(nid::MemSet));
}
void eventQueueRegions(SwapCtx &, Regions &out) {
    out.push_back({kEventQueue, sizeof(DuelManagerEventQueue)});
}
SwapReg reg_ResetDuelManagerEventQueue({"libduel_mgr.ResetDuelManagerEventQueue", MODULE,
                                        off(kResetDuelManagerEventQueueAddress), swap_ResetDuelManagerEventQueue,
                                        false, eventQueueRegions});

void swap_EnqueueDuelManagerEvent(SwapCtx &x) {
    DuelManagerEventQueue &queue = x.at<DuelManagerEventQueue>(kEventQueue);
    const uint32_t writeIndex = queue.writeIndex;
    const uint32_t destination = eventAddress((uint16_t)writeIndex);
    const uint32_t source = x.arg(0);

    x.c->r[4] = destination;
    x.c->r[5] = source;
    x.c->r[6] = sizeof(DuelManagerEvent);
    const uint32_t copyResult = x.callNidKeepRegs(nid::MemCopy);

    uint32_t nextIndex = writeIndex + 1;
    if (nextIndex >= kEventQueueCapacity) nextIndex = 0;
    queue.writeIndex = (uint16_t)nextIndex;
    x.ret(copyResult);
}
SwapReg reg_EnqueueDuelManagerEvent({"libduel_mgr.EnqueueDuelManagerEvent", MODULE,
                                     off(kEnqueueDuelManagerEventAddress), swap_EnqueueDuelManagerEvent,
                                     false, eventQueueRegions});

void swap_TryCopyNextDuelManagerEvent(SwapCtx &x) {
    const DuelManagerEventQueue &queue = x.at<DuelManagerEventQueue>(kEventQueue);
    if (queue.readIndex == queue.writeIndex) {
        x.ret(0);
        return;
    }

    const uint32_t destination = x.arg(0);
    const uint32_t source = eventAddress(queue.readIndex);
    x.c->r[4] = destination;
    x.c->r[5] = source;
    x.c->r[6] = sizeof(DuelManagerEvent);
    x.callNidKeepRegs(nid::MemCopy);
    x.ret(1);
}
void nextEventOutputRegions(SwapCtx &x, Regions &out) {
    const DuelManagerEventQueue &queue = x.at<DuelManagerEventQueue>(kEventQueue);
    if (queue.readIndex != queue.writeIndex) out.push_back({x.arg(0), sizeof(DuelManagerEvent)});
}
SwapReg reg_TryCopyNextDuelManagerEvent({"libduel_mgr.TryCopyNextDuelManagerEvent", MODULE,
                                         off(kTryCopyNextDuelManagerEventAddress), swap_TryCopyNextDuelManagerEvent,
                                         false, nextEventOutputRegions});

void swap_UpdateCurrentDuelManagerEvent(SwapCtx &x) {
    const DuelManagerEventQueue &queue = x.at<DuelManagerEventQueue>(kEventQueue);
    const uint32_t destination = eventAddress(queue.readIndex);
    const uint32_t source = x.arg(0);
    x.c->r[4] = destination;
    x.c->r[5] = source;
    x.c->r[6] = sizeof(DuelManagerEvent);
    x.ret(x.callNidKeepRegs(nid::MemCopy));
}
SwapReg reg_UpdateCurrentDuelManagerEvent({"libduel_mgr.UpdateCurrentDuelManagerEvent", MODULE,
                                           off(kUpdateCurrentDuelManagerEventAddress), swap_UpdateCurrentDuelManagerEvent,
                                           false, eventQueueRegions});
}  // namespace
