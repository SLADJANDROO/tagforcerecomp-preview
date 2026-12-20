# EU slot card gates

Source: `decomp/libduel_eng/slot_card_gate_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten gates over a field slot's card id (halfword `+0x30 + 20 * slot` of the player record, 13 bits) or a packed reference's
owner (`packed_reference.h`; owner = bit 0 of byte `+2`, kind = halfword `+2` bits 6..11, mode field = byte `+3` bits
4..5): card-class lookups, owner record word comparisons and a packed-command builder. Names describe verified data flow
only; the game-level meaning of the callees and record words is not claimed and they are identified by address or offset.

| Address | Swap | Behaviour |
|---|---|---|
| `09E7E29C` | `ClassCodeForSlotCard09E7E29C` | Slot's second halfword (`+0x38`) nonzero and card `0x118A`: 3. Otherwise 2 when `09F67960(card id)` is nonzero, else whether `09E6E9F4(card id)` is nonzero. |
| `09E87498` | `RecordWithinCountScale09E87498` | Opposing owner's first record word at most `300 * (09F4DA90(0) + 09F4DA90(1) + both players' record words +0xC)` (signed): 1; otherwise 0. |
| `09EC56F4` | `PairCheckForSlotCard09EC56F4` | Slot card id nonzero, `09F538AC()` nonzero and `09F537D8(arg0, side, slot)` zero: 1; otherwise 0. |
| `09EE1BD8` | `ForwardWhenTableAndWordSet09EE1BD8` | Kind `0x23`, or `09F4DC3C(owner, table 09F67B10)` nonzero, and the owner's record word `+0x10` nonzero: returns `09ED3044(reference, second)`; otherwise 0. |
| `09ED4424` | `CountWithinOwnerWord09ED4424` | Count `09ED2FA4(reference, owner)` above the owner's record word `+0x10` (unsigned): 0. Otherwise 1 for a nonzero count, else whether the opposing owner's record word `+0xC` is nonzero. |
| `09E9CE20` | `SendPacketForZoneEntry09E9CE20` | Packed word `0x4E0000 \| side bit << 31 \| halfword`; negative `09F54BF0(side, halfword)` gives 0, otherwise sends `09ED12E0(word, value, 0)` for the zone entry (record `+0x710 + 4 * index`: bit 5 of byte `+1` plus twice bits 6..13 of the halfword `+2`) and returns its result. |
| `09EC3670` | `ClassPairCheckForSlotCard09EC3670` | Slot card id nonzero, `09F67960(card id)` nonzero and `09F537D8(arg0, side, slot)` zero: 1; otherwise 0. |
| `09ED6710` | `SelectionPairCheck09ED6710` | Kind `0x12` or `0x13`, owner opposite to selection word `09F77DA0`, `09F538AC(reference, selection, 09F77DBC)` nonzero and `09F537D8(...)` zero: 1; otherwise 0. |
| `09F49D70` | `SlotKindAccepts09F49D70` | Slot kind `09F67910(card id)`: 8 gives `09F49CD8(side, slot)` zero; 7 gives 1; 0 gives 1; any other 0. |
| `09F0DC84` | `OwnerStateForMode09F0DC84` | Mode field zero: `09F4E3B0(owner)` zero gives 0, else the owner's record words `+0x18` and `+0x10` both nonzero. Otherwise whether `09F467F0(owner, kind bits, halfword +0)` is nonzero. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_card_gate_steps/native_driver.cpp decomp/libduel_eng/slot_card_gate_steps.cpp -o /tmp/slot_card_gate_steps.so
python3 tools/test/tf1effects/slot_card_gate_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_card_gate_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most twice, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit. Repeated with undefined-behavior trap
instrumentation (2,048 per root); a deliberately changed constant was detected. A Linux replay shows no regression; it
does not reach these functions, and the Windows gate has not been run.
