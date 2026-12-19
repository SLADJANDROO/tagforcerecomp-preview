/* EU publication polling steps and live-count coordinate traversal. */
#include "callback_frame.h"
#include "card_descriptor.h"
#include "native_call.h"
#include "zone_traversal.h"
namespace {
using namespace duel_eng;
namespace ctx = duel_eng::next_callbacks;
namespace fn {
constexpr uint32_t Publish = offsetOf(0x09F62D88);
constexpr uint32_t Poll = offsetOf(0x09F62DD0);
} // namespace fn
constexpr uint32_t kPublicationCounter = 0x10D8D0;
constexpr uint32_t kUnknownPublicationFlag = 0x10D8CC;
constexpr uint32_t kPacketFields = 0x10D0C0, kOwnerBit = 0x8000;
struct PacketFields {
  uint16_t header, first, second;
};
static_assert(sizeof(PacketFields) == 6 && offsetof(PacketFields, second) == 4);
enum class Payload { None, Owner, OwnerFirst, OwnerPair, OwnerReversedPair };
enum class Code : uint32_t {
  Code01 = 0x01,
  Code2F = 0x2F,
  Code3A = 0x3A,
  Code3B = 0x3B,
  Code3C = 0x3C,
  Code42 = 0x42,
  Code45 = 0x45
};
struct ReturnSites {
  uint32_t published, polled;
};

/** Prepare only the argument lanes the original loads before its phase test.
 * Owner-only roots retain the masked header in r3; wider roots retain the full
 * halfword. Unused lanes remain live until the publish-only zero fill. Return
 * the initialized argument count after the command word. */
unsigned loadPayload(SwapCtx &x, Payload form) {
  if (form == Payload::None)
    return 0;
  const auto &packet = x.at<PacketFields>(x.addr(kPacketFields));
  const uint32_t header = packet.header;
  x.c->r[3] = form == Payload::Owner ? header & kOwnerBit : header;
  x.c->r[5] = (header & kOwnerBit) != 0;
  if (form == Payload::Owner)
    return 1;
  if (form == Payload::OwnerReversedPair) {
    x.c->r[7] = packet.first;
    x.c->r[6] = packet.second;
  } else {
    x.c->r[6] = packet.first;
    if (form == Payload::OwnerPair)
      x.c->r[7] = packet.second;
  }
  return form == Payload::OwnerFirst ? 2 : 3;
}

/** Increment the LIVE counter after publication, preserving 32-bit wrap and the
 * two distinct native scratch layouts. Code45 immediately polls with r2 holding
 * the upper module address and r3 the new counter; other roots return with r3
 * as the upper address and arg0 the new counter. */
void advanceCounter(SwapCtx &x, bool pollImmediately) {
  const uint32_t next = x.at<uint32_t>(x.addr(kPublicationCounter)) + 1u;
  if (pollImmediately) {
    x.ret(ctx::upperAddress(x, kPublicationCounter));
    x.c->r[3] = next;
  } else {
    x.c->r[3] = ctx::upperAddress(x, kPublicationCounter);
    x.c->r[4] = next;
  }
  x.at<uint32_t>(x.addr(kPublicationCounter)) = next;
}

/** Phase 0 publishes once, fills only missing payload lanes with zero and then
 * increments the provider-mutable counter. All ordinary roots return here;
 * code 0x45 alone polls during the same invocation. Nonzero phase skips publish.
 * A zero poll clears unknown10D8CC, preserving poll's r2 and all other effects.
 * There is no inferred completion boolean or private transport implementation.
 */
void publicationStep(SwapCtx &x, Code code, Payload payload, ReturnSites sites) {
  const bool pollImmediately = code == Code::Code45;
  CallbackFrame<0> frame(x);
  const unsigned initialized = loadPayload(x, payload);
  const uint32_t phase = x.at<uint32_t>(x.addr(kPublicationCounter));
  x.c->r[2] = phase;
  if (phase == 0) {
    x.c->r[4] = static_cast<uint32_t>(code);
    for (unsigned lane = initialized; lane < 3; ++lane)
      x.c->r[5 + lane] = 0;
    ctx::callAt(x, fn::Publish, offsetOf(sites.published));
    advanceCounter(x, pollImmediately);
    if (!pollImmediately)
      return;
  }
  x.c->r[4] = static_cast<uint32_t>(code);
  ctx::callAt(x, fn::Poll, offsetOf(sites.polled));
  if (!x.c->r[2]) {
    x.c->r[3] = ctx::upperAddress(x, kUnknownPublicationFlag);
    x.at<uint32_t>(x.addr(kUnknownPublicationFlag)) = 0;
  }
}
/** Code01 has no packet reads; polling retains incoming args1..7. */
void advancePublication01(SwapCtx &x) {
  publicationStep(x, Code::Code01, Payload::None, {0x09F41068, 0x09F41088});
}
/** Code3A passes only the packet owner bit, with zero trailing publish words.
 */
void advancePublication3A(SwapCtx &x) {
  publicationStep(x, Code::Code3A, Payload::Owner, {0x09F41A30, 0x09F41A50});
}
/** Code3C has the same payload contract at its own real start/return sites. */
void advancePublication3C(SwapCtx &x) {
  publicationStep(x, Code::Code3C, Payload::Owner, {0x09F41CC0, 0x09F41CE0});
}
/** Code42 forwards the first packet halfword and zeros only arg3 on publish. */
void advancePublication42(SwapCtx &x) {
  publicationStep(x, Code::Code42, Payload::OwnerFirst,
                  {0x09F41724, 0x09F41744});
}
/** Code45 forwards both packet halves and always polls, even just after
 * publish. It retains its unique counter/r2 scratch state across the immediate
 * poll. */
void advancePublication45(SwapCtx &x) {
  publicationStep(x, Code::Code45, Payload::OwnerPair, {0x09F37A04, 0x09F37A24});
}
/** Code2F forwards both packet halves but defers polling until a later call. */
void advancePublication2F(SwapCtx &x) {
  publicationStep(x, Code::Code2F, Payload::OwnerPair,
                  {0x09F41834, 0x09F41854});
}
/** Code3B swaps the two forwarded packet halves; it does not swap source data.
 */
void advancePublication3B(SwapCtx &x) {
  publicationStep(x, Code::Code3B, Payload::OwnerReversedPair,
                  {0x09F41B44, 0x09F41B64});
}

/** Coordinate12 traverses the extra-deck count at record+18. */
void visitExtraDeckCoordinates(SwapCtx &x) {
  zone_traversal::visitLive(x, {kExtraDeckStorage, 12, 0x09F18C74, zone_traversal::Side::Own, 0});
}
/** Coordinate14 traverses the graveyard count at record+14. */
void visitGraveyardCoordinates(SwapCtx &x) {
  zone_traversal::visitLive(x, {kGraveyardStorage, 14, 0x09F1B890, zone_traversal::Side::Own, 0});
}
/** Coordinate15 traverses the native count at record+1C with identical ABI. */
void visitCoordinate15Entries(SwapCtx &x) {
  zone_traversal::visitLive(x, {kBanishedStorage, 15, 0x09F1DEA4, zone_traversal::Side::Own, 0});
}
// clang-format off
SwapReg r01({"libduel_eng.AdvancePublication01","libduel_eng",offsetOf(0x09F4103C),advancePublication01});
SwapReg r3A({"libduel_eng.AdvancePublication3A","libduel_eng",offsetOf(0x09F419FC),advancePublication3A});
SwapReg r3C({"libduel_eng.AdvancePublication3C","libduel_eng",offsetOf(0x09F41C8C),advancePublication3C});
SwapReg r42({"libduel_eng.AdvancePublication42","libduel_eng",offsetOf(0x09F416E8),advancePublication42});
SwapReg r45({"libduel_eng.AdvancePublication45","libduel_eng",offsetOf(0x09F379C4),advancePublication45});
SwapReg r2F({"libduel_eng.AdvancePublication2F","libduel_eng",offsetOf(0x09F417F4),advancePublication2F});
SwapReg r3B({"libduel_eng.AdvancePublication3B","libduel_eng",offsetOf(0x09F41B04),advancePublication3B});
SwapReg rExtra({"libduel_eng.VisitExtraDeckCoordinates","libduel_eng",offsetOf(0x09F18C2C),visitExtraDeckCoordinates});
SwapReg rGrave({"libduel_eng.VisitGraveyardCoordinates","libduel_eng",offsetOf(0x09F1B848),visitGraveyardCoordinates});
SwapReg r15({"libduel_eng.VisitCoordinate15Entries","libduel_eng",offsetOf(0x09F1DE5C),visitCoordinate15Entries});
// clang-format on
} // namespace
