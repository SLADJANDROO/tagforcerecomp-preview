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
