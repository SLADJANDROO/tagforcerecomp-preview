/* Ten EU duel gates over a packed reference and the per-player records: owner/opponent count comparisons, record word
 * checks, send/notify helpers and a block copy chosen by index.
 * See docs/tf1effects/OWNER_STATE_GATE_STEPS.md.
 *
 * Each routine reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_data.h"
#include "duel_step_access.h"
#include "native_call.h"
#include "packed_reference.h"
#include "scratch_residue.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t OwnerCountStep = offsetOf(0x09F4DB54);
constexpr uint32_t FlagLookupStep = offsetOf(0x09F4D2B8);
constexpr uint32_t PairStateStep = offsetOf(0x09EDD064);
constexpr uint32_t CardRatingStep = offsetOf(0x09F465C0);
constexpr uint32_t KindStateStep = offsetOf(0x09ED30B8);
constexpr uint32_t NotifyStep = offsetOf(0x09F2FF90);
constexpr uint32_t CommandStep = offsetOf(0x09F35970);
constexpr uint32_t KeyRatingStep = offsetOf(0x09F55818);
constexpr uint32_t SendCommandStep = offsetOf(0x09F240B4);
constexpr uint32_t CardClassStep = offsetOf(0x09F679C8);
constexpr uint32_t MaskedNotifyStep = offsetOf(0x09F35580);
constexpr uint32_t QueueStateStep = offsetOf(0x09E9D5DC);
constexpr uint32_t TableCheckStep = offsetOf(0x09F4DC3C);
constexpr uint32_t TurnOwnerStep = offsetOf(0x09ED2F9C);
constexpr uint32_t AnnounceStep = offsetOf(0x09F2BCEC);
constexpr uint32_t CopyBlockStep = offsetOf(0x09F62E50);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCountOpponent = 0x09EDAE88, AfterCountOwner = 0x09EDAE98;
constexpr uint32_t AfterFlagLookup = 0x09EDD284, AfterPairState = 0x09EDD29C;
constexpr uint32_t AfterCardRating = 0x09EDD978, AfterKindState = 0x09EDD9C0;
constexpr uint32_t AfterNotify = 0x09EF88A0, AfterCommand = 0x09EF88B8;
constexpr uint32_t AfterKeyRating = 0x09F1F794, AfterSendCommand = 0x09F1F7B0;
constexpr uint32_t AfterCardClass = 0x09F35A74, AfterMaskedNotify = 0x09F35A90;
constexpr uint32_t AfterQueueState = 0x09E86B3C, AfterTableCheck = 0x09E86B5C;
constexpr uint32_t AfterCountTurn = 0x09ED463C, AfterTurnOwner = 0x09ED4658;
constexpr uint32_t AfterAnnounceDirect = 0x09F08CEC, AfterAnnounceMode = 0x09F08CCC;
constexpr uint32_t AfterCopyLow = 0x09F6237C, AfterCopyHigh = 0x09F623A8;
} // namespace return_site

constexpr uint32_t kRefOwnerByteOffset = 2, kRefModeByteOffset = 3, kRefFlagsByteOffset = 4, kRefSideByteOffset = 0x15;
constexpr uint32_t kRefCountWordOffset = 0x14, kRefWordC = 0xC, kRefKindStateKind = 6, kRefKindCounted = 0x12;
constexpr uint32_t kRecordFirstWord = 0, kRecordOwnerWordB = 0xC, kRecordOwnerWordA = 0x10, kRecordKeyOffset = 0x120, kRecordSlotsOffset = 0x30;
constexpr uint32_t kFlagKey = 0x175E, kClassMaxRating = 7, kCommandKind = 0xB, kCardIdMask = 0x1FFF, kNineBitShift = 17;
constexpr uint32_t kQueueLimit = 0x7D1, kTableKey = 0x09F67988, kRatingMinimum = 2, kPlayerSelectionWord = 0x09F77DA0;
constexpr uint32_t kFlagDirectNotify = 1, kModeDirect = 2, kBlockSize = 0x108, kBlockStride = 0x108;
constexpr uint32_t kBlockTableLow = 0x09F77880, kBlockTableHigh = 0x09F7DA84, kBlockSkip = 0x14;
constexpr uint32_t kMaskedKindA = 0xC, kMaskedKindB = 0xD, kMaskedScope = 2, kSendKindMask = 0xFF;

uint32_t guestWord(SwapCtx &x, uint32_t address) { return x.at<uint32_t>(x.moved(address, kModuleBase)); }
uint32_t callStep(SwapCtx &x, uint32_t callee, uint32_t returnSite) { return step::callWithReturnSite(x, callee, returnSite); }
uint32_t ownerByteOf(SwapCtx &x, uint32_t referenceAddress) { return x.at<uint8_t>(referenceAddress + kRefOwnerByteOffset); }
uint32_t referenceKind(SwapCtx &x, uint32_t referenceAddress) { return x.at<PackedReference>(referenceAddress).kind(); }
uint32_t recordWord(SwapCtx &x, uint32_t owner, uint32_t offset) { return x.at<uint32_t>(step::playerRecordAddress(x, owner) + offset); }
uint32_t keyEntryAddress(SwapCtx &x, uint32_t side, uint32_t slot) { return step::playerRecordAddress(x, side) + slot * 4 + kRecordKeyOffset; }

/* The owner's count is below the opponent's (signed) and kind is 6: whether bit 1 of byte `+0x15` equals the owner bit;
 * otherwise 0. */
void flagMatchesOwnerWhenBehind(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{v1, owner}, {v0, 1}, {a0, 1 - owner}});
    const uint32_t opponentCount = callStep(x, fn::OwnerCountStep, return_site::AfterCountOpponent);
    x.c->r[s1] = opponentCount;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    x.c->r[v0] = ownerByte;
    x.c->r[a0] = ownerByte & 1;
    const uint32_t ownerCount = callStep(x, fn::OwnerCountStep, return_site::AfterCountOwner);
    const bool behind = static_cast<int32_t>(ownerCount) < static_cast<int32_t>(opponentCount);
    x.c->r[at] = behind;
    if (!behind) { x.ret(0); return; }
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kRefKindStateKind}});
    if (kind != kRefKindStateKind) { x.ret(0); return; }
    const uint32_t flag = (x.at<uint8_t>(referenceAddress + kRefSideByteOffset) >> 1) & 1;
    const uint32_t ownerAgain = ownerByteOf(x, referenceAddress) & 1;
    leaveResidue(x, {{v1, flag}, {v0, flag ^ ownerAgain}});
    x.ret(flag == ownerAgain ? 1 : 0);
}

/* Flag lookup `09F4D2B8(0x175E)` and pair state `09EDD064(reference, second)` both nonzero: 2 when the opposing owner's
 * record word `+0xC` is nonzero, else 1; otherwise 0. */
void recordWordCodeAfterChecks(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    x.c->r[a0] = kFlagKey;
    if (callStep(x, fn::FlagLookupStep, return_site::AfterFlagLookup) == 0) { x.ret(0); return; }
    x.c->r[a1] = second;
    x.c->r[a0] = referenceAddress;
    if (callStep(x, fn::PairStateStep, return_site::AfterPairState) == 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - owner) & 1;
    const uint32_t word = recordWord(x, opponent, kRecordOwnerWordB);
    step::writeRecordProduct(x, opponent);
    leaveResidue(x, {{v0, 1}, {a0, step::playerRecordOffset(opponent)}, {v1, word}});
    x.ret(word != 0 ? 2 : 1);
}

/* `09F465C0(owner, 0xB, halfword +0)` nonzero and the owner's record word `+0x10` nonzero: returns
 * `09ED30B8(reference, second)`; otherwise 0. */
void forwardWhenRatedAndWordSet(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0), second = x.arg(1);
    x.c->r[s1] = referenceAddress;
    x.c->r[s0] = second;
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a2, x.at<uint16_t>(referenceAddress)}, {a1, kCommandKind}, {a0, ownerByte & 1}});
    if (callStep(x, fn::CardRatingStep, return_site::AfterCardRating) == 0) { x.ret(0); return; }
    const uint32_t owner = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t word = recordWord(x, owner, kRecordOwnerWordA);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{a0, owner}, {v1, step::playerRecordOffset(owner)}, {v0, word}});
    if (word == 0) { x.ret(0); return; }
    x.c->r[a0] = referenceAddress;
    x.c->r[a1] = second;
    x.ret(callStep(x, fn::KindStateStep, return_site::AfterKindState));
}

/* A second reference whose halfword `+0xC` of the first is nonzero: sets bit 2 of the second's byte `+4`, calls
 * `09F2FF90(owner, kind bits, nine-bit value)` and `09F35970(first, owner, kind bits)` for it. Returns 0. */
void markAndNotifyReference(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t first = x.arg(0), other = x.arg(1);
    x.c->r[s1] = first;
    x.c->r[s0] = other;
    if (x.at<uint16_t>(first + kRefWordC) == 0) { x.c->r[v0] = 0; x.ret(0); return; }
    uint8_t &flags = x.at<uint8_t>(other + kRefFlagsByteOffset);
    const uint32_t oldFlags = flags;
    flags = static_cast<uint8_t>((oldFlags & ~4u) | 4u);
    x.c->r[a0] = oldFlags;
    x.c->r[v1] = 4;
    x.c->r[v0] = flags;
    const PackedReference &ref = x.at<PackedReference>(other);
    const uint32_t ownerByte = ownerByteOf(x, other);
    leaveResidue(x, {{v1, ownerByte << 26}, {v0, static_cast<uint32_t>(ref.valueAndFlags) << kNineBitShift}, {a0, ownerByte & 1},
                     {a1, (ownerByte >> 1) & 0x1F}, {a2, ref.nineBitValue()}});
    callStep(x, fn::NotifyStep, return_site::AfterNotify);
    const uint32_t ownerByteAgain = ownerByteOf(x, other);
    leaveResidue(x, {{v0, ownerByteAgain << 26}, {a0, first}, {a1, ownerByteAgain & 1}, {a2, (ownerByteAgain >> 1) & 0x1F}});
    callStep(x, fn::CommandStep, return_site::AfterCommand);
    x.ret(0);
}

/* Rating `09F55818(side, key)` of the side's key entry `slot` (bit 5 of byte +0x121 plus twice bits 6..13 of halfword
 * +0x122): when it is 7 or more sends `09F240B4(side, 0xB, slot)` and returns its result; otherwise returns the rating. */
void sendWhenKeyEntryRated(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t side = x.arg(0), slot = x.arg(2);
    x.c->r[s1] = side;
    x.c->r[s0] = slot;
    const uint32_t entry = keyEntryAddress(x, side, slot);
    const uint32_t flagBit = (x.at<uint8_t>(entry + 1) >> 5) & 1;
    const uint32_t scaled = ((x.at<uint16_t>(entry + 2) >> 6) & 0xFF) << 1;
    step::writeRecordProduct(x, side);
    leaveResidue(x, {{v1, flagBit}, {v0, scaled}});
    x.c->r[a1] = flagBit + scaled;
    const uint32_t rating = callStep(x, fn::KeyRatingStep, return_site::AfterKeyRating);
    x.c->r[v1] = static_cast<int32_t>(rating) < static_cast<int32_t>(kClassMaxRating);
    if (static_cast<int32_t>(rating) < static_cast<int32_t>(kClassMaxRating)) { x.ret(rating); return; }
    leaveResidue(x, {{a0, side}, {a2, slot}, {a1, kCommandKind}});
    x.ret(callStep(x, fn::SendCommandStep, return_site::AfterSendCommand));
}

/* Card id of the field slot (side `a1 & 1`, slot `a2`): class step `09F679C8`; notifies `09F35580(first argument,
 * 1 << ((a1 << 4) + a2), 0xC or 0xD, 2)` (0xD when the class step answered zero) and returns whether that is nonzero. */
void maskedNotifyResult(SwapCtx &x) {
    CallbackFrame<2, 16, 12> frame(x);
    const uint32_t target = x.arg(0), side = x.arg(1), slot = x.arg(2);
    x.c->r[s1] = target;
    const uint32_t mask = 1u << ((slot + (side << 4)) & 31);
    x.c->r[s0] = mask;
    const uint32_t slotAddress = step::playerRecordAddress(x, side & 1) + kRecordSlotsOffset + slot * 20;
    const uint32_t card = x.at<uint16_t>(slotAddress);
    step::writeRecordProduct(x, side & 1);
    leaveResidue(x, {{a0, card & kCardIdMask}, {v0, card}, {v1, step::playerRecordAddress(x, side & 1)}});
    const uint32_t cardClass = callStep(x, fn::CardClassStep, return_site::AfterCardClass);
    leaveResidue(x, {{a2, cardClass == 0 ? kMaskedKindB : kMaskedKindA}, {a0, target}, {a1, mask}, {a3, kMaskedScope}});
    x.ret(callStep(x, fn::MaskedNotifyStep, return_site::AfterMaskedNotify) != 0 ? 1 : 0);
}

/* Opposing owner's first record word below 0x7D1 (signed), `09E9D5DC()` nonzero and `09F4DC3C(owner, table 09F67988)` of
 * 2 or more: 1; otherwise 0. */
void ownerRatingAtLeastTwo(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t ownerBit = ownerByteOf(x, referenceAddress) & 1;
    const uint32_t opponent = (1 - ownerBit) & 1;
    const uint32_t word = recordWord(x, opponent, kRecordFirstWord);
    step::writeRecordProduct(x, opponent);
    const bool below = static_cast<int32_t>(word) < static_cast<int32_t>(kQueueLimit);
    leaveResidue(x, {{a0, ownerBit}, {v1, step::playerRecordOffset(opponent)}, {v0, word}, {at, below}});
    if (!below) { x.ret(0); return; }
    if (callStep(x, fn::QueueStateStep, return_site::AfterQueueState) == 0) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByte}, {a1, x.moved(kTableKey, kModuleBase)}, {a0, ownerByte & 1}});
    const uint32_t rating = callStep(x, fn::TableCheckStep, return_site::AfterTableCheck);
    x.ret(static_cast<int32_t>(rating) >= static_cast<int32_t>(kRatingMinimum) ? 1 : 0);
}

/* Kind 0x12 with a nonzero word at `+0x14`, the selection word `09F77DA0` equal to the owner and `09F4DB54(owner)` nonzero:
 * whether `09ED2F9C(reference, owner)` is nonzero; otherwise 0. */
void turnOwnerStateForReference(SwapCtx &x) {
    CallbackFrame<1, 16, 12> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    x.c->r[s0] = referenceAddress;
    const uint32_t kind = referenceKind(x, referenceAddress);
    leaveResidue(x, {{v1, kind}, {v0, kRefKindCounted}});
    if (kind != kRefKindCounted) { x.ret(0); return; }
    const uint32_t counted = x.at<uint32_t>(referenceAddress + kRefCountWordOffset);
    x.c->r[v0] = counted;
    if (counted == 0) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t selection = guestWord(x, kPlayerSelectionWord);
    leaveResidue(x, {{v1, ownerByte}, {v0, selection}, {a0, ownerByte & 1}});
    if (selection == (ownerByte & 1)) { x.ret(0); return; }
    if (callStep(x, fn::OwnerCountStep, return_site::AfterCountTurn) == 0) { x.ret(0); return; }
    const uint32_t ownerByteAgain = ownerByteOf(x, referenceAddress);
    leaveResidue(x, {{v0, ownerByteAgain}, {a0, referenceAddress}, {a1, ownerByteAgain & 1}});
    x.ret(callStep(x, fn::TurnOwnerStep, return_site::AfterTurnOwner) != 0 ? 1 : 0);
}

/* Halfword `+0xC` of 2: announces `09F2BCEC(opponent, halfword +0, 1, 1)`. Halfword 1: announces
 * `09F2BCEC(opponent, halfword +0, ((owner is not the turn player) + 1) << 4 | 1, 0)`. Returns 0 in all cases. */
void announceByHalfwordMode(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t referenceAddress = x.arg(0);
    const uint32_t mode = x.at<uint16_t>(referenceAddress + kRefWordC);
    leaveResidue(x, {{v1, mode}, {v0, 2}});
    if (mode == 2) {
        const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
        leaveResidue(x, {{v0, ownerByte & 1}, {a1, x.at<uint16_t>(referenceAddress)}, {a2, 1}, {a0, 1 - (ownerByte & 1)}, {a3, 1}});
        callStep(x, fn::AnnounceStep, return_site::AfterAnnounceDirect);
        x.ret(0);
        return;
    }
    x.c->r[a2] = 1;
    if (mode != 1) { x.ret(0); return; }
    const uint32_t ownerByte = ownerByteOf(x, referenceAddress);
    const uint32_t owner = ownerByte & 1;
    const uint32_t notTurn = (owner ^ guestWord(x, kDuelTurnPlayer)) != 0 ? 1 : 0;
    const uint32_t announce = (((notTurn + 1) & 0xFF) << 4) | 1;
    leaveResidue(x, {{v1, owner}, {v0, announce}, {a1, x.at<uint16_t>(referenceAddress)}, {a0, 1 - owner}, {a2, announce & 0xFFFF}, {a3, 0}});
    callStep(x, fn::AnnounceStep, return_site::AfterAnnounceMode);
    x.ret(0);
}

/* Index 0 or 1: copies `0x108` bytes of block `index` of the table at `09F77880 + 0x14` through `09F62E50`; index 2 or 3:
 * block `index - 2` of the table at `09F7DA84`; other indices do nothing. */
void copyBlockForIndex(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t index = x.arg(0);
    x.c->r[v1] = 3;
    if (index == 3 || index == 2) {
        const uint32_t block = (index - 2) * kBlockStride;
        const uint32_t table = x.moved(kBlockTableHigh, kModuleBase);
        leaveResidue(x, {{v1, block}, {v0, table}, {a0, table + block}, {a2, kBlockSize}});
        x.ret(callStep(x, fn::CopyBlockStep, return_site::AfterCopyHigh));
        return;
    }
    x.c->r[v1] = 1;
    if (index == 1 || index == 0) {
        const uint32_t block = index * kBlockStride;
        const uint32_t table = x.moved(kBlockTableLow, kModuleBase);
        leaveResidue(x, {{v1, block}, {v0, table + block}, {a0, table + block + kBlockSkip}, {a2, kBlockSize}});
        x.ret(callStep(x, fn::CopyBlockStep, return_site::AfterCopyLow));
    }
}

// clang-format off
SwapReg rFlagMatches({"libduel_eng.FlagMatchesOwnerWhenBehind09EDAE60","libduel_eng",offsetOf(0x09EDAE60),flagMatchesOwnerWhenBehind});
SwapReg rWordCode({"libduel_eng.RecordWordCodeAfterChecks09EDD264","libduel_eng",offsetOf(0x09EDD264),recordWordCodeAfterChecks});
SwapReg rForwardRated({"libduel_eng.ForwardWhenRatedAndWordSet09EDD94C","libduel_eng",offsetOf(0x09EDD94C),forwardWhenRatedAndWordSet});
SwapReg rMarkNotify({"libduel_eng.MarkAndNotifyReference09EF8840","libduel_eng",offsetOf(0x09EF8840),markAndNotifyReference});
SwapReg rSendRated({"libduel_eng.SendWhenKeyEntryRated09F1F734","libduel_eng",offsetOf(0x09F1F734),sendWhenKeyEntryRated});
SwapReg rMasked({"libduel_eng.MaskedNotifyResult09F35A18","libduel_eng",offsetOf(0x09F35A18),maskedNotifyResult});
SwapReg rRating({"libduel_eng.OwnerRatingAtLeastTwo09E86AE0","libduel_eng",offsetOf(0x09E86AE0),ownerRatingAtLeastTwo});
SwapReg rTurnOwner({"libduel_eng.TurnOwnerStateForReference09ED45D8","libduel_eng",offsetOf(0x09ED45D8),turnOwnerStateForReference});
SwapReg rAnnounce({"libduel_eng.AnnounceByHalfwordMode09F08C68","libduel_eng",offsetOf(0x09F08C68),announceByHalfwordMode});
SwapReg rCopy({"libduel_eng.CopyBlockForIndex09F62320","libduel_eng",offsetOf(0x09F62320),copyBlockForIndex});
// clang-format on
} // namespace
