/* Native coordinate forwarding and selection wrappers. */
#include "native_adapter_helpers.h"
namespace {
using namespace duel_eng;
using namespace duel_eng::native_adapter;
constexpr const char *MODULE = "libduel_eng";
void swap_SelectIfMode1(SwapCtx &x) { selectFieldForMode(x, 1); }

void swap_AppendHandCandidate(SwapCtx &x) {
    x.ret(contextCall(x, 0xB88B4, x.arg(0), 11, x.arg(2), x.arg(3)));
}

void swap_ForwardBE2B8(SwapCtx &x) {
    x.ret(contextCall(x, 0xBE2B8, x.arg(0), x.arg(1), 1, x.arg(3)));
}
template<uint32_t Mode> void forwardBEC04(SwapCtx &x) {
    x.ret(contextCall(x, 0xBEC04, x.arg(0), x.arg(1), x.arg(2), Mode));
}

void swap_ForwardContextCardAndSide(SwapCtx &x) {
    const uint32_t context = x.arg(0);
    const uint32_t owner = x.at<uint8_t>(context + 2) & 1u;
    const uint32_t cardId = x.at<uint16_t>(context);
    const uint32_t side = x.arg(1);
    x.ret(owner);
    x.ret(x.callLocal(0xC2060, side, x.arg(2), x.arg(3), cardId, side != owner, x.arg(5), x.arg(6), x.arg(7)));
}
SwapReg reg_AppendPayload({"libduel_eng.AppendPayloadCoordinateAtA847C", MODULE, 0xA847C, payloadCoordinate<false>});
SwapReg reg_ResetPersist({"libduel_eng.ResetAndPersistPayloadCoordinate", MODULE, 0xA56D8, payloadCoordinate<true>});
SwapReg reg_SelectMode1({"libduel_eng.SelectFieldIfMode1", MODULE, 0xA6978, swap_SelectIfMode1});
SwapReg reg_AppendHandCandidate({"libduel_eng.AppendHandCandidate", MODULE, 0xB632C, swap_AppendHandCandidate});
SwapReg reg_ForwardBE2B8({"libduel_eng.ForwardBE2B8Flag1", MODULE, 0xBEBFC, swap_ForwardBE2B8});
SwapReg reg_ForwardBEC04Mode0({"libduel_eng.ForwardBEC04Mode0", MODULE, 0xBEFEC, forwardBEC04<0>});
SwapReg reg_ForwardBEC04Mode1({"libduel_eng.ForwardBEC04Mode1", MODULE, 0xBEFF4, forwardBEC04<1>});
SwapReg reg_ForwardContextCardAndSide({"libduel_eng.ForwardContextCardAndSide", MODULE, 0xC2038, swap_ForwardContextCardAndSide});
}
