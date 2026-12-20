# EU per-zone loops, zone-list searches and pending-record consumers

Source: `decomp/libduel_eng/zone_loop_forwarders.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten routines that call another function for every player and zone, search the zone list at `10D8E8`, prune an effect
list, or consume the pending record at `10D0C0` (the posted word at `10D8CC` is cleared afterwards). Callees are
identified by address; their game-level meaning is not claimed.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED7A18` | `AtLeastTwoSelectableMonsterZones09ED7A18` | Whether `09F4E2C4(player, zone)` is nonzero for at least two of the five monster zones of the two players. |
| `09F2CE4C` | `NotifyAllZonesWithTag09F2CE4C` | `09F2CDC4(player, zone, (a1 & 0xFF) << 8 \| (a0 & 0xFF), 1)` for both players and all eleven zones. |
| `09F2D394` | `NotifyMonsterZonesWithTag09F2D394` | The same for the five monster zones. |
| `09E6FA2C` | `FindUnblockedZoneListIndex09E6FA2C` | First index of the zone list (count at `10D8E8`) not blocked by `09E6FA0C(index)` whose card id (low 13 bits of the halfword at `10D8EC + 4 * index`) equals the argument; -1 when none. |
| `09E6FCB8` | `FindUnblockedZoneListIndexForSide09E6FCB8` | The same, and the entry's flag (bit 5 of the byte after the card halfword) must equal `side`. |
| `09F414CC` | `ApplyPendingModeBit09F414CC` | Sets or clears the duel mode bit numbered by the pending record's second halfword (set when the third is nonzero), calls `09F62D88(0x24)` and clears the posted word. |
| `09F38E78` | `ClearMatchingOverrideWord09F38E78` | Clears the first of the two override words (20 bytes apart at `10C5A0 + 0xA8`) equal to the pending record's top-bit flag, calls `09F62D88(0x0F)` and clears the posted word. |
| `09F4475C` | `RemoveEntriesWithCode09F4475C` | Removes (`09F442E0`) every plain-kind entry (below 6) of an effect list whose first halfword equals `code & 0xFFFF`, reading each next link first; stops after the first removal unless the flag is set. |
| `09F447E4` | `RemoveEntriesWithKindAndCode09F447E4` | The same for entries of an exact kind. |
| `09F52058` | `CountPassingIndices09F52058` | How many of five indices pass `09F5153C(player, value, 1 - player, index, 1)`. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/zone_loop_forwarders/native_driver.cpp decomp/libduel_eng/zone_loop_forwarders.cpp -o /tmp/zone_loop_forwarders.so
python3 tools/test/tf1effects/zone_loop_forwarders/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/zone_loop_forwarders.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double that clobbers the caller-saved registers (at most
30 entries), and guest memory is compared after every run together with all registers and HI/LO at each callee boundary
and at exit. A `lui` in a branch delay slot of two routines is paired with the use at its branch target. Repeated with
undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay
shows no regression; it does not reach these functions, and the Windows gate has not been run.
