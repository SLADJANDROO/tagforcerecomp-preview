/* EU small callers: each prepares a few arguments, makes one or two native
 * calls and returns or reshapes the result. See docs/tf1effects/STEP_CALLERS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t QueryAWithFlagB = offsetOf(0x09F4E574);
constexpr uint32_t QueryAWithoutFlagB = offsetOf(0x09F4E708);
constexpr uint32_t CountStep = offsetOf(0x09EB2F2C);
constexpr uint32_t EffectiveCardId = offsetOf(0x09F4ABF0); // GetEffectiveFieldCardId
constexpr uint32_t CardIdRequest = offsetOf(0x09F24428);
constexpr uint32_t CardIdStep = offsetOf(0x09EABC4C);
constexpr uint32_t CommitStep = offsetOf(0x09E91FE8);
constexpr uint32_t MaskedRequest = offsetOf(0x09F243C8);
constexpr uint32_t PackedHeaderStep = offsetOf(0x09ED12E0);
constexpr uint32_t ProbeStep = offsetOf(0x09E8E568);
constexpr uint32_t ApplyStep = offsetOf(0x09EB3E88);
constexpr uint32_t SlotLimitedStep = offsetOf(0x09ED5AB0);
} // namespace fn

namespace site {
constexpr uint32_t QueryWithFlag = 0x09E6EB78, QueryWithoutFlag = 0x09E6EB88;
constexpr uint32_t Count = 0x09E6FA1C;
constexpr uint32_t EffectiveId = 0x09E7E80C, CardIdRequest = 0x09E7E81C;
constexpr uint32_t MaskedRequest = 0x09E9C690;
constexpr uint32_t Probe = 0x09EB3EDC, Apply = 0x09EB3EF0;
constexpr uint32_t SlotLimited = 0x09F11468;
} // namespace site

constexpr uint32_t kRequestCardIdTag = 5498;
constexpr uint32_t kRequestMask = 0xFFFE;
constexpr uint32_t kMaskedResult = 8;
constexpr uint32_t kApplyArgument = 26;
constexpr uint32_t kCommitFlagByte = 0x09F788BC, kCommitFlagDefault = 30;
constexpr uint32_t kHeaderTag = 0x500000, kHeaderTopBit = 0x80000000, kLow16 = 0xFFFF;
constexpr uint32_t kMonsterSlotLimit = 5;
constexpr uint32_t kKindFifteen = 15, kKindShift = 6, kKindMask = 0x3F;
constexpr uint32_t kTargetByte22Bit = 5;

/** Reference as read by the originals: byte 2 holds the player in bit 0 and
 * bits 6..11 of the halfword at +2 a six-bit kind; byte 22 bit 5 is one flag. */
struct TargetRef {
    uint8_t unknown00[2];
    uint16_t header02;
    uint8_t unknown04[18];
    uint8_t flags16;
};
static_assert(offsetof(TargetRef, flags16) == 22);

/** Argument 3 selects which of two queries runs; the other registers are the
 * callee's own. */
void selectQueryByFlag(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    if (x.arg(3))
        x.ret(step::callWithReturnSite(x, fn::QueryAWithFlagB, site::QueryWithFlag));
    else
        x.ret(step::callWithReturnSite(x, fn::QueryAWithoutFlagB, site::QueryWithoutFlag));
}
/** True when the shared count is positive (signed). */
void countIsPositive(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.ret(static_cast<int32_t>(step::callWithReturnSite(x, fn::CountStep, site::Count)) > 0);
}
/** Asks for the effective card id of argument 0, then requests it with the tag. */
void requestEffectiveCardId(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t card = x.arg(0);
    x.c->r[16] = card;
    const uint32_t id = step::callWithReturnSite(x, fn::EffectiveCardId, site::EffectiveId);
    x.c->r[4] = card;
    x.c->r[5] = kRequestCardIdTag;
    x.c->r[6] = id;
    x.ret(step::callWithReturnSite(x, fn::CardIdRequest, site::CardIdRequest));
}
/** (player, slot): the slot's 13-bit card id becomes argument 0 of the step. */
void cardIdOfSlotStep(SwapCtx &x) {
    const uint32_t player = x.arg(0) & 1, slot = x.arg(1);
    const uint32_t offset = player * kPlayerRecordStride;
    const uint32_t base = x.moved(kDuelPlayerRecords, kModuleBase) + offset;
    const uint32_t word = x.at<FieldCardSlot>(base + (kFieldCardSlots - kDuelPlayerRecords) + slot * kFieldCardSlotStride).cardIdAndFlags;
    x.c->hi = 0;
    x.c->lo = offset;
    x.c->r[2] = word;
    x.c->r[3] = base;
    x.ret(contextCall(x, fn::CardIdStep, word & 0x1FFF, x.arg(1), x.arg(2), x.arg(3)));
}
/** Defaults the flag byte to 30 when it is zero, then runs the commit step. */
void defaultFlagThenCommit(SwapCtx &x) {
    uint8_t &flag = x.at<uint8_t>(x.moved(kCommitFlagByte, kModuleBase));
    if (!flag) {
        x.c->r[3] = kCommitFlagDefault;
        x.c->r[2] = next_callbacks::upperAddress(x, offsetOf(kCommitFlagByte));
        flag = kCommitFlagDefault;
    } else {
        x.c->r[2] = flag;
    }
    x.ret(contextCall(x, fn::CommitStep, x.arg(0), x.arg(1), x.arg(2), x.arg(3)));
}
/** Masked request with argument 2 moved up: the result becomes 8 or 0. */
void maskedRequestResult(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[6] = x.arg(1);
    x.c->r[5] = kRequestMask;
    x.ret(step::callWithReturnSite(x, fn::MaskedRequest, site::MaskedRequest) ? kMaskedResult : 0);
}
/** Header word from the low bit of argument 0 (moved to bit 31), a tag and the
 * low half of argument 1; zeros for the last two arguments. */
void packedHeaderStep(SwapCtx &x) {
    const uint32_t top = (x.arg(0) << 31) & kHeaderTopBit, tagged = top | kHeaderTag;
    const uint32_t low = x.arg(1) & kLow16;
    x.c->r[2] = low;
    x.c->r[3] = tagged;
    x.ret(contextCall(x, fn::PackedHeaderStep, tagged | low, 0, 0, x.arg(3)));
}
/** Runs the probe; when it is nonzero applies the step with (26, 1). */
void probeThenApply(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    if (!step::callWithReturnSite(x, fn::ProbeStep, site::Probe)) {
        x.ret(0);
        return;
    }
    x.c->r[4] = kApplyArgument;
    x.c->r[5] = 1;
    x.ret(step::callWithReturnSite(x, fn::ApplyStep, site::Apply));
}
/** Kind-15 reference whose flag bit differs from its player bit. */
void kindFifteenFlagDiffers(SwapCtx &x) {
    const TargetRef &ref = x.at<TargetRef>(x.arg(0));
    const uint32_t kind = (ref.header02 >> kKindShift) & kKindMask;
    x.c->r[3] = kind;
    x.c->r[2] = kKindFifteen;
    if (kind != kKindFifteen) {
        x.ret(0);
        return;
    }
    const uint32_t flag = (ref.flags16 >> kTargetByte22Bit) & 1, player = ref.header02 & 1;
    x.c->r[3] = flag;
    x.ret((flag ^ player) != 0);
}
/** Runs the slot-limited step only for a slot below 5 (signed). */
void slotLimitedStep(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const bool inRange = static_cast<int32_t>(x.arg(2)) < static_cast<int32_t>(kMonsterSlotLimit);
    x.c->r[2] = inRange;
    if (!inRange) {
        x.ret(0);
        return;
    }
    x.ret(step::callWithReturnSite(x, fn::SlotLimitedStep, site::SlotLimited));
}

// clang-format off
SwapReg rQuery({"libduel_eng.SelectQueryByFlag","libduel_eng",offsetOf(0x09E6EB64),selectQueryByFlag});
SwapReg rCount({"libduel_eng.CountIsPositive","libduel_eng",offsetOf(0x09E6FA0C),countIsPositive});
SwapReg rReq({"libduel_eng.RequestEffectiveCardId","libduel_eng",offsetOf(0x09E7E7F8),requestEffectiveCardId});
SwapReg rSlot({"libduel_eng.CardIdOfSlotStep","libduel_eng",offsetOf(0x09E7E82C),cardIdOfSlotStep});
SwapReg rFlag({"libduel_eng.DefaultFlagThenCommit","libduel_eng",offsetOf(0x09E93AD4),defaultFlagThenCommit});
SwapReg rMasked({"libduel_eng.MaskedRequestResult","libduel_eng",offsetOf(0x09E9C67C),maskedRequestResult});
SwapReg rHeader({"libduel_eng.PackedHeaderStep","libduel_eng",offsetOf(0x09E9CDF8),packedHeaderStep});
SwapReg rProbe({"libduel_eng.ProbeThenApply","libduel_eng",offsetOf(0x09EB3ECC),probeThenApply});
SwapReg rKind({"libduel_eng.KindFifteenFlagDiffers","libduel_eng",offsetOf(0x09ED91D4),kindFifteenFlagDiffers});
SwapReg rLimit({"libduel_eng.SlotLimitedStep","libduel_eng",offsetOf(0x09F11448),slotLimitedStep});
// clang-format on
} // namespace
