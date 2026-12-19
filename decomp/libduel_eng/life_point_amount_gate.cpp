/* EU gate comparing an amount reported by a native query with the life points of both
 * players (09E77954). See docs/tf1effects/LIFE_POINT_AMOUNT_GATE.md.
 *
 * The behaviour is in lifePointAmountGate(); functions named `leave...Residue` only
 * reproduce scratch registers the original leaves behind and say which register holds what. */
#include "callback_frame.h"
#include "duel_data.h"
#include "native_call.h"
#include <initializer_list>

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
uint32_t otherPlayer(uint32_t player) { return (kQueryFlag - player) & 1; }

/** Life points are the first word of a player's record. */
int32_t lifePoints(SwapCtx &x, uint32_t player) {
    return static_cast<int32_t>(x.at<uint32_t>(x.moved(kDuelPlayerRecords, kModuleBase) + player * kPlayerRecordStride));
}

/** MIPS register numbers the residue helpers refer to. */
enum Reg : uint32_t { at = 1, v0 = 2, v1 = 3, a0 = 4, a1 = 5, a2 = 6, a3 = 7 };
struct RegisterValue {
    Reg reg;
    uint32_t value;
};
/** Writes scratch registers the original leaves behind (kept for register-exact parity). */
void leaveResidue(SwapCtx &x, std::initializer_list<RegisterValue> values) {
    for (const RegisterValue &entry : values) x.c->r[entry.reg] = entry.value;
}
/** HI/LO keep the product `player * record stride` from locating a record. */
void leaveRecordProductResidue(SwapCtx &x, uint32_t player) {
    x.c->hi = 0;
    x.c->lo = player * kPlayerRecordStride;
}
uint32_t recordsBase(SwapCtx &x) { return x.moved(kDuelPlayerRecords, kModuleBase); }

/** Runs the native amount query for `player`; the amount comes back in the frame and is negative when there is none. */
int32_t queryAmount(SwapCtx &x, uint32_t player, uint32_t returnSite) {
    const uint32_t amountAddress = x.c->r[29] + kQueryAmountOffset;
    leaveResidue(x, {{a0, player}, {a1, amountAddress}, {a2, x.c->r[29] + kQueryOtherOffset}, {a3, kQueryFlag}});
    next_callbacks::callAt(x, fn::QueryAmountForPlayer, offsetOf(returnSite));
    return static_cast<int32_t>(x.at<uint32_t>(amountAddress));
}

/** What the first check concluded and the scratch values (`at`, `v1`) it leaves in registers. */
struct OpposingAmountJudgement {
    bool succeeds;        /* the gate returns 1 without asking the second query */
    bool comparedOpponent; /* the opponent's record was read, so HI/LO hold the opponent's product */
    uint32_t atValue;
    uint32_t v1Value;
    int32_t ownLife, opponentLife, remaining;
};

/** The opposing side's amount must be below the player's life points, and then either reach the opponent's life
 * points, or (below them) be at least 1500 with `opponent life - amount` below the player's life points. */
OpposingAmountJudgement judgeOpposingAmount(SwapCtx &x, int32_t amount, uint32_t player, uint32_t opponent) {
    OpposingAmountJudgement j{};
    j.ownLife = lifePoints(x, player);
    j.atValue = amount < j.ownLife;
    j.v1Value = player;
    if (!j.atValue) return j;
    j.opponentLife = lifePoints(x, opponent);
    j.comparedOpponent = true;
    const bool belowOpponentLife = amount < j.opponentLife;
    j.v1Value = belowOpponentLife;
    if (!belowOpponentLife) { j.succeeds = true; return j; }
    const bool belowSmallLimit = amount < kSmallAmountLimit;
    j.v1Value = belowSmallLimit;
    if (belowSmallLimit) return j;
    j.remaining = j.opponentLife - amount;
    j.v1Value = static_cast<uint32_t>(j.remaining);
    j.atValue = j.remaining < j.ownLife;
    j.succeeds = j.atValue;
    return j;
}

/** 1 when the opposing side's amount passes judgeOpposingAmount(); otherwise 1 when the player's own amount is below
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
    if (opposingAmount >= 0) {
        const OpposingAmountJudgement judgement = judgeOpposingAmount(x, opposingAmount, player, opponent);
        leaveRecordProductResidue(x, judgement.comparedOpponent ? opponent : player);
        leaveResidue(x, {{at, judgement.atValue}, {v1, judgement.v1Value}});
        if (judgement.succeeds) {
            leaveResidue(x, {{v0, 1}, {a0, static_cast<uint32_t>(judgement.opponentLife)},
                             {a1, static_cast<uint32_t>(judgement.ownLife)}, {a2, kPlayerRecordStride}});
            x.ret(1);
            return;
        }
    }

    const int32_t ownAmount = queryAmount(x, player, return_site::AfterSecondQuery);
    leaveResidue(x, {{a2, static_cast<uint32_t>(ownAmount)}, {at, ownAmount < 0}});
    if (ownAmount < 0) { x.ret(0); return; }
    const int32_t ownLife = lifePoints(x, player);
    leaveRecordProductResidue(x, player);
    leaveResidue(x, {{a0, recordsBase(x)}, {a1, kPlayerRecordStride}, {v1, player}, {at, ownAmount < ownLife}});
    if (ownAmount >= ownLife) { x.ret(0); return; }
    const bool belowOpponentLife = ownAmount < lifePoints(x, opponent);
    leaveRecordProductResidue(x, opponent);
    leaveResidue(x, {{v1, belowOpponentLife}});
    x.ret(belowOpponentLife ? 0 : 1);
}

// clang-format off
SwapReg rLifePointAmountGate({"libduel_eng.LifePointAmountGate09E77954","libduel_eng",offsetOf(0x09E77954),lifePointAmountGate});
// clang-format on
} // namespace
