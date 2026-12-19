/* EU protocol24/25 amount requests and their ordered native gates. */
#include "callback_frame.h"
#include "native_call.h"
#include <cstring>

namespace {
using namespace duel_eng;
namespace ctx = duel_eng::next_callbacks;
namespace fn {
constexpr uint32_t FieldEffect = offsetOf(0x09F465C0);
constexpr uint32_t CountCard = offsetOf(0x09F4C490);
constexpr uint32_t Enqueue = offsetOf(0x09F38F00);
constexpr uint32_t OppositeSlotEffects = offsetOf(0x09F27738);
constexpr uint32_t Notify = offsetOf(0x09F15694);
constexpr uint32_t Command30 = offsetOf(0x09F28A10);
constexpr uint32_t Request25 = offsetOf(0x09F28CB4);
constexpr uint32_t ApplyCardPolicy = offsetOf(0x09F24668);
} // namespace fn
constexpr uint32_t kFieldQueryZone = 11;
constexpr uint32_t kOptionalGateCard = 6149, kFirstGateCard = 6224;
constexpr uint32_t kSecondGateCard = 6662, kCountGateCard = 6340;
constexpr uint32_t kSkipSlotEffectsCard = 5531, kRedirectCard = 4694;
constexpr uint32_t kPolicyCard = 5197, kAnyPosition = 0xFFFFFFFFu;
constexpr uint32_t kAmountLimit = 65536, kHalfMask = 0xFFFF;
constexpr uint32_t kOwnerHeaderBit = 0x8000;
struct NotificationPayload {
  uint16_t amount;
  uint8_t ownerAndUnknownBits;
  uint8_t unknown03;
};
struct RequestFrame {
  uint8_t savedRegistersAndUnknown00[28];
  NotificationPayload notification;
};
static_assert(sizeof(NotificationPayload) == 4);
static_assert(sizeof(RequestFrame) == 32 &&
              offsetof(RequestFrame, notification) == 28);

/** Test one native field predicate with fresh full owner and fixed zone 11.
 * Retain its complete result and all callee scratch effects; signed-negative
 * results are nonzero rejections just like positive results. */
bool rejectsFieldRequest(SwapCtx &x, uint32_t owner, uint32_t card,
                         uint32_t returnSite) {
  x.c->r[4] = owner;
  x.c->r[5] = kFieldQueryZone;
  x.c->r[6] = card;
  ctx::callAt(x, fn::FieldEffect, offsetOf(returnSite));
  return x.c->r[2] != 0;
}

/** Apply the signed native bound, publishing its comparison residue in r1.
 * Negative words retain their full value; only packet construction truncates.
 * The owning wrapper also stores the result into its native saved register. */
uint32_t boundedAmount(SwapCtx &x, uint32_t amount) {
  x.c->r[1] = static_cast<int32_t>(amount) < static_cast<int32_t>(kAmountLimit);
  return x.c->r[1] ? amount : kHalfMask;
}

/** Submit the four protocol words while retaining the computed header in r2.
 * Full owner nonzero sets header bit15; it is deliberately not owner&1. */
void submitAmount(SwapCtx &x, uint32_t owner, uint32_t amount,
                  uint32_t protocol, uint32_t mode, uint32_t returnSite) {
  x.ret((owner ? kOwnerHeaderBit : 0) | protocol);
  x.c->r[4] = x.c->r[2];
  x.c->r[5] = amount & kHalfMask;
  x.c->r[6] = mode;
  x.c->r[7] = 0;
  ctx::callAt(x, fn::Enqueue, offsetOf(returnSite));
}

/** Build the four-byte notification from LIVE guest stack residue after calls.
 * Only amount and owner bit0 are replaced. Unknown flag bits and the last byte
 * remain observable native data, including any mutation by preceding callees.
 * memcpy loads the word without violating C++ aliasing; guest memory is LE. */
void notifyAmount(SwapCtx &x, uint32_t owner, uint32_t amount,
                  uint32_t notification, uint32_t returnSite) {
  auto &payload = x.at<RequestFrame>(x.c->r[29]).notification;
  x.c->r[3] = owner & 1u;
  x.ret((payload.ownerAndUnknownBits & ~1u) | x.c->r[3]);
  payload.amount = static_cast<uint16_t>(amount);
  payload.ownerAndUnknownBits = static_cast<uint8_t>(x.c->r[2]);
  uint32_t word;
  std::memcpy(&word, &payload, sizeof(word));
  x.c->r[5] = word;
  x.c->r[4] = notification;
  ctx::callAt(x, fn::Notify, offsetOf(returnSite));
}

// A failed check ends the request. The order also determines which
// callbacks can modify the field before the count is read.
bool canSubmitAmount25(SwapCtx &x, uint32_t owner, bool checkOptionalCard) {
  if (checkOptionalCard && rejectsFieldRequest(x, owner, kOptionalGateCard, 0x09F28CF4))
    return false;
  if (rejectsFieldRequest(x, owner, kFirstGateCard, 0x09F28D14) ||
      rejectsFieldRequest(x, owner, kSecondGateCard, 0x09F28D30))
    return false;

  x.c->r[4] = owner;
  x.c->r[5] = kCountGateCard;
  x.c->r[6] = kAnyPosition;
  ctx::callAt(x, fn::CountCard, offsetOf(0x09F28D4C));
  return x.c->r[2] == 0;
}

// Protocol 0x25 reports admission. Once admitted, the notification
// result cannot turn success into failure.
void requestAmount25(SwapCtx &x) {
  CallbackFrame<3, 32, 12> frame(x);
  const uint32_t owner = x.arg(0), optionalCheck = x.arg(2);
  const uint32_t cardParameter = x.arg(3);
  uint32_t amount = x.arg(1);
  x.c->r[16] = cardParameter;
  x.c->r[17] = amount;
  x.c->r[18] = owner;
  if (amount == 0 || !canSubmitAmount25(x, owner, optionalCheck != 0)) {
    x.ret(0);
    return;
  }

  amount = x.c->r[17] = boundedAmount(x, amount);
  submitAmount(x, owner, amount, 0x25, 0, 0x09F28D90);
  x.ret(kSkipSlotEffectsCard);
  if (cardParameter != kSkipSlotEffectsCard) {
    x.c->r[4] = owner;
    ctx::callAt(x, fn::OppositeSlotEffects, offsetOf(0x09F28DA4));
  }
  notifyAmount(x, owner, amount, 16, 0x09F28DCC);
  x.ret(1);
}

// Redirection happens before saturation. Command 30 runs first and the
// delegated request receives the original amount, including its high bits.
void redirectToAmount25(SwapCtx &x, uint32_t opposite, uint32_t owner, uint32_t amount) {
  x.c->r[4] = opposite;
  x.c->r[5] = kRedirectCard;
  ctx::callAt(x, fn::Command30, offsetOf(0x09F29A18));

  x.c->r[4] = owner;
  x.c->r[5] = amount;
  x.c->r[6] = 1;
  x.c->r[7] = kRedirectCard;
  ctx::callAt(x, fn::Request25, offsetOf(0x09F29A2C));
}

// Protocol 0x24 preserves the incoming result for a zero amount.
// Otherwise it returns either the delegated result or the policy result.
void requestAmount24(SwapCtx &x) {
  CallbackFrame<3, 32, 12> frame(x);
  const uint32_t owner = x.arg(0);
  uint32_t amount = x.arg(1);
  x.c->r[18] = amount;
  x.c->r[16] = owner;
  if (!amount)
    return;
  x.ret(1);
  const uint32_t opposite = 1u - owner;
  x.c->r[17] = opposite;
  x.c->r[4] = opposite;
  x.c->r[5] = kRedirectCard;
  x.c->r[6] = kAnyPosition;
  ctx::callAt(x, fn::CountCard, offsetOf(0x09F29A04));
  if (x.c->r[2]) {
    redirectToAmount25(x, opposite, owner, amount);
    return;
  }
  amount = x.c->r[18] = boundedAmount(x, amount);
  submitAmount(x, owner, amount, 0x24, 4, 0x09F29A68);
  notifyAmount(x, owner, amount, 17, 0x09F29A90);
  x.c->r[4] = owner;
  x.c->r[5] = kPolicyCard;
  x.c->r[6] = 1;
  ctx::callAt(x, fn::ApplyCardPolicy, offsetOf(0x09F29AA0));
}
SwapReg reg_Request25({"libduel_eng.RequestAmount25", "libduel_eng",
                       fn::Request25, requestAmount25});
SwapReg reg_Request24({"libduel_eng.RequestAmount24", "libduel_eng",
                       offsetOf(0x09F299CC), requestAmount24});
} // namespace
