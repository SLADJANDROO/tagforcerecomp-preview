# EU slot confirmation gates

Source: `decomp/libduel_eng/slot_confirmation_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates that combine a field-slot test with one confirmation step. Names describe verified data flow only;
the game-level meaning of the callees is not claimed and they are identified by address. "Side" is a player index, the
"reference" is a packed card reference (`packed_reference.h`) whose owner is bit 0 of byte `+2`, and "occupied" means
the slot's card id bits (`0x1FFF`) are nonzero. Slot addresses are `record + 0x30 + slot * 0x14`.

| Address | Swap | Behaviour |
|---|---|---|
| `09EC1BC8` | `OccupiedUnlessSlotCheck09EC1BC8` | `side` differs from the owner and slot is below 5 (signed); 0 when `09F537D8(reference, side, slot)` is nonzero, else whether the slot is occupied. |
| `09EC5554` | `SlotCheckClearForDifferentValue09EC5554` | Occupied slot whose nine-bit value differs from the reference's (halfword `+4`, bits 6..14): 1 when `09F537D8(reference, side, slot)` returns 0. Otherwise 0. |
| `09EBEC7C` | `OccupiedConfirmedWithHalfword09EBEC7C` | Slot below 5, occupied, `09F538AC(...)` nonzero and the slot's halfword `+8` nonzero. |
| `09ED86DC` | `ValueQueryFound09ED86DC` | When the slot named by the reference (owner, bits 1..5 of byte `+2`) holds the reference's nine-bit value: whether the low halfword of `09F45B50(side, slot, value)` differs from `0xFFFF`. Otherwise 0. |
| `09EDCE80` | `OpponentWordBelowOwner09EDCE80` | Phase word `09F7D46C` equal to 2 and `09F4E708(owner, owner, slot)` nonzero; then whether the opponent's record word `+0` is below the owner's (signed). |
| `09F12A74` | `ZoneEntryMatches09F12A74` | Slot below 5 and `09F4E2C4(side, slot)` nonzero; then 1 when byte `+7` of the reference is 0, otherwise 1 unless the halfword at `reference + 6 + 2 * byte` equals `side \| slot << 8`. |
| `09EBD948` | `ConfirmedForForeignSlot09EBD948` | Slot below 5, `side` differs from the owner, occupied, halfword `+8` nonzero; then whether `09F538AC(...)` is nonzero. |
| `09EC1F58` | `ConfirmedForEmptyHalfword09EC1F58` | Occupied, `side` differs from the owner, slot below 5, halfword `+8` zero; then whether `09F538AC(...)` is nonzero. |
| `09EC2BAC` | `CardAcceptedForForeignSlot09EC2BAC` | `side` differs from the owner, slot below 5, occupied, halfword `+8` nonzero; then whether `09F67970(card id of the slot)` is nonzero. |
| `09EC38F8` | `OccupiedAfterPairStep09EC38F8` | `side` differs from the owner; when the slot is below 5, `09F49CA0(side, slot)` must be nonzero; then whether the slot is occupied. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_confirmation_steps/native_driver.cpp decomp/libduel_eng/slot_confirmation_steps.cpp -o /tmp/slot_confirmation_steps.so
python3 tools/test/tf1effects/slot_confirmation_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_confirmation_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
