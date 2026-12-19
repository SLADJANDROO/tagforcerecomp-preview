/* EU steps that validate a packed card reference against its field slot and then queue
 * a command (09EF0A24, 09EE7540). See docs/tf1effects/REFERENCE_COMMAND_STEPS.md.
 *
 * Layout of the code: each step reads like its behaviour; every block that only
 * reproduces scratch registers the original leaves behind is isolated in a function
 * named `leave...Residue` and says which register holds what. */
#include "callback_frame.h"
#include "packed_reference.h"
#include "scratch_residue.h"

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

constexpr uint32_t kFirstSourceKind = 18, kSourceKindCount = 3; /* kinds 18..20 */
constexpr uint32_t kQueueSourceCode = 7;       /* "source" argument of QueueCommand36UnlessPredicate */
constexpr uint32_t kStepResult = 0;            /* both steps always report 0 */

constexpr uint32_t kReferenceHeaderByte = 2; /* offset of the player/slot byte */

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }

// The command uses one byte per coordinate, unlike the packed reference.
// Read the reference again after a callback, which may have changed it.
uint32_t commandCoordinate(const PackedReference &ref) {
    return ref.player() | (ref.slot() << 8);
}

/** After comparing the reference's value with the slot's: r3 = low bit of the slot value, r4 = reference value,
 * r5 = slot address without the +0x30 header, r6 = player, r7 = slot index. */
void leaveSourceComparisonResidue(SwapCtx &x, const PackedReference &ref, const FieldSlotView &view) {
    step::writeRecordProduct(x, ref.player());
    x.c->r[3] = view.lowBit;
    x.c->r[4] = ref.nineBitValue();
    x.c->r[5] = view.slotAddress - kFieldSlotsInRecord;
    x.c->r[6] = ref.player();
    x.c->r[7] = ref.slot();
}
/** Same comparison in the other step: r2 = slot value, r3 = low bit, r5 = reference value, r6 = player record,
 * r7 = the player/slot byte, r16 = the reference address. */
void leaveOperandComparisonResidue(SwapCtx &x, const PackedReference &ref, const FieldSlotView &view,
                                 uint32_t headerByte, uint32_t referenceAddress) {
    step::writeRecordProduct(x, ref.player());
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
    if (ref.flagSet()) {
        x.ret(kStepResult);
        return;
    }

    const FieldSlotView slot = viewFieldSlot(x, ref.player(), ref.slot());
    leaveSourceComparisonResidue(x, ref, slot);
    if (ref.nineBitValue() != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }

    const uint32_t kindOffset = ref.kind() - kFirstSourceKind;
    const bool kindInRange = kindOffset < kSourceKindCount;
    x.c->r[1] = kindInRange;
    x.c->r[2] = kindOffset;
    if (!kindInRange || overridePlayer == ref.player()) {
        x.ret(kStepResult);
        return;
    }

    x.c->r[4] = overridePlayer;
    x.c->r[5] = overrideZone;
    if (step::callWithReturnSite(x, fn::FindSourceKind, return_site::AfterFindSourceKind) != 0) {
        x.ret(kStepResult);
        return;
    }

    const uint32_t coordinate = commandCoordinate(ref);
    leaveResidue(x, {{v0, coordinate}, {v1, ref.player()}, {a0, referenceAddress},
                     {a1, overridePlayer}, {a2, overrideZone}, {a3, coordinate},
                     {t0, kQueueSourceCode}, {t1, 0}});
    step::callWithReturnSite(x, fn::QueueCommand36UnlessPredicate, return_site::AfterQueueUnlessPredicate);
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

    const FieldSlotView slot = viewFieldSlot(x, ref.player(), ref.slot());
    leaveOperandComparisonResidue(x, ref, slot, headerByte, referenceAddress);
    if (ref.nineBitValue() != slot.nineBitValue) {
        x.ret(kStepResult);
        return;
    }

    const uint32_t operandAddress = x.c->r[29] + kOperandOutputOffset;
    x.c->r[5] = 0;
    x.c->r[6] = operandAddress;
    if (step::callWithReturnSite(x, fn::ResolveAndValidateFieldOperand, return_site::AfterResolveOperand) == 0) {
        x.ret(kStepResult);
        return;
    }
    const uint32_t operand = x.at<uint32_t>(operandAddress);
    const uint32_t coordinate = commandCoordinate(ref);
    const uint32_t mode = (queueModeFor(ref.cardId) & kModeMask) | kQueuedFlag;
    leaveResidue(x, {{v0, coordinate}, {v1, ref.player()}, {a0, operand & kByteMask},
                     {a1, (operand >> 8) & kByteMask}, {a2, coordinate}, {a3, mode}, {t0, 0}});
    step::callWithReturnSite(x, fn::QueueCommand36, return_site::AfterQueueCommand);
    x.ret(kStepResult);
}

// clang-format off
SwapReg rQueueUnlessSourceLinked({"libduel_eng.QueueCommandStep09EF0A24","libduel_eng",offsetOf(0x09EF0A24),queueCommandUnlessSourceLinked});
SwapReg rResolveAndQueue({"libduel_eng.QueueCommandStep09EE7540","libduel_eng",offsetOf(0x09EE7540),resolveOperandAndQueueCommand});
// clang-format on
} // namespace
