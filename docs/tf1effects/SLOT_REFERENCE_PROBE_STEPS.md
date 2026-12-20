# EU slot and reference probes

Source: `decomp/libduel_eng/slot_reference_probe_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small functions over packed references (`packed_reference.h`), field slots and the turn/phase words. Names describe
verified data flow only; the game-level meaning of the callees is not claimed and they are identified by address.
"Side" is a player index; slot addresses are `record + 0x30 + slot * 0x14`.

| Address | Swap | Behaviour |
|---|---|---|
| `09E77828` | `TurnWindowOpen09E77828` | Requires `CountOtherActiveFieldCardsWithId(owner, 0x1539, -1)` nonzero; then 1 when the turn player (`09F7D460`) differs from the owner and the phase (`09F7D46C`) is 5, or equals the owner and the phase is below 2; else 0. |
| `09EC5328` | `ConfirmedForOtherSide09EC5328` | Occupied slot, `side` different from the reference owner and slot halfword `+8` zero; then whether `09F538AC(reference, side, slot)` is nonzero. Otherwise 0. |
| `09ECB524` | `SlotCheckedForOwner09ECB524` | `side` equal to the reference owner, slot occupied and halfword `+8` nonzero; then whether `09F4AAF8(side, slot)` is nonzero. Otherwise 0. |
| `09E7E340` | `ListedSlotWithoutHalfword09E7E340` | 1 when `09F679C0(card id of the slot)` is nonzero and the slot's halfword `+8` is zero; else 0. |
| `09E97184` | `TurnSlotKeyGate09E97184` | With `target = a1 + a2` below 5 (signed) and `09F4E708(turn player, side, target)` nonzero: `0x800` when the target slot's halfword `+8` is nonzero, else 0. Otherwise 0. |
| `09EDC070` | `ReferencedCardAcceptedOppositeFlag09EDC070` | Kind `0x16`, flag (bit 1 of byte `+0x15`) different from the owner, packed kind `0xE` (byte `+0x16`): whether `09F67950` accepts the card id in the per-key halfword table (record base `+0x1F6C`, key = nine low bits of the halfword at `+0x14`). Otherwise 0. |
| `09EE23A0` | `ReferencedCardAcceptedOwnerFlag09EE23A0` | Same, but the flag must equal the owner. |
| `09EF1598` | `NotifyValueMatchA09EF1598` | When the slot named by the reference holds the reference's nine-bit value, calls `09F2C388(side, slot, 4, 1)`. Always returns 0. |
| `09F0748C` | `NotifyValueMatchB09F0748C` | Same with `09F3592C(side, slot, 0, 0)`. Always returns 0. |
| `09EBEF58` | `SlotHasReferencedEffect09EBEF58` | Slot below 5 (signed), occupied and halfword `+8` nonzero; then whether `HasFieldCardEffectOfKind(side, slot, reference card id, 4)` is nonzero. Otherwise 0. |

Each routine is written as its behaviour. `leaveResidue(...)` calls only reproduce scratch registers the originals
leave behind (MIPS names); they are not claimed to be observable by callers.

`09F0BD90` was examined and left out: after its callee returns it reads a selector from a register the callee may
clobber, so it has no register-independent behaviour to reproduce.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_reference_probe_steps/native_driver.cpp decomp/libduel_eng/slot_reference_probe_steps.cpp -o /tmp/slot_reference_probe_steps.so
python3 tools/test/tf1effects/slot_reference_probe_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_reference_probe_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
