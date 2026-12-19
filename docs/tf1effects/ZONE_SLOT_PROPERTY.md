# EU per-zone slot property (09F43470)

One 500-byte EU `libduel_eng` function: a property of a (player, zone, index) reference, selected by zone.
Base is `09E6B800`; player records start at `09F79CEC` (stride `0xFAC`). It is a sibling of the accessors in
`ZONE_SLOT_ACCESSORS.md` and keeps the same slot resolution for the zones it does not special-case.

| Zone | Result |
| --- | --- |
| 11 | 1 when argument 0 is the local player (`09F77884`); otherwise `PlayerStateBit1` (`09F55CDC`) is called with the original registers and the result is its truthiness |
| 12 | 0 |
| 13 | `HasFieldCardEffectWithValue` (`09F4670C`) called with player, 11, code 4769 and the nine-bit value of the zone 13 slot (record `+0x3A0`, four bytes per index), XOR bit 2 of the word at `09F7BC44` |
| 14 | 1 |
| 15 | halfword array at record `+0xDF0` (two bytes per index): low byte `0x40` gives bit 9 of the halfword, `0x80` gives 0, anything else 1 |
| other | index += zone (signed); below 11 the halfword at +8 of the player's field slot, otherwise the halfword at +8 of the override entry (`09F77E64` when argument 0 equals the word at `09F77DA0` and the zone equals the word at `09F77DBC`, else `09F77E78`) |

The meaning of the property is not established from this function alone, so the replacement is named by
address. Indices are not bounds-checked by the original; the test keeps them inside mapped memory. Registers the
original leaves behind (r1, r3..r7, HI/LO, argument registers of both calls) are reproduced and compared.

15 of its 125 instruction words (offsets `0x48..0x54`, `0xB8..0xC4`, `0x110..0x11C`, `0x12C`, `0x164`, `0x1B8`) are
statically unreachable: delay-slot copies and stubs that follow an unconditional branch and that no branch targets.
The test lists them explicitly (`require_coverage(unreachable=...)`, a small addition to the shared oracle that
still fails on any other unvisited word).

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/zone_slot_property/native_driver.cpp decomp/libduel_eng/zone_slot_property.cpp -o /tmp/zone_slot_property.so
python3 tools/test/tf1effects/zone_slot_property/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/zone_slot_property.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random registers and guest memory steered to every zone and both sides of each comparison, two module
bases, 8,192 comparisons. The two native callees are controlled doubles entered at most once; registers (including
HI/LO) and memory are compared at each boundary and at exit. The run was repeated with undefined-behavior trap
instrumentation, and a deliberately changed effect code was detected at the call boundary.
