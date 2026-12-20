/* Test driver: the shared bridge plus the libehsys imports the swaps call, each reported to the oracle as a boundary at its
 * import stub's offset in the module. The mapping is written here independently of the production NID tables. */
#include "../common/native_caller_driver.h"
static uint32_t stubOffset(uint32_t nid) {
  switch (nid) {
  case 0x10F3BB61U: return 0x2610;  // memory set
  case 0xC07BB470U: return 0x2738;
  case 0xD979E9BFU: return 0x2740;
  case 0x1856E536U: return 0x39F0;  // heap init
  case 0xEA748E31U: return 0x2720;
  case 0x74CA1190U: return 0x49A8;
  case 0xC859D5FEU: return 0x4998;
  case 0xC9D9E989U: return 0x4300;
  case 0x4AA58320U: return 0x42F0;
  case 0xAB962AE7U: return 0x4340;
  case 0x31454993U: return 0x4120;
  case 0x33ED567BU: return 0x42E0;
  case 0xD853F15CU: return 0x4310;
  case 0xF6414A71U: return 0x2748;
  case 0xED1410E0U: return 0x2750;
  case 0x1B00FB95U: return 0x2638;  // sort
  case 0x20E340D9U: return 0x3A08;  // free
  case 0xD2A768F4U: return 0x36A0;  // file size
  case 0x41AABF28U: return 0x3A00;  // alloc
  case 0x8288EEBCU: return 0x3668;  // read file async
  case 0x4B0DABFAU: return 0x3780;  // register archive
  case 0x7661E728U: return 0x25D0;  // format string
  case 0xC6C15111U: return 0x3790;  // find texture
  case 0xF5E3080CU: return 0x3A38;  // get input
  case 0x13A4081AU: return 0x3D90;  // set screen overlay
  case 0x8B6EA5ECU: return 0x40F8;
  case 0x8171F765U: return 0x4118;  // button mask
  case 0xE58C0FDCU: return 0x41D8;  // get text
  case 0x942B03D0U: return 0x4270;  // set font size
  case 0x2FD4863EU: return 0x4298;  // line height
  case 0xB89D38DCU: return 0x42A0;  // draw text
  case 0x63E8C033U: return 0x42C8;  // measure text in style
  case 0xD470D0B2U: return 0x48E8;  // fade from
  case 0x5998BFD7U: return 0x48F0;  // fade to
  case 0x450CD6C5U: return 0x48F8;  // is fade done
  case 0xBE3756D0U: return 0x49B8;  // stop sound channel
  case 0x2AE3C0ADU: return 0x49C8;  // play sound
  case 0x6367AE39U: return 0x4A08;  // set attract timer
  case 0xB2B9FEFAU: return 0x37E0;  // graphics state
  case 0x85F89FE8U: return 0x3768;  // begin sprite draw
  case 0x7187E0F0U: return 0x3758;  // draw sprite resource
  case 0x89812D8AU: return 0x3770;  // end sprite draw
  case 0xF462EE6EU: return 0x3AA8;  // enable state
  case 0x09794DF0U: return 0x3BC8;  // texture function
  case 0x5CBB9E43U: return 0x3C70;  // blend
  case 0x9EA6989AU: return 0x3850;  // bind texture
  case 0xCABEA834U: return 0x3B78;  // set color
  case 0xE6E4401FU: return 0x3BC0;  // texture filter
  case 0x8EA6B1E7U: return 0x3AF0;  // sprite size
  case 0xFDD168CAU: return 0x3AE8;  // draw sprite
  case 0x60B55A50U: return 0x4280;  // text color
  case 0xB8AD96EAU: return 0x4350;  // begin text
  case 0xA4AFF8E6U: return 0x4358;  // end text
  case 0x3BB2BAC6U: return 0x42A8;  // draw text box
  case 0x4175E3DBU: return 0x3AB0;  // disable state
  case 0x20560342U: return 0x3C38;  // scissor
  case 0xDFCA450BU: return 0x3A68;  // begin list
  case 0x1EC5342BU: return 0x3A70;  // end list
  case 0x1D98951BU: return 0x3C90;  // clear color
  case 0x399AC68AU: return 0x3C98;  // clear stencil
  case 0x42110BF9U: return 0x3CA0;  // clear depth
  case 0xC62F9EACU: return 0x3CA8;  // clear
  case 0x878EE1D3U: return 0x4908;  // draw fade
  }
  std::abort();
}
uint32_t SwapCtx::callNidKeepRegs(uint32_t nid) {
  callback(stubOffset(nid), c->r, &c->hi, &c->lo);
  return c->r[2];
}
uint32_t SwapCtx::callNid(uint32_t nid, uint32_t a0, uint32_t a1, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5,
                          uint32_t a6, uint32_t a7) {
  const uint32_t args[] = {a0, a1, a2, a3, a4, a5, a6, a7};
  std::memcpy(c->r + 4, args, sizeof(args));
  return callNidKeepRegs(nid);
}
