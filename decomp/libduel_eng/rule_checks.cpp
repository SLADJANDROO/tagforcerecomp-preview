/* libduel_eng: player-specific locks and action eligibility checks. */
#include "../common/swap.h"
#include "duel_data.h"

#define MODULE "libduel_eng"

namespace {
using namespace duel_eng;

uint32_t playerStateFlags(SwapCtx &x, uint32_t player) {
    const uint32_t records = x.addr(offsetOf(kDuelPlayerRecords));
    return x.at<DuelPlayerStateFlags>(records + (player & 1u) * kPlayerRecordStride).flags;
}

uint32_t countPlayerCard(SwapCtx &x, uint32_t player, uint32_t cardId) {
    return x.callLocal(fn::CountOtherActiveFieldCardsWithId, player, cardId, kNoRestrictionTarget);
}

/* FUN_09f43954(player): permits the exception granted by effect 0x1679, unless effect 0x1A1B blocks it. */
static void swap_IsPlayerActionAllowedUnderLocks(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    const uint32_t exception = x.callLocal(fn::HasFieldCardEffectWithValue, player, kFieldEffectZone,
        kEffectCodeActionRestriction, 2);
    if (exception != 0) { x.ret(exception); return; }
    x.ret(x.callLocal(fn::HasFieldCardEffect, player, kFieldEffectZone, kEffectCodeActionBlocker) == 0 ? 1u : 0u);
}
static SwapReg reg_IsPlayerActionAllowedUnderLocks({"libduel_eng.IsPlayerActionAllowedUnderLocks", MODULE,
    offsetOf(0x09F43954), swap_IsPlayerActionAllowedUnderLocks, true});

/* FUN_09f43c04(player): checks player flags, card 0x13FF, card 0x12B1, and the 0x1679 phase restriction. */
static void swap_CanAdvanceDuelPhase(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    if (((playerStateFlags(x, player) >> kPlayerCannotSpecialSummonFlag) & 1u) != 0) { x.ret(0); return; }
    if (countPlayerCard(x, player, kCardIdSpecialSummonRestriction) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdSummonBan) != 0) { x.ret(0); return; }
    x.ret(x.callLocal(fn::HasFieldCardEffectWithValue, player, kFieldEffectZone, kEffectCodeActionRestriction, 1) == 0 ? 1u : 0u);
}
static SwapReg reg_CanAdvanceDuelPhase({"libduel_eng.CanAdvanceDuelPhase", MODULE, offsetOf(0x09F43C04), swap_CanAdvanceDuelPhase, true});

/* FUN_09f43adc(player): checks all current special-summon blockers for a player. */
static void swap_CanSpecialSummon(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    if (((playerStateFlags(x, player) >> kPlayerCannotSpecialSummonFlag) & 1u) != 0) { x.ret(0); return; }
    if (countPlayerCard(x, player, kCardIdSpecialSummonRestriction) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdSummonBan) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffectKind1Or2, player, kFieldEffectZone, kEffectCodeSummonLock) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffectWithValue, player, kFieldEffectZone, kEffectCodeActionRestriction, 1) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffect, player, kFieldEffectZone, kEffectCodeActivationBlocker) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffect, player, kFieldEffectZone, kEffectCodeActionLockA) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffect, player, kFieldEffectZone, kEffectCodeActionLockB) != 0) { x.ret(0); return; }
    x.ret(countPlayerCard(x, player, kCardIdFinalSummonRestriction) == 0 ? 1u : 0u);
}
static SwapReg reg_CanSpecialSummon({"libduel_eng.CanSpecialSummon", MODULE, offsetOf(0x09F43ADC), swap_CanSpecialSummon, true});

/* FUN_09f43ca0(player): checks player flags, card limits, and effects that prevent setting a card. */
static void swap_CanSetCard(SwapCtx &x) {
    const uint32_t player = x.arg(0);
    if (((playerStateFlags(x, player) >> kPlayerCannotSetFlag) & 1u) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdSetBan) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdSummonBan) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffectKind1Or2, player, kFieldEffectZone, kEffectCodeSummonLock) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::HasFieldCardEffectWithValue, player, kFieldEffectZone, kEffectCodeActionRestriction, 1) != 0) { x.ret(0); return; }
    x.ret(x.callLocal(fn::HasFieldCardEffect, player, kFieldEffectZone, kEffectCodeSetBlocker) == 0 ? 1u : 0u);
}
static SwapReg reg_CanSetCard({"libduel_eng.CanSetCard", MODULE, offsetOf(0x09F43CA0), swap_CanSetCard, true});

/* FUN_09f43f00(): returns lock bits: all actions, monsters, player 0, and player 1. */
static void swap_GetDuelActionLockMask(SwapCtx &x) {
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdGlobalActionLockA) != 0 ||
        x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdGlobalActionLockB) != 0 ||
        x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdGlobalActionLockC) != 0) {
        x.ret(1);
        return;
    }
    uint32_t mask = x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdMonsterActionLock) != 0 ? 2u : 0u;
    if (countPlayerCard(x, 0, kCardIdPlayerActionLockA) != 0) mask |= 4u;
    if (countPlayerCard(x, 1, kCardIdPlayerActionLockA) != 0) mask |= 8u;
    x.ret(mask);
}
static SwapReg reg_GetDuelActionLockMask({"libduel_eng.GetDuelActionLockMask", MODULE, offsetOf(0x09F43F00), swap_GetDuelActionLockMask, true});

/* FUN_09f44114(player, cardOwner): checks opponent and conditional card-use restrictions. */
static void swap_CanUseCardUnderOpponentRestriction(SwapCtx &x) {
    const uint32_t player = x.arg(0), cardOwner = x.arg(1);
    if (countPlayerCard(x, 1u - player, kCardIdOpponentRestriction) != 0) { x.ret(0); return; }
    if (x.callLocal(fn::CountActiveFieldCardsWithId, kCardIdConditionalRestriction) != 0 &&
        countPlayerCard(x, cardOwner, kCardIdRestrictionBypass) == 0) {
        x.ret(0);
        return;
    }
    x.ret(1);
}
static SwapReg reg_CanUseCardUnderOpponentRestriction({"libduel_eng.CanUseCardUnderOpponentRestriction", MODULE,
    offsetOf(0x09F44114), swap_CanUseCardUnderOpponentRestriction, true});

}  // namespace
