/* Native packet producers. A queued packet is not an action-completion receipt. */
#include "native_adapter_helpers.h"
namespace {
using namespace duel_eng;
using namespace duel_eng::native_adapter;
constexpr const char *MODULE = "libduel_eng";
constexpr uint32_t kSeed = 0x111C58;
/* Both seed requests snapshot the full word before splitting it into halfwords. */
template<uint32_t Command> void seedPacket(SwapCtx &x) {
    const uint32_t command = commandFor(Command, x.arg(0)), seed = x.at<uint32_t>(x.addr(kSeed));
    enqueue(x, command, uint16_t(seed), seed >> 16, 0, command);
}
template<uint32_t Command> void scalarPacket(SwapCtx &x) {
    enqueue(x, Command, uint16_t(x.arg(0)), 0, 0, x.c->r[2]);
}

void swap_Queue51(SwapCtx &x) {
    const uint32_t command = commandFor(0x51, x.arg(0));
    enqueue(x, command, uint16_t(x.arg(1)), 0, 0, command);
}
/* Command 36 has two distinct argument contracts. The packed-coordinate
 * form uses the low owner bit, unlike the ordinary nonzero-owner form. */
void swap_Queue36(SwapCtx &x) {
    const uint32_t command = commandFor(0x36, x.arg(0)), pair = pairBytes(x.arg(1), x.arg(3));
    enqueue(x, command, pair, x.arg(2), x.arg(4), pair);
}

void swap_Queue36PackedCoordinate(SwapCtx &x) {
    const uint32_t coordinate = x.arg(0);
    const uint32_t owner = coordinate & 1u;
    const uint32_t packedSlot = pairBytes(coordinate >> 1, x.arg(2));
    const uint32_t markedValue = static_cast<uint16_t>(x.arg(1)) | 0x8000u;
    enqueue(x, commandFor(0x36, owner), packedSlot, markedValue, x.arg(3), markedValue);
}

void swap_Queue38(SwapCtx &x) {
    const uint32_t command = commandFor(0x38, x.arg(0)), pair = pairBytes(x.arg(1), x.arg(2));
    enqueue(x, command, pair, x.arg(3), x.arg(4), pair);
}

void swap_Queue29(SwapCtx &x) {
    const uint32_t command = commandFor(0x29, x.arg(0));
    enqueue(x, command, uint16_t(x.arg(1)), uint16_t(x.arg(2)), 0, command);
}

void swap_Queue3A(SwapCtx &x) {
    const uint32_t command = commandFor(0x3A, x.arg(0)), value = x.arg(2);
    enqueue(x, command, x.arg(1)&255u, uint16_t(value), value>>16, uint16_t(value));
}
SwapReg reg_Queue51({"libduel_eng.QueueCommand51", MODULE, 0xC0504, swap_Queue51});
SwapReg reg_Queue54({"libduel_eng.QueueDeckShuffleSeed", MODULE, 0xC05F8, seedPacket<0x54>});
SwapReg reg_Queue4E({"libduel_eng.QueueCommand4ESeed", MODULE, 0xC0628, seedPacket<0x4E>});
SwapReg reg_Queue59({"libduel_eng.QueueCommand59", MODULE, 0xC0658, scalarPacket<0x59>});
SwapReg reg_Queue0A({"libduel_eng.QueueCommand0A", MODULE, 0xC08B0, scalarPacket<0x0A>});
SwapReg reg_Queue36({"libduel_eng.QueueCommand36", MODULE, 0xC14B4, swap_Queue36});
SwapReg reg_Queue36Packed({"libduel_eng.QueueCommand36PackedCoordinate", MODULE, 0xC1580, swap_Queue36PackedCoordinate});
SwapReg reg_Queue38({"libduel_eng.QueueCommand38", MODULE, 0xC1848, swap_Queue38});
SwapReg reg_Queue29({"libduel_eng.QueueCommand29", MODULE, 0xC4638, swap_Queue29});
SwapReg reg_Queue3A({"libduel_eng.QueueCommand3A", MODULE, 0xC4E64, swap_Queue3A});
}
