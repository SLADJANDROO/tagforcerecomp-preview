# EU slot-gate and reference helpers

Source: `decomp/libduel_eng/slot_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions over field slots, packed references (`packed_reference.h`) and player-record words. Names describe
verified data flow only; the game-level meaning of the callees and globals is not claimed, and callees are identified by
address. "Side" is a player index; slot addresses are `record + 0x30 + slot * 0x14`.

| Address | Swap | Behaviour |
|---|---|---|
| `09F15E2C` | `AnchorOrListedCard09F15E2C` | 1 when the halfword at the first argument is `0x17BC` or the second argument is one of `19B7, 198F, 183E, 15AB, 15A7, 14E6`; else 0. |
| `09E91A50` | `KeyMismatchGate09E91A50` | When byte `09F788A4` bit 0 equals `side` and `kind` is `0xB`: `0x800` if the nine-bit value stored in the side's record entry `+0x120 + index * 4` differs from bits 7..15 of halfword `09F788A6`, else 0. Any other input: 0. |
| `09F46E7C` | `CountSetBits09F46E7C` | Population count of the argument. |
| `09EC5D40` | `SlotValueDiffersFromReference09EC5D40` | 0 when `side` is the reference's owner and slot is 10. Otherwise 0 for an empty slot, else 1 when the slot's nine-bit value differs from the reference's (halfword `+4` bits 6..14). |
| `09ED9ACC` | `OverrideSlotUnlessBlocked09ED9ACC` | 0 when `HasFieldCardEffect(owner, slot, card id)` finds something or word `09F77DA8` is nonzero; else whether halfword `+6` of the slot named by the second override entry (player word `09F77DA4`, zone word `09F77DC0`) is nonzero. |
| `09EE01A8` | `RecordWordLevel09EE01A8` | 0 when `09EDC8E8(reference)` returns 0; else 2 when the owner's or the opponent's record word `+0xC` is nonzero, otherwise 1. |
| `09F2DC54` | `NotifyOccupiedSlot09F2DC54` | For an occupied slot returns `09F38F00(0x35 \| 0x8000 if side != 0, slot, slot halfword +8 == 0, 4)`; for an empty slot leaves the result register unchanged. |
| `09E7E3DC` | `ListedSlotWithHalfword09E7E3DC` | 1 when `09F679C0(card id of the slot)` is nonzero and the slot's halfword `+8` is nonzero; else 0. |
| `09EBD428` | `OccupiedSlotChecked09EBD428` | Slot occupied, slot below 5 (signed) and halfword `+8` nonzero; then whether `09F49CD8(side, slot)` is nonzero. Otherwise 0. |
| `09EC0C04` | `ConfirmedUnlessOverrideSlot09EC0C04` | Slot below 5 (signed), side equal to the reference owner and `09F538AC` nonzero; then 0 when the second override entry names the same side and zone, else 1. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers. `09F2DC54` returns without touching the
result register for an empty slot, exactly like the original.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_gate_steps/native_driver.cpp decomp/libduel_eng/slot_gate_steps.cpp -o /tmp/slot_gate_steps.so
python3 tools/test/tf1effects/slot_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
