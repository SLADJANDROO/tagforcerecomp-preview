/* Shared declarations of the libtutoriallist swaps: the Tutorial list, a small screen that lists the game's tutorials. The module is a
 * library: another module calls TutorialListStart once, TutorialListStep every frame until it returns non-zero, and registers the
 * module's draw function for the scene. Each swaps file in this folder replaces generated game functions with readable C++
 * (docs/DECOMP.md). */
#pragma once
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "../libduel_eng/callback_frame.h"
#include "../libduel_eng/scratch_residue.h"
#include <stdint.h>

#define MODULE "libtutoriallist"
namespace nid = ehsys::nid;

namespace libtutoriallist {
using namespace duel_eng;

constexpr uint32_t kBase = 0x08efca00;
constexpr uint32_t off(uint32_t addr) { return addr - kBase; }

/* The module's functions, by address. Each one is a Swap (callLocal(fn::X) runs the same code as the hook). */
namespace fn {
constexpr uint32_t ModuleStart = off(0x08efca00);
constexpr uint32_t Start = off(0x08efca08);              /* export TutorialListStart */
constexpr uint32_t Shutdown = off(0x08efcc80);
constexpr uint32_t GetSelectedEntry = off(0x08efccc8);
constexpr uint32_t PrepareTables = off(0x08efe50c);
constexpr uint32_t ReleaseFileBuffer = off(0x08efe618);
constexpr uint32_t FreeFileBuffer = off(0x08efe620);
constexpr uint32_t StartFileLoad = off(0x08efe658);
constexpr uint32_t OnFileLoaded = off(0x08efe7f4);
constexpr uint32_t CompareKeys = off(0x08efe884);
}  // namespace fn

/* The module's own data, as offsets from the module base. */
namespace data {
constexpr uint32_t PoolConfig = 0x6100;       /* first argument of the call that opens the handle */
constexpr uint32_t KeyTable = 0x6130;         /* 4 entries of 12 bytes, sorted by the halfword at their start */
constexpr uint32_t FileName = 0x6160;         /* path of the file read from device 3 */
constexpr uint32_t ListState = 0x61A0;
constexpr uint32_t Resources = 0x6248;
}  // namespace data

constexpr uint32_t kKeyTableCount = 4, kKeyTableStride = 12;
constexpr uint32_t kFileDevice = 3;
constexpr uint32_t kHandleHeapBytes = 0x200000;

/* The screen's state, cleared by Start (0xB8 bytes at data::ListState). */
struct ListState {
    uint32_t unknown00;
    uint8_t flags04;
    uint8_t unknown05;
    uint16_t selected;       /* the entry the cursor is on; 8 = none of the first eight */
    uint8_t unknown08[0xB0];
};
static_assert(sizeof(ListState) == 0xB8 && offsetof(ListState, flags04) == 4 && offsetof(ListState, selected) == 6);
constexpr uint8_t kNoSelection = 0x10;   /* flags04: the module reports no selected entry */
constexpr uint32_t kFirstSpecialEntry = 8;

/* Memory and handles the module owns (data::Resources, 0x6248..0x6260). */
struct Resources {
    uint32_t heap;           /* the heap the module allocates from: given by the caller, or opened by Start */
    uint32_t handle;         /* the handle Start opens when the caller gave no heap */
    uint32_t handleInfo;
    uint32_t unknown0C;
    uint32_t fileBuffer;     /* the file being read, 0 when none */
    uint32_t unknown14;
    uint8_t loadFlags;       /* bit 0: no load in progress; bits 1..7: how many loads finished */
};
static_assert(offsetof(Resources, handleInfo) == 8 && offsetof(Resources, fileBuffer) == 0x10 && offsetof(Resources, loadFlags) == 0x18);
constexpr uint8_t kLoadIdle = 0x01;
constexpr uint32_t kLoadCountShift = 1, kLoadCountMask = 0x7F;

/* What a relocated `lui` leaves in a register: the high half of the address of the data it is paired with. */
inline uint32_t upperHalf(SwapCtx &x, uint32_t dataOffset) { return (x.addr(dataOffset) + 0x8000u) & 0xFFFF0000u; }
inline Resources &resources(SwapCtx &x) { return x.at<Resources>(x.addr(data::Resources)); }
inline ListState &listState(SwapCtx &x) { return x.at<ListState>(x.addr(data::ListState)); }

/* A call the original makes with the registers as they stand: the return address is the address after the call instruction (as
 * written for the copy at kBase), the arguments are whatever the caller left in a0..t3. */
inline uint32_t callImport(SwapCtx &x, uint32_t importNid, uint32_t returnSite) {
    x.c->r[31] = x.moved(returnSite, kBase);
    return x.callNidKeepRegs(importNid);
}
inline uint32_t callOwn(SwapCtx &x, uint32_t function, uint32_t returnSite) {
    x.c->r[31] = x.moved(returnSite, kBase);
    return x.callLocal(function, x.arg(0), x.arg(1), x.arg(2), x.arg(3), x.arg(4), x.arg(5), x.arg(6), x.arg(7));
}

}  // namespace libtutoriallist
