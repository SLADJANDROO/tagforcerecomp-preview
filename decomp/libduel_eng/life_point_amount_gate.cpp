/* EU gate comparing an amount reported by a native query with the life points of both
 * players (09E77954). See docs/tf1effects/LIFE_POINT_AMOUNT_GATE.md.
 */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t QueryAmountForPlayer = offsetOf(0x09E71684);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterFirstQuery = 0x09E77980, AfterSecondQuery = 0x09E77A2C;
} // namespace return_site

constexpr uint32_t kHeaderByteOffset = 2; /* byte of the reference holding the player in bit 0 */
constexpr uint32_t kQueryFlag = 1;        /* last argument of the amount query */
constexpr int32_t kSmallAmountLimit = 1500;
constexpr uint32_t kQueryAmountOffset = 28, kQueryOtherOffset = 24; /* output words in the 32-byte frame */

uint32_t playerOf(uint32_t headerByte) { return headerByte & 1; }
uint32_t otherPlayer(uint32_t player) { return 1u - player; }

/** Life points are the first word of a player's record. */
int32_t lifePoints(SwapCtx &x, uint32_t player) {
    return static_cast<int32_t>(x.at<uint32_t>(step::playerRecordAddress(x, player)));
}

uint32_t recordsBase(SwapCtx &x) { return x.moved(kDuelPlayerRecords, kModuleBase); }

/** Runs the native amount query for `player`; the amount comes back in the frame and is negative when there is none. */
int32_t queryAmount(SwapCtx &x, uint32_t player, uint32_t returnSite) {
    const uint32_t amountAddress = x.c->r[29] + kQueryAmountOffset;
    leaveResidue(x, {{a0, player}, {a1, amountAddress}, {a2, x.c->r[29] + kQueryOtherOffset}, {a3, kQueryFlag}});
    next_callbacks::callAt(x, fn::QueryAmountForPlayer, offsetOf(returnSite));
    return static_cast<int32_t>(x.at<uint32_t>(amountAddress));
}

// This check runs only for nonnegative amounts. Keep the two record
// reads in order because the fallback query observes the last product.
bool opposingAmountPasses(SwapCtx &x, int32_t amount, uint32_t player, uint32_t opponent) {
    const int32_t ownLife = lifePoints(x, player);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{at, amount < ownLife}, {v1, player}});
    if (amount >= ownLife)
        return false;

    const int32_t opponentLife = lifePoints(x, opponent);
    step::writeRecordProduct(x, opponent);
    if (amount >= opponentLife) {
        x.c->r[v1] = 0;
    } else {
        // Below lethal, the amount must reach 1500 and leave the
        // opponent strictly below the player's current life points.
        if (amount < kSmallAmountLimit) {
            x.c->r[v1] = 1;
            return false;
        }
        const int32_t remaining = opponentLife - amount;
        leaveResidue(x, {{at, remaining < ownLife}, {v1, static_cast<uint32_t>(remaining)}});
        if (remaining >= ownLife)
            return false;
    }

    leaveResidue(x, {{a0, static_cast<uint32_t>(opponentLife)},
                     {a1, static_cast<uint32_t>(ownLife)}, {a2, kPlayerRecordStride}});
    return true;
}

/** 1 when the opposing side's amount passes opposingAmountPasses(); otherwise 1 when the player's own amount is below
 * the player's life points and reaches the opponent's; otherwise 0. */
void lifePointAmountGate(SwapCtx &x) {
    CallbackFrame<1, 32, 12> frame(x); /* saves s0 (the reference) and ra */
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t headerByte = x.at<uint8_t>(referenceAddress + kHeaderByteOffset);
    x.c->r[16] = referenceAddress;
    const uint32_t player = playerOf(headerByte), opponent = otherPlayer(player);

    leaveResidue(x, {{v0, player}});
    const int32_t opposingAmount = queryAmount(x, opponent, return_site::AfterFirstQuery);
    leaveResidue(x, {{a3, static_cast<uint32_t>(opposingAmount)}, {at, opposingAmount < 0}, {v0, headerByte}});
    if (opposingAmount >= 0 && opposingAmountPasses(x, opposingAmount, player, opponent)) {
        x.ret(1);
        return;
    }

    // The fallback has no 1500 exception. Read life points again because
    // this second query can change either record.
    const int32_t ownAmount = queryAmount(x, player, return_site::AfterSecondQuery);
    leaveResidue(x, {{a2, static_cast<uint32_t>(ownAmount)}, {at, ownAmount < 0}});
    if (ownAmount < 0) {
        x.ret(0);
        return;
    }
    const int32_t ownLife = lifePoints(x, player);
    step::writeRecordProduct(x, player);
    leaveResidue(x, {{a0, recordsBase(x)}, {a1, kPlayerRecordStride}, {v1, player}, {at, ownAmount < ownLife}});
    if (ownAmount >= ownLife) {
        x.ret(0);
        return;
    }
    const bool belowOpponentLife = ownAmount < lifePoints(x, opponent);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{v1, belowOpponentLife}});
    x.ret(belowOpponentLife ? 0 : 1);
}

// clang-format off
SwapReg rLifePointAmountGate({"libduel_eng.LifePointAmountGate09E77954","libduel_eng",offsetOf(0x09E77954),lifePointAmountGate});
// clang-format on
} // namespace
