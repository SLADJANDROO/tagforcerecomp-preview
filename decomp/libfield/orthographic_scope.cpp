/* libfield: the temporary 2D projection used while drawing map characters. */
#include "../common/swap.h"
#include "field_engine.h"
#include "field_data.h"
#include "field_functions.h"

#define MODULE "libfield"

namespace {
using namespace field;

enum MatrixStack : uint32_t { kProjectionStack = 0, kViewStack = 1, kWorldStack = 2 };
constexpr float kLeft = -240.0f, kRight = 240.0f, kBottom = -136.0f, kTop = 136.0f;
constexpr float kNearPlane = -10000.0f, kFarPlane = 10000.0f;

/* FUN_091c7014: save each matrix stack, then install the field's 480 x 272 orthographic view. */
void swap_BeginOrthographicScope(SwapCtx &x) {
    x.callNid(engine::nid::MatrixMode, kProjectionStack);
    x.callNid(engine::nid::PushMatrix);
    x.callNid(engine::nid::LoadIdentity);
    x.c->f[12].f = kLeft;
    x.c->f[13].f = kRight;
    x.c->f[14].f = kBottom;
    x.c->f[15].f = kTop;
    x.c->f[16].f = kNearPlane;
    x.c->f[17].f = kFarPlane;
    x.callNid(engine::nid::Ortho);

    x.callNid(engine::nid::MatrixMode, kViewStack);
    x.callNid(engine::nid::PushMatrix);
    x.callNid(engine::nid::LoadIdentity);
    x.callNid(engine::nid::MatrixMode, kWorldStack);
    x.callNid(engine::nid::PushMatrix);
    x.ret(x.callNid(engine::nid::LoadIdentity));
}
SwapReg reg_BeginOrthographicScope({"libfield.BeginOrthographicScope", MODULE, offsetOf(0x091C7014), swap_BeginOrthographicScope});

/* FUN_091c70ac: restore the three matrix stacks in reverse order. */
void swap_EndOrthographicScope(SwapCtx &x) {
    x.callNid(engine::nid::MatrixMode, kWorldStack);
    x.callNid(engine::nid::PopMatrix);
    x.callNid(engine::nid::MatrixMode, kViewStack);
    x.callNid(engine::nid::PopMatrix);
    x.callNid(engine::nid::MatrixMode, kProjectionStack);
    x.ret(x.callNid(engine::nid::PopMatrix));
}
SwapReg reg_EndOrthographicScope({"libfield.EndOrthographicScope", MODULE, offsetOf(0x091C70AC), swap_EndOrthographicScope});

}  // namespace
