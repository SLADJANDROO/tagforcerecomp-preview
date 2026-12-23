#include "../common/swap.h"
#include "../common/ehsys.h"
#include "story_data.h"
#include <stddef.h>
#include <stdint.h>

#define MODULE "libstory"

namespace {
using namespace story;

constexpr uint32_t kLessonDuelStageSource = 0x091C3D64;
constexpr uint32_t kLessonDuelStackBytes = 0x760;
constexpr uint32_t kLessonDuelSetupBytes = 0x750;
constexpr uint32_t kLessonDuelSetupOffset = 16;
constexpr uint8_t kLessonDuelKind = 2;
constexpr uint8_t kAlternateLessonDuelKind = 3;

/* PrepareDuel receives this 0x750-byte block. These lesson routines set only the start kind and stage. */
struct LessonDuelSetup {
    uint8_t unknown000[0x118];
    uint8_t kind;             /* +0x118: 2 for the regular lesson duel, 3 for the alternate lesson duel */
    uint8_t ruleA;
    uint8_t ruleB;
    uint8_t stage;            /* +0x11B: low byte copied from the story's duel-stage source */
    uint8_t unknown11C[0x750 - 0x11C];
};
static_assert(sizeof(LessonDuelSetup) == kLessonDuelSetupBytes, "LessonDuelSetup layout");
static_assert(offsetof(LessonDuelSetup, kind) == 0x118 && offsetof(LessonDuelSetup, stage) == 0x11B, "LessonDuelSetup fields");

void startLessonDuel(SwapCtx &x, uint8_t kind) {
    GuestStack frame(x, kLessonDuelStackBytes);
    const uint32_t settingsAddress = frame.addr() + kLessonDuelSetupOffset;
    /* The generated code sets only r4-r6 here; preserve r7-r11 for PrepareDuel. */
    x.c->r[4] = settingsAddress;
    x.c->r[5] = 0;
    x.c->r[6] = kLessonDuelSetupBytes;
    x.callNidKeepRegs(ehsys::nid::MemSet);

    LessonDuelSetup &settings = x.at<LessonDuelSetup>(settingsAddress);
    x.c->r[2] = kind;
    settings.kind = (uint8_t)x.c->r[2];
    x.c->r[2] = datum<uint32_t>(x, kLessonDuelStageSource);
    settings.stage = (uint8_t)x.c->r[2];

    x.c->r[4] = settingsAddress;
    x.callNidKeepRegs(ehsys::nid::PrepareDuel);
}

void swap_StartLessonDuel(SwapCtx &x) { startLessonDuel(x, kLessonDuelKind); }
SwapReg reg_StartLessonDuel({"libstory.StartLessonDuel", MODULE, offsetOf(0x08F0EF0C), swap_StartLessonDuel});

void swap_StartAlternateLessonDuel(SwapCtx &x) { startLessonDuel(x, kAlternateLessonDuelKind); }
SwapReg reg_StartAlternateLessonDuel({"libstory.StartAlternateLessonDuel", MODULE, offsetOf(0x08F0EF4C), swap_StartAlternateLessonDuel});

}  // namespace
