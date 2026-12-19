# Ten mid-size reference and zone gates

Complete primary functions from the exact-ID inventory (100–136 bytes): gates over a card reference (card id, a packed
halfword with player bit 0, kind bits 6..11 and a second player flag at bit 14), the players' zone counts (hand `+0xC`, deck
`+0x10`, graveyard `+0x14` of the player record) and request words at `09F77DA4`/`09F77DA8`/`09F77DC0`. Base is `09E6B800`;
plain `libduel_eng` swaps relocate calls and data for every module copy. Shared steps keep neutral names (EU address in the
constant); no card or effect semantics are inferred.

| EU root | Offset | Bytes | Replacement | Behaviour |
| --- | --- | --- | --- | --- |
| 09EDC4D4 | 70CD4 | 108 | KindOrEmptyGraveyard | kind 35 or an empty graveyard for the reference's player: `09ED3110` decides; otherwise 0 |
| 09EDD1DC | 719DC | 136 | DeckStepAndNonEmptyDeck | (kind 35 or `09F4EC5C(player, -1)` nonzero) and the player's deck is not empty |
| 09EDFEB0 | 746B0 | 100 | PhaseStepGate | kind ≠ 35, phase 2 and `09EDD064` nonzero: 2; otherwise 0 |
| 09EE00E4 | 748E4 | 116 | DeckKindStepAndFlaggedDeck | `09F44078(player, 1)` nonzero and the deck of (player xor bit 14) is not empty |
| 09EE094C | 7514C | 104 | HandKindStepAndEmptyHand | `09F4F4BC(player, 22)` nonzero and the player's hand is empty |
| 09EE143C | 75C3C | 132 | SlotWordThenStepBelowFour | word `09F77DA8` zero, slot word at +8 nonzero: `09F5A284` below 4 (signed) |
| 09EE1700 | 75F00 | 128 | MappedIdStep | kind 35: 1; card ids 6538/6536/5989/5984 map argument 1 to 6393/6311/5948/5948; `09F4D2B0(player, …)` nonzero |
| 09EE1780 | 75F80 | 120 | KindEighteenPending | kind 18, `09F77DA8` zero, `09F77DA4` = player bit: `09F4ADF4(…, 6312)` nonzero gives 1 |
| 09EE5A64 | 7A264 | 120 | PointerReferenceRequest | reference at the optional pointer `09F7866C`: player (bit 0 xor 14) = arg 0, arg 1 = 11: `09F24428` nonzero gives 2048 |
| 09EEC3AC | 80BAC | 128 | RequestKindFiveForOpponentDeck | always 0; with a non-empty opponent deck and a zero table entry asks `09EB28F0(player, 5, card id, 0)` |

Return sites, scratch registers, HI/LO and r1 left by the originals are reproduced.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_zone_gates/native_driver.cpp decomp/libduel_eng/reference_zone_gates.cpp -o /tmp/reference_zone_gates.so
python3 tools/test/tf1effects/reference_zone_gates/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_zone_gates.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn with random registers (edge values in the argument lanes) and random guest memory (player records, request words,
a pointer global, a reference block; ids, kinds, counts and slots steered to both sides of every comparison), two module
bases, 4,096 comparisons per root. Native callees are controlled doubles entered at most once; registers (including HI/LO)
and memory are compared at every boundary and at exit; all instruction offsets of every root are visited. The run was
repeated with undefined-behavior trap instrumentation (1,024 per root) and a deliberate constant change was detected.
Pointer arguments and indices are bounded to the mapped test region, as the originals index without a bound check.
