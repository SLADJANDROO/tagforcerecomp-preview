/* Native selection callbacks. Numeric modes and IDs retain their observed meaning only. */
#include "native_adapter_helpers.h"
namespace {
using namespace duel_eng;
using namespace duel_eng::native_adapter;
constexpr const char *MODULE = "libduel_eng";
constexpr uint32_t kSelectAlternate = 0xA4764, kSelect13 = 0xA622C;
constexpr uint32_t kBattleSide = 0x10C5A4, kBattleSlot = 0x10C5C0;
uint32_t sourceZone(SwapCtx &x) { return (x.at<uint16_t>(x.arg(0)+2)>>1)&31u; }
void callSelection(SwapCtx &x, uint32_t fn, uint32_t nativeR2) {
    x.ret(nativeR2);
    x.ret(contextCall(x, fn, x.arg(0), x.arg(1), x.arg(2), x.arg(3)));
}

void swap_SelectIfModeNonzero(SwapCtx &x) { selectFieldForMode(x, 0); }

void swap_SelectIfMode2(SwapCtx &x) { selectFieldForMode(x, 2); }

void selectUnlessEvent(SwapCtx &x, uint32_t excludedEvent, uint32_t selector) {
    GuestStack frame(x, 16);
    const uint32_t event = (x.at<uint16_t>(x.arg(0) + 2) >> 6) & 63u;
    if (event == excludedEvent)
        x.ret(1);
    else
        callSelection(x, selector, excludedEvent);
}

void swap_SelectUnlessSource13(SwapCtx &x) { selectUnlessEvent(x, 13, kSelect13); }

void swap_SelectUnlessSource2(SwapCtx &x) { selectUnlessEvent(x, 2, kSelectAlternate); }

void swap_SelectIfMonsterSource(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t zone = sourceZone(x);
    if (zone<5) callSelection(x, kSelectAlternate, zone); else x.ret(1);
}

void swap_QueueSourceCard(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t context = x.arg(0), source = x.at<uint8_t>(context+2), id = x.at<uint16_t>(context);
    x.ret(source); contextCall(x, 0xBD268, source&1u, id, x.arg(2), x.arg(3)); x.ret(1);
}
/* Temporarily substitute the source ID for the native callback, then write
 * the fixed post-call ID. Do not restore an unrelated incoming ID. */
void swap_ResolveAs183E(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t context = x.arg(0), id = x.at<uint16_t>(x.arg(1));
    x.at<uint16_t>(context)=uint16_t(id); x.ret(id);
    contextCall(x, 0x496C4, context, x.arg(1), x.arg(2), x.arg(3));
    x.at<uint16_t>(context)=0x183E;
}
template<uint32_t Fn> void appendBattleCoordinate(SwapCtx &x) {
    GuestStack frame(x, 16);
    const uint32_t side = x.at<uint32_t>(x.addr(kBattleSide)), slot = x.at<uint32_t>(x.addr(kBattleSlot));
    x.ret((x.addr(kBattleSlot)+0x8000u)&0xFFFF0000u);
    contextCall(x, Fn, x.arg(0), side, slot, x.arg(3)); x.ret(1);
}
SwapReg reg_SelectIfNonzero({"libduel_eng.SelectFieldIfModeNonzero", MODULE, 0xA8974, swap_SelectIfModeNonzero});
SwapReg reg_QueueSourceCard({"libduel_eng.QueueSourceCardId", MODULE, 0xA8C30, swap_QueueSourceCard});
SwapReg reg_Resolve183E({"libduel_eng.ResolveWithSourceIdThen183E", MODULE, 0xA9214, swap_ResolveAs183E});
SwapReg reg_SelectUnless2({"libduel_eng.SelectAlternateUnlessEvent2", MODULE, 0xA92B8, swap_SelectUnlessSource2});
SwapReg reg_AppendBattle({"libduel_eng.AppendAlternateBattleCoordinate", MODULE, 0xA98B4, appendBattleCoordinate<kAppendCoordinate>});
SwapReg reg_AppendPayload({"libduel_eng.AppendPayloadCoordinateAtA9B98", MODULE, 0xA9B98, payloadCoordinate<false>});
SwapReg reg_PersistBattle({"libduel_eng.PersistAlternateBattleCoordinate", MODULE, 0xA9E68, appendBattleCoordinate<kPersistCoordinate>});
SwapReg reg_SelectUnless13({"libduel_eng.SelectUnlessEvent13", MODULE, 0xA7F7C, swap_SelectUnlessSource13});
SwapReg reg_SelectIfMode2({"libduel_eng.SelectFieldIfMode2", MODULE, 0xA7FB0, swap_SelectIfMode2});
SwapReg reg_SelectMonsterSource({"libduel_eng.SelectAlternateIfMonsterSource", MODULE, 0xA8448, swap_SelectIfMonsterSource});
}
