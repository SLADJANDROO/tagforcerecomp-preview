# Five field-reference effect gates

Complete primary functions from the exact-ID inventory. Each takes a pointer to a small field-slot
reference whose byte 2 holds the player in bit 0 and the slot in bits 1..5, tests one fact about the
referenced slot or the player records, and (for three of them) hands over to the shared predicate at
`09ED3010`. That predicate asks the shared field-card effect lookup (`09F465C0`) with effect code
`4022` and returns true when the card does **not** carry that effect; its body is not part of this
change. Base is `09E6B800`; plain `libduel_eng` swaps relocate calls and data for every module copy.

Player records are `0xFAC` bytes apart; slots are the existing 20-byte `FieldCardSlot` records of
`duel_data.h`. Fields without an established meaning keep `unknown` names.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09EDF1E0 | 739E0 | 108 | FieldSlotUnknown06ZeroAndLacksEffect4022 | slot halfword +6 zero: result of the predicate; otherwise false |
| 09EE13CC | 75BCC | 112 | LacksEffect4022AndSlotWord0CNonzero | predicate false → false; otherwise slot word +0x0C ≠ 0 |
| 09EDC144 | 70944 | 120 | FieldSlotStateFlagsClearAndLacksEffect4022 | slot state flags bits 22 and 23 both clear: predicate; otherwise false |
| 09EDA2AC | 6EAAC | 132 | LacksEffect4022AndEitherRecordWordNonzero | predicate false → false; otherwise the player record word +0x10 of the referenced player or the other player is nonzero |
| 09EE2450 | 76C50 | 140 | PlayerFlag19ClearAndLacksEffect4022 | player state flag bit 19 clear and slot halfword +6 zero: predicate; otherwise false |

Reproduced at the native boundary: each frame's saved registers, the return site after every call to the
predicate, the scratch registers and the HI/LO pair the original leaves from its player-stride
multiply, and that the first argument reaches the predicate unchanged. The bit-19 and flag names
describe positions, not gameplay meaning.

## What crosses the effect callback

Three entries check the slot or player before calling the predicate. They forward
the complete return word. A test double returning 2 should produce 2 on these
paths. The other two entries use that result only to decide whether to continue.
They decode the coordinate after the call, so a change to byte 2 redirects the
lookup. Their final result is always 0 or 1.

When checking both player records, a match in the first record skips the second
multiply. HI/LO therefore identify which record was inspected last. Offsets +6
and +0x0C remain structural names until their gameplay meaning is established.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/field_ref_effect_gates/native_driver.cpp \
  decomp/libduel_eng/field_ref_effect_gates.cpp -o /tmp/field-ref-gates.so
python3 tools/test/tf1effects/field_ref_effect_gates/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/field-ref-gates.so
```

The oracle requires the EU PRX SHA256
`6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs the original instructions
under Unicorn with random registers, random reference coordinates (both players, all 32 slot values)
and random record memory in which every field the gates read is zero in about half the cases, at two
module bases. The predicate is a controlled double that checks the reference it receives and returns
zero or a random value with random registers. All registers (including HI/LO) and memory are compared at
that boundary and at exit. Each root runs 4,096 comparisons (2,048 per base) with all instruction offsets
visited; the run was repeated with undefined-behavior trap instrumentation (1,024 per root). A deliberate
change of one flag-bit position was detected.

## Limits

The predicate is a controlled double. Effectful swaps declare no purity or regions, so
`TF_DECOMP_VERIFY` does not check them per call. The official Windows session gate was not run.

## Replay reach (local, Linux native build)

Four recorded duel sessions were replayed with these swaps on (title and `libduel_draw` swaps left out) and
with swaps off. Final captures are byte-identical and no `TF_DECOMP_VERIFY` mismatch was logged, but **none
of the five functions was called in any session**, so this is a build/link and non-regression check only.
