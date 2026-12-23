/* The duel manager's cut-in attribute and visibility controls. */
#include "../common/ehsys.h"
#include "../common/swap.h"

#define MODULE "libduel_mgr"

namespace {

constexpr uint32_t kModuleBase = 0x08EFCA00;
constexpr uint32_t off(uint32_t address) { return address - kModuleBase; }

/* FUN_08efebdc writes the mapped cut-in value into the first manager event record. */
constexpr uint32_t kCutinAttributeField = 0x09A148CE;
constexpr uint32_t kCutinAttributeNid = 0xFCB00A02;

/* libduel_draw exports these two commentary flag helpers by NID. */
constexpr uint32_t kGetCutinVisibilityNid = 0x48A690B3;
constexpr uint32_t kSetCutinVisibilityNid = 0x35284271;
constexpr uint32_t kDuelDrawFlagsWord = 0x09E4CAE4;

void cutinAttributeRegions(SwapCtx &, Regions &out) {
    out.push_back({kCutinAttributeField, sizeof(uint16_t)});
}

void cutinVisibilityRegions(SwapCtx &, Regions &out) {
    out.push_back({kDuelDrawFlagsWord, sizeof(uint32_t)});
}

void swap_SetCutinAttribute(SwapCtx &x) {
    const uint32_t selection = x.arg(0) & 0xFFFFu;
    x.c->r[4] = selection;
    const uint32_t kind = x.callNidKeepRegs(kCutinAttributeNid);

    const uint16_t mapped = kind == 14 ? 9 : kind == 13 ? 8 : 7;
    x.at<uint16_t>(kCutinAttributeField) = mapped;
    x.ret(kind);
}
SwapReg reg_SetCutinAttribute({"libduel_mgr.SetCutinAttribute", MODULE, off(0x08EFEBdc),
                               swap_SetCutinAttribute, false, cutinAttributeRegions});

void swap_CutinsAreOff(SwapCtx &x) {
    const uint32_t duelState = x.callNid(ehsys::nid::GetDuelGameState);
    if (x.callNid(ehsys::nid::GetNetworkScene) != 0) {
        x.ret(1);
        return;
    }

    if (x.callNid(ehsys::nid::GetDuelOption) == 0) {
        x.ret(1);
        return;
    }

    const uint8_t cutinMode = x.at<uint8_t>(duelState + 280u);
    x.ret(cutinMode == 2 || cutinMode == 3 ? 1 : 0);
}
SwapReg reg_CutinsAreOff({"libduel_mgr.CutinsAreOff", MODULE, off(0x08EFF020),
                          swap_CutinsAreOff, true});

void swap_SetCutinShown(SwapCtx &x) {
    const uint32_t requested = x.arg(0);
    const uint32_t current = x.callNid(kGetCutinVisibilityNid);
    if (current == requested) {
        x.ret(current);
        return;
    }

    x.ret(x.callNid(kSetCutinVisibilityNid, requested));
}
SwapReg reg_SetCutinShown({"libduel_mgr.SetCutinShown", MODULE, off(0x08EFF0E4),
                           swap_SetCutinShown, false, cutinVisibilityRegions});

}  // namespace
