/* libfield: releasing one or all files from the field's GIM resource table. */
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "field_data.h"
#include "field_functions.h"
#include <stddef.h>

#define MODULE "libfield"

namespace {
using namespace field;

uint32_t clearResourceEntry(SwapCtx &x, uint32_t entryAddress) {
    ResourceEntry &entry = *view<ResourceEntry>(x, entryAddress);
    if (entry.buffer != 0) x.callLocal(fn::HeapFree, entry.buffer);
    entry.buffer = 0;
    entry.archive = 0;
    entry.requested = 0;
    const uint32_t cleared = x.callNid(ehsys::nid::MemSet,
        entryAddress + offsetof(ResourceEntry, waitersHead), 0,
        sizeof(entry.waitersHead) + sizeof(entry.waitersTail));
    entry.releaseWhenLoaded = 0;
    return cleared;
}

/* FUN_091cc628(id): frees a loaded resource, or defers the free until its pending load finishes. */
void swap_FreeGimResource(SwapCtx &x) {
    const uint32_t id = x.arg(0);
    const int32_t index = (int32_t)x.callLocal(fn::FindRecord, id, guest(x, kResourceTable), kResourceCount, sizeof(ResourceEntry));
    if (index < 0) { x.ret((uint32_t)index); return; }

    const uint32_t entryAddress = guest(x, kResourceTable) + (uint32_t)index * (uint32_t)sizeof(ResourceEntry);
    ResourceEntry &entry = *view<ResourceEntry>(x, entryAddress);
    if (entry.archive == 0 && entry.requested != 0) {
        entry.releaseWhenLoaded = 1;
        x.ret(1);
        return;
    }
    x.ret(clearResourceEntry(x, entryAddress));
}
SwapReg reg_FreeGimResource({"libfield.FreeGimResource", MODULE, offsetOf(0x091CC628), swap_FreeGimResource});

/* FUN_091cc6d4: frees every resource entry and clears its request state and waiters. */
void swap_FreeAllGimResources(SwapCtx &x) {
    uint32_t result = 0;
    for (int32_t i = 0; i < kResourceCount; i++) {
        const uint32_t entryAddress = guest(x, kResourceTable) + (uint32_t)i * (uint32_t)sizeof(ResourceEntry);
        result = clearResourceEntry(x, entryAddress);
    }
    x.ret(result);
}
SwapReg reg_FreeAllGimResources({"libfield.FreeAllGimResources", MODULE, offsetOf(0x091CC6D4), swap_FreeAllGimResources});

}  // namespace
