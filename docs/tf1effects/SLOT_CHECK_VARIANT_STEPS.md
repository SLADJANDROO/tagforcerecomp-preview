# EU slot check variants

Source: `decomp/libduel_eng/slot_check_variant_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten more small gates that combine a field-slot test with one check step. Names describe verified data flow only; the
game-level meaning of the callees is not claimed and they are identified by address. "Side" is a player index, the
"reference" is a packed card reference (`packed_reference.h`) whose owner is bit 0 of byte `+2`, "occupied" means the
slot's card id bits (`0x1FFF`) are nonzero, and "value" is the nine-bit value (reference halfword `+4` bits 6..14; slot
byte `+1` bit 5 plus halfword `+2` bits 6..13 doubled). Slot addresses are `record + 0x30 + slot * 0x14`.

| Address | Swap | Behaviour |
|---|---|---|
| `09EDB674` | `MarkedReferenceCardAccepted09EDB674` | Kind `0x16`, flag (bit 1 of byte `+0x15`) different from the owner, bit 6 of that byte set, packed kind `0xE` (byte `+0x16` bits 3..6): whether `09F67950` accepts the card id in the per-key halfword table (record base `+0x1F6C`, key = nine low bits of the halfword at `+0x14`). Otherwise 0. |
| `09EFFF34` | `NotifyValueMatchWithBit09EFFF34` | When the slot named by the reference holds the reference's value, calls `09F2C388(side, slot, 5, bit 2 of byte +4)`. Always returns 0. |
| `09EBB1A8` | `SlotCheckClearForEmptyHalfword09EBB1A8` | Occupied slot, `side` different from the owner, slot below 5 (signed) and halfword `+8` zero: 1 when `09F537D8(reference, side, slot)` returns 0. Otherwise 0. |
| `09EBEADC` | `SlotCheckClearForHalfword09EBEADC` | Slot below 5, `side` different from the owner, occupied and halfword `+8` nonzero: 1 when `09F537D8(...)` returns 0. Otherwise 0. |
| `09EC216C` | `ConfirmedForDifferentValue09EC216C` | Slot below 5, occupied and its value different from the reference's: whether `09F538AC(...)` is nonzero. Otherwise 0. |
| `09EC3314` | `SlotCheckClearForHalfword0609EC3314` | `side` different from the owner, slot below 5, occupied and halfword `+6` nonzero: 1 when `09F537D8(...)` returns 0. Otherwise 0. |
| `09EC4D84` | `ValueDiffersAfterTurnSlot09EC4D84` | When `09F4E708(owner, side, slot)` is nonzero: whether the slot's value differs from the reference's. Otherwise 0. |
| `09ED67B8` | `RatingBelowLimit09ED67B8` | Flag side (bit 1 of byte `+0x15`) different from the owner, its slot (bits 2..5 of that byte) occupied with halfword `+8` nonzero: whether `09F5A244(...)` is below `0x7D1` (signed). Otherwise 0. |
| `09EC6A64` | `SlotCheckClearForOwnedDifferentValue09EC6A64` | `side` equal to the owner, occupied slot whose value differs from the reference's: 1 when `09F537D8(...)` returns 0. Otherwise 0. |
| `09EF3048` | `NotifyFlagWhenValueMatches09EF3048` | With bit 2 of byte `+4` clear and the slot named by the reference holding its value, calls `09F358C0(reference, 0x04000400)`. Always returns 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_check_variant_steps/native_driver.cpp decomp/libduel_eng/slot_check_variant_steps.cpp -o /tmp/slot_check_variant_steps.so
python3 tools/test/tf1effects/slot_check_variant_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_check_variant_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
