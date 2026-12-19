/* EU graveyard and deck coordinate visitors built on the live zone traversal. */
#include "zone_traversal.h"

namespace {
using namespace duel_eng;
using zone_traversal::Side;
using zone_traversal::Visit;

constexpr uint32_t kGraveyardCoordinate = 14, kDeckCoordinate = 13;
constexpr int32_t kNoLimit = 0;

// Storage and coordinate form a pair. Keep the EU return address at each
// entry point because the provider can observe which caller invoked it.
void visitGraveyard(SwapCtx &x, Side side, uint32_t returnSite) {
  zone_traversal::visitLive(x, Visit{kGraveyardStorage, kGraveyardCoordinate, returnSite, side, kNoLimit});
}

void visitDeckTop(SwapCtx &x, Side side, int32_t limit, uint32_t returnSite) {
  zone_traversal::visitLive(x, Visit{kDeckStorage, kDeckCoordinate, returnSite, side, limit});
}

void visitOwnGraveyardA(SwapCtx &x)     { visitGraveyard(x, Side::Own, 0x09F1FBE0); }
void visitOwnGraveyardB(SwapCtx &x)     { visitGraveyard(x, Side::Own, 0x09F207E4); }
void visitOppositeGraveyard(SwapCtx &x) { visitGraveyard(x, Side::Opposite, 0x09F1BBB4); }
void visitOwnDeckTopFive(SwapCtx &x)    { visitDeckTop(x, Side::Own, 5, 0x09F186C4); }
void visitOppositeDeckTopFive(SwapCtx &x) { visitDeckTop(x, Side::Opposite, 5, 0x09F1957C); }
void visitOwnDeckTopThree(SwapCtx &x)   { visitDeckTop(x, Side::Own, 3, 0x09F1D4D0); }

// clang-format off
SwapReg rGraveA({"libduel_eng.VisitOwnGraveyardCoordinatesA","libduel_eng",offsetOf(0x09F1FB98),visitOwnGraveyardA});
SwapReg rGraveB({"libduel_eng.VisitOwnGraveyardCoordinatesB","libduel_eng",offsetOf(0x09F2079C),visitOwnGraveyardB});
SwapReg rGraveOpp({"libduel_eng.VisitOppositeGraveyardCoordinates","libduel_eng",offsetOf(0x09F1BB68),visitOppositeGraveyard});
SwapReg rDeck5({"libduel_eng.VisitOwnDeckTopFiveCoordinates","libduel_eng",offsetOf(0x09F1867C),visitOwnDeckTopFive});
SwapReg rDeck5Opp({"libduel_eng.VisitOppositeDeckTopFiveCoordinates","libduel_eng",offsetOf(0x09F19530),visitOppositeDeckTopFive});
SwapReg rDeck3({"libduel_eng.VisitOwnDeckTopThreeCoordinates","libduel_eng",offsetOf(0x09F1D488),visitOwnDeckTopThree});
// clang-format on
} // namespace
