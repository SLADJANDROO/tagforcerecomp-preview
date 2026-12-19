# Mass-action wrappers

Complete primary functions from the exact-ID inventory. All ten call the shared routine at
`09F35580` (upstream inventory label "Mass action", still unclaimed by any swap). The routine
takes `(context, slot mask, destination, flags)` and returns the mask of slots it accepted; its
body is **not** part of this change. Slot bit *n* is `(side << 4) + slot`. Base is `09E6B800`;
plain `libduel_eng` swaps relocate calls for every module copy.

Destination codes are the ones the field-action entry points already use in the historical
plugin notes for this project: `0x0B` hand, `0x0D` deck top, `0x0E` graveyard, `0x0F` banished.
The flag word `0x1000` is the one those notes associate with release at resolution; `0x40000`
and the value `10` are used by two wrappers and have no established meaning, so they stay as
numbers behind neutral names. Wrapper names describe the arguments the EU code passes, not card
effects.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09F35D28 | CA528 | 12 | MassActionToBanished | tail call: (arg0, arg1, 0x0F, arg2) |
| 09F35DFC | CA5FC | 12 | MassActionToHand | tail call: (arg0, arg1, 0x0B, 0) |
| 09F35E90 | CA690 | 12 | MassActionToDeckTop | tail call: (arg0, arg1, 0x0D, 0) |
| 09F36234 | CAA34 | 12 | MassActionToGraveyard | tail call: (arg0, arg1, 0x0E, 0) |
| 09F36190 | CA990 | 64 | GraveyardAcceptsSlot | (ctx, side, slot, flags): call with bit and 0x0E; true if the bit is in the result |
| 09F36240 | CAA40 | 64 | MassActionToGraveyardWithoutFirstHalfword | clears the context's first halfword around the call (0x0E, 0), restores it, returns the routine's result |
| 09F361D0 | CA9D0 | 100 | GraveyardAcceptsSlotWithoutFirstHalfword | single-slot form of the previous wrapper |
| 09F36280 | CAA80 | 80 | DestinationAcceptsSlot | destination is argument 4; flags 0 when side equals argument 3, else 0x40000 |
| 09F35AA8 | CA2A8 | 84 | GraveyardAcceptsBoundedSlot | slot ≥ 11 (signed) returns 0 without calling; otherwise flags 10 |
| 09F35FFC | CA7FC | 88 | ReleaseMaskedCards | zeroes a 24-byte stack context, sets bit 0 of its byte 2 from arg0 bit 0, calls with (0x0E, 0x1000) |

Details that matter at the native boundary and are reproduced exactly: the saved-register
layout of each frame (the release wrapper keeps its return address at +12 of a 48-byte frame
with the context at +24), the return site after every non-tail call, the scratch values left
in r1/r2/r3 and the callee-saved registers visible to the routine, and that r8..r11 are
forwarded untouched. A tail wrapper's result and registers are the routine's own.

## Second group: mode-two and context-building forms

Seven more complete functions of the same family (the first slot probe calls the already-merged
`09F358C0` tail wrapper, `RequestDestructionMask`, which is not repeated here). "Context" below is a zeroed 24-byte block on the wrapper's own stack frame
(48 bytes: return address at +12, s0 at +8 where used, context at +24), with bit 0 of its byte 2 set from a
side argument and, where noted, its first halfword set from an argument.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09F35970 | CA170 | 60 | GraveyardModeTwoAcceptsSlot | (ctx, side, slot): calls 09F358C0 with the slot bit; true if the bit is accepted |
| 09F358CC | CA0CC | 96 | GraveyardModeTwoWithContext | (flag, halfword, mask): stack context with first halfword = arg1, calls (0x0E, 2) |
| 09F35AFC | CA2FC | 124 | BanishedAcceptsSlotWithContext | (side, slot, flags): stack context, destination 0x0F, flags = arg2 |
| 09F35D78 | CA578 | 132 | HandAcceptsSlotWithContext | (side, slot, other, halfword): context flag bit (side ^ other) & 1, destination 0x0B |
| 09F35E9C | CA69C | 132 | DeckTopAcceptsSlotWithContext | same shape, destination 0x0D |
| 09F360C8 | CA8C8 | 132 | GraveyardAcceptsSlotWithContext | same shape, destination 0x0E |
| 09F35F20 | CA720 | 132 | DeckTopAcceptsSlotMatchingFlag | (ctx, side, slot): flags 0x40000 when bit 13 of the slot's first halfword equals arg1, else 0; destination 0x0D |

The slot argument of `DeckTopAcceptsSlotMatchingFlag` indexes the 20-byte slot table without masking, as the
original does; the test keeps it in 0..31. The same oracle method is used as above (separate script
`tools/test/tf1effects/mass_action_context_wrappers/`): 4,096 comparisons per root (2,048 per base), all
instruction offsets visited, UBSan trap run of 1,024 per root, and a deliberate change of the 0x40000 flag
was detected. The first group's test was re-run unchanged against the extended file.

## Reading a single-slot result

For side 1 and slot 3 the index is 19 and the requested mask is `0x00080000`.
An accepted mask of `0x00000001` is nonzero but rejects that slot. A mask of
`0x00080001` accepts it. The shift uses the low five index bits while the
original index remains visible to the callee in the ordinary probe.

The two uses of `0x40000` test different conditions. The destination probe
sets it when the two side arguments differ. The deck-top flag probe sets it
when bit 13 of the slot header equals the entire side argument. A side value
of 2 can select player record 0 but cannot equal a single flag bit.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/mass_action_wrappers/native_driver.cpp \
  decomp/libduel_eng/mass_action_wrappers.cpp -o /tmp/mass-action.so
python3 tools/test/tf1effects/mass_action_wrappers/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/mass-action.so
```

The oracle requires the EU PRX SHA256
`6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs the original
instructions under Unicorn with random registers (plus edge values in the argument lanes,
including slots 10/11 and 0x80000000 for the signed bound) at two module bases. The routine is
a controlled double that checks the four words it receives, requires exactly one call (none for
a rejected bounded slot), checks that the first halfword is cleared and the stack context is
zeroed with the expected flag byte, and returns random registers. The full register state and
all listed memory are compared at that boundary and at exit. Each root runs 4,096 comparisons
(2,048 per base) with all instruction offsets visited; the run was repeated with
undefined-behavior trap instrumentation (1,024 comparisons per root). A deliberate change of
the bounded wrapper's flag value was detected during review.

## Limits

The routine is a controlled double; the swaps are compared with the original wrappers, not the
routine's effects. Contexts for the halfword wrappers are aligned addresses inside the test
region, as the original loads would require. Effectful swaps declare no purity or regions, so
`TF_DECOMP_VERIFY` does not check them per call. The official Windows session gate was not run.


## Replay reach (local, Linux native build)

Four recorded duel sessions were replayed with these swaps on (title and `libduel_draw` swaps
left out; see the known replay limits of the local environment) and with swaps off. Final
captures are byte-identical and no `TF_DECOMP_VERIFY` mismatch was logged, but **none of the ten
functions was called in any of the four sessions**, so this is a build/link and non-regression
check only, not behavioral evidence for these functions.

For the second group the same four sessions were replayed again with the extended file linked: captures
remained byte-identical with zero verify mismatches, and none of the seven functions was called either.
