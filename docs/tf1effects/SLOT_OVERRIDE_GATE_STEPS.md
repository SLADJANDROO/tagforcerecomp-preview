# EU slot and override gates

Source: `decomp/libduel_eng/slot_override_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten gates over a field slot's card id (halfword `+0x30 + 20 * slot` of the player record, 13 bits), a packed reference's
owner and kind (`packed_reference.h`), the pair of target-override words (`duel_data.h`) and the turn player. Names
describe verified data flow only; the game-level meaning of the callees is not claimed and they are identified by address.

| Address | Swap | Behaviour |
|---|---|---|
| `09ED8C20` | `OverridePairForTurnOwner09ED8C20` | Kind `0x12`/`0x13` owned by the turn player whose (owner, kind bits) equals one of the two override player/zone pairs: returns `09EDD064(reference, second)`; otherwise 0. |
| `09EBBD6C` | `SlotRatingThenPending09EBBD6C` | Slot below 5 with a nonzero card id: `09F53A90(arg0, side, slot, 1)` nonzero gives whether `09F538AC(arg0, side, slot)` is nonzero; otherwise 0. |
| `09EBED20` | `SlotKeyThenFollow09EBED20` | Slot at or above 5 (signed) with a nonzero card id: `09F45878(side, slot, owner, kind bits)` nonzero gives whether `09F53E44(side, slot)` is nonzero; otherwise 0. |
| `09EBF90C` | `OverrideCommandForSlot09EBF90C` | Slot below 5 owned by `side`, `09F538AC()` nonzero and the second override pair differing from (side, slot): returns `09F5153C(first override pair, side, slot, 0)`; otherwise 0. |
| `09EBFAC4` | `ClassWhenPendingForSlot09EBFAC4` | Slot below 5 with nonzero card id and nonzero second halfword (`+0x38`): `09F538AC()` nonzero gives whether `09F679C8(card id)` is nonzero; otherwise 0. |
| `09EBBBE8` | `PairCheckThenSlotRating09EBBBE8` | Slot below 5 with nonzero card id: `09F537D8()` zero gives whether `09F53A90(arg0, side, slot, 0)` is nonzero; otherwise 0. |
| `09EFC2AC` | `NotifyWhenOwnerWordSet09EFC2AC` | Halfword `+0xC` of 2: calls `09F2BDF8()` when the opposing owner's record word `+0x10` is nonzero; of 1: the same for the owner's own word. Returns 0. |
| `09ED84E8` | `OverrideBlockAllowsReference09ED84E8` | Kind `0xD` owned by the other side of the turn player whose override block word `+8` is nonzero and halfword `+0x14` below `+0x16` (signed): 1 when `09F537D8(reference, first override pair)` is zero; otherwise 0. |
| `09EECDC4` | `NotifyWhenOverrideKeyMatches09EECDC4` | Turn player's override block word `+0x58` zero and its stored key equal to the slot's zone entry value (bit 5 of byte `+1` plus twice bits 6..13 of halfword `+2`): calls `09F35D34()`. Returns 0. |
| `09F3A67C` | `ResetOverrideState09F3A67C` | Stores 0xB and 0 to `09F7D49C`/`09F7D4A0` (skipped when `09F7D47C` is set and the turn entry of `09F77888` is 2), calls `09F52C00()`, clears bit 1 of `09F7BC44`, posts event `0x24` through `09F62D88()`, clears `09F790CC` and returns the posting result. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers. The slot-limit comparison is inverted in
`09EBED20` compared with the others; this follows the original instructions.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_override_gate_steps/native_driver.cpp decomp/libduel_eng/slot_override_gate_steps.cpp -o /tmp/slot_override_gate_steps.so
python3 tools/test/tf1effects/slot_override_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_override_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch (turn player kept at 0/1
where it indexes a table), two module bases, 8,192 comparisons per root; each native callee is a controlled double entered
at most twice, and guest memory is compared after every run together with all registers and HI/LO at the boundary and at
exit. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant was detected.
A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
