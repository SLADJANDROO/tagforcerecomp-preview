/* EU card-id classifiers: compare ladders mapping a card id to a small class
 * value (0 when the id is not listed). The tables keep the original order; no
 * id appears twice. See docs/tf1effects/CARD_ID_CLASSIFIERS.md. */
#include "duel_data.h"
#include "native_call.h"

namespace {
using namespace duel_eng;

struct IdClass {
    uint16_t cardId;
    uint8_t value;
};

// An explicit class of zero is a valid match in 09F49084.
template <size_t N>
const IdClass *findClass(const IdClass (&table)[N], uint32_t cardId) {
    for (const IdClass &entry : table) {
        if (entry.cardId == cardId) return &entry;
    }
    return nullptr;
}

template <size_t N>
uint32_t classOf(const IdClass (&table)[N], uint32_t cardId) {
    const auto *match = findClass(table, cardId);
    return match ? match->value : 0;
}

constexpr IdClass kTable09EC72B8[] = {
    {6752, 1}, {6454, 1}, {6430, 1}, {6400, 1}, {6347, 1}, {6342, 1},
    {6293, 1}, {6044, 1}, {5993, 1}, {5988, 1}, {5976, 1}, {5972, 1},
    {5927, 1}, {5853, 1}, {5810, 1}, {5629, 1}, {5524, 1}, {5335, 1},
    {5247, 1}, {5153, 1}, {4431, 1}, {4064, 1}, {4897, 5}, {5798, 2},
    {5688, 2}, {4902, 2}, {5190, 1}, {6206, 1}, {5287, 1}, {6811, 1},
    {6768, 1}, {6766, 1}, {6722, 1}, {6665, 1}, {6643, 1}, {6619, 1},
    {6582, 1}, {6574, 1}, {6483, 1}, {6445, 1}, {6414, 1}, {6345, 1},
    {6286, 1}, {6279, 1}, {6266, 1}, {6225, 1}, {6217, 1}, {6216, 1},
    {6213, 1}, {6212, 1}, {6149, 1}, {6046, 1}, {5660, 1}, {5628, 1},
    {5626, 1}, {5625, 1}, {5609, 1}, {5575, 1}, {5556, 1}, {5553, 1},
    {5549, 1}, {5544, 1}, {5542, 1}, {5342, 1}, {5340, 1}, {5232, 1},
    {5217, 1}, {5109, 1}, {4862, 1}, {4856, 1},
};
static_assert(sizeof(kTable09EC72B8) / sizeof(IdClass) == 70);

constexpr IdClass kTable09F49084[] = {
    {6426, 0}, {6393, 0}, {6222, 0}, {6215, 0}, {6209, 0}, {6053, 0},
    {5837, 0}, {5123, 0}, {5352, 3}, {4821, 3}, {6468, 2}, {6145, 2},
    {6131, 2}, {5546, 2}, {6747, 1}, {6583, 1}, {6541, 1}, {6511, 1},
    {6280, 1}, {6032, 1}, {6006, 1}, {6004, 1}, {5960, 1}, {5849, 1},
    {5842, 1}, {5825, 1}, {5674, 1}, {5658, 1}, {5479, 1}, {5448, 1},
    {5346, 1}, {5210, 1}, {5152, 1}, {4895, 1}, {4844, 1}, {4812, 1},
};
static_assert(sizeof(kTable09F49084) / sizeof(IdClass) == 36);

constexpr IdClass kTable09E6E9F4[] = {
    {6597, 1}, {6506, 1}, {6457, 1}, {6391, 1}, {6327, 1}, {6247, 1},
    {6118, 1}, {6117, 1}, {6102, 1}, {6083, 1}, {5521, 1}, {5485, 1},
    {5484, 1}, {5423, 1}, {5366, 1}, {5351, 1}, {5341, 1}, {5291, 1},
    {5063, 1}, {5022, 1}, {5021, 1}, {4930, 1}, {4927, 1}, {4926, 1},
    {4924, 1}, {4922, 1}, {4921, 1}, {4917, 1}, {4915, 1},
};
static_assert(sizeof(kTable09E6E9F4) / sizeof(IdClass) == 29);

constexpr IdClass kTable09E6E8B4[] = {
    {5173, 1}, {6654, 1}, {5063, 1}, {4930, 1}, {4927, 1}, {4926, 1},
    {4924, 1}, {4922, 1}, {4921, 1}, {4917, 1}, {4915, 1}, {4875, 1},
    {4873, 1}, {4485, 1}, {5091, 1}, {4923, 1}, {4468, 1}, {4327, 1},
    {4320, 1}, {4319, 1}, {4317, 1}, {4310, 1}, {5097, 1}, {4580, 1},
    {4054, 1},
};
static_assert(sizeof(kTable09E6E8B4) / sizeof(IdClass) == 25);

constexpr IdClass kTable09F482D8[] = {
    {6147, 3}, {6056, 3}, {5540, 3}, {5352, 3}, {5044, 3}, {4821, 3},
    {4597, 3}, {6190, 2}, {5996, 2}, {5489, 2}, {5404, 2}, {5389, 2},
    {5385, 2}, {4901, 2}, {4900, 2}, {4617, 2}, {6583, 1}, {6512, 1},
    {5993, 1}, {4858, 1}, {4812, 1},
};
static_assert(sizeof(kTable09F482D8) / sizeof(IdClass) == 21);

constexpr IdClass kTable09F4926C[] = {
    {6692, 1}, {6685, 1}, {6663, 1}, {6598, 1}, {6485, 1}, {6454, 1},
    {6202, 1}, {6086, 1}, {6082, 1}, {6073, 1}, {5984, 1}, {5934, 1},
    {5533, 1}, {5428, 1}, {5417, 1}, {5399, 1}, {5342, 1}, {5338, 1},
    {5333, 1}, {5319, 1}, {4866, 1}, {4758, 1},
};
static_assert(sizeof(kTable09F4926C) / sizeof(IdClass) == 22);

constexpr IdClass kTable09EC76B4[] = {
    {5677, 10}, {5781, 3}, {5658, 3}, {5649, 3}, {5648, 3}, {5684, 2},
    {5681, 2}, {5653, 2}, {5655, 1}, {4750, 1},
};
static_assert(sizeof(kTable09EC76B4) / sizeof(IdClass) == 10);

/* The ladders that read the id from memory use a zero-extended halfword at
 * the start of the referenced block; the others compare argument 0 directly. */
uint32_t idAt(SwapCtx &x) { return x.at<uint16_t>(x.arg(0)); }

void classify09EC72B8(SwapCtx &x) {
    const auto *match = findClass(kTable09EC72B8, idAt(x));
    // r3 retains the last comparison operand on a miss. Table order matters.
    constexpr auto count = sizeof(kTable09EC72B8) / sizeof(IdClass);
    x.c->r[3] = match ? match->cardId : kTable09EC72B8[count - 1].cardId;
    x.ret(match ? match->value : 0);
}
void classify09F49084(SwapCtx &x) { x.ret(classOf(kTable09F49084, x.arg(0))); }
void classify09E6E9F4(SwapCtx &x) { x.ret(classOf(kTable09E6E9F4, x.arg(0))); }
void classify09E6E8B4(SwapCtx &x) { x.ret(classOf(kTable09E6E8B4, x.arg(0))); }
void classify09F482D8(SwapCtx &x) {
    const uint32_t id = idAt(x);
    x.c->r[3] = id;
    x.ret(classOf(kTable09F482D8, id));
}
void classify09F4926C(SwapCtx &x) { x.ret(classOf(kTable09F4926C, x.arg(0))); }
void classify09EC76B4(SwapCtx &x) {
    const uint32_t id = idAt(x);
    x.c->r[3] = id;
    x.ret(classOf(kTable09EC76B4, id));
}

// clang-format off
SwapReg rClass09EC72B8({"libduel_eng.CardIdClass09EC72B8","libduel_eng",offsetOf(0x09EC72B8),classify09EC72B8});
SwapReg rClass09F49084({"libduel_eng.CardIdClass09F49084","libduel_eng",offsetOf(0x09F49084),classify09F49084});
SwapReg rClass09E6E9F4({"libduel_eng.CardIdClass09E6E9F4","libduel_eng",offsetOf(0x09E6E9F4),classify09E6E9F4});
SwapReg rClass09E6E8B4({"libduel_eng.CardIdClass09E6E8B4","libduel_eng",offsetOf(0x09E6E8B4),classify09E6E8B4});
SwapReg rClass09F482D8({"libduel_eng.CardIdClass09F482D8","libduel_eng",offsetOf(0x09F482D8),classify09F482D8});
SwapReg rClass09F4926C({"libduel_eng.CardIdClass09F4926C","libduel_eng",offsetOf(0x09F4926C),classify09F4926C});
SwapReg rClass09EC76B4({"libduel_eng.CardIdClass09EC76B4","libduel_eng",offsetOf(0x09EC76B4),classify09EC76B4});
// clang-format on
} // namespace
