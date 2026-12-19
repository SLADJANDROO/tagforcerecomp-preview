/* EU candidate selection initialization and native request publication. */
#include "effect_context.h"

namespace {
using namespace duel_eng;
constexpr const char *MODULE = "libduel_eng";
constexpr uint32_t kSideModes = 0x10C088, kCurrentSide = 0x111C60, kDeferredEnabled = 0x111C7C;
constexpr uint32_t kSelectionOwner = 0x10D8DC, kSelectionKind = 0x10D8E0, kSelectionCursor = 0x10D8E4;
constexpr uint32_t kCandidateDescriptors = 0x10D8EC, kCandidateMetadata = 0x10E0EC;
constexpr uint32_t kResetCandidates = 0xB8BC8, kReadSelectionState = 0x47280;
constexpr uint32_t kHostCall = 0xF7588;
constexpr uint32_t kPacketStorage = 0x10D0C8, kPacketCount = 0x10D8C8, kPacketEndpoint = 0xF7468;
constexpr uint32_t kPacketCapacity = 256;
constexpr uint32_t kBlock = 0x10CFB4, kDepth = 0x10CFA8, kEpoch = 0x10CFAC, kPending = 0x10CFB0;
constexpr uint32_t kCodes = 0x10CFB8, kPayloads = 0x10CFD8, kNotificationCapacity = 32;
constexpr uint32_t kNotificationCursor = 0x10D05C, kNotificationSide = 0x10D060;
constexpr uint32_t kScheduler = 0x10D064, kNotificationAux = 0x10D068;
constexpr uint32_t kDeferredCommand = 0xEFA80;

struct ActionPacket { uint16_t command, first, second, third; };
static_assert(sizeof(ActionPacket) == 8, "native action packet layout");
struct DeferredNotification { uint16_t code, low, high; };
static_assert(sizeof(DeferredNotification) == 6, "native notification payload layout");

/* Initialize only the native bounded regions. Preserve dispatch gaps 39 and 73,
 * and signed comparisons on the selection kind. */
void swap_InitializeNativeCandidateSelection(SwapCtx &x) {
    const uint32_t owner = x.arg(0), kind = x.arg(1), first = x.arg(2), second = x.arg(3);
    GuestStack frame(x, 32);
    x.at<uint32_t>(x.addr(kSelectionOwner)) = owner;
    x.at<uint32_t>(x.addr(kSelectionKind)) = kind;
    x.at<uint32_t>(x.addr(kSelectionCursor)) = 0;
    x.ret((x.addr(kSelectionCursor)+0x8000u)&0xFFFF0000u);
    contextCall(x, context_fn::ClearBytes, x.addr(kCandidateDescriptors), 512, first, second);
    contextCall(x, context_fn::ClearBytes, x.addr(kCandidateMetadata), 256, x.arg(2), x.arg(3));
    contextCall(x, kResetCandidates, owner, first, second, x.arg(3));
    const int32_t mode = static_cast<int32_t>(kind);
    if (mode < 6 || x.at<uint32_t>(x.addr(kSideModes)+4u*owner) != 1) {
        contextCall(x, kHostCall, 50, owner, kind, 0);
    } else if (mode == 6 || mode == 74) {
        contextCall(x, 0x5A18, owner, first, second, x.arg(3));
    } else if ((mode >= 7 && mode <= 38) || (mode >= 40 && mode <= 72)) {
        // Modes 39 and 73 intentionally stop after candidate initialization.
        const uint32_t selector = mode <= 38 ? 0x5AB0 : 0x5B6C;
        const uint32_t state = contextCall(x, kReadSelectionState, 1, x.arg(1), x.arg(2), x.arg(3));
        contextCall(x, selector, owner, first, second, state);
    } else if (mode >= 75) {
        contextCall(x, 0x5C68, owner, first, x.arg(2), x.arg(3));
    }
}
SwapReg reg_InitializeNativeCandidateSelection({"libduel_eng.InitializeNativeCandidateSelection", MODULE,
    0x470F0, swap_InitializeNativeCandidateSelection});

/* Reject mode 3 or unsigned count >=256. Store all four halfwords before
 * the native endpoint, then reload the count for the post-call increment. */
void swap_EnqueueNativeActionPacket(SwapCtx &x) {
    const uint32_t command = x.arg(0), first = x.arg(1), second = x.arg(2), third = x.arg(3);
    GuestStack frame(x, 16);
    const uint32_t mode = x.at<uint32_t>(x.addr(kSideModes));
    if (mode == 3) return;
    x.c->r[8] = mode; // native t0/a4 carries the mode into the endpoint
    auto &count = x.at<uint32_t>(x.addr(kPacketCount));
    if (count >= kPacketCapacity) return;
    const uint32_t packet = x.addr(kPacketStorage) + count*sizeof(ActionPacket);
    x.at<ActionPacket>(packet) = {uint16_t(command), uint16_t(first), uint16_t(second), uint16_t(third)};
    x.ret(packet-8);
    contextCall(x, kPacketEndpoint, packet, first, second, third);
    ++count;
}
SwapReg reg_EnqueueNativeActionPacket({"libduel_eng.EnqueueNativeActionPacket", MODULE,
    0xCD700, swap_EnqueueNativeActionPacket});

/* Unlike the batch boundaries, deferred publication is tested BEFORE the
 * local block gate. Local saturation overwrites slot 31, not a ring. */
void swap_PublishNativeNotification(SwapCtx &x) {
    const uint32_t code = x.arg(0), payload = x.arg(1);
    GuestStack frame(x, 32);
    if (x.at<uint32_t>(x.addr(kDeferredEnabled)) &&
        x.at<uint32_t>(x.addr(kSideModes)+4u*x.at<uint32_t>(x.addr(kCurrentSide))) == 2) {
        const uint32_t buffer = frame.addr()+24;
        x.at<DeferredNotification>(buffer) = {uint16_t(code), uint16_t(payload), uint16_t(payload>>16)};
        x.ret(payload>>16);
        contextCall(x, kDeferredCommand, 9, 0xFFFFFFFFu, buffer, sizeof(DeferredNotification));
        return;
    }
    if (x.at<uint32_t>(x.addr(kBlock))) return;
    auto &count = x.at<uint32_t>(x.addr(kPending));
    if (x.at<uint32_t>(x.addr(kDepth))) {
        // A full batch replaces its last entry. Preserve unsigned wrap.
        const uint32_t next = count + 1u;
        count = next <= kNotificationCapacity ? next : kNotificationCapacity;
        x.at<uint8_t>(x.addr(kCodes) + (count - 1u)) = uint8_t(code);
        x.at<uint32_t>(x.addr(kPayloads) + 4u * (count - 1u)) = payload;
    } else {
        count = 1;
        x.at<uint8_t>(x.addr(kCodes)) = uint8_t(code);
        ++x.at<uint32_t>(x.addr(kEpoch));
        x.at<uint32_t>(x.addr(kPayloads)) = payload;
    }
    const uint32_t side = x.at<uint32_t>(x.addr(kCurrentSide));
    x.at<uint32_t>(x.addr(kNotificationSide)) = side;
    x.at<uint32_t>(x.addr(kNotificationCursor)) = 0;
    x.at<uint32_t>(x.addr(kScheduler)) = 1;
    x.at<uint32_t>(x.addr(kNotificationAux)) = 0;
    const uint32_t type = uint16_t(code);
    if (type == 3 || type == 4 || type == 23)
        x.at<uint32_t>(x.addr(kNotificationSide)) = 1u-side;
}
SwapReg reg_PublishNativeNotification({"libduel_eng.PublishNativeNotification", MODULE,
    0xA9E94, swap_PublishNativeNotification});
} // namespace
