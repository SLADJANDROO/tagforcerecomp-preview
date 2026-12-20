# EU slot value forwards

Source: `decomp/libduel_eng/slot_value_forward_steps.cpp` (EU ULES-00600 v1.01, libduel_eng base `0x09E6B800`).
Ten small gates over the slot a packed reference names (`packed_reference.h`): owner = bit 0 of byte `+2`, slot = bits
1..5 of that byte. Names describe verified data flow only; the game-level meaning of the callees is not claimed and
they are identified by address. "Value" is the nine-bit value (reference halfword `+4` bits 6..14; slot byte `+1` bit 5
plus halfword `+2` bits 6..13 doubled); "occupied" means the slot's card id bits (`0x1FFF`) are nonzero. Slot addresses
are `record + 0x30 + slot * 0x14`.

| Address | Swap | Behaviour |
|---|---|---|
| `09EF85A8` | `ForwardWhenValueAndHalfwordA09EF85A8` | When the named slot holds the reference's value and its halfword `+8` is nonzero, returns `09EF8030(reference)`; otherwise 0. |
| `09F06180` | `ForwardWhenValueAndHalfwordB09F06180` | Same, forwarding to `09EE55C8`. |
| `09F5D8E0` | `ForwardWhenValueAndHalfwordC09F5D8E0` | Same, forwarding to `09EE8094`. |
| `09F5EA28` | `ForwardWhenValueAndHalfwordD09F5EA28` | Same, forwarding to `09EE54E4`. |
| `09F5FB68` | `ForwardWhenValueAndHalfwordE09F5FB68` | Same, forwarding to `09EE3B5C`. |
| `09F5FD1C` | `ForwardWhenValueAndHalfwordF09F5FD1C` | Same, forwarding to `09EE56A0`. |
| `09EDFD10` | `ReferenceStepWhenValueAndHalfword09EDFD10` | Same conditions; whether `09ED2F9C(side, ...)` returns nonzero. Otherwise 0. |
| `09EEF898` | `NotifyModeWhenValueMatches09EEF898` | With bit 2 of byte `+4` clear and the named slot holding the reference's value, calls `09F26030(side, slot)`. Always returns 0. |
| `09EC63D0` | `ValueStepEqualsReference09EC63D0` | Slot below 5, occupied, halfword `+8` nonzero; then 1 when the reference's byte `+7` is 0, otherwise whether its halfword `+8` equals `09F5A204(side, slot)`. Otherwise 0. |
| `09EC39A0` | `SlotCheckClearForCleanSlot09EC39A0` | Slot below 5, occupied, halfword `+8` nonzero and halfword `+6` zero: 1 when `09F537D8(reference, side, slot)` returns 0. Otherwise 0. |

The six forwarding routines are distinct functions that differ only in their callee; they share one helper in the
source and are registered at their own addresses. Each routine is written as its behaviour. `leaveResidue(...)` calls
only reproduce scratch registers the originals leave behind (MIPS names); they are not claimed to be observable by callers.

## Reproduction and bounded evidence

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -fno-strict-aliasing -fPIC -shared -Idecomp -Iruntime/core \
  tools/test/tf1effects/slot_value_forward_steps/native_driver.cpp decomp/libduel_eng/slot_value_forward_steps.cpp -o /tmp/slot_value_forward_steps.so
python3 tools/test/tf1effects/slot_value_forward_steps/native_differential.py --prx /private/local/libduel_eng.prx --library /tmp/slot_value_forward_steps.so
```

Oracle: EU PRX SHA256 `6867fb17d48479a429cb71b660daa7ebb8e4be90e0a63c2f4c619ceaa54bcf91`; original instructions under
Unicorn, random and edge-value registers and guest memory steered to both sides of every branch, two module bases,
8,192 comparisons per root; each native callee is a controlled double entered at most once, and guest memory is compared
after every run together with all registers and HI/LO at the boundary and at exit; every instruction offset of every
root is visited. Repeated with undefined-behavior trap instrumentation (2,048 per root); a deliberately changed constant
was detected. A Linux replay shows no regression; it does not reach these functions, and the Windows gate has not been run.
