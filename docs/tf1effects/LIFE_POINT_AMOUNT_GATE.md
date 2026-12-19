# EU life-point amount gate (09E77954)

One 352-byte EU `libduel_eng` function: it compares amounts reported by the native query `09E71684`
(player, &amount, &other, 1) with the life points of both players (the first word of each player record at
`09F79CEC`, stride `0xFAC`). The reference's player is bit 0 of the byte at +2. Base is `09E6B800`.

Result 1 when either check passes, otherwise 0 (all comparisons signed):

1. Query for the **opponent**: amount ≥ 0, amount < own life points, and either amount ≥ opponent life points, or
   amount ≥ 1500 with `opponent life - amount < own life points`.
2. Otherwise query for the **player**: amount ≥ 0, amount < own life points and amount ≥ opponent life points.

What the query returns is not established from this function, so the replacement is named by address.

## Readability and residue

`lifePointAmountGate` queries the opposing side first. `opposingAmountPasses` keeps the record reads in order. `step::writeRecordProduct` and `leaveResidue` reproduce the native arithmetic state at each exit.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/life_point_amount_gate/native_driver.cpp decomp/libduel_eng/life_point_amount_gate.cpp -o /tmp/life_point_amount_gate.so
python3 tools/test/tf1effects/life_point_amount_gate/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/life_point_amount_gate.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory with both players' life points and the query amounts steered to every
ordering (negative, equal, one below/above, 1499/1500/1501), two module bases, 8,192 comparisons; the query is a
controlled double entered at most twice, compared (registers, HI/LO, memory) at each boundary and at exit; all 88
instruction offsets visited. The run was repeated with undefined-behavior trap instrumentation and a deliberately
changed 1500 limit was detected.

## Boundary examples

With 3000 life points on the reference side and 4400 on the opposing side,
an opposing amount of 1499 falls through to the second query. At 1500 it
succeeds immediately because 4400 − 1500 leaves 2900. Raising the opponent
to 4500 changes the result at 1500. Equality with the reference side's
3000 is insufficient, so the second query runs.

The fallback tests the newly queried amount against fresh life totals.
It must reach the opponent's life while remaining below the player's own.
The 1500 exception belongs only to the first query.
