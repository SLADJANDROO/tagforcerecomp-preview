# EU live slot commands and slot gates

Source: `decomp/libduel_eng/live_slot_command_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Six commands sent for a packed reference's field slot while it is still live (the slot's nine-bit value equals the
reference's and the slot's `+8` halfword is nonzero), plus three slot gates and an override-pair check
(`packed_reference.h`, `duel_data.h`). Names describe verified data flow only; the game-level meaning of the callees is
not claimed and they are identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09EEA1B0` | `NotifyLiveSlot09EEA1B0` | Live slot: `09F2DCE4(reference, owner, slot, 0, 1)`. Returns 0. |
| `09EFE890` | `LiveSlotCommandA09EFE890` | Live slot: `09F30770(owner, slot, 1)`. Returns 0. |
| `09EFF144` | `LiveSlotCommandB09EFF144` | Live slot: `09F35AFC(owner, slot, 0)`. Returns 0. |
| `09F018AC` | `LiveSlotCommandKeyed09F018AC` | Live slot: `09F2CCB4(owner, slot, 0x16CB, 4, 0)`. Returns 0. |
| `09F02878` | `LiveSlotCommandC1On09F02878` | Live slot: `09F309A0(owner, slot, 1)`. Returns 0. |
| `09F07528` | `LiveSlotCommandC2Off09F07528` | Live slot: `09F309A0(owner, slot, -1)`. Returns 0. |
| `09EBC17C` | `SlotFirstSetSecondClear09EBC17C` | Slot below 5 with a nonzero card id: `09F538AC(arg0, side, slot)` nonzero gives whether `09F537D8(arg0, side, slot)` is zero; otherwise 0. |
| `09EBBEF8` | `SlotAltSetSecondClear09EBBEF8` | Slot below 5 with a nonzero card id: `09F53358(side, slot)` nonzero gives whether `09F537D8(arg0, side, slot)` is zero; otherwise 0. |
| `09EC3054` | `OwnerSlotClassOrFollow09EC3054` | Reference owner equal to `side`, slot below 5 with a nonzero card id: `09F67960(card id)` nonzero gives 1, otherwise whether `09F53E44(side, slot)` is nonzero; any other case 0. |
| `09ED6C70` | `OverridePairComplete09ED6C70` | (Owner, slot field) matching override pair A sends `09F5A690(pair B)`; otherwise matching pair B sends `09F5A690(pair A)`; the answer's low halfword equal to `0xF` gives 1. No match: 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/live_slot_command_steps/native_driver.cpp decomp/libduel_eng/live_slot_command_steps.cpp -o /tmp/live_slot_command_steps.so
python3 tools/test/tf1effects/live_slot_command_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/live_slot_command_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
