# EU zone-value, gate and request helpers

Source: `decomp/libduel_eng/zone_value_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Nine small functions. Names describe verified data flow only; the game-level meaning of the steps is not claimed.
Callees are identified by address. Record offsets: zone-13 array `+0x3A0`, zone-12 `+0x620`, zone-14 `+0x710` (4-byte
entries); field slots start at `+0x30` with stride 20.

| Address | Swap | Behaviour |
|---|---|---|
| `09E9CEC8` | `Zone13ValueStep09E9CEC8` | `index = 09F4B01C(a0)`; negative: returns 0. Otherwise `09E8F790(a0, nine-bit value of owner(a0&1)'s zone-13 entry[index])`. |
| `09E9CF44` | `Zone12ValueStep09E9CF44` | Same with `09F4B0A8` and the zone-12 array. |
| `09F03660` | `SpellZoneStepForCard175E` | Reference owner = bit 0 of byte `+2`. When the owner's field-spell-zone slot (slot 10) has a nonzero `+8` halfword and card id `0x175E`, returns `09EE3B7C()`; else 0. |
| `09F04010` | `SpellZoneStepForCard169F` | Same gate with card `0x169F`; then calls `09E9964C(1 - owner, 1, 3)`. Returns 0. |
| `09EE1E54` | `OccupiedSlotStep09EE1E54` | `arg1 == 0`: 0. When the slot named by the reference (owner, slot) has a nonzero `+4` halfword, returns `09F49A94(arg1, reference nine-bit value)`, else 0. |
| `09F659B4` | `IndexedEntryValue09F659B4` | `entry = 09F65940(a0)`; none: `-1`. With `index = a1 & 0xFFFF`: index 0 or index below the two-bit count in `entry+1` bits 5..6 yields `word(entry+0x10) + index`, else `-1`. |
| `09F27560` | `ReferenceKindGate09F27560` | Kind nibble = low four bits of byte `+2`: 6 and 7 -> flag bit 4 of that byte; 10 and 11 -> 1; 2 -> card id `0x1598`; others 0. |
| `09E9CFC0` | `AdmitRequestCode50` | Tail call `09EB5640(owner<<31 \| 0x50<<16 \| (a1 & 0xFFFF), 0, 0)`. The sibling entry at `09E9CFE8` (code `0x4E`) lies inside this function's bounds and is not swapped. |
| `09F605D8` | `Zone14EntryForPackedResult09F605D8` | `r = 09F4A214(halfword(ref+0x14) & 0x1FF)` packs low byte (owner bit 0), second byte and upper halfword (index). When the second byte is `0x0E`, calls `09F2F408(ref, r & 0xFF, &owner zone-14 entry[index])`. Returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/zone_value_gate_steps/native_driver.cpp decomp/libduel_eng/zone_value_gate_steps.cpp -o /tmp/zone_value_gate_steps.so
python3 tools/test/tf1effects/zone_value_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/zone_value_gate_steps.so
```

The oracle for `09E9CFC0` covers its own entry only (the first 40 bytes); the sibling entry is not part of the swap.

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (search results
negative/in range, slot occupancy, card ids, kind nibbles, packed result fields), two module bases, 8,192 comparisons
per root; each native callee is a controlled double entered at most once, compared (all registers, HI/LO, memory) at
the boundary and at exit; every instruction offset of every root is visited. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. Search results used as indices and
pointer-valued inputs are kept inside mapped, aligned guest memory. A Linux replay shows no regression; it does not
reach these functions, and the Windows gate has not been run.
