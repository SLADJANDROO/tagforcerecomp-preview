# EU small duel queries and guarded steps

Source: `decomp/libduel_eng/duel_small_queries.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions. Names describe verified data flow only; the game-level meaning of the guarded steps is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09F45460` | `ScanWithOverrideCardFirstMode` | Selects the override-target block matching (`arg0`, `arg1`) (entry A when both words match, else entry B), then tail-calls the scan `09F4525C(arg0, block card halfword at +0x0A, arg2, 0)`. |
| `09F454F8` | `ScanWithOverrideCardSecondMode` | Same, with mode `1`. |
| `09F46610` | `OverrideCardHasEffectEntry` | Looks up effect code `arg2` in the effect list headed by the selected block's card halfword (`FindCardEffectEntry`); returns whether an entry exists. |
| `09F468F0` | `GetFieldCardEffectValueOfKind` | Effect list head of field slot (`arg0`, `arg1`) (`+0x0A`); `FindCardEffectEntryOfKind(head, arg2, arg3)`; returns the entry's value halfword (`+4`) or `-1`. |
| `09F4694C` | `GetFieldCardEffectValueKind1Or2` | Same through `FindCardEffectEntryByValue(head, arg2, -1)`. |
| `09F4EFB8` | `EmptyFieldSlotTargetAllowed` | `0` when the slot's card-id bits (`& 0x1FFF`) are nonzero; otherwise whether `IsDuelTargetAllowed` accepts. |
| `09E6EE84` | `ChainTwoSteps09E6EE84` | Calls `09E6EB94(arg0, arg1)`, then `09E6EEC4(arg0, arg1, result)` and returns the second result. Callees unnamed. |
| `09F0C414` | `RunStepWhenStateBitsMatch09F0C414` | Reads bit 0 of byte `+2` xor bit 6 of byte `+3` of the structure at the global pointer `09F7866C`; calls `09F0C1F4` when `arg0` equals it, else returns 0. |
| `09EFED84` | `NotifyStep09EFED84` | For the reference at `arg0` (owner = bit 0 of byte `+2`): when the other player's record word at `+0x10` is nonzero and the owner's word in the table at `09F77888` is zero, calls `09EB28F0(owner, 5, card halfword, 0)`. Returns 0. |
| `09EEAF7C` | `QueueModeStep09EEAF7C` | For the reference at `arg0` whose flag bit (bit 2 of byte `+4`) is clear, calls `09F2BCEC(owner = halfword +8 bit 0, card halfword, mode, 0)` with mode `0x11` when the turn player differs from the owner, else `1`. Returns 0. |

The record word at `+0x10` is named by offset; its meaning is unknown.

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names `v0`, `v1`, `a0..a3`, `t0`, `t1`); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/duel_small_queries/native_driver.cpp decomp/libduel_eng/duel_small_queries.cpp -o /tmp/duel_small_queries.so
python3 tools/test/tf1effects/duel_small_queries/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/duel_small_queries.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (override words,
slot card-id bits, record and state words, reference bits), two module bases, 8,192 comparisons per root; each native
callee is a controlled double entered at most once, compared (all registers, HI/LO, memory) at the boundary and at
exit; every instruction offset of every root is visited. Repeated with undefined-behavior trap instrumentation
(2,048 per root); a deliberately changed constant was detected at the call boundary. Pointers returned by the
lookup doubles and pointer-valued inputs are kept inside mapped, aligned guest memory. A Linux replay shows no
regression; it does not reach these functions, and the Windows gate has not been run.
