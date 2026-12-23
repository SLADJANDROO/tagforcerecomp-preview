/* libfield: the bag screen's window set and four detail windows. */
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "field_data.h"
#include "field_functions.h"

#define MODULE "libfield"

namespace {
using namespace field;

constexpr uint32_t kBagWindowState = 0x099968A0;
constexpr uint32_t kBagWindowStateBytes = 1800;
constexpr uint32_t kBagWindowSet = 0x099968B4;
constexpr uint32_t kBagDetailWindows = 0x099969F0;
constexpr int32_t kBagDetailWindowCount = 4;
constexpr uint32_t kBagDetailWindowStride = 288;
constexpr uint32_t kBagOpenSound = 25110;

/* FUN_091ddcbc: clear the bag UI, initialize its window set and play its open sound. */
void swap_InitializeBagWindows(SwapCtx &x) {
    x.callNid(ehsys::nid::MemSet, guest(x, kBagWindowState), 0, kBagWindowStateBytes);
    const uint32_t heap = x.callLocal(fn::HeapHandle);
    x.callNid(ehsys::nid::InitWindowSet, guest(x, kBagWindowSet), heap);
    x.ret(x.callLocal(fn::PlaySoundWhenReady, kBagOpenSound, 0));
}
SwapReg reg_InitializeBagWindows({"libfield.InitializeBagWindows", MODULE, offsetOf(0x091DDCBC), swap_InitializeBagWindows});

/* FUN_091ddd08: release the window set and clear the four bag detail windows. */
void swap_ReleaseBagWindows(SwapCtx &x) {
    x.callNid(ehsys::nid::FreeWindowSet, guest(x, kBagWindowSet));
    uint32_t result = 0;
    for (int32_t i = 0; i < kBagDetailWindowCount; i++) {
        const uint32_t address = guest(x, kBagDetailWindows + (uint32_t)i * kBagDetailWindowStride);
        result = x.callNid(ehsys::nid::ClearWindow, address);
    }
    x.ret(result);
}
SwapReg reg_ReleaseBagWindows({"libfield.ReleaseBagWindows", MODULE, offsetOf(0x091DDD08), swap_ReleaseBagWindows});

}  // namespace
