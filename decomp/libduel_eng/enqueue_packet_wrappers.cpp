/* EU wrappers that pack a command header and up to three halfwords and jump to
 * the native action-packet queue. See docs/tf1effects/PACKET_AND_COMMAND_WRAPPERS.md. */
#include "next_callbacks.h"

namespace {
using namespace duel_eng;
namespace fn {
// Admission of one four-halfword packet (EnqueueNativeActionPacket).
constexpr uint32_t EnqueuePacket = offsetOf(0x09F38F00);
// Neighbouring entry the argument-less wrapper forwards to unchanged.
constexpr uint32_t PacketEndpoint = offsetOf(0x09F38FD8);
} // namespace fn

// A native action packet consists of four 16-bit words. Width conversion
// happens here, before the queue receives the words in separate registers.
struct ActionPacket {
    uint16_t header;
    uint16_t first;
    uint16_t second;
    uint16_t third;
};

constexpr uint16_t lowHalf(uint32_t value) {
    return static_cast<uint16_t>(value);
}

constexpr uint16_t ownedHeader(uint16_t command, uint32_t owner) {
    // All nonzero words select the owner flag, even when bit zero is clear.
    return command | (owner != 0 ? 0x8000 : 0);
}

void enqueue(SwapCtx &x, ActionPacket packet, uint32_t scratchResult) {
    x.c->r[2] = scratchResult;
    x.ret(contextCall(x, fn::EnqueuePacket, packet.header, packet.first, packet.second, packet.third));
}

void enqueueCommand2F(SwapCtx &x) {
    const auto header = ownedHeader(0x2F, x.arg(0));
    enqueue(x, {header, lowHalf(x.arg(1)), 1, 0}, header);
}

void enqueueCommand33(SwapCtx &x) {
    const auto header = ownedHeader(0x33, x.arg(0));
    enqueue(x, {header, 13, lowHalf(x.arg(2)), lowHalf(x.arg(1))}, header);
}

// The two 0x29 entry points share this layout.
void enqueueCommand29(SwapCtx &x) {
    const auto header = ownedHeader(0x29, x.arg(0));
    enqueue(x, {header, lowHalf(x.arg(1)), 0, 0}, header);
}

void enqueueCommand3A(SwapCtx &x) {
    const auto header = ownedHeader(0x3A, x.arg(0));
    const auto taggedByte = lowHalf(0x100u | (x.arg(1) & 0xFFu));
    const uint32_t payload = x.arg(2);
    enqueue(x, {header, taggedByte, lowHalf(payload), lowHalf(payload >> 16)}, lowHalf(payload));
}

// 0x3F carries the owner in both payload words. Its header stays unflagged.
void enqueueCommand3F(SwapCtx &x) {
    const uint32_t ownerBit = x.arg(0) & 1u;
    const uint32_t shiftedValue = (x.arg(1) & 0x3FFu) << 6;
    const auto first = lowHalf(shiftedValue | 0x1Eu | ownerBit);
    const auto second = lowHalf(0x5Cu | ownerBit);
    x.c->r[3] = shiftedValue;
    enqueue(x, {0x3F, first, second, 0}, second);
}

// Raw entry points bypass packet encoding and preserve full-width arguments.
void forwardToEnqueue(SwapCtx &x) { x.ret(next_callbacks::call(x, fn::EnqueuePacket)); }
void forwardToEndpoint(SwapCtx &x) { x.ret(next_callbacks::call(x, fn::PacketEndpoint)); }

// clang-format off
SwapReg r2F({"libduel_eng.EnqueueCommand2F","libduel_eng",offsetOf(0x09F28A68),enqueueCommand2F});
SwapReg r33({"libduel_eng.EnqueueCommand33","libduel_eng",offsetOf(0x09F2AF2C),enqueueCommand33});
SwapReg r3F({"libduel_eng.EnqueueCommand3F","libduel_eng",offsetOf(0x09F2F984),enqueueCommand3F});
SwapReg r29a({"libduel_eng.EnqueueCommand29A","libduel_eng",offsetOf(0x09F2FDF0),enqueueCommand29});
SwapReg r29b({"libduel_eng.EnqueueCommand29B","libduel_eng",offsetOf(0x09F2FE14),enqueueCommand29});
SwapReg r3A({"libduel_eng.EnqueueCommand3A","libduel_eng",offsetOf(0x09F3068C),enqueueCommand3A});
SwapReg rFwdQueue({"libduel_eng.ForwardToEnqueuePacket","libduel_eng",offsetOf(0x09F622B4),forwardToEnqueue});
SwapReg rFwdEndpoint({"libduel_eng.ForwardToPacketEndpoint","libduel_eng",offsetOf(0x09F622BC),forwardToEndpoint});
// clang-format on
} // namespace
