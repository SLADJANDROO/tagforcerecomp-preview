# EU owner state gates

Source: `decomp/libduel_eng/owner_state_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten gates over a packed reference (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2` bits 6..11)
and the per-player records: owner/opponent count comparisons, record word checks, send/notify helpers and a block copy
selected by index. Names describe verified data flow only; the game-level meaning of the callees and record words is not
claimed and they are identified by address or offset.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDAE60` | `FlagMatchesOwnerWhenBehind09EDAE60` | `09F4DB54(owner)` below `09F4DB54(opponent)` (signed), kind 6: whether bit 1 of byte `+0x15` equals the owner bit; otherwise 0. |
| `09EDD264` | `RecordWordCodeAfterChecks09EDD264` | `09F4D2B8(0x175E)` and `09EDD064(reference, second)` both nonzero: 2 when the opposing owner's record word `+0xC` is nonzero, else 1; otherwise 0. |
| `09EDD94C` | `ForwardWhenRatedAndWordSet09EDD94C` | `09F465C0(owner, 0xB, halfword +0)` nonzero and the owner's record word `+0x10` nonzero: returns `09ED30B8(reference, second)`; otherwise 0. |
| `09EF8840` | `MarkAndNotifyReference09EF8840` | Halfword `+0xC` of the first reference nonzero: sets bit 2 of the second's byte `+4`, calls `09F2FF90(owner, kind bits, nine-bit value)` and `09F35970(first, owner, kind bits)` for the second. Returns 0. |
| `09F1F734` | `SendWhenKeyEntryRated09F1F734` | Rating `09F55818(side, bit 5 of byte +0x121 + twice bits 6..13 of halfword +0x122 of the key entry)`: 7 or more (signed) sends `09F240B4(side, 0xB, slot)` and returns its result; otherwise returns the rating. |
| `09F35A18` | `MaskedNotifyResult09F35A18` | Class step `09F679C8` on the field slot's card id; notifies `09F35580(first, 1 << ((side << 4) + slot), 0xD when the class step answered zero else 0xC, 2)` and returns whether it is nonzero. |
| `09E86AE0` | `OwnerRatingAtLeastTwo09E86AE0` | Opposing owner's first record word below `0x7D1` (signed), `09E9D5DC()` nonzero and `09F4DC3C(owner, table 09F67988)` of 2 or more (signed): 1; otherwise 0. |
| `09ED45D8` | `TurnOwnerStateForReference09ED45D8` | Kind `0x12`, word `+0x14` nonzero, selection word `09F77DA0` different from the owner and `09F4DB54(owner)` nonzero: whether `09ED2F9C(reference, owner)` is nonzero; otherwise 0. |
| `09F08C68` | `AnnounceByHalfwordMode09F08C68` | Halfword `+0xC` of 2: `09F2BCEC(opponent, halfword +0, 1, 1)`. Of 1: `09F2BCEC(opponent, halfword +0, ((owner is not the turn player) + 1) << 4 \| 1, 0)`. Returns 0. |
| `09F62320` | `CopyBlockForIndex09F62320` | Index 0 or 1: `09F62E50` on block `index` of the table at `09F77880 + 0x14`, size `0x108`. Index 2 or 3: block `index - 2` of the table at `09F7DA84`. Other indices: nothing. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/owner_state_gate_steps/native_driver.cpp decomp/libduel_eng/owner_state_gate_steps.cpp -o /tmp/owner_state_gate_steps.so
python3 tools/test/tf1effects/owner_state_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/owner_state_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
