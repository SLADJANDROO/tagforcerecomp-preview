/* Ten small EU duel steps that chain two native steps, guard one step on a query, or classify a card id.
 * See docs/tf1effects/GUARDED_STEP_CHAINS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "next_callbacks.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t ResolveCoordinate = offsetOf(0x09F42E1C);
constexpr uint32_t DualArgumentStepA = offsetOf(0x09F2B0E0);
constexpr uint32_t ModeFourteenStep = offsetOf(0x09F2E9CC);
constexpr uint32_t QueueModeStep = offsetOf(0x09F2BCEC);
constexpr uint32_t CardFilter = offsetOf(0x09F55A98);
constexpr uint32_t FollowUpStep = offsetOf(0x09E8DB14);
constexpr uint32_t SyncStep = offsetOf(0x09F2BE58);
constexpr uint32_t QueryStep = offsetOf(0x09F28B88);
constexpr uint32_t PackedFirstStep = offsetOf(0x09F2FF90);
constexpr uint32_t PackedSecondStep = offsetOf(0x09F35D34);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCoordinateD = 0x09F2B9D4, AfterStepD = 0x09F2B9EC;
constexpr uint32_t AfterCoordinateC = 0x09F2BA30, AfterStepC = 0x09F2BA48;
constexpr uint32_t AfterActiveCount = 0x09F27530, AfterSync = 0x09F27550;
constexpr uint32_t AfterCardFilter = 0x09E8DC14, AfterFollowUp = 0x09E8DC28;
constexpr uint32_t AfterCoordinateLastTwo = 0x09F2F060, AfterModeStepLastTwo = 0x09F2F07C;
constexpr uint32_t AfterCoordinateLastOne = 0x09F2F0AC, AfterModeStepLastOne = 0x09F2F0C8;
constexpr uint32_t AfterQuery = 0x09F5D434, AfterQueuedStep = 0x09F5D450;
constexpr uint32_t AfterFieldEffect = 0x09F00B38, AfterQueuedStepFieldEffect = 0x09F00B5C;
constexpr uint32_t AfterPackedFirst = 0x09F60288, AfterPackedSecond = 0x09F602A4;
} // namespace return_site

constexpr uint32_t kCoordinateKindD = 0x0D, kCoordinateKindC = 0x0C;
constexpr uint32_t kFieldEffectCoordinateKind = 0x0B;
constexpr uint32_t kCardFilterProperty = 0x15A3;
constexpr uint32_t kTrackedCardId = 0x1510;
constexpr uint32_t kTrackedStateBit = 2; /* bit of the target-override word that mirrors the tracked card */
constexpr uint32_t kModeFourteen = 0x0E, kModeFourteenFlag = 1;
constexpr uint32_t kQueryAmount = 500;
constexpr uint32_t kQueueModeOnce = 1, kQueueModeFive = 5;
constexpr uint32_t kRefOwnerByteOffset = 2;
constexpr uint32_t kPackedHalfwordOffset = 0x14;
constexpr uint32_t kPackedValueMask = 0x1FF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t referenceOwner(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset) & 1; }

/* Two sibling entries: resolve a coordinate of the given kind for (`arg0`, kind, `arg1`), then call the dual-argument
 * step with (`arg0`, kind, `arg1`, coordinate, `arg2`). They differ only in the kind. */
void resolveThenApply(SwapCtx &x, uint32_t kind, uint32_t afterCoordinate, uint32_t afterStep) {
    CallbackFrame<3, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1), third = x.arg(2);
    leaveResidue(x, {{s2, first}, {s1, second}, {s0, third}, {a1, kind}, {a2, second}});
    const uint32_t coordinate = step::callWithReturnSite(x, fn::ResolveCoordinate, afterCoordinate);
    leaveResidue(x, {{a0, first}, {a1, kind}, {a2, second}, {a3, coordinate}, {t0, third}});
    x.ret(step::callWithReturnSite(x, fn::DualArgumentStepA, afterStep));
}
void resolveThenApplyKindD(SwapCtx &x) { resolveThenApply(x, kCoordinateKindD, return_site::AfterCoordinateD, return_site::AfterStepD); }
void resolveThenApplyKindC(SwapCtx &x) { resolveThenApply(x, kCoordinateKindC, return_site::AfterCoordinateC, return_site::AfterStepC); }

/* Card ids that make up this class (1 when listed, otherwise 0). */
constexpr uint32_t kClassCardIds[] = {0x1A38, 0x1932, 0x1517, 0x12FD, 0x1300};
void cardIdInClass(SwapCtx &x) {
    for (const uint32_t id : kClassCardIds) {
        if (x.arg(0) == id) { x.ret(1); return; }
    }
    x.ret(0);
}

/* Calls the sync step when "a card with the tracked id is active" disagrees with bit 2 of the target-override-enabled word,
 * and returns whether it did. */
void syncStepWhenTrackedActivityChanged(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[a0] = kTrackedCardId;
    const int32_t activeCount = static_cast<int32_t>(step::callWithReturnSite(x, duel_eng::fn::CountActiveFieldCardsWithId, return_site::AfterActiveCount));
    const uint32_t isActive = 0 < activeCount;
    const uint32_t recordedBit = (guestWord(x, kTargetOverrideEnabled) >> kTrackedStateBit) & 1;
    leaveResidue(x, {{a0, isActive}, {v0, recordedBit}});
    if (isActive == recordedBit) { x.ret(0); return; }
    step::callWithReturnSite(x, fn::SyncStep, return_site::AfterSync);
    x.ret(1);
}

/* Runs the follow-up step on (`arg0`, `arg1`) only while the card filter finds something for `arg0`. */
void followUpWhenCardFilterMatches(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1);
    leaveResidue(x, {{s1, first}, {s0, second}, {a1, kCardFilterProperty}});
    const uint32_t matches = step::callWithReturnSite(x, fn::CardFilter, return_site::AfterCardFilter);
    if (matches == 0) { x.ret(0); return; }
    leaveResidue(x, {{a0, first}, {a1, second}});
    x.ret(step::callWithReturnSite(x, fn::FollowUpStep, return_site::AfterFollowUp));
}

/* Resolve a coordinate for (`arg0`, kind 0xB, `arg1`) and request mode 0xE for it, unless `arg1` is negative.
 * The two entries differ only in the request's last argument. */
void requestModeFourteen(SwapCtx &x, uint32_t lastArgument, uint32_t afterCoordinate, uint32_t afterRequest) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t first = x.arg(0), second = x.arg(1);
    leaveResidue(x, {{s0, first}, {a2, second}});
    if (static_cast<int32_t>(second) < 0) return;
    leaveResidue(x, {{a1, kFieldEffectCoordinateKind}});
    const uint32_t coordinate = step::callWithReturnSite(x, fn::ResolveCoordinate, afterCoordinate);
    leaveResidue(x, {{a0, first}, {a1, coordinate}, {a2, 0}, {a3, kModeFourteen}, {t0, kModeFourteenFlag}, {t1, lastArgument}});
    x.ret(step::callWithReturnSite(x, fn::ModeFourteenStep, afterRequest));
}
void requestModeFourteenLastArgTwo(SwapCtx &x) {
    requestModeFourteen(x, 2, return_site::AfterCoordinateLastTwo, return_site::AfterModeStepLastTwo);
}
void requestModeFourteenLastArgOne(SwapCtx &x) {
    requestModeFourteen(x, 1, return_site::AfterCoordinateLastOne, return_site::AfterModeStepLastOne);
}

/* For a reference (owner in bit 0 of byte +2, card id halfword at +0): when the query for the other side with
 * amount 500 holds, queue a step for the card in mode 1. Always returns 0. */
void queueStepWhenQueryHolds(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t owner = referenceOwner(x, referenceAddress);
    leaveResidue(x, {{s0, referenceAddress}, {v0, 1}, {v1, owner}, {a1, 1 - owner}, {a2, kQueryAmount}});
    if (step::callWithReturnSite(x, fn::QueryStep, return_site::AfterQuery) != 0) {
        leaveResidue(x, {{a0, 0}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, kQueueModeOnce}, {a3, 0}});
        step::callWithReturnSite(x, fn::QueueModeStep, return_site::AfterQueuedStep);
    }
    x.ret(0);
}

/* For a reference: unless its owner's field-effect list already holds an entry coded with the reference's card id,
 * queue a step in mode 5 carrying the turn number. Always returns 0. */
void queueStepUnlessFieldEffectPresent(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t ownerByte = x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset);
    const uint32_t cardId = x.at<uint16_t>(referenceAddress);
    leaveResidue(x, {{s0, referenceAddress}, {v0, ownerByte}, {a0, ownerByte & 1}, {a1, kFieldEffectCoordinateKind}, {a2, cardId}});
    if (step::callWithReturnSite(x, duel_eng::fn::HasFieldCardEffect, return_site::AfterFieldEffect) == 0) {
        const uint32_t owner = referenceOwner(x, referenceAddress);
        leaveResidue(x, {{v1, x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset)},
                         {v0, next_callbacks::upperAddress(x, offsetOf(kDuelTurnNumber))},
                         {a0, owner}, {a1, cardId}, {a2, kQueueModeFive}, {a3, x.at<uint16_t>(x.moved(kDuelTurnNumber, kModuleBase))}});
        step::callWithReturnSite(x, fn::QueueModeStep, return_site::AfterQueuedStepFieldEffect);
    }
    x.ret(0);
}

/* A slot's packed fields (halfword at +0x14: nine-bit value in bits 0..8; byte +0x15: bit 1 flag, bits 2..5 nibble)
 * are handed to two native steps, first with the value, then with the owner object. Always returns 0. */
void applyPackedFieldsTwice(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t object = x.arg(0);
    const uint32_t packedAddress = object + kPackedHalfwordOffset;
    const uint32_t byte = x.at<uint8_t>(packedAddress + 1);
    const uint32_t value = x.at<uint16_t>(packedAddress);
    const uint32_t flag = (byte >> 1) & 1, nibble = (byte >> 2) & 0xF;
    leaveResidue(x, {{s0, object}, {s1, packedAddress}, {v0, value}, {v1, byte << 26},
                     {a0, flag}, {a1, nibble}, {a2, value & kPackedValueMask}});
    step::callWithReturnSite(x, fn::PackedFirstStep, return_site::AfterPackedFirst);
    const uint32_t reread = x.at<uint8_t>(packedAddress + 1);
    leaveResidue(x, {{v1, reread}, {v0, reread << 26}, {a0, object}, {a1, (reread >> 1) & 1}, {a2, (reread >> 2) & 0xF}});
    step::callWithReturnSite(x, fn::PackedSecondStep, return_site::AfterPackedSecond);
    x.ret(0);
}

// clang-format off
SwapReg rD({"libduel_eng.ResolveThenApplyKindD","libduel_eng",offsetOf(0x09F2B9A8),resolveThenApplyKindD});
SwapReg rC({"libduel_eng.ResolveThenApplyKindC","libduel_eng",offsetOf(0x09F2BA04),resolveThenApplyKindC});
SwapReg rClass({"libduel_eng.CardIdClass09F4730C","libduel_eng",offsetOf(0x09F4730C),cardIdInClass});
SwapReg rSync({"libduel_eng.SyncStepWhenTrackedActivityChanged","libduel_eng",offsetOf(0x09F27520),syncStepWhenTrackedActivityChanged});
SwapReg rFollow({"libduel_eng.FollowUpWhenCardFilterMatches","libduel_eng",offsetOf(0x09E8DBF4),followUpWhenCardFilterMatches});
SwapReg rModeTwo({"libduel_eng.RequestModeFourteenLastArgTwo","libduel_eng",offsetOf(0x09F2F040),requestModeFourteenLastArgTwo});
SwapReg rModeOne({"libduel_eng.RequestModeFourteenLastArgOne","libduel_eng",offsetOf(0x09F2F08C),requestModeFourteenLastArgOne});
SwapReg rQuery({"libduel_eng.QueueStepWhenQueryHolds09F5D40C","libduel_eng",offsetOf(0x09F5D40C),queueStepWhenQueryHolds});
SwapReg rEffect({"libduel_eng.QueueStepUnlessFieldEffectPresent","libduel_eng",offsetOf(0x09F00B14),queueStepUnlessFieldEffectPresent});
SwapReg rPacked({"libduel_eng.ApplyPackedFieldsTwice09F60250","libduel_eng",offsetOf(0x09F60250),applyPackedFieldsTwice});
// clang-format on
} // namespace
