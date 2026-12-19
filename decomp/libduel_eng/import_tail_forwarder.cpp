/* EU 8-byte tail jump to the libehsys import with NID 1460C6FD (named GetNetworkScene, marked a guess, in ehsys.h).
 * See docs/tf1effects/IMPORT_TAIL_FORWARDER.md. */
#include "../common/swap.h"
#include "../common/ehsys.h"
#include "duel_data.h"

namespace {
using namespace duel_eng;

/** The original jumps straight to the import stub, so every argument register,
 * the return address and the import's result are the caller's own: nothing is
 * rewritten here. */
void forwardToImport(SwapCtx &x) {
    // The named ehsys wrapper converts the result to bool and reloads arguments.
    // This tail jump must preserve all 32 result bits and the incoming registers.
    x.ret(x.callNidKeepRegs(ehsys::nid::GetNetworkScene));
}

SwapReg rImport1460C6FD({"libduel_eng.ForwardToImport1460C6FD", "libduel_eng", offsetOf(0x09F620A4), forwardToImport});
} // namespace
