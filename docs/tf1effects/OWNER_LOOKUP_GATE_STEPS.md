# EU owner lookup gates

Source: `decomp/libduel_eng/owner_lookup_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten helpers over a packed reference's owner (bit 0 of byte `+2`), kind (`packed_reference.h`), mode field (byte `+3` bits
4..5) and nine-bit value: owner-rank and owner-query gates, a table-scaled count, a counter-cycling event step and two
command senders. Names describe verified data flow only; the game-level meaning of the callees is not claimed and they are
identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09F6258C` | `ScaledTableEntry09F6258C` | Entry `[09F674A0(arg0) + 4 * 09F624A0(arg0)]`: positive gives `entry / 30 + 1` (signed), otherwise the entry itself. |
| `09ED46A4` | `RankedOwnerThenOpponent09ED46A4` | `09EB4C80(reference, owner)` at least 2 (signed) and `09EB4C80(reference, opponent)` positive: 2; otherwise 0. |
| `09EDB254` | `RankedOpponentThenOwner09EDB254` | The same two ranks queried in the opposite order (opponent first, at least 2; owner second, positive): 2; otherwise 0. |
| `09ED7BB8` | `TaggedOrBothLookups09ED7BB8` | Kind `0x23`: 1. Otherwise both `09F4D2B0(owner, 0x1532)` and `09F4D2B0(owner, 0x1686)` nonzero: 1; else 0. |
| `09ED58BC` | `OwnerAndOpponentQueries09ED58BC` | `09F4EC5C(owner, -1)` (skipped for kind `0x23`) and `09F4EC5C(opponent, -1)` both nonzero: 1; otherwise 0. |
| `09F04858` | `CommandForNineBitEntry09F04858` | `09F4A7A0(owner, nine-bit value)` non-negative: calls `09F2F408(reference, owner, &record zone entry)` for the returned index. Returns 0. |
| `09ED5498` | `StateQueryWithRecordWords09ED5498` | `09F44114(owner, 0)` nonzero with record word `+0x14` set gives 1; otherwise `09F44114(owner, 1)` nonzero with the record-area word at module offset `0x10F4AC` set gives 1; else 0. |
| `09F423F0` | `CycleCounterEvent09F423F0` | Flags halfword bit 15 chooses the side; the side's record word `+0xC` at least 2 and counter `09F790D0` below `0x21`: increments the counter and returns `09F62D88(7, side, 0xB, (counter / 2) % word)`. When the word is below 2 or the counter is `0x21` or more, clears the posted flag `09F790CC` and returns without posting. |
| `09EDF05C` | `PendingOwnerAnswer09EDF05C` | A second reference with the same card id: 0. Kind `0x12`/`0x13` owned by the pending owner word with the pending word clear and `09F45A8C(owner, 0x1318)` zero: 2. Any other reference: 1 when its mode field is zero, else 0. |
| `09EF05D8` | `SendCodeForCardId09EF05D8` | Code for card id `0x14FD` (owner is the turn player, plus 1), `0x137E` (1 for the other owner, else 2 outside phase 0) or the caller's `v1` residue; sends `09F2BCEC(owner, id, code << 4 \| 1, nine-bit value)`. Returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/owner_lookup_gate_steps/native_driver.cpp decomp/libduel_eng/owner_lookup_gate_steps.cpp -o /tmp/owner_lookup_gate_steps.so
python3 tools/test/tf1effects/owner_lookup_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/owner_lookup_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
