/* libfield: cleanup for the background, character, and general resource-load tables. */
#include "../common/ehsys.h"
#include "../common/swap.h"
#include "field_data.h"

#define MODULE "libfield"

namespace {
using namespace field;

constexpr uint32_t kGlobalBase = 0x09990000;
constexpr uint32_t kRequestStride = 32;
constexpr uint32_t kBackgroundLoadRequests = kGlobalBase + 10876;
constexpr uint32_t kAllLoadRequests = kGlobalBase + 10552;
constexpr uint32_t kGeneralRequests = kGlobalBase + 10516;
constexpr uint32_t kCharacterLoadRequests = kGlobalBase + 10980;
constexpr uint32_t kSecondaryCharacterRequests = kGlobalBase + 10912;

void addRequestTableRegion(Regions &out, uint32_t base, uint32_t count) {
    out.push_back({base, count * kRequestStride + 4});
}

uint32_t cancelRequestTable(SwapCtx &x, uint32_t base, uint32_t count) {
    for (uint32_t index = 0; index < count; ++index) {
        const uint32_t entry = base + index * kRequestStride;
        const uint32_t heapBlock = x.at<uint32_t>(entry + 8);
        if (heapBlock != 0) {
            x.callNid(ehsys::nid::Free, x.at<uint32_t>(kFieldHeapHandle), heapBlock);
            x.at<uint32_t>(entry + 8) = 0;
        }
        x.callNid(ehsys::nid::MemSet, entry + 4, 0, 4);
    }

    return x.callNid(ehsys::nid::MemSet, base, 0, count * kRequestStride + 4);
}

void backgroundLoadRegions(SwapCtx &, Regions &out) {
    addRequestTableRegion(out, kBackgroundLoadRequests, 1);
}
void allLoadRegions(SwapCtx &, Regions &out) {
    addRequestTableRegion(out, kAllLoadRequests, 10);
}
void generalRequestRegions(SwapCtx &, Regions &out) {
    addRequestTableRegion(out, kGeneralRequests, 1);
}
void characterLoadRegions(SwapCtx &, Regions &out) {
    addRequestTableRegion(out, kCharacterLoadRequests, 12);
    addRequestTableRegion(out, kSecondaryCharacterRequests, 2);
}

void swap_CancelBackgroundLoads(SwapCtx &x) {
    x.ret(cancelRequestTable(x, kBackgroundLoadRequests, 1));
}
SwapReg reg_CancelBackgroundLoads({"libfield.CancelBackgroundLoads", MODULE, offsetOf(0x091CCCB8),
                                   swap_CancelBackgroundLoads, false, backgroundLoadRegions});

void swap_CancelAllLoads(SwapCtx &x) {
    x.ret(cancelRequestTable(x, kAllLoadRequests, 10));
}
SwapReg reg_CancelAllLoads({"libfield.CancelAllLoads", MODULE, offsetOf(0x091CCD44),
                            swap_CancelAllLoads, false, allLoadRegions});

void swap_CancelAllRequests(SwapCtx &x) {
    x.ret(cancelRequestTable(x, kGeneralRequests, 1));
}
SwapReg reg_CancelAllRequests({"libfield.CancelAllRequests", MODULE, offsetOf(0x091CCDD4),
                               swap_CancelAllRequests, false, generalRequestRegions});

void swap_CancelCharacterLoads(SwapCtx &x) {
    cancelRequestTable(x, kCharacterLoadRequests, 12);
    x.ret(cancelRequestTable(x, kSecondaryCharacterRequests, 2));
}
SwapReg reg_CancelCharacterLoads({"libfield.CancelCharacterLoads", MODULE, offsetOf(0x091CCBC4),
                                  swap_CancelCharacterLoads, false, characterLoadRegions});

}  // namespace
