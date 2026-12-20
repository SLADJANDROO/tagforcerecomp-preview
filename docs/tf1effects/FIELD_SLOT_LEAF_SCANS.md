# EU leaf scans over guest tables and field-card slots

Source: `decomp/libduel_eng/field_slot_leaf_scans.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that call no other function: they scan a small guest table, an effect list hanging off a field-card slot,
the hand or the monster zones, or write one flag or record. Names describe verified data flow only; unknown meanings
stay neutral and are identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09ECF788` | `ChainHasEntryWithValue09ECF788` | 1 when one of the chain records (24 bytes each, count word at `09F78670`) holds the argument in bits 6..14 of its halfword at `+4`, else 0. |
| `09F4645C` | `CountEffectEntriesOfKind09F4645C` | Counts entries of an effect list (first index in `a0`) whose code equals `a1` and whose kind (low nibble, below 6) equals `a2`. |
| `09EB18A8` | `ReadTextLine09EB18A8` | Copies text from `*cursor` into `dest` through a newline or the end of text, terminates it and advances `*cursor`; returns the bytes copied. When `capacity - 1` bytes are copied without a line end it returns 0 and leaves the cursor. |
| `09F65940` | `FindSortedEntry09F65940` | Binary search of 41 sorted 24-byte entries at `09F7748C` by the ten-bit key in each first halfword; returns the entry address or 0. |
| `09F45F74` | `GetKindThirteenSource09F45F74` | First halfword of the first kind-13 entry in a slot's effect list (kinds 10 and up keep a packed source player/zone there), or `0xFFFF`. |
| `09E724FC` | `FindHandIndexOfListedCard09E724FC` | Hand index of the first card equal to one of the 25 ids at `09F762F0`, searching the ids in order; `-1` when none. |
| `09F46A50` | `SumEffectValuesForCode09F46A50` | Sum of the 16-bit values of a slot's effect entries with a given code and a kind below 6. |
| `09F43844` | `WriteSlotStateBit09F43844` | Sets or clears one bit of the slot's state word at `+0x10`. |
| `09F38FD8` | `AppendRecordToLog09F38FD8` | Appends four halfwords as an 8-byte record to the 0x100-record table at `09F788C8` (count word at `09F790C8`) unless it is full. |
| `09F4DD80` | `CountMonsterZonesMatching09F4DD80` | Number of the player's five monster zones holding a card where (flag `a1` clear or the slot's `+8` halfword nonzero) and (flag `a2` clear or its `+6` halfword zero). |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/field_slot_leaf_scans/native_driver.cpp decomp/libduel_eng/field_slot_leaf_scans.cpp -o /tmp/field_slot_leaf_scans.so
python3 tools/test/tf1effects/field_slot_leaf_scans/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/field_slot_leaf_scans.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory (chain records, sorted table, hand, effect lists linked by
increasing indices, text buffers, the record log) steered to both sides of every branch, two module bases, 8,192
comparisons per root; all registers, HI/LO and every supplied memory region are compared at exit. Two instructions of
`09F65940` that would round a negative `low + high` are statically unreachable and reported as such. Repeated with
undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay
shows no regression; it does not reach these functions, and the Windows gate has not been run.
