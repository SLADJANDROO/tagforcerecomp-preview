/* libtutoriallist swaps: opening and closing the Tutorial list, the file it reads, and the small helpers around them. */
#include "tutoriallist.h"

using namespace libtutoriallist;

/* FUN_08efca00: the module's entry point; it does nothing. */
static void swap_ModuleStart(SwapCtx &x) { x.ret(0); }
static SwapReg reg_ModuleStart({"libtutoriallist.ModuleStart", MODULE, fn::ModuleStart, swap_ModuleStart, true});

/* FUN_08efca08 (export TutorialListStart)(selected, heap): clears the state, takes the caller's heap or opens one, prepares the
 * tables, selects the entry (a negative number means entry 8), and sets the UI flags: flags 1 and 8 depend on the language. */
static void swap_Start(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    const uint32_t selected = x.arg(0), heap = x.arg(1);
    x.c->r[s0] = selected;
    x.c->r[s1] = heap;
    x.c->r[a0] = x.addr(data::ListState);
    x.c->r[a1] = 0;
    x.c->r[a2] = sizeof(ListState);
    callImport(x, nid::MemSet, 0x08efca34);
    if (heap != 0) {
        x.c->r[v0] = upperHalf(x, data::Resources);
        resources(x).heap = heap;
    } else {
        x.c->r[a0] = x.addr(data::PoolConfig);
        x.c->r[a1] = 2;
        x.c->r[a2] = 0;
        x.c->r[a3] = kHandleHeapBytes;
        x.c->r[t0] = 1;
        x.c->r[t1] = 0;
        const uint32_t handle = callImport(x, nid::UnknownC07bb470, 0x08efca5c);
        x.c->r[v1] = upperHalf(x, offsetof(Resources, handle) + data::Resources);
        x.c->r[a1] = x.addr(offsetof(Resources, handleInfo) + data::Resources);
        resources(x).handle = handle;
        x.c->r[a0] = handle;
        x.c->r[a2] = 0;
        callImport(x, nid::UnknownD979e9bf, 0x08efca78);
        x.c->r[v0] = upperHalf(x, offsetof(Resources, handleInfo) + data::Resources);
        x.c->r[a0] = resources(x).handleInfo;
        x.c->r[a1] = kHandleHeapBytes;
        const uint32_t opened = callImport(x, nid::InitHeap, 0x08efca88);
        x.c->r[v1] = upperHalf(x, data::Resources);
        resources(x).heap = opened;
    }
    x.c->r[a0] = 0;
    x.c->r[a1] = 0x4000;
    callImport(x, nid::UnknownEa748e31, 0x08efcaa4);
    callOwn(x, fn::PrepareTables, 0x08efcaac);
    x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, selected));
    if (static_cast<int32_t>(x.c->r[s0]) < 0) {
        x.c->r[v1] = kFirstSpecialEntry;
        listState(x).selected = static_cast<uint16_t>(kFirstSpecialEntry);
    } else {
        listState(x).selected = static_cast<uint16_t>(x.c->r[s0]);
    }
    x.c->r[v0] = upperHalf(x, data::ListState + offsetof(ListState, selected));
    x.c->r[v0] = listState(x).selected;
    x.c->r[v0] = x.c->r[v0] < kFirstSpecialEntry;
    if (x.c->r[v0] == 0) {
        callImport(x, nid::EndLoadWait, 0x08efcae4);
        x.c->r[a0] = 0x14A;
        callImport(x, nid::StartSoundScene, 0x08efcaec);
    }
    x.c->r[a0] = 1;
    callImport(x, nid::SetUiFlag4, 0x08efcaf8);
    x.c->r[a0] = 1;
    callImport(x, nid::SetUiFlag2, 0x08efcb00);
    x.c->r[a0] = 0;
    callImport(x, nid::SetTextFlags, 0x08efcb08);
    if (callImport(x, nid::GetLanguage, 0x08efcb10) != 0) {
        x.c->r[a0] = 0;
        callImport(x, nid::SetUiFlag1, 0x08efcb38);
        x.c->r[a0] = 1;
        callImport(x, nid::SetUiFlag8, 0x08efcb40);
    } else {
        x.c->r[a0] = 1;
        callImport(x, nid::SetUiFlag1, 0x08efcb20);
        x.c->r[a0] = 0;
        callImport(x, nid::SetUiFlag8, 0x08efcb28);
    }
}
static SwapReg reg_Start({"libtutoriallist.Start", MODULE, fn::Start, swap_Start});

/* FUN_08efcc80: closes the list: frees the file buffer and, when Start opened a handle, releases it. Returns 1. */
static void swap_Shutdown(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    callOwn(x, fn::ReleaseFileBuffer, 0x08efcc90);
    x.c->r[v0] = upperHalf(x, offsetof(Resources, handle) + data::Resources);
    x.c->r[a0] = resources(x).handle;
    if (static_cast<int32_t>(x.c->r[a0]) > 0) {
        x.c->r[v0] = upperHalf(x, offsetof(Resources, handleInfo) + data::Resources);
        x.c->r[a1] = resources(x).handleInfo;
        callImport(x, nid::UnknownF6414a71, 0x08efccac);
        x.c->r[v0] = upperHalf(x, offsetof(Resources, handle) + data::Resources);
        x.c->r[a0] = resources(x).handle;
        callImport(x, nid::UnknownEd1410e0, 0x08efccb8);
    }
    x.ret(1);
}
static SwapReg reg_Shutdown({"libtutoriallist.Shutdown", MODULE, fn::Shutdown, swap_Shutdown});

/* FUN_08efccc8: the entry the cursor is on, or -1 when the state says nothing is selected. */
static void swap_GetSelectedEntry(SwapCtx &x) {
    const ListState &state = listState(x);
    x.ret((state.flags04 & kNoSelection) != 0 ? 0xFFFFFFFFu : state.selected);
}
static SwapReg reg_GetSelectedEntry({"libtutoriallist.GetSelectedEntry", MODULE, fn::GetSelectedEntry, swap_GetSelectedEntry, true});

/* FUN_08efe50c: clears the load flags, marks no load in progress and sorts the four-entry key table with CompareKeys. */
static void swap_PrepareTables(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[a0] = x.addr(offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a1] = 0;
    x.c->r[a2] = 1;
    callImport(x, nid::MemSet, 0x08efe528);
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a0] = resources(x).loadFlags;
    x.c->r[a3] = x.addr(fn::CompareKeys);
    x.c->r[v1] = kLoadIdle;
    x.c->r[v0] = 0xFFFFFFFEu;
    x.c->r[v0] = x.c->r[a0] & x.c->r[v0];
    x.c->r[v1] = x.c->r[v0] | x.c->r[v1];
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    resources(x).loadFlags = static_cast<uint8_t>(x.c->r[v1]);
    x.c->r[a0] = x.addr(data::KeyTable);
    x.c->r[a1] = kKeyTableCount;
    x.c->r[a2] = kKeyTableStride;
    callImport(x, nid::Sort, 0x08efe564);
}
static SwapReg reg_PrepareTables({"libtutoriallist.PrepareTables", MODULE, fn::PrepareTables, swap_PrepareTables});

/* FUN_08efe618: jumps to FreeFileBuffer. */
static void swap_ReleaseFileBuffer(SwapCtx &x) { x.ret(x.callLocal(fn::FreeFileBuffer, x.arg(0), x.arg(1), x.arg(2), x.arg(3), x.arg(4), x.arg(5), x.arg(6), x.arg(7))); }
static SwapReg reg_ReleaseFileBuffer({"libtutoriallist.ReleaseFileBuffer", MODULE, fn::ReleaseFileBuffer, swap_ReleaseFileBuffer});

/* FUN_08efe620: gives the file buffer back to the heap and forgets it; nothing happens when there is none. */
static void swap_FreeFileBuffer(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[v1] = upperHalf(x, offsetof(Resources, fileBuffer) + data::Resources);
    x.c->r[a1] = resources(x).fileBuffer;
    if (x.c->r[a1] == 0) return;
    x.c->r[v0] = upperHalf(x, data::Resources);
    x.c->r[a0] = resources(x).heap;
    callImport(x, nid::Free, 0x08efe644);
    x.c->r[v1] = upperHalf(x, offsetof(Resources, fileBuffer) + data::Resources);
    resources(x).fileBuffer = 0;
}
static SwapReg reg_FreeFileBuffer({"libtutoriallist.FreeFileBuffer", MODULE, fn::FreeFileBuffer, swap_FreeFileBuffer});

/* FUN_08efe658: starts reading the file from device 3 into a new buffer when none is loaded and no load is in progress;
 * OnFileLoaded runs when it is read. Returns the buffer when there already is one, otherwise 0. */
static void swap_StartFileLoad(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    x.c->r[v0] = upperHalf(x, offsetof(Resources, fileBuffer) + data::Resources);
    x.c->r[v0] = resources(x).fileBuffer;
    if (x.c->r[v0] != 0) { x.ret(x.c->r[v0]); return; }
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a0] = resources(x).loadFlags;
    x.c->r[v0] = x.c->r[a0] & kLoadIdle;
    if (x.c->r[v0] == 0) { x.ret(0); return; }
    x.c->r[v0] = 0xFFFFFFFEu;
    x.c->r[v0] = x.c->r[a0] & x.c->r[v0];
    x.c->r[v1] = 0;
    x.c->r[v1] = x.c->r[v0] | x.c->r[v1];
    x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a1] = upperHalf(x, data::FileName);
    resources(x).loadFlags = static_cast<uint8_t>(x.c->r[v1]);
    x.c->r[a0] = kFileDevice;
    x.c->r[a1] = x.addr(data::FileName);
    x.c->r[s0] = callImport(x, nid::FileSize, 0x08efe6b4);
    x.c->r[v0] = upperHalf(x, data::Resources);
    x.c->r[a0] = resources(x).heap;
    x.c->r[a1] = x.c->r[s0];
    const uint32_t buffer = callImport(x, nid::Alloc, 0x08efe6c8);
    x.c->r[v1] = upperHalf(x, offsetof(Resources, fileBuffer) + data::Resources);
    x.c->r[a1] = upperHalf(x, data::FileName);
    x.c->r[a3] = x.c->r[s0];
    resources(x).fileBuffer = buffer;
    x.c->r[a0] = kFileDevice;
    x.c->r[a1] = x.addr(data::FileName);
    x.c->r[a2] = buffer;
    x.c->r[t1] = buffer;
    x.c->r[t0] = x.addr(fn::OnFileLoaded);
    callImport(x, nid::ReadFileAsync, 0x08efe6f4);
    x.ret(0);
}
static SwapReg reg_StartFileLoad({"libtutoriallist.StartFileLoad", MODULE, fn::StartFileLoad, swap_StartFileLoad});

/* FUN_08efe7f4(buffer, size): called when the file has been read. A positive size registers the buffer as archive 0 (when
 * there is one) and counts the finished load; either way no load is in progress afterwards. Returns whether size is positive. */
static void swap_OnFileLoaded(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t buffer = x.arg(0), size = x.arg(1);
    x.c->r[s0] = static_cast<int32_t>(size) > 0;
    if (x.c->r[s0] != 0) {
        if (buffer != 0) {
            x.c->r[a1] = buffer;
            x.c->r[a0] = 0;
            callImport(x, nid::RegisterArchive, 0x08efe820);
        }
        x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
        x.c->r[a0] = resources(x).loadFlags;
        x.c->r[v1] = x.c->r[a0] & kLoadIdle;
        const uint32_t finished = ((x.c->r[a0] >> kLoadCountShift) + 1) & kLoadCountMask;
        x.c->r[a0] = finished << kLoadCountShift;
        x.c->r[v0] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
        x.c->r[v1] = x.c->r[v1] | x.c->r[a0];
        resources(x).loadFlags = static_cast<uint8_t>(x.c->r[v1]);
    }
    x.c->r[v1] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    x.c->r[a1] = resources(x).loadFlags;
    x.c->r[a0] = kLoadIdle;
    x.c->r[v0] = x.c->r[s0];
    x.c->r[v1] = 0xFFFFFFFEu;
    x.c->r[v1] = x.c->r[a1] & x.c->r[v1];
    x.c->r[a0] = x.c->r[v1] | x.c->r[a0];
    x.c->r[v1] = upperHalf(x, offsetof(Resources, loadFlags) + data::Resources);
    resources(x).loadFlags = static_cast<uint8_t>(x.c->r[a0]);
}
static SwapReg reg_OnFileLoaded({"libtutoriallist.OnFileLoaded", MODULE, fn::OnFileLoaded, swap_OnFileLoaded});

/* FUN_08efe884(a, b): the difference of the two halfwords the pointers address; Sort uses it to order the key table. */
static void swap_CompareKeys(SwapCtx &x) {
    const uint32_t first = x.at<uint16_t>(x.arg(0)), second = x.at<uint16_t>(x.arg(1));
    x.c->r[v1] = first;
    x.ret(first - second);
}
static SwapReg reg_CompareKeys({"libtutoriallist.CompareKeys", MODULE, fn::CompareKeys, swap_CompareKeys, true});
