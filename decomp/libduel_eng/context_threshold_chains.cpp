/* EU context query chains: numeric thresholds and fresh native state reads. */
#include "callback_frame.h"
#include "native_call.h"
namespace {
using namespace duel_eng;
namespace ctx = duel_eng::next_callbacks;
namespace fn {
constexpr uint32_t FieldEffect = offsetOf(0x09F465C0);
constexpr uint32_t SerialMode1 = offsetOf(0x09ED2DCC);
constexpr uint32_t Gate67810 = offsetOf(0x09ED3010);
constexpr uint32_t OppositeSlot = offsetOf(0x09F4E2C4);
constexpr uint32_t CountCard = offsetOf(0x09F24428);
constexpr uint32_t QueryE950C = offsetOf(0x09F54D0C);
constexpr uint32_t LocatePhysicalKey = offsetOf(0x09F4A214);
constexpr uint32_t RequestA300C = offsetOf(0x09F0E80C);
constexpr uint32_t Query6779C = offsetOf(0x09ED2F9C);
constexpr uint32_t QueryD8574 = offsetOf(0x09F43D74);
constexpr uint32_t QueryD8914 = offsetOf(0x09F44114);
constexpr uint32_t Next67A50 = offsetOf(0x09ED3250);
constexpr uint32_t QueryE3CBC = offsetOf(0x09F4F4BC);
} // namespace fn
constexpr uint32_t kTurnPlayer = 0x111C60, kRecords = 0x10E4EC;
constexpr uint32_t kRecordStride = 4012, kCoordinate14 = 14;
constexpr uint32_t kEvent6 = 6, kSlotCount = 5, kQueryMode7 = 7;
struct PlayerCountPrefix {
  uint8_t unknown00[12];
  uint32_t handCount, deckCount;
};
struct ContextKey {
  uint8_t unknown00[20];
  uint16_t key;
};
static_assert(offsetof(PlayerCountPrefix, handCount) == 12 &&
              offsetof(PlayerCountPrefix, deckCount) == 16);
static_assert(offsetof(ContextKey, key) == 20);

/** Prepare a native owner/card query without discarding residual args2..7.
 * r2 retains the full source byte, while arg0 receives only its low owner bit.
 */
void ownerCardArguments(SwapCtx &x, uint32_t context) {
  x.ret(ctx::source(x, context));
  x.c->r[5] = ctx::card(x, context);
  x.c->r[4] = x.c->r[2] & 1u;
}

/** Invoke the shared(owner,1,serial,0,1) query, preserving the original shifted
 * serial intermediate in r2 and source byte in r3. No card ID is substituted
 * for the nine-bit serial; providers retain complete register clobber effects.
 */
void querySerialMode1(SwapCtx &x, uint32_t context, uint32_t returnSite) {
  x.ret(uint32_t(x.at<ctx::SourceHeader>(context).serialFlags) << 17);
  x.c->r[3] = ctx::source(x, context);
  x.c->r[5] = 1;
  x.c->r[4] = x.c->r[3] & 1u;
  x.c->r[6] = x.c->r[2] >> 23;
  x.c->r[7] = 0;
  x.c->r[8] = 1;
  ctx::callAt(x, fn::SerialMode1, offsetOf(returnSite));
}

/** On the full turn-player word matching the context owner, query the field
 * predicate with(owner,position,card). Otherwise return unsigned(handCount)<4.
 * The alternate path does not read the card halfword, matching branch-likely
 * semantics. Preserve native multiplication residues only on the count path. */
void queryFieldEffectOrHandBelow4(SwapCtx &x) {
  CallbackFrame<0> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[5] = ctx::source(x, context);
  x.ret(x.at<uint32_t>(x.addr(kTurnPlayer)));
  x.c->r[3] = x.c->r[5] & 1u;
  if (x.c->r[2] == x.c->r[3]) {
    x.c->r[6] = ctx::card(x, context);
    x.ret(x.c->r[5] << 26);
    x.c->r[5] = x.c->r[2] >> 27;
    x.c->r[4] = x.c->r[3];
    ctx::callAt(x, fn::FieldEffect, offsetOf(0x09ED9928));
    return;
  }
  const uint32_t stride = x.c->r[3] * kRecordStride;
  x.c->hi = 0;
  x.c->lo = stride;
  x.c->r[3] = stride;
  x.ret(x.at<PlayerCountPrefix>(x.addr(kRecords) + stride).handCount < 4u);
}

/** Query the original context serial in mode1. Zero returns0; any nonzero
 * value calls Gate67810 with the original context and saved argument1,
 * returning its full result. The second provider is not replaced by a boolean
 * wrapper. */
void dispatchAfterSerialMode1(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0), value = x.arg(1);
  x.c->r[16] = value;
  x.c->r[17] = context;
  querySerialMode1(x, context, 0x09EDBE38);
  if (!x.c->r[2]) {
    x.ret(0);
    return;
  }
  x.c->r[4] = context;
  x.c->r[5] = value;
  ctx::callAt(x, fn::Gate67810, offsetOf(0x09EDBE4C));
}

/** Scan opposite-side slots0..4, rereading the context owner before each query.
 * Stop at the first positive OR negative nonzero result and return1. Five zero
 * results return0. s0 increments only after a zero query, and the final failed
 * loop condition does not execute the owner-read branch-likely delay slot. */
void anyOppositeSlotPredicate(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[17] = context;
  x.c->r[16] = 0;
  for (uint32_t slot = 0; slot < kSlotCount; ++slot) {
    x.c->r[1] = 1;
    x.c->r[3] = ctx::owner(x, context);
    x.ret(1);
    x.c->r[5] = slot;
    x.c->r[4] = 1u - x.c->r[3];
    ctx::callAt(x, fn::OppositeSlot, offsetOf(0x09EDE260));
    if (x.c->r[2]) {
      x.ret(1);
      return;
    }
    x.c->r[16] = slot + 1;
  }
  x.c->r[1] = 0;
  x.ret(0);
}

/** Only event6 queries(owner,card,0). After the provider, read payload byte22
 * bits2..3 and return whether the signed query result reaches that0..3 bound.
 * Other events return0 without a provider call. The payload read is fresh. */
void event6CountReachesPayloadThreshold(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[3] = ctx::event(x, context);
  x.ret(kEvent6);
  x.c->r[16] = context;
  if (x.c->r[3] != kEvent6) {
    x.ret(0);
    return;
  }
  ownerCardArguments(x, context);
  x.c->r[6] = 0;
  ctx::callAt(x, fn::CountCard, offsetOf(0x09EDF2D8));
  x.c->r[3] = (ctx::payload22(x, context) >> 2) & 3u;
  x.ret(static_cast<int32_t>(x.c->r[2]) >= static_cast<int32_t>(x.c->r[3]));
}

/** Query owner/card, retaining residual argument2. Reread owner after the call,
 * add1 to the result with32-bit wrap and compare the selected deck count as an
 * unsigned word. Return1 iff deckCount >= wrappedResultPlus1. */
void deckReachesWrappedQueryPlus1(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[16] = context;
  ownerCardArguments(x, context);
  ctx::callAt(x, fn::QueryE950C, offsetOf(0x09EDF668));
  x.c->r[3] = ctx::owner(x, context);
  x.c->r[4] = x.c->r[2] + 1u;
  const uint32_t stride = x.c->r[3] * kRecordStride;
  x.c->hi = 0;
  x.c->lo = stride;
  x.c->r[3] = stride;
  x.ret(x.at<PlayerCountPrefix>(x.addr(kRecords) + stride).deckCount >=
        x.c->r[4]);
}

/** Resolve physical key at+20. Only coordinate high-byte14 requests the native
 * follow-up(context,coordinateOwner,14,freshNineBitKey). Reread the key after
 * lookup; its provider may change it. Both admitted and skipped paths return1.
 */
void requestForCoordinate14(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0);
  x.ret(x.at<ContextKey>(context).key);
  x.c->r[17] = context;
  x.c->r[16] = context + offsetof(ContextKey, key);
  x.c->r[4] = x.c->r[2] & 511u;
  ctx::callAt(x, fn::LocatePhysicalKey, offsetOf(0x09F141C0));
  const uint32_t location = x.c->r[2];
  const uint32_t coordinate = (location >> 8) & 0xFFu;
  x.c->r[3] = coordinate;
  x.c->r[6] = kCoordinate14;
  if (coordinate == kCoordinate14) {
    x.c->r[5] = location & 0xFFu;
    x.ret(x.at<ContextKey>(context).key);
    x.c->r[4] = context;
    x.c->r[7] = x.c->r[2] & 511u;
    ctx::callAt(x, fn::RequestA300C, offsetOf(0x09F141E8));
  }
  x.ret(1);
}

/** Select sourceOwner XOR sourceHighBit6. Query6779C receives the original
 * context and selected side. Signed results below2 returnFFFFFFFF. Otherwise
 * QueryD8574 receives that side and live residual args; return1 for nonzero,
 * FFFFFFFF for zero. No query result is interpreted as an owner word. */
void selectSideAfterCountAndPredicate(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.ret((ctx::sourceHigh(x, context) >> 6) & 1u);
  x.c->r[3] = ctx::owner(x, context);
  const uint32_t side = x.c->r[16] = x.c->r[3] ^ x.c->r[2];
  x.c->r[5] = side;
  ctx::callAt(x, fn::Query6779C, offsetOf(0x09ECE8FC));
  x.c->r[1] = static_cast<int32_t>(x.c->r[2]) < 2;
  if (x.c->r[1]) {
    x.ret(0xFFFFFFFFu);
    return;
  }
  x.c->r[4] = side;
  ctx::callAt(x, fn::QueryD8574, offsetOf(0x09ECE918));
  x.ret(x.c->r[2] ? 1u : 0xFFFFFFFFu);
}

// The context check can change the owner. Read the packed source only
// after it succeeds and pass the refreshed owner in both argument slots.
bool passesContextAndOwnerChecks(SwapCtx &x, uint32_t context,
                                 uint32_t contextReturn, uint32_t ownerReturn) {
  ctx::callAt(x, fn::Gate67810, offsetOf(contextReturn));
  if (x.c->r[2] == 0)
    return false;

  const uint32_t source = ctx::source(x, context);
  const uint32_t owner = source & 1u;
  x.c->r[2] = source;
  x.c->r[4] = owner;
  x.c->r[5] = owner;
  ctx::callAt(x, fn::QueryD8914, offsetOf(ownerReturn));
  return x.c->r[2] != 0;
}

/** Require Gate67810 then the same-owner pair predicate. Each accepted gate
 * triggers a fresh owner read. Finally query(owner,card,0) and return whether
 * its signed result is at least2. Every earlier rejection returns0. */
void countAtLeast2AfterContextAndOwnerGates(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[16] = context;
  if (!passesContextAndOwnerChecks(x, context, 0x09EDBEF8, 0x09EDBF14)) {
    x.ret(0);
    return;
  }
  ownerCardArguments(x, context);
  x.c->r[6] = 0;
  ctx::callAt(x, fn::CountCard, offsetOf(0x09EDBF34));
  x.ret(static_cast<int32_t>(x.c->r[2]) >= 2);
}

/** Apply the same two ordered gates, then dispatch67A50 with the original
 * context/value, preserving its full result. Incoming arguments remain live
 * for Gate67810; only later admitted boundaries rebuild their native args. */
void dispatchAfterContextAndOwnerGates(SwapCtx &x) {
  CallbackFrame<2> frame(x);
  const uint32_t context = x.arg(0), value = x.arg(1);
  x.c->r[17] = context;
  x.c->r[16] = value;
  if (!passesContextAndOwnerChecks(x, context, 0x09EDC024, 0x09EDC040)) {
    x.ret(0);
    return;
  }
  x.c->r[4] = context;
  x.c->r[5] = value;
  ctx::callAt(x, fn::Next67A50, offsetOf(0x09EDC054));
}

/** Query(currentOwner,oppositeOwner). Zero returns1 immediately. Nonzero
 * rereads the owner, queries(oppositeOwner,7) and returns2 for any nonzero
 * result, otherwise1. Both providers retain their observable scratch effects.
 */
void queryOppositeMode7AfterOwnerPair(SwapCtx &x) {
  CallbackFrame<1> frame(x);
  const uint32_t context = x.arg(0);
  x.c->r[3] = ctx::source(x, context);
  x.c->r[16] = context;
  x.ret(1);
  x.c->r[4] = x.c->r[3] & 1u;
  x.c->r[5] = 1u - x.c->r[4];
  ctx::callAt(x, fn::QueryD8914, offsetOf(0x09EE0814));
  if (!x.c->r[2]) {
    x.ret(1);
    return;
  }
  x.c->r[3] = ctx::owner(x, context);
  x.ret(1);
  x.c->r[5] = kQueryMode7;
  x.c->r[4] = 1u - x.c->r[3];
  ctx::callAt(x, fn::QueryE3CBC, offsetOf(0x09EE0834));
  x.ret(x.c->r[2] ? 2u : 1u);
}
// clang-format off
SwapReg reg_Turn({"libduel_eng.QueryFieldEffectOrHandBelow4", "libduel_eng", offsetOf(0x09ED98D0), queryFieldEffectOrHandBelow4});
SwapReg reg_Serial({"libduel_eng.DispatchAfterSerialMode1", "libduel_eng", offsetOf(0x09EDBDFC), dispatchAfterSerialMode1});
SwapReg reg_Slots({"libduel_eng.AnyOppositeSlotPredicate", "libduel_eng", offsetOf(0x09EDE230), anyOppositeSlotPredicate});
SwapReg reg_Payload({"libduel_eng.Event6CountReachesPayloadThreshold", "libduel_eng", offsetOf(0x09EDF2A0), event6CountReachesPayloadThreshold});
SwapReg reg_Deck({"libduel_eng.DeckReachesWrappedQueryPlus1", "libduel_eng", offsetOf(0x09EDF648), deckReachesWrappedQueryPlus1});
SwapReg reg_Coordinate({"libduel_eng.RequestForCoordinate14", "libduel_eng", offsetOf(0x09F1419C), requestForCoordinate14});
SwapReg reg_Side({"libduel_eng.SelectSideAfterCountAndPredicate", "libduel_eng", offsetOf(0x09ECE8D0), selectSideAfterCountAndPredicate});
SwapReg reg_Count({"libduel_eng.CountAtLeast2AfterContextAndOwnerGates", "libduel_eng", offsetOf(0x09EDBEE4), countAtLeast2AfterContextAndOwnerGates});
SwapReg reg_Dispatch({"libduel_eng.DispatchAfterContextAndOwnerGates", "libduel_eng", offsetOf(0x09EDC008), dispatchAfterContextAndOwnerGates});
SwapReg reg_Opposite({"libduel_eng.QueryOppositeMode7AfterOwnerPair", "libduel_eng", offsetOf(0x09EE07F0), queryOppositeMode7AfterOwnerPair});
// clang-format on
} // namespace
