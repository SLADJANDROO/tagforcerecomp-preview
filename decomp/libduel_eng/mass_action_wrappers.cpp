/* EU wrappers around the shared mass-action routine (upstream inventory label
 * "Mass action"). See docs/tf1effects/MASS_ACTION_WRAPPERS.md. */
#include "callback_frame.h"
#include "duel_data.h"
#include "effect_context.h"
#include "duel_step_access.h"

namespace {
using namespace duel_eng;
namespace fn {
// (context, slot mask, destination, flags) -> mask of the slots that were
// accepted. Slot bit n is (side << 4) + slot; the full routine is not part of
// this file.
constexpr uint32_t ApplyMassAction = offsetOf(0x09F35580);
// Existing wrapper (RequestDestructionMask): graveyard destination with mode 2.
constexpr uint32_t MassActionToGraveyardModeTwo = offsetOf(0x09F358C0);
} // namespace fn

// Instruction after the mass-action call in each non-tail wrapper (EU
// addresses; offsetOf() relocates them for every module copy).
namespace site {
constexpr uint32_t GraveyardAcceptsSlot = 0x09F361B8;
constexpr uint32_t WithoutFirstHalfword = 0x09F36268;
constexpr uint32_t SlotWithoutFirstHalfword = 0x09F36210;
constexpr uint32_t DestinationAcceptsSlot = 0x09F362B8;
constexpr uint32_t BoundedSlot = 0x09F35AE4;
constexpr uint32_t ReleaseMaskedCards = 0x09F36048;
constexpr uint32_t GraveyardModeTwoProbe = 0x09F35994;
constexpr uint32_t ModeTwoContext = 0x09F35920;
constexpr uint32_t BanishedContextProbe = 0x09F35B60;
constexpr uint32_t HandContextProbe = 0x09F35DE4;
constexpr uint32_t DeckTopContextProbe = 0x09F35F08;
constexpr uint32_t GraveyardContextProbe = 0x09F36134;
constexpr uint32_t DeckTopSlotFlagProbe = 0x09F35F8C;
} // namespace site

// Destination codes shared with the field-action entry points (historical
// plugin notes: hand, deck top, graveyard and banished zones).
enum Destination : uint32_t {
    DestinationHand = 0x0B,
    DestinationDeckTop = 0x0D,
    DestinationGraveyard = 0x0E,
    DestinationBanished = 0x0F,
};
constexpr uint32_t kNoFlags = 0;
constexpr uint32_t kReleaseFlags = 0x1000; // historical notes: release at resolution
constexpr uint32_t kBoundedProbeMode = 10;
constexpr uint32_t kGraveyardModeTwo = 2;
constexpr uint32_t kSlotFlagBit = 13; // bit of FieldCardSlot::cardIdAndFlags tested by one probe
constexpr uint32_t kSideComparisonFlag = 0x40000;
constexpr uint32_t kSlotsPerSideShift = 4;
constexpr uint32_t kBoundedSlotLimit = 11; // exclusive, signed comparison

/** Context block built on the stack by the release wrapper. Only the first
 * three bytes are known to be consumed by the mass-action routine. */
struct TemporaryContext {
    uint16_t firstHalfword;
    uint8_t flagBit; // bit 0 is set from the low bit of the wrapper argument
    uint8_t unknown03;
    uint8_t unknown04[20];
};
static_assert(sizeof(TemporaryContext) == 24);
constexpr uint32_t kTemporaryContextFrame = 48;
constexpr uint32_t kTemporaryContextOffset = 24;
constexpr uint32_t kSavedReturnOffset = 12;
constexpr uint32_t kSavedS0Offset = 8;

uint32_t slotIndex(uint32_t side, uint32_t slot) { return slot + (side << kSlotsPerSideShift); }
uint32_t slotBit(uint32_t index) { return 1u << (index & 31); }

// A side occupies 16 bits. The CPU masks the shift count to five bits,
// but the callee still sees the unmasked index in r3.
uint32_t prepareSlotProbe(SwapCtx &x) {
    const uint32_t index = slotIndex(x.arg(1), x.arg(2));
    const uint32_t mask = slotBit(index);
    x.c->r[2] = 1;
    x.c->r[3] = index;
    x.c->r[16] = mask;
    return mask;
}

/** Tail call: the routine's result and registers are the wrapper's own. */
void tailMassAction(SwapCtx &x, uint32_t destination, uint32_t flags) {
    x.ret(contextCall(x, fn::ApplyMassAction, x.arg(0), x.arg(1), destination, flags));
}

void massActionToHand(SwapCtx &x) { tailMassAction(x, DestinationHand, kNoFlags); }
void massActionToDeckTop(SwapCtx &x) { tailMassAction(x, DestinationDeckTop, kNoFlags); }
void massActionToGraveyard(SwapCtx &x) { tailMassAction(x, DestinationGraveyard, kNoFlags); }
/** Argument 2 is forwarded as the flags word. */
void massActionToBanished(SwapCtx &x) { tailMassAction(x, DestinationBanished, x.arg(2)); }

/** Non-tail call with the original's return site (module-relative), so the link
 * register and residual arguments match at the native boundary. Arguments 4..7
 * stay live as received. */
uint32_t callMassAction(SwapCtx &x, uint32_t context, uint32_t mask, uint32_t destination,
                        uint32_t flags, uint32_t returnSite) {
    x.c->r[4] = context;
    x.c->r[5] = mask;
    x.c->r[6] = destination;
    x.c->r[7] = flags;
    return step::callWithReturnSite(x, fn::ApplyMassAction, returnSite);
}
/** Runs the routine for one slot bit and reports whether that bit was accepted. */
bool acceptsSlot(SwapCtx &x, uint32_t bit, uint32_t destination, uint32_t flags,
                 uint32_t returnSite) {
    return (bit & callMassAction(x, x.arg(0), bit, destination, flags, returnSite)) != 0;
}

/** (context, side, slot, flags): is the slot accepted for the graveyard? The
 * flags word is argument 3 unchanged. */
void graveyardAcceptsSlot(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t bit = prepareSlotProbe(x);
    x.ret(acceptsSlot(x, bit, DestinationGraveyard, x.arg(3), site::GraveyardAcceptsSlot));
}

/** Runs the routine for one slot bit on a context whose first halfword is
 * cleared for the duration of the call and restored afterwards. */
template <typename Probe> auto withClearedFirstHalfword(SwapCtx &x, uint32_t context, Probe call) {
    const uint16_t saved = x.at<uint16_t>(context);
    x.at<uint16_t>(context) = 0;
    const auto result = call();
    x.at<uint16_t>(context) = saved;
    return result;
}

/** (context, mask): the whole-mask routine for the graveyard with the context's
 * first halfword cleared. */
void massActionToGraveyardWithoutFirstHalfword(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    const uint32_t context = x.arg(0);
    x.c->r[16] = x.at<uint16_t>(context);
    x.c->r[17] = context;
    x.ret(withClearedFirstHalfword(x, context, [&] {
        return callMassAction(x, context, x.arg(1), DestinationGraveyard, kNoFlags, site::WithoutFirstHalfword);
    }));
}

/** (context, side, slot): single-slot form of the previous wrapper. */
void graveyardAcceptsSlotWithoutFirstHalfword(SwapCtx &x) {
    CallbackFrame<3> frame(x);
    const uint32_t context = x.arg(0);
    const uint32_t index = slotIndex(x.arg(1), x.arg(2)), bit = slotBit(index);
    x.c->r[2] = 1;
    x.c->r[3] = index;
    x.c->r[16] = x.at<uint16_t>(context);
    x.c->r[17] = bit;
    x.c->r[18] = context;
    x.ret(withClearedFirstHalfword(x, context, [&] {
        return acceptsSlot(x, bit, DestinationGraveyard, kNoFlags, site::SlotWithoutFirstHalfword);
    }));
}

/** (context, side, slot, otherSide, destination): the destination comes from
 * argument 4 and a mismatch between side and argument 3 adds a flag. */
void destinationAcceptsSlot(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t side = x.arg(1);
    const uint32_t bit = prepareSlotProbe(x);
    const uint32_t flags = side == x.arg(3) ? kNoFlags : kSideComparisonFlag;
    x.ret(acceptsSlot(x, bit, x.arg(4), flags, site::DestinationAcceptsSlot));
}

/** (context, side, slot): slots from 11 upwards (signed) are rejected without
 * calling the routine. */
void graveyardAcceptsBoundedSlot(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const bool inRange = static_cast<int32_t>(x.arg(2)) < static_cast<int32_t>(kBoundedSlotLimit);
    x.c->r[1] = inRange;
    const uint32_t bit = prepareSlotProbe(x);
    if (!inRange) {
        x.ret(0);
        return;
    }
    x.ret(acceptsSlot(x, bit, DestinationGraveyard, kBoundedProbeMode, site::BoundedSlot));
}

/** Stack frame of the context-building wrappers: 48 bytes with the return
 * address at +12, optionally s0 at +8 and a 24-byte context at +24. */
class ContextFrame {
public:
    ContextFrame(SwapCtx &x, bool saveS0) : x_(x), frame_(x, kTemporaryContextFrame), saveS0_(saveS0) {
        x.at<uint32_t>(frame_.addr() + kSavedReturnOffset) = x.c->r[31];
        if (saveS0)
            x.at<uint32_t>(frame_.addr() + kSavedS0Offset) = x.c->r[16];
    }
    ~ContextFrame() {
        x_.c->r[31] = x_.at<uint32_t>(frame_.addr() + kSavedReturnOffset);
        if (saveS0_)
            x_.c->r[16] = x_.at<uint32_t>(frame_.addr() + kSavedS0Offset);
    }
    ContextFrame(const ContextFrame &) = delete;
    ContextFrame &operator=(const ContextFrame &) = delete;
    uint32_t context() const { return frame_.addr() + kTemporaryContextOffset; }
    /** Zeroes the context and sets its flag bit, leaving the scratch the
     * originals leave in r2/r3. */
    TemporaryContext &build(uint32_t flag) {
        auto &block = x_.at<TemporaryContext>(context());
        block = TemporaryContext{};
        block.flagBit = static_cast<uint8_t>(flag & 1);
        x_.c->r[2] = flag & 1;
        x_.c->r[3] = flag & 1;
        return block;
    }
private:
    SwapCtx &x_;
    GuestStack frame_;
    bool saveS0_;
};

// Release uses the same zeroed context as mode two, with no first halfword.
void releaseMaskedCards(SwapCtx &x) {
    ContextFrame frame(x, false);
    frame.build(x.arg(0));
    const uint32_t mask = x.arg(1);
    x.ret(callMassAction(x, frame.context(), mask, DestinationGraveyard, kReleaseFlags, site::ReleaseMaskedCards));
}

// The mode-two entry inherits arguments 2 and 3. Only replace the mask.
void graveyardModeTwoAcceptsSlot(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t mask = prepareSlotProbe(x);
    x.c->r[5] = mask;
    const uint32_t accepted = step::callWithReturnSite(x, fn::MassActionToGraveyardModeTwo, site::GraveyardModeTwoProbe);
    x.ret((accepted & mask) != 0);
}

/** (flag, halfword, mask): graveyard with mode 2 through a zeroed context whose
 * first halfword is argument 1 and whose flag bit is argument 0's low bit. */
void graveyardModeTwoWithContext(SwapCtx &x) {
    ContextFrame frame(x, false);
    const uint32_t flag = x.arg(0), mask = x.arg(2);
    auto &block = frame.build(flag);
    block.firstHalfword = static_cast<uint16_t>(x.arg(1));
    x.ret(callMassAction(x, frame.context(), mask, DestinationGraveyard, kGraveyardModeTwo, site::ModeTwoContext));
}

/** (side, slot, flags): banished probe through a context whose flag bit is the
 * low bit of the side. */
void banishedAcceptsSlotWithContext(SwapCtx &x) {
    ContextFrame frame(x, true);
    const uint32_t index = slotIndex(x.arg(0), x.arg(1)), bit = slotBit(index);
    x.c->r[16] = bit;
    frame.build(x.arg(0));
    x.ret((bit & callMassAction(x, frame.context(), bit, DestinationBanished, x.arg(2), site::BanishedContextProbe)) != 0);
}

/** (side, slot, otherSide, halfword): probe of a destination through a context
 * with first halfword argument 3 and flag bit (side ^ otherSide) & 1. */
void destinationAcceptsSlotWithContext(SwapCtx &x, uint32_t destination, uint32_t returnSite) {
    ContextFrame frame(x, true);
    const uint32_t side = x.arg(0);
    const uint32_t index = slotIndex(side, x.arg(1)), bit = slotBit(index);
    x.c->r[16] = bit;
    auto &block = frame.build(side ^ x.arg(2));
    block.firstHalfword = static_cast<uint16_t>(x.arg(3));
    x.ret((bit & callMassAction(x, frame.context(), bit, destination, kNoFlags, returnSite)) != 0);
}
void handAcceptsSlotWithContext(SwapCtx &x) {
    destinationAcceptsSlotWithContext(x, DestinationHand, site::HandContextProbe);
}
void deckTopAcceptsSlotWithContext(SwapCtx &x) {
    destinationAcceptsSlotWithContext(x, DestinationDeckTop, site::DeckTopContextProbe);
}
void graveyardAcceptsSlotWithContext(SwapCtx &x) {
    destinationAcceptsSlotWithContext(x, DestinationGraveyard, site::GraveyardContextProbe);
}

/** (context, side, slot): deck-top probe whose flags word is 0x40000 when bit 13
 * of the slot's first halfword equals argument 1 (the full register). */
void deckTopAcceptsSlotMatchingFlag(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t side = x.arg(1);
    const uint32_t index = slotIndex(side, x.arg(2)), bit = slotBit(index);
    const uint32_t offset = (side & 1) * kPlayerRecordStride;
    const uint32_t slotAddress = x.moved(kFieldCardSlots, kModuleBase) + offset + x.arg(2) * kFieldCardSlotStride;
    const uint32_t flag = (x.at<FieldCardSlot>(slotAddress).cardIdAndFlags >> kSlotFlagBit) & 1;
    x.c->r[16] = bit;
    const uint32_t flags = flag == side ? kSideComparisonFlag : kNoFlags;
    x.c->r[3] = x.moved(kDuelPlayerRecords, kModuleBase) + offset;
    x.c->hi = 0;
    x.c->lo = offset;
    x.c->r[2] = flag;
    x.ret(acceptsSlot(x, bit, DestinationDeckTop, flags, site::DeckTopSlotFlagProbe));
}

// clang-format off
SwapReg rBanished({"libduel_eng.MassActionToBanished","libduel_eng",offsetOf(0x09F35D28),massActionToBanished});
SwapReg rHand({"libduel_eng.MassActionToHand","libduel_eng",offsetOf(0x09F35DFC),massActionToHand});
SwapReg rDeckTop({"libduel_eng.MassActionToDeckTop","libduel_eng",offsetOf(0x09F35E90),massActionToDeckTop});
SwapReg rGraveyard({"libduel_eng.MassActionToGraveyard","libduel_eng",offsetOf(0x09F36234),massActionToGraveyard});
SwapReg rGraveyardSlot({"libduel_eng.GraveyardAcceptsSlot","libduel_eng",offsetOf(0x09F36190),graveyardAcceptsSlot});
SwapReg rGraveyardNoHalf({"libduel_eng.MassActionToGraveyardWithoutFirstHalfword","libduel_eng",offsetOf(0x09F36240),massActionToGraveyardWithoutFirstHalfword});
SwapReg rGraveyardSlotNoHalf({"libduel_eng.GraveyardAcceptsSlotWithoutFirstHalfword","libduel_eng",offsetOf(0x09F361D0),graveyardAcceptsSlotWithoutFirstHalfword});
SwapReg rDestinationSlot({"libduel_eng.DestinationAcceptsSlot","libduel_eng",offsetOf(0x09F36280),destinationAcceptsSlot});
SwapReg rBoundedSlot({"libduel_eng.GraveyardAcceptsBoundedSlot","libduel_eng",offsetOf(0x09F35AA8),graveyardAcceptsBoundedSlot});
SwapReg rRelease({"libduel_eng.ReleaseMaskedCards","libduel_eng",offsetOf(0x09F35FFC),releaseMaskedCards});
SwapReg rModeTwoSlot({"libduel_eng.GraveyardModeTwoAcceptsSlot","libduel_eng",offsetOf(0x09F35970),graveyardModeTwoAcceptsSlot});
SwapReg rModeTwoContext({"libduel_eng.GraveyardModeTwoWithContext","libduel_eng",offsetOf(0x09F358CC),graveyardModeTwoWithContext});
SwapReg rBanishedContext({"libduel_eng.BanishedAcceptsSlotWithContext","libduel_eng",offsetOf(0x09F35AFC),banishedAcceptsSlotWithContext});
SwapReg rHandContext({"libduel_eng.HandAcceptsSlotWithContext","libduel_eng",offsetOf(0x09F35D78),handAcceptsSlotWithContext});
SwapReg rDeckTopContext({"libduel_eng.DeckTopAcceptsSlotWithContext","libduel_eng",offsetOf(0x09F35E9C),deckTopAcceptsSlotWithContext});
SwapReg rGraveyardContext({"libduel_eng.GraveyardAcceptsSlotWithContext","libduel_eng",offsetOf(0x09F360C8),graveyardAcceptsSlotWithContext});
SwapReg rDeckTopFlag({"libduel_eng.DeckTopAcceptsSlotMatchingFlag","libduel_eng",offsetOf(0x09F35F20),deckTopAcceptsSlotMatchingFlag});
// clang-format on
} // namespace
