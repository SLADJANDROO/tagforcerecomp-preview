/* Ten small EU duel routines built around one or two native calls: two argument forwarders, a lookup-then-forward,
 * a table loop that stops at the first accepted entry, a copy-and-notify, a flush of two records, two effect-list
 * pruners, a loop that fills a result table, and one leaf classifier of a packed reference.
 * See docs/tf1effects/SMALL_CALL_FORWARDERS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "native_call.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t StepFirst = offsetOf(0x09E6EB94), StepSecond = offsetOf(0x09E6EC80);
constexpr uint32_t LookupByKey = offsetOf(0x09EB4574), ForwardWithValue = offsetOf(0x09EB4870);
constexpr uint32_t TestPrimary = offsetOf(0x09F55A98), TestSecondary = offsetOf(0x09F4D840);
constexpr uint32_t PublishState = offsetOf(0x09E99344), CopyBytes = offsetOf(0x09F62E50);
constexpr uint32_t WriteSlotStateBit = offsetOf(0x09F43844), NotifyKind = offsetOf(0x09F62D88);
constexpr uint32_t RemoveEntry = offsetOf(0x09F442E0);
constexpr uint32_t AcceptsEntry = offsetOf(0x09E87760), ResolveIndex = offsetOf(0x09F0BD90);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterStepFirst = 0x09E6EC5C, AfterStepSecond = 0x09E6EC6C;
constexpr uint32_t AfterLookup = 0x09EB47E8, AfterForward = 0x09EB4804;
constexpr uint32_t AfterTestPrimary = 0x09E72710, AfterTestSecondary = 0x09E72728;
constexpr uint32_t AfterCopy = 0x09E99464, AfterPublish = 0x09E9946C;
constexpr uint32_t AfterSlotBit = 0x09F41640, AfterNotify = 0x09F41654;
constexpr uint32_t AfterRemoveKind = 0x09F44BE8, AfterRemovePlain = 0x09F448C8;
constexpr uint32_t AfterAccepts = 0x09E880C0, AfterResolve = 0x09F0BE48;
} // namespace return_site

constexpr uint32_t kPublishedValueWord = 0x111D00, kPublishedValueWordB = 0x111D04, kPublishedBytes = 0x111D0C;
constexpr uint32_t kPublishedByteLimit = 8, kStopTableOffset = 0x0FEE60, kStopTableEntries = 0xB6, kStopTableStride = 8;
constexpr uint32_t kKindList = 0x11045A;                  /* per-index list heads, four bytes apart (second halfword of each) */
constexpr uint32_t kPendingRecord = 0x10D0C0, kPendingFlagBit = 0x8000, kPendingKindNotify = 0x24, kPendingPosted = 0x10D8CC;
constexpr uint32_t kResultCount = 0x10D080, kResultArgument = 0x10D078, kResultLimit = 5;
constexpr uint32_t kResultTableBase = 0x10C9E0, kResultTableOffset = 0x6B0;   /* results land at base + 0x6B0 + 4 * index */
constexpr uint32_t kKeepEffectCode = 0x164F, kEffectKindLimit = 6, kRemovedKind = 3, kSlotEffectHeadOffset = 0x0A;

uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t entryAddress(SwapCtx &x, uint32_t index) { return x.moved(kCardEffectEntries, kModuleBase) + index * sizeof(CardEffectEntry); }
uint32_t upper(SwapCtx &x, uint32_t offset) { return next_callbacks::upperAddress(x, offset); }

/* 09E6EC40(a, b): `second(a, b, first(a, b))`. */
void chainedStepPair(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    x.c->r[s1] = x.arg(0);
    x.c->r[s0] = x.arg(1);
    callStep(x, fn::StepFirst, return_site::AfterStepFirst);
    const uint32_t first = x.c->r[v0];
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a2] = first;
    callStep(x, fn::StepSecond, return_site::AfterStepSecond);
}

/* 09EB47D8(key): finds a record with `09EB4574(key)`; returns -1 without one or when the record's word at `+8` is
 * zero, otherwise `09EB4870(key, that word)`. */
void forwardRecordWord(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    x.c->r[t1] = x.arg(0);
    const uint32_t record = callStep(x, fn::LookupByKey, return_site::AfterLookup);
    if (record == 0) { x.ret(0xFFFFFFFFu); return; }
    const uint32_t word = x.at<uint32_t>(record + 8);
    x.c->r[a1] = word;
    if (word == 0) { x.ret(0xFFFFFFFFu); return; }
    x.c->r[a0] = x.c->r[t1];
    callStep(x, fn::ForwardWithValue, return_site::AfterForward);
}

/* 09E726F0(a, b): 1 when `09F55A98(a, b & 0xFFFF)` is nonzero, otherwise whether `09F4D840(a, b)` is nonzero. */
void acceptedByEitherTest(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    x.c->r[s0] = x.arg(1);
    x.c->r[s1] = x.arg(0);
    x.c->r[a1] = x.c->r[s0] & 0xFFFFu;
    if (callStep(x, fn::TestPrimary, return_site::AfterTestPrimary) != 0) { x.ret(1); return; }
    x.c->r[a0] = x.c->r[s1];
    x.c->r[a1] = x.c->r[s0];
    x.ret(callStep(x, fn::TestSecondary, return_site::AfterTestSecondary) != 0 ? 1 : 0);
}

/* 09E99428(a, b, source, count): records `a` and `b`, copies `2 * min(count, 8)` bytes from `source` to the
 * published buffer and calls `09E9E344()`. */
void publishCopiedState(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t wordA = x.arg(0), wordB = x.arg(1), source = x.arg(2);
    uint32_t count = x.arg(3);
    const bool withinLimit = static_cast<int32_t>(count) < static_cast<int32_t>(kPublishedByteLimit + 1);
    x.c->r[at] = withinLimit;
    if (!withinLimit) count = kPublishedByteLimit;
    x.at<uint32_t>(x.addr(kPublishedValueWord)) = wordA;
    x.c->r[v0] = upper(x, kPublishedValueWordB);
    x.at<uint32_t>(x.addr(kPublishedValueWordB)) = wordB;
    leaveResidue(x, {{a0, x.addr(kPublishedBytes)}, {v1, count << 1}, {a1, source}, {a2, count << 1}, {a3, count}});
    callStep(x, fn::CopyBytes, return_site::AfterCopy);
    callStep(x, fn::PublishState, return_site::AfterPublish);
}

/* 09F4160C(): passes the pending record's four halfwords to `09F43844` (the first as a flag from its top bit),
 * notifies `09F62D88(0x24)` and clears the posted word. */
void flushPendingRecord(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t record = x.addr(kPendingRecord);
    const uint32_t first = x.at<uint16_t>(record);
    x.c->r[v1] = first;
    x.c->r[a1] = x.at<uint16_t>(record + 2);
    x.c->r[a0] = (first & kPendingFlagBit) != 0;
    x.c->r[a2] = x.at<uint16_t>(record + 4);
    x.c->r[v0] = upper(x, kPendingRecord + 6);
    x.c->r[a3] = x.at<uint16_t>(record + 6);
    callStep(x, fn::WriteSlotStateBit, return_site::AfterSlotBit);
    leaveResidue(x, {{a0, kPendingKindNotify}, {a1, 0}, {a2, 0}, {a3, 0}});
    callStep(x, fn::NotifyKind, return_site::AfterNotify);
    x.c->r[v1] = upper(x, kPendingPosted);
    x.at<uint32_t>(x.addr(kPendingPosted)) = 0;
}

/* 09F44B90(index): removes every kind-3 entry from the effect list whose head is the halfword at `kKindList + 4 * index`
 * (the next link is read before each removal). */
void removeKindThreeEntries(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    const uint32_t listBase = x.addr(kKindList) + (x.arg(0) << 2);
    x.c->r[v1] = listBase;
    x.c->r[a0] = x.at<uint16_t>(listBase);
    while (x.c->r[a0] != 0) {
        const uint32_t index = x.c->r[a0];
        const CardEffectEntry &entry = x.at<CardEffectEntry>(entryAddress(x, index));
        const uint32_t kind = entry.kindAndFlags & 0xFu;
        x.c->r[s0] = entry.next;
        x.c->r[a1] = kind;
        x.c->r[v1] = kRemovedKind;
        if (kind == kRemovedKind) {
            callStep(x, fn::RemoveEntry, return_site::AfterRemoveKind);
        }
        x.c->r[a0] = x.c->r[s0];
    }
}

/* 09F44874(slot): removes every entry of the slot's effect list except the plain-kind entries (below 6) with code
 * `0x164F` (the next link is read before each removal). */
void removeEntriesExceptKeepCode(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    x.c->r[a0] = x.at<FieldCardSlot>(x.arg(0)).effectListHead;
    while (x.c->r[a0] != 0) {
        const uint32_t index = x.c->r[a0];
        const uint32_t address = entryAddress(x, index);
        const CardEffectEntry &entry = x.at<CardEffectEntry>(address);
        const uint32_t kind = entry.kindAndFlags & 0xFu;
        x.c->r[s0] = entry.next;
        x.c->r[a1] = address;
        x.c->r[v1] = kind;
        x.c->r[at] = kind < kEffectKindLimit;
        if (kind < kEffectKindLimit) {
            x.c->r[a1] = entry.effectCode;
            x.c->r[v1] = kKeepEffectCode;
            if (entry.effectCode != kKeepEffectCode) callStep(x, fn::RemoveEntry, return_site::AfterRemovePlain);
        } else {
            callStep(x, fn::RemoveEntry, return_site::AfterRemovePlain);
        }
        x.c->r[a0] = x.c->r[s0];
    }
}

/* 09E88090(value): 1 when `09E87760(value, entry)` accepts one of the 182 eight-byte entries of the table at
 * `kStopTableOffset` (first accepted entry wins), otherwise 0. */
void anyTableEntryAccepts(SwapCtx &x) {
    CallbackFrame<2> frame(x);
    x.c->r[s1] = x.arg(0);
    x.c->r[s0] = 0;
    x.c->r[v0] = 0;
    while (x.c->r[s0] < kStopTableEntries) {
        const uint32_t entryOffset = x.c->r[s0] * kStopTableStride;
        x.c->r[v0] = x.addr(kStopTableOffset);
        x.c->r[v1] = entryOffset;
        x.c->r[a1] = x.addr(kStopTableOffset) + entryOffset;
        x.c->r[a0] = x.c->r[s1];
        if (callStep(x, fn::AcceptsEntry, return_site::AfterAccepts) != 0) { x.ret(1); return; }
        ++x.c->r[s0];
    }
    x.ret(0);
}

/* 09F0BE28(): for each index below `min(count, 5)` (a signed count) stores `09F0BD90(argument, index)` in the
 * result table. */
void fillResultTable(SwapCtx &x) {
    CallbackFrame<1> frame(x);
    x.c->r[s0] = 0;
    for (;;) {
        const int32_t count = static_cast<int32_t>(x.at<uint32_t>(x.addr(kResultCount)));
        x.c->r[at] = count < static_cast<int32_t>(kResultLimit + 1);
        const int32_t limit = count < static_cast<int32_t>(kResultLimit + 1) ? count : static_cast<int32_t>(kResultLimit);
        x.c->r[v1] = static_cast<int32_t>(x.c->r[s0]) < limit;
        if (!x.c->r[v1]) break;
        x.c->r[v0] = upper(x, kResultArgument);
        x.c->r[a0] = x.at<uint32_t>(x.addr(kResultArgument));
        x.c->r[a1] = x.c->r[s0];
        const uint32_t result = callStep(x, fn::ResolveIndex, return_site::AfterResolve);
        x.c->r[a0] = x.c->r[s0] << 2;
        x.c->r[v1] = x.addr(kResultTableBase) + x.c->r[a0];
        x.at<uint32_t>(x.c->r[v1] + kResultTableOffset) = result;
        ++x.c->r[s0];
    }
}

/* 09EB5D24(reference): 0 for a reference of kind 0x22; for card 0x1282 it is 0 only for kind 2; for card 0x1A7A and
 * ten listed ids it is 0 when bits 4..5 of the byte at `+3` equal 2; otherwise 1. */
void referenceAllowed(SwapCtx &x) {
    static const uint32_t kByteThreeCards[] = {0x1A02, 0x15B8, 0x13F5, 0x14E2, 0x140C, 0x1457, 0x1452, 0x144C, 0x1449, 0x1315};
    constexpr uint32_t kKindExcluded = 0x22, kCardKindGated = 0x1282, kCardByteGated = 0x1A7A, kKindGate = 2;
    const uint32_t reference = x.arg(0);
    const PackedReference &ref = x.at<PackedReference>(reference);
    const uint32_t kind = ref.kind();
    x.c->r[a1] = kind;
    if (kind == kKindExcluded) {
        x.c->r[v1] = uint32_t(ref.playerSlotKind) << 20;
        x.ret(0);
        return;
    }
    const uint32_t card = ref.cardId;
    x.c->r[v1] = card;
    if (card == kCardKindGated) { x.ret(kind == kKindGate ? 0 : 1); return; }
    bool byteGated = card == kCardByteGated;
    for (uint32_t id : kByteThreeCards) byteGated = byteGated || card == id;
    if (!byteGated) { x.ret(1); return; }
    const uint32_t byteThree = x.at<uint8_t>(reference + 3);
    x.c->r[v1] = (byteThree >> 4) & 3u;
    x.ret(((byteThree >> 4) & 3u) == kKindGate ? 0 : 1);
}

// clang-format off
SwapReg rChained({"libduel_eng.ChainedStepPair09E6EC40","libduel_eng",offsetOf(0x09E6EC40),chainedStepPair});
SwapReg rRecord({"libduel_eng.ForwardRecordWord09EB47D8","libduel_eng",offsetOf(0x09EB47D8),forwardRecordWord});
SwapReg rEither({"libduel_eng.AcceptedByEitherTest09E726F0","libduel_eng",offsetOf(0x09E726F0),acceptedByEitherTest});
SwapReg rPublish({"libduel_eng.PublishCopiedState09E99428","libduel_eng",offsetOf(0x09E99428),publishCopiedState});
SwapReg rFlush({"libduel_eng.FlushPendingRecord09F4160C","libduel_eng",offsetOf(0x09F4160C),flushPendingRecord});
SwapReg rKindThree({"libduel_eng.RemoveKindThreeEntries09F44B90","libduel_eng",offsetOf(0x09F44B90),removeKindThreeEntries});
SwapReg rKeep({"libduel_eng.RemoveEntriesExceptKeepCode09F44874","libduel_eng",offsetOf(0x09F44874),removeEntriesExceptKeepCode});
SwapReg rTable({"libduel_eng.AnyTableEntryAccepts09E88090","libduel_eng",offsetOf(0x09E88090),anyTableEntryAccepts});
SwapReg rFill({"libduel_eng.FillResultTable09F0BE28","libduel_eng",offsetOf(0x09F0BE28),fillResultTable});
SwapReg rAllowed({"libduel_eng.ReferenceAllowed09EB5D24","libduel_eng",offsetOf(0x09EB5D24),referenceAllowed});
// clang-format on
} // namespace
