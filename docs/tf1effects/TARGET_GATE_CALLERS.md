# Five callers of the shared "may target" predicate

Complete primary functions from the exact-ID inventory. Each checks either a field slot or the
target-override state and then calls the shared predicate at `09F538AC` (upstream inventory label
"May target?", unclaimed by a swap; its body is not part of this change) with `(reference, player, zone)`.
Base is `09E6B800`; plain `libduel_eng` swaps relocate calls and data for every module copy.

Layouts reused from `duel_data.h`: player records `0xFAC` apart, 20-byte `FieldCardSlot` records whose first
halfword carries a 13-bit card id, and the target-override state (`kTargetOverridePlayerA`,
`kTargetOverrideZoneA`). The word at override-state +8 is not mapped and is named by position. The target
reference is read as: bit 0 of byte 2 is the player, bits 6..11 of the halfword at +2 are a six-bit kind, and
the halfword at +20 is read for one kind; everything else is `unknown`.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09EBD33C | 51B3C | 116 | MayTargetOccupiedMonsterSlot | slot below 5 (signed) and a nonzero card id at (player, slot): predicate result, else false |
| 09EB9DF0 | 4E5F0 | 136 | MayTargetOppositeOccupiedMonsterSlot | reference player differs from the argument, slot below 5, occupied slot: predicate |
| 09EC4464 | 58C64 | 136 | MayTargetOccupiedMonsterSlotOfReferencePlayer | occupied slot first, then reference player equals the argument, then slot below 5: predicate |
| 09ED42F0 | 68AF0 | 116 | MayTargetOverrideKind18 | kind 18 with nonzero word at +20 and override player equal to the opposite of the reference player: predicate with the override player and zone |
| 09ED6998 | 6B198 | 140 | MayTargetOverrideKind15 | kind 15, override player equal to the reference player, unmapped state word nonzero, predicate true, and halfword at +20 nonzero |

Reproduced at the native boundary: the return site after the predicate call, the scratch registers and HI/LO
from the player-stride multiply, the relocated upper-address halves the originals leave in r2, and that the
first argument reaches the predicate unchanged. The slot index of the occupied-first caller is used before
any range check, as in the original; the test keeps it in 0..31 for that root.

## Why the order of the checks matters

For slot 5, the first two entries can return before touching the slot. The third
reads the card ID first. Its return value can still be zero, but HI/LO and the
player-record address now reflect the lookup. Keep the signed upper bound
without adding an unsigned lower-bound check.

The override entries also differ in access width and timing. A value of
`0x00010000` at reference offset +20 passes the kind-18 word check. For kind
15 the same bytes yield a zero low halfword unless the callback changes them.
Read the halfword only after the predicate succeeds.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/target_gate_callers/native_driver.cpp \
  decomp/libduel_eng/target_gate_callers.cpp -o /tmp/target-gates.so
python3 tools/test/tf1effects/target_gate_callers/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/target-gates.so
```

The oracle requires the EU PRX SHA256
`6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs the original instructions under
Unicorn with random registers (players mostly 0/1, slots around the limit of 5 and at the signed extremes)
and random record, override and reference memory in which the fields read are zero in many cases, at two
module bases. The predicate is a controlled double that checks the reference it receives and returns zero or a
random value with random registers. All registers (including HI/LO) and memory are compared at that boundary
and at exit. Each root runs 4,096 comparisons (2,048 per base) with all instruction offsets visited; the run was
repeated with undefined-behavior trap instrumentation (1,024 per root). A deliberate change of one kind
constant was detected. An earlier version of this file had one condition inverted (the opposite-player caller);
the differential test caught it on the first run.

## Limits

The predicate is a controlled double. Effectful swaps declare no purity or regions, so `TF_DECOMP_VERIFY` does
not check them per call. The official Windows session gate was not run.

## Replay reach (local, Linux native build)

Four recorded duel sessions were replayed with these swaps on (title and `libduel_draw` swaps left out) and with
swaps off. Final captures are byte-identical with no `TF_DECOMP_VERIFY` mismatch, but **none of the five
functions was called in any session**, so this is a build/link and non-regression check only.
