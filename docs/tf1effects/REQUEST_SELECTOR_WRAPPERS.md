# Twenty EU request-selector wrappers

Complete primary functions from the exact-ID inventory, in two groups of ten (the first ten rows and the second table). Each is a short EU body that sets
the selector and packs up to two halfwords, then jumps (tail call) to a recorder at
`09E99404`, so the recorder's result and registers are the wrapper's own. The recorder
stores `(argument 0, selector, halfword0, halfword1)` in a global request record and
jumps on to another native step; its purpose beyond that, and the meaning of the
selectors, are not established and are left as numbers. Base is `09E6B800`; plain
`libduel_eng` swaps relocate calls for every module copy.

| EU root | Offset | Bytes | Replacement | Selector | halfword0 | halfword1 | Scratch left in r2/r3 |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 09E996C4 | 2DEC4 | 16 | RequestSelector4 | 4 | 0 | low16(arg1) | none |
| 09E996D4 | 2DED4 | 20 | RequestSelector5 | 5 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E996E8 | 2DEE8 | 16 | RequestSelector6Single | 6 | low16(arg1) | 0 | none |
| 09E996F8 | 2DEF8 | 20 | RequestSelector6Pair | 6 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E9971C | 2DF1C | 32 | RequestSelector8 | 8 | arg1 (whole) | (arg2 & 0xFF) << 8 \| (arg3 & 0xFF) | r2 = packed, r3 = arg3 & 0xFF |
| 09E9973C | 2DF3C | 20 | RequestSelector9 | 9 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E99810 | 2E010 | 20 | RequestSelector14 | 14 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E997A4 | 2DFA4 | 16 | RequestSelector15Single | 15 | low16(arg1) | 0 | none |
| 09E997B4 | 2DFB4 | 20 | RequestSelector15Pair | 15 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E997C8 | 2DFC8 | 20 | RequestSelector16 | 16 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |

Argument 0 and r8..r11 are forwarded unchanged. For selector 8 the table's "halfword0"
is the recorder's third argument and "halfword1" its fourth. 

## Second group

| EU root | Offset | Bytes | Replacement | Selector | halfword0 | halfword1 | Scratch / notes |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 09E99800 | 2E000 | 16 | RequestSelector10 | 10 | low16(arg1) | 0 | none |
| 09E997DC | 2DFDC | 36 | RequestSelector11 | 11 | low16(arg1) | (arg2 & 0xFF) \| (arg3 & 0xFF) << 8 | r2 = packed, r3 = arg2 & 0xFF |
| 09E99824 | 2E024 | 20 | RequestSelector12 | 12 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E99888 | 2E088 | 24 | RequestSelector17 | 17 | low16(arg0) | 0 | argument 0 is replaced by the live turn-player word at module offset 0x111C60; r2 = upper address half |
| 09E998A0 | 2E0A0 | 36 | RequestSelector18 | 18 | low16(arg1) | (arg2 & 0xFF) \| (arg3 & 0xFF) << 8 | r2 = packed, r3 = arg2 & 0xFF |
| 09E998C4 | 2E0C4 | 16 | RequestSelector19Single | 19 | low16(arg1) | 0 | none |
| 09E998D4 | 2E0D4 | 24 | RequestSelector19Pair | 19 | low16(arg1) | (arg2 - 1) & 0xFFFF | r2 = arg2 - 1, r3 = low16(arg1) |
| 09E998EC | 2E0EC | 20 | RequestSelector20 | 20 | low16(arg1) | low16(arg2) | r2 = low16(arg1) |
| 09E9953C | 2DD3C | 40 | RequestSelector1 | 1 | low16(arg1) | 128 | recorded only if arg1 != 0; a 16-byte frame saves ra and the call returns to 09E99558 |
| 09E99614 | 2DE14 | 56 | RequestSelector2 | 2 | low16(arg1) | 0x20 \| (arg2 != 0) \| (arg3 != 0) << 3 | r2 = the flag word |

The turn-player word read by selector 17 is the same module global named `kTurnPlayer`
in `next_callbacks.h`. Selector 11 and 18 pack the two bytes in the opposite order to
selector 8 of the first group. Other functions of the same family (the larger flag-building callers) remain
outside these twenty.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing \
  -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/request_selector_wrappers/native_driver.cpp \
  decomp/libduel_eng/request_selector_wrappers.cpp -o /tmp/request-selectors.so
python3 tools/test/tf1effects/request_selector_wrappers/native_differential.py \
  --prx /private/local/libduel_eng.prx --library /tmp/request-selectors.so
```

The oracle requires the EU PRX SHA256
`6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91` and runs the
original instructions under Unicorn with random registers (plus 0, 1, 0xFF, 0x100,
0xFFFF, 0x10000, 0x80000000 and 0xFFFFFFFF in the argument lanes) at two module
bases. The recorder is a controlled double that checks the four words it receives,
requires exactly one call, and returns random registers; the oracle also compares
the full register state at that boundary, which caught a deliberately removed r2
scratch write during review. Each root is compared on 1,024 cases (512 per base) with
all of its instruction offsets visited; the run was repeated with undefined-behavior
trap instrumentation.

## Limits

The recorder is a controlled double. No recorded vanilla session reaches these ten
functions, so no runtime parity is claimed. Effectful swaps declare no purity or regions.

## Distinguishing the byte-pair encodings

For arg1 = `0x12345678`, arg2 = `0xAB` and arg3 = `0xCD`, inspect the
registers at entry to the recorder. The stored record alone hides the
difference in the first argument width.

| Selector | r6 | r7 | r3 |
| --- | --- | --- | --- |
| 8 | 0x12345678 | 0xABCD | 0xCD |
| 11 or 18 | 0x5678 | 0xCDAB | 0xAB |

The recorder stores only the low half of r6. The words observed before
that store are part of the call contract.
