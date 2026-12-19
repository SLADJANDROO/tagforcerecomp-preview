/* EU steps that validate a packed card reference against its field slot and then queue
 * a command (09EF0A24, 09EE7540). See docs/tf1effects/REFERENCE_COMMAND_STEPS.md.
 *
 * Layout of the code: each step reads like its behaviour; every block that only
 * reproduces scratch registers the original leaves behind is isolated in a function
 * named `leave...Residue` and says which register holds what. */
#include "callback_frame.h"
#include "duel_data.h"
#include "native_call.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t FindSourceKind = offsetOf(0x09F459DC);
constexpr uint32_t QueueCommand36UnlessPredicate = offsetOf(0x09F2CCE4);
constexpr uint32_t ResolveAndValidateFieldOperand = offsetOf(0x09F0E974);
constexpr uint32_t QueueCommand36 = offsetOf(0x09F2CCB4);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterFindSourceKind = 0x09EF0B0C, AfterQueueUnlessPredicate = 0x09EF0B48;
constexpr uint32_t AfterResolveOperand = 0x09EE75D0, AfterQueueCommand = 0x09EE7670;
} // namespace return_site

constexpr uint32_t kFieldSlotsInRecord = 0x30; /* first field slot inside a player record */
constexpr uint32_t kFirstSourceKind = 18, kSourceKindCount = 3; /* kinds 18..20 */
constexpr uint32_t kQueueSourceCode = 7;       /* "source" argument of QueueCommand36UnlessPredicate */
constexpr uint32_t kStepResult = 0;            /* both steps always report 0 */

/** Packed reference as the originals read it. */
struct PackedReference {
    uint16_t cardId;
    uint16_t playerSlotKind; /* bit 0 player, bits 1..5 slot, bits 6..11 kind */
    uint16_t valueAndFlags;  /* bit 2 flag, bits 6..14 nine-bit value */

    uint32_t player() const { return playerSlotKind & 1; }
    uint32_t slot() const { return (playerSlotKind >> 1) & 0x1F; }
    uint32_t kind() const { return (playerSlotKind >> 6) & 0x3F; }
    uint32_t nineBitValue() const { return (valueAndFlags >> 6) & 0x1FF; }
    bool flagSet() const { return (valueAndFlags >> 2) & 1; }
    /** player and slot packed the way the queued command carries them */
    uint32_t playerAndSlot() const { return player() | (slot() << 8); }
};
static_assert(sizeof(PackedReference) == 6);
constexpr uint32_t kReferenceHeaderByte = 2; /* offset of the player/slot byte */

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callNative(SwapCtx &x, uint32_t callee, uint32_t returnSite) {
    next_callbacks::callAt(x, callee, offsetOf(returnSite));
    return x.c->r[2];
}

/** The reference's field slot and the nine-bit value stored in it
 * (`bits 6..13 of the halfword at +2`, doubled, plus `bit 5 of the byte at +1`). */
struct FieldSlotView {
    uint32_t recordProduct; /* player * record stride */
    uint32_t record;        /* address of the player's record */
    uint32_t slotAddress;   /* address of the field slot */
    uint32_t lowBit;
    uint32_t nineBitValue;
};
FieldSlotView viewFieldSlot(SwapCtx &x, const PackedReference &ref) {
    FieldSlotView view{};
    view.recordProduct = ref.player() * kPlayerRecordStride;
    view.record = x.moved(kDuelPlayerRecords, kModuleBase) + view.recordProduct;
    view.slotAddress = view.record + kFieldSlotsInRecord + ref.slot() * kFieldCardSlotStride;
    view.lowBit = (x.at<uint8_t>(view.slotAddress + 1) >> 5) & 1;
    view.nineBitValue = (((x.at<uint16_t>(view.slotAddress + 2) >> 6) & 0xFF) << 1) + view.lowBit;
    return view;
}

/* ---- residue: scratch registers the originals leave behind (kept for parity at call boundaries and exits) ---- */

/** HI/LO keep the product `player * record stride` from locating the record. */
void leaveRecordProductResidue(SwapCtx &x, const FieldSlotView &view) {
    x.c->hi = 0;
    x.c->lo = view.recordProduct;
}
/** After comparing the reference's value with the slot's: r3 = low bit of the slot value, r4 = reference value,
 * r5 = slot address without the +0x30 header, r6 = player, r7 = slot index. */
void leaveSlotComparisonResidueA(SwapCtx &x, const PackedReference &ref, const FieldSlotView &view) {
    leaveRecordProductResidue(x, view);
    x.c->r[3] = view.lowBit;
    x.c->r[4] = ref.nineBitValue();
    x.c->r[5] = view.slotAddress - kFieldSlotsInRecord;
    x.c->r[6] = ref.player();
    x.c->r[7] = ref.slot();
}
/** Same comparison in the other step: r2 = slot value, r3 = low bit, r5 = reference value, r6 = player record,
 * r7 = the player/slot byte, r16 = the reference address. */
void leaveSlotComparisonResidueB(SwapCtx &x, const PackedReference &ref, const FieldSlotView &view,
                                 uint32_t headerByte, uint32_t referenceAddress) {
    leaveRecordProductResidue(x, view);
    x.c->r[2] = view.nineBitValue;
    x.c->r[3] = view.lowBit;
    x.c->r[5] = ref.nineBitValue();
    x.c->r[6] = view.record;
    x.c->r[7] = headerByte;
    x.c->r[16] = referenceAddress;
}

/** Kind 18..20, flag clear, nine-bit value matching the slot: when the target-override player A is not the
 * reference's player and the source lookup for (A player, A zone) finds nothing, queue command 36 for the reference. */
void queueCommandUnlessSourceLinked(SwapCtx &x) {
    CallbackFrame<3, 16, 12> frame(x); /* saves s0..s2 (override zone, override player, reference) and ra */
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t overridePlayer = guestWord(x, kTargetOverridePlayerA);
    const uint32_t overrideZone = guestWord(x, kTargetOverrideZoneA);
    x.c->r[16] = overrideZone;
    x.c->r[17] = overridePlayer;
    x.c->r[18] = referenceAddress;

    x.c->r[3] = ref.flagSet();
    if (ref.flagSet()) { x.ret(kStepResult); return; }

    const FieldSlotView slot = viewFieldSlot(x, ref);
    leaveSlotComparisonResidueA(x, ref, slot);
    if (ref.nineBitValue() != slot.nineBitValue) { x.ret(kStepResult); return; }

    const uint32_t kindOffset = ref.kind() - kFirstSourceKind;
    const bool kindInRange = kindOffset < kSourceKindCount;
    x.c->r[1] = kindInRange;
    x.c->r[2] = kindOffset;
    if (!kindInRange || overridePlayer == ref.player()) { x.ret(kStepResult); return; }

    x.c->r[4] = overridePlayer;
    x.c->r[5] = overrideZone;
    if (callNative(x, fn::FindSourceKind, return_site::AfterFindSourceKind) != 0) { x.ret(kStepResult); return; }

    x.c->r[2] = ref.playerAndSlot();
    x.c->r[3] = ref.player();
    x.c->r[4] = referenceAddress;
    x.c->r[5] = overridePlayer;
    x.c->r[6] = overrideZone;
    x.c->r[7] = ref.playerAndSlot() & 0xFFFF;
    x.c->r[8] = kQueueSourceCode;
    x.c->r[9] = 0;
    callNative(x, fn::QueueCommand36UnlessPredicate, return_site::AfterQueueUnlessPredicate);
    x.ret(kStepResult);
}

/* Card ids that queue with source mode 7; every other id uses 6. */
constexpr uint16_t kModeSevenCardIds[] = {6812, 6219, 6159, 6143, 5794, 4675};
constexpr uint32_t kDefaultMode = 6, kModeSeven = 7, kQueuedFlag = 0x10, kModeMask = 0xF, kByteMask = 0xFF;
constexpr uint32_t kOperandOutputOffset = 28; /* in the 32-byte frame */

uint32_t queueModeFor(uint32_t cardId) {
    for (const uint16_t id : kModeSevenCardIds)
        if (id == cardId) return kModeSeven;
    return kDefaultMode;
}

/** Nine-bit value matching the slot: resolve the reference's field operand and, when that succeeds, queue command 36
 * with the operand's two low bytes, the reference's player/slot and a mode chosen by card id. */
void resolveOperandAndQueueCommand(SwapCtx &x) {
    CallbackFrame<1, 32, 12> frame(x); /* saves s0 (reference) and ra; the operand is written at sp+28 */
    const uint32_t referenceAddress = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(referenceAddress);
    const uint32_t headerByte = x.at<uint8_t>(referenceAddress + kReferenceHeaderByte);

    const FieldSlotView slot = viewFieldSlot(x, ref);
    leaveSlotComparisonResidueB(x, ref, slot, headerByte, referenceAddress);
    if (ref.nineBitValue() != slot.nineBitValue) { x.ret(kStepResult); return; }

    const uint32_t operandAddress = x.c->r[29] + kOperandOutputOffset;
    x.c->r[5] = 0;
    x.c->r[6] = operandAddress;
    if (callNative(x, fn::ResolveAndValidateFieldOperand, return_site::AfterResolveOperand) == 0) {
        x.ret(kStepResult);
        return;
    }
    const uint32_t operand = x.at<uint32_t>(operandAddress);
    x.c->r[2] = ref.playerAndSlot();
    x.c->r[3] = ref.player();
    x.c->r[4] = operand & kByteMask;
    x.c->r[5] = (operand >> 8) & kByteMask;
    x.c->r[6] = ref.playerAndSlot() & 0xFFFF;
    x.c->r[7] = (queueModeFor(ref.cardId) & kModeMask) | kQueuedFlag;
    x.c->r[8] = 0;
    callNative(x, fn::QueueCommand36, return_site::AfterQueueCommand);
    x.ret(kStepResult);
}

// clang-format off
SwapReg rQueueUnlessSourceLinked({"libduel_eng.QueueCommandStep09EF0A24","libduel_eng",offsetOf(0x09EF0A24),queueCommandUnlessSourceLinked});
SwapReg rResolveAndQueue({"libduel_eng.QueueCommandStep09EE7540","libduel_eng",offsetOf(0x09EE7540),resolveOperandAndQueueCommand});
// clang-format on
} // namespace
