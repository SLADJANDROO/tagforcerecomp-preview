/* Six EU wrappers that pack a command header and up to three halfwords for the native action-packet queue,
 * plus one leaf predicate over duel globals. See docs/tf1effects/PACKET_COMMAND_ENTRY_POINTS.md.
 *
 * Each entry point reads like its behaviour; `leaveResidue` blocks only reproduce scratch registers. */
#include "callback_frame.h"
#include "duel_step_access.h"
#include "next_callbacks.h"
#include "scratch_residue.h"
#include "slot_value.h"

namespace {
using namespace duel_eng;
namespace fn {
constexpr uint32_t EnqueuePacket = offsetOf(0x09F38F00);
} // namespace fn
namespace return_site {
constexpr uint32_t AfterCommand58 = 0x09F2BDEC, AfterCommand35 = 0x09F2DC48;
} // namespace return_site

// Header halfword: command number in the low byte, owner flag in bit 15.
constexpr uint16_t kOwnerFlag = 0x8000;
constexpr uint32_t kCommand29 = 0x29, kCommand2E = 0x2E, kCommand33 = 0x33, kCommand35 = 0x35, kCommand41 = 0x41,
                   kCommand58 = 0x58;
constexpr uint32_t kSlotModeField13 = 0x0D, kSlotModeNineBit = 0x0E; /* second packet word of the slot commands */
constexpr uint32_t kCommand35Argument = 8;
constexpr uint32_t kZone13FirstSlotOffset = 0x3A0;   /* inside a player record */
constexpr uint32_t kIdTableOffset = 0x1F6C;           /* per-id halfwords after the two player records */
constexpr uint32_t kIdTableStride = 4, kIdValueMask = 0x1FFF;
constexpr uint32_t kRecordWord10Offset = 0x10;
constexpr uint32_t kSlotCardIdMask = 0x1FFF;
constexpr uint32_t kFirstSlotOffset = 0x30;           /* first field slot inside a player record */

constexpr uint16_t low16(uint32_t v) { return static_cast<uint16_t>(v); }
constexpr uint16_t ownedHeader(uint32_t command, uint32_t owner) { return low16(command | (owner != 0 ? kOwnerFlag : 0)); }

struct Packet { uint16_t header, first, second, third; };

/* Tail-call into the native queue: the original jumps, so the queue's result is the wrapper's result. */
void enqueue(SwapCtx &x, const Packet &p) {
    x.ret(contextCall(x, fn::EnqueuePacket, p.header, p.first, p.second, p.third));
}
uint32_t enqueueAndReturn(SwapCtx &x, const Packet &p, uint32_t returnSite) {
    leaveResidue(x, {{a0, p.header}, {a1, p.first}, {a2, p.second}, {a3, p.third}});
    return step::callWithReturnSite(x, fn::EnqueuePacket, returnSite);
}

/* Command 41: two packed references' worth of bit fields. The caller passes seven small values; five of them
 * are packed into the first two halfwords and two bytes form the third. The header carries no owner flag. */
void enqueueCommand41(SwapCtx &x) {
    const uint32_t owner = x.arg(0) & 1, slotA = x.arg(1) & 0x1F, kind = x.arg(2) & 0x3FF, flag = x.arg(3) & 1;
    const uint32_t slotB = x.c->r[t0] & 0x1F, byteLow = x.c->r[t1] & 0xFF, byteHigh = x.c->r[t2] & 0xFF;
    const uint32_t first = owner | (slotA << 1) | (kind << 6);
    const uint32_t second = flag | (slotB << 1);
    const uint32_t third = (byteHigh << 8) | byteLow;
    leaveResidue(x, {{v0, third}, {v1, second}, {t0, slotB << 1}});
    enqueue(x, {low16(kCommand41), low16(first), low16(second), low16(third)});
}

/* Command 33 with the nine-bit value stored in a field slot (`arg1` is the slot's guest address). */
void enqueueCommand33SlotValue(SwapCtx &x) {
    const uint16_t header = ownedHeader(kCommand33, x.arg(0));
    const SlotValueParts value = readSlotValueParts(x, x.arg(1));
    leaveResidue(x, {{v0, value.combined()}, {v1, value.lowBit}});
    enqueue(x, {header, low16(kSlotModeNineBit), low16(x.arg(2)), low16(value.combined())});
}

/* Command 29 with the nine-bit value of the first slot of a player's zone-13 array. */
void enqueueCommand29Zone13(SwapCtx &x) {
    const uint32_t owner = x.arg(0);
    const uint16_t header = ownedHeader(kCommand29, owner);
    const uint32_t slotAddress = step::playerRecordAddress(x, owner) + kZone13FirstSlotOffset;
    step::writeRecordProduct(x, owner);
    const SlotValueParts value = readSlotValueParts(x, slotAddress);
    leaveResidue(x, {{v0, value.combined()}, {v1, value.lowBit}});
    enqueue(x, {header, low16(kSlotModeField13), low16(value.combined()), 0});
}

/* Command 2E: carries the id-table value selected by `arg2` (low 13 bits) and `arg2` itself. */
void enqueueCommand2E(SwapCtx &x) {
    const uint32_t index = x.arg(2);
    const uint16_t header = ownedHeader(kCommand2E, x.arg(0));
    const uint32_t tableEntry = x.moved(kDuelPlayerRecords, kModuleBase) + kIdTableOffset + index * kIdTableStride;
    const uint32_t value = x.at<uint16_t>(tableEntry) & kIdValueMask;
    leaveResidue(x, {{v0, value}, {v1, value}});
    enqueue(x, {header, low16(x.arg(1)), low16(value), low16(index)});
}

/* Command 58, sent only while the player's record word at +0x10 is nonzero. Without it the original returns
 * whatever v0 already held, which this keeps. */
void enqueueCommand58(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t owner = x.arg(0);
    const uint32_t record = step::playerRecordAddress(x, owner);
    const uint32_t recordWord = x.at<uint32_t>(record + kRecordWord10Offset);
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v1, recordWord}, {a1, step::playerRecordOffset(owner)}});
    if (recordWord == 0) return;
    const uint16_t header = ownedHeader(kCommand58, owner);
    x.c->r[v0] = header;
    x.ret(enqueueAndReturn(x, {header, low16(kSlotModeField13), 0, 0}, return_site::AfterCommand58));
}

/* Command 35, sent only while the player's field slot `arg1` holds a card (card id bits nonzero). */
void enqueueCommand35(SwapCtx &x) {
    CallbackFrame<0> frame(x);
    const uint32_t owner = x.arg(0), slot = x.arg(1);
    const uint32_t record = step::playerRecordAddress(x, owner);
    const uint32_t slotAddress = record + kFirstSlotOffset + slot * kFieldCardSlotStride;
    const uint32_t cardBits = x.at<uint16_t>(slotAddress) & kSlotCardIdMask;
    step::writeRecordProduct(x, owner);
    leaveResidue(x, {{v1, cardBits}, {a3, record}, {t0, step::playerRecordOffset(owner)}});
    if (cardBits == 0) return;
    const uint16_t header = ownedHeader(kCommand35, owner);
    x.c->r[v0] = header;
    x.ret(enqueueAndReturn(x, {header, low16(slot), low16(x.arg(2)), low16(kCommand35Argument)}, return_site::AfterCommand35));
}

/* Leaf predicate over duel globals: a signed four-bit bias field is positive after adding one when the
 * special-state flag is set and the turn player's state word equals 2. */
constexpr uint32_t kStateFlagWord = 0x09F7D47C, kTurnStateTable = 0x09F77888, kBiasWord = 0x09F781D0;
constexpr uint32_t kTurnStateActive = 2, kBiasFieldShift = 15;
// Bits 15..18 contain a signed four-bit value. Subtracting 16 for
// negative encodings avoids relying on a right shift of a negative int.
constexpr int32_t decodeBias(uint32_t word) {
    const int32_t nibble = (word >> kBiasFieldShift) & 0xFu;
    return nibble < 8 ? nibble : nibble - 16;
}
static_assert(decodeBias(7u << kBiasFieldShift) == 7);
static_assert(decodeBias(8u << kBiasFieldShift) == -8);
static_assert(decodeBias(15u << kBiasFieldShift) == -1);

bool turnGrantsBonus(SwapCtx &x) {
    if (x.at<uint32_t>(x.moved(kStateFlagWord, kModuleBase)) == 0)
        return false;
    const uint32_t turn = x.at<uint32_t>(x.moved(kDuelTurnPlayer, kModuleBase));
    return x.at<uint32_t>(x.moved(kTurnStateTable, kModuleBase) + turn * 4) == kTurnStateActive;
}

void signedBiasIsPositive(SwapCtx &x) {
    const bool bonus = turnGrantsBonus(x);
    const int32_t bias = decodeBias(x.at<uint32_t>(x.moved(kBiasWord, kModuleBase)));
    x.c->r[v1] = bonus;
    x.ret(bias + static_cast<int32_t>(bonus) > 0);
}

// clang-format off
SwapReg r41({"libduel_eng.EnqueueCommand41","libduel_eng",offsetOf(0x09F2FC0C),enqueueCommand41});
SwapReg r33s({"libduel_eng.EnqueueCommand33SlotValue","libduel_eng",offsetOf(0x09F2F940),enqueueCommand33SlotValue});
SwapReg r29z({"libduel_eng.EnqueueCommand29Zone13","libduel_eng",offsetOf(0x09F2FE5C),enqueueCommand29Zone13});
SwapReg r2e({"libduel_eng.EnqueueCommand2E","libduel_eng",offsetOf(0x09F289CC),enqueueCommand2E});
SwapReg r58({"libduel_eng.EnqueueCommand58","libduel_eng",offsetOf(0x09F2BD98),enqueueCommand58});
SwapReg r35({"libduel_eng.EnqueueCommand35","libduel_eng",offsetOf(0x09F2DBE0),enqueueCommand35});
SwapReg bias({"libduel_eng.SignedBiasIsPositive09F5BC74","libduel_eng",offsetOf(0x09F5BC74),signedBiasIsPositive});
// clang-format on
} // namespace
