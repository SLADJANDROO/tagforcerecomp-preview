# EU reference lookup gates

Source: `decomp/libduel_eng/reference_lookup_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates that look something up for a side, slot or packed reference (`packed_reference.h`; owner = bit 0 of byte
`+2`, kind = halfword `+2` bits 6..11, mode = byte `+3` bits 4..5) and either answer directly or hand the result to a
follow-up step. Names describe verified data flow only; the game-level meaning of the callees is not claimed and they are
identified by address. The special-mode word is `09F78788`; the player record array is the one in `duel_data.h`.

| Address | Swap | Behaviour |
|---|---|---|
| `09F090CC` | `SpecialModeQueue09F090CC` | Word `0x7F`: calls `09F2A7EC(opponent, 2, 1)` and returns 0. Word `0x80`: returns `0x7F` when `09EE38D8` is nonzero. Otherwise 0. |
| `09F11474` | `ForwardWhenKeyLookupMatches09F11474` | Slot (third argument) below 5 (signed) and the low byte of `09F0E8AC(first, 0)` equal to the second argument: returns `09ED5AB0(first, second, slot)`; otherwise 0. |
| `09F4AB68` | `SlotWordForKnownCard09F4AB68` | When `09F67AE8(09F4ABF0(side, slot))` is nonzero: the word at offset `+0xC` of the field card slot; otherwise 0. |
| `09ED7F2C` | `IndexFoundForModeTwo09ED7F2C` | Mode field 2 and `09F4F01C(owner)` not negative: whether `09F4A7A0(owner, nine-bit value of halfword +4)` is non-negative. Otherwise 0. |
| `09EDB864` | `PairMatchForReference09EDB864` | Kind `0x23`: 1. Otherwise whether `09ED2DF0(owner, 09EC763C(...), nine-bit value, 0, 0)` is nonzero. |
| `09F1DB00` | `SendWhenClassAcceptedA09F1DB00` | Class step `09F67AF0` on the 13-bit card id in the side's key table entry `slot` (halfword at record `+0x120 + 4*slot`); when nonzero sends `09F240B4(side, 0xB, slot)` and returns its result; otherwise returns the class result. |
| `09F20604` | `SendWhenClassAcceptedB09F20604` | Same with class step `09F67950`. |
| `09E7E470` | `RangeOrSecondStep09E7E470` | For the 13-bit card id of (side, slot): 1 when `09F67900` gives 5 or more (signed); otherwise whether `09F679D8` is nonzero. |
| `09ECF714` | `ZoneCommandForReference09ECF714` | Finds the index of (owner, nine-bit value) with `09F4A7A0`, calls `09F2F8F4(owner, record + 0x710 + 4*index, 0)` and returns 1. |
| `09E9D080` | `SendPackedCommand09E9D080` | Builds `0x464E0000 | side bit << 31 | halfword` and calls `09EB5640(word, count, 0)`; when nonzero calls `09F2CFDC(side, 0xB, 0x1A04, count)` and returns 1; otherwise 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/reference_lookup_gate_steps/native_driver.cpp decomp/libduel_eng/reference_lookup_gate_steps.cpp -o /tmp/reference_lookup_gate_steps.so
python3 tools/test/tf1effects/reference_lookup_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/reference_lookup_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
