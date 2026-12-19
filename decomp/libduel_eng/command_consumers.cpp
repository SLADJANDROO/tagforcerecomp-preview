/* EU deferred command accounting/encoding, shuffle consumer and 6550 queries.
 * See docs/tf1effects/COMMAND_CONSUMERS.md for contracts and limits. */
#include "effect_context.h"

namespace {
using namespace duel_eng;
constexpr const char *MODULE = "libduel_eng";
constexpr uint32_t kProtocolFlags = 0x10C9D0;
constexpr uint32_t kAccountingShift = 15, kAccountingMask = 0x78000;
constexpr uint32_t kAccount = 0xEF910, kSubmitEnvelope = 0xF68AC;
constexpr uint32_t kActivePacket = 0x10D0C0, kActiveFlag = 0x10D8CC, kStage = 0x10D8D0;
constexpr uint32_t kPlayerRecord = 0x10E4EC, kDeckCount = 0x10, kGraveCount = 0x14, kGraveEntries = 0x710;
constexpr uint32_t kSeed = 0x111C58, kHostCall = 0xF7588, kHostBusy = 0xF75D0, kShuffle = 0xDF794;
constexpr uint32_t kOtherActiveCount = 0xE0C90, kActiveCount = 0xE0F04;
constexpr uint32_t kClassify = 0xFC0F0, kAppendCandidate = 0xB88B4;

/* Full command word, not low16 or low5. Unlisted commands are inert. */
bool countedCommand(uint32_t command) {
    switch (command) {
    case 2: case 3: case 7: case 8: case 12: case 13: case 14: case 15:
    case 16: case 17: case 21: case 23: case 24: case 25: case 26:
    case 27: case 28: case 29: case 30: case 31: return true;
    default: return false;
    }
}

void swap_UpdateDeferredCommandAccounting(SwapCtx &x) {
    if (!countedCommand(x.arg(0))) return;
    auto &flags = x.at<uint32_t>(x.addr(kProtocolFlags));
    const uint32_t count = (flags & kAccountingMask) >> kAccountingShift;
    // The four-bit counter wraps in both directions.
    const bool adding = x.arg(1) != 0;
    const uint32_t next = (adding ? count + 1u : count - 1u) & 0xFu;
    flags = (flags & ~kAccountingMask) | (next << kAccountingShift);
    x.c->r[4] = flags; // native incidental a0; r2 remains unchanged
}
SwapReg reg_UpdateDeferredCommandAccounting({"libduel_eng.UpdateDeferredCommandAccounting", MODULE,
    kAccount, swap_UpdateDeferredCommandAccounting});

/* Native local packet capacity is 256 bytes. The caller owns length validity.
 * Positive odd payloads are rounded up to a halfword count without zeroing padding. */
void swap_EncodeDeferredCommand(SwapCtx &x) {
    const uint32_t command = x.arg(0), argument = x.arg(1), source = x.arg(2), length = x.arg(3);
    GuestStack frame(x, 272);
    const uint32_t buffer = frame.addr() + 16;
    uint32_t words = 1;
    x.at<uint16_t>(buffer) = uint16_t(command);
    x.ret(0xFFFFFFFFu);
    if (argument != 0xFFFFFFFFu) {
        x.ret(frame.addr() + 2);
        x.at<uint16_t>(buffer + 2) = uint16_t(argument);
        ++words;
    }
    if (static_cast<int32_t>(length) > 0) {
        x.ret(frame.addr() + 2 * words);
        contextCall(x, context_fn::CopyBytes, buffer + 2 * words, source, length, x.arg(3));
        const uint32_t extraWords = (length + 1u) >> 1;
        x.ret(extraWords);
        words += extraWords;
    }
    contextCall(x, kAccount, uint16_t(command), 1, x.arg(2), x.arg(3));
    x.ret(contextCall(x, kSubmitEnvelope, buffer, 2 * words, x.arg(2), x.arg(3)));
}
SwapReg reg_EncodeDeferredCommand({"libduel_eng.EncodeDeferredCommand", MODULE,
    0xEFA80, swap_EncodeDeferredCommand});

/* Consumer for active command 0x54; outer dispatcher owns phase lifetime. */
void swap_ConsumeDeckShuffleCommand(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t packet = x.addr(kActivePacket);
    const uint32_t player = x.at<uint16_t>(packet) >> 15;
    const uint32_t low = x.at<uint16_t>(packet + 2), high = x.at<uint16_t>(packet + 4);
    auto &stage = x.at<uint32_t>(x.addr(kStage));
    if (stage == 0) {
        if (x.at<uint32_t>(x.addr(kPlayerRecord) + player*kPlayerRecordStride + kDeckCount) < 2) {
            x.at<uint32_t>(x.addr(kActiveFlag)) = 0;
            return;
        }
        contextCall(x, kHostCall, 19, player, 0, 0);
        ++stage;
        return;
    }
    if (stage == 1) {
        if (contextCall(x, kHostBusy, 19, high, low, x.arg(3))) return;
        x.at<uint32_t>(x.addr(kSeed)) = low | (high << 16);
        x.ret((x.addr(kSeed) + 0x8000u) & 0xFFFF0000u);
        contextCall(x, kShuffle, player, x.arg(1), x.arg(2), x.arg(3));
        contextCall(x, kHostCall, 20, player, 13, 0);
        x.at<uint32_t>(x.addr(kActiveFlag)) = 0;
    }
}
SwapReg reg_ConsumeDeckShuffleCommand({"libduel_eng.ConsumeDeckShuffleCommand", MODULE,
    0xD5568, swap_ConsumeDeckShuffleCommand});

/* Specific side-rule gate observed at the 6550 caller, not generic summon legality. */
void swap_Check6550SideRuleGate(SwapCtx &x) {
    const uint32_t owner = x.arg(0), savedSide = x.arg(1);
    GuestStack frame(x, 16);
    x.ret(1); // native v0 computes 1-owner
    if (contextCall(x, kOtherActiveCount, 1u-owner, 5248, 0xFFFFFFFFu, x.arg(3))) {
        x.ret(0);
        return;
    }
    if (!contextCall(x, kActiveCount, 5533, x.arg(1), x.arg(2), x.arg(3))) {
        x.ret(1);
        return;
    }
    x.ret(contextCall(x, kOtherActiveCount, savedSide, 5515, 0xFFFFFFFFu, x.arg(3)) != 0);
}
SwapReg reg_Check6550SideRuleGate({"libduel_eng.Check6550SideRuleGate", MODULE,
    0xD8914, swap_Check6550SideRuleGate});

/* Enumerate the opposite Graveyard in native order. Reload count after calls;
 * append policy, saturation and descriptor writes belong to the native helper. */
void swap_EnumerateOppositeGraveyardFor6550(SwapCtx &x) {
    const uint32_t opposite = 1u - x.arg(0);
    const uint32_t record = x.addr(kPlayerRecord) + (opposite & 1u)*kPlayerRecordStride;
    GuestStack frame(x, 16);
    for (uint32_t index = 0; index < x.at<uint32_t>(record + kGraveCount); ++index) {
        const uint32_t descriptor = x.at<uint16_t>(record + kGraveEntries + 4u*index);
        x.ret(descriptor);
        if (contextCall(x, kClassify, descriptor & 0x1FFFu, x.arg(1), x.arg(2), x.arg(3)) == 22)
            contextCall(x, kAppendCandidate, opposite, 14, index, x.arg(3));
    }
}
SwapReg reg_EnumerateOppositeGraveyardFor6550({"libduel_eng.EnumerateOppositeGraveyardFor6550", MODULE,
    0xB64DC, swap_EnumerateOppositeGraveyardFor6550});
} // namespace
