/* libtutoriallist swaps: the drawing routines of the Tutorial list screen, built from sprites of one texture. */
#include "tutoriallist.h"
#include <algorithm>

using namespace libtutoriallist;

/* The sprite and sprite-size calls, as the drawing routines make them: the list handle comes back in v0 from each call and goes
 * into a0 of the next. */
static void spriteSize(SwapCtx &x, uint32_t a1v, uint32_t a2v, uint32_t a3v, uint32_t t0v, uint32_t returnSite) {
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = a1v;
    x.c->r[a2] = a2v;
    x.c->r[a3] = a3v;
    x.c->r[t0] = t0v;
    callImport(x, nid::SetSpriteSize, returnSite);
}
static void sprite(SwapCtx &x, uint32_t left, uint32_t top, uint32_t sourceX, uint32_t sourceY, uint32_t returnSite) {
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = left;
    x.c->r[a2] = top;
    x.c->r[a3] = 0;
    x.c->r[t0] = sourceX;
    x.c->r[t1] = sourceY;
    x.c->r[t2] = 0;
    x.c->r[t3] = 0;
    callImport(x, nid::DrawSprite, returnSite);
}

/* FUN_08efd9f0(list, x, y, width, height): draws a panel from the texture that key 0x1003 names: nine tiles, 6x6 corners and
 * edges stretched between them. Returns the list unchanged when the texture is missing, otherwise the result of the last tile. */
static void swap_DrawEntryPanel(SwapCtx &x) {
    CallbackFrame<6, 0x20, 0x1C> frame(x);
    x.c->r[s0] = x.arg(0);
    x.c->r[s4] = x.arg(1);
    x.c->r[s3] = x.arg(2);
    x.c->r[s2] = x.arg(3);
    x.c->r[s1] = x.arg(4);
    x.c->r[a0] = kTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efda2c);
    if (x.c->r[v0] == 0) { x.ret(x.c->r[s0]); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = x.c->r[v0];
    x.c->r[s0] = callImport(x, nid::BindTexture, 0x08efda44);
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = 0xFFFFFFFFu;
    callImport(x, nid::SetColor, 0x08efda54);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callImport(x, nid::SetTextureFilter, 0x08efda64);
    spriteSize(x, 6, 6, 6, 6, 0x08efda7c);                                  /* the four corners */
    sprite(x, x.c->r[s4], x.c->r[s3], 0x19, 0x2F, 0x08efdaa0);
    x.c->r[v1] = x.c->r[s3] + x.c->r[s1];
    x.c->r[s0] = x.c->r[v1] - 6;
    sprite(x, x.c->r[s4], x.c->r[s0], 0x19, 0x3A, 0x08efdacc);
    spriteSize(x, 6, 6, 6, 6, 0x08efdae4);
    x.c->r[v1] = x.c->r[s4] + x.c->r[s2];
    x.c->r[s5] = x.c->r[v1] - 6;
    sprite(x, x.c->r[s5], x.c->r[s3], 0x24, 0x2F, 0x08efdb10);
    sprite(x, x.c->r[s5], x.c->r[s0], 0x24, 0x3A, 0x08efdb34);
    spriteSize(x, 1, 6, x.c->r[s2] - 0xC, 6, 0x08efdb4c);                   /* the top and bottom edges */
    sprite(x, x.c->r[s4] + 6, x.c->r[s3], 0x1F, 0x2F, 0x08efdb70);
    sprite(x, x.c->r[s4] + 6, x.c->r[s0], 0x1F, 0x3A, 0x08efdb94);
    spriteSize(x, 6, 1, 6, x.c->r[s1] - 0xC, 0x08efdbac);                   /* the left and right edges */
    sprite(x, x.c->r[s4], x.c->r[s3] + 6, 0x19, 0x35, 0x08efdbd0);
    sprite(x, x.c->r[s5], x.c->r[s3] + 6, 0x24, 0x35, 0x08efdbf4);
    spriteSize(x, 1, 1, x.c->r[s2] - 0xC, x.c->r[s1] - 0xC, 0x08efdc0c);   /* the middle */
    sprite(x, x.c->r[s4] + 6, x.c->r[s3] + 6, 0x1F, 0x35, 0x08efdc30);
}
static SwapReg reg_DrawEntryPanel({"libtutoriallist.DrawEntryPanel", MODULE, fn::DrawEntryPanel, swap_DrawEntryPanel});

/* FUN_08efdc54(list, x, y, width, height): draws the cursor frame around a rectangle from the texture that key 0x1003 names:
 * eight tiles whose corners move by one pixel with bit 3 of the frame counter's first word, so the frame pulses. Returns the
 * list unchanged when the texture is missing, otherwise the result of the last tile. */
static void swap_DrawCursorFrame(SwapCtx &x) {
    WideFrame frame(x, 0x40, 8);
    const uint32_t widthSlot = frame.sp() + 0x3C;
    x.c->r[s2] = x.arg(0);
    x.c->r[s5] = x.arg(1);
    x.c->r[s4] = x.arg(2);
    x.at<uint32_t>(widthSlot) = x.arg(3);
    x.c->r[30] = x.arg(4);
    x.c->r[a0] = kTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efdc9c);
    x.c->r[s0] = x.c->r[v0];
    if (x.c->r[s0] == 0) { x.ret(x.c->r[s2]); return; }
    const uint32_t graphicsState = callImport(x, nid::FrameCounter, 0x08efdcb8);
    x.c->r[v0] = x.at<uint32_t>(graphicsState);
    x.c->r[a0] = x.c->r[s2];
    x.c->r[a1] = 0xFFFFFFFFu;
    x.c->r[v0] = (x.c->r[v0] >> 3) & 1;
    x.c->r[s1] = x.c->r[v0] << 1;
    x.c->r[s2] = callImport(x, nid::SetColor, 0x08efdcd0);
    x.c->r[a0] = x.c->r[s2];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callImport(x, nid::SetTextureFilter, 0x08efdce4);
    x.c->r[a1] = x.c->r[s0];
    x.c->r[a0] = x.c->r[v0];
    callImport(x, nid::BindTexture, 0x08efdcf0);
    spriteSize(x, 6, 6, 6, 6, 0x08efdd08);
    const uint32_t pulse = x.c->r[s1] >> 1, fp = x.c->r[30];
    x.c->r[s0] = pulse;
    x.c->r[v1] = x.c->r[s4] - 4;
    x.c->r[s3] = x.c->r[v1] - pulse;
    x.c->r[v1] = x.c->r[s5] - 4;
    x.c->r[s2] = x.c->r[v1] - pulse;
    sprite(x, x.c->r[s2], x.c->r[s3], 0x19, 0x14, 0x08efdd4c);                 /* top left */
    x.c->r[v1] = x.at<uint32_t>(widthSlot);
    x.c->r[v1] = x.c->r[s5] + x.c->r[v1] - 2;
    x.c->r[s7] = pulse + x.c->r[v1];
    sprite(x, x.c->r[s7], x.c->r[s3], 0x28, 0x14, 0x08efdd80);                 /* top right */
    x.c->r[v1] = x.c->r[s4] + fp - 2;
    x.c->r[s6] = pulse + x.c->r[v1];
    sprite(x, x.c->r[s2], x.c->r[s6], 0x19, 0x29, 0x08efddb0);                 /* bottom left */
    sprite(x, x.c->r[s7], x.c->r[s6], 0x28, 0x29, 0x08efddd4);                 /* bottom right */
    x.c->r[v1] = fp + x.c->r[s1];
    spriteSize(x, 6, 1, 6, x.c->r[v1] - 4, 0x08efddf0);                        /* left and right edges */
    x.c->r[v1] = x.c->r[s4] + 2;
    x.c->r[s4] = x.c->r[v1] - pulse;
    sprite(x, x.c->r[s2], x.c->r[s4], 0x19, 0x1A, 0x08efde1c);
    sprite(x, x.c->r[s7], x.c->r[s4], 0x28, 0x1A, 0x08efde40);
    x.c->r[v1] = x.at<uint32_t>(widthSlot);
    x.c->r[v1] = x.c->r[v1] + x.c->r[s1];
    spriteSize(x, 1, 6, x.c->r[v1] - 4, 6, 0x08efde60);                        /* top and bottom edges */
    x.c->r[v1] = x.c->r[s5] + 2;
    x.c->r[s0] = x.c->r[v1] - x.c->r[s0];
    sprite(x, x.c->r[s0], x.c->r[s3], 0x1F, 0x14, 0x08efde8c);
    sprite(x, x.c->r[s0], x.c->r[s6], 0x1F, 0x29, 0x08efdeb0);
}
static SwapReg reg_DrawCursorFrame({"libtutoriallist.DrawCursorFrame", MODULE, fn::DrawCursorFrame, swap_DrawCursorFrame});

/* FUN_08efdee0(list, x, y, flag, period, enable, solid, time, texture on the stack): draws one 8x8 tile of the texture, as
 * the arrow marks of the scroll bar do: with `solid` first at full colour, and with `enable` once more, on top, whose opacity
 * rises and falls with time: it grows from 0 to full over the first half of every `period` frames and falls back over the
 * second half. `flag == 1` picks the lower tile row (8 pixels down). Returns the result of the last sprite. */
static void swap_DrawFadingTile(SwapCtx &x) {
    CallbackFrame<8, 0x30, 0x2C> frame(x);
    const uint32_t texture = x.at<uint32_t>(x.c->r[29] + 0x30);
    x.c->r[s3] = x.arg(4);
    x.c->r[v1] = x.arg(3) & 0xFF;
    x.c->r[v0] = 1;
    x.c->r[s5] = x.arg(1);
    x.c->r[s4] = x.arg(2);
    x.c->r[s2] = x.arg(5);
    x.c->r[s6] = x.arg(6);
    x.c->r[s7] = x.arg(7);
    x.c->r[s0] = x.c->r[s3] >> 1;
    x.c->r[s1] = x.c->r[v1] == 1 ? 8 : 0;
    x.c->r[a1] = texture;
    x.c->r[v0] = callImport(x, nid::BindTexture, 0x08efdf44);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    x.c->r[v0] = callImport(x, nid::SetTextureFilter, 0x08efdf54);
    if (x.c->r[s6] != 0) {
        x.c->r[a0] = x.c->r[v0];
        x.c->r[a1] = 0xFFFFFFFFu;
        callImport(x, nid::SetColor, 0x08efdf68);
        spriteSize(x, 8, 8, 8, 8, 0x08efdf80);
        sprite(x, x.c->r[s5], x.c->r[s4], 0x2E, x.c->r[s1] + 0x30, 0x08efdfa4);
    }
    if (x.c->r[s2] == 0) return;
    const uint32_t period = x.c->r[s3], time = x.c->r[s7];
    if (period != 0) {
        x.c->lo = time / period;
        x.c->hi = time % period;
    }
    x.c->r[v1] = x.c->hi;
    x.c->r[at] = x.c->r[v1] < x.c->r[s0];
    if (x.c->r[at] == 0) x.c->r[v1] = x.c->r[s3] - x.c->r[v1];
    /* The opacity: the distance from the nearer end of the period over half a period, clamped to 0..1, as a byte. */
    float ratio = static_cast<float>(x.c->r[v1]) / static_cast<float>(x.c->r[s0]);
    if (ratio < 0.0f) ratio = 0.0f;
    if (ratio > 1.0f) ratio = 1.0f;
    const float scaled = 255.0f * ratio;
    const uint32_t alpha = scaled >= 2147483648.0f ? 0x80000000u : static_cast<uint32_t>(static_cast<int32_t>(scaled));
    x.c->r[v1] = 0x00FFFFFFu;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = (alpha << 24) | 0x00FFFFFFu;
    x.c->r[v0] = callImport(x, nid::SetColor, 0x08efe0fc);
    spriteSize(x, 8, 8, 8, 8, 0x08efe114);
    sprite(x, x.c->r[s5], x.c->r[s4], 0x2E, x.c->r[s1], 0x08efe138);
}
static SwapReg reg_DrawFadingTile({"libtutoriallist.DrawFadingTile", MODULE, fn::DrawFadingTile, swap_DrawFadingTile});

/* FUN_08efe164(list, x, y, height, position, visible, total, texture the arrows use...): draws the scroll bar of a column of
 * `total` rows of which `visible` show, from the texture that key 0x1003 names: the track, a thumb whose height is its share
 * of the track (at least 10) and whose place follows `position`, and two arrow marks that blink (DrawFadingTile). Returns the
 * list unchanged when the texture is missing, otherwise the result of the last arrow. */
static void swap_DrawScrollBar(SwapCtx &x) {
    WideFrame frame(x, 0x50, 0x18);
    const uint32_t positionSlot = frame.sp() + 0x4C;
    x.c->r[s7] = x.arg(0);
    x.c->r[s3] = x.arg(3);
    x.c->r[s5] = x.arg(1);
    x.c->r[s4] = x.arg(2);
    x.at<uint32_t>(positionSlot) = x.arg(4);
    x.c->r[s2] = x.arg(5);
    x.c->r[s1] = x.arg(6);
    x.c->r[a0] = kTextureKey;
    x.c->r[30] = x.c->r[s3] - 2;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efe1b8);
    x.c->r[s6] = x.c->r[v0];
    if (x.c->r[s6] == 0) { x.ret(x.c->r[s7]); return; }
    const int32_t visible = static_cast<int32_t>(x.c->r[s2]), total = static_cast<int32_t>(x.c->r[s1]);
    x.c->r[at] = visible < total;
    if (x.c->r[at] != 0) {
        const int32_t track = static_cast<int32_t>(x.c->r[30]);
        const int64_t first = static_cast<int64_t>(visible) * track;
        x.c->hi = static_cast<uint32_t>(first >> 32);
        x.c->lo = static_cast<uint32_t>(first);
        x.c->r[v0] = 10;
        x.c->r[v1] = static_cast<uint32_t>(total - visible);
        divideSigned(x, static_cast<int32_t>(x.c->lo), total);
        x.c->r[a0] = x.c->lo;
        const int32_t thumb = std::max<int32_t>(static_cast<int32_t>(x.c->r[a0]), 10);
        x.c->r[s0] = static_cast<uint32_t>(thumb);
        x.c->r[v0] = x.at<uint32_t>(positionSlot);
        x.c->r[a0] = static_cast<uint32_t>(track - thumb);
        const int64_t second = static_cast<int64_t>(static_cast<int32_t>(x.c->r[v0])) * static_cast<int32_t>(x.c->r[a0]);
        x.c->hi = static_cast<uint32_t>(second >> 32);
        x.c->lo = static_cast<uint32_t>(second);
        x.c->r[a0] = x.c->lo;
        divideSigned(x, static_cast<int32_t>(x.c->lo), static_cast<int32_t>(x.c->r[v1]));
        x.c->r[v0] = static_cast<uint32_t>(track - thumb);
        x.c->r[v1] = x.c->lo;
        x.c->r[v1] = static_cast<uint32_t>(std::max<int32_t>(static_cast<int32_t>(x.c->r[v1]), 0));
        x.c->r[30] = static_cast<uint32_t>(std::min<int32_t>(static_cast<int32_t>(x.c->r[v1]), static_cast<int32_t>(x.c->r[v0])));
    } else {
        x.c->r[s0] = x.c->r[30];
        x.c->r[30] = 0;
    }
    x.c->r[a0] = x.c->r[s7];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    x.c->r[s7] = callImport(x, nid::SetTextureFilter, 0x08efe230);
    x.c->r[a0] = x.c->r[s7];
    x.c->r[a1] = 0xFFFFFFFFu;
    callImport(x, nid::SetColor, 0x08efe240);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = x.c->r[s6];
    callImport(x, nid::BindTexture, 0x08efe24c);
    spriteSize(x, 8, 5, 8, 5, 0x08efe264);                                   /* the track's ends */
    sprite(x, x.c->r[s5], x.c->r[s4], 0x37, 0, 0x08efe288);
    x.c->r[s7] = x.c->r[s4] + x.c->r[s3];
    sprite(x, x.c->r[s5], x.c->r[s7] - 5, 0x37, 0xF, 0x08efe2b0);
    spriteSize(x, 8, 5, 8, x.c->r[s3] - 0xA, 0x08efe2c8);                   /* the track's middle */
    sprite(x, x.c->r[s5], x.c->r[s4] + 5, 0x37, 5, 0x08efe2ec);
    spriteSize(x, 4, 5, 4, 5, 0x08efe304);                                   /* the thumb's ends */
    x.c->r[s3] = x.c->r[s4] + x.c->r[30];
    sprite(x, x.c->r[s5] + 2, x.c->r[s3] + 2, 0x37, 0x28, 0x08efe32c);
    x.c->r[v1] = x.c->r[s3] - 3;
    sprite(x, x.c->r[s5] + 2, x.c->r[s0] + x.c->r[v1], 0x37, 0x37, 0x08efe354);
    spriteSize(x, 4, 5, 4, x.c->r[s0] - 0xA, 0x08efe36c);                   /* the thumb's middle */
    sprite(x, x.c->r[s5] + 2, x.c->r[s3] + 7, 0x37, 0x2D, 0x08efe390);
    /* The two arrows: the graphics state's first two words drive their blinking. */
    x.c->r[s3] = x.c->r[v0];
    callImport(x, nid::FrameCounter, 0x08efe398);
    x.c->r[s0] = x.at<uint32_t>(x.c->r[v0] + 4);
    callImport(x, nid::FrameCounter, 0x08efe3a0);
    x.at<uint32_t>(frame.sp()) = x.c->r[s6];
    x.c->r[v1] = x.at<uint32_t>(positionSlot);
    x.c->r[t3] = x.at<uint32_t>(x.c->r[v0]);
    x.c->r[a2] = x.c->r[s4] - 7;
    x.c->r[a0] = x.c->r[s3];
    x.c->r[t0] = x.c->r[s0];
    x.c->r[t1] = 0 < static_cast<int32_t>(x.c->r[v1]);
    x.c->r[a1] = x.c->r[s5];
    x.c->r[a3] = 0;
    x.c->r[t2] = 1;
    callOwn(x, fn::DrawFadingTile, 0x08efe3cc);
    x.c->r[s3] = x.c->r[v0];
    callImport(x, nid::FrameCounter, 0x08efe3d4);
    x.c->r[s0] = x.at<uint32_t>(x.c->r[v0] + 4);
    callImport(x, nid::FrameCounter, 0x08efe3dc);
    x.c->r[v1] = x.at<uint32_t>(positionSlot);
    x.at<uint32_t>(frame.sp()) = x.c->r[s6];
    x.c->r[a0] = x.c->r[s1] - x.c->r[s2];
    x.c->r[t1] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(x.c->r[a0]);
    x.c->r[a3] = 1;
    x.c->r[t3] = x.at<uint32_t>(x.c->r[v0]);
    x.c->r[a2] = x.c->r[s7] + 2;
    x.c->r[a0] = x.c->r[s3];
    x.c->r[a1] = x.c->r[s5];
    x.c->r[t0] = x.c->r[s0];
    x.c->r[t2] = x.c->r[a3];
    callOwn(x, fn::DrawFadingTile, 0x08efe40c);
}
static SwapReg reg_DrawScrollBar({"libtutoriallist.DrawScrollBar", MODULE, fn::DrawScrollBar, swap_DrawScrollBar});

/* FUN_08efd2f0(list, x, y, width, height): draws the two page tabs in a frame from the texture that key 0x1002 names (the
 * frame's rows come from the page shown), then for each tab its caption: string 2 + the tab number of the table that key 0x1020
 * names, inactive tabs dimmed and clipped (SetScissor) with an icon from the texture of key 0x1003. The first tab takes half
 * of the width and the second the rest. Returns the list unchanged when the frame texture is missing, otherwise the result
 * of the last DisableState. */
static void swap_DrawTabs(SwapCtx &x) {
    WideFrame frame(x, 0x50, 8);
    const uint32_t frameTexture = frame.sp() + 0x4C, iconTexture = frame.sp() + 0x48, currentList = frame.sp() + 0x40,
                   iconX = frame.sp() + 0x44, tabList = frame.sp() + 0x3C;
    x.c->r[s0] = x.arg(0);
    x.c->r[s5] = x.arg(1);
    x.c->r[s4] = x.arg(2);
    x.c->r[30] = x.arg(3);
    x.c->r[s2] = x.arg(4);
    x.c->r[a0] = kTabTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd338);
    x.at<uint32_t>(frameTexture) = x.c->r[v0];
    x.c->r[a0] = kTextureKey;
    x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd344);
    x.at<uint32_t>(iconTexture) = x.c->r[v0];
    x.c->r[v0] = x.at<uint32_t>(frameTexture);
    if (x.c->r[v0] == 0) { x.ret(x.c->r[s0]); return; }
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = x.c->r[v0];
    x.c->r[s0] = callImport(x, nid::BindTexture, 0x08efd364);
    x.c->r[a0] = x.c->r[s0];
    x.c->r[a1] = 0xFFFFFFFFu;
    callImport(x, nid::SetColor, 0x08efd374);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    callImport(x, nid::SetTextureFilter, 0x08efd384);
    x.c->r[v1] = listState(x).flags04;
    x.c->r[a1] = 6;
    x.c->r[a0] = x.c->r[v0];
    x.c->r[v0] = x.c->r[v1] & kPageMask;
    x.c->r[s0] = x.c->r[v0] << 5;
    x.c->r[a2] = x.c->r[a1];
    x.c->r[a3] = x.c->r[a1];
    x.c->r[t0] = x.c->r[a1];
    x.c->r[s1] = x.c->r[s4] + 0xF;
    callImport(x, nid::SetSpriteSize, 0x08efd3b0);
    const uint32_t row = x.c->r[s0];
    sprite(x, x.c->r[s5], x.c->r[s1], 0x40, row, 0x08efd3d4);
    x.c->r[v1] = x.c->r[s4] + x.c->r[s2];
    x.c->r[s3] = x.c->r[v1] - 6;
    sprite(x, x.c->r[s5], x.c->r[s3], 0x40, row + 0xB, 0x08efd400);
    spriteSize(x, 0xE, 6, 0xE, 6, 0x08efd418);
    x.c->r[v1] = x.c->r[s5] + x.c->r[30];
    x.c->r[s6] = x.c->r[v1] - 0xE;
    sprite(x, x.c->r[s6], x.c->r[s1], 0x62, row, 0x08efd444);
    sprite(x, x.c->r[s6], x.c->r[s3], 0x62, row + 0x1A, 0x08efd468);
    spriteSize(x, 1, 6, x.c->r[30] - 0x14, 6, 0x08efd480);
    sprite(x, x.c->r[s5] + 6, x.c->r[s1], 0x46, row, 0x08efd4a4);
    sprite(x, x.c->r[s5] + 6, x.c->r[s3], 0x46, row + 0xB, 0x08efd4c8);
    spriteSize(x, 6, 1, 6, x.c->r[s2] - 0x1B, 0x08efd4e0);
    sprite(x, x.c->r[s5], x.c->r[s1] + 6, 0x40, row + 6, 0x08efd504);
    spriteSize(x, 0xE, 1, 0xE, x.c->r[s2] - 0x1B, 0x08efd51c);
    sprite(x, x.c->r[s6], x.c->r[s1] + 6, 0x62, row + 6, 0x08efd540);
    spriteSize(x, 1, 1, x.c->r[30] - 0x14, x.c->r[s2] - 0x1B, 0x08efd558);
    sprite(x, x.c->r[s5] + 6, x.c->r[s1] + 6, 0x46, row + 6, 0x08efd57c);
    x.c->r[a0] = 0xD;
    x.at<uint32_t>(currentList) = x.c->r[v0];
    x.c->r[a1] = x.c->r[a0];
    callImport(x, nid::SetFontSize, 0x08efd58c);
    x.c->r[s2] = 0;
    x.c->r[s1] = 0;
    x.at<uint32_t>(iconX) = 0;
    do {
        x.c->r[v0] = 2 - x.c->r[s2];
        divideSigned(x, static_cast<int32_t>(x.c->r[30]), static_cast<int32_t>(x.c->r[v0]));
        x.c->r[s6] = 0;
        x.c->r[s0] = x.c->lo;
        x.c->r[30] -= x.c->r[s0];
        x.c->r[s3] = x.c->r[s2] != 0 ? 0x10 : 0;
        x.c->r[v0] = 1;
        x.c->r[s7] = x.c->r[s2] != 1 ? 0x20 : 0x30;
        x.c->r[v0] = listState(x).flags04 & kPageMask;
        if (x.c->r[s2] != x.c->r[v0]) {
            /* An inactive tab: dimmed, its top two pixels clipped. */
            x.c->r[a0] = x.at<uint32_t>(currentList);
            x.c->r[v0] = 0x80FF0000u;
            x.c->r[a1] = 0x80FFFFFFu;
            x.c->r[s3] += 8;
            x.c->r[s7] += 8;
            x.c->r[s6] = 2;
            x.c->r[v0] = callImport(x, nid::SetColor, 0x08efd61c);
            x.at<uint32_t>(tabList) = x.c->r[v0];
            x.c->r[v0] = 0xFF800000u;
            x.c->r[a0] = x.c->r[v0] | 0x8080;
            callImport(x, nid::SetTextColor, 0x08efd62c);
            x.c->r[a0] = x.at<uint32_t>(tabList);
        } else {
            x.c->r[a0] = x.at<uint32_t>(currentList);
            x.c->r[a1] = 0xFFFFFFFFu;
            x.c->r[v0] = callImport(x, nid::SetColor, 0x08efd5f0);
            x.at<uint32_t>(tabList) = x.c->r[v0];
            x.c->r[a0] = 0xFFFFFFFFu;
            callImport(x, nid::SetTextColor, 0x08efd5fc);
            x.c->r[a0] = x.at<uint32_t>(tabList);
        }
        x.c->r[a1] = 0;
        x.c->r[a2] = 0;
        callImport(x, nid::SetTextureFilter, 0x08efd63c);
        x.c->r[a1] = x.at<uint32_t>(frameTexture);
        x.c->r[a0] = x.c->r[v0];
        callImport(x, nid::BindTexture, 0x08efd648);
        spriteSize(x, 8, 0x12, 8, 0x12, 0x08efd660);
        sprite(x, x.c->r[s5], x.c->r[s4], x.c->r[s3], x.c->r[s1], 0x08efd684);
        x.c->r[v1] = x.c->r[s5] + x.c->r[s0];
        sprite(x, x.c->r[v1] - 8, x.c->r[s4], x.c->r[s7], x.c->r[s1], 0x08efd6ac);
        spriteSize(x, 1, 0x12, x.c->r[s0] - 0x10, 0x12, 0x08efd6c4);
        sprite(x, x.c->r[s5] + 8, x.c->r[s4], x.c->r[s3] + 4, x.c->r[s1], 0x08efd6e8);
        x.c->r[v1] = listState(x).flags04 & kPageMask;
        if (x.c->r[s2] != x.c->r[v1]) {
            x.c->r[a2] = x.c->r[s4] + x.c->r[s6];
            x.c->r[a3] = x.c->r[s0] - 8;
            x.c->r[a0] = x.c->r[v0];
            x.c->r[a1] = x.c->r[s5];
            x.c->r[t0] = 0xD;
            x.c->r[v0] = callImport(x, nid::SetScissor, 0x08efd714);
            x.c->r[a0] = x.c->r[v0];
            x.c->r[a1] = 2;
            x.c->r[v0] = callImport(x, nid::EnableState, 0x08efd720);
        }
        x.c->r[v1] = x.at<uint32_t>(iconTexture);
        if (x.c->r[v1] != 0) {
            x.c->r[a0] = x.c->r[v0];
            x.c->r[a1] = x.c->r[v1];
            callImport(x, nid::BindTexture, 0x08efd738);
            x.c->r[a1] = 0x10;
            x.c->r[a0] = x.c->r[v0];
            x.c->r[a2] = 0x10;
            x.c->r[a3] = 0x10;
            x.c->r[t0] = 0x10;
            callImport(x, nid::SetSpriteSize, 0x08efd750);
            x.c->r[t0] = x.at<uint32_t>(iconX);
            x.c->r[v1] = x.c->r[s4] + 2;
            x.c->r[a1] = x.c->r[s5] + 4;
            x.c->r[a2] = x.c->r[v1] + x.c->r[s6];
            x.c->r[a0] = x.c->r[v0];
            x.c->r[a3] = 0;
            x.c->r[t1] = 0;
            x.c->r[t2] = 0;
            x.c->r[t3] = 0;
            callImport(x, nid::DrawSprite, 0x08efd778);
        }
        x.c->r[a0] = x.c->r[v0];
        callImport(x, nid::BeginText, 0x08efd784);
        x.c->r[a0] = kTitleKey;
        x.c->r[v0] = callOwn(x, fn::ResolveKeyedResource, 0x08efd78c);
        x.c->r[a1] = x.c->r[s2] + 2;
        x.c->r[a0] = x.c->r[v0];
        x.c->r[v0] = callImport(x, nid::GetText, 0x08efd798);
        x.c->r[a3] = x.c->r[v0];
        x.c->r[v0] = x.c->r[s5] + 0x14;
        x.c->r[a0] = x.c->r[v0] << 6;
        x.c->r[v0] = x.c->r[s4] + 4;
        x.c->r[v0] += x.c->r[s6];
        x.c->r[a1] = x.c->r[v0] << 6;
        x.c->r[v0] = x.c->r[s0] - 8;
        x.c->r[a2] = x.c->r[v0] << 6;
        callImport(x, nid::DrawText, 0x08efd7bc);
        x.c->r[v0] = callImport(x, nid::EndText, 0x08efd7c4);
        x.c->r[a0] = x.c->r[v0];
        x.c->r[a1] = 2;
        x.c->r[v0] = callImport(x, nid::DisableState, 0x08efd7d0);
        x.c->r[v1] = x.at<uint32_t>(iconX);
        x.c->r[s2] += 1;
        x.c->r[s5] += x.c->r[s0];
        x.c->r[v1] += 0x10;
        x.at<uint32_t>(iconX) = x.c->r[v1];
        x.c->r[v1] = static_cast<int32_t>(x.c->r[s2]) < 2;
        x.at<uint32_t>(currentList) = x.c->r[v0];
        x.c->r[s1] += 0x20;
    } while (x.c->r[v1] != 0);
}
static SwapReg reg_DrawTabs({"libtutoriallist.DrawTabs", MODULE, fn::DrawTabs, swap_DrawTabs});

/* FUN_08efccf4: the module's draw function, called once per frame. Clears the screen in one display list. Unless the screen is
 * closing (phase 4) or still loading (phase 0) it then draws, in a second list: the sprite resource and the title bar, the tabs,
 * a scroll bar sized from the widths of the current page's entries, up to 8 cells of entry rows from the scroll position, and
 * the cursor frame around the entry under the cursor. It ends with a third list that draws the fade. Returns the result of the
 * last list call. */
static void swap_Draw(SwapCtx &x) {
    CallbackFrame<5, 0x30, 0x1C> frame(x);
    ListState &st = listState(x);
    const uint32_t stateBase = x.addr(data::ListState);
    const uint32_t listSlot = x.c->r[29] + 0x2C;
    auto keepList = [&] { x.at<uint32_t>(listSlot) = x.c->r[v0]; };
    auto chain = [&](uint32_t function, uint32_t returnSite) {   /* a list call that takes and returns the list in a0/v0 */
        x.c->r[a0] = x.c->r[v0];
        x.c->r[v0] = callImport(x, function, returnSite);
        keepList();
    };
    x.c->r[a0] = 0;
    x.c->r[a1] = 0;
    x.c->r[v0] = callImport(x, nid::BeginList, 0x08efcd1c);
    keepList();
    x.c->r[a1] = kFadeColor;
    chain(nid::SetClearColor, 0x08efcd2c);
    x.c->r[a1] = 0;
    chain(nid::SetClearDepth, 0x08efcd3c);
    x.c->r[a1] = 0;
    chain(nid::SetClearStencil, 0x08efcd4c);
    x.c->r[a1] = 0x17;
    chain(nid::Clear, 0x08efcd5c);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[v0] = callImport(x, nid::EndList, 0x08efcd68);
    x.c->r[v1] = st.phase;
    x.c->r[a0] = kPhaseClosing;
    if (x.c->r[v1] == kPhaseClosing || x.c->r[v1] == kPhaseLoad) return;
    x.c->r[a1] = 0;
    x.c->r[v0] = callImport(x, nid::BeginList, 0x08efcd8c);
    keepList();
    x.c->r[a1] = 9;
    chain(nid::EnableState, 0x08efcd9c);
    x.c->r[a1] = 4;
    chain(nid::EnableState, 0x08efcdac);
    x.c->r[a1] = 0;
    x.c->r[a2] = 1;
    chain(nid::SetTextureFunction, 0x08efcdc0);
    x.c->r[a1] = 0;
    x.c->r[a2] = 0;
    chain(nid::SetTextureFilter, 0x08efcdd4);
    x.c->r[a1] = 0;
    x.c->r[a2] = 2;
    x.c->r[a3] = 3;
    x.c->r[t0] = 0;
    x.c->r[t1] = 0;
    chain(nid::SetBlend, 0x08efcdf4);
    x.c->r[a1] = 1;
    chain(nid::DisableState, 0x08efce04);
    x.c->r[a0] = x.c->r[v0];
    x.c->r[v0] = callOwn(x, fn::DrawSpriteResource1011, 0x08efce10);
    keepList();
    x.c->r[a0] = x.c->r[v0];
    x.c->r[v0] = callOwn(x, fn::DrawTitleBar, 0x08efce1c);
    keepList();
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0x4B;
    x.c->r[a2] = 0x27;
    x.c->r[a3] = 0x14B;
    x.c->r[t0] = 0xDB;
    x.c->r[v0] = callOwn(x, fn::DrawTabs, 0x08efce38);
    /* The widths of the page's entries: all of them, up to the cursor, and up to the window's first entry. */
    x.c->r[a0] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    x.c->r[a1] = st.flags04;
    keepList();
    x.c->r[t2] = 0;
    const uint32_t page = st.flags04 & kPageMask;
    x.c->r[a2] = page;
    x.c->r[a1] = page << 1;
    x.c->r[a0] = x.at<uint16_t>(stateBase + offsetof(ListState, count) + x.c->r[a1]);
    x.c->r[s4] = 0;
    x.c->r[s3] = 0;
    x.c->r[v1] = 0;
    if (static_cast<int32_t>(x.c->r[a0]) > 0) {
        x.c->r[a0] = x.c->r[a1] + x.c->r[a2];
        x.c->r[t1] = stateBase;
        x.c->r[a0] <<= 4;
        x.c->r[t3] = x.c->r[t1] + x.c->r[a0];
        x.c->r[a0] = x.c->r[t1] + x.c->r[a1];
        x.c->r[t0] = x.at<uint16_t>(x.c->r[a0] + 0x10);
        x.c->r[a3] = x.at<uint16_t>(x.c->r[a0] + 8);
        x.c->r[a1] = kEntryCount;
        x.c->r[a0] = x.at<uint16_t>(x.c->r[a0] + 0xC);
        x.c->r[a2] = x.c->r[a3] + x.c->r[a0];
        do {
            x.c->r[a0] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(x.c->r[t0]);
            x.c->r[a0] = x.c->r[a0] != 0 ? x.at<uint16_t>(x.c->r[t3] + 0x14) : x.c->r[a1];
            x.c->r[a0] <<= 1;
            x.c->r[a0] = x.c->r[t1] + x.c->r[a0];
            x.c->r[a0] = x.at<uint16_t>(x.c->r[a0] + 0x74);
            x.c->r[at] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(x.c->r[a2]);
            x.c->r[t2] += x.c->r[a0];
            if (x.c->r[at] != 0) x.c->r[s3] += x.c->r[a0];
            x.c->r[at] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(x.c->r[a3]);
            if (x.c->r[at] != 0) x.c->r[s4] += x.c->r[a0];
            x.c->r[v1] += 1;
            x.c->r[a0] = static_cast<int32_t>(x.c->r[v1]) < static_cast<int32_t>(x.c->r[t0]);
            x.c->r[t3] += 2;
        } while (x.c->r[a0] != 0);
    }
    x.c->r[a0] = x.c->r[v0];
    x.c->r[a1] = 0x18A;
    x.c->r[a2] = 0x42;
    x.c->r[a3] = 0xB3;
    x.c->r[t0] = x.c->r[s4];
    x.c->r[t1] = kWindowCells;
    x.c->r[v0] = callOwn(x, fn::DrawScrollBar, 0x08efcf0c);
    keepList();
    x.c->r[s1] = 0;
    x.c->r[s2] = 0;
    for (;;) {
        x.c->r[v1] = st.flags04;
        x.c->r[a2] = stateBase;
        x.c->r[t0] = x.c->r[v1] & kPageMask;
        x.c->r[a3] = x.c->r[t0] << 1;
        x.c->r[v1] = x.c->r[a2] + x.c->r[a3];
        x.c->r[a0] = x.at<uint16_t>(x.c->r[v1] + 8);
        x.c->r[v1] = x.at<uint16_t>(x.c->r[v1] + 0x10);
        x.c->r[a1] = x.c->r[a0] + x.c->r[s1];
        x.c->r[at] = static_cast<int32_t>(x.c->r[a1]) < static_cast<int32_t>(x.c->r[v1]);
        if (x.c->r[at] == 0) break;
        x.c->r[v1] = x.c->r[a3] + x.c->r[t0];
        x.c->r[v1] <<= 4;
        x.c->r[a0] = x.c->r[a2] + x.c->r[v1];
        x.c->r[v1] = x.c->r[a1] << 1;
        x.c->r[v1] += x.c->r[a0];
        x.c->r[s0] = x.at<uint16_t>(x.c->r[v1] + 0x14);
        x.c->r[v1] = x.c->r[s2] << 1;
        x.c->r[v1] += x.c->r[s2];
        x.c->r[v1] <<= 3;
        x.c->r[a2] = x.c->r[v1] + 0x3C;
        x.c->r[a0] = x.c->r[v0];
        x.c->r[a1] = 0x51;
        x.c->r[a3] = x.c->r[s0];
        x.c->r[v0] = callOwn(x, fn::DrawEntryRow, 0x08efcf98);
        x.c->r[v1] = upperHalf(x, data::ListState);
        x.c->r[a0] = x.c->r[s0] << 1;
        x.c->r[v1] = stateBase;
        x.c->r[v1] += x.c->r[a0];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[v1] + 0x74);
        keepList();
        x.c->r[s2] += x.c->r[v1];
        x.c->r[v1] = static_cast<int32_t>(x.c->r[s2]) < 8;
        x.c->r[s1] += 1;
        if (x.c->r[v1] == 0) break;
    }
    x.c->r[v1] = upperHalf(x, data::ListState + offsetof(ListState, flags04));
    x.c->r[a0] = st.flags04;
    x.c->r[t1] = x.c->r[a0] & kPageMask;
    x.c->r[t0] = x.c->r[t1] << 1;
    x.c->r[a3] = x.at<uint16_t>(stateBase + offsetof(ListState, count) + x.c->r[t0]);
    x.c->r[v1] = stateBase + offsetof(ListState, count) + x.c->r[t0];
    if (static_cast<int32_t>(x.c->r[a3]) > 0) {
        x.c->r[a2] = x.at<uint16_t>(stateBase + offsetof(ListState, scrollTop) + x.c->r[t0]);
        x.c->r[a0] = x.c->r[s3] - x.c->r[s4];
        x.c->r[a1] = x.at<uint16_t>(stateBase + offsetof(ListState, cursor) + x.c->r[t0]);
        x.c->r[v1] = x.c->r[a0] << 1;
        x.c->r[v1] += x.c->r[a0];
        x.c->r[a0] = x.c->r[a2] + x.c->r[a1];
        x.c->r[v1] <<= 3;
        x.c->r[a2] = x.c->r[v1] + 0x3E;
        x.c->r[v1] = static_cast<int32_t>(x.c->r[a0]) < static_cast<int32_t>(x.c->r[a3]);
        if (x.c->r[v1] != 0) {
            x.c->r[v1] = x.c->r[t0] + x.c->r[t1];
            x.c->r[a1] = x.c->r[v1] << 4;
            x.c->r[v1] = x.c->r[a0] << 1;
            x.c->r[a0] = stateBase + offsetof(ListState, entries) + x.c->r[a1];
            x.c->r[v1] += x.c->r[a0];
            x.c->r[v1] = x.at<uint16_t>(x.c->r[v1]);
        } else {
            x.c->r[v1] = kEntryCount;
        }
        x.c->r[a0] = x.c->r[v1] << 1;
        x.c->r[v1] = stateBase + offsetof(ListState, widths) + x.c->r[a0];
        x.c->r[v1] = x.at<uint16_t>(x.c->r[v1]);
        x.c->r[a0] = x.c->r[v0];
        x.c->r[a1] = 0x6E;
        x.c->r[v0] = x.c->r[v1] << 1;
        x.c->r[v0] += x.c->r[v1];
        x.c->r[v0] <<= 3;
        x.c->r[t0] = x.c->r[v0] - 5;
        x.c->r[a3] = 0x117;
        x.c->r[v0] = callOwn(x, fn::DrawCursorFrame, 0x08efd088);
        keepList();
        x.c->r[a0] = x.c->r[v0];
    } else {
        x.c->r[a0] = x.c->r[v0];
    }
    callImport(x, nid::EndList, 0x08efd098);
    x.c->r[a0] = 5;
    x.c->r[a1] = 0;
    x.c->r[v0] = callImport(x, nid::BeginList, 0x08efd0a4);
    keepList();
    x.c->r[a1] = 1;
    chain(nid::DisableState, 0x08efd0b4);
    x.c->r[a0] = listSlot;
    callImport(x, nid::DrawFade, 0x08efd0c0);
    x.c->r[a0] = x.at<uint32_t>(listSlot);
    callImport(x, nid::EndList, 0x08efd0c8);
}
static SwapReg reg_Draw({"libtutoriallist.Draw", MODULE, fn::Draw, swap_Draw});
