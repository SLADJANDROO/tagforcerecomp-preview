/* EU small functions over the request record and the duel request-state block.
 * See docs/tf1effects/REQUEST_STATE_LEAVES.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
// Next native step after a request is stored; its purpose is not established.
constexpr uint32_t ContinueRequest = offsetOf(0x09E99344);
constexpr uint32_t CommitRequestState = offsetOf(0x09E91FA0);
constexpr uint32_t UpdateRequestFlags = offsetOf(0x09E9B0B0);
constexpr uint32_t ApplyRequestRange = offsetOf(0x09E8D03C);
} // namespace fn

/** Global request record written by the recorder wrappers (selector requests). */
struct RequestRecord {
    uint32_t argument;    // +0x00, first recorder argument
    uint32_t selector;    // +0x04
    uint32_t unknown08;
    uint16_t halfword0;   // +0x0C
    uint16_t halfword1;   // +0x0E
};
static_assert(sizeof(RequestRecord) == 0x10);
constexpr uint32_t kRequestRecord = 0x09F7D500;

// These names describe reads and writes in this group. The gameplay
// meaning of selector values and the units of the range remain unresolved.
struct RequestState {
    uint32_t thirdCommitArgument;
    uint32_t selector;
    uint32_t reserved08;
    uint32_t pendingFlag;
    uint32_t clearedOnReset;
    uint32_t stateCode;
    uint32_t reserved18;
    uint32_t localPlayerAtReset;
    uint32_t rangeFirstArgument;
    uint32_t rangeBase;
    uint32_t rangeAdjustment;
    uint32_t reserved2C[2];
    uint32_t selectorNineArgument;

    void reset(uint32_t newSelector, uint32_t extraArgument, uint32_t localPlayer) {
        selector = newSelector;
        selectorNineArgument = extraArgument;
        clearedOnReset = 0;
        pendingFlag = 0;
        localPlayerAtReset = localPlayer;
    }

    void armStateThirteen() {
        selector = 0;
        pendingFlag = 1;
        stateCode = 13;
    }

    uint32_t combinedRangeValue() const { return rangeBase + rangeAdjustment; }
};
static_assert(sizeof(RequestState) == 0x38);
static_assert(offsetof(RequestState, selector) == 0x04);
static_assert(offsetof(RequestState, pendingFlag) == 0x0C);
static_assert(offsetof(RequestState, localPlayerAtReset) == 0x1C);
static_assert(offsetof(RequestState, rangeFirstArgument) == 0x20);
static_assert(offsetof(RequestState, selectorNineArgument) == 0x34);
constexpr uint32_t kRequestState = 0x09F7D4BC;

constexpr uint32_t kSelectorNine = 9;
constexpr uint32_t kComparisonSelector = 11;
constexpr uint32_t kComparisonResult = 2048;

namespace site {
constexpr uint32_t CommitA = 0x09E9D038, CommitB = 0x09E9D070;
constexpr uint32_t UpdateFlags = 0x09E9B210, ApplyRange = 0x09E9B4A4;
} // namespace site

RequestRecord &record(SwapCtx &x) { return x.at<RequestRecord>(x.moved(kRequestRecord, kModuleBase)); }
RequestState &state(SwapCtx &x) { return x.at<RequestState>(x.moved(kRequestState, kModuleBase)); }
uint32_t upper(SwapCtx &x, uint32_t address) { return next_callbacks::upperAddress(x, offsetOf(address)); }

/** Stores the four recorder arguments and continues with the next native step;
 * its result and registers are the function's own. */
void storeRequestRecord(SwapCtx &x) {
    RequestRecord &r = record(x);
    x.c->r[2] = upper(x, kRequestRecord);
    r.argument = x.arg(0);
    r.selector = x.arg(1);
    r.halfword0 = static_cast<uint16_t>(x.arg(2));
    r.halfword1 = static_cast<uint16_t>(x.arg(3));
    x.ret(next_callbacks::call(x, fn::ContinueRequest));
}

// Both reset entries snapshot the local player. Only the dedicated selector 9 entry keeps
// the incoming argument in the extra field at +0x34.
void resetRequest(SwapCtx &x, uint32_t selector, uint32_t extraArgument) {
    const uint32_t localPlayer = x.at<uint32_t>(x.moved(kLocalPlayer, kModuleBase));
    state(x).reset(selector, extraArgument, localPlayer);
    x.c->r[3] = upper(x, kRequestState);
    x.c->r[4] = localPlayer;
}

void resetWithArgument(SwapCtx &x) {
    resetRequest(x, x.arg(0), 0);
}

void resetWithSelectorNine(SwapCtx &x) {
    x.c->r[5] = kSelectorNine;
    resetRequest(x, kSelectorNine, x.arg(0));
}

void armStateThirteen(SwapCtx &x) {
    auto &request = state(x);
    if (request.selector == 0) {
        x.c->r[3] = 0;
        return;
    }
    request.armStateThirteen();
    x.c->r[4] = request.stateCode;
    x.c->r[3] = upper(x, kRequestState);
}

// Both callers store the same fields and report success regardless of the
// native result. The callee observes a different return address for each.
void commitRequestState(SwapCtx &x, uint32_t returnSite) {
    CallbackFrame<0> frame(x);
    auto &request = state(x);
    request.rangeFirstArgument = x.arg(0);
    request.thirdCommitArgument = x.arg(2);

    x.c->r[2] = upper(x, kRequestState);
    x.c->r[4] = 1;
    x.c->r[5] = 1;
    x.c->r[6] = 0;
    step::callWithReturnSite(x, fn::CommitRequestState, returnSite);
    x.ret(1);
}

void commitRequestStateA(SwapCtx &x) { commitRequestState(x, site::CommitA); }
void commitRequestStateB(SwapCtx &x) { commitRequestState(x, site::CommitB); }

/** Runs the shared flag update and returns zero. */
void updateFlagsReturnZero(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    step::callWithReturnSite(x, fn::UpdateRequestFlags, site::UpdateFlags);
    x.ret(0);
}

// The callback must see the pending flag before we clear it. Its return
// value survives the cleanup, including when the range sum wraps around.
void applyRequestRange(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    auto &request = state(x);
    x.c->r[2] = upper(x, kRequestState);
    x.c->r[3] = request.rangeAdjustment;
    x.c->r[4] = request.rangeFirstArgument;
    x.c->r[5] = request.combinedRangeValue();
    step::callWithReturnSite(x, fn::ApplyRequestRange, site::ApplyRange);

    x.c->r[3] = upper(x, kRequestState);
    request.pendingFlag = 0;
}

/** Returns 2048 when argument 0 differs from the record's first word and
 * argument 1 is 11, else 0. */
void recordMismatchAtEleven(SwapCtx &x) {
    const uint32_t first = record(x).argument;
    x.c->r[2] = first;
    x.ret(x.arg(0) != first && x.arg(1) == kComparisonSelector ? kComparisonResult : 0);
}

/** Returns 2048 when argument 0 equals bit 0 of byte 2 of the context object
 * behind the optional pointer, and argument 1 is 11; otherwise 0. */
void contextOwnerMatchAtEleven(SwapCtx &x) {
    const uint32_t object = x.at<uint32_t>(x.moved(kDuel47DCValuePointer, kModuleBase));
    const uint32_t owner = x.at<uint8_t>(object + 2) & 1;
    x.c->r[2] = owner;
    x.ret(x.arg(0) == owner && x.arg(1) == kComparisonSelector ? kComparisonResult : 0);
}

// clang-format off
SwapReg rStore({"libduel_eng.StoreRequestRecord","libduel_eng",offsetOf(0x09E99404),storeRequestRecord});
SwapReg rResetA({"libduel_eng.ResetRequestStateWithArgument","libduel_eng",offsetOf(0x09E9C6C8),resetWithArgument});
SwapReg rResetB({"libduel_eng.ResetRequestStateForSelectorNine","libduel_eng",offsetOf(0x09E9C734),resetWithSelectorNine});
SwapReg rArm({"libduel_eng.ArmRequestStateThirteen","libduel_eng",offsetOf(0x09E9CDC0),armStateThirteen});
SwapReg rCommitA({"libduel_eng.CommitRequestStateA","libduel_eng",offsetOf(0x09E9D010),commitRequestStateA});
SwapReg rCommitB({"libduel_eng.CommitRequestStateB","libduel_eng",offsetOf(0x09E9D048),commitRequestStateB});
SwapReg rFlags({"libduel_eng.UpdateRequestFlagsReturnZero","libduel_eng",offsetOf(0x09E9B200),updateFlagsReturnZero});
SwapReg rRange({"libduel_eng.ApplyRequestRange","libduel_eng",offsetOf(0x09E9B47C),applyRequestRange});
SwapReg rMismatch({"libduel_eng.RecordMismatchAtEleven","libduel_eng",offsetOf(0x09E9A2A4),recordMismatchAtEleven});
SwapReg rOwner({"libduel_eng.ContextOwnerMatchAtEleven","libduel_eng",offsetOf(0x09EE7D08),contextOwnerMatchAtEleven});
// clang-format on
} // namespace
