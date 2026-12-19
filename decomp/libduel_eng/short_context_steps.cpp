/* Complete short EU context steps with explicit provider and frame contracts.
 */
#include "callback_frame.h"
#include "native_call.h"
#include <cstring>
namespace {
using namespace duel_eng;
namespace ctx = duel_eng::next_callbacks;
namespace fn {
constexpr uint32_t DispatchCA854 = offsetOf(0x09F36054);
constexpr uint32_t CountB8C28 = offsetOf(0x09F24428);
constexpr uint32_t Next15C1C = offsetOf(0x09E8141C);
constexpr uint32_t LocatePhysicalKey = offsetOf(0x09F4A214);
constexpr uint32_t Command36 = offsetOf(0x09F2CCE4);
constexpr uint32_t QueryDB238 = offsetOf(0x09F46A38);
constexpr uint32_t NextA4330 = offsetOf(0x09F0FB30);
constexpr uint32_t SourceStep = offsetOf(0x09F35E08);
constexpr uint32_t Finish = offsetOf(0x09F2BDF8);
constexpr uint32_t Coordinate11 = offsetOf(0x09F240B4);
constexpr uint32_t QueryD8574 = offsetOf(0x09F43D74);
constexpr uint32_t Query675CC = offsetOf(0x09ED2DCC);
} // namespace fn
constexpr uint32_t kCoordinate11 = 11, kRequestMode5 = 5;
constexpr uint32_t kRecords = 0x10E4EC, kRecordStride = 4012;
constexpr uint32_t kThreeCoordinates = 0x111D0E;
struct TemporaryContext {
  uint8_t bytes[24];
};
struct TemporaryFrame {
  uint8_t savedAndUnknown00[24];
  TemporaryContext context;
};
struct CoordinateList {
  uint16_t values[3];
};
struct OwnerRecordPrefix {
  uint8_t unknown00[12];
  uint32_t unknown0C;
};
struct ContextKey {
  uint8_t unknown00[20];
  uint16_t key;
};
static_assert(sizeof(TemporaryFrame) == 48 &&
              offsetof(TemporaryFrame, context) == 24);
static_assert(sizeof(CoordinateList) == 6);
static_assert(offsetof(OwnerRecordPrefix, unknown0C) == 12);
static_assert(offsetof(ContextKey, key) == 20);

/** Dispatch a fresh zeroed24-byte guest context with its source owner bit set.
 * Full original owner and argument1 are forwarded separately. The48-byte frame
 * saves RA at+12; the guest pointer is frame+24, never a host stack address.
 * Preserve native scratch/argument values and return the dispatcher result. */
void dispatchZeroedContextForOwner(SwapCtx &x) {
  CallbackFrame<0, 48, 12> frame(x);
  const uint32_t owner = x.arg(0), value = x.arg(1);
  const uint32_t context = x.c->r[29] + offsetof(TemporaryFrame, context);
  x.c->r[3] = context;
  x.c->r[6] = value;
  x.ret(sizeof(TemporaryContext));
  if (context) {
    std::memset(&x.at<TemporaryContext>(context), 0, sizeof(TemporaryContext));
    x.c->r[3] = context + sizeof(TemporaryContext);
    x.ret(0);
  }
  x.c->r[7] = ctx::source(x, context);
  x.c->r[3] = owner & 1u;
  x.ret((x.c->r[7] & ~1u) | x.c->r[3]);
  x.at<ctx::SourceBytes>(context).sourceLow = static_cast<uint8_t>(x.c->r[2]);
  x.c->r[5] = owner;
  x.c->r[4] = context;
  ctx::callAt(x, fn::DispatchCA854, offsetOf(0x09F35FF0));
}

// The two queries have different fallback results. Preserve the signed
// comparison in r1 and restore the original arguments only for dispatch.
void dispatchIfAtLeast(SwapCtx &x, int32_t minimum, uint32_t fallback,
                       uint32_t context, uint32_t value, uint32_t callee, uint32_t returnSite) {
  const int32_t result = static_cast<int32_t>(x.c->r[2]);
  const bool belowMinimum = result < minimum;
  x.c->r[1] = belowMinimum;
  if (belowMinimum) {
    x.ret(fallback);
    return;
  }
  x.c->r[4] = context;
  x.c->r[5] = value;
  ctx::callAt(x, callee, offsetOf(returnSite));
}

/** Query(owner,card,0). Signed results below2 return0, including negatives;
 * otherwise forward the original context and saved argument1 to Next15C1C.
 * The true branch alone overwrites arg0 with the context after the query. */
void dispatchAfterCardCountAtLeast2(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0), value = x.arg(1);
  x.c->r[16] = value;
  x.ret(ctx::source(x, context));
  x.c->r[5] = ctx::card(x, context);
  x.c->r[17] = context;
  x.c->r[6] = 0;
  x.c->r[4] = x.c->r[2] & 1u;
  ctx::callAt(x, fn::CountB8C28, offsetOf(0x09E8726C));
  dispatchIfAtLeast(x, 2, 0, context, value, fn::Next15C1C, 0x09E87288);
}

/** Resolve the context's9-bit physical key. If the returned coordinate's low
 * byte differs from the freshly read context owner, queue command36 with the
 * two coordinate bytes, fresh card halfword, mode5 and owner in args1..5.
 * The key and coordinate are distinct. All paths return0. */
void queueCommand36ForDifferentCoordinateOwner(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.ret(x.at<ContextKey>(context).key);
  x.c->r[16] = context;
  x.c->r[4] = x.c->r[2] & 511u;
  ctx::callAt(x, fn::LocatePhysicalKey, offsetOf(0x09F0BA18));
  x.c->r[5] = x.c->r[2] & 255u;
  x.ret(x.c->r[2] & 65535u);
  x.c->r[6] = x.c->r[2] >> 8;
  x.ret(ctx::source(x, context));
  x.c->r[9] = x.c->r[2] & 1u;
  if (x.c->r[5] != x.c->r[9]) {
    x.c->r[7] = ctx::card(x, context);
    x.c->r[4] = context;
    x.c->r[8] = kRequestMode5;
    ctx::callAt(x, fn::Command36, offsetOf(0x09F0BA44));
  }
  x.ret(0);
}

/** Query the9-bit serial and card. Signed results below3 return1; otherwise
 * dispatch with the original context and saved argument1, retaining its result.
 * Serial extraction retains its native shifted intermediate in r2. */
void dispatchAfterSerialQueryAtLeast3(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0), value = x.arg(1);
  x.c->r[16] = value;
  x.ret(x.at<ctx::SourceHeader>(context).serialFlags);
  x.c->r[5] = ctx::card(x, context);
  x.c->r[17] = context;
  x.ret(x.c->r[2] << 17);
  x.c->r[4] = x.c->r[2] >> 23;
  ctx::callAt(x, fn::QueryDB238, offsetOf(0x09F12C84));
  dispatchIfAtLeast(x, 3, 1, context, value, fn::NextA4330, 0x09F12CA0);
}

/** Reject initial serialFlags bit2. Otherwise call SourceStep with original
 * context plus owner/position derived from source byte2. Then reread the serial
 * halfword AFTER that call and pass its bit6 to Finish. Always return0. */
void finishAfterSourceStepUnlessSerialBit2(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.ret((x.at<ctx::SourceHeader>(context).serialFlags >> 2) & 1u);
  x.c->r[16] = context;
  if (x.c->r[2]) {
    x.ret(0);
    return;
  }
  x.ret(ctx::source(x, context));
  x.c->r[5] = x.c->r[2] & 1u;
  x.ret(x.c->r[2] << 26);
  x.c->r[6] = x.c->r[2] >> 27;
  ctx::callAt(x, fn::SourceStep, offsetOf(0x09EF1E18));
  x.ret(uint32_t(x.at<ctx::SourceHeader>(context).serialFlags) << 17);
  x.c->r[4] = (x.c->r[2] >> 23) & 1u;
  ctx::callAt(x, fn::Finish, offsetOf(0x09EF1E28));
  x.ret(0);
}

/** Dispatch three coordinates from the module's halfword list to full wrapped
 *1-originalOwner, coordinate11. Read each list entry only immediately before
 * its call so provider mutations of later entries remain visible. Retain the
 * third callee's result and all native comparison/loop register residues. */
void requestThreeOppositeCoordinates(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  x.ret(1);
  x.c->r[16] = 0;
  const uint32_t opposite = x.c->r[17] = 1u - x.arg(0);
  for (uint32_t index = 0; index < 3; ++index) {
    x.c->r[3] = index * 2u;
    x.ret(x.addr(kRecords) + x.c->r[3]);
    x.c->r[6] = x.at<CoordinateList>(x.addr(kThreeCoordinates)).values[index];
    x.c->r[4] = opposite;
    x.c->r[5] = kCoordinate11;
    ctx::callAt(x, fn::Coordinate11, offsetOf(0x09F1A200));
    x.c->r[16] = index + 1;
    x.c->r[3] = index + 1 < 3;
  }
}

/** Query the initial owner. A zero result returns0 without reading the owner
 * record; nonzero rereads owner after the provider and tests unknown0C of that
 * side's4012-byte record. Preserve multiply HI/LO and native address residues.
 */
void testOwnerRecord0CAfterPredicate(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.ret(ctx::source(x, context));
  x.c->r[16] = context;
  x.c->r[4] = x.c->r[2] & 1u;
  ctx::callAt(x, fn::QueryD8574, offsetOf(0x09ED40A0));
  if (!x.c->r[2]) {
    x.ret(0);
    return;
  }
  x.c->r[4] = ctx::owner(x, context);
  const uint32_t stride = x.c->r[4] * kRecordStride;
  x.c->hi = 0;
  x.c->lo = stride;
  x.c->r[3] = stride;
  x.ret(x.at<OwnerRecordPrefix>(x.addr(kRecords) + stride).unknown0C != 0);
}

/** Query(owner,1,serial,0,1). A nonzero result maps to2. Zero rereads source
 * byte3 AFTER the provider and returns whether bits4..5 are both clear.
 * Preserve r3's original source byte and shifted r2 at the provider boundary.
 */
void queryThenTestSourceHighBits45(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.ret(x.at<ctx::SourceHeader>(context).serialFlags);
  x.c->r[3] = ctx::source(x, context);
  x.c->r[16] = context;
  x.c->r[5] = 1;
  x.ret(x.c->r[2] << 17);
  x.c->r[4] = x.c->r[3] & 1u;
  x.c->r[6] = x.c->r[2] >> 23;
  x.c->r[7] = 0;
  x.c->r[8] = 1;
  ctx::callAt(x, fn::Query675CC, offsetOf(0x09ED7938));
  if (x.c->r[2]) {
    x.ret(2);
    return;
  }
  x.ret(((ctx::sourceHigh(x, context) >> 4) & 3u) == 0);
}
// clang-format off
SwapReg reg_Zero({"libduel_eng.DispatchZeroedContextForOwner", "libduel_eng", offsetOf(0x09F35FA4), dispatchZeroedContextForOwner});
SwapReg reg_Count({"libduel_eng.DispatchAfterCardCountAtLeast2", "libduel_eng", offsetOf(0x09E87240), dispatchAfterCardCountAtLeast2});
SwapReg reg_Coordinate({"libduel_eng.QueueCommand36ForDifferentCoordinateOwner", "libduel_eng", offsetOf(0x09F0B9FC), queueCommand36ForDifferentCoordinateOwner});
SwapReg reg_Serial({"libduel_eng.DispatchAfterSerialQueryAtLeast3", "libduel_eng", offsetOf(0x09F12C58), dispatchAfterSerialQueryAtLeast3});
SwapReg reg_Source({"libduel_eng.FinishAfterSourceStepUnlessSerialBit2", "libduel_eng", offsetOf(0x09EF1DDC), finishAfterSourceStepUnlessSerialBit2});
SwapReg reg_Three({"libduel_eng.RequestThreeOppositeCoordinates", "libduel_eng", offsetOf(0x09F1A1C4), requestThreeOppositeCoordinates});
SwapReg reg_Record({"libduel_eng.TestOwnerRecord0CAfterPredicate", "libduel_eng", offsetOf(0x09ED4084), testOwnerRecord0CAfterPredicate});
SwapReg reg_High({"libduel_eng.QueryThenTestSourceHighBits45", "libduel_eng", offsetOf(0x09ED7904), queryThenTestSourceHighBits45});
// clang-format on
} // namespace
