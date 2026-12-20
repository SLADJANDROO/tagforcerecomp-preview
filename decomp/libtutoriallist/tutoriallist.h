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

/* The temporaries t4..t7 and s5..s7 (the shared Reg enum stops at t3 and s4). */
constexpr uint32_t t4 = 12, t5 = 13, t6 = 14, t7 = 15, s5 = 21, s6 = 22, s7 = 23;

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
constexpr uint32_t Step = off(0x08efcb54);
constexpr uint32_t TakeFinishedLoad = off(0x08efe570);
constexpr uint32_t ResolveKeyedResource = off(0x08efe708);
constexpr uint32_t DrawNumber = off(0x08efe43c);
constexpr uint32_t FindKey = off(0x08efe894);
constexpr uint32_t BuildPages = off(0x08efe910);
constexpr uint32_t HandleInput = off(0x08efebf8);
constexpr uint32_t DrawSpriteResource1011 = off(0x08efd0e8);
constexpr uint32_t DrawTitleBar = off(0x08efd1a4);
constexpr uint32_t DrawEntryRow = off(0x08efd824);
constexpr uint32_t DrawEntryPanel = off(0x08efd9f0);
constexpr uint32_t DrawCursorFrame = off(0x08efdc54);
constexpr uint32_t DrawFadingTile = off(0x08efdee0);
constexpr uint32_t DrawScrollBar = off(0x08efe164);
constexpr uint32_t DrawTabs = off(0x08efd2f0);
constexpr uint32_t Draw = off(0x08efccf4);   /* the module's draw function for the scene */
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
constexpr uint32_t kLanguageLetters = 0x617C;   /* 3 pairs of signed bytes: the letter that names the file of each of the six languages */
/* One entry of data::KeyTable. The key says which text table is wanted; texts is the table once it has been found in the file. */
struct KeyEntry {
    uint16_t key;
    uint16_t unknown02;
    uint32_t texts;
    uint32_t nameFormat;     /* sprintf format of the table's name inside the file; takes the language letter */
};
static_assert(sizeof(KeyEntry) == kKeyTableStride && offsetof(KeyEntry, texts) == 4 && offsetof(KeyEntry, nameFormat) == 8);
constexpr uint32_t kFileDevice = 3;
constexpr uint32_t kHandleHeapBytes = 0x200000;

/* The screen's state, cleared by Start (0xB8 bytes at data::ListState). The list has two pages of entries; every entry is a
 * number below kEntryCount, and widths[] says how many cells it takes. The cursor of a page is the window position of the
 * highlighted entry; scrollTop is the first visible entry. */
constexpr uint32_t kPageCount = 2, kEntryCount = 24, kWindowCells = 8;
enum Phase : uint16_t { kPhaseLoad = 0, kPhaseFadeIn = 1, kPhaseBrowse = 2, kPhaseFadeOut = 3, kPhaseClosing = 4 };
struct ListState {
    uint16_t phase;
    uint16_t unknown02;
    uint8_t flags04;         /* bits 0..3: the page shown; bit 4: the screen was left without choosing */
    uint8_t unknown05;
    uint16_t selected;       /* the entry the cursor is on; 8 = none of the first eight */
    uint16_t scrollTop[kPageCount];
    uint16_t cursor[kPageCount];
    uint16_t count[kPageCount];
    uint16_t entries[kPageCount][kEntryCount];
    uint16_t widths[kEntryCount + 1];   /* [kEntryCount] is the width of the empty slot, always 1 */
    uint8_t unknownA6[0x12];
};
static_assert(sizeof(ListState) == 0xB8 && offsetof(ListState, flags04) == 4 && offsetof(ListState, selected) == 6 &&
              offsetof(ListState, scrollTop) == 8 && offsetof(ListState, cursor) == 0xC && offsetof(ListState, count) == 0x10 &&
              offsetof(ListState, entries) == 0x14 && offsetof(ListState, widths) == 0x74);
constexpr uint8_t kNoSelection = 0x10;   /* flags04: the screen was left without choosing */
constexpr uint8_t kPageMask = 0x0F;
constexpr uint32_t kFirstSpecialEntry = 8;

/* Pad bits as the engine reports them, and the sound effects the screen plays (ids as the game passes them). */
constexpr uint32_t kPadUp = 0x10, kPadDown = 0x40, kPadSwitchPage = 0x83A0;   /* left, right, L, R and square switch the page */
constexpr uint32_t kSoundMove = 0x6212, kSoundConfirm = 0x6213, kSoundCancel = 0x6214, kSoundSwitchPage = 0x621B;
constexpr uint32_t kSpriteKey = 0x1011, kTextureKey = 0x1003, kTabTextureKey = 0x1002, kTitleKey = 0x1020;   /* keys of data::KeyTable */
constexpr uint32_t kFadeColor = 0xFF000000u, kFadeFrames = 0x10;
constexpr uint32_t kIdleFrames = 0x258;   /* argument of SetAttractTimer after a choice */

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

/* The frame of a routine that saves s0..s7, fp and ra in one block: s0 at `firstSaved`, then s1..s7, fp, ra (4 bytes each). */
class WideFrame {
public:
    WideFrame(SwapCtx &x, uint32_t frameBytes, uint32_t firstSaved) : x_(x), stack_(x, frameBytes), first_(firstSaved) {
        for (unsigned j = 0; j < 8; ++j) x.at<uint32_t>(stack_.addr() + first_ + 4 * j) = x.c->r[16 + j];
        x.at<uint32_t>(stack_.addr() + first_ + 32) = x.c->r[30];
        x.at<uint32_t>(stack_.addr() + first_ + 36) = x.c->r[31];
    }
    WideFrame(const WideFrame &) = delete;
    WideFrame &operator=(const WideFrame &) = delete;
    ~WideFrame() {
        for (unsigned j = 0; j < 8; ++j) x_.c->r[16 + j] = x_.at<uint32_t>(stack_.addr() + first_ + 4 * j);
        x_.c->r[30] = x_.at<uint32_t>(stack_.addr() + first_ + 32);
        x_.c->r[31] = x_.at<uint32_t>(stack_.addr() + first_ + 36);
    }
    uint32_t sp() const { return stack_.addr(); }
private:
    SwapCtx &x_;
    GuestStack stack_;
    uint32_t first_;
};

/* A signed division as the CPU does it: LO the quotient, HI the remainder. An undefined case (divisor 0, or the most negative
 * number over -1) leaves both as they were. */
inline void divideSigned(SwapCtx &x, int32_t numerator, int32_t divisor) {
    if (divisor == 0 || (numerator == INT32_MIN && divisor == -1)) return;
    x.c->lo = static_cast<uint32_t>(numerator / divisor);
    x.c->hi = static_cast<uint32_t>(numerator % divisor);
}

}  // namespace libtutoriallist
